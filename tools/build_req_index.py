#!/usr/bin/env python3
"""Extract requirements, gaps, and assumptions from the 4 requirement documents
and populate the index tables in index.md and gap-analysis.md.

Usage: build_req_index.py <docs/plan/requirements directory>
Replaces content between '<!-- INDEX START -->' and '<!-- INDEX END -->'
(also supports legacy Korean markers during migration).
"""
import re
import sys
from collections import Counter, OrderedDict

FILES = [
    "runtime.md",
    "api-migration.md",
    "tls-protocol-security.md",
    "testability-build.md",
]
REQ_HEAD = re.compile(r"^(?:#{3,5} |\*\*)`?(REQ-[A-Z]+-\d+[a-z]?)`?\*{0,2}[\s.:]*(.*)$")
LEVEL = re.compile(r"^\s*- (?:\*\*)?(?:Level|Priority)(?:\*\*)?\s*[:：]\s*(.*)$", re.IGNORECASE)
ROW = re.compile(r"^\|\s*`?((?:GAP-[A-Z]+|ASM)-\d+[a-z]?)`?\s*\|(.*)\|\s*$")
BEGIN, END = "<!-- INDEX START -->", "<!-- INDEX END -->"


def cell(text):
    """Sanitize a table cell by replacing pipes and stripping outer whitespace."""
    return text.strip().replace("|", "/")


def level_word(text):
    stripped = text.lstrip("*` ")
    for word in ("Mandatory", "Recommended", "Optional"):
        if stripped.lower().startswith(word.lower()):
            return word
    return "?"


def parse(folder):
    reqs, gaps, asms, missing = [], [], [], []
    for name in FILES:
        try:
            with open(f"{folder}/{name}", encoding="utf-8") as fh:
                lines = fh.read().split("\n")
        except FileNotFoundError:
            missing.append(name)
            continue
        current = None
        seen_rows = set()
        for line in lines:
            m = REQ_HEAD.match(line)
            if m:
                current = {"id": m.group(1), "text": cell(m.group(2)), "level": "?", "note": "", "file": name}
                reqs.append(current)
                continue
            m = LEVEL.match(line)
            if m and current is not None and current["level"] == "?":
                raw = m.group(1).lstrip("*` ")
                lvl = level_word(raw)
                current["level"] = lvl
                rest = raw[len(lvl):].strip(" *`.()") if lvl != "?" else raw
                current["note"] = cell(rest)
                continue
            m = ROW.match(line)
            if m and m.group(1) not in seen_rows:
                seen_rows.add(m.group(1))
                first = cell(m.group(2).split("|")[0])
                (gaps if m.group(1).startswith("GAP") else asms).append(
                    {"id": m.group(1), "text": first, "file": name}
                )
    return reqs, gaps, asms, missing


def area(ident):
    return ident.split("-")[1]


def req_tables(reqs, asms):
    out = []
    by_file = OrderedDict()
    for r in reqs:
        by_file.setdefault(r["file"], []).append(r)
    out.append("### Count by Level\n")
    out.append("| Document | Area | Mandatory | Recommended | Optional | Total |")
    out.append("|----------|------|----------:|------------:|---------:|------:|")
    total = Counter()
    for name, items in by_file.items():
        per_area = OrderedDict()
        for r in items:
            per_area.setdefault(area(r["id"]), Counter())[r["level"]] += 1
        for a, c in per_area.items():
            total.update(c)
            out.append(f"| `{name}` | `{a}` | {c['Mandatory']} | {c['Recommended']} | {c['Optional']} | {sum(c.values())} |")
    out.append(f"| Total | | {total['Mandatory']} | {total['Recommended']} | {total['Optional']} | {sum(total.values())} |")
    if total["?"]:
        out.append(f"\nThere are {total['?']} requirement(s) with an unrecognized level. Check the source document.")
    for name, items in by_file.items():
        out.append(f"\n### `{name}`\n")
        out.append("| ID | Level | Requirement (First Sentence or Title) | Level Condition |")
        out.append("|----|-------|---------------------------------------|-----------------|")
        for r in items:
            out.append(f"| `{r['id']}` | {r['level']} | {r['text']} | {r['note']} |")
    out.append("\n### Assumptions\n")
    out.append("| ID | Assumption | Document |")
    out.append("|----|------------|----------|")
    for a in asms:
        out.append(f"| `{a['id']}` | {a['text']} | `{a['file']}` |")
    return "\n".join(out)


def gap_tables(gaps):
    out = []
    counts = Counter(area(g["id"]) for g in gaps)
    out.append("### Count by Area\n")
    out.append("| Area | Gap Count |")
    out.append("|------|----------:|")
    for a, n in counts.items():
        out.append(f"| `{a}` | {n} |")
    out.append(f"| Total | {sum(counts.values())} |")
    last = None
    for g in gaps:
        if g["file"] != last:
            last = g["file"]
            out.append(f"\n### `{last}`\n")
            out.append("| ID | Gap |")
            out.append("|----|-----|")
        out.append(f"| `{g['id']}` | {g['text']} |")
    return "\n".join(out)


def splice(path, body):
    try:
        with open(path, encoding="utf-8") as fh:
            text = fh.read()
    except FileNotFoundError:
        return False
    if BEGIN not in text or END not in text:
        return False
    head, rest = text.split(BEGIN, 1)
    tail = rest.split(END, 1)[1]
    with open(path, "w", encoding="utf-8") as fh:
        fh.write(head + BEGIN + "\n\n" + body + "\n\n" + END + tail)
    return True


def main():
    folder = sys.argv[1]
    reqs, gaps, asms, missing = parse(folder)
    ids = [r["id"] for r in reqs]
    dup = [i for i, n in Counter(ids).items() if n > 1]
    print(f"Requirements: {len(reqs)}, Gaps: {len(gaps)}, Assumptions: {len(asms)}")
    print("Levels:", dict(Counter(r["level"] for r in reqs)))
    print("Missing files:", missing or "none")
    print("Duplicate requirement IDs:", dup or "none")
    print("index.md updated:", splice(f"{folder}/index.md", req_tables(reqs, asms)))
    print("gap-analysis.md updated:", splice(f"{folder}/gap-analysis.md", gap_tables(gaps)))


if __name__ == "__main__":
    main()
