/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Copyright (C) 2014 Martin K. Schroder <info@fortmax.se>
 *   Original avr-vt100 / FORTMAX kernel VT100 implementation
 * Copyright (C) 2019 Skip Hansen
 *   Panologic extensions (256-color, 24-bit color, UTF-8)
 * Copyright (C) 2026 KR4OYK - David Kuder
 *   Standalone C99 embedded VT100 library with compile-time color switches,
 *   O(1) row-map scrolling, shadow-diff minimal writes, and 4x8 / 6x10 fonts
 */

#ifndef OYK_VT100_H
#define OYK_VT100_H

#include "oyk_vt_font.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef OYK_VT_ENABLE_256COLOR
#define OYK_VT_ENABLE_256COLOR 1
#endif

#ifndef OYK_VT_ENABLE_TRUECOLOR
#define OYK_VT_ENABLE_TRUECOLOR 0
#endif

#ifndef OYK_VT_ENABLE_UTF8
#define OYK_VT_ENABLE_UTF8 1
#endif

#ifndef OYK_VT_ENABLE_DEC_GRAPHICS
#define OYK_VT_ENABLE_DEC_GRAPHICS 1
#endif

#ifndef OYK_VT_MAX_COLS
#define OYK_VT_MAX_COLS 80
#endif

#ifndef OYK_VT_MAX_ROWS
#define OYK_VT_MAX_ROWS 48
#endif

#define OYK_VT_MAX_ARGS 16
#define OYK_VT_MAX_CELLS (OYK_VT_MAX_COLS * OYK_VT_MAX_ROWS)

#define OYK_VT_ATTR_NORMAL    0x00U
#define OYK_VT_ATTR_BOLD      0x01U
#define OYK_VT_ATTR_DIM       0x02U
#define OYK_VT_ATTR_UNDERLINE 0x04U
#define OYK_VT_ATTR_BLINK     0x08U
#define OYK_VT_ATTR_INVERSE   0x10U
#define OYK_VT_ATTR_INVISIBLE 0x20U

#define OYK_VT_CFLAG_24BIT_FG 0x01U
#define OYK_VT_CFLAG_24BIT_BG 0x02U

typedef enum OykVtState {
    OYK_VT_STATE_IDLE = 0,
    OYK_VT_STATE_ESCAPE,
    OYK_VT_STATE_CSI,
    OYK_VT_STATE_CSI_DEC,
    OYK_VT_STATE_ESC_HASH,
    OYK_VT_STATE_ESC_G0,
    OYK_VT_STATE_ESC_G1,
    OYK_VT_STATE_UTF8_2,
    OYK_VT_STATE_UTF8_3,
    OYK_VT_STATE_UTF8_4
} OykVtState;

#if OYK_VT_ENABLE_TRUECOLOR
#define OYK_VT_COLOR_MODE_MASK  0xFF000000UL
#define OYK_VT_COLOR_MODE_4BIT  0x04000000UL
#define OYK_VT_COLOR_MODE_8BIT  0x08000000UL
#define OYK_VT_COLOR_MODE_24BIT 0x18000000UL
typedef uint32_t oyk_vt_color_t;
#else
typedef uint8_t oyk_vt_color_t;
#endif

typedef struct OykVtCell {
    oyk_vt_color_t fg;
    oyk_vt_color_t bg;
    uint16_t glyph;
    uint8_t attr;
    uint8_t flags;
} OykVtCell;

typedef struct OykVtRenderer {
    void* ctx;
    void (*fill_rect)(void* ctx, uint16_t px, uint16_t py, uint16_t pw, uint16_t ph, uint32_t bg_rgb24);
    void (*blit_glyph)(void* ctx, uint16_t px, uint16_t py, uint16_t glyph,
                       const uint8_t* rows, uint8_t w, uint8_t h,
                       uint32_t fg_rgb24, uint32_t bg_rgb24, uint8_t attr);
    /* Optional: scroll full hardware display vertically by delta_rows (>0 up, <0 down). Return non-zero if handled. */
    int  (*hw_scroll)(void* ctx, int16_t delta_rows, uint16_t cell_h);
    void (*draw_cursor)(void* ctx, uint16_t px, uint16_t py, uint8_t w, uint8_t h,
                        const OykVtCell* cell, uint32_t fg_rgb24, uint32_t bg_rgb24, int visible);
} OykVtRenderer;

