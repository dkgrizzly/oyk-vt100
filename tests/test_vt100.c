/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 KR4OYK - David Kuder */

#include "oyk_vt100.h"
#include "oyk_vt_fb.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint16_t s_fb320[320 * 320];
static uint16_t s_fb480[480 * 480];

struct ReplyCap {
    char buf[128];
    size_t len;
    int bel_count;
};

static void cap_reply_cb(void* ctx, const char* data, size_t len) {
    struct ReplyCap* c = (struct ReplyCap*)ctx;
    size_t room = sizeof(c->buf) - 1U - c->len;
    size_t n = (len < room) ? len : room;
    if (n > 0U) {
        memcpy(c->buf + c->len, data, n);
        c->len += n;
        c->buf[c->len] = '\0';
    }
}

static void cap_bel_cb(void* ctx) {
    struct ReplyCap* c = (struct ReplyCap*)ctx;
    c->bel_count++;
}

static int px_is_set(const uint8_t* rows, int x, int y) {
    return (rows[y] & (uint8_t)(0x80U >> (unsigned)x)) != 0U;
}

static void test_box_drawing_edge_continuity(void) {
    const OykVtFont* fonts[2];
    int fi;
    fonts[0] = oyk_vt_font_4x8();
    fonts[1] = oyk_vt_font_6x10();

    for (fi = 0; fi < 2; ++fi) {
        const OykVtFont* f = fonts[fi];
        uint8_t h_rows[OYK_VT_FONT_MAX_HEIGHT];
        uint8_t v_rows[OYK_VT_FONT_MAX_HEIGHT];
        uint8_t tl_rows[OYK_VT_FONT_MAX_HEIGHT];
        uint8_t dh_rows[OYK_VT_FONT_MAX_HEIGHT];
        uint8_t dv_rows[OYK_VT_FONT_MAX_HEIGHT];
        uint8_t cross_rows[OYK_VT_FONT_MAX_HEIGHT];
        uint8_t solid_rows[OYK_VT_FONT_MAX_HEIGHT];
        int y;
        int x;
        int hit_left = 0;
        int hit_right = 0;
        int hit_top = 0;
        int hit_bottom = 0;

        oyk_vt_font_lookup_glyph(f, 0x2500U, h_rows);
        oyk_vt_font_lookup_glyph(f, 0x2502U, v_rows);
        oyk_vt_font_lookup_glyph(f, 0x250CU, tl_rows);
        oyk_vt_font_lookup_glyph(f, 0x2550U, dh_rows);
        oyk_vt_font_lookup_glyph(f, 0x2551U, dv_rows);
        oyk_vt_font_lookup_glyph(f, 0x253CU, cross_rows);
        oyk_vt_font_lookup_glyph(f, 0x2588U, solid_rows);

        for (y = 0; y < f->height; ++y) {
            if (px_is_set(h_rows, 0, y)) hit_left = 1;
            if (px_is_set(h_rows, (int)f->width - 1, y)) hit_right = 1;
            if (px_is_set(tl_rows, (int)f->width - 1, y)) assert(px_is_set(h_rows, 0, y));
        }
        assert(hit_left && hit_right);

        for (x = 0; x < f->width; ++x) {
            if (px_is_set(v_rows, x, 0)) hit_top = 1;
            if (px_is_set(v_rows, x, (int)f->height - 1)) hit_bottom = 1;
            if (px_is_set(tl_rows, x, (int)f->height - 1)) assert(px_is_set(v_rows, x, 0));
            assert(px_is_set(solid_rows, x, 0));
            assert(px_is_set(solid_rows, x, (int)f->height - 1));
        }
        assert(hit_top && hit_bottom);

        /* Double horizontal & vertical bars also reach cell edges */
        hit_left = hit_right = hit_top = hit_bottom = 0;
        for (y = 0; y < f->height; ++y) {
            if (px_is_set(dh_rows, 0, y)) hit_left = 1;
            if (px_is_set(dh_rows, (int)f->width - 1, y)) hit_right = 1;
            assert(px_is_set(cross_rows, (int)f->width - 1, y) == px_is_set(h_rows, 0, y));
        }
        for (x = 0; x < f->width; ++x) {
            if (px_is_set(dv_rows, x, 0)) hit_top = 1;
            if (px_is_set(dv_rows, x, (int)f->height - 1)) hit_bottom = 1;
        }
        assert(hit_left && hit_right && hit_top && hit_bottom);
    }
    printf("[PASS] test_box_drawing_edge_continuity\n");
}

