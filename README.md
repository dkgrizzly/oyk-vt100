<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2014 Martin K. Schroder -->
<!-- Copyright (C) 2019 Skip Hansen -->
<!-- Copyright (C) 2026 KR4OYK - David Kuder -->

# oyk-vt100

A standalone, zero-heap-allocation, strict **C99** embedded VT100/ANSI/UTF-8 terminal emulation and pixel-cell rendering library (with a thin **C++98** header wrapper), derived from **FORTMAX `avr-vt100`** (`Copyright: Martin K. Schröder 2014`) and **Panologic/TinyTMUX** extensions (`Skip Hansen 8/2019`, `David Kuder 2026`).

## Features

- **Zero heap, STL, exceptions, or RTTI**: Caller allocates or places `OykVt100` in static BSS/PSRAM (`sizeof(OykVt100)` scales cleanly with `OYK_VT_MAX_COLS`, `OYK_VT_MAX_ROWS`, and color switches).
- **Compile-time color footprint switches**:
  - **16-color only** (`OYK_VT_ENABLE_256COLOR=0`, `OYK_VT_ENABLE_TRUECOLOR=0`): 6-byte cells, ~24 KB state + shadow @ `80x40` (`~19.2 KB` logical + shadow/hash), fits comfortably on RP2040 (264 KB SRAM) alongside Wi-Fi/BLE/AX.25. Automatically quantizes incoming 256-color and 24-bit SGR escapes to the 16-color ANSI palette.
  - **256-color** (`OYK_VT_ENABLE_256COLOR=1`, `OYK_VT_ENABLE_TRUECOLOR=0`): 6-byte cells, full xterm-256 LUT, quantizes 24-bit RGB escapes to xterm-256.
  - **24-bit TrueColor** (`OYK_VT_ENABLE_TRUECOLOR=1`): 12-byte cells preserving exact 24-bit foreground and background RGB values.
- **Pluggable monospaced fonts with full-cell seamless box drawing**:
  - **`4x8`** (`oyk_vt_font_4x8()`): `3x7` ASCII glyphs inside `4x8` cells (`80x40` on `320x320` displays such as ClockworkPi PicoCalc) with full `4x8` edge-to-edge box-drawing and shade glyphs.
  - **`6x10`** (`oyk_vt_font_6x10()`): Public-domain X11 `misc-fixed` `5x9` glyphs inside `6x10` cells (`53x32` on `320x320`, `80x48` on `480x480`) with full `6x10` edge-to-edge box-drawing (`U+2500..U+259F`, DEC Special Graphics `ESC ( 0`) and shade glyphs.
- **Minimum-memory-write scroll & repaint**:
  - `O(1)` logical-to-physical row-map indirection (`row_map[]`) eliminates bulk cell `memmove` on full-screen scrolls.
  - Shadow-diff dirty tracking skips unchanged cells during `oyk_vt100_flush()`, coalesces adjacent blank spans with matching backgrounds into single `fill_rect` calls, and invokes an optional hardware vertical-scroll callback (`VSCRSADD`) when scrolling the full display.
- **Reusable RGB565 / RGB888 software framebuffer (`oyk_vt_fb`)**: Supports horizontal panning (`pan_x`) and 24-bit BMP snapshot output for host tests and screenshots.

## Compile-Time Configuration

| Macro | Default | Purpose |
| :--- | :--- | :--- |
| `OYK_VT_MAX_COLS` | `80` | Maximum logical terminal columns (`<= 132`) |
| `OYK_VT_MAX_ROWS` | `48` | Maximum logical terminal rows (`<= 64`) |
| `OYK_VT_ENABLE_256COLOR` | `1` | Enable 256-color palette table & SGR `38;5`/`48;5` |
| `OYK_VT_ENABLE_TRUECOLOR` | `0` | Enable 24-bit per-cell RGB (`12 B/cell` vs `6 B/cell`) |
| `OYK_VT_ENABLE_UTF8` | `1` | Enable UTF-8 decoder (Latin-1 + Box Drawing + Block Elements) |
| `OYK_VT_ENABLE_DEC_GRAPHICS` | `1` | Enable `ESC ( 0` / `ESC ( B` DEC Special Graphics line drawing |

## Building & Running Tests

```bash
cmake -S . -B build -DOYK_VT_WERROR=ON
cmake --build build -j
ctest --test-dir build --output-on-failure
```

To run the full governance, stack-budget (`<= 1,024 B`), color-matrix (`16-color`, `256-color`, `24-bit`), ASan/UBSan, C++98 wrapper, and fuzz CI suite:

```bash
./scripts/ci.sh
```

## License & Attribution

Licensed under **GNU General Public License v3.0 or later** (`GPL-3.0-or-later`). See [LICENSE](LICENSE) and [AUTHORS](AUTHORS) for full upstream attribution.
