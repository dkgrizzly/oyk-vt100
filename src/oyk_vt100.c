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

#include "oyk_vt100.h"

#include <string.h>

static const uint32_t kAnsi16Rgb24[16] = {
    0x000000UL, /* 0: Black */
    0xAA0000UL, /* 1: Red */
    0x00AA00UL, /* 2: Green */
    0xAA5500UL, /* 3: Brown / Yellow */
    0x0000AAUL, /* 4: Blue */
    0xAA00AAUL, /* 5: Magenta */
    0x00AAAAUL, /* 6: Cyan */
    0xAAAAAAUL, /* 7: Light Gray */
    0x555555UL, /* 8: Dark Gray */
    0xFF5555UL, /* 9: Bright Red */
    0x55FF55UL, /* 10: Bright Green */
    0xFFFF55UL, /* 11: Bright Yellow */
    0x5555FFUL, /* 12: Bright Blue */
    0xFF55FFUL, /* 13: Bright Magenta */
    0x55FFFFUL, /* 14: Bright Cyan */
    0xFFFFFFUL  /* 15: Bright White */
};

static uint32_t xterm256_to_rgb24(uint8_t idx) {
    if (idx < 16U) {
        return kAnsi16Rgb24[idx];
    }
    if (idx < 232U) {
        uint8_t n = (uint8_t)(idx - 16U);
        uint8_t ri = (uint8_t)(n / 36U);
        uint8_t gi = (uint8_t)((n / 6U) % 6U);
        uint8_t bi = (uint8_t)(n % 6U);
        uint32_t r = ri ? (55UL + (uint32_t)ri * 40UL) : 0UL;
        uint32_t g = gi ? (55UL + (uint32_t)gi * 40UL) : 0UL;
        uint32_t b = bi ? (55UL + (uint32_t)bi * 40UL) : 0UL;
        return (r << 16) | (g << 8) | b;
    }
    {
        uint32_t v = 8UL + (uint32_t)(idx - 232U) * 10UL;
        return (v << 16) | (v << 8) | v;
    }
}

uint8_t oyk_vt100_quantize_rgb_to_16(uint8_t r, uint8_t g, uint8_t b) {
    uint8_t best_idx = 7U;
    uint32_t best_dist = 0xFFFFFFFFUL;
    uint8_t i;
    for (i = 0U; i < 16U; ++i) {
        uint32_t c = kAnsi16Rgb24[i];
        int32_t dr = (int32_t)r - (int32_t)((c >> 16) & 0xFFU);
        int32_t dg = (int32_t)g - (int32_t)((c >> 8) & 0xFFU);
        int32_t db = (int32_t)b - (int32_t)(c & 0xFFU);
        uint32_t d = (uint32_t)(dr * dr + dg * dg + db * db);
        if (d < best_dist) {
            best_dist = d;
            best_idx = i;
        }
    }
    return best_idx;
}

uint8_t oyk_vt100_quantize_rgb_to_256(uint8_t r, uint8_t g, uint8_t b) {
    uint8_t ri = (r < 48U) ? 0U : (r < 115U) ? 1U : (uint8_t)((r - 35U) / 40U);
    uint8_t gi = (g < 48U) ? 0U : (g < 115U) ? 1U : (uint8_t)((g - 35U) / 40U);
    uint8_t bi = (b < 48U) ? 0U : (b < 115U) ? 1U : (uint8_t)((b - 35U) / 40U);
    uint8_t cube_idx;
    uint32_t cube_rgb;
    uint32_t cube_dist;
    uint32_t gray_dist;
    uint8_t gray_idx;
    int32_t dr;
    int32_t dg;
    int32_t db;

    if (ri > 5U) ri = 5U;
    if (gi > 5U) gi = 5U;
    if (bi > 5U) bi = 5U;
    cube_idx = (uint8_t)(16U + ri * 36U + gi * 6U + bi);
    cube_rgb = xterm256_to_rgb24(cube_idx);
    dr = (int32_t)r - (int32_t)((cube_rgb >> 16) & 0xFFU);
    dg = (int32_t)g - (int32_t)((cube_rgb >> 8) & 0xFFU);
    db = (int32_t)b - (int32_t)(cube_rgb & 0xFFU);
    cube_dist = (uint32_t)(dr * dr + dg * dg + db * db);

    {
        uint16_t avg = (uint16_t)(((uint16_t)r + (uint16_t)g + (uint16_t)b) / 3U);
        int32_t gi_step = ((int32_t)avg - 8 + 5) / 10;
        uint32_t gv;
        if (gi_step < 0) gi_step = 0;
        if (gi_step > 23) gi_step = 23;
        gray_idx = (uint8_t)(232U + (uint8_t)gi_step);
        gv = (uint32_t)(8 + gi_step * 10);
        dr = (int32_t)r - (int32_t)gv;
        dg = (int32_t)g - (int32_t)gv;
        db = (int32_t)b - (int32_t)gv;
        gray_dist = (uint32_t)(dr * dr + dg * dg + db * db);
    }
    return (gray_dist < cube_dist) ? gray_idx : cube_idx;
}

uint8_t oyk_vt100_quantize_256_to_16(uint8_t idx) {
    uint32_t rgb = xterm256_to_rgb24(idx);
    if (idx < 16U) return idx;
    return oyk_vt100_quantize_rgb_to_16((uint8_t)((rgb >> 16) & 0xFFU),
                                        (uint8_t)((rgb >> 8) & 0xFFU),
                                        (uint8_t)(rgb & 0xFFU));
}

static oyk_vt_color_t make_4bit_color(uint8_t idx) {
#if OYK_VT_ENABLE_TRUECOLOR
    return OYK_VT_COLOR_MODE_4BIT | (uint32_t)(idx & 0x0FU);
#else
    return (uint8_t)(idx & 0x0FU);
#endif
}

static oyk_vt_color_t make_8bit_color(uint8_t idx) {
#if OYK_VT_ENABLE_TRUECOLOR
    return OYK_VT_COLOR_MODE_8BIT | (uint32_t)idx;
#elif OYK_VT_ENABLE_256COLOR
    return idx;
#else
    return oyk_vt100_quantize_256_to_16(idx);
#endif
}

static oyk_vt_color_t make_24bit_color(uint8_t r, uint8_t g, uint8_t b) {
#if OYK_VT_ENABLE_TRUECOLOR
    return OYK_VT_COLOR_MODE_24BIT | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
#elif OYK_VT_ENABLE_256COLOR
    return oyk_vt100_quantize_rgb_to_256(r, g, b);
#else
    return oyk_vt100_quantize_rgb_to_16(r, g, b);
#endif
}