static void test_color_modes_and_quantization(void) {
    static OykVt100 vt;
    const OykVtCell* c0;
    const OykVtCell* c1;
    const OykVtCell* c2;
    uint32_t fg;
    uint32_t bg;

#if !OYK_VT_ENABLE_TRUECOLOR
    assert(sizeof(OykVtCell) == 6U);
#else
    assert(sizeof(OykVtCell) == 12U);
#endif

    oyk_vt100_init(&vt, oyk_vt_font_4x8(), 80, 40, NULL, NULL);
    {
        const char* sgr_seq = "\033[1;31;44mA\033[38;5;196;48;5;21mB\033[38;2;0;255;0mC";
        oyk_vt100_write(&vt, sgr_seq, strlen(sgr_seq));
    }
    c0 = oyk_vt100_cell_at(&vt, 0, 0);
    c1 = oyk_vt100_cell_at(&vt, 0, 1);
    c2 = oyk_vt100_cell_at(&vt, 0, 2);
    assert(c0 && c0->glyph == 'A');
    assert(c1 && c1->glyph == 'B');
    assert(c2 && c2->glyph == 'C');

    oyk_vt100_resolve_cell_rgb(&vt, c0, &fg, &bg);
    assert(fg == 0xFF5555UL || fg == 0xAA0000UL);
    assert(bg == 0x0000AAUL);

    oyk_vt100_resolve_cell_rgb(&vt, c2, &fg, &bg);
    /* Green channel should dominate after 24-bit/256/16 quantization */
    assert(((fg >> 8) & 0xFFU) >= 0xAAU);
    printf("[PASS] test_color_modes_and_quantization (cell=%luB, state=%luB)\n",
           (unsigned long)sizeof(OykVtCell), (unsigned long)oyk_vt100_state_bytes());
}

static void test_minimal_writes_and_hw_scroll(void) {
    static OykVt100 vt;
    static OykVtFb fb;
    OykVtRenderer r;
    int i;
    uint32_t scroll_writes;

    /* 1. Hardware-scroll path: scrolling 40-row screen should touch ONLY new row + cursor */
    oyk_vt_fb_init(&fb, s_fb320, 320, 320, 1);
    oyk_vt_fb_renderer(&fb, &r);
    oyk_vt100_init(&vt, oyk_vt_font_4x8(), 80, 40, &r, NULL);

    for (i = 0; i < 40; ++i) {
        char line[32];
        sprintf(line, "Line %02d\r\n", i);
        if (i == 39) line[7] = '\0';
        oyk_vt100_write(&vt, line, strlen(line));
    }
    oyk_vt100_flush(&vt);
    assert(oyk_vt100_cell_at(&vt, 0, 0)->glyph == 'L');
    assert(oyk_vt100_cell_at(&vt, 39, 5)->glyph == '3');

    oyk_vt100_reset_stats(&vt);
    fb.pixel_writes = 0U;
    oyk_vt100_write(&vt, "\r\nLine 40", 9);
    oyk_vt100_flush(&vt);

    assert(fb.hw_scrolls == 1U);
    assert(oyk_vt100_cell_at(&vt, 0, 5)->glyph == '0');
    assert(oyk_vt100_cell_at(&vt, 0, 6)->glyph == '1');
    assert(oyk_vt100_cell_at(&vt, 39, 6)->glyph == '0');

    scroll_writes = fb.pixel_writes;
    /* Without hw_scroll, scrolling an 80x40 screen of non-space lines would write > 20,000 px.
       With hw_scroll + shadow diff, only exposed/changed cells on row 39 + old/new cursor are written! */
    assert(scroll_writes > 0U && scroll_writes < 2500U);

    /* Flushing again with no changes writes ZERO pixels */
    fb.pixel_writes = 0U;
    oyk_vt100_flush(&vt);
    assert(fb.pixel_writes == 0U);

    /* 2. Software-only (no hw_scroll) + partial scroll region + reverse scroll */
    oyk_vt_fb_init(&fb, s_fb320, 320, 320, 0);
    oyk_vt_fb_renderer(&fb, &r);
    oyk_vt100_init(&vt, oyk_vt_font_4x8(), 80, 40, &r, NULL);
    {
        const char* reg_seq = "\033[2;10r\033[2;1HRowTwo\nRowThree\033[2;1H\033MTopRev";
        oyk_vt100_write(&vt, reg_seq, strlen(reg_seq));
    }
    oyk_vt100_flush(&vt);
    assert(oyk_vt100_cell_at(&vt, 1, 0)->glyph == 'T');
    assert(oyk_vt100_cell_at(&vt, 2, 0)->glyph == 'R');
    printf("[PASS] test_minimal_writes_and_hw_scroll (1-line hw_scroll=%lu px)\n",
           (unsigned long)scroll_writes);
}

