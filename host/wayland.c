// Two Wayland surfaces: the window (xdg-shell) and the recorder (layer-shell).
// The recorder never takes keyboard focus, so the text cursor stays where it is.
#define _GNU_SOURCE
#include "murmur_host.h"
#include "protocols/cursor-shape-v1.h"
#include "protocols/fractional-scale-v1.h"
#include "protocols/hyprland-global-shortcuts-v1.h"
#include "protocols/viewporter.h"
#include "protocols/virtual-keyboard-unstable-v1.h"
// The protocol names an argument `namespace`, which is fine in C.
#include "protocols/wlr-layer-shell-unstable-v1.h"
#include "protocols/xdg-shell.h"
#include <errno.h>
#include <linux/input-event-codes.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/timerfd.h>
#include <unistd.h>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>

#define BUFFERS 3
enum { SURF_WINDOW = 0, SURF_RECORDER = 1, SURF_COUNT = 2 };

typedef struct {
	struct wl_buffer *wl;
	uint32_t *map;
	size_t size;
	bool busy;
} Buffer;

typedef struct {
	struct wl_surface *surf;
	struct wp_viewport *viewport;
	struct wp_fractional_scale_v1 *fractional;
	struct wl_callback *frame;
	Buffer buf[BUFFERS];
	int pw, ph;
	int scale120;
	bool configured, mapped;
} Surface;

static struct {
	struct wl_display *dpy;
	struct wl_registry *reg;
	struct wl_compositor *comp;
	struct wl_shm *shm;
	struct wl_seat *seat;
	struct wl_pointer *ptr;
	struct wl_keyboard *kbd;
	struct xdg_wm_base *wm;
	struct zwlr_layer_shell_v1 *layer;
	struct wp_viewporter *viewporter;
	struct wp_fractional_scale_manager_v1 *fractional;
	struct wp_cursor_shape_manager_v1 *shapes;
	struct wp_cursor_shape_device_v1 *shape_dev;
	struct zwp_virtual_keyboard_manager_v1 *keyboards;
	struct hyprland_global_shortcuts_manager_v1 *shortcuts;
	struct hyprland_global_shortcut_v1 *sc[2];
	struct xdg_surface *xdg;
	struct xdg_toplevel *top;
	struct zwlr_layer_surface_v1 *rec;
	Surface s[SURF_COUNT];
	int win_w, win_h; // preferred size, then the last configured one
	bool focused;
	int hover;
	int32_t px, py;
	uint32_t enter_serial, press_serial;
	int cursor;
	struct xkb_context *xkb;
	struct xkb_keymap *keymap;
	struct xkb_state *state;
	int repeat_fd, repeat_rate, repeat_delay;
	uint32_t repeat_key;
} g = {.hover = -1, .repeat_fd = -1, .repeat_rate = 25, .repeat_delay = 400};

static int surface_index(struct wl_surface *s) {
	for (int i = 0; i < SURF_COUNT; i++)
		if (s && g.s[i].surf == s) return i;
	return -1;
}

// ---- buffers ----

static void buffer_release(void *data, struct wl_buffer *b) {
	(void)b;
	((Buffer *)data)->busy = false;
}
static const struct wl_buffer_listener buffer_listener = {buffer_release};

static void buffers_drop(Surface *s) {
	for (int i = 0; i < BUFFERS; i++) {
		if (s->buf[i].wl) wl_buffer_destroy(s->buf[i].wl);
		if (s->buf[i].map) munmap(s->buf[i].map, s->buf[i].size);
		s->buf[i] = (Buffer){0};
	}
	s->pw = s->ph = 0;
}