typedef struct OykVtCallbacks {
    void* ctx;
    void (*on_reply)(void* ctx, const char* data, size_t len);
    void (*on_bel)(void* ctx);
} OykVtCallbacks;

typedef struct OykVtStats {
    uint32_t glyph_writes;
    uint32_t rect_fills;
    uint32_t hw_scrolls;
    uint32_t skipped_unchanged;
    uint32_t cells_redrawn;
} OykVtStats;

typedef struct OykVt100 {
    const OykVtFont* font;
    OykVtRenderer renderer;
    OykVtCallbacks callbacks;

    int16_t cols;
    int16_t rows;
    int16_t view_cols;
    int16_t view_rows;
    int16_t pan_col;

    int16_t cursor_x;
    int16_t cursor_y;
    int16_t saved_x;
    int16_t saved_y;
    int16_t scroll_top;
    int16_t scroll_bottom; /* exclusive row index */

    int16_t prev_cursor_x;
    int16_t prev_cursor_y;
    uint8_t prev_cursor_visible;

    uint8_t cursor_wrap;
    uint8_t origin_mode;
    uint8_t hide_cursor;
    uint8_t enable_mouse;
    uint8_t g0_dec_graphics;
    uint8_t pending_newline;

    oyk_vt_color_t cur_fg;
    oyk_vt_color_t cur_bg;
    uint8_t cur_attr;
    oyk_vt_color_t saved_fg;
    oyk_vt_color_t saved_bg;
    uint8_t saved_attr;

    OykVtState state;
    uint8_t narg;
    uint16_t args[OYK_VT_MAX_ARGS];
    uint8_t seen_digit;
    uint32_t utfchar;
    uint8_t utfrem;

    int16_t pending_hw_scroll;
    uint8_t row_map[OYK_VT_MAX_ROWS];
    uint8_t prev_row_map[OYK_VT_MAX_ROWS];
    uint8_t dirty_rows[(OYK_VT_MAX_ROWS + 7) / 8];
    uint8_t shadow_valid;

    OykVtCell cells[OYK_VT_MAX_CELLS];
    OykVtCell prev_cells[OYK_VT_MAX_CELLS];
    OykVtStats stats;
} OykVt100;

void oyk_vt100_init(OykVt100* vt, const OykVtFont* font, int16_t cols, int16_t rows,
                    const OykVtRenderer* renderer, const OykVtCallbacks* callbacks);
void oyk_vt100_reset(OykVt100* vt);
void oyk_vt100_resize(OykVt100* vt, int16_t cols, int16_t rows);
void oyk_vt100_set_font(OykVt100* vt, const OykVtFont* font);
void oyk_vt100_set_viewport(OykVt100* vt, int16_t view_cols, int16_t view_rows, int16_t pan_col);
void oyk_vt100_set_renderer(OykVt100* vt, const OykVtRenderer* renderer);
void oyk_vt100_set_callbacks(OykVt100* vt, const OykVtCallbacks* callbacks);

void oyk_vt100_write_byte(OykVt100* vt, uint8_t ch);
void oyk_vt100_write(OykVt100* vt, const void* data, size_t len);
void oyk_vt100_invalidate_all(OykVt100* vt);
void oyk_vt100_flush(OykVt100* vt);

const OykVtCell* oyk_vt100_cell_at(const OykVt100* vt, int16_t row, int16_t col);
void oyk_vt100_resolve_cell_rgb(const OykVt100* vt, const OykVtCell* cell,
                                uint32_t* out_fg_rgb24, uint32_t* out_bg_rgb24);
uint32_t oyk_vt100_color_to_rgb24(oyk_vt_color_t c);
uint8_t oyk_vt100_quantize_rgb_to_16(uint8_t r, uint8_t g, uint8_t b);
uint8_t oyk_vt100_quantize_rgb_to_256(uint8_t r, uint8_t g, uint8_t b);
uint8_t oyk_vt100_quantize_256_to_16(uint8_t idx);
void oyk_vt100_reset_stats(OykVt100* vt);
const OykVtStats* oyk_vt100_stats(const OykVt100* vt);
size_t oyk_vt100_state_bytes(void);

#ifdef __cplusplus
}
#endif

#endif /* OYK_VT100_H */
