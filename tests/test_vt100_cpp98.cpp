/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 KR4OYK - David Kuder */

#include "oyk_vt100.hpp"
#include "oyk_vt_fb.h"

#include <assert.h>
#include <stdio.h>

static uint16_t s_fb[320 * 320];

int main() {
    OykVtFb fb;
    OykVtRenderer r;
    static OykVt100Terminal term;

    oyk_vt_fb_init(&fb, s_fb, 320, 320, 1);
    oyk_vt_fb_renderer(&fb, &r);
    term.init(oyk_vt_font_4x8(), 80, 40, &r, NULL);
    term.write("OYK C++98 Wrapper OK", 20);
    term.flush();
    assert(term.cols() == 80 && term.rows() == 40);
    assert(term.cell_at(0, 0)->glyph == 'O');
    assert(term.cell_at(0, 19)->glyph == 'K');
    printf("[PASS] test_vt100_cpp98\n");
    return 0;
}
