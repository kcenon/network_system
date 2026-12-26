#!/usr/bin/env python3
"""
Static Quality & Release Gates (ISS-166, ISS-175):
  1. Banned APIs & Patterns Gate (TST-BLD-15, TST-SEC-09):
     - Zero asio includes/references in include/ and src/
     - Zero SSL_CTX_set_keylog_callback calls
     - Zero unsafe C API calls (gets, strcpy, strcat, sprintf, vsprintf, rand, srand)
     - Zero raw std::thread creation in include/ and src/ (REQ-THR-01 / D9)
  2. Excluded Protocols Gate (TST-BLD-18):
     - Zero public API symbols or headers for QUIC, HTTP/2, HTTP/3, gRPC in include/kcenon/network/
  3. Four-Way Version Consistency Gate (TST-BLD-14, REQ-MIG-03):
     - CMakeLists.txt project VERSION == version.h macros == vcpkg.json version-semver
       (and optional --tag / GITHUB_REF_NAME when running on a release tag)
"""
from __future__ import annotations

import argparse
import json
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def strip_cpp_comments_and_strings(text: str) -> str:
    """Strip C/C++ comments while preserving line numbers."""
    out: list[str] = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c == "/" and i + 1 < n and text[i + 1] == "/":
            while i < n and text[i] != "\n":
                i += 1
        elif c == "/" and i + 1 < n and text[i + 1] == "*":
            i += 2
            while i + 1 < n and not (text[i] == "*" and text[i + 1] == "/"):
                if text[i] == "\n":
                    out.append("\n")
                i += 1
            i += 2
        else:
            out.append(c)
            i += 1
    return "".join(out)


def check_banned_apis() -> list[str]:
    errors: list[str] = []
    banned_patterns: list[tuple[str, re.Pattern[str]]] = [
        ("asio include/symbol", re.compile(r"(?:#\s*include\s*[<\"][^>\"]*asio|\b(?:boost::)?asio::)")),
        ("SSL_CTX_set_keylog_callback", re.compile(r"\bSSL_CTX_set_keylog_callback\b")),
        ("unsafe C API (gets/strcpy/strcat/sprintf/vsprintf)", re.compile(r"\b(?:gets|strcpy|strcat|sprintf|vsprintf)\s*\(")),
        ("weak PRNG (rand/srand)", re.compile(r"(?<!\w)(?:std::)?(?:rand|srand)\s*\(")),
        ("raw std::thread in library", re.compile(r"\bstd::(?:j)?thread\b")),
    ]

    scan_dirs = [ROOT / "include", ROOT / "src"]
    for base in scan_dirs:
        if not base.exists():
            continue
        for path in sorted(base.rglob("*")):
            if path.suffix not in {".h", ".hpp", ".cpp", ".cc"}:
                continue
            raw = path.read_text(encoding="utf-8")
            stripped = strip_cpp_comments_and_strings(raw)
            rel = path.relative_to(ROOT)
            for label, pat in banned_patterns:
                if label == "raw std::thread in library" and str(rel) == "src/integration/execution_env.cpp":
                    continue
                for m in pat.finditer(stripped):
                    line_no = stripped.count("\n", 0, m.start()) + 1
                    errors.append(f"[TST-BLD-15/TST-SEC-09] {rel}:{line_no}: banned {label}: {m.group(0)!r}")
    return errors


def check_excluded_protocols() -> list[str]:
    errors: list[str] = []
    # ADR-028: HTTP/2, gRPC, QUIC, and HTTP/3 are adopted as optional sans-I/O & OpenSSL-QUIC modules.
    # Plaintext HTTP/2 (h2c) remains permanently excluded (REQ-SEC-02, ADR-025).
    excluded_pat = re.compile(r"\bh2c\b", re.IGNORECASE)
    pub_dir = ROOT / "include" / "kcenon" / "network"
    if not pub_dir.exists():
        return ["[TST-BLD-18] include/kcenon/network directory not found"]

    for path in sorted(pub_dir.rglob("*")):
        if not path.is_file():
            continue
        rel = path.relative_to(ROOT)
        if excluded_pat.search(path.name):
            errors.append(f"[TST-BLD-18] {rel}: excluded protocol header name")
        if path.suffix in {".h", ".hpp"}:
            stripped = strip_cpp_comments_and_strings(path.read_text(encoding="utf-8"))
            for m in excluded_pat.finditer(stripped):
                line_no = stripped.count("\n", 0, m.start()) + 1
                errors.append(f"[TST-BLD-18] {rel}:{line_no}: excluded protocol public symbol {m.group(0)!r}")
    return errors


