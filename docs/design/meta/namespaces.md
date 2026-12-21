---
doc_id: "NET-GUID-035"
doc_title: "Identifier Namespace Table"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Identifier Namespace Table

Scope: This entire documentation set (133 Markdown files, 30 SVGs, 5 Python scripts). Authored 2026-12-06; updated 2026-12-07 to reflect structural reorganization and the addition of `plan/specs/`, `plan/issues/`, and `references/`. Addresses 2nd-pass cross-verification finding `V2-E-23`.

**Reading Rule.** Identifiers are never renamed (`meta/plan-conventions.md`, Section 2). Instead, whenever a short prefix collides (the 14 collisions listed below), cross-document citations MUST **qualify it with the owning document or role**: e.g., "CI cell K-22" (`test-plan.md`), "feedback item K-01" (`api-compatibility.md`), "ruling J1" (`rulings.md`), "phase J1" (`roadmap.md`), "user decision U-1" (`security-plan.md`), "upstream change U1" (ADR-009), "security plan R-17". Future documents must not introduce new short prefixes outside this table.

How to read this table:
- Locations are written as `folder/file:line`. Folder prefixes are abbreviated (`01`=`research`, `02`=`reviews/v1-research`, `03`=`plan/requirements`, `04`=`plan/architecture`, `05`=`plan/test`, `06`=`plan/security`, `07`=`plan/execution`, `08`=`reviews/v2-plan`, `00`=`plan/charter`). Additional areas: `plan/specs/` (standard engineering specifications), `plan/issues/` (detailed development issue backlog), `references/` (evidence and source catalog).
- A "definition" is the first cell of a definition table, a section heading, or a list item header of the form `X-1:`. Mirror tables that repeat the same meaning in another document (e.g., `U-1`..`U-14` in `roadmap.md`) are not counted as definitions and are noted as "repeated".
- Number ranges are read from the definition tables. Counts are listed where straightforward. "N distinct mentions" counts distinct identifiers appearing across the entire documentation set and may differ from the definition count.
- The normative convention lives in `meta/plan-conventions.md`, Section 2 (which defines the long prefixes `REQ`, `GAP`, `ASM`, `ADR`, `TST`, `TH`, `SC`, `WBS`, `RISK`, and `PV`).

Collision classification:
- **Semantic collision**: The same textual form refers to different concepts.
- **Numbering overlap**: The concept kind is the same, but each document numbers items independently so the same label (such as `R-1`) refers to different items across documents.
- **Notational proximity**: Forms differ only by a hyphen or digit width (`I-1` vs. `I1`, `X-01` vs. `X-1`).

## Table 1. Long Prefixes

