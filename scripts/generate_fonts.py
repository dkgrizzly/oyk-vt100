#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 KR4OYK - David Kuder
"""Generate vt_font_6x10.c (from X11 misc-fixed 6x10.pcf.gz) and vt_font_4x8.c."""

import gzip
import os
import struct
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
DEFAULT_PCF = "/usr/share/fonts/X11/misc/6x10.pcf.gz"

# 3x7 / 3x8 bitmap templates in 4x8 cells (col 3 = inter-character gap, rows 0..7)
# Uppercase/digits sit in rows 0..5 for crisp height; lowercase sit in rows 2..5
# with ascenders up to row 0 and descenders down to row 7.
FONT_4X8 = {
    0x20: ["000", "000", "000", "000", "000", "000", "000", "000"],  # ' '
    0x21: ["010", "010", "010", "010", "000", "010", "000", "000"],  # '!'
    0x22: ["101", "101", "000", "000", "000", "000", "000", "000"],  # '"'
    0x23: ["000", "101", "111", "101", "111", "101", "000", "000"],  # '#'
    0x24: ["010", "111", "100", "111", "001", "111", "010", "000"],  # '$'
    0x25: ["101", "001", "010", "010", "100", "101", "000", "000"],  # '%'
    0x26: ["010", "101", "010", "101", "101", "011", "000", "000"],  # '&'
    0x27: ["010", "010", "000", "000", "000", "000", "000", "000"],  # '''
    0x28: ["001", "010", "010", "010", "010", "001", "000", "000"],  # '('
    0x29: ["100", "010", "010", "010", "010", "100", "000", "000"],  # ')'
    0x2A: ["000", "101", "010", "111", "010", "101", "000", "000"],  # '*'
    0x2B: ["000", "010", "010", "111", "010", "010", "000", "000"],  # '+'
    0x2C: ["000", "000", "000", "000", "000", "010", "010", "100"],  # ','
    0x2D: ["000", "000", "000", "111", "000", "000", "000", "000"],  # '-'
    0x2E: ["000", "000", "000", "000", "000", "010", "000", "000"],  # '.'
    0x2F: ["001", "001", "010", "010", "100", "100", "000", "000"],  # '/'
    0x30: ["111", "101", "101", "101", "101", "111", "000", "000"],  # '0'
    0x31: ["010", "110", "010", "010", "010", "111", "000", "000"],  # '1'
    0x32: ["110", "001", "001", "010", "100", "111", "000", "000"],  # '2'
    0x33: ["111", "001", "010", "001", "001", "110", "000", "000"],  # '3'
    0x34: ["101", "101", "111", "001", "001", "001", "000", "000"],  # '4'
    0x35: ["111", "100", "110", "001", "001", "110", "000", "000"],  # '5'
    0x36: ["011", "100", "111", "101", "101", "111", "000", "000"],  # '6'
    0x37: ["111", "001", "001", "010", "010", "010", "000", "000"],  # '7'
    0x38: ["111", "101", "111", "101", "101", "111", "000", "000"],  # '8'
    0x39: ["111", "101", "111", "001", "001", "110", "000", "000"],  # '9'
    0x3A: ["000", "010", "000", "000", "010", "000", "000", "000"],  # ':'
    0x3B: ["000", "010", "000", "000", "010", "010", "100", "000"],  # ';'
    0x3C: ["000", "001", "010", "100", "010", "001", "000", "000"],  # '<'
    0x3D: ["000", "000", "111", "000", "111", "000", "000", "000"],  # '='
    0x3E: ["000", "100", "010", "001", "010", "100", "000", "000"],  # '>'
    0x3F: ["110", "001", "010", "010", "000", "010", "000", "000"],  # '?'
    0x40: ["010", "101", "111", "111", "100", "011", "000", "000"],  # '@'
    0x41: ["010", "101", "111", "101", "101", "101", "000", "000"],  # 'A'
    0x42: ["110", "101", "110", "101", "101", "110", "000", "000"],  # 'B'
    0x43: ["011", "100", "100", "100", "100", "011", "000", "000"],  # 'C'
    0x44: ["110", "101", "101", "101", "101", "110", "000", "000"],  # 'D'
    0x45: ["111", "100", "110", "100", "100", "111", "000", "000"],  # 'E'
    0x46: ["111", "100", "110", "100", "100", "100", "000", "000"],  # 'F'
    0x47: ["011", "100", "100", "101", "101", "011", "000", "000"],  # 'G'
    0x48: ["101", "101", "111", "101", "101", "101", "000", "000"],  # 'H'
    0x49: ["111", "010", "010", "010", "010", "111", "000", "000"],  # 'I'
    0x4A: ["001", "001", "001", "001", "101", "010", "000", "000"],  # 'J'
    0x4B: ["101", "101", "110", "101", "101", "101", "000", "000"],  # 'K'
    0x4C: ["100", "100", "100", "100", "100", "111", "000", "000"],  # 'L'
    0x4D: ["101", "111", "111", "101", "101", "101", "000", "000"],  # 'M'
    0x4E: ["101", "111", "111", "111", "101", "101", "000", "000"],  # 'N'
    0x4F: ["010", "101", "101", "101", "101", "010", "000", "000"],  # 'O'
    0x50: ["110", "101", "101", "110", "100", "100", "000", "000"],  # 'P'
    0x51: ["010", "101", "101", "101", "111", "011", "001", "000"],  # 'Q'
    0x52: ["110", "101", "101", "110", "101", "101", "000", "000"],  # 'R'
    0x53: ["011", "100", "010", "001", "001", "110", "000", "000"],  # 'S'
    0x54: ["111", "010", "010", "010", "010", "010", "000", "000"],  # 'T'
    0x55: ["101", "101", "101", "101", "101", "111", "000", "000"],  # 'U'
    0x56: ["101", "101", "101", "101", "010", "010", "000", "000"],  # 'V'
    0x57: ["101", "101", "101", "111", "111", "101", "000", "000"],  # 'W'
    0x58: ["101", "101", "010", "010", "101", "101", "000", "000"],  # 'X'
    0x59: ["101", "101", "101", "010", "010", "010", "000", "000"],  # 'Y'
    0x5A: ["111", "001", "010", "010", "100", "111", "000", "000"],  # 'Z'
    0x5B: ["110", "100", "100", "100", "100", "110", "000", "000"],  # '['
    0x5C: ["100", "100", "010", "010", "001", "001", "000", "000"],  # '\'
    0x5D: ["011", "001", "001", "001", "001", "011", "000", "000"],  # ']'
    0x5E: ["010", "101", "000", "000", "000", "000", "000", "000"],  # '^'
    0x5F: ["000", "000", "000", "000", "000", "000", "111", "000"],  # '_'
    0x60: ["100", "010", "000", "000", "000", "000", "000", "000"],  # '`'
    0x61: ["000", "000", "010", "001", "011", "111", "000", "000"],  # 'a'
    0x62: ["100", "100", "110", "101", "101", "110", "000", "000"],  # 'b'
    0x63: ["000", "000", "011", "100", "100", "011", "000", "000"],  # 'c'
    0x64: ["001", "001", "011", "101", "101", "011", "000", "000"],  # 'd'
    0x65: ["000", "000", "010", "111", "100", "011", "000", "000"],  # 'e'
    0x66: ["001", "010", "111", "010", "010", "010", "000", "000"],  # 'f'
    0x67: ["000", "000", "011", "101", "101", "011", "001", "110"],  # 'g'
    0x68: ["100", "100", "110", "101", "101", "101", "000", "000"],  # 'h'
    0x69: ["010", "000", "010", "010", "010", "010", "000", "000"],  # 'i'
    0x6A: ["001", "000", "001", "001", "001", "001", "101", "010"],  # 'j'
    0x6B: ["100", "100", "101", "110", "110", "101", "000", "000"],  # 'k'
    0x6C: ["010", "010", "010", "010", "010", "001", "000", "000"],  # 'l'
    0x6D: ["000", "000", "101", "111", "101", "101", "000", "000"],  # 'm'
    0x6E: ["000", "000", "110", "101", "101", "101", "000", "000"],  # 'n'
    0x6F: ["000", "000", "010", "101", "101", "010", "000", "000"],  # 'o'
    0x70: ["000", "000", "110", "101", "101", "110", "100", "100"],  # 'p'
    0x71: ["000", "000", "011", "101", "101", "011", "001", "001"],  # 'q'
    0x72: ["000", "000", "011", "100", "100", "100", "000", "000"],  # 'r'
    0x73: ["000", "000", "011", "110", "011", "110", "000", "000"],  # 's'
    0x74: ["010", "010", "111", "010", "010", "001", "000", "000"],  # 't'
    0x75: ["000", "000", "101", "101", "101", "011", "000", "000"],  # 'u'
    0x76: ["000", "000", "101", "101", "101", "010", "000", "000"],  # 'v'
    0x77: ["000", "000", "101", "101", "111", "101", "000", "000"],  # 'w'
    0x78: ["000", "000", "101", "010", "010", "101", "000", "000"],  # 'x'
    0x79: ["000", "000", "101", "101", "101", "011", "001", "110"],  # 'y'
    0x7A: ["000", "000", "111", "001", "100", "111", "000", "000"],  # 'z'
    0x7B: ["011", "010", "100", "010", "010", "011", "000", "000"],  # '{'
    0x7C: ["010", "010", "010", "000", "010", "010", "010", "000"],  # '|'
    0x7D: ["110", "010", "001", "010", "010", "110", "000", "000"],  # '}'
    0x7E: ["000", "000", "011", "110", "000", "000", "000", "000"],  # '~'
}