static bool buffer_make(Buffer *b, int w, int h) {
	size_t size = (size_t)w * (size_t)h * 4;
	int fd = memfd_create("murmur-shm", MFD_CLOEXEC);
	if (fd < 0) return false;
	if (ftruncate(fd, (off_t)size) != 0) {
		close(fd);
		return false;
	}
	void *map = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (map == MAP_FAILED) {
		close(fd);
		return false;
	}
	struct wl_shm_pool *pool = wl_shm_create_pool(g.shm, fd, (int32_t)size);
	b->wl = wl_shm_pool_create_buffer(pool, 0, w, h, w * 4, WL_SHM_FORMAT_ARGB8888);
	wl_shm_pool_destroy(pool);
	close(fd);
	b->map = map;
	b->size = size;
	b->busy = false;
	wl_buffer_add_listener(b->wl, &buffer_listener, b);
	return true;
}

static void frame_done(void *data, struct wl_callback *cb, uint32_t t) {
	(void)t;
	Surface *s = data;
	if (cb == s->frame) s->frame = NULL;
	wl_callback_destroy(cb);
	mm_push(MM_EV_FRAME, (int32_t)(s - g.s), 0, 0, 0);
}
static const struct wl_callback_listener frame_listener = {frame_done};

// Copies premultiplied ARGB pixels to a free buffer. The next MM_EV_FRAME says when to draw again.
int32_t murmur_present(int32_t id, const uint32_t *px, size_t len, int32_t pw, int32_t ph, int32_t lw, int32_t lh) {
	if (id < 0 || id >= SURF_COUNT) return 0;
	Surface *s = &g.s[id];
	if (!s->surf || !s->configured || pw <= 0 || ph <= 0 || (size_t)pw * (size_t)ph > len) return 0;
	if (s->pw != pw || s->ph != ph) {
		buffers_drop(s);
		s->pw = pw;
		s->ph = ph;
	}
	Buffer *b = NULL;
	for (int i = 0; i < BUFFERS && !b; i++)
		if (!s->buf[i].busy) b = &s->buf[i];
	if (!b) return 0;
	if (!b->wl && !buffer_make(b, pw, ph)) {
		mm_log("cannot allocate a %dx%d buffer: %s", pw, ph, strerror(errno));
		return 0;
	}
	memcpy(b->map, px, (size_t)pw * (size_t)ph * 4);
	if (s->viewport) wp_viewport_set_destination(s->viewport, lw, lh);
	wl_surface_attach(s->surf, b->wl, 0, 0);
	wl_surface_damage_buffer(s->surf, 0, 0, pw, ph);
	if (!s->frame) {
		s->frame = wl_surface_frame(s->surf);
		wl_callback_add_listener(s->frame, &frame_listener, s);
	}
	b->busy = true;
	wl_surface_commit(s->surf);
	if (id == SURF_WINDOW && !s->mapped && g.top) {
		// Fixed-size windows float by default. Once mapped, allow resizing.
		xdg_toplevel_set_min_size(g.top, 340, 440);
		xdg_toplevel_set_max_size(g.top, 0, 0);
	}
	s->mapped = true;
	wl_display_flush(g.dpy);
	return 1;
}

// ---- surfaces ----

static void preferred_scale(void *data, struct wp_fractional_scale_v1 *f, uint32_t scale) {
	(void)f;
	Surface *s = data;
	if (s->scale120 == (int)scale) return;
	s->scale120 = (int)scale;
	mm_push(MM_EV_SCALE, (int32_t)(s - g.s), (int32_t)scale, 0, 0);
}
static const struct wp_fractional_scale_v1_listener fractional_listener = {preferred_scale};

static bool surface_make(int id) {
	Surface *s = &g.s[id];
	*s = (Surface){.scale120 = 120};
	s->surf = wl_compositor_create_surface(g.comp);
	if (!s->surf) return false;
	if (g.viewporter && g.fractional) {
		s->viewport = wp_viewporter_get_viewport(g.viewporter, s->surf);
		s->fractional = wp_fractional_scale_manager_v1_get_fractional_scale(g.fractional, s->surf);
		wp_fractional_scale_v1_add_listener(s->fractional, &fractional_listener, s);
	}
	return true;
}

