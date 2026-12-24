// Microphone capture through PipeWire. The stream exists only while dictating.
#include "murmur_host.h"
#include <pipewire/pipewire.h>
#include <pthread.h>
#include <spa/param/audio/format-utils.h>
#include <spa/utils/result.h>
#include <stdlib.h>
#include <string.h>

static struct {
	struct pw_thread_loop *loop;
	struct pw_stream *stream;
	struct spa_hook hook;
	pthread_mutex_t lock;
	float *buf;
	size_t len, cap;
} a = {.lock = PTHREAD_MUTEX_INITIALIZER};

static void on_process(void *data) {
	(void)data;
	struct pw_buffer *b = pw_stream_dequeue_buffer(a.stream);
	if (!b) return;
	struct spa_data *d = &b->buffer->datas[0];
	if (d->data && d->chunk->size >= sizeof(float)) {
		size_t n = d->chunk->size / sizeof(float);
		const float *src = SPA_PTROFF(d->data, d->chunk->offset, float);
		pthread_mutex_lock(&a.lock);
		if (a.len + n > a.cap) {
			size_t cap = (a.len + n) * 2;
			float *grown = realloc(a.buf, cap * sizeof(float));
			if (grown) {
				a.buf = grown;
				a.cap = cap;
			}
		}
		if (a.len + n <= a.cap) {
			memcpy(a.buf + a.len, src, n * sizeof(float));
			a.len += n;
		}
		pthread_mutex_unlock(&a.lock);
	}
	pw_stream_queue_buffer(a.stream, b);
}

static void on_state(void *data, enum pw_stream_state old, enum pw_stream_state now, const char *error) {
	(void)data;
	mm_debug("microphone %s -> %s", pw_stream_state_as_string(old), pw_stream_state_as_string(now));
	if (now == PW_STREAM_STATE_ERROR) {
		mm_log("microphone error: %s", error ? error : "unknown");
		mm_push(MM_EV_AUDIO_ERROR, 0, 0, 0, 0);
	}
}

static const struct pw_stream_events events = {PW_VERSION_STREAM_EVENTS, .state_changed = on_state, .process = on_process};

void murmur_audio_stop(void) {
	if (!a.stream) return;
	pw_thread_loop_lock(a.loop);
	pw_stream_destroy(a.stream);
	a.stream = NULL;
	pw_thread_loop_unlock(a.loop);
}

// Opens the default microphone as 16 kHz mono float, the format both engines expect.
int32_t murmur_audio_start(void) {
	if (!a.loop) {
		pw_init(NULL, NULL);
		a.loop = pw_thread_loop_new("murmur-audio", NULL);
		if (!a.loop || pw_thread_loop_start(a.loop) != 0) {
			mm_log("cannot start the PipeWire thread");
			return 0;
		}
	}
	murmur_audio_stop();
	pthread_mutex_lock(&a.lock);
	a.len = 0;
	pthread_mutex_unlock(&a.lock);

	pw_thread_loop_lock(a.loop);
	struct pw_properties *props = pw_properties_new(
		PW_KEY_MEDIA_TYPE, "Audio", PW_KEY_MEDIA_CATEGORY, "Capture", PW_KEY_APP_NAME, "Murmur",
		PW_KEY_NODE_NAME, "murmur", PW_KEY_NODE_LATENCY, "256/16000", NULL);
	const char *source = getenv("MURMUR_SOURCE");
	if (source && *source) pw_properties_set(props, PW_KEY_TARGET_OBJECT, source);
	a.stream = pw_stream_new_simple(pw_thread_loop_get_loop(a.loop), "Murmur dictation", props, &events, NULL);
	int rc = -1;
	if (a.stream) {
		uint8_t pod[512];
		struct spa_pod_builder pb = SPA_POD_BUILDER_INIT(pod, sizeof pod);
		const struct spa_pod *params[1] = {spa_format_audio_raw_build(
			&pb, SPA_PARAM_EnumFormat,
			&SPA_AUDIO_INFO_RAW_INIT(.format = SPA_AUDIO_FORMAT_F32, .rate = 16000, .channels = 1))};
		rc = pw_stream_connect(a.stream, PW_DIRECTION_INPUT, PW_ID_ANY,
			PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS, params, 1);
		if (rc < 0) {
			pw_stream_destroy(a.stream);
			a.stream = NULL;
		}
	}
	pw_thread_loop_unlock(a.loop);
	if (rc < 0) mm_log("cannot open the microphone: %s", spa_strerror(rc));
	return rc >= 0;
}

// Moves up to `len` new samples out. Returns how many.
int32_t murmur_audio_take(float *out, size_t len) {
	pthread_mutex_lock(&a.lock);
	size_t n = a.len < len ? a.len : len;
	if (n) {
		memcpy(out, a.buf, n * sizeof(float));
		memmove(a.buf, a.buf + n, (a.len - n) * sizeof(float));
		a.len -= n;
	}
	pthread_mutex_unlock(&a.lock);
	return (int32_t)n;
}
