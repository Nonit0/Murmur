// Font files, shaping and glyph coverage. Blood lays text out and blends it.
#include "murmur_host.h"
#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include FT_BITMAP_H
#include <hb-ft.h>
#include <hb.h>
#include <math.h>
#include <string.h>

// The approved artwork is built in from the design handoff, so there is one copy to maintain.
static const uint8_t anton[] = {
#embed "../visual-direction/fonts/anton.woff2"
};
// FreeType rejects the compressed OpenMono file, so this one is the same font from woff2_decompress.
static const uint8_t openmono[] = {
#embed "fonts/openmono-kinky-400.ttf"
};
static const uint8_t drop_svg[] = {
#embed "../visual-direction/assets/drop.svg"
};
static const uint8_t splatter_png[] = {
#embed "../visual-direction/assets/splatter.png"
};

int32_t murmur_asset(int32_t id, uint8_t *out, size_t len) {
	const uint8_t *src = id == 0 ? drop_svg : splatter_png;
	size_t n = id == 0 ? sizeof drop_svg : sizeof splatter_png;
	if (out && len >= n) memcpy(out, src, n);
	return (int32_t)n;
}

enum { FACE_TITLE, FACE_MONO, FACE_MONO_BOLD, FACE_SANS, FACE_FALLBACK, MAX_FACES = 16 };

static FT_Library ft;
static struct {
	FT_Face ft;
	hb_font_t *hb;
	int size;
	bool bold;
} f[MAX_FACES];
static int nfaces;

static bool face_add(int slot, FT_Face face) {
	f[slot].ft = face;
	f[slot].hb = hb_ft_font_create_referenced(face);
	hb_ft_font_set_load_flags(f[slot].hb, FT_LOAD_NO_HINTING);
	f[slot].size = 0;
	if (slot >= nfaces) nfaces = slot + 1;
	return true;
}

static bool face_from_pattern(int slot, FcPattern *match) {
	FcChar8 *file = NULL;
	int index = 0;
	FT_Face face;
	if (!match || FcPatternGetString(match, FC_FILE, 0, &file) != FcResultMatch) return false;
	FcPatternGetInteger(match, FC_INDEX, 0, &index);
	if (FT_New_Face(ft, (const char *)file, index, &face) != 0) return false;
	mm_debug("font slot %d: %s", slot, file);
	return face_add(slot, face);
}

int32_t murmur_font_init(void) {
	FT_Face a, m, b;
	if (FT_Init_FreeType(&ft) != 0) return 0;
	if (FT_New_Memory_Face(ft, anton, sizeof anton, 0, &a) != 0 || FT_New_Memory_Face(ft, openmono, sizeof openmono, 0, &m) != 0 ||
		FT_New_Memory_Face(ft, openmono, sizeof openmono, 0, &b) != 0) {
		mm_log("FreeType cannot read the bundled fonts");
		return 0;
	}
	face_add(FACE_TITLE, a);
	face_add(FACE_MONO, m);
	face_add(FACE_MONO_BOLD, b);
	f[FACE_MONO_BOLD].bold = true;
	FcPattern *pat = FcNameParse((const FcChar8 *)"system-ui");
	FcConfigSubstitute(NULL, pat, FcMatchPattern);
	FcDefaultSubstitute(pat);
	FcResult res;
	FcPattern *match = FcFontMatch(NULL, pat, &res);
	bool ok = face_from_pattern(FACE_SANS, match);
	if (match) FcPatternDestroy(match);
	FcPatternDestroy(pat);
	if (!ok) mm_log("no system sans font found");
	return ok;
}

// Sizes are 26.6 fixed point pixels.
static void set_size(int slot, int size) {
	if (f[slot].size == size) return;
	FT_Set_Char_Size(f[slot].ft, 0, size, 72, 72);
	hb_ft_font_changed(f[slot].hb);
	f[slot].size = size;
}

// Finds a face that has `cp`, for names and scripts the system sans lacks.
static int fallback_for(uint32_t cp) {
	for (int i = FACE_FALLBACK; i < nfaces; i++)
		if (FT_Get_Char_Index(f[i].ft, cp)) return i;
	if (nfaces >= MAX_FACES || nfaces < FACE_FALLBACK) return -1;
	FcCharSet *cs = FcCharSetCreate();
	FcCharSetAddChar(cs, cp);
	FcPattern *pat = FcPatternCreate();
	FcPatternAddCharSet(pat, FC_CHARSET, cs);
	FcPatternAddBool(pat, FC_SCALABLE, FcTrue);
	FcConfigSubstitute(NULL, pat, FcMatchPattern);
	FcDefaultSubstitute(pat);
	FcResult res;
	FcPattern *match = FcFontMatch(NULL, pat, &res);
	int slot = nfaces;
	bool ok = face_from_pattern(slot, match) && FT_Get_Char_Index(f[slot].ft, cp);
	if (match) FcPatternDestroy(match);
	FcPatternDestroy(pat);
	FcCharSetDestroy(cs);
	return ok ? slot : -1;
}