static void surface_drop(int id) {
	Surface *s = &g.s[id];
	if (s->frame) wl_callback_destroy(s->frame);
	if (s->fractional) wp_fractional_scale_v1_destroy(s->fractional);
	if (s->viewport) wp_viewport_destroy(s->viewport);
	if (s->surf) wl_surface_destroy(s->surf);
	buffers_drop(s);
	*s = (Surface){0};
	if (g.hover == id) g.hover = -1;
}

static void wm_ping(void *d, struct xdg_wm_base *wm, uint32_t serial) {
	(void)d;
	xdg_wm_base_pong(wm, serial);
}
static const struct xdg_wm_base_listener wm_listener = {wm_ping};

static void xdg_configure(void *d, struct xdg_surface *x, uint32_t serial) {
	(void)d;
	xdg_surface_ack_configure(x, serial);
	g.s[SURF_WINDOW].configured = true;
	mm_push(MM_EV_WIN_CONFIGURE, g.win_w, g.win_h, g.focused, 0);
}
static const struct xdg_surface_listener xdg_listener = {xdg_configure};

static void top_configure(void *d, struct xdg_toplevel *t, int32_t w, int32_t h, struct wl_array *states) {
	(void)d;
	(void)t;
	if (w > 0 && h > 0) {
		g.win_w = w;
		g.win_h = h;
	}
	g.focused = false;
	uint32_t *st;
	wl_array_for_each(st, states) if (*st == XDG_TOPLEVEL_STATE_ACTIVATED) g.focused = true;
}
static void top_close(void *d, struct xdg_toplevel *t) {
	(void)d;
	(void)t;
	mm_push(MM_EV_WIN_CLOSE, 0, 0, 0, 0);
}
static void top_bounds(void *d, struct xdg_toplevel *t, int32_t w, int32_t h) { (void)d; (void)t; (void)w; (void)h; }
static void top_caps(void *d, struct xdg_toplevel *t, struct wl_array *c) { (void)d; (void)t; (void)c; }
static const struct xdg_toplevel_listener top_listener = {top_configure, top_close, top_bounds, top_caps};

int32_t murmur_win_open(int32_t w, int32_t h) {
	if (g.top) return 1;
	if (!surface_make(SURF_WINDOW)) return 0;
	g.win_w = w;
	g.win_h = h;
	g.focused = false;
	g.xdg = xdg_wm_base_get_xdg_surface(g.wm, g.s[SURF_WINDOW].surf);
	xdg_surface_add_listener(g.xdg, &xdg_listener, NULL);
	g.top = xdg_surface_get_toplevel(g.xdg);
	xdg_toplevel_add_listener(g.top, &top_listener, NULL);
	xdg_toplevel_set_title(g.top, "Murmur");
	xdg_toplevel_set_app_id(g.top, "murmur");
	xdg_toplevel_set_min_size(g.top, w, h);
	xdg_toplevel_set_max_size(g.top, w, h);
	wl_surface_commit(g.s[SURF_WINDOW].surf);
	wl_display_flush(g.dpy);
	return 1;
}

void murmur_win_close(void) {
	if (!g.top) return;
	xdg_toplevel_destroy(g.top);
	xdg_surface_destroy(g.xdg);
	g.top = NULL;
	g.xdg = NULL;
	surface_drop(SURF_WINDOW);
	wl_display_flush(g.dpy);
}

void murmur_win_move(void) {
	if (g.top) xdg_toplevel_move(g.top, g.seat, g.press_serial);
}

// edges: 1 top, 2 bottom, 4 left, 8 right
void murmur_win_resize(int32_t edges) {
	if (g.top) xdg_toplevel_resize(g.top, g.seat, g.press_serial, (uint32_t)edges);
}

static void layer_configure(void *d, struct zwlr_layer_surface_v1 *l, uint32_t serial, uint32_t w, uint32_t h) {
	(void)d;
	zwlr_layer_surface_v1_ack_configure(l, serial);
	g.s[SURF_RECORDER].configured = true;
	mm_push(MM_EV_REC_CONFIGURE, (int32_t)w, (int32_t)h, 0, 0);
}
void murmur_rec_close(void);
static void layer_closed(void *d, struct zwlr_layer_surface_v1 *l) {
	(void)d;
	(void)l;
	mm_log("compositor closed the recorder surface");
	murmur_rec_close();
}
static const struct zwlr_layer_surface_v1_listener layer_listener = {layer_configure, layer_closed};

