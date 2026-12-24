// Shared internals of Murmur's platform host. Blood owns every pixel, all state
// and all text handling. This layer only talks to the desktop.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Event kinds. Keep in step with host.blood.
enum {
	MM_EV_NONE = 0,
	MM_EV_QUIT = 1,
	MM_EV_WIN_CONFIGURE = 2, // width, height, focused
	MM_EV_WIN_CLOSE = 3,
	MM_EV_MOTION = 4, // surface, x*64, y*64
	MM_EV_BUTTON = 5, // surface, pressed, x*64, y*64
	MM_EV_LEAVE = 6,  // surface
	MM_EV_AXIS = 7,   // surface, delta*64
	MM_EV_KEY = 8,    // keysym, modifiers (1 ctrl, 2 shift)
	MM_EV_TEXT = 9,   // codepoint
	MM_EV_FRAME = 10, // surface
	MM_EV_TRAY = 11,  // 1 activate, 2 menu open, 3 menu quit
	MM_EV_SHORTCUT = 12, // 0 dictate / 1 cancel, pressed
	MM_EV_SPEECH = 14, // code, milliseconds, job or load request, GPU index
	MM_EV_GPUS = 15, // device count
	MM_EV_SCALE = 17, // surface, scale*120
	MM_EV_REC_CONFIGURE = 18,
	MM_EV_AUDIO_ERROR = 19,
};

enum { MM_SPEECH_LOADED = 1, MM_SPEECH_TEXT = 2, MM_SPEECH_LOAD_FAILED = 3, MM_SPEECH_RUN_FAILED = 4 };

void mm_push(int32_t kind, int32_t a, int32_t b, int32_t c, int32_t d);
void mm_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void mm_debug(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void mm_cstr(char *dst, size_t cap, const uint8_t *src, size_t len);

int mm_way_fd(void);
bool mm_way_prepare(void); // false without a connection
void mm_way_finish(bool readable);
int mm_way_repeat_fd(void);
void mm_way_repeat(void);
void mm_way_flush(void);
struct zwp_virtual_keyboard_v1 *mm_way_keyboard(void); // NULL when the compositor has none

int mm_bus_fd(void);
int mm_bus_events(void);
int mm_bus_timeout_ms(void);
void mm_bus_process(void);