| Prefix | Meaning | Owning Document | Range |
|--------|---------|-----------------|-------|
| `REQ-<domain>-nn` | Requirement. Domain codes: `RT`, `IO`, `TMR`, `BUF`, `TLS`, `PRT`, `API`, `SEC`, `OBS`, `BLD`, `TST`, `MIG` (Conventions §2) | `03/runtime.md` (RT, IO, TMR, BUF), `03/api-migration.md` (API, MIG), `03/tls-protocol-security.md` (TLS, PRT, SEC), `03/testability-build.md` (TST, BLD, OBS). Index: `03/index.md` | RT-01~27, IO-01~29, TMR-01~06, BUF-01~10, TLS-01~44, PRT-01~57, API-01~37, SEC-01~12, OBS-01~10, BLD-01~24, TST-01~19, MIG-01~17. 293 distinct IDs mentioned |
| `GAP-<domain>-nn` | Gap (missing or deficient capability in the existing implementation) | Section 1 of `03/*.md` (e.g., `runtime.md:56` `GAP-RT-01`), index `03/gap-analysis.md` | Same domains as REQ (including TST). Per-domain ranges not individually audited |
| `ASM-nn` | Assumption | Section 3 of `03/*.md` (`runtime.md:573` from ASM-01, `api-migration.md:474` from ASM-20, `tls-protocol-security.md` from ASM-40, `testability-build.md` from ASM-60). Index: `03/index.md` | Primary ranges: ASM-01~19 (RT), 20~39 (API/MIG), 40~59 (TLS/PRT/SEC), 60~79 (TST/BLD/OBS). Secondary ranges: 80~99, 100~119, 120~139, 140~159 (`meta/plan-conventions.md` §2). 92 mentioned |
| `ADR-nnn` | Architecture Decision Record | `04/adr/adr-*.md` (31 files) | 001~012 (core runtime), 020~027 (TLS & protocols), 040~050 (API compatibility) |
| `PV-nn` | Pre-Verification item | Canonical source is the Pre-Verification section of each design document: `04/runtime-architecture.md:625` (PV-01~19), `04/tls-and-protocols.md` (PV-20~39), `04/api-compatibility.md:722` (PV-40~59). Detailed work items are mapped into WBS | 48 mentioned within PV-01~PV-59 |
| `TST-<layer>-nn` | Test item. Layers: `UNIT`, `CON`, `FLT`, `SIM`, `INT`, `LIFE`, `FUZ`, `CNF`, `IOP`, `PERF`, `SEC`, `API`, `BLD`, `CHK`, `HLD` | `05/test-plan.md` (layer table §2.1), item definitions `05/test-items.md` | 229 total. UNIT 26 (01~26), CON 9, FLT 13, SIM 39, INT 45, LIFE 12, FUZ 9, CNF 7, IOP 3, PERF 7, SEC 11, API 14, BLD 18, CHK 10, HLD 7. States: Enabled 211, Audit (CHK) 10, Deferred 8 (`test-plan.md:85-88`) |
| `TH-nn` | Threat | `06/threat-model.md:132` (starting at `TH-01`) | TH-01~TH-62 (62 items) |
| `SC-nn` | Security Control | `06/security-plan.md:52` (starting at `SC-01`) | SC-01~SC-89 (89 items) |
| `UT-nn` | Unmitigated Threat (Threat Model §5.1 "Unmitigated Threats") | `06/threat-model.md:301` | UT-01~UT-09 (9 items). Repeated on the test side in `05/test-plan.md:331` |
| `AR-nn` | Accepted Risk (Threat Model §5.2) | `06/threat-model.md:317` (§5.2 heading at line 311) | AR-01~AR-18 (18 items). Repeated in `05/test-plan.md:338` |
| `WBS-<phase>.<num>` | Work Breakdown Structure item | `07/wbs.md:23` (starting at `WBS-0.1`) | Phases 0~6 and `J1`~`J4` (`WBS-J4.3` is last, `wbs.md:360`). 220 table rows |
| `ISS-nnn` | Detailed development issue (1:1 with `WBS`, full linkage to `TST-*`) | `plan/issues/epic-*.md` (auto-generated by `tools/build_issues.py`, index `plan/issues/README.md`) | ISS-001~ISS-220 (220 items across 8 epics) |
| `RISK-nn` | Risk | `07/risks.md:21` | RISK-01~RISK-78 (78 items) |
| `V2-A`~`V2-E` (`V2-X-nn`) | 2nd-pass cross-verification finding. A: evidence audit, B: cross-document consistency, C: coverage & test quality, D: security, E: execution plan | `08/v2-a-evidence.md`, `v2-b-consistency.md`, `v2-c-coverage.md`, `v2-d-security.md`, `v2-e-plan.md`. Dispositions in `08/dispositions/*.md`, rulings in `08/rulings.md` | A 12, B 25, C 26, D 19, E 26 (108 total, `rulings.md`) |
| `Rn-Cxx` (R1-C~R10-C) | Research claim ID. `n` is the research document number | `01/r01-*.md`~`01/r10-*.md` (convention `meta/research-conventions.md:13`). Some documents abbreviate internally as `[Cxx]` (R7, R8, R10, etc.) | C01~: R1 161, R2 117, R3 102, R4 109, R5 130, R6 112, R7 136, R8 up to C244 (213 mentioned), R9 86, R10 71 |