// The compositor puts it on the active display, because no output is named.
int32_t murmur_rec_open(int32_t w, int32_t h) {
	if (g.rec) return 1;
	if (!g.layer) return 0;
	if (!surface_make(SURF_RECORDER)) return 0;
	struct wl_surface *surf = g.s[SURF_RECORDER].surf;
	g.rec = zwlr_layer_shell_v1_get_layer_surface(g.layer, surf, NULL, ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, "murmur-recorder");
	zwlr_layer_surface_v1_add_listener(g.rec, &layer_listener, NULL);
	zwlr_layer_surface_v1_set_size(g.rec, (uint32_t)w, (uint32_t)h);
	zwlr_layer_surface_v1_set_anchor(g.rec, ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM);
	zwlr_layer_surface_v1_set_exclusive_zone(g.rec, 0);
	zwlr_layer_surface_v1_set_keyboard_interactivity(g.rec, ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE);
	wl_surface_commit(surf);
	wl_display_flush(g.dpy);
	return 1;
}

// Clicks outside this rectangle go to the app below.
void murmur_rec_input(int32_t x, int32_t y, int32_t w, int32_t h) {
	struct wl_surface *surf = g.s[SURF_RECORDER].surf;
	if (!surf) return;
	struct wl_region *r = wl_compositor_create_region(g.comp);
	if (w > 0 && h > 0) wl_region_add(r, x, y, w, h);
	wl_surface_set_input_region(surf, r);
	wl_region_destroy(r);
}

void murmur_rec_close(void) {
	if (!g.rec) return;
	zwlr_layer_surface_v1_destroy(g.rec);
	g.rec = NULL;
	surface_drop(SURF_RECORDER);
	wl_display_flush(g.dpy);
}

// ---- pointer ----

static void apply_cursor(void) {
	if (!g.shape_dev) return;
	static const uint32_t shapes[] = {
		WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT,
		WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_POINTER,
		WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_TEXT,
		WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NS_RESIZE,
		WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_EW_RESIZE,
		WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NWSE_RESIZE,
		WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NESW_RESIZE,
	};
	int c = g.cursor >= 0 && g.cursor < 7 ? g.cursor : 0;
	wp_cursor_shape_device_v1_set_shape(g.shape_dev, g.enter_serial, shapes[c]);
}

void murmur_set_cursor(int32_t kind) {
	if (g.cursor == kind) return;
	g.cursor = kind;
	apply_cursor();
}

