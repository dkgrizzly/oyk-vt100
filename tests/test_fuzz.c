/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 KR4OYK - David Kuder */

#include "oyk_vt100.h"
#include "oyk_vt_fb.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint16_t s_fb[320 * 320];

static uint32_t next_rng(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

int main(void) {
    static OykVt100 vt;
    static OykVtFb fb;
    OykVtRenderer r;
    uint32_t rng = 0x56543130UL;
    uint32_t step;

    oyk_vt_fb_init(&fb, s_fb, 320, 320, 1);
    oyk_vt_fb_renderer(&fb, &r);
    oyk_vt100_init(&vt, oyk_vt_font_4x8(), 80, 40, &r, NULL);

    for (step = 0U; step < 25000U; ++step) {
        uint8_t buf[32];
        size_t len = 1U + (size_t)(next_rng(&rng) & 15U);
        size_t i;
        uint32_t pick = next_rng(&rng) & 31U;
        if (pick < 4U) {
            memcpy(buf, "\033[38;2;255;128;0m", 17);
            len = 17U;
        } else if (pick == 4U) {
            memcpy(buf, "\033[999;999H\033[6n", 14);
            len = 14U;
        } else if (pick == 5U) {
            memcpy(buf, "\033[2;12r\033M\033[L\033[M", 15);
            len = 15U;
        } else {
            for (i = 0U; i < len; ++i) {
                buf[i] = (uint8_t)(next_rng(&rng) & 0xFFU);
            }
        }
        oyk_vt100_write(&vt, buf, len);
        if ((step & 63U) == 0U) {
            oyk_vt100_flush(&vt);
            assert(vt.cursor_x >= 0 && vt.cursor_x < vt.cols);
            assert(vt.cursor_y >= 0 && vt.cursor_y < vt.rows);
        }
        if ((step & 511U) == 0U) {
            oyk_vt100_resize(&vt, 53, 32);
            oyk_vt100_set_font(&vt, oyk_vt_font_6x10());
            oyk_vt100_flush(&vt);
            oyk_vt100_resize(&vt, 80, 40);
            oyk_vt100_set_font(&vt, oyk_vt_font_4x8());
        }
    }
    oyk_vt100_flush(&vt);
    printf("[PASS] test_fuzz (%lu iterations)\n", 25000UL);
    return 0;
}