## Table 2. Short Prefixes

"Definition Location" points to where the prefix is defined. When a prefix carries more than one meaning, each meaning is listed on its own row labeled `(a)`, `(b)`, etc.

| Prefix | Meaning | Definition Location (file:line) | Range | Collision Status |
|--------|---------|---------------------------------|-------|------------------|
| `S-nn` | (a) Source ID. Numbered independently in the "Sources" section at the end of each research document. R1, R3, and R4 have no external sources and no definitions | R2 `01/r02-existing-api-tests-security.md:336`, R5 `01/r05-os-io-apis.md:313`, R6 `01/r06-prior-art.md:342`, R7 `01/r07-tls-integration.md:308`, R8 `01/r08-protocol-attack-surface.md:591`, R9 `01/r09-testing-methods.md:301`, R10 `01/r10-secure-development.md:392`. Convention `meta/research-conventions.md:16` | R2 S-01~03, R5 01~80, R6 01~50, R7 01~106, R8 01~28, R9 01~86, R10 01~56 | **Collision (semantic collision; see entry S)**. Meanings (a), (b), and (c) share one prefix; (a) also has independent numbering per document (numbering overlap) |
| `S-n` | (b) R7 §3.3 "Design Implications" items | `01/r07-tls-integration.md:262-265` | S-1~S-4 | The same file also has (a) sources S-01~S-106 (differing only in digit width) |
| `S-n` | (c) Test Plan §3.4 "bad implementation" mutation switches | `05/test-plan.md:237-255` | S-1~S-19 | Same as above |
| `S0`~`S3` | Compatibility level: S0 preserved as-is, S1 preserved with adapted shape, S2 deprecated, S3 removed | `04/adr/adr-040-compat-baseline-and-levels.md:80-83` (repeated in `api-compatibility.md:128`) | S0~S3 | **Collision**: In ADR-005, `S1`~`S3` are send-path options (next row) |
| `S1`~`S3` | Send-path options (S1 copy/move queue, S2 ref-counted buffer chain, S3 zero-copy). Receive options R1~R2 and write-path options W1~W2 are in the same ADR | `04/adr/adr-005-buffer-ownership-write-path.md:23,27,31` | S1~S3 | Collides with row above |
| `C-nn` | Consumer-visible behavior changes added by the API compatibility design (while `B-nn` comes from Requirements Appendix B) | Original `03/api-migration.md:672` (Appendix B), `04/api-compatibility.md:421` (§11), repeated in `07/migration.md:223` (§6), `05/test-plan.md:705` | C-01~C-36 (C-25 was merged, leaving a placeholder). Upper bounds temporarily diverged during drafting, but all five documents match C-36 at final check | **Notational proximity**: `Cnn` is the abbreviated research claim form (below) |
| `Cnn` (no hyphen) | Abbreviated form of research claim `Rn-Cxx` (intra-document only) | `[Cxx]` inside `01/r*.md`, and `Cxx` in `02/v1-r*.md` and `02/corrections/r*-corrections.md` | C01~ per document | Notational proximity with row above |
| `B-n` | Behavior change items (breaking-change candidates). Originated in Requirements Appendix B | Original `03/api-migration.md:649`, `04/api-compatibility.md:409` (§11.1), repeated in `07/migration.md:199`, `05/test-plan.md:681` | B-1~B-24 | No collision; repeated with identical meaning. Note: `B1.` in `08/arch-sec.md` is a separate disposition note number (only superficially similar) |
| `J-1`~`J-4` | Post-decision-point protocol items: J-1 HTTP/1.1 server & compression, J-2 HTTP/2 & gRPC, J-3 QUIC, J-4 DTLS | `04/adr/adr-025-protocol-scope-and-implementation.md:70,79,84,90` | J-1~J-4 | **Collision** (overlaps with rulings J1~J12 and roadmap phases J1~J4) |
| `J1`~`J4` (phase) | Roadmap phases `J1`~`J4` (post-decision-point). WBS prefixes `WBS-J1.1`, etc. | `07/roadmap.md:24`, `07/roadmap.md:91` | J1~J4 | Collides with row above |
| `J1`~`J12` (ruling) | Main-session rulings on 2nd-pass cross-verification findings | `08/rulings.md:27,31,35,39,48,52,56,60,64,68,72,76` | J1~J12 | Collision: `J1` is both roadmap phase J1 and ruling J1 |
| `R-nn` / `R-n` | Cross-document feedback items ("items to feed back" to requirements or design). Numbered independently per document | `04/api-compatibility.md:488` (§12), `06/security-plan.md:674` (§10.1), `05/test-plan.md:878` (§12), `07/migration.md:733` (§17). Disposition tables on the requirements side are repeated in `03/index.md:138,156` | api_compat R-01~R-13, security_plan R-1~R-23, test_plan R-1~R-30, migration R-01~R-24 | **Collision (numbering overlap)**. Without naming the owning document, `R-17` is ambiguous between security plan and design documents |
| `R1`~`R10` | Research document numbers | `01/r01-*.md`~`r10-*.md` | R1~R10 | Collision: in `04/adr/ADR-005...:36,40`, `R1` and `R2` are receive-path options |
| `U-nn` | (a) R7 "Unverified Items" | `01/r07-tls-integration.md:271-299` | U-01~U-29 | **Collision (semantic collision)** |
| `U-n` | (b) Security Plan §9 "Items Requiring User Decision" | `06/security-plan.md:651-664` (U-9 removed in rev 1; U-12~U-14 added in rev 2) | U-1~U-14. Repeated in `07/roadmap.md:206-216` and `07/migration.md:693` (§15) | Collides with row above |
| `U1`~`U7` | Upstream changes requested from `thread_system` | `04/adr/adr-009-thread-system-integration-exceptions.md:296-302` (line 295 explicitly states "U1~U7 in this table are local to this ADR") | U1~U7 | Collides with rows above |
| `D1`~`D11` | User decisions (Scope Document §6) | `00/scope.md:73-83` | D1~D11 | No collision. Repeated with identical meaning in `07/roadmap.md:175`, `07/migration.md:685`, `04/adr/ADR-045:9` |
| `A1`~`A5` | Scope document assumptions | `00/scope.md:51-55` | A1~A5 | **Collision (semantic collision)** |
| `A1`~`A15` | R3 research subsection labels | `01/r03-thread-system-common-system.md:31,66,73,87,94,100,107,112,119,128,134,142,148,163,170` | A1~A15 | Collides with row above |
| `A-n` | Threat Model §1.1 "Assets to Protect" | `06/threat-model.md:21-28` | A-1~A-8 | Notational proximity with rows above |
| `P-n` | (a) Threat Model §1.2 "Threat Actors" (P-1 remote peer, P-2 co-located host process, etc.) | `06/threat-model.md:34-37` | P-1~P-4 | **Collision (semantic collision)** |
| `P-n` | (b) Roadmap §4 "Decision Points" (P-0 Phase 0 start, P-1 before Phase 1 entry, etc.) | `07/roadmap.md:158` | P-0~P-6 | Collides with row above |
| `K-nn` | (a) Feedback items returned to requirements (`api-compatibility.md` §13; e.g., K-01 ADR-009 item 3 retirement list) | `04/api-compatibility.md:505` | K-01~K-12 | **Collision (semantic collision)**, flagged by V2-E-23 |
| `K-nn` | (b) CI matrix cells (GCC 13, Clang 17, etc.) | `05/test-plan.md:388` (§4.2 matrix) | K-01~K-22 | Collides with row above. `test-plan.md:417` notes that they are qualified as "cell K-nn" |
| `X-nn` | (a) Requirements §3.2 "Items without requirements on the receiving side" | `03/index.md:55-63` | X-01~X-09 (repeated in design docs: `04/runtime-architecture.md:434`, `04/adr/ADR-003:14`, `04/adr/ADR-027:95`, `04/tls-and-protocols.md:646`) | **Collision (semantic collision)** |
| `X-n` | (b) Test Plan §8 "Reproduction Experiments" (confirming suspected defects in the existing implementation) | `05/test-plan.md:647-653` (repeated in `07/migration.md:611-616`, §12.3) | X-1~X-7 | Collides with row above (differs only in digit width: `X-01` vs. `X-1`) |
| `T-nn` | Constraints imposed by the API compatibility design on the TLS & protocol design (§14) | `04/api-compatibility.md:531` | T-01~T-17. Responses in `04/tls-and-protocols.md:779` (§19.1), `04/adr/ADR-020`, `ADR-022`, `ADR-023` | No collision. `T`/`(T)` in the test plan is a TLS marker, not an identifier |
| `W-nn` | Work items proposed for WBS (`migration.md` §16), with a WBS mapping table | Original `07/migration.md:702`, mapping table `07/wbs.md:291` (§7.1) | W-01~W-25 | No collision. Notational proximity: `W1`, `W2` in `04/adr/ADR-005:45` are write-path options |
| `I-n` | R7 "Invariants the TLS stream layer must uphold" (§3.1) | `01/r07-tls-integration.md:219-231` | I-1~I-13 (audited item-by-item in `02/v1-r07.md`) | **Collision (notational proximity)** |
| `I1`~`I4` | Retirement-list invariants in ADR-009 item 3-10 | `04/adr/adr-009-thread-system-integration-exceptions.md:217-220` | I1~I4 | Notational proximity with row above |
| `L1`~`L5` | Length and limit enforcement checkpoints (L1 decode length/count fields, L2 accumulation, L3 count, L4 rate, L5 release/eviction) | `04/adr/adr-024-protocol-layer-structure.md:83-87` (repeated in `04/tls-and-protocols.md:422`) | L1~L5 | **Collision (semantic collision)** |
| `L0`~`L3` | SLSA build levels (R10 table). `L1` in `03/testability-build.md:439` is an OSPS level | `01/r10-secure-development.md:154-157` | L0~L3 | Collides with row above |
| `M-n` | "Facts missed by the document" in `V1_R7` | `02/v1-r07.md:178-189` (§4) | M-1~M-12 | **Collision (semantic collision)** |
| `M1`~`M4` | Major items in `V1_R6` §5.3 | `02/v1-r06.md:172-175` (addressed in `corrections_R6:213-216`) | M1~M4 | Collides with row above |
| `M1`~`M2` | ADR-012 observability options (M1 subscriber callback, M2 pull-based) | `04/adr/adr-012-observability.md:28-29` | M1~M2 | Collides with rows above |
| `N1`~`N9` | "Facts missed by the document" in V1 review documents (`V1_R1` §4, `V1_R8` §4.2 N1~N6, `V1_R3_R4`) | `02/v1-r01.md:142-195` (N1~N9), `02/v1-r08.md:156` (from N1), `02/v1-r03-r04.md:181` (from N1) | Independent per document | **Collision (numbering overlap)** |
| `E1`~`E8` | Effort estimation premises | `07/roadmap.md:340-347` (§9) | E1~E8 | No collision (`E` in ADR-003 is an unnumbered variable) |
| `F1`~`F3` | Cases where runtime destruction does not hold (F1 destruction outside user thread, F2 static object, F3 retirement cycle) | F1, F2 in `04/adr/adr-003-shutdown-and-cancellation.md:128-129`; F3 in `04/adr/ADR-009:225` | F1~F3 | No collision (`F` in prose is a formula variable in ADR-005) |
| `G-n` | Release gates (Security Plan §5.2) | `06/security-plan.md:507-517` | G-1~G-11 | No collision (cited with identical meaning in `07/roadmap.md:23` and `wbs.md`) |
| `DC-nn` | Decisions deferred to the design phase (TLS Requirements §4) | `03/tls-protocol-security.md:939-953` | DC-01~DC-15 | No collision |
| `TB-n` | Trust boundaries (Threat Model §2.2; diagram at line 71) | `06/threat-model.md:116-120` | TB-1~TB-5 | No collision |
| `HLD` | Test layer code (`TST-HLD-nn`). Defined as "Deferred" (enabled when a decision point or design choice opens) in the layer table | `05/test-plan.md:86` | TST-HLD-01~07 | Never used standalone; no collision |
| `CHK` | Test layer code (`TST-CHK-nn`). Audits judged by inspecting artifacts, records, and configuration | `05/test-plan.md:85` | TST-CHK-01~10 | Never used standalone; no collision |
| `H`, `O`, `Q`, `Y`, `Z` | Not used as identifiers. `H` is only a variable in a test item specification (`05/test-items.md:238`) | None found | - | - |

