#!/usr/bin/env python3
"""
TST-BLD-02 / REQ-BLD-13 / REQ-API-04 / REQ-API-05 verification:
1. Parses cmake/public_headers.cmake for the authoritative public header manifest.
2. Verifies every public header exists and contains zero forbidden includes
   (asio, boost/asio, openssl/, sys/socket.h, winsock2.h, windows.h).
3. Compiles each public header standalone in an isolated translation unit using clang++ -std=c++20.
4. Verifies legacy-mixing #error guard in version.h (ADR-045 section 2 negative test).
"""
from __future__ import annotations

import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MANIFEST = ROOT / "cmake" / "public_headers.cmake"
FORBIDDEN_INCLUDE_RE = re.compile(
    r'^\s*#\s*include\s*[<"]\s*(asio|boost/asio|openssl/|sys/socket\.h|winsock2?\.h|windows\.h)',
    re.IGNORECASE | re.MULTILINE,
)


def parse_manifest() -> list[str]:
    text = MANIFEST.read_text(encoding="utf-8")
    m = re.search(r"set\s*\(\s*KCENON_NETWORK_PUBLIC_HEADERS\s+(.*?)\)", text, re.S)
    if not m:
        raise RuntimeError(f"Could not find KCENON_NETWORK_PUBLIC_HEADERS in {MANIFEST}")
    headers = []
    for line in m.group(1).splitlines():
        line = line.split("#", 1)[0].strip()
        if line:
            headers.append(line)
    return headers


def main() -> int:
    cxx = os.environ.get("CXX", "clang++")
    headers = parse_manifest()
    if not headers:
        print("FAIL: public header manifest is empty", file=sys.stderr)
        return 1

    failures = 0
    with tempfile.TemporaryDirectory() as tmpdir:
        tmp = Path(tmpdir)
        for rel in headers:
            hdr_path = ROOT / rel
            if not hdr_path.is_file():
                print(f"FAIL: missing public header {rel}", file=sys.stderr)
                failures += 1
                continue

            content = hdr_path.read_text(encoding="utf-8")
            bad = FORBIDDEN_INCLUDE_RE.search(content)
            if bad:
                print(f"FAIL: forbidden include in {rel}: {bad.group(0).strip()}", file=sys.stderr)
                failures += 1
                continue

            # Strip leading 'include/' for angle-bracket include
            inc = rel[len("include/"):] if rel.startswith("include/") else rel
            tu = tmp / f"check_{inc.replace('/', '_')}.cpp"
            tu.write_text(f"#include <{inc}>\nint main() {{ return 0; }}\n", encoding="utf-8")
            obj = tmp / f"check_{inc.replace('/', '_')}.o"
            cmd = [
                cxx, "-std=c++20", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
                "-I", str(ROOT / "include"),
                "-c", str(tu), "-o", str(obj),
            ]
            res = subprocess.run(cmd, capture_output=True, text=True)
            if res.returncode != 0:
                print(f"FAIL: standalone compile failed for <{inc}>:\n{res.stderr}", file=sys.stderr)
                failures += 1
            else:
                print(f"PASS: <{inc}> standalone compile OK")

        # Negative test (ADR-045 section 2): mixing legacy macro must fail with #error
        neg_tu = tmp / "neg_legacy_mix.cpp"
        neg_tu.write_text(
            "#define NETWORK_SYSTEM_VERSION_MAJOR 1\n"
            "#include <kcenon/network/version.h>\n"
            "int main() { return 0; }\n",
            encoding="utf-8",
        )
        neg_cmd = [
            cxx, "-std=c++20", "-I", str(ROOT / "include"),
            "-fsyntax-only", str(neg_tu),
        ]
        neg_res = subprocess.run(neg_cmd, capture_output=True, text=True)
        if neg_res.returncode == 0:
            print("FAIL: legacy macro mixing guard in version.h did NOT fail!", file=sys.stderr)
            failures += 1
        else:
            print("PASS: legacy macro mixing guard triggered #error as expected (ADR-045)")

    if failures:
        print(f"\nTST-BLD-02 FAILED ({failures} error(s))", file=sys.stderr)
        return 1
    print(f"\nTST-BLD-02 PASSED ({len(headers)} public headers verified, 0 forbidden includes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
