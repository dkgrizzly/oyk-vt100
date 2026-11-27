/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 KR4OYK - David Kuder */

#include "oyk_vt_fb.h"

#include <stdio.h>
#include <string.h>

uint16_t oyk_vt_rgb24_to_565(uint32_t rgb24) {
    uint16_t r = (uint16_t)(((rgb24 >> 16) & 0xFFU) >> 3);
    uint16_t g = (uint16_t)(((rgb24 >> 8) & 0xFFU) >> 2);
    uint16_t b = (uint16_t)((rgb24 & 0xFFU) >> 3);
    return (uint16_t)((r << 11) | (g << 5) | b);
}

uint32_t oyk_vt_rgb565_to_24(uint16_t c) {
    uint32_t r = (uint32_t)((c >> 11) & 0x1FU);
    uint32_t g = (uint32_t)((c >> 5) & 0x3FU);
    uint32_t b = (uint32_t)(c & 0x1FU);
    r = (r << 3) | (r >> 2);
    g = (g << 2) | (g >> 4);
    b = (b << 3) | (b >> 2);
    return (r << 16) | (g << 8) | b;
}

static uint16_t phys_y(const OykVtFb* fb, uint16_t vy) {
    return (uint16_t)(((uint32_t)fb->scroll_y + (uint32_t)vy) % (uint32_t)fb->height);
}

static void fb_fill_rect_cb(void* ctx, uint16_t px, uint16_t py, uint16_t pw, uint16_t ph, uint32_t bg_rgb24) {
    OykVtFb* fb = (OykVtFb*)ctx;
    uint16_t bg565 = oyk_vt_rgb24_to_565(bg_rgb24);
    uint16_t dy;
    uint16_t dx;
    if (!fb || !fb->pixels_rgb565) return;
    for (dy = 0; dy < ph && (py + dy) < fb->height; ++dy) {
        uint16_t* row = &fb->pixels_rgb565[(size_t)phys_y(fb, (uint16_t)(py + dy)) * fb->width];
        for (dx = 0; dx < pw && (px + dx) < fb->width; ++dx) {
            row[px + dx] = bg565;
            fb->pixel_writes++;
        }
    }
}

static void fb_blit_glyph_cb(void* ctx, uint16_t px, uint16_t py, uint16_t glyph,
                               const uint8_t* rows, uint8_t w, uint8_t h,
                               uint32_t fg_rgb24, uint32_t bg_rgb24, uint8_t attr) {
    OykVtFb* fb = (OykVtFb*)ctx;
    uint16_t fg565 = oyk_vt_rgb24_to_565(fg_rgb24);
    uint16_t bg565 = oyk_vt_rgb24_to_565(bg_rgb24);
    uint8_t y;
    uint8_t x;
    (void)glyph;
    if (!fb || !fb->pixels_rgb565 || !rows) return;
    for (y = 0; y < h && (py + y) < fb->height; ++y) {
        uint16_t* dst = &fb->pixels_rgb565[(size_t)phys_y(fb, (uint16_t)(py + y)) * fb->width];
        uint8_t bits = rows[y];
        int underline_row = ((attr & OYK_VT_ATTR_UNDERLINE) && (y == (uint8_t)(h - 1U)));
        for (x = 0; x < w && (px + x) < fb->width; ++x) {
            int on = underline_row || ((bits & (uint8_t)(0x80U >> x)) != 0U);
            dst[px + x] = on ? fg565 : bg565;
            fb->pixel_writes++;
        }
    }
}

static int fb_hw_scroll_cb(void* ctx, int16_t delta_rows, uint16_t cell_h) {
    OykVtFb* fb = (OykVtFb*)ctx;
    int32_t delta_px;
    int32_t next_y;
    if (!fb || !fb->enable_hw_scroll || fb->height == 0U) return 0;
    delta_px = (int32_t)delta_rows * (int32_t)cell_h;
    next_y = ((int32_t)fb->scroll_y + delta_px) % (int32_t)fb->height;
    if (next_y < 0) next_y += (int32_t)fb->height;
    fb->scroll_y = (uint16_t)next_y;
    fb->hw_scrolls++;
    return 1;
}

void oyk_vt_fb_init(OykVtFb* fb, uint16_t* pixels_rgb565, uint16_t width, uint16_t height,
                    int enable_hw_scroll) {
    if (!fb) return;
    memset(fb, 0, sizeof(*fb));
    fb->width = width;
    fb->height = height;
    fb->pixels_rgb565 = pixels_rgb565;
    fb->enable_hw_scroll = enable_hw_scroll ? 1 : 0;
    if (pixels_rgb565 && width > 0U && height > 0U) {
        memset(pixels_rgb565, 0, (size_t)width * (size_t)height * sizeof(uint16_t));
    }
}

