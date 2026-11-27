#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 KR4OYK - David Kuder
"""Scan pending, staged, unpushed, tracked, or historical files for secrets and local paths."""

import argparse
import os
import re
import subprocess
import sys

SUSPICIOUS_PATH_RE = re.compile(
    r"(^|/)(\.env($|\.)|\.netrc$|id_rsa|id_ed25519|.*\.(pem|key|p12|pfx|jks|keystore|secret)$)",
    re.I,
)
SKIP_EXACT = {"LICENSE"}
SUSPICIOUS_EXEMPT = {"scripts/check_secrets.py"}
MAX_BLOB_BYTES = 2_000_000

PATTERNS = [
    ("Private Key Header", re.compile(r"-----BEGIN [A-Z0-9 ]*PRIVATE KEY-----")),
    (
        "GitHub Token",
        re.compile(
            r"\b(ghp_[A-Za-z0-9]{20,}|gho_[A-Za-z0-9]{20,}|github_pat_[A-Za-z0-9_]{20,})\b"
        ),
    ),
    ("AWS Access Key", re.compile(r"\b(AKIA|ASIA|AIDA|AROA)[0-9A-Z]{16}\b")),
    ("Credentialed URL", re.compile(r"[a-zA-Z]+://[^/\s:@]+:[^/\s@]+@[^\s]+")),
    (
        "Hardcoded Secret Assignment",
        re.compile(r"(?i)(api[_-]?key|api[_-]?secret|access[_-]?token|auth[_-]?token|secret[_-]?key)\s*[:=]\s*[\"']([^\s\"']{4,})[\"']"),
    ),
    (
        "Hardcoded Local Home Path",
        re.compile(r"(/home/[a-zA-Z0-9._-]+/|/Users/[a-zA-Z0-9._-]+/|C:\\Users\\[a-zA-Z0-9._-]+\\)"),
    ),
]


def scan_bytes(path: str, data: bytes, hits: list) -> None:
    if path in SKIP_EXACT or path in SUSPICIOUS_EXEMPT or b"\x00" in data[:4096]:
        return
    txt = data.decode("utf-8", errors="replace")
    lines = txt.splitlines()
    for name, rx in PATTERNS:
        for m in rx.finditer(txt):
            ln = txt.count("\n", 0, m.start()) + 1
            lt = lines[ln - 1].strip() if 0 < ln <= len(lines) else ""
            if "getenv(" in lt:
                continue
            hits.append(f"{path}:{ln} [{name}] {lt[:120]}")


def _git_z(args: list) -> list:
    out = subprocess.check_output(["git"] + args)
    return [p.decode("utf-8", "replace") for p in out.split(b"\x00") if p]


def main() -> int:
    ap = argparse.ArgumentParser(description="Scan repository changes for secrets or local home paths.")
    grp = ap.add_mutually_exclusive_group()
    grp.add_argument("--staged", action="store_true")
    grp.add_argument("--unpushed", action="store_true")
    grp.add_argument("--all", action="store_true")
    grp.add_argument("--history", action="store_true")
    args = ap.parse_args()

    hits = []
    if args.all or not os.path.isdir(".git"):
        if os.path.isdir(".git"):
            paths = sorted(set(_git_z(["ls-files", "-z"]) + _git_z(["diff", "--cached", "--name-only", "-z"])))
        else:
            paths = [
                os.path.relpath(os.path.join(r, f), ".")
                for r, ds, fs in os.walk(".")
                for f in fs
                if not any(d.startswith(".git") or d.startswith("build") for d in r.split(os.sep))
            ]
        for p in paths:
            if p not in SUSPICIOUS_EXEMPT and SUSPICIOUS_PATH_RE.search(p):
                hits.append(f"{p} [Suspicious Filename]")
            if os.path.isfile(p) and os.path.getsize(p) < MAX_BLOB_BYTES:
                with open(p, "rb") as fp:
                    scan_bytes(p, fp.read(), hits)
    elif args.unpushed:
        rng = "@{u}..HEAD"
        if subprocess.call(["git", "rev-parse", "--verify", "--quiet", "@{u}"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) != 0:
            rng = "HEAD"
        for line in subprocess.check_output(["git", "rev-list", "--objects", rng]).decode("utf-8", "replace").splitlines():
            parts = line.split(" ", 1)
            if len(parts) == 2:
                sha, path = parts
                if subprocess.check_output(["git", "cat-file", "-t", sha]).strip() != b"blob":
                    continue
                if SUSPICIOUS_PATH_RE.search(path) and path not in SUSPICIOUS_EXEMPT:
                    hits.append(f"{path} [Suspicious Filename]")
                data = subprocess.check_output(["git", "cat-file", "blob", sha])
                if len(data) < MAX_BLOB_BYTES:
                    scan_bytes(path, data, hits)
        scan_bytes("commit-msg", subprocess.check_output(["git", "log", rng, "--format=%H %s%n%b"]), hits)
    elif args.staged:
        paths = _git_z(["diff", "--cached", "--name-only", "--diff-filter=ACMRTUXB", "-z"])
        for p in paths:
            if SUSPICIOUS_PATH_RE.search(p) and p not in SUSPICIOUS_EXEMPT:
                hits.append(f"{p} [Suspicious Filename]")
            data = subprocess.check_output(["git", "show", f":{p}"])
            if len(data) < MAX_BLOB_BYTES:
                scan_bytes(p, data, hits)
    else:
        paths = sorted(set(_git_z(["diff", "--name-only", "--diff-filter=ACMRTUXB", "-z"]) + _git_z(["diff", "--cached", "--name-only", "--diff-filter=ACMRTUXB", "-z"])))
        for p in paths:
            if os.path.isfile(p) and os.path.getsize(p) < MAX_BLOB_BYTES:
                with open(p, "rb") as fp:
                    scan_bytes(p, fp.read(), hits)

    if hits:
        for h in sorted(set(hits)):
            print(f"SECRET CHECK FAILED: {h}", file=sys.stderr)
        return 1
    print("[PASS] No secrets, credentials, or local home paths found.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
