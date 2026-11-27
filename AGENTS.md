<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 KR4OYK - David Kuder -->

# Agent & Contributor Guidelines

This file defines mandatory rules for AI coding agents and contributors working in `oyk-vt100`.

## 1. SPDX & Copyright Headers

Every source, build, script, configuration, and documentation file created or modified in this repository MUST include an SPDX license identifier and copyright header matching the comment style of its neighboring files:

- **C / C++ headers & sources** (`include/`, `src/`, `tests/`):
  ```c
  /* SPDX-License-Identifier: GPL-3.0-or-later */
  /* Copyright (C) 2026 KR4OYK - David Kuder */
  ```
- **Scripts & CMake files** (`CMakeLists.txt`, `scripts/*.py`, `scripts/*.sh`):
  ```sh
  # SPDX-License-Identifier: GPL-3.0-or-later
  # Copyright (C) 2026 KR4OYK - David Kuder
  ```
  *(Keep `#!/usr/bin/env ...` on line 1 for scripts with a shebang, with SPDX and copyright on lines 2–3.)*
- **Markdown files** (`*.md`):
  ```markdown
  <!-- SPDX-License-Identifier: GPL-3.0-or-later -->
  <!-- Copyright (C) 2026 KR4OYK - David Kuder -->
  ```
- **Verbatim third-party license texts** (`LICENSE`): Do NOT modify or prepend headers to `LICENSE`.

## 2. Attribution & Forking Rules

1. **Retain upstream attribution**: Keep `LICENSE`, `AUTHORS`, and existing copyright lines (including Martin K. Schröder 2014, Skip Hansen 2019, and X11 `misc-fixed` Public Domain font notices) intact across all derived files.
2. **Append, never replace**: When forking or modifying files, add new copyright lines **below** existing copyright lines — **never** replace upstream copyright holders.
3. **Font licensing integrity**: Never embed GPL-2.0-only bitmap font data into this `GPL-3.0-or-later` codebase. Only Public Domain, permissive, or GPL-3.0-compatible font data may be bundled.

## 3. Language Convention

- Use **US English** spelling and phrasing consistently in all code identifiers, comments, documentation, and Git commit messages (`color`, `behavior`, `initialize`, `license`, `center`).

## 4. Technical Invariants & Portability

- **Strict C99 core & C++98 wrapper**: Core sources (`src/*.c`, `include/oyk_vt*.h`) MUST compile cleanly under `-std=c99 -Wall -Wextra -Werror -Wpedantic`; C++ wrapper (`include/oyk_vt100.hpp`, `tests/*.cpp`) MUST compile cleanly under `-std=c++98 -fno-exceptions -fno-rtti -Wall -Wextra -Werror -Wpedantic`.
- **Zero dynamic allocation & zero STL**: Never use `malloc`/`calloc`/`realloc`/`free`, STL containers, exceptions, or RTTI anywhere in library code.
- **Portable integer widths**: Avoid assuming 32-bit `int`; support 16-bit and 64-bit targets via `<stdint.h>` exact-width types.
- **1,024-byte stack limit**: Every function in `src/*.c` MUST keep its static stack frame `<= 1,024` bytes across all color-mode configurations (`python3 scripts/check_stack.py --limit 1024`).
- **Color compile-time switches**: Always keep `OYK_VT_ENABLE_256COLOR=0/1` and `OYK_VT_ENABLE_TRUECOLOR=0/1` cleanly separated and tested so constrained MCUs (e.g., RP2040) shed lookup tables and shrink cell structs.

## 5. Mandatory Unit Tests & Fuzzing

- **Color-switch matrix**: Every change MUST build and pass CTest across all 3 supported color configurations:
  - 16-color (`OYK_VT_ENABLE_256COLOR=0`, `OYK_VT_ENABLE_TRUECOLOR=0`)
  - 256-color (`OYK_VT_ENABLE_256COLOR=1`, `OYK_VT_ENABLE_TRUECOLOR=0`)
  - 24-bit TrueColor (`OYK_VT_ENABLE_256COLOR=1`, `OYK_VT_ENABLE_TRUECOLOR=1`)
- **Parser, box-drawing & scroll invariants**: Maintain automated unit tests verifying SGR parsing & palette quantization, DEC/UTF-8 edge-to-edge box-drawing glyph coverage across both `4x8` and `6x10` fonts, O(1) row-map scrolling, minimal dirty-write repaint counts, and hardware vertical-scroll integration.
- **Seeded mutation fuzzing**: Run `oyk_vt100_fuzz_tests` under ASan/UBSan across malformed CSI/ESC/SGR/UTF-8 byte streams to guarantee zero out-of-bounds reads, writes, or signed overflows.
- **Full CI gate**: Run `./scripts/ci.sh` cleanly after changes.

## 6. Secrets, Credentials & Local Paths

- Never commit API keys, tokens, credentials, private keys, or hardcoded local home paths (`/home/<user>/`, `/Users/<user>/`, `C:\Users\<user>\`).
- Always run `python3 scripts/check_spdx.py` and `python3 scripts/check_secrets.py --staged` (and `--unpushed` before pushing).
