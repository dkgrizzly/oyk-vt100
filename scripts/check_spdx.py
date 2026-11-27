#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 KR4OYK - David Kuder
"""Verify SPDX-License-Identifier and Copyright headers across tracked text files."""

import os
import subprocess
import sys

SKIP_EXACT = {
    "LICENSE",
    "AUTHORS",
    ".gitignore",
    ".gitattributes",
}
BINARY_EXTS = {".png", ".bmp", ".jpg", ".o", ".a", ".exe"}


def main() -> int:
    if os.path.isdir(".git"):
        tracked = subprocess.check_output(["git", "ls-files", "-z"]).split(b"\x00")
        paths = [p.decode("utf-8", "replace") for p in tracked if p]
    else:
        paths = []
        for root, dirs, files in os.walk("."):
            dirs[:] = [d for d in dirs if not d.startswith("build") and d != ".git"]
            for fn in files:
                paths.append(os.path.relpath(os.path.join(root, fn), "."))

    checked = 0
    missing = []
    for path in sorted(paths):
        _, ext = os.path.splitext(path.lower())
        if path in SKIP_EXACT or ext in BINARY_EXTS or not os.path.isfile(path):
            continue
        with open(path, "rb") as fp:
            head = fp.read(768)
        if b"\x00" in head:
            continue
        checked += 1
        txt = head.decode("utf-8", errors="replace")
        if "SPDX-License-Identifier" not in txt or "Copyright (C)" not in txt:
            missing.append(path)

    if missing:
        print(f"SPDX/COPYRIGHT HEADER CHECK FAILED ({len(missing)} file(s)):", file=sys.stderr)
        for m in missing:
            print(f"  - {m}", file=sys.stderr)
        return 1

    print(f"[PASS] SPDX & copyright headers verified across {checked} text files.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