uint32_t oyk_vt100_color_to_rgb24(oyk_vt_color_t c) {
#if OYK_VT_ENABLE_TRUECOLOR
    uint32_t mode = c & OYK_VT_COLOR_MODE_MASK;
    if (mode == OYK_VT_COLOR_MODE_24BIT) return c & 0x00FFFFFFUL;
    if (mode == OYK_VT_COLOR_MODE_8BIT)  return xterm256_to_rgb24((uint8_t)(c & 0xFFU));
    return kAnsi16Rgb24[c & 0x0FU];
#elif OYK_VT_ENABLE_256COLOR
    return xterm256_to_rgb24(c);
#else
    return kAnsi16Rgb24[c & 0x0FU];
#endif
}

static void mark_row_dirty(OykVt100* vt, int16_t row) {
    if (row >= 0 && row < vt->rows) {
        vt->dirty_rows[(unsigned)row >> 3] |= (uint8_t)(1U << ((unsigned)row & 7U));
    }
}

static int is_row_dirty(const OykVt100* vt, int16_t row) {
    if (row < 0 || row >= vt->rows) return 0;
    return (vt->dirty_rows[(unsigned)row >> 3] & (uint8_t)(1U << ((unsigned)row & 7U))) != 0U;
}

static void clear_all_dirty(OykVt100* vt) {
    memset(vt->dirty_rows, 0, sizeof(vt->dirty_rows));
}

static OykVtCell* row_ptr(OykVt100* vt, int16_t log_row) {
    return &vt->cells[(size_t)vt->row_map[log_row] * (size_t)OYK_VT_MAX_COLS];
}

static const OykVtCell* row_ptr_const(const OykVt100* vt, int16_t log_row) {
    return &vt->cells[(size_t)vt->row_map[log_row] * (size_t)OYK_VT_MAX_COLS];
}

static void clear_cell_range(OykVtCell* dst, int16_t count, const OykVt100* vt) {
    int16_t i;
    for (i = 0; i < count; ++i) {
        dst[i].glyph = ' ';
        dst[i].attr = vt->cur_attr;
        dst[i].fg = vt->cur_fg;
        dst[i].bg = vt->cur_bg;
        dst[i].flags = 0U;
    }
}

static void clear_lines(OykVt100* vt, int16_t start_line, int16_t end_line) {
    int16_t r;
    if (start_line < 0) start_line = 0;
    if (end_line >= vt->rows) end_line = (int16_t)(vt->rows - 1);
    for (r = start_line; r <= end_line; ++r) {
        clear_cell_range(row_ptr(vt, r), vt->cols, vt);
        mark_row_dirty(vt, r);
    }
}

static void reset_scroll_region(OykVt100* vt) {
    vt->scroll_top = 0;
    vt->scroll_bottom = vt->rows;
}

static void rotate_row_map(uint8_t* map, int16_t top, int16_t bottom, int16_t lines) {
    uint8_t tmp[OYK_VT_MAX_ROWS];
    int16_t span = (int16_t)(bottom - top);
    int16_t i;
    if (span <= 1 || lines == 0) return;

    if (lines > 0) {
        if (lines > span) lines = span;
        for (i = 0; i < lines; ++i) tmp[i] = map[top + i];
        for (i = 0; i < span - lines; ++i) map[top + i] = map[top + i + lines];
        for (i = 0; i < lines; ++i) map[top + span - lines + i] = tmp[i];
    } else {
        int16_t down = (int16_t)(-lines);
        if (down > span) down = span;
        for (i = 0; i < down; ++i) tmp[i] = map[bottom - down + i];
        for (i = span - 1; i >= down; --i) map[top + i] = map[top + i - down];
        for (i = 0; i < down; ++i) map[top + i] = tmp[i];
    }
}

static void scroll_region(OykVt100* vt, int16_t lines) {
    int16_t top = vt->scroll_top;
    int16_t bottom = vt->scroll_bottom;
    int16_t span;
    int16_t r;

    if (lines == 0) return;
    if (top < 0) top = 0;
    if (bottom > vt->rows) bottom = vt->rows;
    span = (int16_t)(bottom - top);
    if (span <= 0) return;

    if (lines > span) lines = span;
    if (-lines > span) lines = (int16_t)(-span);

    /* Accumulate pending full-screen scroll delta for optional hw_scroll */
    if (top == 0 && bottom == vt->rows && vt->view_rows == vt->rows && vt->pan_col == 0) {
        int32_t next_pend = (int32_t)vt->pending_hw_scroll + (int32_t)lines;
        if (next_pend > 32767) next_pend = 32767;
        if (next_pend < -32768) next_pend = -32768;
        vt->pending_hw_scroll = (int16_t)next_pend;
    } else {
        vt->pending_hw_scroll = 0;
        for (r = top; r < bottom; ++r) mark_row_dirty(vt, r);
    }

    rotate_row_map(vt->row_map, top, bottom, lines);

    if (lines > 0) {
        clear_lines(vt, (int16_t)(bottom - lines), (int16_t)(bottom - 1));
    } else {
        clear_lines(vt, top, (int16_t)(top + (-lines) - 1));
    }
}

static void clamp_cursor(OykVt100* vt) {
    int16_t min_y = vt->origin_mode ? vt->scroll_top : 0;
    int16_t max_y = vt->origin_mode ? (int16_t)(vt->scroll_bottom - 1) : (int16_t)(vt->rows - 1);
    if (max_y < min_y) max_y = min_y;
    if (vt->cursor_x < 0) vt->cursor_x = 0;
    if (vt->cursor_x >= vt->cols) vt->cursor_x = (int16_t)(vt->cols - 1);
    if (vt->cursor_y < min_y) vt->cursor_y = min_y;
    if (vt->cursor_y > max_y) vt->cursor_y = max_y;
}

static void move_cursor_rel(OykVt100* vt, int16_t dx, int16_t dy) {
    int16_t nx = (int16_t)(vt->cursor_x + dx);
    if (nx >= vt->cols) {
        if (vt->cursor_wrap) {
            dy = (int16_t)(dy + nx / vt->cols);
            vt->cursor_x = (int16_t)(nx % vt->cols);
        } else {
            vt->cursor_x = (int16_t)(vt->cols - 1);
        }
    } else if (nx < 0) {
        while (nx < 0) {
            nx = (int16_t)(nx + vt->cols);
            dy = (int16_t)(dy - 1);
        }
        vt->cursor_x = nx;
    } else {
        vt->cursor_x = nx;
    }

    if (dy != 0) {
        int16_t ny = (int16_t)(vt->cursor_y + dy);
        if (ny >= vt->scroll_bottom) {
            int16_t sc = (int16_t)(ny - vt->scroll_bottom + 1);
            vt->cursor_y = (int16_t)(vt->scroll_bottom - 1);
            scroll_region(vt, sc);
        } else if (ny < vt->scroll_top) {
            int16_t sc = (int16_t)(ny - vt->scroll_top);
            vt->cursor_y = vt->scroll_top;
            scroll_region(vt, sc);
        } else {
            vt->cursor_y = ny;
        }
    }
    vt->pending_newline = 0U;
}

