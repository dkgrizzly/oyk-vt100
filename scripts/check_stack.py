#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 KR4OYK - David Kuder
"""Static worst-case per-function stack usage check for src/*.c across color modes."""

import argparse
import glob
import os
import subprocess
import sys
import tempfile

CONFIGS = (
    ("16color", ["-DOYK_VT_ENABLE_256COLOR=0", "-DOYK_VT_ENABLE_TRUECOLOR=0"]),
    ("256color", ["-DOYK_VT_ENABLE_256COLOR=1", "-DOYK_VT_ENABLE_TRUECOLOR=0"]),
    ("24bit", ["-DOYK_VT_ENABLE_256COLOR=1", "-DOYK_VT_ENABLE_TRUECOLOR=1"]),
)


def main() -> int:
    ap = argparse.ArgumentParser(description="Verify src/*.c stack frames stay within budget.")
    ap.add_argument("--limit", type=int, default=1024, help="Maximum allowed frame bytes per function.")
    ap.add_argument("--cc", default="gcc", help="C compiler binary supporting -fstack-usage.")
    args = ap.parse_args()

    sources = sorted(glob.glob(os.path.join("src", "*.c")))
    if not sources:
        print("Error: no C sources found under src/.", file=sys.stderr)
        return 1

    frames = []
    with tempfile.TemporaryDirectory() as td:
        for label, defs in CONFIGS:
            for src in sources:
                base = f"{label}_{os.path.basename(src)}"
                obj = os.path.join(td, base + ".o")
                su = os.path.join(td, base + ".su")
                cmd = [
                    args.cc,
                    "-std=c99",
                    "-Os",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-Wpedantic",
                    "-fstack-usage",
                    "-Iinclude",
                ] + defs + ["-c", src, "-o", obj]
                subprocess.run(cmd, check=True)
                if not os.path.isfile(su):
                    print(f"Error: expected stack-usage file {su} was not generated.", file=sys.stderr)
                    return 1
                with open(su, encoding="utf-8", errors="replace") as fp:
                    for line in fp:
                        parts = line.rstrip("\n").split("\t")
                        if len(parts) >= 3:
                            frames.append((int(parts[1]), parts[2], f"[{label}] {parts[0]}"))

    frames.sort(reverse=True)
    offenders = [f for f in frames if f[0] > args.limit]
    print(f"Stack audit: checked {len(frames)} functions across {len(CONFIGS)} modes (limit={args.limit} B).")
    for size, qual, loc in frames[:8]:
        print(f"  {size:5d} B  [{qual}]  {loc}")

    if offenders:
        print(f"STACK BUDGET EXCEEDED ({len(offenders)} function(s) > {args.limit} B):", file=sys.stderr)
        for size, qual, loc in offenders:
            print(f"  - {size} B [{qual}] {loc}", file=sys.stderr)
        return 1

    print(f"[PASS] All library functions fit within <= {args.limit} B per frame.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
