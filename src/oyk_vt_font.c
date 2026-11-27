/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 KR4OYK - David Kuder */

#include "oyk_vt_font.h"

#include <stddef.h>
#include <string.h>

/* Edge weight encoding per direction: 0 = none, 1 = single, 2 = double */
#define BOX_U(n) ((uint16_t)((n) & 3U))
#define BOX_R(n) ((uint16_t)(((n) & 3U) << 2))
#define BOX_D(n) ((uint16_t)(((n) & 3U) << 4))
#define BOX_L(n) ((uint16_t)(((n) & 3U) << 6))

static uint16_t lookup_box_mask(uint16_t glyph) {
    switch (glyph) {
        case 0x2500: case 0x2501: case 0x2504: case 0x2505: case 0x2508: case 0x2509:
            return BOX_L(1) | BOX_R(1);
        case 0x2502: case 0x2503: case 0x2506: case 0x2507: case 0x250A: case 0x250B:
            return BOX_U(1) | BOX_D(1);
        case 0x250C: case 0x250D: case 0x250E: case 0x250F: case 0x256D:
            return BOX_D(1) | BOX_R(1);
        case 0x2510: case 0x2511: case 0x2512: case 0x2513: case 0x256E:
            return BOX_D(1) | BOX_L(1);
        case 0x2514: case 0x2515: case 0x2516: case 0x2517: case 0x2570:
            return BOX_U(1) | BOX_R(1);
        case 0x2518: case 0x2519: case 0x251A: case 0x251B: case 0x256F:
            return BOX_U(1) | BOX_L(1);
        case 0x251C: case 0x251D: case 0x251E: case 0x251F: case 0x2520: case 0x2521: case 0x2522: case 0x2523:
            return BOX_U(1) | BOX_D(1) | BOX_R(1);
        case 0x2524: case 0x2525: case 0x2526: case 0x2527: case 0x2528: case 0x2529: case 0x252A: case 0x252B:
            return BOX_U(1) | BOX_D(1) | BOX_L(1);
        case 0x252C: case 0x252D: case 0x252E: case 0x252F: case 0x2530: case 0x2531: case 0x2532: case 0x2533:
            return BOX_L(1) | BOX_R(1) | BOX_D(1);
        case 0x2534: case 0x2535: case 0x2536: case 0x2537: case 0x2538: case 0x2539: case 0x253A: case 0x253B:
            return BOX_L(1) | BOX_R(1) | BOX_U(1);
        case 0x253C: case 0x253D: case 0x253E: case 0x253F: case 0x2540: case 0x2541: case 0x2542:
        case 0x2543: case 0x2544: case 0x2545: case 0x2546: case 0x2547: case 0x2548: case 0x2549:
        case 0x254A: case 0x254B:
            return BOX_U(1) | BOX_R(1) | BOX_D(1) | BOX_L(1);
        case 0x2550: return BOX_L(2) | BOX_R(2);
        case 0x2551: return BOX_U(2) | BOX_D(2);
        case 0x2552: return BOX_D(1) | BOX_R(2);
        case 0x2553: return BOX_D(2) | BOX_R(1);
        case 0x2554: return BOX_D(2) | BOX_R(2);
        case 0x2555: return BOX_D(1) | BOX_L(2);
        case 0x2556: return BOX_D(2) | BOX_L(1);
        case 0x2557: return BOX_D(2) | BOX_L(2);
        case 0x2558: return BOX_U(1) | BOX_R(2);
        case 0x2559: return BOX_U(2) | BOX_R(1);
        case 0x255A: return BOX_U(2) | BOX_R(2);
        case 0x255B: return BOX_U(1) | BOX_L(2);
        case 0x255C: return BOX_U(2) | BOX_L(1);
        case 0x255D: return BOX_U(2) | BOX_L(2);
        case 0x255E: return BOX_U(1) | BOX_D(1) | BOX_R(2);
        case 0x255F: return BOX_U(2) | BOX_D(2) | BOX_R(1);
        case 0x2560: return BOX_U(2) | BOX_D(2) | BOX_R(2);
        case 0x2561: return BOX_U(1) | BOX_D(1) | BOX_L(2);
        case 0x2562: return BOX_U(2) | BOX_D(2) | BOX_L(1);
        case 0x2563: return BOX_U(2) | BOX_D(2) | BOX_L(2);
        case 0x2564: return BOX_L(2) | BOX_R(2) | BOX_D(1);
        case 0x2565: return BOX_L(1) | BOX_R(1) | BOX_D(2);
        case 0x2566: return BOX_L(2) | BOX_R(2) | BOX_D(2);
        case 0x2567: return BOX_L(2) | BOX_R(2) | BOX_U(1);
        case 0x2568: return BOX_L(1) | BOX_R(1) | BOX_U(2);
        case 0x2569: return BOX_L(2) | BOX_R(2) | BOX_U(2);
        case 0x256A: return BOX_U(1) | BOX_D(1) | BOX_L(2) | BOX_R(2);
        case 0x256B: return BOX_U(2) | BOX_D(2) | BOX_L(1) | BOX_R(1);
        case 0x256C: return BOX_U(2) | BOX_D(2) | BOX_L(2) | BOX_R(2);
        case 0x2574: return BOX_L(1);
        case 0x2575: return BOX_U(1);
        case 0x2576: return BOX_R(1);
        case 0x2577: return BOX_D(1);
        case 0x2578: return BOX_L(1);
        case 0x2579: return BOX_U(1);
        case 0x257A: return BOX_R(1);
        case 0x257B: return BOX_D(1);
        case 0x257C: return BOX_L(1) | BOX_R(1);
        case 0x257D: return BOX_U(1) | BOX_D(1);
        case 0x257E: return BOX_L(1) | BOX_R(1);
        case 0x257F: return BOX_U(1) | BOX_D(1);
        default:     return 0U;
    }
}