static void put_glyph(OykVt100* vt, uint16_t glyph) {
    OykVtCell* row;
    if (vt->pending_newline) {
        vt->pending_newline = 0U;
        if (vt->cursor_wrap) {
            vt->cursor_x = 0;
            move_cursor_rel(vt, 0, 1);
        }
    }
    if (vt->cursor_y < 0 || vt->cursor_y >= vt->rows || vt->cursor_x < 0 || vt->cursor_x >= vt->cols) {
        clamp_cursor(vt);
    }
    row = row_ptr(vt, vt->cursor_y);
    row[vt->cursor_x].glyph = glyph;
    row[vt->cursor_x].attr = vt->cur_attr;
    row[vt->cursor_x].fg = vt->cur_fg;
    row[vt->cursor_x].bg = vt->cur_bg;
    row[vt->cursor_x].flags = 0U;
    mark_row_dirty(vt, vt->cursor_y);

    if (vt->cursor_x + 1 < vt->cols) {
        vt->cursor_x++;
    } else {
        vt->pending_newline = 1U;
    }
}

static void emit_reply(OykVt100* vt, const char* s) {
    if (vt->callbacks.on_reply && s) {
        vt->callbacks.on_reply(vt->callbacks.ctx, s, strlen(s));
    }
}

static void emit_cpr(OykVt100* vt) {
    char buf[32];
    int r = (int)vt->cursor_y + 1;
    int c = (int)vt->cursor_x + 1;
    int pos = 0;
    int tmp;
    char digits[8];
    int nd = 0;

    buf[pos++] = '\033';
    buf[pos++] = '[';
    tmp = r;
    do { digits[nd++] = (char)('0' + (tmp % 10)); tmp /= 10; } while (tmp > 0 && nd < 8);
    while (nd > 0) buf[pos++] = digits[--nd];
    buf[pos++] = ';';
    tmp = c;
    do { digits[nd++] = (char)('0' + (tmp % 10)); tmp /= 10; } while (tmp > 0 && nd < 8);
    while (nd > 0) buf[pos++] = digits[--nd];
    buf[pos++] = 'R';
    buf[pos] = '\0';
    emit_reply(vt, buf);
}

static void apply_sgr(OykVt100* vt) {
    uint8_t i = 0U;
    if (vt->narg == 0U) {
        vt->cur_fg = make_4bit_color(7U);
        vt->cur_bg = make_4bit_color(0U);
        vt->cur_attr = OYK_VT_ATTR_NORMAL;
        return;
    }
    while (i < vt->narg) {
        uint16_t p = vt->args[i];
        if ((p == 38U || p == 48U) && (uint8_t)(i + 1U) < vt->narg) {
            uint16_t mode = vt->args[i + 1U];
            if (mode == 5U && (uint8_t)(i + 2U) < vt->narg) {
                oyk_vt_color_t c = make_8bit_color((uint8_t)(vt->args[i + 2U] & 0xFFU));
                if (p == 38U) vt->cur_fg = c; else vt->cur_bg = c;
                i = (uint8_t)(i + 3U);
                continue;
            }
            if (mode == 2U && (uint8_t)(i + 4U) < vt->narg) {
                oyk_vt_color_t c = make_24bit_color((uint8_t)(vt->args[i + 2U] & 0xFFU),
                                                    (uint8_t)(vt->args[i + 3U] & 0xFFU),
                                                    (uint8_t)(vt->args[i + 4U] & 0xFFU));
                if (p == 38U) vt->cur_fg = c; else vt->cur_bg = c;
                i = (uint8_t)(i + 5U);
                continue;
            }
        }
        if (p == 0U) {
            vt->cur_fg = make_4bit_color(7U);
            vt->cur_bg = make_4bit_color(0U);
            vt->cur_attr = OYK_VT_ATTR_NORMAL;
        } else if (p == 1U) {
            vt->cur_attr |= OYK_VT_ATTR_BOLD;
        } else if (p == 2U) {
            vt->cur_attr |= OYK_VT_ATTR_DIM;
        } else if (p == 4U) {
            vt->cur_attr |= OYK_VT_ATTR_UNDERLINE;
        } else if (p == 5U) {
            vt->cur_attr |= OYK_VT_ATTR_BLINK;
        } else if (p == 7U) {
            vt->cur_attr |= OYK_VT_ATTR_INVERSE;
        } else if (p == 8U) {
            vt->cur_attr |= OYK_VT_ATTR_INVISIBLE;
        } else if (p == 22U) {
            vt->cur_attr &= (uint8_t)~(OYK_VT_ATTR_BOLD | OYK_VT_ATTR_DIM);
        } else if (p == 24U) {
            vt->cur_attr &= (uint8_t)~OYK_VT_ATTR_UNDERLINE;
        } else if (p == 25U) {
            vt->cur_attr &= (uint8_t)~OYK_VT_ATTR_BLINK;
        } else if (p == 27U) {
            vt->cur_attr &= (uint8_t)~OYK_VT_ATTR_INVERSE;
        } else if (p == 28U) {
            vt->cur_attr &= (uint8_t)~OYK_VT_ATTR_INVISIBLE;
        } else if (p >= 30U && p <= 37U) {
            vt->cur_fg = make_4bit_color((uint8_t)(p - 30U));
        } else if (p == 39U) {
            vt->cur_fg = make_4bit_color(7U);
        } else if (p >= 40U && p <= 47U) {
            vt->cur_bg = make_4bit_color((uint8_t)(p - 40U));
        } else if (p == 49U) {
            vt->cur_bg = make_4bit_color(0U);
        } else if (p >= 90U && p <= 97U) {
            vt->cur_fg = make_4bit_color((uint8_t)(8U + (p - 90U)));
        } else if (p >= 100U && p <= 107U) {
            vt->cur_bg = make_4bit_color((uint8_t)(8U + (p - 100U)));
        }
        i++;
    }
}