static void p_enter(void *d, struct wl_pointer *p, uint32_t serial, struct wl_surface *s, wl_fixed_t x, wl_fixed_t y) {
	(void)d;
	(void)p;
	g.hover = surface_index(s);
	g.enter_serial = serial;
	g.px = x / 4;
	g.py = y / 4;
	apply_cursor();
	if (g.hover >= 0) mm_push(MM_EV_MOTION, g.hover, g.px, g.py, 0);
}
static void p_leave(void *d, struct wl_pointer *p, uint32_t serial, struct wl_surface *s) {
	(void)d;
	(void)p;
	(void)serial;
	(void)s;
	if (g.hover >= 0) mm_push(MM_EV_LEAVE, g.hover, 0, 0, 0);
	g.hover = -1;
}
static void p_motion(void *d, struct wl_pointer *p, uint32_t t, wl_fixed_t x, wl_fixed_t y) {
	(void)d;
	(void)p;
	(void)t;
	g.px = x / 4; // 24.8 fixed point to 26.6
	g.py = y / 4;
	if (g.hover >= 0) mm_push(MM_EV_MOTION, g.hover, g.px, g.py, 0);
}
static void p_button(void *d, struct wl_pointer *p, uint32_t serial, uint32_t t, uint32_t button, uint32_t state) {
	(void)d;
	(void)p;
	(void)t;
	if (button != BTN_LEFT || g.hover < 0) return;
	if (state) g.press_serial = serial;
	mm_push(MM_EV_BUTTON, g.hover, state == WL_POINTER_BUTTON_STATE_PRESSED, g.px, g.py);
}
static void p_axis(void *d, struct wl_pointer *p, uint32_t t, uint32_t axis, wl_fixed_t v) {
	(void)d;
	(void)p;
	(void)t;
	if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL && g.hover >= 0) mm_push(MM_EV_AXIS, g.hover, v / 4, 0, 0);
}
static void p_frame(void *d, struct wl_pointer *p) { (void)d; (void)p; }
static void p_axis_source(void *d, struct wl_pointer *p, uint32_t s) { (void)d; (void)p; (void)s; }
static void p_axis_stop(void *d, struct wl_pointer *p, uint32_t t, uint32_t a) { (void)d; (void)p; (void)t; (void)a; }
static void p_axis_discrete(void *d, struct wl_pointer *p, uint32_t a, int32_t v) { (void)d; (void)p; (void)a; (void)v; }
static const struct wl_pointer_listener pointer_listener = {
	.enter = p_enter, .leave = p_leave, .motion = p_motion, .button = p_button, .axis = p_axis,
	.frame = p_frame, .axis_source = p_axis_source, .axis_stop = p_axis_stop, .axis_discrete = p_axis_discrete,
};

// ---- keyboard ----

static void repeat_stop(void) {
	struct itimerspec none = {0};
	timerfd_settime(g.repeat_fd, 0, &none, NULL);
	g.repeat_key = 0;
}

static void key_emit(uint32_t code) {
	if (!g.state) return;
	xkb_keysym_t sym = xkb_state_key_get_one_sym(g.state, code);
	int mods = 0;
	if (xkb_state_mod_name_is_active(g.state, XKB_MOD_NAME_CTRL, XKB_STATE_MODS_EFFECTIVE) > 0) mods |= 1;
	if (xkb_state_mod_name_is_active(g.state, XKB_MOD_NAME_SHIFT, XKB_STATE_MODS_EFFECTIVE) > 0) mods |= 2;
	uint32_t cp = xkb_state_key_get_utf32(g.state, code);
	mm_push(MM_EV_KEY, (int32_t)sym, mods, 0, 0);
	if (cp >= 32 && cp != 127 && !(mods & 1)) mm_push(MM_EV_TEXT, (int32_t)cp, 0, 0, 0);
}

static void k_keymap(void *d, struct wl_keyboard *k, uint32_t format, int32_t fd, uint32_t size) {
	(void)d;
	(void)k;
	if (format == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1) {
		char *map = mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
		if (map != MAP_FAILED) {
			struct xkb_keymap *km = xkb_keymap_new_from_string(g.xkb, map, XKB_KEYMAP_FORMAT_TEXT_V1, 0);
			munmap(map, size);
			if (km) {
				if (g.state) xkb_state_unref(g.state);
				if (g.keymap) xkb_keymap_unref(g.keymap);
				g.keymap = km;
				g.state = xkb_state_new(km);
			}
		}
	}
	close(fd);
}
static void k_enter(void *d, struct wl_keyboard *k, uint32_t s, struct wl_surface *w, struct wl_array *keys) { (void)d; (void)k; (void)s; (void)w; (void)keys; }
static void k_leave(void *d, struct wl_keyboard *k, uint32_t s, struct wl_surface *w) {
	(void)d;
	(void)k;
	(void)s;
	(void)w;
	repeat_stop();
}
static void k_key(void *d, struct wl_keyboard *k, uint32_t s, uint32_t t, uint32_t key, uint32_t state) {
	(void)d;
	(void)k;
	(void)s;
	(void)t;
	uint32_t code = key + 8;
	if (state != WL_KEYBOARD_KEY_STATE_PRESSED) {
		if (code == g.repeat_key) repeat_stop();
		return;
	}
	key_emit(code);
	if (g.repeat_rate > 0 && g.keymap && xkb_keymap_key_repeats(g.keymap, code)) {
		g.repeat_key = code;
		long gap = 1000000000L / g.repeat_rate;
		struct itimerspec ts = {
			.it_value = {g.repeat_delay / 1000, (g.repeat_delay % 1000) * 1000000L},
			.it_interval = {gap / 1000000000L, gap % 1000000000L},
		};
		timerfd_settime(g.repeat_fd, 0, &ts, NULL);
	}
}
static void k_mods(void *d, struct wl_keyboard *k, uint32_t s, uint32_t dep, uint32_t lat, uint32_t lock, uint32_t grp) {
	(void)d;
	(void)k;
	(void)s;
	if (g.state) xkb_state_update_mask(g.state, dep, lat, lock, 0, 0, grp);
}
static void k_repeat(void *d, struct wl_keyboard *k, int32_t rate, int32_t delay) {
	(void)d;
	(void)k;
	g.repeat_rate = rate;
	g.repeat_delay = delay;
}
static const struct wl_keyboard_listener keyboard_listener = {k_keymap, k_enter, k_leave, k_key, k_mods, k_repeat};