Level markers `S0`~`S3` and unhyphenated numbered forms `U1`~`U7` are included in the corresponding rows above.

## Collision List

There are 14 collisions: 10 semantic collisions (`K`, `P`, `X`, `U`, `S`, `J`, `L`, `M`, `A`, `R`), 1 numbering overlap (`N`), and 3 notational proximities (`I`, `C`, `W`). `R` exhibits both a semantic collision (`R1` option) and a numbering overlap (`R-nn` feedback lists).

### 1. K (Semantic Collision) — Flagged by V2-E-23
- Meaning (a): Feedback items returned to requirements. `04/api-compatibility.md:505`, K-01~K-12.
- Meaning (b): CI matrix cells (configurations). `05/test-plan.md:388`, K-01~K-22.
- Ambiguous example: `05/test-plan.md:118` "`TST-SEC-08` (K-22)" is a CI cell, whereas `04/api-compatibility.md:505` "K-01 | ADR-009 item 3 | Maintain a retirement list in the runtime" is a feedback item. Writing bare `K-01` is ambiguous.

### 2. P (Semantic Collision)
- Meaning (a): Threat actors. `06/threat-model.md:34-37`, P-1~P-4.
- Meaning (b): Roadmap decision points. `07/roadmap.md:158`, P-0~P-6.
- Ambiguous example: In `06/threat-model.md:132` "TH-01 | TB-1 accept. P-1 opens connections in bulk", `P-1` is a remote peer. In `07/roadmap.md:159` "P-1 | Before Phase 1 entry" and `07/roadmap.md:250` "P-2 (ADR-005, 006)", `P-1` and `P-2` are decision points.