static void clear_line_cmd(OykVt100* vt, uint16_t mode) {
    OykVtCell* row = row_ptr(vt, vt->cursor_y);
    int16_t start = 0;
    int16_t end = vt->cols;
    if (mode == 0U) {
        start = vt->cursor_x;
    } else if (mode == 1U) {
        end = (int16_t)(vt->cursor_x + 1);
        if (end > vt->cols) end = vt->cols;
    }
    if (end > start) {
        clear_cell_range(&row[start], (int16_t)(end - start), vt);
        mark_row_dirty(vt, vt->cursor_y);
    }
}

static void insert_chars(OykVt100* vt, int16_t n) {
    OykVtCell* row = row_ptr(vt, vt->cursor_y);
    int16_t x;
    if (n <= 0) n = 1;
    if (n > vt->cols - vt->cursor_x) n = (int16_t)(vt->cols - vt->cursor_x);
    for (x = (int16_t)(vt->cols - 1); x >= vt->cursor_x + n; --x) {
        row[x] = row[x - n];
    }
    clear_cell_range(&row[vt->cursor_x], n, vt);
    mark_row_dirty(vt, vt->cursor_y);
}

static void delete_chars(OykVt100* vt, int16_t n) {
    OykVtCell* row = row_ptr(vt, vt->cursor_y);
    int16_t x;
    if (n <= 0) n = 1;
    if (n > vt->cols - vt->cursor_x) n = (int16_t)(vt->cols - vt->cursor_x);
    for (x = vt->cursor_x; x < vt->cols - n; ++x) {
        row[x] = row[x + n];
    }
    clear_cell_range(&row[vt->cols - n], n, vt);
    mark_row_dirty(vt, vt->cursor_y);
}

static void insert_delete_lines(OykVt100* vt, int16_t count, int is_delete) {
    int16_t saved_top = vt->scroll_top;
    if (vt->cursor_y < vt->scroll_top || vt->cursor_y >= vt->scroll_bottom) return;
    if (count <= 0) count = 1;
    vt->scroll_top = vt->cursor_y;
    scroll_region(vt, is_delete ? count : (int16_t)(-count));
    vt->scroll_top = saved_top;
    vt->cursor_x = 0;
}

static void exec_csi(OykVt100* vt, uint8_t ch) {
    uint16_t p0 = (vt->narg > 0U && vt->args[0] > 0U) ? vt->args[0] : 1U;
    uint16_t p0_zero = (vt->narg > 0U) ? vt->args[0] : 0U;
    switch (ch) {
        case 'A':
            vt->cursor_y = (int16_t)(vt->cursor_y - (int16_t)p0);
            vt->pending_newline = 0U;
            clamp_cursor(vt);
            break;
        case 'B':
            vt->cursor_y = (int16_t)(vt->cursor_y + (int16_t)p0);
            vt->pending_newline = 0U;
            clamp_cursor(vt);
            break;
        case 'C':
            vt->cursor_x = (int16_t)(vt->cursor_x + (int16_t)p0);
            vt->pending_newline = 0U;
            clamp_cursor(vt);
            break;
        case 'D':
            vt->cursor_x = (int16_t)(vt->cursor_x - (int16_t)p0);
            vt->pending_newline = 0U;
            clamp_cursor(vt);
            break;
        case 'G':
            vt->cursor_x = (int16_t)((int16_t)p0 - 1);
            vt->pending_newline = 0U;
            clamp_cursor(vt);
            break;
        case 'd':
            vt->cursor_y = (int16_t)((int16_t)p0 - 1);
            vt->pending_newline = 0U;
            clamp_cursor(vt);
            break;
        case 'f':
        case 'H': {
            int16_t r = (vt->narg >= 1U && vt->args[0] > 0U) ? (int16_t)(vt->args[0] - 1) : 0;
            int16_t c = (vt->narg >= 2U && vt->args[1] > 0U) ? (int16_t)(vt->args[1] - 1) : 0;
            vt->cursor_x = c;
            vt->cursor_y = vt->origin_mode ? (int16_t)(vt->scroll_top + r) : r;
            vt->pending_newline = 0U;
            clamp_cursor(vt);
            break;
        }
        case 'J':
            if (p0_zero == 0U) {
                clear_line_cmd(vt, 0U);
                if (vt->cursor_y + 1 < vt->rows) clear_lines(vt, (int16_t)(vt->cursor_y + 1), (int16_t)(vt->rows - 1));
            } else if (p0_zero == 1U) {
                if (vt->cursor_y > 0) clear_lines(vt, 0, (int16_t)(vt->cursor_y - 1));
                clear_line_cmd(vt, 1U);
            } else if (p0_zero == 2U || p0_zero == 3U) {
                clear_lines(vt, 0, (int16_t)(vt->rows - 1));
                reset_scroll_region(vt);
            }
            break;
        case 'K':
            clear_line_cmd(vt, p0_zero);
            break;
        case 'L':
            insert_delete_lines(vt, (int16_t)p0, 0);
            break;
        case 'M':
            insert_delete_lines(vt, (int16_t)p0, 1);
            break;
        case 'P':
            delete_chars(vt, (int16_t)p0);
            break;
        case '@':
            insert_chars(vt, (int16_t)p0);
            break;
        case 'X': {
            OykVtCell* row = row_ptr(vt, vt->cursor_y);
            int16_t cnt = (int16_t)p0;
            if (cnt > vt->cols - vt->cursor_x) cnt = (int16_t)(vt->cols - vt->cursor_x);
            if (cnt > 0) {
                clear_cell_range(&row[vt->cursor_x], cnt, vt);
                mark_row_dirty(vt, vt->cursor_y);
            }
            break;
        }
        case 'S':
            scroll_region(vt, (int16_t)p0);
            break;
        case 'T':
            scroll_region(vt, (int16_t)(-(int16_t)p0));
            break;
        case 'm':
            apply_sgr(vt);
            break;
        case 'r':
            if (vt->narg >= 2U && vt->args[0] >= 1U && vt->args[1] <= (uint16_t)vt->rows &&
                vt->args[0] < vt->args[1]) {
                vt->scroll_top = (int16_t)(vt->args[0] - 1U);
                vt->scroll_bottom = (int16_t)vt->args[1];
            } else {
                reset_scroll_region(vt);
            }
            vt->cursor_x = 0;
            vt->cursor_y = vt->origin_mode ? vt->scroll_top : 0;
            vt->pending_newline = 0U;
            break;
        case 's':
            vt->saved_x = vt->cursor_x;
            vt->saved_y = vt->cursor_y;
            vt->saved_fg = vt->cur_fg;
            vt->saved_bg = vt->cur_bg;
            vt->saved_attr = vt->cur_attr;
            break;
        case 'u':
            vt->cursor_x = vt->saved_x;
            vt->cursor_y = vt->saved_y;
            vt->cur_fg = vt->saved_fg;
            vt->cur_bg = vt->saved_bg;
            vt->cur_attr = vt->saved_attr;
            vt->pending_newline = 0U;
            clamp_cursor(vt);
            break;
        case 'n':
            if (p0_zero == 6U) emit_cpr(vt);
            else if (p0_zero == 5U) emit_reply(vt, "\033[0n");
            break;
        case 'c':
            if (p0_zero == 0U) emit_reply(vt, "\033[?1;2c");
            break;
        default:
            break;
    }
    vt->state = OYK_VT_STATE_IDLE;
}