int mm_way_repeat_fd(void) { return g.repeat_fd; }
void mm_way_repeat(void) {
	uint64_t n;
	if (read(g.repeat_fd, &n, sizeof n) == sizeof n && g.repeat_key) key_emit(g.repeat_key);
}

static void seat_caps(void *d, struct wl_seat *seat, uint32_t caps) {
	(void)d;
	// A keyboard or mouse that disconnects leaves a dead object. Drop it, so its return gets a live one.
	if (!(caps & WL_SEAT_CAPABILITY_POINTER) && g.ptr) {
		if (g.shape_dev) wp_cursor_shape_device_v1_destroy(g.shape_dev);
		g.shape_dev = NULL;
		wl_pointer_destroy(g.ptr);
		g.ptr = NULL;
	}
	if (!(caps & WL_SEAT_CAPABILITY_KEYBOARD) && g.kbd) {
		repeat_stop();
		wl_keyboard_destroy(g.kbd);
		g.kbd = NULL;
	}
	if ((caps & WL_SEAT_CAPABILITY_POINTER) && !g.ptr) {
		g.ptr = wl_seat_get_pointer(seat);
		wl_pointer_add_listener(g.ptr, &pointer_listener, NULL);
		if (g.shapes) g.shape_dev = wp_cursor_shape_manager_v1_get_pointer(g.shapes, g.ptr);
	}
	if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !g.kbd) {
		g.kbd = wl_seat_get_keyboard(seat);
		wl_keyboard_add_listener(g.kbd, &keyboard_listener, NULL);
	}
}
static void seat_name(void *d, struct wl_seat *s, const char *n) { (void)d; (void)s; (void)n; }
static const struct wl_seat_listener seat_listener = {seat_caps, seat_name};

// ---- global shortcuts ----

static void sc_pressed(void *d, struct hyprland_global_shortcut_v1 *s, uint32_t a, uint32_t b, uint32_t c) {
	(void)s; (void)a; (void)b; (void)c;
	mm_push(MM_EV_SHORTCUT, (int32_t)(intptr_t)d, 1, 0, 0);
}
static void sc_released(void *d, struct hyprland_global_shortcut_v1 *s, uint32_t a, uint32_t b, uint32_t c) {
	(void)s; (void)a; (void)b; (void)c;
	mm_push(MM_EV_SHORTCUT, (int32_t)(intptr_t)d, 0, 0, 0);
}
static const struct hyprland_global_shortcut_v1_listener shortcut_listener = {sc_pressed, sc_released};

// ---- connection ----

