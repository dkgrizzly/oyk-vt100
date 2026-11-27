#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 KR4OYK - David Kuder
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT_DIR}"

echo "=== CI STEP: spdx ==="
python3 scripts/check_spdx.py

echo "=== CI STEP: secrets ==="
python3 scripts/check_secrets.py --all

echo "=== CI STEP: stack ==="
python3 scripts/check_stack.py --limit 1024

TMP_CI="$(mktemp -d)"
trap 'rm -rf "${TMP_CI}"' EXIT

for mode in 16color 256color 24bit; do
    case "${mode}" in
        16color)  c256=0; c24=0 ;;
        256color) c256=1; c24=0 ;;
        24bit)    c256=1; c24=1 ;;
    esac
    echo "=== CI STEP: ${mode} (-DOYK_VT_WERROR=ON -DOYK_VT_SANITIZE=ON) ==="
    cmake -S "${ROOT_DIR}" -B "${TMP_CI}/${mode}" \
        -DOYK_VT_WERROR=ON \
        -DOYK_VT_SANITIZE=ON \
        -DOYK_VT_ENABLE_256COLOR="${c256}" \
        -DOYK_VT_ENABLE_TRUECOLOR="${c24}" >/dev/null
    cmake --build "${TMP_CI}/${mode}" -j
    ctest --test-dir "${TMP_CI}/${mode}" --output-on-failure
done

echo "[PASS] oyk-vt100 CI pipeline succeeded across spdx, secrets, stack, and all 3 color modes."