### 3. X (Semantic Collision, Different Digit Width)
- Meaning (a): Requirements §3.2 "Items without requirements on the receiving side". `03/index.md:55`, X-01~X-09.
- Meaning (b): Test Plan §8 reproduction experiments. `05/test-plan.md:647`, X-1~X-7. Repeated in `07/migration.md:611`, §12.3.
- Ambiguous example: `03/index.md:55` "X-01 | Global lookup of `thread_system` `thread_context`" vs. `07/migration.md:611` "X-1 TLS version combinations | Confirm legacy behavior cell (suspected) in row C-31". Meanwhile, `07/migration.md:314` cites "X-07 scope" referring to meaning (a).

### 4. U (Semantic Collision, Three-Way)
- Meaning (a): R7 unverified items. `01/r07-tls-integration.md:271`, U-01~U-29.
- Meaning (b): Security Plan user decisions. `06/security-plan.md:651`, U-1~U-14.
- Meaning (c): ADR-009 upstream changes to `thread_system`. `04/adr/adr-009-thread-system-integration-exceptions.md:296`, U1~U7.
- Ambiguous example: In `07/wbs.md:24` "WBS-0.2 | Obtain security decisions U-1~U-11", `U-1` is the FIPS decision. `04/adr/ADR-009:296` "U1 | Protected or public hook on `thread_base` to wake waits" and `01/r07-tls-integration.md:271` "U-01 Exact EOL dates of OpenSSL 1.1.1 and 3.0" are entirely unrelated. `07/roadmap.md:10` includes a disambiguation note for two of the three.

