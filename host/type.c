// Pastes or types through a virtual keyboard. Typing works the way hands would on a US layout. Apps look at which key
// was pressed as well as what it means, so "f" has to come from the F key.
#define _GNU_SOURCE
#include "murmur_host.h"
#include "protocols/virtual-keyboard-unstable-v1.h"
#include <linux/input-event-codes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon.h>

enum { KEYS = 48, SETTLE = 12 };

// Every printing key, with what it types alone and with Shift.
static const char plain[] = "`1234567890-=qwertyuiop[]\\asdfghjkl;'zxcvbnm,./ ";
static const char shifted[] = "~!@#$%^&*()_+QWERTYUIOP{}|ASDFGHJKL:\"ZXCVBNM<>? ";
static const uint8_t codes[] = {41, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 43,
	30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 57};
_Static_assert(sizeof codes == KEYS && sizeof plain == KEYS + 1 && sizeof shifted == KEYS + 1, "one entry for each key");

static struct {
	struct zwp_virtual_keyboard_v1 *kbd;
	uint32_t *text;
	size_t len, pos, until; // `until` ends the part the current keymap covers
	uint32_t slot[KEYS * 2]; // character on each key, plain then shifted
	bool shift, paste;
	int settle;
} t;

static uint32_t now(void) {
	struct timespec s;
	clock_gettime(CLOCK_MONOTONIC, &s);
	return (uint32_t)(s.tv_sec * 1000 + s.tv_nsec / 1000000);
}

static int find(uint32_t c) {
	for (int i = 0; i < KEYS * 2; i++) if (t.slot[i] == c) return i;
	return -1;
}

// Gives a character its own US key, or any free one when it has none.
static bool place(uint32_t c) {
	if (find(c) >= 0) return true;
	for (int i = 0; i < KEYS; i++) {
		int at = (uint32_t)plain[i] == c ? i : (uint32_t)shifted[i] == c ? KEYS + i : -1;
		if (at >= 0 && !t.slot[at]) return t.slot[at] = c, true;
	}
	for (int i = 0; i < KEYS * 2; i++) {
		int at = (i + KEYS) % (KEYS * 2); // shifted symbols are the least used
		if (at % KEYS != KEYS - 1 && !t.slot[at]) return t.slot[at] = c, true;
	}
	return false;
}

static void name(char *out, size_t cap, uint32_t c) {
	if (!c || xkb_keysym_get_name(xkb_utf32_to_keysym(c), out, cap) <= 0) snprintf(out, cap, "NoSymbol");
}

// Hands the compositor a keymap. `map` ends with a zero byte that `size` leaves out.
static bool put_keymap(const char *map, size_t size) {
	int fd = memfd_create("murmur-keymap", MFD_CLOEXEC);
	bool ok = fd >= 0 && write(fd, map, size + 1) == (ssize_t)(size + 1);
	if (ok) zwp_virtual_keyboard_v1_keymap(t.kbd, 1, fd, (uint32_t)size + 1);
	if (fd >= 0) close(fd);
	return ok;
}

// Covers as much of the remaining text as one keymap has room for.
static bool send_keymap(void) {
	memset(t.slot, 0, sizeof t.slot);
	for (t.until = t.pos; t.until < t.len && place(t.text[t.until]);) t.until++;
	char *map = NULL;
	size_t size = 0;
	FILE *f = open_memstream(&map, &size);
	if (!f) return false;
	fprintf(f, "xkb_keymap {\nxkb_keycodes \"murmur\" {\nminimum = 8;\nmaximum = 255;\n");
	for (int i = 0; i < KEYS; i++) fprintf(f, "<K%d> = %d;\n", codes[i], codes[i] + 8);
	fprintf(f, "};\nxkb_types \"murmur\" { include \"complete\" };\nxkb_compatibility \"murmur\" { include \"complete\" };\n"
		"xkb_symbols \"murmur\" {\n");
	for (int i = 0; i < KEYS; i++) {
		char a[64], b[64];
		name(a, sizeof a, t.slot[i]);
		name(b, sizeof b, t.slot[KEYS + i]);
		fprintf(f, "key <K%d> { type = \"TWO_LEVEL\", [ %s, %s ] };\n", codes[i], a, b);
	}
	fprintf(f, "};\n};\n");
	if (fclose(f)) return free(map), false;
	bool ok = put_keymap(map, size);
	free(map);
	return ok;
}