// Writes six ints per glyph: face, glyph, advance, x offset, y offset (26.6), byte offset.
int32_t murmur_text_shape(int32_t face, int32_t size, const uint8_t *text, size_t len, int32_t *out, size_t out_len) {
	if (face < 0 || face >= nfaces || !f[face].hb || !len) return 0;
	set_size(face, size);
	hb_buffer_t *buf = hb_buffer_create();
	hb_buffer_add_utf8(buf, (const char *)text, (int)len, 0, (int)len);
	hb_buffer_guess_segment_properties(buf);
	hb_shape(f[face].hb, buf, NULL, 0);
	unsigned n = 0;
	hb_glyph_info_t *info = hb_buffer_get_glyph_infos(buf, &n);
	hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(buf, NULL);
	if ((size_t)n * 6 > out_len) n = (unsigned)(out_len / 6);
	for (unsigned i = 0; i < n; i++) {
		int32_t *o = out + i * 6;
		o[0] = face;
		o[1] = (int32_t)info[i].codepoint;
		o[2] = pos[i].x_advance;
		o[3] = pos[i].x_offset;
		o[4] = pos[i].y_offset;
		o[5] = (int32_t)info[i].cluster;
		if (info[i].codepoint) continue;
		hb_codepoint_t cp = 0;
		const char *at = (const char *)text + info[i].cluster;
		hb_buffer_t *one = hb_buffer_create();
		hb_buffer_add_utf8(one, at, (int)(len - info[i].cluster), 0, -1);
		unsigned k = 0;
		hb_glyph_info_t *oi = hb_buffer_get_glyph_infos(one, &k);
		if (k) cp = oi[0].codepoint;
		hb_buffer_destroy(one);
		int alt = cp ? fallback_for(cp) : -1;
		if (alt < 0) continue;
		set_size(alt, size);
		FT_UInt gid = FT_Get_Char_Index(f[alt].ft, cp);
		if (FT_Load_Glyph(f[alt].ft, gid, FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP) != 0) continue;
		o[0] = alt;
		o[1] = (int32_t)gid;
		o[2] = (int32_t)f[alt].ft->glyph->advance.x;
	}
	hb_buffer_destroy(buf);
	return (int32_t)n;
}

// Rasterizes one glyph at a quarter-pixel offset. `metrics` gets width, height, left, top.
// Returns the byte count, or -1 when `out` is too small.
int32_t murmur_glyph(int32_t face, int32_t size, int32_t gid, int32_t sub, uint8_t *out, size_t len, int32_t *metrics, size_t mlen) {
	if (face < 0 || face >= nfaces || !f[face].ft || mlen < 4) return 0;
	memset(metrics, 0, 4 * sizeof(int32_t));
	set_size(face, size);
	FT_Face ff = f[face].ft;
	if (FT_Load_Glyph(ff, (FT_UInt)gid, FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP) != 0) return 0;
	FT_GlyphSlot g = ff->glyph;
	if (g->format != FT_GLYPH_FORMAT_OUTLINE) return 0;
	if (f[face].bold) { // the same synthetic weight a browser gives a missing bold
		FT_Pos w = (FT_Pos)lround(size / 26.0);
		FT_Outline_Embolden(&g->outline, w);
		FT_Outline_Translate(&g->outline, -w / 2, -w / 2);
	}
	FT_Outline_Translate(&g->outline, sub * 16, 0);
	if (FT_Render_Glyph(g, FT_RENDER_MODE_NORMAL) != 0) return 0;
	int w = (int)g->bitmap.width, h = (int)g->bitmap.rows;
	if ((size_t)w * (size_t)h > len) return -1;
	for (int y = 0; y < h; y++) memcpy(out + (size_t)y * (size_t)w, g->bitmap.buffer + y * g->bitmap.pitch, (size_t)w);
	metrics[0] = w;
	metrics[1] = h;
	metrics[2] = g->bitmap_left;
	metrics[3] = g->bitmap_top;
	return w * h;
}

// Ascent and descent in 26.6 pixels, unrounded, for CSS line boxes.
void murmur_font_metrics(int32_t face, int32_t size, int32_t *out, size_t len) {
	if (len < 2 || face < 0 || face >= nfaces || !f[face].ft) return;
	FT_Face ff = f[face].ft;
	out[0] = (int32_t)lround((double)ff->ascender * size / ff->units_per_EM);
	out[1] = (int32_t)lround(-(double)ff->descender * size / ff->units_per_EM);
}
