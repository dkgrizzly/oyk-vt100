/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 KR4OYK - David Kuder */

#ifndef OYK_VT_FB_H
#define OYK_VT_FB_H

#include "oyk_vt100.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OykVtFb {
    uint16_t width;
    uint16_t height;
    uint16_t scroll_y;      /* Logical line offset for hardware-scroll ring simulation */
    uint16_t* pixels_rgb565; /* Caller-supplied width * height RGB565 buffer */
    uint32_t pixel_writes;  /* Total RGB565 pixel writes performed */
    uint32_t hw_scrolls;    /* Number of hw_scroll calls handled */
    int enable_hw_scroll;
} OykVtFb;

void oyk_vt_fb_init(OykVtFb* fb, uint16_t* pixels_rgb565, uint16_t width, uint16_t height,
                    int enable_hw_scroll);
void oyk_vt_fb_renderer(OykVtFb* fb, OykVtRenderer* out_renderer);
uint16_t oyk_vt_rgb24_to_565(uint32_t rgb24);
uint32_t oyk_vt_rgb565_to_24(uint16_t rgb565);

/* Sample physical display pixel (0 <= x < width, 0 <= y < height) accounting for scroll_y. */
uint16_t oyk_vt_fb_get_pixel(const OykVtFb* fb, uint16_t x, uint16_t y);

/* Write current visible framebuffer to a 24-bit uncompressed BMP file. Return 1 on success. */
int oyk_vt_fb_save_bmp(const OykVtFb* fb, const char* path);

#ifdef __cplusplus
}
#endif

#endif /* OYK_VT_FB_H */