def _unpack_pcf_int(fmt: int, buf: bytes, off: int, code: str) -> int:
    endian = ">" if (fmt & 4) else "<"
    return struct.unpack(endian + code, buf[off : off + struct.calcsize(code)])[0]


def extract_x11_6x10(pcf_path: str):
    data = gzip.open(pcf_path, "rb").read()
    if data[:4] != b"\x01fcp":
        raise RuntimeError(f"Unexpected PCF header in {pcf_path}")
    cnt = struct.unpack("<I", data[4:8])[0]
    tables = {}
    for i in range(cnt):
        t, fmt, sz, off = struct.unpack("<4I", data[8 + 16 * i : 8 + 16 * (i + 1)])
        tables[t] = (fmt, sz, off)

    _, _, boff = tables[8]
    bfmt = struct.unpack("<I", data[boff : boff + 4])[0]
    bcnt = _unpack_pcf_int(bfmt, data, boff + 4, "I")
    offsets = [_unpack_pcf_int(bfmt, data, boff + 8 + 4 * i, "I") for i in range(bcnt)]
    bmp_start = boff + 8 + 4 * bcnt + 16
    pad_bytes = 1 << (bfmt & 3)

    _, _, moff = tables[4]
    mfmt = struct.unpack("<I", data[moff : moff + 4])[0]
    if mfmt & 0x100:
        mcnt = _unpack_pcf_int(mfmt, data, moff + 4, "H")
        metrics = []
        pos = moff + 6
        for _ in range(mcnt):
            lb, rb, mw, asc, desc = [x - 0x80 for x in data[pos : pos + 5]]
            metrics.append((lb, rb, mw, asc, desc))
            pos += 5
    else:
        mcnt = _unpack_pcf_int(mfmt, data, moff + 4, "I")
        metrics = []
        pos = moff + 8
        for _ in range(mcnt):
            vals = struct.unpack((">" if (mfmt & 4) else "<") + "5hH", data[pos : pos + 12])
            metrics.append(vals[:5])
            pos += 12

    _, _, eoff = tables[32]
    efmt = struct.unpack("<I", data[eoff : eoff + 4])[0]
    min_c2 = _unpack_pcf_int(efmt, data, eoff + 4, "H")
    max_c2 = _unpack_pcf_int(efmt, data, eoff + 6, "H")
    min_r = _unpack_pcf_int(efmt, data, eoff + 8, "H")
    max_r = _unpack_pcf_int(efmt, data, eoff + 10, "H")

    def glyph_rows(cp: int):
        r, c = (cp >> 8), (cp & 0xFF)
        if r < min_r or r > max_r or c < min_c2 or c > max_c2:
            return [0] * 10
        idx = (r - min_r) * (max_c2 - min_c2 + 1) + (c - min_c2)
        gi = _unpack_pcf_int(efmt, data, eoff + 14 + 2 * idx, "H")
        if gi == 0xFFFF or gi >= len(metrics):
            return [0] * 10
        lb, _, _, asc, desc = metrics[gi]
        h = asc + desc
        goff = bmp_start + offsets[gi]
        out = [0] * 10
        top_y = 8 - asc
        for row in range(h):
            dest_y = top_y + row
            if 0 <= dest_y < 10:
                raw = data[goff + row * pad_bytes]
                # Mask to 6 pixels wide shifted by left bearing
                if lb >= 0:
                    val = (raw >> lb) & 0xFC
                else:
                    val = (raw << (-lb)) & 0xFC
                out[dest_y] = val
        return out

    ascii_bytes = []
    for cp in range(0x20, 0x7F):
        ascii_bytes.extend(glyph_rows(cp))
    latin1_bytes = []
    for cp in range(0xA0, 0x100):
        latin1_bytes.extend(glyph_rows(cp))
    return ascii_bytes, latin1_bytes