### 5. S (Semantic Collision, Five-Way)
- Meaning (a): Source IDs in the "Sources" section of R2 and R5~R10 (e.g., `01/r05-os-io-apis.md:313`).
- Meaning (b): R7 §3.3 implications S-1~S-4 (`01/r07-tls-integration.md:262`).
- Meaning (c): Test Plan "bad implementation" switches S-1~S-19 (`05/test-plan.md:237`).
- Meaning (d): Compatibility levels S0~S3 (`04/adr/adr-040-compat-baseline-and-levels.md:80`).
- Meaning (e): ADR-005 send-path options S1~S3 (`04/adr/adr-005-buffer-ownership-write-path.md:23`).
- Ambiguous example: In `03/tls-protocol-security.md:25` "R7 §3 (I-1~I-13, default table, S-1~S-4)" vs. line 36 "based on a single source file (S-106)", `S` has two different meanings (implication vs. source). Likewise, `05/test-plan.md:238` "S-2 | Change send to reference caller buffer", `04/adr/ADR-005:27` "S2. Ref-counted buffer chain", and `04/adr/ADR-040:82` "S2 Deprecated" all use `S2`.

### 6. J (Semantic Collision, Three-Way)
- Meaning (a): Post-decision-point protocol items J-1~J-4 (`04/adr/ADR-025:70`).
- Meaning (b): Roadmap phases J1~J4 (`07/roadmap.md:24`).
- Meaning (c): 2nd-pass cross-verification rulings J1~J12 (`08/rulings.md:27`).
- Ambiguous example: In `07/wbs.md:23` "Record D9, D10, D11 as 'recommended (awaiting user confirmation)' (ruling J1)", `J1` is a ruling. In `07/roadmap.md:24` "J1~J4 | Post-decision-point | J-1 HTTP server & compression", `J1` is a phase.