static void exec_csi_dec(OykVt100* vt, uint8_t ch) {
    if (ch == 'h' || ch == 'l') {
        uint8_t on = (ch == 'h') ? 1U : 0U;
        uint8_t i;
        for (i = 0U; i < vt->narg; ++i) {
            switch (vt->args[i]) {
                case 6U:
                    vt->origin_mode = on;
                    vt->cursor_x = 0;
                    vt->cursor_y = on ? vt->scroll_top : 0;
                    break;
                case 7U:
                    vt->cursor_wrap = on;
                    break;
                case 25U:
                    vt->hide_cursor = on ? 0U : 1U;
                    break;
                case 1000U:
                case 1006U:
                    vt->enable_mouse = on;
                    break;
                default:
                    break;
            }
        }
    }
    vt->state = OYK_VT_STATE_IDLE;
}

static void clear_csi_args(OykVt100* vt) {
    uint8_t i;
    vt->narg = 0U;
    vt->seen_digit = 0U;
    for (i = 0U; i < OYK_VT_MAX_ARGS; ++i) vt->args[i] = 0U;
}

static void push_csi_arg_end(OykVt100* vt) {
    if (vt->seen_digit && vt->narg < OYK_VT_MAX_ARGS) {
        vt->narg++;
    }
    vt->seen_digit = 0U;
}

void oyk_vt100_init(OykVt100* vt, const OykVtFont* font, int16_t cols, int16_t rows,
                    const OykVtRenderer* renderer, const OykVtCallbacks* callbacks) {
    if (!vt) return;
    memset(vt, 0, sizeof(*vt));
    vt->font = font ? font : oyk_vt_font_4x8();
    vt->cols = (cols > 0 && cols <= OYK_VT_MAX_COLS) ? cols : OYK_VT_MAX_COLS;
    vt->rows = (rows > 0 && rows <= OYK_VT_MAX_ROWS) ? rows : OYK_VT_MAX_ROWS;
    vt->view_cols = vt->cols;
    vt->view_rows = vt->rows;
    if (renderer) vt->renderer = *renderer;
    if (callbacks) vt->callbacks = *callbacks;
    oyk_vt100_reset(vt);
}

void oyk_vt100_reset(OykVt100* vt) {
    int16_t r;
    if (!vt) return;
    vt->cur_fg = make_4bit_color(7U);
    vt->cur_bg = make_4bit_color(0U);
    vt->cur_attr = OYK_VT_ATTR_NORMAL;
    vt->saved_fg = vt->cur_fg;
    vt->saved_bg = vt->cur_bg;
    vt->saved_attr = vt->cur_attr;
    vt->cursor_x = 0;
    vt->cursor_y = 0;
    vt->saved_x = 0;
    vt->saved_y = 0;
    vt->prev_cursor_visible = 0U;
    vt->cursor_wrap = 1U;
    vt->origin_mode = 0U;
    vt->hide_cursor = 0U;
    vt->enable_mouse = 0U;
    vt->g0_dec_graphics = 0U;
    vt->pending_newline = 0U;
    vt->state = OYK_VT_STATE_IDLE;
    vt->pending_hw_scroll = 0;
    vt->shadow_valid = 0U;
    clear_csi_args(vt);
    for (r = 0; r < OYK_VT_MAX_ROWS; ++r) {
        vt->row_map[r] = (uint8_t)r;
        vt->prev_row_map[r] = (uint8_t)r;
    }
    reset_scroll_region(vt);
    clear_lines(vt, 0, (int16_t)(vt->rows - 1));
}

void oyk_vt100_resize(OykVt100* vt, int16_t cols, int16_t rows) {
    if (!vt) return;
    if (cols < 1) cols = 1;
    if (cols > OYK_VT_MAX_COLS) cols = OYK_VT_MAX_COLS;
    if (rows < 1) rows = 1;
    if (rows > OYK_VT_MAX_ROWS) rows = OYK_VT_MAX_ROWS;
    vt->cols = cols;
    vt->rows = rows;
    if (vt->view_cols > vt->cols || vt->view_cols <= 0) vt->view_cols = vt->cols;
    if (vt->view_rows > vt->rows || vt->view_rows <= 0) vt->view_rows = vt->rows;
    if (vt->pan_col + vt->view_cols > vt->cols) {
        vt->pan_col = (vt->cols > vt->view_cols) ? (int16_t)(vt->cols - vt->view_cols) : 0;
    }
    reset_scroll_region(vt);
    clamp_cursor(vt);
    oyk_vt100_invalidate_all(vt);
}

void oyk_vt100_set_font(OykVt100* vt, const OykVtFont* font) {
    if (!vt || !font) return;
    vt->font = font;
    oyk_vt100_invalidate_all(vt);
}

void oyk_vt100_set_viewport(OykVt100* vt, int16_t view_cols, int16_t view_rows, int16_t pan_col) {
    if (!vt) return;
    vt->view_cols = (view_cols > 0 && view_cols <= vt->cols) ? view_cols : vt->cols;
    vt->view_rows = (view_rows > 0 && view_rows <= vt->rows) ? view_rows : vt->rows;
    if (pan_col < 0) pan_col = 0;
    if (pan_col + vt->view_cols > vt->cols) pan_col = (int16_t)(vt->cols - vt->view_cols);
    vt->pan_col = pan_col;
    oyk_vt100_invalidate_all(vt);
}

void oyk_vt100_set_renderer(OykVt100* vt, const OykVtRenderer* renderer) {
    if (!vt) return;
    if (renderer) vt->renderer = *renderer;
    else memset(&vt->renderer, 0, sizeof(vt->renderer));
    oyk_vt100_invalidate_all(vt);
}