def format_c_array(name: str, data: list, cols: int) -> str:
    lines = [f"static const uint8_t {name}[{len(data)}] = {{"]
    for i in range(0, len(data), cols):
        chunk = ", ".join(f"0x{b:02X}U" for b in data[i : i + cols])
        comma = "," if (i + cols) < len(data) else ""
        lines.append(f"    {chunk}{comma}")
    lines.append("};")
    return "\n".join(lines)


def write_4x8(path: str) -> None:
    ascii_bytes = []
    for cp in range(0x20, 0x7F):
        pattern = FONT_4X8[cp]
        for row_str in pattern:
            byte = 0
            for x in range(3):
                if row_str[x] == "1":
                    byte |= 0x80 >> x
            ascii_bytes.append(byte)

    src = "\n".join(
        [
            "/* SPDX-License-Identifier: GPL-3.0-or-later */",
            "/* Copyright (C) 2026 KR4OYK - David Kuder */",
            "/*",
            " * Public Domain / GPL-3.0-or-later 4x8 monospace ASCII bitmap font (3x7 glyphs)",
            " * for 80x40 rendering on 320x320 embedded displays. Box-drawing and block glyphs",
            " * extend cleanly across full 4x8 cell boundaries via oyk_vt_font_lookup_glyph().",
            " */",
            "",
            '#include "oyk_vt_font.h"',
            "#include <stddef.h>",
            "",
            format_c_array("kVtFont4x8Ascii", ascii_bytes, 8),
            "",
            "static const OykVtFont kVtFont4x8 = {",
            '    "4x8",',
            "    4U,",
            "    8U,",
            "    kVtFont4x8Ascii,",
            "    NULL",
            "};",
            "",
            "const OykVtFont* oyk_vt_font_4x8(void) {",
            "    return &kVtFont4x8;",
            "}",
            "",
        ]
    )
    with open(path, "w", encoding="utf-8") as fp:
        fp.write(src)