static void set_px(uint8_t* rows, uint8_t w, uint8_t h, int x, int y) {
    if (x >= 0 && x < (int)w && y >= 0 && y < (int)h) {
        rows[y] |= (uint8_t)(0x80U >> (unsigned)x);
    }
}

static void fill_span(uint8_t* rows, uint8_t w, uint8_t h, int x0, int y0, int x1, int y1) {
    int y;
    int x;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    for (y = y0; y <= y1; ++y) {
        for (x = x0; x <= x1; ++x) {
            set_px(rows, w, h, x, y);
        }
    }
}

static void render_box_glyph(uint16_t glyph, uint8_t w, uint8_t h, uint8_t* rows) {
    uint16_t mask = lookup_box_mask(glyph);
    uint8_t u = (uint8_t)(mask & 3U);
    uint8_t r = (uint8_t)((mask >> 2) & 3U);
    uint8_t d = (uint8_t)((mask >> 4) & 3U);
    uint8_t l = (uint8_t)((mask >> 6) & 3U);

    int vx = (w <= 4) ? 1 : (int)(w / 2 - 1);
    int hy = (h <= 8) ? 3 : (int)(h / 2 - 1);
    int vx0 = (vx > 0) ? (vx - 1) : 0;
    int vx1 = vx + 1;
    int hy0 = hy - 1;
    int hy1 = hy + 1;
    int has_h2 = (l == 2U || r == 2U);
    int has_v2 = (u == 2U || d == 2U);

    memset(rows, 0, h);

    if (u == 1U) {
        int end_y = has_h2 ? hy1 : hy;
        fill_span(rows, w, h, vx, 0, vx, end_y);
    } else if (u == 2U) {
        int stop_y = (d == 2U || (!d && !l && !r)) ? hy1 : ((r == 2U || l == 2U) ? hy0 : hy);
        fill_span(rows, w, h, vx0, 0, vx0, (l == 2U) ? hy0 : hy1);
        fill_span(rows, w, h, vx1, 0, vx1, (r == 2U) ? hy0 : stop_y);
    }

    if (d == 1U) {
        int start_y = has_h2 ? hy0 : hy;
        fill_span(rows, w, h, vx, start_y, vx, (int)h - 1);
    } else if (d == 2U) {
        fill_span(rows, w, h, vx0, (l == 2U) ? hy1 : hy0, vx0, (int)h - 1);
        fill_span(rows, w, h, vx1, (r == 2U) ? hy1 : hy0, vx1, (int)h - 1);
    }

    if (l == 1U) {
        int end_x = has_v2 ? vx1 : vx;
        fill_span(rows, w, h, 0, hy, end_x, hy);
    } else if (l == 2U) {
        fill_span(rows, w, h, 0, hy0, (u == 2U) ? vx0 : vx1, hy0);
        fill_span(rows, w, h, 0, hy1, (d == 2U) ? vx0 : vx1, hy1);
    }

    if (r == 1U) {
        int start_x = has_v2 ? vx0 : vx;
        fill_span(rows, w, h, start_x, hy, (int)w - 1, hy);
    } else if (r == 2U) {
        fill_span(rows, w, h, (u == 2U) ? vx1 : vx0, hy0, (int)w - 1, hy0);
        fill_span(rows, w, h, (d == 2U) ? vx1 : vx0, hy1, (int)w - 1, hy1);
    }

    /* Break crossed-bar center when two double strokes cross/tee cleanly */
    if (u == 2U && d == 2U && l == 2U && r == 2U) {
        rows[hy] &= (uint8_t)~((0x80U >> (unsigned)vx));
    }
    if (glyph == 0x2571 || glyph == 0x2573) {
        int y;
        for (y = 0; y < (int)h; ++y) {
            int x = (int)w - 1 - (y * (int)w) / (int)h;
            set_px(rows, w, h, x, y);
        }
    }
    if (glyph == 0x2572 || glyph == 0x2573) {
        int y;
        for (y = 0; y < (int)h; ++y) {
            int x = (y * (int)w) / (int)h;
            set_px(rows, w, h, x, y);
        }
    }
}