void oyk_vt100_set_callbacks(OykVt100* vt, const OykVtCallbacks* callbacks) {
    if (!vt) return;
    if (callbacks) vt->callbacks = *callbacks;
    else memset(&vt->callbacks, 0, sizeof(vt->callbacks));
}

void oyk_vt100_invalidate_all(OykVt100* vt) {
    int16_t r;
    if (!vt) return;
    vt->shadow_valid = 0U;
    vt->pending_hw_scroll = 0;
    for (r = 0; r < vt->rows; ++r) mark_row_dirty(vt, r);
}

void oyk_vt100_write_byte(OykVt100* vt, uint8_t ch) {
    if (!vt) return;

    if (vt->state == OYK_VT_STATE_UTF8_2 || vt->state == OYK_VT_STATE_UTF8_3 || vt->state == OYK_VT_STATE_UTF8_4) {
        if ((ch & 0xC0U) == 0x80U) {
            vt->utfchar = (vt->utfchar << 6) | (uint32_t)(ch & 0x3FU);
            vt->utfrem--;
            if (vt->utfrem == 0U) {
                vt->state = OYK_VT_STATE_IDLE;
                put_glyph(vt, oyk_vt_map_unicode(vt->utfchar));
            }
            return;
        }
        vt->state = OYK_VT_STATE_IDLE;
        /* Fall through and process non-continuation byte normally */
    }

    switch (vt->state) {
        case OYK_VT_STATE_IDLE:
            if (ch == 0x1BU) {
                vt->state = OYK_VT_STATE_ESCAPE;
            } else if (ch == '\r') {
                vt->cursor_x = 0;
                vt->pending_newline = 0U;
            } else if (ch == '\n' || ch == 0x0BU || ch == 0x0CU) {
                move_cursor_rel(vt, 0, 1);
            } else if (ch == '\b') {
                vt->pending_newline = 0U;
                if (vt->cursor_x > 0) vt->cursor_x--;
            } else if (ch == 0x7FU) {
                vt->pending_newline = 0U;
                if (vt->cursor_x > 0) vt->cursor_x--;
                {
                    OykVtCell* row = row_ptr(vt, vt->cursor_y);
                    clear_cell_range(&row[vt->cursor_x], 1, vt);
                    mark_row_dirty(vt, vt->cursor_y);
                }
            } else if (ch == '\t') {
                int16_t next_tab = (int16_t)(((vt->cursor_x / 8) + 1) * 8);
                if (next_tab >= vt->cols) next_tab = (int16_t)(vt->cols - 1);
                while (vt->cursor_x < next_tab) put_glyph(vt, ' ');
            } else if (ch == 0x07U) {
                if (vt->callbacks.on_bel) vt->callbacks.on_bel(vt->callbacks.ctx);
            } else if (ch == 0x0EU || ch == 0x0FU) {
                vt->g0_dec_graphics = (ch == 0x0EU) ? 1U : 0U;
#if OYK_VT_ENABLE_UTF8
            } else if ((ch & 0xF8U) == 0xF0U) {
                vt->utfchar = ch & 0x07U;
                vt->utfrem = 3U;
                vt->state = OYK_VT_STATE_UTF8_4;
            } else if ((ch & 0xF0U) == 0xE0U) {
                vt->utfchar = ch & 0x0FU;
                vt->utfrem = 2U;
                vt->state = OYK_VT_STATE_UTF8_3;
            } else if ((ch & 0xE0U) == 0xC0U) {
                vt->utfchar = ch & 0x1FU;
                vt->utfrem = 1U;
                vt->state = OYK_VT_STATE_UTF8_2;
#endif
            } else if (ch >= 0x20U && ch <= 0x7EU) {
#if OYK_VT_ENABLE_DEC_GRAPHICS
                uint16_t g = vt->g0_dec_graphics ? oyk_vt_map_dec_graphics(ch) : (uint16_t)ch;
#else
                uint16_t g = (uint16_t)ch;
#endif
                put_glyph(vt, g);
            } else if (ch >= 0xA0U) {
                put_glyph(vt, (uint16_t)ch);
            }
            break;

        case OYK_VT_STATE_ESCAPE:
            if (ch == '[') {
                clear_csi_args(vt);
                vt->state = OYK_VT_STATE_CSI;
            } else if (ch == '(') {
                vt->state = OYK_VT_STATE_ESC_G0;
            } else if (ch == ')') {
                vt->state = OYK_VT_STATE_ESC_G1;
            } else if (ch == '#') {
                vt->state = OYK_VT_STATE_ESC_HASH;
            } else if (ch == 'D') {
                move_cursor_rel(vt, 0, 1);
                vt->state = OYK_VT_STATE_IDLE;
            } else if (ch == 'M') {
                move_cursor_rel(vt, 0, -1);
                vt->state = OYK_VT_STATE_IDLE;
            } else if (ch == 'E') {
                vt->cursor_x = 0;
                move_cursor_rel(vt, 0, 1);
                vt->state = OYK_VT_STATE_IDLE;
            } else if (ch == '7' || ch == 's') {
                vt->saved_x = vt->cursor_x;
                vt->saved_y = vt->cursor_y;
                vt->saved_fg = vt->cur_fg;
                vt->saved_bg = vt->cur_bg;
                vt->saved_attr = vt->cur_attr;
                vt->state = OYK_VT_STATE_IDLE;
            } else if (ch == '8' || ch == 'u') {
                vt->cursor_x = vt->saved_x;
                vt->cursor_y = vt->saved_y;
                vt->cur_fg = vt->saved_fg;
                vt->cur_bg = vt->saved_bg;
                vt->cur_attr = vt->saved_attr;
                clamp_cursor(vt);
                vt->state = OYK_VT_STATE_IDLE;
            } else if (ch == 'Z') {
                emit_reply(vt, "\033[?1;2c");
                vt->state = OYK_VT_STATE_IDLE;
            } else if (ch == 'c') {
                oyk_vt100_reset(vt);
            } else if (ch != 0x1BU) {
                vt->state = OYK_VT_STATE_IDLE;
            }
            break;

        case OYK_VT_STATE_CSI:
        case OYK_VT_STATE_CSI_DEC:
            if (ch >= '0' && ch <= '9') {
                if (vt->narg < OYK_VT_MAX_ARGS) {
                    uint32_t v = (uint32_t)vt->args[vt->narg] * 10UL + (uint32_t)(ch - '0');
                    vt->args[vt->narg] = (v > 65535UL) ? 65535U : (uint16_t)v;
                    vt->seen_digit = 1U;
                }
            } else if (ch == ';') {
                if (!vt->seen_digit && vt->narg < OYK_VT_MAX_ARGS) {
                    vt->args[vt->narg++] = 0U;
                } else {
                    push_csi_arg_end(vt);
                }
            } else if (ch == '?' && vt->state == OYK_VT_STATE_CSI && vt->narg == 0U && !vt->seen_digit) {
                vt->state = OYK_VT_STATE_CSI_DEC;
            } else if (ch == 0x1BU) {
                vt->state = OYK_VT_STATE_ESCAPE;
            } else if (ch < 0x20U) {
                /* ignore embedded control characters inside sequence */
            } else {
                push_csi_arg_end(vt);
                if (vt->state == OYK_VT_STATE_CSI_DEC) exec_csi_dec(vt, ch);
                else exec_csi(vt, ch);
            }
            break;

        case OYK_VT_STATE_ESC_G0:
            vt->g0_dec_graphics = (ch == '0') ? 1U : 0U;
            vt->state = OYK_VT_STATE_IDLE;
            break;

        case OYK_VT_STATE_ESC_G1:
            vt->state = OYK_VT_STATE_IDLE;
            break;

        case OYK_VT_STATE_ESC_HASH:
            if (ch == '8') {
                int16_t r;
                int16_t c;
                for (r = 0; r < vt->rows; ++r) {
                    OykVtCell* row = row_ptr(vt, r);
                    for (c = 0; c < vt->cols; ++c) {
                        row[c].glyph = 'E';
                        row[c].attr = OYK_VT_ATTR_NORMAL;
                        row[c].fg = vt->cur_fg;
                        row[c].bg = vt->cur_bg;
                    }
                    mark_row_dirty(vt, r);
                }
            }
            vt->state = OYK_VT_STATE_IDLE;
            break;

        default:
            vt->state = OYK_VT_STATE_IDLE;
            break;
    }
}

