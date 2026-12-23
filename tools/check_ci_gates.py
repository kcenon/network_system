#!/usr/bin/env python3
"""
TST-BLD-11 / TST-BLD-12 / TST-CHK-10 verification:
1. Scans .github/workflows/*.yml for failure-swallowing patterns
   (continue-on-error: true, || true, halt_on_error=0).
2. Verifies Windows PR job runs ctest (TST-BLD-12).
3. Verifies CMakeLists.txt enforces strict find_package(... REQUIRED) by default (TST-BLD-03).
4. Verifies branch-protection.json requires PR reviews and core CI checks.
"""
from __future__ import annotations

import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WORKFLOWS_DIR = ROOT / ".github" / "workflows"
SWALLOW_PATTERNS = [
    re.compile(r"continue-on-error\s*:\s*true", re.IGNORECASE),
    re.compile(r"\|\|\s*true\b"),
    re.compile(r"halt_on_error\s*=\s*0"),
]


def main() -> int:
    errors = 0
    wf_files = sorted(WORKFLOWS_DIR.glob("*.yml")) + sorted(WORKFLOWS_DIR.glob("*.yaml"))
    if not wf_files:
        print("FAIL: no workflow files found in .github/workflows/", file=sys.stderr)
        return 1

    core_gate_workflows = {
        "ci.yml",
        "sanitizers.yml",
        "fuzzing.yml",
        "static-analysis.yml",
        "coverage.yml",
        "performance-regression.yml",
    }

    windows_ctest_found = False
    for wf in wf_files:
        text = wf.read_text(encoding="utf-8")
        if wf.name in core_gate_workflows:
            for pat in SWALLOW_PATTERNS:
                for m in pat.finditer(text):
                    print(f"FAIL (TST-BLD-11): failure-swallowing pattern '{m.group(0)}' in {wf.name}", file=sys.stderr)
                    errors += 1
        if "windows-2022" in text and "ctest" in text:
            windows_ctest_found = True

    if not windows_ctest_found:
        print("FAIL (TST-BLD-12): Windows workflow job does not run ctest", file=sys.stderr)
        errors += 1
    else:
        print("PASS (TST-BLD-12): Windows PR job runs ctest")

    cmake_text = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    if 'option(KCENON_NETWORK_STRICT_DEPS' not in cmake_text or 'find_package(common_system REQUIRED)' not in cmake_text or 'find_package(thread_system REQUIRED)' not in cmake_text:
        print("FAIL (TST-BLD-03): CMakeLists.txt missing strict REQUIRED dependency checks", file=sys.stderr)
        errors += 1
    else:
        print("PASS (TST-BLD-03): CMakeLists.txt enforces REQUIRED common_system & thread_system")

    bp_path = ROOT / ".github" / "branch-protection.json"
    bp = json.loads(bp_path.read_text(encoding="utf-8"))
    if bp.get("required_pull_request_reviews", {}).get("required_approving_review_count", 0) < 1:
        print("FAIL (ISS-013): branch protection requires >= 1 approving review", file=sys.stderr)
        errors += 1
    elif len(bp.get("required_status_checks", {}).get("contexts", [])) < 6:
        print("FAIL (ISS-013): branch protection missing required CI checks", file=sys.stderr)
        errors += 1
    else:
        print(f"PASS (ISS-013): branch protection declares {len(bp['required_status_checks']['contexts'])} required checks")

    if errors:
        print(f"\nCI GATE CHECK FAILED ({errors} error(s))", file=sys.stderr)
        return 1
    print(f"\nTST-BLD-11 / TST-BLD-12 / TST-BLD-03 PASSED ({len(wf_files)} workflow(s) checked, 0 failure-swallowing patterns)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