static void test_fonts_cpr_box_and_pan(void) {
    static OykVt100 vt;
    static OykVtFb fb320;
    static OykVtFb fb480;
    OykVtRenderer r;
    struct ReplyCap cap;
    OykVtCallbacks cbs;
    int col;

    memset(&cap, 0, sizeof(cap));
    memset(&cbs, 0, sizeof(cbs));
    cbs.ctx = &cap;
    cbs.on_reply = cap_reply_cb;
    cbs.on_bel = cap_bel_cb;

    /* Probe geometry via CPR on 320x320 in 6x10 zoomed mode (53x32) + pan test */
    oyk_vt_fb_init(&fb320, s_fb320, 320, 320, 0);
    oyk_vt_fb_renderer(&fb320, &r);
    oyk_vt100_init(&vt, oyk_vt_font_6x10(), 80, 32, &r, &cbs);
    oyk_vt100_set_viewport(&vt, 53, 32, 0);
    {
        const char* probe_seq = "\033[s\033[999;999H\033[6n\033[u\007";
        oyk_vt100_write(&vt, probe_seq, strlen(probe_seq));
    }
    assert(strcmp(cap.buf, "\033[32;80R") == 0);
    assert(cap.bel_count == 1);

    /* Draw UTF-8 box & DEC box on 480x480 with 6x10 font (80x48 full grid!) */
    oyk_vt_fb_init(&fb480, s_fb480, 480, 480, 0);
    oyk_vt_fb_renderer(&fb480, &r);
    oyk_vt100_init(&vt, oyk_vt_font_6x10(), 80, 48, &r, NULL);
    {
        const char* box_seq = "\xE2\x94\x8C\xE2\x94\x80\xE2\x94\x90\r\n\033(0x x\033(B";
        oyk_vt100_write(&vt, box_seq, strlen(box_seq));
    }
    oyk_vt100_flush(&vt);
    assert(oyk_vt100_cell_at(&vt, 0, 0)->glyph == 0x250CU);
    assert(oyk_vt100_cell_at(&vt, 0, 1)->glyph == 0x2500U);
    assert(oyk_vt100_cell_at(&vt, 0, 2)->glyph == 0x2510U);
    assert(oyk_vt100_cell_at(&vt, 1, 0)->glyph == 0x2502U);

    /* Horizontal line in 480x480 cell row y=4 spans continuously across pixels x=2..14 (corner vx=2 -> 12+2) */
    for (col = 2; col <= 14; ++col) {
        assert(oyk_vt_fb_get_pixel(&fb480, (uint16_t)col, 4U) != 0U);
    }
    printf("[PASS] test_fonts_cpr_box_and_pan\n");
}

int main(void) {
    test_box_drawing_edge_continuity();
    test_color_modes_and_quantization();
    test_minimal_writes_and_hw_scroll();
    test_fonts_cpr_box_and_pan();
    printf("All oyk_vt100 C99 tests passed!\n");
    return 0;
}