void oyk_vt100_write(OykVt100* vt, const void* data, size_t len) {
    const uint8_t* p = (const uint8_t*)data;
    size_t i;
    if (!vt || !p) return;
    for (i = 0; i < len; ++i) {
        oyk_vt100_write_byte(vt, p[i]);
    }
}

void oyk_vt100_resolve_cell_rgb(const OykVt100* vt, const OykVtCell* cell,
                                uint32_t* out_fg_rgb24, uint32_t* out_bg_rgb24) {
    uint32_t fg;
    uint32_t bg;
    (void)vt;
    if (!cell) return;
    fg = oyk_vt100_color_to_rgb24(cell->fg);
    bg = oyk_vt100_color_to_rgb24(cell->bg);
    if ((cell->attr & OYK_VT_ATTR_BOLD) && !OYK_VT_ENABLE_TRUECOLOR && cell->fg < 8U) {
        fg = kAnsi16Rgb24[cell->fg + 8U];
    }
    if (cell->attr & OYK_VT_ATTR_INVERSE) {
        uint32_t t = fg;
        fg = bg;
        bg = t;
    }
    if (cell->attr & OYK_VT_ATTR_INVISIBLE) {
        fg = bg;
    }
    if (out_fg_rgb24) *out_fg_rgb24 = fg;
    if (out_bg_rgb24) *out_bg_rgb24 = bg;
}

static int cells_equal(const OykVtCell* a, const OykVtCell* b) {
    return a->glyph == b->glyph &&
           a->attr == b->attr &&
           a->fg == b->fg &&
           a->bg == b->bg &&
           a->flags == b->flags;
}

static void draw_single_cell(OykVt100* vt, int16_t vx, int16_t vy,
                             const OykVtCell* cell, uint8_t force_attr) {
    uint8_t rows_buf[OYK_VT_FONT_MAX_HEIGHT];
    OykVtCell effective = *cell;
    uint32_t fg_rgb;
    uint32_t bg_rgb;
    uint16_t px = (uint16_t)(vx * (int16_t)vt->font->width);
    uint16_t py = (uint16_t)(vy * (int16_t)vt->font->height);
    effective.attr ^= force_attr;
    oyk_vt100_resolve_cell_rgb(vt, &effective, &fg_rgb, &bg_rgb);
    if (effective.glyph == ' ' && (effective.attr & OYK_VT_ATTR_UNDERLINE) == 0U && vt->renderer.fill_rect) {
        vt->renderer.fill_rect(vt->renderer.ctx, px, py, vt->font->width, vt->font->height, bg_rgb);
        vt->stats.rect_fills++;
    } else if (vt->renderer.blit_glyph) {
        oyk_vt_font_lookup_glyph(vt->font, effective.glyph, rows_buf);
        vt->renderer.blit_glyph(vt->renderer.ctx, px, py, effective.glyph, rows_buf,
                                vt->font->width, vt->font->height, fg_rgb, bg_rgb, effective.attr);
        vt->stats.glyph_writes++;
    }
}