### 7. L (Semantic Collision)
- Meaning (a): Limit enforcement checkpoints L1~L5 (`04/adr/adr-024-protocol-layer-structure.md:83`).
- Meaning (b): SLSA build levels L0~L3 and OSPS levels (`01/r10-secure-development.md:154`, `03/testability-build.md:439`).
- Ambiguous example: `04/adr/ADR-024:83` "L1 decode length/count fields" vs. `01/r10-secure-development.md:155` "L1 | Provenance exists". In `03/testability-build.md:439`, "QA-02.01, L1" is an OSPS level.

### 8. M (Semantic Collision, Three-Way)
- Meaning (a): `V1_R7` "Facts missed by the document" M-1~M-12 (`02/v1-r07.md:178`).
- Meaning (b): `V1_R6` §5.3 major items M1~M4 (`02/v1-r06.md:172`).
- Meaning (c): ADR-012 observability options M1~M2 (`04/adr/adr-012-observability.md:28`).
- Ambiguous example: `02/v1-r06.md:172` "M1 | R6-C20, §3.1 Candidate A | The 193-mutex array of strand..." vs. `04/adr/ADR-012:28` "(M1) Invoke subscribers per event".

### 9. A (Semantic Collision)
- Meaning (a): Scope document assumptions A1~A5 (`00/scope.md:51`).
- Meaning (b): R3 subsections A1~A15 (`01/r03-thread-system-common-system.md:31`).
- Meaning (c) (notational proximity): Threat Model assets A-1~A-8 (`06/threat-model.md:21`).
- Ambiguous example: `00/scope.md:53` "A3 | C++20, ecosystem-common compiler baseline" vs. `01/r03-thread-system-common-system.md:73` "A3. Queue, size limits, full policy". `06/threat-model.md:317` spells this out as `Scope Document A3`.

