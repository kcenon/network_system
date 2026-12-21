---
doc_id: "NET-ARCH-003"
doc_title: "Research Documentation Conventions"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# Research Documentation Conventions

Documents under `research/` exist strictly for **fact collection**. Design judgments belong in `plan/requirements/` and subsequent phases.
Follow the conventions below so cross-verification (`reviews/v1-research/`) can audit every document claim by claim.

## 1. Language and Notation

- Write body prose in clear, precise technical English. Keep technical terms, API names, identifiers, and file paths verbatim.
- Cite system calls and manual pages with their section number, e.g. `epoll_wait(2)`.

## 2. Claim IDs and Evidence

- Assign an ID of the form `[Rn-Cxx]` to every verifiable factual claim (e.g., `[R4-C07]`), where `n` is the research document number and `xx` is a sequential number within that document.
- Place the supporting evidence immediately after each claim:
  - Local source code: `repo@shortSHA:path:line` (e.g., `network_system@784f226:src/internal/tcp_socket.cpp:120`). Only record line numbers verified by actually opening the file.
  - External sources: Cite a source ID `[S-nn]` and list its title, URL, publisher, and access date (2026-12-06) in the "Sources" section at the end of the document.
- When quoting directly, keep the excerpt short and verbatim. Never alter quoted text.

## 3. Verification Grades

Tag every claim with one of the following grades:

| Grade | Meaning |
|-------|---------|
| `[Confirmed]` | Verified directly by opening primary sources (source code, man pages, RFCs, official documentation, standards, or the project's own source/official blog) |
| `[Secondary]` | Verified only through secondary sources (blog posts, talk summaries, wikis, third-party benchmarks) |
| `[Unverified]` | Source could not be opened or relied on memory. Collect these in the "Unverified Items" section rather than main fact tables |

- Never mark memory-only statements as `[Confirmed]`. Never cite a URL that was not actually opened.
- Record versions, dates, and numeric figures together with the source's conditions (test environment, software version). Mark figures from vendor marketing copy as `[Secondary]`.
- When sources conflict, record both sides and mark them "Conflicting". Never silently discard one side.

## 4. Document Structure

Each research document follows this sequence:

1. **Scope and Baseline** — What was investigated, what was excluded, and the baseline commit or date
2. **Facts** — Topical sections containing prose or tables with claim IDs, grades, and evidence
3. **Design Implications** — Interpretations derived from the facts. Keep strictly separated in this section, and cite which claim IDs support each implication
4. **Unverified Items and Limitations** — Unconfirmed points, items excluded from investigation, and conflicting sources
5. **Sources** — `[S-nn]` reference list

## 5. Prohibitions

- Never modify files in reference repositories (`scratchpad/refs/*`, `/Users/raphael/Sources/thread_system`). Read-only access only.
- Never write "generally" or "usually" without evidence. If evidence is lacking, list the item under "Unverified Items".
- Never assert relative performance superiority without supporting measurements.
