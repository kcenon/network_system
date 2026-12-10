#!/usr/bin/env python3
"""Verify that quoted phrases exist verbatim in local RFC text copies.

Usage: check_quotes.py <rfc_dir> <quotes_json>
JSON format: {"rfc9000": ["phrase", ...], ...}
Collapses whitespace and line breaks to a single space before matching.
Prints the line number and nearest preceding section heading for each match.
"""
import json
import re
import sys

HEAD = re.compile(r"^(\d+(?:\.\d+)*)\.\s+\S")


def norm(s):
    return re.sub(r"\s+", " ", s).strip()


def main():
    folder, listing = sys.argv[1], sys.argv[2]
    with open(listing, encoding="utf-8") as fh:
        wanted = json.load(fh)
    bad = 0
    for name, phrases in wanted.items():
        with open(f"{folder}/{name}.txt", encoding="utf-8", errors="replace") as fh:
            lines = fh.read().split("\n")
        buf, owner = [], []
        for no, line in enumerate(lines, 1):
            for word in line.split():
                if buf:
                    buf.append(" ")
                    owner.append(no)
                buf.append(word)
                owner.extend([no] * len(word))
        text = "".join(buf)
        for ph in phrases:
            pos = text.find(norm(ph))
            if pos < 0:
                bad += 1
                print(f"FAIL {name}: {ph[:70]}")
                continue
            no = owner[pos]
            sec = "?"
            for back in range(no - 1, -1, -1):
                m = HEAD.match(lines[back])
                if m:
                    sec = m.group(1)
                    break
            print(f"OK   {name} L{no} §{sec}: {ph[:60]}")
    print(f"Failures: {bad}")


if __name__ == "__main__":
    main()
