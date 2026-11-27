/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Copyright (C) 2014 Martin K. Schroder <info@fortmax.se>
 * Copyright (C) 2019 Skip Hansen
 * Copyright (C) 2026 KR4OYK - David Kuder
 */

#ifndef OYK_VT100_HPP
#define OYK_VT100_HPP

#include "oyk_vt100.h"

/* Thin header-only C++98 wrapper with zero STL, exceptions, or RTTI. */
class OykVt100Terminal {
public:
    OykVt100Terminal() {}

    void init(const OykVtFont* font, int16_t cols, int16_t rows,
              const OykVtRenderer* renderer = NULL,
              const OykVtCallbacks* callbacks = NULL) {
        oyk_vt100_init(&vt_, font, cols, rows, renderer, callbacks);
    }

    void reset() { oyk_vt100_reset(&vt_); }
    void resize(int16_t cols, int16_t rows) { oyk_vt100_resize(&vt_, cols, rows); }
    void set_font(const OykVtFont* font) { oyk_vt100_set_font(&vt_, font); }
    void set_viewport(int16_t view_cols, int16_t view_rows, int16_t pan_col) {
        oyk_vt100_set_viewport(&vt_, view_cols, view_rows, pan_col);
    }

    void write(uint8_t ch) { oyk_vt100_write_byte(&vt_, ch); }
    void write(const void* data, size_t len) { oyk_vt100_write(&vt_, data, len); }
    void invalidate_all() { oyk_vt100_invalidate_all(&vt_); }
    void flush() { oyk_vt100_flush(&vt_); }

    int16_t cols() const { return vt_.cols; }
    int16_t rows() const { return vt_.rows; }
    int16_t cursor_x() const { return vt_.cursor_x; }
    int16_t cursor_y() const { return vt_.cursor_y; }
    const OykVtCell* cell_at(int16_t r, int16_t c) const { return oyk_vt100_cell_at(&vt_, r, c); }
    const OykVtStats* stats() const { return oyk_vt100_stats(&vt_); }
    OykVt100* raw() { return &vt_; }
    const OykVt100* raw() const { return &vt_; }

private:
    OykVt100 vt_;
};

#endif /* OYK_VT100_HPP */