static void render_block_glyph(uint16_t glyph, uint8_t w, uint8_t h, uint8_t* rows) {
    int x;
    int y;
    memset(rows, 0, h);
    if (glyph == 0x2588) {
        fill_span(rows, w, h, 0, 0, (int)w - 1, (int)h - 1);
    } else if (glyph == 0x2580) {
        fill_span(rows, w, h, 0, 0, (int)w - 1, (int)(h / 2) - 1);
    } else if (glyph >= 0x2581 && glyph <= 0x2587) {
        int eigths = (int)(glyph - 0x2580);
        int fill_h = (eigths * (int)h + 4) / 8;
        if (fill_h < 1) fill_h = 1;
        fill_span(rows, w, h, 0, (int)h - fill_h, (int)w - 1, (int)h - 1);
    } else if (glyph >= 0x2589 && glyph <= 0x258F) {
        int eigths = (int)(0x2590 - glyph);
        int fill_w = (eigths * (int)w + 4) / 8;
        if (fill_w < 1) fill_w = 1;
        fill_span(rows, w, h, 0, 0, fill_w - 1, (int)h - 1);
    } else if (glyph == 0x2590) {
        fill_span(rows, w, h, (int)(w / 2), 0, (int)w - 1, (int)h - 1);
    } else if (glyph == 0x2591) {
        for (y = 0; y < (int)h; ++y) {
            for (x = 0; x < (int)w; ++x) {
                if ((y & 1) == 0 && (x & 1) == ((y >> 1) & 1)) {
                    set_px(rows, w, h, x, y);
                }
            }
        }
    } else if (glyph == 0x2592) {
        for (y = 0; y < (int)h; ++y) {
            for (x = 0; x < (int)w; ++x) {
                if (((x + y) & 1) == 0) {
                    set_px(rows, w, h, x, y);
                }
            }
        }
    } else if (glyph == 0x2593) {
        for (y = 0; y < (int)h; ++y) {
            for (x = 0; x < (int)w; ++x) {
                if (!((y & 1) == 0 && (x & 1) == ((y >> 1) & 1))) {
                    set_px(rows, w, h, x, y);
                }
            }
        }
    } else if (glyph == 0x2594) {
        fill_span(rows, w, h, 0, 0, (int)w - 1, 0);
    } else if (glyph == 0x2595) {
        fill_span(rows, w, h, (int)w - 1, 0, (int)w - 1, (int)h - 1);
    } else {
        int midx = (int)(w / 2);
        int midy = (int)(h / 2);
        int tl = (glyph == 0x2598 || glyph == 0x2599 || glyph == 0x259B || glyph == 0x259C || glyph == 0x259E);
        int tr = (glyph == 0x259D || glyph == 0x259A || glyph == 0x259B || glyph == 0x259C || glyph == 0x259F);
        int bl = (glyph == 0x2596 || glyph == 0x2599 || glyph == 0x259A || glyph == 0x259B || glyph == 0x259E);
        int br = (glyph == 0x2597 || glyph == 0x2599 || glyph == 0x259C || glyph == 0x259F);
        if (tl) fill_span(rows, w, h, 0, 0, midx - 1, midy - 1);
        if (tr) fill_span(rows, w, h, midx, 0, (int)w - 1, midy - 1);
        if (bl) fill_span(rows, w, h, 0, midy, midx - 1, (int)h - 1);
        if (br) fill_span(rows, w, h, midx, midy, (int)w - 1, (int)h - 1);
    }
}