def check_four_way_version(git_tag: str | None) -> tuple[list[str], str]:
    errors: list[str] = []

    # 0. Optional SSOT root VERSION file
    version_file = ROOT / "VERSION"
    file_ver = ""
    if version_file.exists():
        raw_ver = version_file.read_text(encoding="utf-8").strip()
        file_ver = re.sub(r"[-+].*$", "", raw_ver)

    # 1. CMakeLists.txt
    cmake_text = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    m_cmake = re.search(
        r"project\s*\(\s*(?:kcenon_network|network_system)\b[^)]*VERSION\s+(\d+\.\d+\.\d+)",
        cmake_text,
        re.S,
    )
    if m_cmake:
        cmake_ver = m_cmake.group(1)
    elif re.search(
        r"file\s*\(\s*READ\b[^)]*VERSION[^)]*\)", cmake_text, re.S
    ) and re.search(
        r"project\s*\(\s*(?:kcenon_network|network_system)\b[^)]*VERSION\s+\$\{[^}]+\}",
        cmake_text,
        re.S,
    ):
        cmake_ver = file_ver
    else:
        cmake_ver = ""
    if not cmake_ver:
        errors.append(
            "[TST-BLD-14] CMakeLists.txt: could not parse project(network_system VERSION X.Y.Z or VERSION file reference)"
        )

    # 2. include/kcenon/network/version.h
    vh_text = (ROOT / "include" / "kcenon" / "network" / "version.h").read_text(encoding="utf-8")
    maj = re.search(r"#define\s+KCENON_NETWORK_VERSION_MAJOR\s+(\d+)", vh_text)
    min_ = re.search(r"#define\s+KCENON_NETWORK_VERSION_MINOR\s+(\d+)", vh_text)
    pat = re.search(r"#define\s+KCENON_NETWORK_VERSION_PATCH\s+(\d+)", vh_text)
    hdr_ver = f"{maj.group(1)}.{min_.group(1)}.{pat.group(1)}" if (maj and min_ and pat) else ""
    if not hdr_ver:
        errors.append("[TST-BLD-14] version.h: could not parse KCENON_NETWORK_VERSION_{MAJOR,MINOR,PATCH}")

    # 3. vcpkg.json
    vcpkg_path = ROOT / "vcpkg.json"
    vcpkg_ver = ""
    if not vcpkg_path.exists():
        errors.append("[TST-BLD-14] vcpkg.json not found")
    else:
        data = json.loads(vcpkg_path.read_text(encoding="utf-8"))
        vcpkg_ver = str(data.get("version-semver", ""))
        if not vcpkg_ver:
            errors.append("[TST-BLD-14] vcpkg.json: missing version-semver")

    # Compare repo version sources (plus SSOT VERSION file when present)
    versions = {"CMakeLists.txt": cmake_ver, "version.h": hdr_ver, "vcpkg.json": vcpkg_ver}
    if version_file.exists():
        if not file_ver:
            errors.append("[TST-BLD-14] VERSION: empty or invalid version string")
        versions["VERSION"] = file_ver

    # 4. Optional Git release tag
    tag = git_tag
    if tag is None:
        ref = os.environ.get("GITHUB_REF_NAME", "")
        if re.match(r"^v\d+\.\d+\.\d+$", ref):
            tag = ref
    if tag:
        tag_ver = tag[1:] if tag.startswith("v") else tag
        versions["git-tag"] = tag_ver

    distinct = {v for v in versions.values() if v}
    if len(distinct) != 1:
        errors.append(f"[TST-BLD-14] Version mismatch across sources: {versions}")

    return errors, cmake_ver


def main() -> int:
    parser = argparse.ArgumentParser(description="Run static quality and version consistency gates.")
    parser.add_argument("--tag", default=None, help="Optional release tag (e.g. v1.0.0) for 4-way check")
    args = parser.parse_args()

    all_errors: list[str] = []
    all_errors.extend(check_banned_apis())
    all_errors.extend(check_excluded_protocols())
    ver_errors, ver = check_four_way_version(args.tag)
    all_errors.extend(ver_errors)

    if all_errors:
        for e in all_errors:
            print(e, file=sys.stderr)
        return 1

    print(
        f"[PASS] check_gates: banned APIs=0, excluded protocols=0, "
        f"version consistency OK ({ver})"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