void oyk_vt100_flush(OykVt100* vt) {
    const OykVtFont* font;
    uint8_t glyph_rows[OYK_VT_FONT_MAX_HEIGHT];
    int16_t vy;
    int16_t vx;
    int did_hw_scroll = 0;
    int can_hw_scroll = 0;
    int prev_cursor_erased = 0;
    int cursor_cell_touched = 0;
    int cursor_vis;
    int16_t cursor_vx;
    int16_t cursor_vy;

    if (!vt || !vt->font) return;
    font = vt->font;

    cursor_vx = (int16_t)(vt->cursor_x - vt->pan_col);
    cursor_vy = vt->cursor_y;
    cursor_vis = (!vt->hide_cursor && cursor_vx >= 0 && cursor_vx < vt->view_cols &&
                  cursor_vy >= 0 && cursor_vy < vt->view_rows) ? 1 : 0;
    can_hw_scroll = (vt->shadow_valid && vt->pending_hw_scroll != 0 && vt->renderer.hw_scroll &&
                     vt->pan_col == 0 && vt->view_cols == vt->cols && vt->view_rows == vt->rows &&
                     vt->pending_hw_scroll > -vt->rows && vt->pending_hw_scroll < vt->rows) ? 1 : 0;

    /* Erase previously drawn cursor only if cursor moved, hid, scrolled, or full invalidation occurred */
    if (vt->prev_cursor_visible &&
        (!vt->shadow_valid || !cursor_vis || can_hw_scroll ||
         vt->prev_cursor_x != vt->cursor_x || vt->prev_cursor_y != vt->cursor_y)) {
        if (vt->shadow_valid) {
            int16_t ovx = (int16_t)(vt->prev_cursor_x - vt->pan_col);
            int16_t ovy = vt->prev_cursor_y;
            if (ovx >= 0 && ovx < vt->view_cols && ovy >= 0 && ovy < vt->view_rows) {
                const OykVtCell* cur = &vt->prev_cells[(size_t)vt->prev_row_map[ovy] * (size_t)OYK_VT_MAX_COLS + (size_t)(vt->pan_col + ovx)];
                if (vt->renderer.draw_cursor) {
                    uint32_t fg;
                    uint32_t bg;
                    oyk_vt100_resolve_cell_rgb(vt, cur, &fg, &bg);
                    vt->renderer.draw_cursor(vt->renderer.ctx,
                                             (uint16_t)(ovx * (int16_t)font->width),
                                             (uint16_t)(ovy * (int16_t)font->height),
                                             font->width, font->height, cur, fg, bg, 0);
                } else {
                    draw_single_cell(vt, ovx, ovy, cur, 0U);
                }
            }
        }
        vt->prev_cursor_visible = 0U;
        prev_cursor_erased = 1;
    }

    if (can_hw_scroll) {
        if (vt->renderer.hw_scroll(vt->renderer.ctx, vt->pending_hw_scroll, font->height)) {
            rotate_row_map(vt->prev_row_map, 0, vt->rows, vt->pending_hw_scroll);
            vt->stats.hw_scrolls++;
            did_hw_scroll = 1;
        }
    }
    vt->pending_hw_scroll = 0;

    for (vy = 0; vy < vt->view_rows; ++vy) {
        const OykVtCell* src_row = row_ptr_const(vt, vy);
        OykVtCell* sh_row = &vt->prev_cells[(size_t)vt->prev_row_map[vy] * (size_t)OYK_VT_MAX_COLS];
        if (vt->shadow_valid && !did_hw_scroll && !is_row_dirty(vt, vy)) {
            vt->stats.skipped_unchanged += (uint32_t)vt->view_cols;
            continue;
        }

        vx = 0;
        while (vx < vt->view_cols) {
            int16_t lc = (int16_t)(vt->pan_col + vx);
            const OykVtCell* cell = &src_row[lc];
            if (vt->shadow_valid && cells_equal(cell, &sh_row[lc])) {
                vt->stats.skipped_unchanged++;
                vx++;
                continue;
            }

            /* Coalesce contiguous changed blank cells with identical rendered background */
            if (cell->glyph == ' ' && (cell->attr & OYK_VT_ATTR_UNDERLINE) == 0U && vt->renderer.fill_rect) {
                uint32_t run_fg;
                uint32_t run_bg;
                int16_t run_len = 0;
                oyk_vt100_resolve_cell_rgb(vt, cell, &run_fg, &run_bg);
                (void)run_fg;
                while ((vx + run_len) < vt->view_cols) {
                    int16_t nlc = (int16_t)(vt->pan_col + vx + run_len);
                    const OykVtCell* nc = &src_row[nlc];
                    uint32_t nfg;
                    uint32_t nbg;
                    if (vt->shadow_valid && cells_equal(nc, &sh_row[nlc])) break;
                    if (nc->glyph != ' ' || (nc->attr & OYK_VT_ATTR_UNDERLINE) != 0U) break;
                    oyk_vt100_resolve_cell_rgb(vt, nc, &nfg, &nbg);
                    (void)nfg;
                    if (nbg != run_bg) break;
                    sh_row[nlc] = *nc;
                    vt->stats.cells_redrawn++;
                    if (cursor_vis && vy == cursor_vy && (vx + run_len) == cursor_vx) {
                        cursor_cell_touched = 1;
                    }
                    run_len++;
                }
                vt->renderer.fill_rect(vt->renderer.ctx,
                                       (uint16_t)(vx * (int16_t)font->width),
                                       (uint16_t)(vy * (int16_t)font->height),
                                       (uint16_t)(run_len * (int16_t)font->width),
                                       font->height,
                                       run_bg);
                vt->stats.rect_fills++;
                vx = (int16_t)(vx + run_len);
            } else {
                uint32_t fg_rgb;
                uint32_t bg_rgb;
                oyk_vt100_resolve_cell_rgb(vt, cell, &fg_rgb, &bg_rgb);
                if (vt->renderer.blit_glyph) {
                    oyk_vt_font_lookup_glyph(font, cell->glyph, glyph_rows);
                    vt->renderer.blit_glyph(vt->renderer.ctx,
                                            (uint16_t)(vx * (int16_t)font->width),
                                            (uint16_t)(vy * (int16_t)font->height),
                                            cell->glyph, glyph_rows,
                                            font->width, font->height,
                                            fg_rgb, bg_rgb, cell->attr);
                    vt->stats.glyph_writes++;
                }
                sh_row[lc] = *cell;
                vt->stats.cells_redrawn++;
                if (cursor_vis && vy == cursor_vy && vx == cursor_vx) {
                    cursor_cell_touched = 1;
                }
                vx++;
            }
        }
    }

    vt->shadow_valid = 1U;
    clear_all_dirty(vt);

    if (cursor_vis && (!vt->prev_cursor_visible || prev_cursor_erased || cursor_cell_touched)) {
        const OykVtCell* cur = oyk_vt100_cell_at(vt, vt->cursor_y, vt->cursor_x);
        if (vt->renderer.draw_cursor) {
            uint32_t fg;
            uint32_t bg;
            oyk_vt100_resolve_cell_rgb(vt, cur, &fg, &bg);
            vt->renderer.draw_cursor(vt->renderer.ctx,
                                     (uint16_t)(cursor_vx * (int16_t)font->width),
                                     (uint16_t)(cursor_vy * (int16_t)font->height),
                                     font->width, font->height, cur, fg, bg, 1);
        } else {
            draw_single_cell(vt, cursor_vx, cursor_vy, cur, OYK_VT_ATTR_INVERSE);
        }
        vt->prev_cursor_x = vt->cursor_x;
        vt->prev_cursor_y = vt->cursor_y;
        vt->prev_cursor_visible = 1U;
    }
}

const OykVtCell* oyk_vt100_cell_at(const OykVt100* vt, int16_t row, int16_t col) {
    if (!vt || row < 0 || row >= vt->rows || col < 0 || col >= vt->cols) return NULL;
    return &row_ptr_const(vt, row)[col];
}

void oyk_vt100_reset_stats(OykVt100* vt) {
    if (!vt) return;
    memset(&vt->stats, 0, sizeof(vt->stats));
}

const OykVtStats* oyk_vt100_stats(const OykVt100* vt) {
    return vt ? &vt->stats : NULL;
}

size_t oyk_vt100_state_bytes(void) {
    return sizeof(OykVt100);
}