void murmur_type_stop(void) {
	if (t.kbd) {
		if (t.shift) zwp_virtual_keyboard_v1_modifiers(t.kbd, 0, 0, 0, 0);
		zwp_virtual_keyboard_v1_destroy(t.kbd);
		mm_way_flush();
	}
	free(t.text);
	memset(&t, 0, sizeof t);
}

// Begins typing. Returns 0 when the compositor has no virtual keyboards.
int32_t murmur_type_start(const uint32_t *text, size_t len) {
	murmur_type_stop();
	t.kbd = mm_way_keyboard();
	t.text = malloc((len + 1) * sizeof *text);
	if (!t.kbd || !t.text) return murmur_type_stop(), 0;
	memcpy(t.text, text, len * sizeof *text);
	t.len = len;
	if (!send_keymap()) return murmur_type_stop(), 0;
	t.settle = SETTLE;
	mm_way_flush();
	return 1;
}

// Presses Shift+Insert as the steps run, the one paste key that desktop apps and set-up terminals share.
int32_t murmur_type_paste(void) {
	static const char map[] = "xkb_keymap {\nxkb_keycodes \"murmur\" {\nminimum = 8;\nmaximum = 255;\n<LFSH> = 50;\n<INS> = 118;\n};\n"
		"xkb_types \"murmur\" { include \"complete\" };\nxkb_compatibility \"murmur\" { include \"complete\" };\n"
		"xkb_symbols \"murmur\" {\nkey <LFSH> { [ Shift_L ] };\nkey <INS> { [ Insert ] };\nmodifier_map Shift { <LFSH> };\n};\n};\n";
	murmur_type_stop();
	t.kbd = mm_way_keyboard();
	if (!t.kbd || !put_keymap(map, sizeof map - 1)) return murmur_type_stop(), 0;
	t.paste = true;
	t.settle = SETTLE;
	mm_way_flush();
	return 1;
}

// Presses the next key. Returns 0 once the last one has had time to arrive.
int32_t murmur_type_step(void) {
	if (!t.kbd) return 0;
	if (t.settle > 0) return t.settle--, 1;
	if (t.paste) {
		uint32_t ms = now();
		zwp_virtual_keyboard_v1_key(t.kbd, ms, KEY_LEFTSHIFT, 1);
		zwp_virtual_keyboard_v1_modifiers(t.kbd, 1, 0, 0, 0);
		zwp_virtual_keyboard_v1_key(t.kbd, ms, KEY_INSERT, 1);
		zwp_virtual_keyboard_v1_key(t.kbd, ms, KEY_INSERT, 0);
		zwp_virtual_keyboard_v1_key(t.kbd, ms, KEY_LEFTSHIFT, 0);
		zwp_virtual_keyboard_v1_modifiers(t.kbd, 0, 0, 0, 0);
		mm_way_flush();
		t.paste = false;
		t.settle = SETTLE;
		return 1;
	}
	if (t.pos == t.len) return murmur_type_stop(), 0;
	if (t.pos == t.until) {
		size_t was = t.until;
		if (!send_keymap() || t.until == was) return murmur_type_stop(), 0;
		t.settle = SETTLE;
		return 1;
	}
	int at = find(t.text[t.pos++]);
	bool shift = at >= KEYS;
	if (shift != t.shift) zwp_virtual_keyboard_v1_modifiers(t.kbd, shift ? 1 : 0, 0, 0, 0);
	t.shift = shift;
	uint32_t ms = now();
	zwp_virtual_keyboard_v1_key(t.kbd, ms, codes[at % KEYS], 1);
	zwp_virtual_keyboard_v1_key(t.kbd, ms, codes[at % KEYS], 0);
	mm_way_flush();
	if (t.pos == t.len || t.pos == t.until) t.settle = SETTLE;
	return 1;
}
