// The event queue between C callbacks and Blood's main loop, and the file descriptors that loop
// polls. Audio and speech threads report through here too.
#define _GNU_SOURCE
#include "murmur_host.h"
#include <poll.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <unistd.h>

#define QUEUE_CAP 1024

typedef struct { int32_t v[5]; } Event;

static struct {
	pthread_mutex_t lock;
	Event q[QUEUE_CAP];
	unsigned head, tail;
	int wake;
} g_queue = {.lock = PTHREAD_MUTEX_INITIALIZER, .wake = -1};

static void vlog(const char *fmt, va_list ap) {
	char line[1024];
	vsnprintf(line, sizeof line, fmt, ap);
	fprintf(stderr, "murmur: %s\n", line);
}

void mm_log(const char *fmt, ...) {
	va_list ap;
	va_start(ap, fmt);
	vlog(fmt, ap);
	va_end(ap);
}

void mm_debug(const char *fmt, ...) {
	if (!getenv("MURMUR_DEBUG")) return;
	va_list ap;
	va_start(ap, fmt);
	vlog(fmt, ap);
	va_end(ap);
}

void mm_cstr(char *dst, size_t cap, const uint8_t *src, size_t len) {
	if (!cap) return;
	size_t n = len < cap - 1 ? len : cap - 1;
	if (src && n) memcpy(dst, src, n);
	dst[n] = 0;
}

void mm_push(int32_t kind, int32_t a, int32_t b, int32_t c, int32_t d) {
	pthread_mutex_lock(&g_queue.lock);
	unsigned next = (g_queue.tail + 1) % QUEUE_CAP;
	bool full = next == g_queue.head;
	if (!full) {
		g_queue.q[g_queue.tail] = (Event){{kind, a, b, c, d}};
		g_queue.tail = next;
	}
	pthread_mutex_unlock(&g_queue.lock);
	if (full) {
		mm_log("event queue full, dropped kind %d", kind);
		return;
	}
	if (g_queue.wake >= 0) {
		uint64_t one = 1;
		(void)!write(g_queue.wake, &one, sizeof one);
	}
}

// Takes the next event. Returns 0 when the queue is empty.
int32_t murmur_poll(int32_t *out, size_t len) {
	if (len < 5) return 0;
	pthread_mutex_lock(&g_queue.lock);
	bool have = g_queue.head != g_queue.tail;
	if (have) {
		memcpy(out, g_queue.q[g_queue.head].v, sizeof(Event));
		g_queue.head = (g_queue.head + 1) % QUEUE_CAP;
	}
	pthread_mutex_unlock(&g_queue.lock);
	return have;
}

int32_t murmur_events_init(void) {
	g_queue.wake = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
	return g_queue.wake >= 0;
}

// 0 wake, 1 Wayland, 2 key repeat, 3 session bus. -1 when there is none.
int32_t murmur_fd(int32_t which) {
	switch (which) {
	case 0: return g_queue.wake;
	case 1: return mm_way_fd();
	case 2: return mm_way_repeat_fd();
	case 3: return mm_bus_fd();
	}
	return -1;
}

static bool reading;

// Call before sleeping. Returns how long the host allows: -1 forever, 0 when events wait.
int32_t murmur_pump_begin(void) {
	reading = mm_way_prepare(); // this can queue events, so look at the queue after it
	pthread_mutex_lock(&g_queue.lock);
	bool waiting = g_queue.head != g_queue.tail;
	pthread_mutex_unlock(&g_queue.lock);
	if (waiting) return 0;
	int bus = mm_bus_timeout_ms();
	if ((mm_bus_events() & POLLOUT) && (bus < 0 || bus > 20)) bus = 20;
	return bus;
}

// Call after sleeping. Reads whatever is ready without blocking.
void murmur_pump_end(void) {
	struct pollfd pf[2] = {{.fd = mm_way_fd(), .events = POLLIN}, {.fd = mm_way_repeat_fd(), .events = POLLIN}};
	if (poll(pf, 2, 0) <= 0) pf[0].revents = pf[1].revents = 0;
	if (reading) mm_way_finish(pf[0].revents & POLLIN);
	reading = false;
	if (pf[0].revents & (POLLHUP | POLLERR)) {
		mm_log("lost the Wayland connection");
		mm_push(MM_EV_QUIT, 0, 0, 0, 0);
	}
	if (pf[1].revents) mm_way_repeat();
	mm_bus_process();
	uint64_t v;
	(void)!read(g_queue.wake, &v, sizeof v);
}