uint16_t oyk_vt_map_unicode(uint32_t cp) {
    if (cp >= 0x20U && cp <= 0x7EU) return (uint16_t)cp;
    if (cp >= 0xA0U && cp <= 0xFFU) return (uint16_t)cp;
    if (cp >= 0x2500U && cp <= 0x259FU) return (uint16_t)cp;
    switch (cp) {
        case 0x2018U: case 0x2019U: return '\'';
        case 0x201CU: case 0x201DU: return '"';
        case 0x2013U: case 0x2014U: return '-';
        case 0x2022U: return 0x00B7U;
        case 0x2190U: return '<';
        case 0x2191U: return '^';
        case 0x2192U: return '>';
        case 0x2193U: return 'v';
        case 0x2713U: case 0x2714U: return 'x';
        default:      return (cp < 0x20U) ? (uint16_t)' ' : (uint16_t)'?';
    }
}

uint16_t oyk_vt_map_dec_graphics(uint8_t ch) {
    switch (ch) {
        case 'a': return 0x2592U; /* checkerboard */
        case 'f': return 0x00B0U; /* degree */
        case 'g': return 0x00B1U; /* plus/minus */
        case 'j': return 0x2518U; /* lower-right corner */
        case 'k': return 0x2510U; /* upper-right corner */
        case 'l': return 0x250CU; /* upper-left corner */
        case 'm': return 0x2514U; /* lower-left corner */
        case 'n': return 0x253CU; /* cross */
        case 'q': return 0x2500U; /* horizontal line */
        case 't': return 0x251CU; /* left tee */
        case 'u': return 0x2524U; /* right tee */
        case 'v': return 0x2534U; /* bottom tee */
        case 'w': return 0x252CU; /* top tee */
        case 'x': return 0x2502U; /* vertical line */
        case '~': return 0x00B7U; /* middle dot */
        case '`': return 0x00A4U; /* diamond substitute */
        case 'y': return '<';
        case 'z': return '>';
        default:  return (ch >= 0x20U && ch <= 0x7EU) ? (uint16_t)ch : (uint16_t)' ';
    }
}

void oyk_vt_font_lookup_glyph(const OykVtFont* font, uint16_t glyph, uint8_t* out_rows) {
    uint8_t h;
    if (!font || !out_rows) return;
    h = font->height;
    if (h > OYK_VT_FONT_MAX_HEIGHT) h = OYK_VT_FONT_MAX_HEIGHT;

    if (glyph >= 0x2500U && glyph <= 0x257FU) {
        render_box_glyph(glyph, font->width, h, out_rows);
        return;
    }
    if (glyph >= 0x2580U && glyph <= 0x259FU) {
        render_block_glyph(glyph, font->width, h, out_rows);
        return;
    }
    if (glyph >= 0x20U && glyph <= 0x7EU && font->ascii_rows) {
        memcpy(out_rows, font->ascii_rows + (size_t)(glyph - 0x20U) * h, h);
        return;
    }
    if (glyph >= 0xA0U && glyph <= 0xFFU) {
        if (font->latin1_rows) {
            memcpy(out_rows, font->latin1_rows + (size_t)(glyph - 0xA0U) * h, h);
            return;
        }
        if (glyph == 0x00B0U) {
            memset(out_rows, 0, h);
            set_px(out_rows, font->width, h, 1, 0);
            set_px(out_rows, font->width, h, 0, 1);
            set_px(out_rows, font->width, h, 2, 1);
            set_px(out_rows, font->width, h, 1, 2);
            return;
        }
        if (glyph == 0x00B7U) {
            memset(out_rows, 0, h);
            set_px(out_rows, font->width, h, (int)(font->width / 2), (int)(h / 2));
            return;
        }
    }
    if (font->ascii_rows) {
        memcpy(out_rows, font->ascii_rows, h); /* space fallback */
    } else {
        memset(out_rows, 0, h);
    }
}