static void reg_global(void *d, struct wl_registry *r, uint32_t name, const char *iface, uint32_t ver) {
	(void)d;
#define BIND(field, type, max) \
	if (!strcmp(iface, type##_interface.name)) { \
		g.field = wl_registry_bind(r, name, &type##_interface, ver < max ? ver : max); \
		return; \
	}
	BIND(comp, wl_compositor, 4)
	BIND(shm, wl_shm, 1)
	if (!strcmp(iface, wl_seat_interface.name) && !g.seat) {
		g.seat = wl_registry_bind(r, name, &wl_seat_interface, ver < 7 ? ver : 7);
		return;
	}
	BIND(wm, xdg_wm_base, 5)
	BIND(layer, zwlr_layer_shell_v1, 4)
	BIND(viewporter, wp_viewporter, 1)
	BIND(fractional, wp_fractional_scale_manager_v1, 1)
	BIND(shapes, wp_cursor_shape_manager_v1, 1)
	BIND(keyboards, zwp_virtual_keyboard_manager_v1, 1)
	BIND(shortcuts, hyprland_global_shortcuts_manager_v1, 1)
#undef BIND
}
static void reg_remove(void *d, struct wl_registry *r, uint32_t name) { (void)d; (void)r; (void)name; }
static const struct wl_registry_listener reg_listener = {reg_global, reg_remove};

int32_t murmur_way_open(void) {
	g.dpy = wl_display_connect(NULL);
	if (!g.dpy) {
		mm_log("no Wayland display: %s", strerror(errno));
		return 0;
	}
	g.xkb = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
	g.repeat_fd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
	g.reg = wl_display_get_registry(g.dpy);
	wl_registry_add_listener(g.reg, &reg_listener, NULL);
	wl_display_roundtrip(g.dpy);
	if (!g.comp || !g.shm || !g.wm || !g.seat) {
		mm_log("the compositor lacks a basic Wayland interface");
		return 0;
	}
	if (!g.layer) mm_log("no layer-shell support, so the recorder cannot appear");
	xdg_wm_base_add_listener(g.wm, &wm_listener, NULL);
	wl_seat_add_listener(g.seat, &seat_listener, NULL);
	wl_display_roundtrip(g.dpy);
	return 1;
}

// Registers murmur:dictate and murmur:cancel with Hyprland. Returns 0 elsewhere.
int32_t murmur_shortcuts_register(void) {
	if (!g.shortcuts) return 0;
	static const char *ids[2] = {"dictate", "cancel"};
	static const char *what[2] = {"Hold to dictate", "Cancel dictation"};
	for (int i = 0; i < 2; i++) {
		g.sc[i] = hyprland_global_shortcuts_manager_v1_register_shortcut(g.shortcuts, ids[i], "murmur", what[i], "");
		hyprland_global_shortcut_v1_add_listener(g.sc[i], &shortcut_listener, (void *)(intptr_t)i);
	}
	wl_display_flush(g.dpy);
	return 1;
}

int mm_way_fd(void) { return g.dpy ? wl_display_get_fd(g.dpy) : -1; }

bool mm_way_prepare(void) {
	if (!g.dpy) return false;
	while (wl_display_prepare_read(g.dpy) != 0) wl_display_dispatch_pending(g.dpy);
	wl_display_flush(g.dpy);
	return true;
}

void mm_way_finish(bool readable) {
	if (readable) wl_display_read_events(g.dpy);
	else wl_display_cancel_read(g.dpy);
	if (wl_display_dispatch_pending(g.dpy) < 0) {
		mm_log("Wayland error: %s", strerror(wl_display_get_error(g.dpy)));
		mm_push(MM_EV_QUIT, 0, 0, 0, 0);
	}
}

void mm_way_flush(void) { wl_display_flush(g.dpy); }

struct zwp_virtual_keyboard_v1 *mm_way_keyboard(void) {
	if (!g.keyboards || !g.seat) return NULL;
	return zwp_virtual_keyboard_manager_v1_create_virtual_keyboard(g.keyboards, g.seat);
}

void murmur_way_close(void) {
	if (!g.dpy) return;
	murmur_rec_close();
	murmur_win_close();
	wl_display_disconnect(g.dpy);
	g.dpy = NULL;
}