void oyk_vt_fb_renderer(OykVtFb* fb, OykVtRenderer* out_renderer) {
    if (!out_renderer) return;
    memset(out_renderer, 0, sizeof(*out_renderer));
    out_renderer->ctx = fb;
    out_renderer->fill_rect = fb_fill_rect_cb;
    out_renderer->blit_glyph = fb_blit_glyph_cb;
    out_renderer->hw_scroll = (fb && fb->enable_hw_scroll) ? fb_hw_scroll_cb : NULL;
    out_renderer->draw_cursor = NULL;
}

uint16_t oyk_vt_fb_get_pixel(const OykVtFb* fb, uint16_t x, uint16_t y) {
    if (!fb || !fb->pixels_rgb565 || x >= fb->width || y >= fb->height) return 0U;
    return fb->pixels_rgb565[(size_t)phys_y(fb, y) * fb->width + x];
}

int oyk_vt_fb_save_bmp(const OykVtFb* fb, const char* path) {
    FILE* fp;
    uint8_t hdr[54];
    uint8_t row_buf[192];
    uint32_t row_bytes;
    uint32_t pad_bytes;
    uint32_t img_size;
    uint32_t file_size;
    int y;

    if (!fb || !fb->pixels_rgb565 || !path || fb->width == 0U || fb->height == 0U) return 0;
    row_bytes = (uint32_t)fb->width * 3UL;
    pad_bytes = (4UL - (row_bytes & 3UL)) & 3UL;
    img_size = (row_bytes + pad_bytes) * (uint32_t)fb->height;
    file_size = 54UL + img_size;

    fp = fopen(path, "wb");
    if (!fp) return 0;

    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 'B';
    hdr[1] = 'M';
    hdr[2] = (uint8_t)(file_size & 0xFFU);
    hdr[3] = (uint8_t)((file_size >> 8) & 0xFFU);
    hdr[4] = (uint8_t)((file_size >> 16) & 0xFFU);
    hdr[5] = (uint8_t)((file_size >> 24) & 0xFFU);
    hdr[10] = 54U;
    hdr[14] = 40U;
    hdr[18] = (uint8_t)(fb->width & 0xFFU);
    hdr[19] = (uint8_t)((fb->width >> 8) & 0xFFU);
    hdr[22] = (uint8_t)(fb->height & 0xFFU);
    hdr[23] = (uint8_t)((fb->height >> 8) & 0xFFU);
    hdr[26] = 1U;
    hdr[28] = 24U;
    hdr[34] = (uint8_t)(img_size & 0xFFU);
    hdr[35] = (uint8_t)((img_size >> 8) & 0xFFU);
    hdr[36] = (uint8_t)((img_size >> 16) & 0xFFU);
    hdr[37] = (uint8_t)((img_size >> 24) & 0xFFU);
    if (fwrite(hdr, 1U, 54U, fp) != 54U) {
        fclose(fp);
        return 0;
    }

    for (y = (int)fb->height - 1; y >= 0; --y) {
        uint16_t x = 0U;
        while (x < fb->width) {
            uint16_t chunk = (uint16_t)(fb->width - x);
            uint16_t i;
            if (chunk > 64U) chunk = 64U;
            for (i = 0U; i < chunk; ++i) {
                uint32_t rgb = oyk_vt_rgb565_to_24(oyk_vt_fb_get_pixel(fb, (uint16_t)(x + i), (uint16_t)y));
                row_buf[i * 3U + 0U] = (uint8_t)(rgb & 0xFFU);
                row_buf[i * 3U + 1U] = (uint8_t)((rgb >> 8) & 0xFFU);
                row_buf[i * 3U + 2U] = (uint8_t)((rgb >> 16) & 0xFFU);
            }
            if (fwrite(row_buf, 1U, (size_t)chunk * 3U, fp) != (size_t)chunk * 3U) {
                fclose(fp);
                return 0;
            }
            x = (uint16_t)(x + chunk);
        }
        if (pad_bytes > 0UL) {
            static const uint8_t kZeros[4] = {0U, 0U, 0U, 0U};
            if (fwrite(kZeros, 1U, (size_t)pad_bytes, fp) != (size_t)pad_bytes) {
                fclose(fp);
                return 0;
            }
        }
    }
    fclose(fp);
    return 1;
}