def write_6x10(path: str, pcf_path: str) -> None:
    ascii_bytes, latin1_bytes = extract_x11_6x10(pcf_path)
    src = "\n".join(
        [
            "/* SPDX-License-Identifier: GPL-3.0-or-later */",
            "/* Copyright (C) 2026 KR4OYK - David Kuder */",
            "/*",
            " * Generated from X11 misc-fixed 6x10.pcf.gz by scripts/generate_fonts.py.",
            ' * Upstream X11 Font Notice: "Public domain font. Share and enjoy."',
            " * Box-drawing and block glyphs extend cleanly across full 6x10 cell boundaries",
            " * via oyk_vt_font_lookup_glyph().",
            " */",
            "",
            '#include "oyk_vt_font.h"',
            "",
            format_c_array("kVtFont6x10Ascii", ascii_bytes, 10),
            "",
            format_c_array("kVtFont6x10Latin1", latin1_bytes, 10),
            "",
            "static const OykVtFont kVtFont6x10 = {",
            '    "6x10-misc-fixed",',
            "    6U,",
            "    10U,",
            "    kVtFont6x10Ascii,",
            "    kVtFont6x10Latin1",
            "};",
            "",
            "const OykVtFont* oyk_vt_font_6x10(void) {",
            "    return &kVtFont6x10;",
            "}",
            "",
        ]
    )
    with open(path, "w", encoding="utf-8") as fp:
        fp.write(src)


def main() -> int:
    pcf_path = os.environ.get("OYK_VT_X11_6X10_PCF", DEFAULT_PCF)
    if not os.path.isfile(pcf_path):
        print(f"Error: X11 6x10 PCF font not found at {pcf_path}", file=sys.stderr)
        return 1
    write_4x8(os.path.join(ROOT, "src", "vt_font_4x8.c"))
    write_6x10(os.path.join(ROOT, "src", "vt_font_6x10.c"), pcf_path)
    print("[PASS] Generated src/vt_font_4x8.c and src/vt_font_6x10.c")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