### 10. R (Semantic Collision + Numbering Overlap)
- Meaning (a): Research documents R1~R10 (`01/r01-*.md`, etc.).
- Meaning (b): ADR-005 receive-path options R1~R2 (`04/adr/adr-005-buffer-ownership-write-path.md:36`).
- Numbering overlap: Four documents independently number feedback lists `R-nn`: `04/api-compatibility.md:488` (R-01~R-13), `06/security-plan.md:674` (R-1~R-23), `05/test-plan.md:878` (R-1~R-30), and `07/migration.md:733` (R-01~R-24).
- Ambiguous example: `06/security-plan.md:674` "R-1 | (Resolved: Requirements rev 5 lines 38-40) `REQ-SEC-04`" vs. `05/test-plan.md:878` "R-1 | `REQ-TMR-06` and `tls-protocol-security.md` §5.3". Both are `R-1`. In `04/adr/ADR-005:50` "Select send S1, receive R1, write path W1", `R1` is a design option, not `01/R1_...`.

### 11. N (Numbering Overlap)
- The same concept ("Facts missed by the document") restarts from `N1` in each V1 review document: `02/v1-r01.md:142` (N1~N9), `02/v1-r08.md:156` (N1~N6), `02/v1-r03-r04.md:181` (N1~N).
- Ambiguous example: `02/v1-r01.md:142` "N1. `tcp_socket` already has backpressure" vs. `02/v1-r08.md:156` "N1. Maximum DEFLATE compression ratio in official zlib documentation".

### 12. I (Notational Proximity)
- `I-1`~`I-13` are R7 TLS invariants (`01/r07-tls-integration.md:219`). `I1`~`I4` are ADR-009 retirement-list invariants (`04/adr/adr-009-thread-system-integration-exceptions.md:217`).
- Ambiguous example: `02/v1-r07.md:129` "I-1 | Mostly followed" is a TLS invariant, whereas `04/runtime-architecture.md:550` "retirement list I4 (§3.1.1)" is a retirement-list invariant.

### 13. C (Notational Proximity)
- `C-01`~`C-36` are behavior change items (`03/api-migration.md:672`). `C01`~ are abbreviated research claim IDs (e.g., "C42" in `02/v1-r07.md:53`).
- Ambiguous example: `04/adr/ADR-050:108` "If legacy implementation accepted 0, C-34" (behavior change) vs. `02/v1-r05.md:79` "C11 | `epoll(7)` is..." (research claim).

### 14. W (Notational Proximity)
- `W-01`~`W-25` are WBS proposal items (`07/migration.md:702`). `W1`~`W2` are ADR-005 write-path options (`04/adr/ADR-005:45`).
- Ambiguous example: `07/migration.md:702` "W-01 | `WBS-0.88`" vs. `04/adr/ADR-005:45` "- W1. One queue per connection, one drain function".

## Note: Items Judged Non-Colliding

- `B-n`, `D1`~`D11`, `G-n`, `T-nn`, `W-nn` (between migration and WBS), `E1`~`E8`, `F1`~`F3`, `DC-nn`, and `TB-n` are defined in one place and repeated with the same meaning in other documents.
- `H`, `O`, `Q`, `Y`, and `Z` were not found in use as identifiers.
- The conventions in this folder (`meta/plan-conventions.md` §2) did not register any of the short prefixes above. The recommendation in V2-E-23 to place a namespace table in the README remains open (`08/plan-wbs.md:62`, `07/roadmap.md:419`).
