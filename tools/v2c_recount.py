#!/usr/bin/env python3
"""Independent V2-C recount script. Does not rely on other generator scripts.

Usage: python3 -I tools/v2c_recount.py <plan root>
Parses requirement IDs and levels from the four requirements documents, and
extracts test items with their Target REQ, Control, and State columns from
docs/design/plan/test/test-items.md.
"""
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(sys.argv[1] if len(sys.argv) > 1 else ".")
REQ_FILES = [
    "runtime.md",
    "api-migration.md",
    "tls-protocol-security.md",
    "testability-build.md",
]
HEAD_A = re.compile(r"^\*\*(REQ-[A-Z]+-\d+)\*\*")
HEAD_B = re.compile(r"^#{2,5}\s+(REQ-[A-Z]+-\d+)\b")
LEVEL = re.compile(r"^\s*-\s*(?:\*\*)?(?:Level|Priority)(?:\*\*)?\s*:\s*(.*)$", re.IGNORECASE)
REQ_ID = re.compile(r"REQ-[A-Z]+-\d+")
SC_ID = re.compile(r"SC-\d+")


def parse_reqs():
    reqs = {}
    for name in REQ_FILES:
        lines = (ROOT / "docs" / "design" / "plan" / "requirements" / name).read_text(encoding="utf-8").splitlines()
        cur = None
        for i, line in enumerate(lines, 1):
            m = HEAD_A.match(line) or HEAD_B.match(line)
            if m:
                cur = m.group(1)
                if cur in reqs:
                    print(f"Duplicate heading: {cur} {name}:{i}")
                reqs[cur] = {"file": name, "line": i, "level": None, "raw": None}
                continue
            if cur and reqs[cur]["level"] is None:
                lm = LEVEL.match(line)
                if lm:
                    raw = lm.group(1)
                    raw_l = raw.lower()
                    pos = {w: raw_l.find(w.lower()) for w in ("Mandatory", "Recommended", "Optional") if w.lower() in raw_l}
                    lvl = min(pos, key=pos.get) if pos else "?"
                    reqs[cur]["level"] = lvl
                    reqs[cur]["raw"] = raw
    return reqs


def parse_items():
    items = {}
    path = ROOT / "docs" / "design" / "plan" / "test" / "test-items.md"
    for i, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not line.startswith("| TST-"):
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) != 9:
            print(f"Unexpected column count: L{i} ({len(cells)} cols)")
            continue
        tid, _desc, target, ctrl, *_rest, state = cells
        st = state.split("(")[0].strip()
        strict = set()
        if not target.lower().startswith("no mandatory target req"):
            for m in REQ_ID.finditer(target):
                before = target[max(0, m.start() - 16):m.start()].lower()
                if "recommended" not in before:
                    strict.add(m.group(0))
        items[tid] = {
            "line": i,
            "reqs_all": set(REQ_ID.findall(target)),
            "reqs": strict,
            "ctrl": set(SC_ID.findall(ctrl)),
            "state": st,
            "target": target,
        }
    return items


def main():
    reqs = parse_reqs()
    items = parse_items()
    lv = Counter(r["level"] for r in reqs.values())
    print("Requirements:", len(reqs), dict(lv))
    by_area = defaultdict(Counter)
    for k, r in reqs.items():
        by_area[k.split("-")[1]][r["level"]] += 1
    for a in sorted(by_area):
        print("  ", a, dict(by_area[a]))
    st = Counter(it["state"] for it in items.values())
    print("Test items:", len(items), dict(st))

    unknown = sorted({q for it in items.values() for q in it["reqs_all"]} - set(reqs))
    print("Unknown REQs referenced by test items:", unknown)

    must = sorted(k for k, r in reqs.items() if r["level"] == "Mandatory")
    cover = {}
    for q in must:
        states = {it["state"] for it in items.values() if q in it["reqs"]}
        if "Enabled" in states:
            cover[q] = "Enabled"
        elif "Audit" in states:
            cover[q] = "Audit"
        elif "Deferred" in states:
            cover[q] = "Deferred"
        else:
            cover[q] = "None"
    c = Counter(cover.values())
    print("Mandatory REQ coverage:", dict(c))
    for kind in ("Audit", "Deferred", "None"):
        print(f"  {kind}:", " ".join(q for q in must if cover[q] == kind))

    single = []
    for q in must:
        on = [t for t, it in items.items() if q in it["reqs"] and it["state"] == "Enabled"]
        if len(on) == 1:
            single.append(f"{q}:{on[0]}")
    print("Mandatory REQs with a single Enabled test:", len(single))

    ctrl = defaultdict(Counter)
    for t, it in items.items():
        for s in it["ctrl"]:
            ctrl[s][it["state"]] += 1
    print("Controls linked to test items:", len(ctrl))
    print("  Controls without an Enabled test:", sorted(
        (s for s in ctrl if ctrl[s]["Enabled"] == 0), key=lambda x: int(x[3:])))
    sp = ROOT / "docs" / "design" / "plan" / "security" / "security-plan.md"
    if sp.exists():
        sc_all = sorted(set(SC_ID.findall(sp.read_text(encoding="utf-8"))),
                        key=lambda x: int(x[3:]))
        print("Controls in security-plan.md:", len(sc_all), "range", sc_all[0], sc_all[-1])
        print("  Controls missing from test items:", [s for s in sc_all if s not in ctrl])

    if "-v" in sys.argv:
        for q in must:
            on = [t for t, it in items.items() if q in it["reqs"]]
            print(q, cover[q], ",".join(on))


if __name__ == "__main__":
    main()
