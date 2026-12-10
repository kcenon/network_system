#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Detailed development issue generator for network_system.

Usage: python3 -I tools/build_issues.py
Inputs:
  - docs/design/plan/execution/wbs.md (220 WBS tasks)
  - docs/design/plan/test/test-items.md (229 test items)
  - docs/design/plan/test/test-plan.md (§4.2 CI matrix K-01..K-22, §11.2 phase gate units)
  - docs/design/plan/security/security-plan.md (§2 control tables)
Outputs:
  - docs/design/plan/issues/README.md (epic summary and test linkage statistics)
  - docs/design/plan/issues/epic-*.md (220 detailed development issues across 8 epics, 100% test linkage)
Uses only the Python standard library.
"""
import collections
import os
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WBS_PATH = ROOT / "docs" / "design" / "plan" / "execution" / "wbs.md"
TEST_ITEMS_PATH = ROOT / "docs" / "design" / "plan" / "test" / "test-items.md"
TEST_PLAN_PATH = ROOT / "docs" / "design" / "plan" / "test" / "test-plan.md"
OUT_DIR = ROOT / "docs" / "design" / "plan" / "issues"

ID_RE = re.compile(
    r"(?P<pfx>REQ-[A-Z]+-|TST-[A-Z]+-|SC-|PV-|ASM-|ADR-|RISK-|WBS-(?:\d+|J\d)\.)(?P<num>\d+)"
)
CONT_RE = re.compile(
    r"`?\s*(?P<sep>~|,|·)\s*`?(?P<pfx2>REQ-[A-Z]+-|TST-[A-Z]+-|SC-|PV-|ASM-|ADR-|RISK-)?(?P<num2>\d+)`?"
    r"(?![\dA-Za-z%.\-])"
)
WIDTH = {"ADR-": 3}

EPICS = [
    ("0", "epic-00-prep-and-pv.md", "Epic 0: Phase 0 — Preparation, User Decisions, CI Skeleton, and Pre-Verification (PV)", "Phase 0: Prep & Pre-Verification"),
    ("1", "epic-01-runtime-core.md", "Epic 1: Phase 1 — Core Runtime (OS Multiplexing · Loop · Timers · Backpressure · Execution Environment)", "Phase 1: Runtime Core"),
    ("2", "epic-02-tls-layer.md", "Epic 2: Phase 2 — TLS Transform Layer and Crypto Policy (OpenSSL 3.5/4.0/4.1)", "Phase 2: TLS"),
    ("3", "epic-03-protocol-cores.md", "Epic 3: Phase 3 — Protocol Cores and Adapters (HTTP/1.1 Client · WebSocket)", "Phase 3: Protocols"),
    ("4", "epic-04-api-compat.md", "Epic 4: Phase 4 — Public API, Compatibility Layer, and Packaging", "Phase 4: Compatibility & Public API"),
    ("5", "epic-05-release-readiness.md", "Epic 5: Phase 5 — Release Readiness and Gates G-1~G-11", "Phase 5: Release Readiness"),
    ("6", "epic-06-migration.md", "Epic 6: Phase 6 — Downstream Consumer Migration and Legacy Repository Archival", "Phase 6: Migration"),
    ("J", "epic-j-deferred-protocols.md", "Epic J: Post-Decision-Point Protocols (J-1 ~ J-4)", "Phase J1~J4: Post-Decision-Point"),
]

# Phase-level default gate tests when an issue is a governance/decision/PV/research prep task
PHASE_GATE_TESTS = {
    "0": ["TST-BLD-11", "TST-CHK-10"],
    "1": ["TST-CON-01", "TST-SIM-01", "TST-BLD-01"],
    "2": ["TST-SIM-20", "TST-INT-18", "TST-BLD-04"],
    "3": ["TST-UNIT-04", "TST-UNIT-16", "TST-FUZ-01", "TST-CNF-01"],
    "4": ["TST-API-01", "TST-API-06", "TST-API-07", "TST-BLD-02"],
    "5": ["TST-SEC-01", "TST-SEC-02", "TST-BLD-11", "TST-BLD-18", "TST-PERF-02"],
    "6": ["TST-IOP-02", "TST-CHK-01", "TST-CHK-02", "TST-CHK-03", "TST-CHK-04"],
    "J": ["TST-HLD-01", "TST-HLD-02", "TST-HLD-03", "TST-HLD-04", "TST-HLD-05", "TST-HLD-06", "TST-HLD-07"],
}

# Specific fallback test links for Phase 0 / governance / research / J-stage tasks
TOPIC_TEST_HINTS = [
    (r"PV-01|backend|epoll|kqueue|IOCP|ADR-001", ["TST-CON-01", "TST-CON-02", "TST-PERF-01"]),
    (r"PV-02|thread model|loop count|ADR-002", ["TST-SIM-10", "TST-INT-01", "TST-INT-02"]),
    (r"PV-03|stop gate|shutdown|stop|ADR-003", ["TST-SIM-13", "TST-SIM-14", "TST-INT-11", "TST-INT-13"]),
    (r"PV-04|buffer|send|transmit|backpressure|ADR-005|ADR-006", ["TST-SIM-07", "TST-SIM-08", "TST-FLT-05"]),
    (r"PV-05|coroutine|awaitable|ADR-010", ["TST-SIM-01", "TST-INT-01"]),
    (r"PV-06|seam|simulation|sys_api|ADR-011", ["TST-CON-01", "TST-FLT-01", "TST-SIM-01"]),
    (r"PV-07|Windows|AcceptEx|ConnectEx", ["TST-CON-05", "TST-CON-06", "TST-FLT-08"]),
    (r"PV-08|macOS|kqueue|EV_CLEAR", ["TST-CON-02", "TST-FLT-03"]),
    (r"PV-09|thread_system|D9|ADR-009", ["TST-LIFE-01", "TST-LIFE-02", "TST-INT-40"]),
    (r"PV-10|PV-11|clock|timer|deadline|ADR-007", ["TST-UNIT-01", "TST-SIM-02", "TST-SIM-03", "TST-SIM-04", "TST-SIM-05"]),
    (r"PV-12|observability|telemetry|logger|logging|ADR-012", ["TST-SIM-32", "TST-SEC-11", "TST-INT-45"]),
    (r"PV-13|PV-34|B·K|B\*K|first flight|K_max|\bH\b", ["TST-SIM-27", "TST-PERF-03", "TST-SEC-05"]),
    (r"PV-14|reclaim|reclamation|D11|ADR-041", ["TST-LIFE-10", "TST-LIFE-11", "TST-LIFE-12"]),
    (r"PV-15|thread count", ["TST-LIFE-01", "TST-SIM-01"]),
    (r"PV-20|PV-21|PV-22|SSL_shutdown|BIO pair|transform layer|ADR-020", ["TST-SIM-20", "TST-SIM-21", "TST-SIM-24", "TST-SIM-25"]),
    (r"PV-23|PV-35|ticket|session callback", ["TST-INT-26", "TST-FLT-13"]),
    (r"PV-24|PV-26|trust anchor|pinning|pinned|ADR-022", ["TST-INT-18", "TST-INT-20", "TST-INT-21"]),
    (r"PV-25|ossl_compat|OpenSSL|ADR-021", ["TST-BLD-04", "TST-BLD-05", "TST-BLD-12", "TST-INT-36"]),
    (r"PV-27|keylog|key logging|ADR-027", ["TST-SEC-08", "TST-SEC-10"]),
    (r"PV-31|random|CSPRNG|crypto_random", ["TST-UNIT-17", "TST-FLT-13", "TST-BLD-15"]),
    (r"PV-32|HTTP|WebSocket|MUST|llhttp|ADR-024|ADR-025|ADR-026", ["TST-UNIT-04", "TST-UNIT-16", "TST-CNF-01", "TST-CNF-05"]),
    (r"PV-33|control marker|mutation|ADR-023|ADR-050", ["TST-SEC-01", "TST-SEC-02", "TST-SEC-03"]),
    (r"PV-36|TLS client MUST", ["TST-CNF-07", "TST-IOP-01"]),
    (r"PV-40|PV-41|PV-42|PV-43|PV-44|PV-45|PV-46|PV-47|PV-48|PV-49|PV-50|PV-51|corpus|compat|ADR-04", ["TST-API-01", "TST-API-06", "TST-API-07", "TST-UNIT-22"]),
    (r"common_system|error constant|error code|ADR-048", ["TST-UNIT-03", "TST-UNIT-22"]),
    (r"J-1|HTTP/1\.1 server|compression", ["TST-HLD-02", "TST-UNIT-08"]),
    (r"J-2|HTTP/2|gRPC", ["TST-HLD-03", "TST-HLD-04"]),
    (r"J-3|QUIC", ["TST-HLD-05", "TST-HLD-06"]),
    (r"J-4|DTLS", ["TST-HLD-07"]),
    (r"SBOM|sign|signing|signature|provenance|SECURITY|vulnerability|SCA|CRA|SOUP|regulatory|compliance", ["TST-CHK-01", "TST-CHK-05", "TST-CHK-06", "TST-CHK-07"]),
    (r"migrat|consumer|vcpkg|archiv|database_server|messaging_system|pacs_|file_trans|dicom_viewer|monitoring_system|common_game", ["TST-API-01", "TST-API-07", "TST-IOP-02", "TST-CHK-04"]),
    (r"performance|baseline|regression|PERF", ["TST-PERF-01", "TST-PERF-02", "TST-PERF-05", "TST-PERF-06"]),
    (r"FIPS", ["TST-BLD-04", "TST-INT-18"]),
]

# Extended test techniques (test-plan.md §14) matching rules
EXTENDED_HINTS = [
    (r"http1|parser|serializ|ws_frame|frame|protocol|MUST", "Differential testing · Grammar-based fuzzing"),
    (r"timer|queue|backpressure|state machine|transform layer|stream_conn", "Property-based testing (RapidCheck)"),
    (r"deadline|timeout|backend|epoll|kqueue|IOCP|socket|backpressure", "Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy)"),
    (r"CAS|gate|slot|generation|stop|reclaim|thread|atomic|serializ", "Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)"),
    (r"limit|control|mutation|SC-|REQ-SEC-04|DoS|handshake", "Automated mutation testing (Mull) · Adversarial DoS load testing"),
    (r"consumer|migrat|compat|corpus|facade|pacs_|messaging_|common_game|file_trans", "Consumer-driven contract testing · Shadow/soak testing"),
    (r"ABI|shared library|header|packag|distribut", "Automated ABI regression testing (libabigail/abidiff)"),
    (r"QUIC|DTLS|cookie|token|secret", "Timing & side-channel testing (dudect)"),
]


def norm(pfx, num):
    if pfx.startswith("WBS-"):
        return pfx + str(int(num))
    w = WIDTH.get(pfx, 2)
    return pfx + str(int(num)).zfill(w)


def extract_ids(text, kinds=None):
    out, seen = [], set()

    def add(x):
        if kinds and not x.startswith(kinds):
            return
        if x not in seen:
            seen.add(x)
            out.append(x)

    for m in ID_RE.finditer(text):
        pfx, num = m.group("pfx"), int(m.group("num"))
        add(norm(pfx, num))
        pos, last = m.end(), num
        while True:
            c = CONT_RE.match(text, pos)
            if not c:
                break
            p2 = c.group("pfx2") or pfx
            n2 = int(c.group("num2"))
            if p2 != pfx:
                break
            if c.group("sep") == "~" and n2 > last and n2 - last < 200:
                for k in range(last + 1, n2 + 1):
                    add(norm(pfx, k))
            else:
                add(norm(pfx, n2))
            last = n2
            pos = c.end()
    return out


def parse_test_items():
    items = {}
    req2tst = collections.defaultdict(list)
    sc2tst = collections.defaultdict(list)
    for line in TEST_ITEMS_PATH.read_text(encoding="utf-8").splitlines():
        if not line.startswith("| TST-"):
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) < 9:
            continue
        tid, desc, req_col, sc_col, layer, env, defect, criteria, state = cells[:9]
        reqs = extract_ids(req_col, ("REQ-",))
        scs = extract_ids(sc_col, ("SC-",))
        items[tid] = {
            "id": tid,
            "desc": desc,
            "reqs": reqs,
            "scs": scs,
            "layer": layer,
            "env": env,
            "criteria": criteria,
            "state": state,
        }
        for r in reqs:
            if tid not in req2tst[r]:
                req2tst[r].append(tid)
        for s in scs:
            if tid not in sc2tst[s]:
                sc2tst[s].append(tid)
    return items, req2tst, sc2tst


def parse_ci_matrix():
    """Map test IDs and layers to CI cells K-01..K-22 from test-plan.md §4.2."""
    layer2k = collections.defaultdict(list)
    tst2k = collections.defaultdict(list)
    in_sec = False
    for line in TEST_PLAN_PATH.read_text(encoding="utf-8").splitlines():
        if line.startswith("### 4.2"):
            in_sec = True
            continue
        if in_sec and line.startswith("### "):
            break
        if in_sec and line.startswith("| K-"):
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            if len(cells) < 6:
                continue
            kid, plat, cfg, ossl, layers_col, freq = cells[:6]
            # Extract explicit test IDs like SEC-01, BLD-05, FLT-09, INT-35, CHK-10
            for m in re.finditer(r"\b(UNIT|CON|FLT|SIM|INT|LIFE|FUZ|CNF|IOP|PERF|SEC|API|BLD|CHK)-(\d{2})(?:~(\d{2}))?", layers_col):
                pfx, n1, n2 = m.group(1), int(m.group(2)), m.group(3)
                end_n = int(n2) if n2 else n1
                for k in range(n1, end_n + 1):
                    tid = f"TST-{pfx}-{k:02d}"
                    if kid not in tst2k[tid]:
                        tst2k[tid].append(kid)
            # Extract whole layer mentions
            for lyr in ("UNIT", "CON", "FLT", "SIM", "INT", "LIFE", "FUZ", "CNF", "IOP", "PERF", "SEC", "API", "BLD"):
                if re.search(rf"\b{lyr}\b(?!-)", layers_col):
                    if kid not in layer2k[lyr]:
                        layer2k[lyr].append(kid)
    return layer2k, tst2k


def get_ci_cells(tid, layer, layer2k, tst2k):
    cells = list(tst2k.get(tid, []))
    if not cells:
        cells = list(layer2k.get(layer, []))
    return cells


def parse_wbs():
    tasks = []
    cur_section = ""
    cur_subsection = ""
    for line in WBS_PATH.read_text(encoding="utf-8").splitlines():
        if line.startswith("## "):
            cur_section = line[3:].strip()
            cur_subsection = ""
            continue
        if line.startswith("### "):
            cur_subsection = line[4:].strip()
            continue
        if not line.startswith("| WBS-"):
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) < 9:
            continue
        wid, name, desc, deps, rel_ids, deliverable, effort, basis, is_new = cells[:9]
        phase = wid.split("-")[1].split(".")[0]
        epic_key = "J" if phase.startswith("J") else phase
        tasks.append({
            "wbs": wid,
            "epic": epic_key,
            "phase": phase,
            "section": cur_section,
            "subsection": cur_subsection,
            "name": name,
            "desc": desc,
            "deps": deps,
            "rel_ids_raw": rel_ids,
            "deliverable": deliverable,
            "effort": effort,
            "basis": basis,
            "is_new": is_new,
        })
    return tasks


def md_escape(s):
    return s.replace("|", "\\|").replace("\n", " ")


def main():
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    test_items, req2tst, sc2tst = parse_test_items()
    layer2k, tst2k = parse_ci_matrix()
    tasks = parse_wbs()

    # Assign sequential issue IDs ISS-001..ISS-220 and map WBS -> ISS
    wbs2iss = {}
    for idx, t in enumerate(tasks, 1):
        t["issue_id"] = f"ISS-{idx:03d}"
        wbs2iss[t["wbs"]] = t["issue_id"]

    # Resolve tests for every single task (guaranteed >= 1 linked test)
    stats = {
        "total": len(tasks),
        "direct_tst": 0,
        "transitive_tst": 0,
        "gate_hint_tst": 0,
        "zero_tst": 0,
        "covered_tids": set(),
    }

    for t in tasks:
        combined = f"{t['name']} {t['desc']} {t['rel_ids_raw']}"
        direct = [x for x in extract_ids(combined, ("TST-",)) if x in test_items]
        reqs = extract_ids(t["rel_ids_raw"], ("REQ-",))
        scs = extract_ids(t["rel_ids_raw"], ("SC-",))
        adrs = extract_ids(t["rel_ids_raw"], ("ADR-",))
        pvs = extract_ids(t["rel_ids_raw"], ("PV-",))
        asms = extract_ids(t["rel_ids_raw"], ("ASM-",))
        risks = extract_ids(t["rel_ids_raw"], ("RISK-",))

        transitive = []
        for r in reqs:
            for tid in req2tst.get(r, []):
                if tid not in direct and tid not in transitive:
                    transitive.append(tid)
        for s in scs:
            for tid in sc2tst.get(s, []):
                if tid not in direct and tid not in transitive:
                    transitive.append(tid)

        gate_tests = []
        if not direct and not transitive:
            for pat, tids in TOPIC_TEST_HINTS:
                if re.search(pat, combined, re.I):
                    for tid in tids:
                        if tid in test_items and tid not in gate_tests:
                            gate_tests.append(tid)
            if not gate_tests:
                for tid in PHASE_GATE_TESTS[t["epic"]]:
                    if tid in test_items and tid not in gate_tests:
                        gate_tests.append(tid)

        all_tests = direct + transitive + gate_tests
        if direct:
            stats["direct_tst"] += 1
        elif transitive:
            stats["transitive_tst"] += 1
        elif gate_tests:
            stats["gate_hint_tst"] += 1
        else:
            stats["zero_tst"] += 1

        for tid in all_tests:
            stats["covered_tids"].add(tid)

        # Collect CI cells
        ci_cells = []
        for tid in all_tests[:12]:
            lyr = test_items[tid]["layer"]
            for k in get_ci_cells(tid, lyr, layer2k, tst2k):
                if k not in ci_cells:
                    ci_cells.append(k)
        ci_cells.sort(key=lambda x: int(x.split("-")[1]))

        # Collect extended test techniques (§14)
        ext = []
        for pat, lbl in EXTENDED_HINTS:
            if re.search(pat, combined, re.I) and lbl not in ext:
                ext.append(lbl)

        # Map prerequisite WBS to ISS
        dep_wbs = extract_ids(t["deps"], ("WBS-",))
        dep_iss = [f"`{wbs2iss[w]}`({w})" for w in dep_wbs if w in wbs2iss]

        t["direct_tests"] = direct
        t["transitive_tests"] = transitive
        t["gate_tests"] = gate_tests
        t["all_tests"] = all_tests
        t["reqs"] = reqs
        t["scs"] = scs
        t["adrs"] = adrs
        t["pvs"] = pvs
        t["asms"] = asms
        t["risks"] = risks
        t["ci_cells"] = ci_cells
        t["ext_tests"] = ext
        t["dep_iss"] = dep_iss

    assert stats["zero_tst"] == 0, f"Found {stats['zero_tst']} issues without linked tests!"

    # Write each epic file
    by_epic = collections.defaultdict(list)
    for t in tasks:
        by_epic[t["epic"]].append(t)

    epic_summaries = []
    for ekey, fname, etitle, eshort in EPICS:
        etasks = by_epic[ekey]
        lines = [
            f"# {etitle}",
            "",
            f"> **Epic Scope**: {len(etasks)} development issues (`{etasks[0]['issue_id']}` ~ `{etasks[-1]['issue_id']}`)  ",
            f"> **Canonical Sources**: [`wbs.md`](../execution/wbs.md), [`test-items.md`](../test/test-items.md), [`test-plan.md`](../test/test-plan.md), [`traceability.md`](../execution/traceability.md)  ",
            "> **Auto-generated**: `python3 -I tools/build_issues.py` (do not edit manually; every issue is linked to at least one `TST-*` test item.)",
            "",
            "## Epic Issue Summary",
            "",
            "| Issue ID | WBS | Task Name | Effort (PW) | Predecessors | Linked Tests (Direct · Transitive · Gate) | CI Cells |",
            "|---|---|---|---|---|---|---|",
        ]
        for t in etasks:
            dep_str = ", ".join(t["dep_iss"][:3]) + (f" +{len(t['dep_iss'])-3} more" if len(t["dep_iss"]) > 3 else "") if t["dep_iss"] else "None"
            tst_preview = ", ".join(f"`{x}`" for x in t["all_tests"][:4])
            if len(t["all_tests"]) > 4:
                tst_preview += f" +{len(t['all_tests'])-4} more"
            ci_str = ", ".join(t["ci_cells"][:4]) + (f" +{len(t['ci_cells'])-4} more" if len(t["ci_cells"]) > 4 else "") if t["ci_cells"] else "Audit/Deferred"
            lines.append(
                f"| [{t['issue_id']}](#{t['issue_id'].lower()}) | `{t['wbs']}` | {md_escape(t['name'])} | {t['effort']} | {dep_str} | {tst_preview} | {ci_str} |"
            )

        lines.extend(["", "---", "", "## Detailed Development Issue Specifications", ""])
        cur_sub = None
        for t in etasks:
            if t["subsection"] and t["subsection"] != cur_sub:
                cur_sub = t["subsection"]
                lines.append(f"### {cur_sub}")
                lines.append("")
            lines.append(f"<a id=\"{t['issue_id'].lower()}\"></a>")
            lines.append(f"#### {t['issue_id']} (`{t['wbs']}`): {t['name']}")
            lines.append("")
            lines.append(f"- **Category / Effort**: {t['is_new']} · `{t['effort']} PW` ({t['basis']})")
            lines.append(f"- **Deliverable**: {t['deliverable']}")
            lines.append(f"- **Predecessor Issues**: {', '.join(t['dep_iss']) if t['dep_iss'] else 'None'}")
            traces = []
            if t["reqs"]:
                traces.append("REQ " + ", ".join(f"`{x}`" for x in t["reqs"]))
            if t["adrs"]:
                traces.append("ADR " + ", ".join(f"`{x}`" for x in t["adrs"]))
            if t["scs"]:
                traces.append("SC " + ", ".join(f"`{x}`" for x in t["scs"]))
            if t["pvs"]:
                traces.append("PV " + ", ".join(f"`{x}`" for x in t["pvs"]))
            if t["asms"]:
                traces.append("ASM " + ", ".join(f"`{x}`" for x in t["asms"]))
            if t["risks"]:
                traces.append("RISK " + ", ".join(f"`{x}`" for x in t["risks"]))
            lines.append(f"- **Traceability Basis**: {' | '.join(traces) if traces else 'Phase/process task'}")
            lines.append(f"- **Definition of Done (DoD)**: {t['desc']}")
            if t["direct_tests"]:
                lines.append(f"- **Direct Tests**: {', '.join(f'`{x}`' for x in t['direct_tests'])}")
            if t["transitive_tests"]:
                shown = t["transitive_tests"][:12]
                extra = f" (+{len(t['transitive_tests'])-12} more)" if len(t["transitive_tests"]) > 12 else ""
                lines.append(f"- **Requirement/Control Linked Tests**: {', '.join(f'`{x}`' for x in shown)}{extra}")
            if t["gate_tests"]:
                lines.append(f"- **Predecessor/Phase Gate Tests**: {', '.join(f'`{x}`' for x in t['gate_tests'])} *(verified by these gate tests once the deliverable/decision/PV completes)*")
            ci_display = ", ".join(f"`{k}`" for k in t["ci_cells"][:8]) + (f" +{len(t['ci_cells'])-8} more" if len(t["ci_cells"]) > 8 else "") if t["ci_cells"] else "Artifact Audit (`CHK`) or Deferred (`HLD`)"
            lines.append(f"- **CI Cells**: {ci_display}")
            if t["ext_tests"]:
                lines.append(f"- **Recommended Extended Testing (`test-plan.md` §14)**: {' / '.join(t['ext_tests'])}")
            lines.append("")

        (OUT_DIR / fname).write_text("\n".join(lines), encoding="utf-8")
        epic_summaries.append((ekey, fname, eshort, len(etasks), etasks[0]["issue_id"], etasks[-1]["issue_id"]))

    # Write docs/design/plan/issues/README.md
    readme = [
        "# Detailed Development Issue Backlog (`docs/design/plan/issues/`)",
        "",
        "> **Auto-generated**: `python3 -I tools/build_issues.py`  ",
        "> **Canonical Sources**: [`wbs.md`](../execution/wbs.md) (220 tasks), [`test-items.md`](../test/test-items.md) (229 test items), [`test-plan.md`](../test/test-plan.md) (CI matrix `K-01`~`K-22` and §14 extended testing), [`traceability.md`](../execution/traceability.md).",
        "",
        "## 1. Issue-to-Test Linkage Statistics",
        "",
        "| Metric | Value |",
        "|---|---:|",
        f"| Total detailed development issues (`ISS-001` ~ `ISS-{stats['total']:03d}`) | **{stats['total']}** (1:1 mapping to 220 WBS tasks) |",
        f"| Issues linked to tests (coverage rate) | **{stats['total']} (100.0%)** — 0 unlinked |",
        f"| └ Direct linkage (`TST-*` explicitly named in WBS) | {stats['direct_tst']} |",
        f"| └ Requirement/control transitive linkage (`REQ-*`/`SC-*` → `TST-*`) | {stats['transitive_tst']} |",
        f"| └ Predecessor/phase gate linkage (decision/PV/process task → gate `TST-*`) | {stats['gate_hint_tst']} |",
        f"| Unique test items linked to issues | **{len(stats['covered_tids'])} / {len(test_items)}** |",
        "",
        "## 2. Issue List by Epic",
        "",
        "| Epic | Document | Issue Range | Count |",
        "|---|---|---|---:|",
    ]
    for ekey, fname, eshort, cnt, first_id, last_id in epic_summaries:
        readme.append(f"| Epic {ekey} ({eshort}) | [`{fname}`]({fname}) | `{first_id}` ~ `{last_id}` | {cnt} |")

    readme.extend([
        "",
        "## 3. Issue-to-Test Linkage Rules",
        "",
        "1. **1:1 WBS Mapping**: Every development issue (`ISS-001`~`ISS-220`) maps 1:1 to a single `WBS-*` task in canonical `wbs.md`, and predecessor tasks are cross-linked by `ISS-nnn`.",
        "2. **Three-Tier Automatic Test Binding**:",
        "   - **Direct Tests**: `TST-*` items explicitly referenced in the WBS Definition of Done or Related IDs.",
        "   - **Requirement/Control Linked Tests**: All `TST-*` items in `test-items.md` that verify the `REQ-*` or `SC-*` IDs covered by the issue.",
        "   - **Predecessor/Phase Gate Tests**: Downstream gate tests (`TST-*`) that verify the outcome of pre-implementation tasks such as Phase 0 decisions, research, or PVs.",
        "3. **CI Cells and Extended Testing Tags**: Each issue lists the `test-plan.md` §4.2 CI cells (`K-01`~`K-22`) where its linked tests run and applicable §14 extended testing techniques (differential, property-based, network degradation, automated mutation, concurrency model checking, etc.).",
        "4. **Regeneration**: Whenever `wbs.md` or `test-items.md` changes, re-run `python3 -I tools/build_issues.py` to synchronize all epic documents.",
        "",
    ])
    (OUT_DIR / "README.md").write_text("\n".join(readme), encoding="utf-8")

    print(
        f"Generated {stats['total']} issues across {len(EPICS)} epics "
        f"(direct={stats['direct_tst']}, transitive={stats['transitive_tst']}, gate={stats['gate_hint_tst']}, zero={stats['zero_tst']}). "
        f"Unique linked tests: {len(stats['covered_tids'])}/{len(test_items)}."
    )


if __name__ == "__main__":
    main()
