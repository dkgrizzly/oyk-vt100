/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 KR4OYK - David Kuder */

#ifndef OYK_VT_FONT_H
#define OYK_VT_FONT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OYK_VT_FONT_MAX_HEIGHT 16

typedef struct OykVtFont {
    const char* name;
    uint8_t width;      /* Cell width in pixels (e.g., 4 or 6) */
    uint8_t height;     /* Cell height in pixels (e.g., 8 or 10) */
    const uint8_t* ascii_rows;   /* 95 glyphs (0x20..0x7E), height bytes/glyph */
    const uint8_t* latin1_rows;  /* Optional 96 glyphs (0xA0..0xFF), or NULL */
} OykVtFont;

const OykVtFont* oyk_vt_font_4x8(void);
const OykVtFont* oyk_vt_font_6x10(void);

/* Map Unicode codepoint to 16-bit internal glyph ID (ASCII, Latin-1, or U+2500..U+259F). */
uint16_t oyk_vt_map_unicode(uint32_t codepoint);

/* Map 7-bit DEC Special Graphics (ESC ( 0) character to Unicode box/symbol glyph ID. */
uint16_t oyk_vt_map_dec_graphics(uint8_t ch);

/*
 * Fill out_rows[0 .. font->height - 1] with MSB-left pixel rows
 * (bit 7 = x=0, bit 6 = x=1, ..., bit (7 - x) = column x).
 * Box-drawing (0x2500..0x257F) and block/shade (0x2580..0x259F) extend across the full cell.
 */
void oyk_vt_font_lookup_glyph(const OykVtFont* font, uint16_t glyph, uint8_t* out_rows);

#ifdef __cplusplus
}
#endif

#endif /* OYK_VT_FONT_H */
