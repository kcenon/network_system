---
doc_id: "NET-GUID-078"
doc_title: "V2-C Test Coverage and Traceability Recount Verification"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# V2-C Test Coverage and Traceability Recount Verification

> Auditor: V2-C (independent verification, 2026-12-06). No plan documents were modified.
> Recount script: `tools/v2c_recount.py` (`python3 -I tools/v2c_recount.py .`; pass `-v` to list the linked items per mandatory requirement).

## 0. Scope

### 0.1 What Was Verified

- Re-extracted requirements and levels from the source headings (`**REQ-..**`, `#### REQ-..`) and "Level" lines across the four requirements documents (`runtime.md`, `api-migration.md`, `tls-protocol-security.md`, `testability-build.md`). The index (`index.md` §6) was not used.
- Split all 217 item rows in `test-items.md` into 9 columns and re-extracted the "Target REQ", "Control", and "State" columns. Requirements inside "No mandatory target REQ (Recommended …)" and "Recommended REQ-…" notations were excluded from strict mappings.
- Cross-checked all `SC-nn` controls in the security plan against the "Control" column of the test items.
- Read the evaluation rules in `tools/build_trace.py`. To observe the actual outputs of those rules, imported its loader functions (`load_requirements`, `load_adrs`, `load_design_trace`) from a separate script in `$TMPDIR` and printed only the results. Recount figures were computed without using those functions.
- Read the requirement statements and verification clauses side-by-side with the pass criteria of the linked tests for roughly 60 mandatory requirements, grouped by domain: runtime lifetime and shutdown (`REQ-RT-09`~`13`, `15`, `22`~`27`), backpressure and limits (`REQ-BUF-01`, `02`, `04`, `05`, `07`~`09`, `REQ-SEC-05`, `REQ-API-17`~`19`, `REQ-IO-02`, `04`, `17`), TLS (`REQ-TLS-03`, `07`, `09`~`12`, `14`~`16`, `19`, `22`, `31`, `33`, `35`, `44`), HTTP/WebSocket parsers (`REQ-PRT-02`~`07`, `23`, `24`, `26`~`29`, `48`, `49`, `53`, `54`), API compatibility (`REQ-API-01`, `06`, `10`, `14`, `15`, `21`, `24`, `26`, `28`, `30`, `33`, `35`, `37`), and observability, security, and build (`REQ-OBS-09`, `REQ-SEC-01`, `03`, `06`, `09`, `REQ-TST-07`, `REQ-BLD-01`, `REQ-IO-01`, `10`, `11`, `26`, `REQ-TMR-01`). Only the items where issues were found are reported below.
- Cross-checked the 38 deferred items and 4 audit items against the PRT §2.10 applicability table, ADR-025, and the design traceability table.
- Cross-checked the control statements and pass criteria of linked tests for 34 of the 61 controls classified as "Behavioral" (SC-01~05, 16~21, 29~30, 33~38, 41~42, 46, 51, 56~60, 62~65, 68~69).
- Cross-checked the 200 enabled items against the `test-plan.md` §4.2 matrix (`K-01`~`K-21`). Read §11 and §13.

### 0.2 What Was Not Verified

- Did not inspect the work-item (WBS) evaluation in `build_trace.py`. Only confirmed via keyword search that `TST-HLD-02`~`07` do not appear in the WBS.
- Did not verify whether ADR bodies accurately justify their "Satisfied" judgments (covered by another V2 axis).
- Did not cross-check row by row in `test-plan.md` §8 (suspected-defect regressions) or §9.2 (per-row tests for the behavioral change list).
- Did not read `threat-model.md`.
- Did not read the pass criteria for 27 of the 61 controls. Could not verify whether the "Behavioral" classification is accurate for those 27 controls (nor for SC-74, making 28 unverified in total).
- Descriptions of platform-tool behavior (Windows Debug CRT `abort` dialogs, TSan with `fork`) are the auditor's judgment rather than claims from the research document (R9); those findings are marked "judgment".

## 1. Comparison of Recount Results and Author Figures

| Item | Author | Recount | Match |
|------|-------:|--------:|:-----:|
| Requirements | 287 | 287 | Yes |
| Mandatory / Recommended / Optional | 206 / 76 / 5 | 206 / 76 / 5 | Yes |
| Test items | 217 | 217 | Yes |
| Enabled / Audit / Deferred | 200 / 9 / 8 | 200 / 9 / 8 | Yes |
| Enabled by layer (UNIT 22, CON 9, FLT 13, SIM 38, INT 39, LIFE 12, FUZ 9, CNF 7, IOP 3, PERF 7, SEC 10, API 14, BLD 17) | §2.1 table | Same | Yes |
| Mandatory requirements linked to an enabled test | 164 | 164 | Yes |
| Mandatory requirements covered only by audit | 4 (`MIG-08`, `09`, `12`, `17`) | 4, same IDs | Yes |
| Mandatory requirements covered only by deferred items | 38 | 38, same IDs as §2.3 table | Yes |
| Mandatory requirements with zero items | 0 | 0 | Yes |
| Non-existent requirement IDs referenced by items | (not stated) | 0 | - |
| Total controls / controls linked to items | 84, 84 | 84, 84 | Yes |
| Controls with no enabled test | Deferred 13 + Audit-only 5 = 18 | 18 (SC-06, 09~15, 22~26, 66, 75~78) | Yes |
| Control classification (Behavioral 61, Demonstration 8, Check-only 2, Deferred 13) | §3.6 | Range sums match 61+8+2+13 = 84; classification validity in §6 | Counts match |

Additional figures from the recount:

- Mandatory requirements linked to exactly one enabled test item: 87. For these 87 requirements, if that single item fails to adjudicate the requirement, coverage drops immediately to a gap (the findings in §3~§5 apply here).
- Enabled items among the 200 not assigned to any slot in the §4.2 matrix: 6 (`TST-CNF-05`, `TST-CNF-07`, `TST-IOP-03`, `TST-SEC-08`, `TST-SEC-09`, `TST-SEC-10`). See V2-C-01.

Conclusion: All author figures reproduce exactly. The problem is not the counts, but the counting rules and the quality of the mappings.

## 2. Finding Summary

| Severity | Count | IDs |
|----------|------:|-----|
| Blocking | 1 | 01 |
| Major | 16 | 02, 03, 05, 06, 07, 08, 09, 10, 11, 12, 18, 19, 20, 22, 25, 26 |
| Minor | 9 | 04, 13, 14, 15, 16, 17, 21, 23, 24 |

## 3. Traceability Counting Rules

### V2-C-01 Six enabled items do not run in any slot of the CI matrix

- Severity: Blocking
- Location: `plan/test/test-plan.md:325`~`347` (§4.2 matrix), `plan/test/test-items.md:206` (CNF-05), `:207` (CNF-07), `:216` (IOP-03), `:241` (SEC-08), `:242` (SEC-09), `:243` (SEC-10), `test-plan.md:715` (§11.1)
- Source text: §11.1 states "Unit pass means every item belonging to that unit has passed in its corresponding slots (§4.2)." K-15 lists only "CNF-01~04, CNF-06, IOP-01, IOP-02", K-01 lists only "SEC-03~07", and K-13 lists only "SEC-01(PR), SEC-02(nightly)".
- Why this is a defect: These six items have no "corresponding slot". If CI is built according to the matrix, these items will never execute, yet traceability counts them as enabled tests:
  - The only enabled test for `REQ-PRT-01` (Mandatory) is `TST-CNF-05`.
  - The only test for `REQ-TLS-32` and `REQ-TLS-33` (Mandatory) is `TST-SEC-08`. No CI slot catches a key-logging callback left in a release build or secrets written via `SSLKEYLOGFILE`.
  - `TST-CNF-07` is the sole adjudication mechanism for the TLS client MUST checklist (§13 item 6).
  - `TST-IOP-03` is the measurement that finalizes the provisional value in `REQ-SEC-04` row 17.
  - `TST-SEC-09` (SC-73) and `TST-SEC-10` (SC-60) are the sole enabled tests for those controls.
- Recommendation: Add slots and cadences for all six items in §4.2. Add an automated check comparing the matrix slot lists against enabled items in `test-items.md` to a cross-check job such as `TST-SEC-01` (the author's script does not perform this check either).

### V2-C-02 Traceability script counts "Out of Scope" rows as decisions

- Severity: Major
- Location: `tools/build_trace.py:19`, `:298`~`:314`; `plan/architecture/api-compatibility.md:743`
- Source text: Script docstring states "Rows marked 'Out of Scope' in `api-compatibility.md` §20 are not counted as decisions." However, the code only checks `'Out of Scope' in cell` on `cell = r[k]` (the design-location column). The row at `api-compatibility.md:743` is `| REQ-MIG-08, REQ-MIG-09, REQ-MIG-13, REQ-MIG-15, REQ-MIG-16 | Release procedure (detailed plan) | Out of scope for this document |`. "Out of scope" is in the third column (Judgment).
- Why this is a defect: By the script's own rule, this row is not a decision. Yet "Release procedure (detailed plan)" from the design-location column is entered as the decision, filling the decision column for mandatory `REQ-MIG-08` and `REQ-MIG-09`. Neither requirement appears in any ADR requirement table (verified on re-run: this single string is the entire content of their decision column). Thus §7 of the Conventions ("at least one decision") is actually empty while being reported as "0 gaps".
- Recommendation: Fix the script to check every column in the row for "Out of Scope". After fixing, re-evaluate the decision column for `REQ-MIG-08` and `09`. If they are procedural requirements that do not need a design decision, document that explicitly as an exception in Conventions §7.

### V2-C-03 Range rows, tensions, and deferrals all count as "Has Decision"

- Severity: Major
- Location: `tools/build_trace.py:14`~`:21`, `:252`, `:303`~`:307`, `:571`~`:578`; `plan/architecture/tls-and-protocols.md:604`~`606`
- Source text: `(Tens)` "rows whose judgment is not 'Satisfied' or 'N/A' (Tension, Handed off, Attached, Partial, etc.)", `(N/A)` "rows starting with 'N/A' … counted as decisions", `(Rng)` range rows in the design traceability table. `dec_cell` treats all four plus `"§n.n"` locations with equal weight as filled.
- Why this is a defect: Re-running the loader shows that 75 of the 206 mandatory requirements receive zero "Satisfied" entries across all ADR tables: 47 are filled solely by range rows `(Rng)` in the design traceability table, 24 by tensions `(Tens)` plus range rows, 1 (`REQ-IO-15`) by "N/A", and 3 solely by section citations without an ADR. Examples that are actually gaps or deferrals:
  - `REQ-PRT-09` (HTTP/1.1 server pipelining, after J-1): the range row `REQ-PRT-03`~`09` attaches ADR-024 and ADR-026, counting it as "Has Decision". Yet HTTP/1.1 server design is deferred until after J-1 (the same row's note says "server behavior (`09`, etc.) is J-1").
  - `REQ-PRT-10`~`22` (13 HTTP/2 items): a single range row attaches "ADR-025 J-2, ADR-026 item 1". ADR-025 J-2 is a deferral ("decided at the decision point"), and ADR-026 item 1 covers handling oversized field blocks—not frame sizes (`PRT-15`), flow control, or the rest of HTTP/2.
  - `REQ-PRT-22`, `REQ-PRT-44`: ADR-025's judgment column says "Applies if an external library is selected". A conditional sentence is counted as a decision.
  - `REQ-RT-12`, `REQ-BUF-04`: ADR-001's judgment column says "Handed off as an obligation of the backend interface (ADR-005)", and "Handed off" is counted as a decision (not verified whether these two also receive "Satisfied" in another ADR).
- Recommendation: Split decision kinds into separate columns in the traceability table (Satisfied / Deferred (Decision Point) / Tension / Handed Off). Under Conventions §7, count only "Satisfied" or "Deferred (Decision Point and its ADR)", and tally deferrals separately. Either have design documents mark whether every requirement in a range row shares the same decision, or have the script label range-row sources separately as `(Rng-range)`.

### V2-C-04 Test cells are filled with deferred and audit items

- Severity: Minor
- Location: `tools/build_trace.py:22`~`23`, `:580`~`:596`; `plan/test/test-items.md:304`~`314`; `plan/test/test-plan.md:96`
- Source text: "Deferred and audit items also count as test items." §2.2: "Therefore all 206 mandatory requirements have at least one item ID."
- Why this is a defect: Although the rule is disclosed and the script separately lists "requirements without an enabled item", the headline figure "0 gaps" still includes 42 placeholders (38 deferred, 4 audit). Five of the seven deferred rows have pass criteria reading "Defined when J-n opens", and a single row `TST-HLD-04` covers 13 mandatory requirements. `TST-HLD-02`~`07` do not appear under WBS "Related Identifiers" (keyword search; only `TST-HLD-01` appears in `WBS-1.19`). It is unverified whether splitting those items when a decision point opens is tracked in the schedule.
- Recommendation: Report the traceability header count as four numbers, such as "Enabled 164 / Audit 4 / Deferred 38 / Gaps 0". Link each `TST-HLD-nn` as a related identifier on its corresponding decision-point WBS item.

## 4. Mapping Quality: Implementations Violating Requirements While Passing Tests

### V2-C-05 No test enforces that `stop()` waits for in-progress callbacks

- Severity: Major
- Location: `plan/requirements/runtime.md:157` (REQ-RT-09), `api-migration.md:274` (REQ-API-26); `plan/test/test-items.md:96` (SIM-13), `:137` (INT-11); `test-plan.md:210`
- Source text: Requirement verification: "While a receive callback sleeps for 200ms, another thread calls `stop`. Fails if `stop` returns before the callback finishes." `TST-SIM-13`: "A caller acting as an external thread invokes `stop()` during send/receive (caller-driven, stop-only pump)." `TST-INT-11`: "Call `stop()` from an external thread on a server and client performing send/receive. 50 connections, 1,000 iterations … 0 callbacks executing on return." §3.4: "Switch where `stop()` does not wait for in-progress callbacks: `TST-SIM-13` and `TST-INT-11` must fail."
- Why this is a defect:
  - `TST-SIM-13` runs on a single caller-driven loop. Callbacks execute only when the caller drives the pump, so no callback can be in progress at the moment the caller invokes `stop()`. It cannot distinguish a non-waiting `stop()`.
  - `TST-INT-11` does not force a callback to be executing when `stop()` is called. Even a non-waiting implementation passes iterations where `stop()` lands between callbacks; whether it is caught in N iterations depends on the scheduler.
  - The core mechanism from the requirement's verification clause (holding a callback open while calling `stop`) is missing from the test items. §11.3 item 8 ("do not rely on `sleep` for ordering") may explain omitting `sleep`, but no replacement synchronization point was specified.
  - The §3.4 bad-implementation switch check fails to hold for these two items.
- Recommendation: Add to `TST-INT-11` (or a new item): "While a receive callback blocks on a latch, an external thread calls `stop()`, and releases the latch before `stop()` can finish; fail if `stop()` returns before the latch is released." Update the §3.4 switch target to point to that item.

### V2-C-06 No test exercises the `thread_system` pool path of `REQ-RT-15`

- Severity: Major
- Location: `plan/requirements/runtime.md:193`; `plan/test/test-items.md:100` (SIM-17), `:75` (FLT-10)
- Source text: Requirement: "Every task the runtime submits to the `thread_system` pool must … catch all exceptions, and no exception may reach the `thread_system` worker loop." Verification: "1,000 iterations … passes if worker count does not decrease." `TST-SIM-17` uses environment `sim` (single loop, fake resolver). `TST-FLT-10` injects pool submission failure.
- Why this is a defect: The target of the requirement (the pool worker loop) does not exist in simulation. No item tests a user offloading task throwing on the pool (in `test-items.md`, "offloading" appears only in destruction cases `LIFE-02` and `LIFE-10`). The verification clause's "worker count does not decrease" and "1,000 iterations" are also absent from pass criteria. An implementation that omits `catch(...)` in the pool task wrapper passes every test.
- Recommendation: Add an item in the real execution environment (`os`) where both offloading tasks and resolution tasks throw `int` and `std::runtime_error`. Include "process survives, pool worker count unchanged (via internal runtime counter), echo continues on other connections, 1,000 iterations" in pass criteria.

### V2-C-07 `REQ-BUF-04` (three platforms) is checked only on the simulation backend

- Severity: Major
- Location: `plan/requirements/runtime.md:511`; `plan/test/test-items.md:114` (SIM-31)
- Source text: Requirement verification: "Overwrite the stack buffer immediately after calling `send` with it. Passes if the peer receives the original contents. Three platforms." `TST-SIM-31` environment: `sim · L·M·W · A · O*`.
- Why this is a defect: A defect where the caller's buffer is referenced rather than copied actually manifests in the OS backend's async write submission (e.g., IOCP `WSASend` holding the supplied buffer until completion). The simulation backend never traverses that submission path; `L·M·W` merely runs the simulation binary on three OSes. No real-backend (`INT`) test overwrites the user buffer (`TST-INT-04` does not overwrite the buffer).
- Recommendation: Add an `INT` item with `os · L·M·W` that fills the kernel send buffer so async writes remain pending while the user buffer is overwritten and freed. Use Debug Heap on Windows for the verdict.

### V2-C-08 The Windows case for `REQ-RT-12` is missing, and `W · A` notation creates an undecidable criterion

- Severity: Major
- Location: `plan/requirements/runtime.md:175`; `plan/test/test-items.md:59` (CON-08), `:73` (FLT-08); `test-plan.md:333`, `:335`
- Source text: Requirement verification: "0 ASan reports across all three platforms. Windows includes calling `closesocket` while `WSARecv`/`WSASend` are pending." `TST-CON-08` environment: `os · L·M·W · A (10k iterations, provisional)`, pass criteria: "0 ASan reports". `TST-FLT-08`: "cases where a completion packet arrives and where it does not (immediate failure, no packet after cancellation)". K-07 (`W`) uses "Debug Heap"; K-09 (`W` ASan) is "non-gating".
- Why this is a defect: Calling `closesocket` on a socket with pending I/O does not appear in any item's description. `W · A` and "0 ASan reports" in `TST-CON-08` cannot be adjudicated in any gating Windows slot. On Windows, freeing an `OVERLAPPED` or buffer before completion is checked only by the allocation counter in `TST-FLT-08`, and that item does not exercise the `closesocket` path.
- Recommendation: Add "destroy owning object after `closesocket` with pending read/write" as a case in `TST-FLT-08`. Fix config notation on items containing `W` to reflect the actual slots (Debug Heap, allocation counter) and state pass criteria using those mechanisms.

### V2-C-09 No hand-crafted test for chunk-size integer overflow

- Severity: Major
- Location: `plan/requirements/tls-protocol-security.md:386`~`387` (`REQ-PRT-02` and evidence `R8-C14`); `plan/test/test-items.md:28` (UNIT-04), `:36` (UNIT-11), `:40` (UNIT-15); `plan/architecture/tls-and-protocols.md:421`
- Source text: Requirement: "All protocol parsers must read length and count fields without integer overflow …" Evidence: "`R8-C14` and `R8-C181` (prevent integer overflow on `chunk-size` and `Content-Length`, MUST)". Verification: "For each protocol's length field, test max value, max value minus header length, 2^63, 2^64-1". Design L1 row: "`Content-Length`, `chunk-size`, WebSocket 64-bit length".
- Why this is a defect: Chunked response parsing for the HTTP/1.1 client is enabled in this phase. Yet none of `UNIT-04` or `10`~`15` feed large values into the `chunk-size` field (hexadecimal length). `UNIT-11` tests only 2^64 for response `Content-Length`, omitting 2^63, 2^64-1, and "max value minus header length". An implementation that overflows while accumulating `chunk-size` in 64 bits passes until fuzzing (`TST-FUZ-02`) happens to generate that value; fuzzing does not guarantee distinguishing this defect.
- Recommendation: Add response `chunk-size` values `FFFFFFFFFFFFFFFF`, `10000000000000000`, values with many leading zeros, and limit + 1 to `UNIT-11` or a new item, with pass criteria "`malformed` or `limit_exceeded` before allocation, 0 UBSan reports". Record the corresponding request-side cases under the J-1 deferral.

### V2-C-10 Request-smuggling variants and the accepted case are missing from `TST-UNIT-04`

- Severity: Major
- Location: `plan/requirements/tls-protocol-security.md:408` (REQ-PRT-03); `plan/test/test-items.md:28`
- Source text: Requirement verification: "Passes if 400 and connection close are produced for each of the four inputs and their variants (case, whitespace, comma-separated lists). Comma-separated `Content-Length` with identical values is accepted." `TST-UNIT-04` pass criteria: "For each case, action is `send_then_close` and output is 400. Length values 2^63 and 2^64-1 error before allocation."
- Why this is a defect: Most smuggling bugs arise in variants (`Transfer-Encoding: Chunked`, trailing space after `chunked `, lists like `gzip, chunked`). The item lists only the four canonical cases. Moreover, because the "identical-value comma list is accepted" case is omitted, an implementation that rejects it (violating the requirement) still passes. The response-side `UNIT-11` includes this accepted case (`10, 10`), while the request side does not.
- Recommendation: Add case/whitespace/comma-list variants and the accepted `Content-Length: 10, 10` case to `UNIT-04`'s case list.

### V2-C-11 No `libssl` in the matrix can exercise the `SSLKEYLOGFILE` defenses

- Severity: Major
- Location: `plan/requirements/tls-protocol-security.md:305` (REQ-TLS-33); `plan/security/security-plan.md:250` (SC-62); `plan/test/test-items.md:241` (SEC-08); `test-plan.md:690`, `:163`
- Source text: SC-62: "(2) release configure fails when `enable-sslkeylog` is detected at build time; (3) at release runtime, if the env var is set and detection reports 'present/unknown', return 'key-logging environment' error". `TST-SEC-08` environment: `build · L·M·W · R · O*`. §10: "`PV-27` black-box test → `TST-SEC-08`".
- Why this is a defect: The OpenSSL versions in the matrix are our pinned 3.5, 4.0, and 4.1 builds. Without an OpenSSL `libssl` built with `enable-sslkeylog` in the matrix, (1) the black-box test always passes on an un-optioned `libssl`, and (2) build detection and (3) runtime defense never execute. Deleting the detection code still leaves every test passing. `PV-27` is a one-off verification and does not prevent regressions. Because of V2-C-01, this item does not run in any slot at all.
- Recommendation: Add a CI slot with OpenSSL built with `enable-sslkeylog`. In that slot, verify (2) release configure failure, (3) `keylog_environment` error on context creation, and a contrast check showing a keylog file is written when the defense is disabled.

### V2-C-12 Items claiming to catch multithreaded bugs while judged solely in simulation

- Severity: Major
- Location: `plan/test/test-items.md:109` (SIM-26), `:95` (SIM-12), `:100` (SIM-17), `:114` (SIM-31); `test-plan.md:415`, `:801`~`803`
- Source text: `TST-SIM-26` Defect Distinguished: "Late completion after timeout touches freed state (new-implementation counterpart of suspected `R2-C116`)", environment: `sim · L·M · A · O*`. §5 item 2: "Semantics that could differ under real threads (stop, stop inside callback, callback serialization) have equivalent-verdict items in `INT`." §13 item 2 notes only the breadth of the 9 `CON` items as a limitation.
- Why this is a defect: A use-after-free caused by a deadline timer racing with a late completion across threads cannot reproduce in single-loop simulation. `SIM-12` (setter swap vs. first byte), `SIM-17` (V2-C-06), and `SIM-31` (V2-C-07) also lack real-backend pairs. The pair table in §5 item 2 contains only three pairs, and §13 fails to list "semantics judged solely in `SIM`" as a limitation.
- Recommendation: Add a column to `SIM` items indicating "Can this differ under real threads?", and give every "Yes" item an `INT` pair—at minimum `SIM-26` (handshake deadline, T config), `SIM-12`, `SIM-17`, and `SIM-31`. Add this limitation to §13 item 2.

### V2-C-13 Pass criteria of `TST-PERF-01` fail to distinguish its "Defect Distinguished"

- Severity: Minor
- Location: `plan/test/test-items.md:222`; `plan/requirements/runtime.md:274`
- Source text: Defect Distinguished: "Backend uses threads or polling proportional to socket count; fd-limit handling is missing." Pass criteria: "10,000 echoes pass. Idle memory is recorded only."
- Why this is a defect: A backend spawning one thread per socket can still pass 10,000-connection echoes. Since §2.4 delegates that part to analysis, requirement adjudication is not left empty, but this column violates its own definition (`test-items.md:10`: "an erroneous implementation that would pass if this test did not exist").
- Recommendation: Either add "process thread count during 10,000 connections <= configured value + fixed constant" to pass criteria, or remove that phrase from the Defect Distinguished column.

### V2-C-14 `REQ-TLS-07` is linked to an item that does not test it

- Severity: Minor
- Location: `plan/requirements/tls-protocol-security.md:132`; `plan/test/test-items.md:129` (INT-03), `:130` (INT-04)
- Source text: Requirement verification: "Under a TSan build, multiple threads concurrently request send and receive on a single connection." Linked item `TST-INT-03`: "Swap the TLS context on an active connection and continue using the existing connection."
- Why this is a defect: `INT-03` does not generate concurrent sends and receives on one connection. The item that actually sets up that test is `INT-04` (TLS, T config, 8 threads), yet `REQ-TLS-07` is missing from `INT-04`'s Target REQ column. Traceability that counts only links cannot detect this mismatch.
- Recommendation: Add `REQ-TLS-07` to `INT-04`'s targets and add concurrent receive requests to its description.

### V2-C-15 `REQ-TLS-44` verification clause and `TST-SIM-25` conflict on the `stop` case

- Severity: Minor
- Location: `plan/requirements/tls-protocol-security.md:181`; `plan/test/test-items.md:108`; `plan/architecture/tls-and-protocols.md:864`
- Source text: Requirement verification: "abort, component stop, malformed peer record (error), idle deadline expiration … passes if all four cases produce a close result distinct from 'normal close'." `SIM-25`: "`stop()` and execution-environment destruction produce 0 `close_notify` and 0 error/close notifications." Design: "`stop()` emits no notification at all, so it does not 'report as normal'."
- Why this is a defect: Literally following the requirement verification clause requires a return/result "value" in the `stop` case, whereas the design and test emit no notification. The design's judgment may be right, but the verification clause cannot be executed as written. Also, idle deadline expiration is missing from `SIM-25` and is instead tested in `SIM-03`, which does not list `REQ-TLS-44` as a target.
- Recommendation: Feed back to requirements to revise the `stop` case in the verification clause to "0 notifications". Add `REQ-TLS-44` to `SIM-03`'s targets.

### V2-C-16 Items omitting part of their target requirement's verification verdicts from pass criteria

- Severity: Minor
- Location and source text (Requirement → Item):
  - `REQ-RT-11` (`runtime.md:169`) "interleave cancel, close, and `stop` … 0 LSan leaks" → `TST-CON-08` (`test-items.md:59`) tests cancel only and ASan only.
  - `REQ-RT-13` (`:181`) "close syscall count (counted via seam) equals 1 per socket, ASan·TSan" → `TST-INT-12` (`:138`) checks "procedure call count 1, 0 TSan reports".
  - `REQ-API-19` (`api-migration.md:225`) "fails if process memory growth exceeds limit plus a constant" → `TST-SIM-08` (`:91`) checks instrumented queued bytes only.
  - `REQ-BUF-09` (`runtime.md:541`) "pass `REQ-BUF-05`, `07`, `08` tests with the pool replaced by an unbounded default queue" → those tests run in `sim`, which has no pool.
  - `REQ-TST-07` (`testability-build.md:162`) "must contain no mutable global state (singletons, static registries, static metric stores)" → linked items check only leaks, two-instance execution, and thread counts; no check scans for writable static symbols.
  - `REQ-IO-10` (`runtime.md:328`) "after peer RST … error is reported as a send error" → `TST-INT-09` (`:135`) tests "peer-closed socket" with no verdict on error reporting.
  - `REQ-TLS-03` (`tls-protocol-security.md:108`) (1) "peer sends `update_requested` KeyUpdate on a read-only connection" → `TST-SIM-20`'s case list has no KeyUpdate; `INT-26`'s "KeyUpdate on successful resumption" runs only when resumption is enabled.
- Why this is a defect: Individually small, but while link-counting traceability reports them as "covered", parts of the requirement's stated verdicts exist in no test item.
- Recommendation: Add a table in §2.2 pairing each item with its target requirement's verification clause to confirm every verdict unit appears in pass criteria, and fix the seven items above.

### V2-C-17 Undecidable pass criteria

- Severity: Minor
- Location and source text:
  - `TST-INT-15` (`test-items.md:141`) "thread count <= configured value + fixed constant" — no constant value is given.
  - `TST-SIM-35` (`:118`) "within a fixed number of loop iterations" — no iteration count is given.
  - `TST-LIFE-09` (`:179`) "metric values change by the same rule before and after shutdown" — no rule is given.
  - `TST-SIM-24` (`:107`) "handling matches the requirement wording" — expected outcome is absent from the item.
  - `TST-BLD-09` (`:276`) "defined outcome per injection" — no outcome table is given.
  - `TST-SIM-15` (`:98`) "'blocking' row is called prior to stop completion" — on a single caller-driven loop, calling a blocking method on that sole thread prevents stop from progressing; no adjudication mechanism (separate thread, timeout) is specified.
- Why this is a defect: Violates Conventions §5 item 4; pass and fail cannot be separated mechanically.
- Recommendation: Specify numeric values or mark them "provisional" and add finalization methods in §11.4. Move the blocking row of `SIM-15` to `INT`.

## 5. Deferred and Audit Items

- All 38 deferred items were judged legitimate. Basis:
  - `REQ-IO-15`: `io_uring` not adopted (ADR-001). Conditionally mandatory.
  - `REQ-PRT-04`, `09`: PRT §2.10 applicability table places these after J-1 (`tls-protocol-security.md` revision history R-14). The response counterpart (`PRT-50`) is enabled.
  - `REQ-PRT-31`, `46`, `47`: ADR-025 deferred compression to J-1, and no decompression call path exists in this phase (ADR-025 row 32, TLS design L5 row "after J-1").
  - `REQ-PRT-10`~`22`, `43`, `44` (J-2), `32`~`41`, `REQ-TLS-43` (J-3), `REQ-TLS-37`~`42` (J-4): ADR-025 decision points.
  - Found no behavior included in the initial release whose tests were deferred.
- The 4 audit items (`MIG-08`, `09`, `12`, `17`) are release/migration process requirements, so audits rather than tests are appropriate. However, the cross-check script for `TST-CHK-01` and execution location for `TST-CHK-03` remain "defined by the detailed plan". Confirmed that `WBS-5.8` and `WBS-6.2` reference these items; did not verify whether the cross-check script spec appears in WBS completion criteria.
- For placeholder issues with deferred items, see V2-C-04.

## 6. Controls

### V2-C-18 Two "Check-only" controls violate `REQ-SEC-06`, yet `REQ-SEC-06` is counted as covered by enabled tests

- Severity: Major
- Location: `plan/test/test-plan.md:247`, `:258`; `plan/requirements/tls-protocol-security.md:835`; `plan/security/security-plan.md:275` (SC-75), `:277` (SC-77)
- Source text: §3.6: "The two Check-only controls (SC-75, SC-77) have only 'audit' in their requirement verification clauses. Adding demonstrations would require changing the requirement verification clause." `REQ-SEC-06`: "Each item must have at least one test that fails in a build where the control is disabled or its enforcement code is removed."
- Why this is a defect: Mandatory `REQ-SEC-06` requires a "fails when disabled" test for every row in the control list. The plan itself records that two rows lack one, yet counts `REQ-SEC-06` as covered by enabled tests (`TST-SEC-01`, `02`). Its justification also fails to hold: SC-71 added a demonstration (build without hardening) without altering its requirement verification clause (`test-plan.md:253`). In the same way, SC-75 can verify that the Scorecard check fails on a demonstration change pinning an action by tag, and SC-77 can verify that cross-checking fails on an artifact with one dependency removed from the SBOM.
- Recommendation: Add demonstration changes to `TST-CHK-06` and `08` to promote them to "Demonstration", or feed back to requirements to exempt both controls from `REQ-SEC-06`. Until then, count `REQ-SEC-06` as "partially covered".

### V2-C-19 Controls counted as "Behavioral" that lack tests for part of their verdicts

- Severity: Major
- Location: `plan/test/test-plan.md:245`, `:260`~`263`; control statements in the corresponding rows of `plan/security/security-plan.md`
- Source text: §3.6: "Behavioral: an executable test fails when the control is disabled." Lists only SC-40, SC-50, and SC-38·SC-52 (manually inspected) as "partially mapped".
- Why this is a defect: Among the 34 controls cross-checked by the auditor, the following lack corresponding tests for parts of their control-statement verdicts, and most are absent from §3.6's "partially mapped" list:
  - SC-38 (`security-plan.md:216`): "security level 2, TLS compression off, renegotiation off". Pass criteria for `TST-INT-25`, `CNF-03`, and `CNF-04` check only version floor, cipher suites, and `renegotiation_info`. §7.2 excludes tlsfuzzer scripts expecting renegotiation (`test-plan.md:495`). An implementation leaving renegotiation enabled or setting security level 1 passes all tests.
  - SC-42 (`:220`): `revocation = ocsp_stapling` (soft/hard) is a public configuration value (ADR-022 line 131). `TST-INT-24` tests CRL only. A defect where OCSP hard-fail accepts a server without a staple goes uncaught.
  - SC-59 (`:247`): "`Set-Cookie` and `Proxy-Authorization` values, bodies, and Close reasons cannot be log fields". `TST-SEC-06` inserts canaries only for key passwords, ticket keys, `Authorization`, and `Cookie`. HTTP client response bodies and WebSocket Close reasons enter as remote input in this phase.
  - SC-65 (`:258`): "0 for size limits means '0 bytes allowed'". No item tests the semantics of size limit 0 (0 keyword hits); `TST-SEC-04` checks only that defaults are non-zero.
  - SC-68 (`:261`): "600s+ per target on PR, corpus preservation, coverage regression monitoring" is a CI gate. `TST-FUZ-01`~`08` test the cores only and do not verify gate effectiveness (a config that swallows failures, or runtime duration). Like SC-67 and SC-72, it belongs under "Demonstration", yet has no demonstration.
  - SC-60 (`:248`): "zeroize immediately after policy compilation" and the `cleanse_plaintext` option have no tests. Post-destruction observation in `TST-SEC-10` is marked "to be verified".
- Recommendation: Add items or cases for each verdict above, or move them to "partially mapped" in §3.6 with reasons. Re-perform §3.6 classification per verdict of each control statement rather than per control (§13 item 12 already notes this risk).

### V2-C-20 Structural controls have no defined "disable" mutation, leaving their "Behavioral" classification unverified

- Severity: Major
- Location: `plan/test/test-plan.md:173`~`189` (§3.2), `:238`, `:835`~`836`
- Source text: §3.2: "Decision points of controls are wrapped in `CONTROL_POINT`. The mutation job builds with the decision forced to 'allow'." §3.6: "Runtime controls use these tests via the `CONTROL_POINT` mutation job." §13 item 15: "Remaining items are verified only via §3.2 mutation (control points) or review."
- Why this is a defect: Controls such as SC-46 (immutable context), SC-56 (slots and generation tokens), SC-57 (single send queue), SC-58 (no static objects, destruction diagnostics), SC-63 (`crypto_random`), and SC-69 (callback exception isolation) are structural rather than "allow/deny" predicates. With no predicate to wrap in `CONTROL_POINT`, the mutation job cannot disable them. Of the five "known-bad implementation" switches in §3.4, only SC-56 (generation check) and part of SC-57 (caller buffer reference) cover any of them. The "Behavioral" classification of these controls is manual judgment, and the "fails when disabled" requirement of `REQ-SEC-06` is unverified.
- Recommendation: Add a "Disable Method" column to the §3.6 table recording how each control is disabled (mutation point, bad-implementation switch, or N/A with reason). Expand §3.4 switches to cover structural controls (e.g., removing `catch(...)` for SC-69, ignoring `failed` state for SC-48, allowing context mutation for SC-46).

### V2-C-21 SC-71 "Demonstration" checks linker hardening only

- Severity: Minor
- Location: `plan/security/security-plan.md:271`; `plan/test/test-items.md:280` (BLD-13); `test-plan.md:246`, `:259`
- Source text: SC-71: "GCC/Clang OpenSSF bundle, … MSVC …, test both with standard-library hardening enabled and disabled". `TST-BLD-13`: "`BIND_NOW`, `GNU_RELRO`, and `GNU_STACK` on shared-library artifacts".
- Why this is a defect: §3.6 flags only the MSVC side as to be verified. Compiler hardening flags (stack protection, `_FORTIFY_SOURCE`, etc.) and both-mode standard-library hardening tests are also absent from all items. Because the corresponding requirements (`REQ-BLD-05`, `07`, `09`) are Recommended, mandatory coverage is unaffected.
- Recommendation: Add SC-71 to the "partially mapped" list in §3.6 and note the missing verdicts.

## 7. Per-Unit Pass Criteria

### V2-C-22 Section 11.1's definition of "Pass" drops most matrix slots and contradicts its first sentence

- Severity: Major
- Location: `plan/test/test-plan.md:715`, `:720`, `:327`~`347`
- Source text: "Unit pass means every item belonging to that unit has passed in its corresponding slots (§4.2)." "'Pass' means all PR slots among K-01~K-08 are green on the same commit, and nightly slots have been green for the last 7 consecutive runs (provisional)."
- Why this is a defect:
  - PR-cadence slots are K-01~05, 07, 10, 11, 13, 14, 15 (partial), and 20. Because the second sentence omits K-10 (coverage → `TST-SEC-07`), K-11 (fuzzing 600s), K-13 (`TST-SEC-01`), K-14, and K-20 (TLS-disabled build `INT-35`, `BLD-16`), a unit can "Pass" while these slots are red. The first sentence states those items must pass; an adjudicator can pick either rule.
  - K-06 and K-08 are nightly slots, yet fall inside "PR slots among K-01~K-08".
  - Which "nightly slots" count (all of K-06, 08, 09, 12, 15~18, 21, or only slots where that unit's items run) is unspecified. K-09 is "non-gating" and must not enter the 7-consecutive-run condition.
- Recommendation: Add a column in the §11.2 table listing required slots per unit, and revise §11.1's second sentence to: "all PR slots to which items of that unit are assigned are green, and assigned nightly/weekly slots (excluding non-gating slots) have been green for the last N consecutive runs."

### V2-C-23 Human judgment and retry rules can destabilize mandatory requirement verdicts

- Severity: Minor
- Location: `plan/test/test-plan.md:493`, `:495`, `:738`~`742`
- Source text: "Intermediate classifications are judged and recorded per case by a human." "Scripts expecting features intentionally rejected by our policy … are excluded from the list with reasons noted." "Retries apply only to items tagged with a keyword. … Tagged items are reported as failures only after 3 consecutive failures."
- Why this is a defect: Autobahn intermediate classifications feed into `REQ-PRT-23`~`28` verdicts without criteria. There is no restriction on which items can receive the keyword: tagging race-catching items (`INT-01`, `INT-11`, `INT-12`) with `timing-dependent` would hide races that fail once in three runs. It is also unspecified how item 6 (quarantine if both pass and fail on the same commit) interacts with item 4 within a single run.
- Recommendation: State that retry keywords may not be attached to items linked to mandatory requirements or to TSan configurations. Create a PV or WBS item defining the pass/fail criteria for Autobahn intermediate classifications.

### V2-C-24 Numeric tagging rules are not applied consistently

- Severity: Minor
- Location: `plan/test/test-items.md:17` (rule), `:127` (INT-01), `:135` (INT-09), `:137` (INT-11), `:117` (SIM-34), `:145` (INT-37), `:162` (INT-30)
- Source text: Rule: "Cells using values from requirements are marked '(required value)'. Numbers introduced by this document are marked 'provisional'." `INT-09` "1,000 times", `INT-11` "50 connections, 1,000 iterations", `INT-01` ">= 4 workers, 100 connections" (required values, unmarked). `SIM-34` "4 MiB", `INT-37` "8 threads … 1,000 iterations", `INT-30` "1, 8, 64 … 16" (new values lacking "provisional" tag and §11.4 finalization methods).
- Why this is a defect: Cannot distinguish whether a number came from requirements or was chosen by this document. Conventions §5 item 1 requires a finalization method for every provisional value.
- Recommendation: Mechanically scan every cell containing numbers to apply the tags, and add all newly introduced numbers to §11.4.

## 8. Limitations Omitted from Section 13

### V2-C-25 Platform and configuration differences in death tests are absent from Limitations

- Severity: Major
- Location: `plan/test/test-items.md:172` (LIFE-02, `os · L·M·W · R`), `:180` (LIFE-10, `L·M·W`), `:182` (LIFE-12, `os · L·M·W · R; os · L · T`); `test-plan.md:333` (K-07 Debug Heap), `:796`~`836` (§13)
- Source text: Pass criteria: "Diagnostic message is logged and process exits via `std::terminate` within 10s. Deadlock or silent continuation is a failure."
- Why this is a defect (judgment, not a research claim):
  - Under the Windows Debug CRT, `std::terminate` → `abort` can pop up a modal dialog and hang under default settings, causing death cases to hit the 10s timeout and be misclassified as "deadlock". K-07 is a Debug build.
  - Death-test harnesses normally spawn a child process. Windows lacks `fork` and requires re-execution; calling `fork` in a multithreaded process can trigger warnings or deadlocks under TSan (`L · T` in `LIFE-12`).
  - Neither issue appears in §13, nor is the death-test execution mechanism (child spawning, exit-code assertion, diagnostic capture) documented in §4.1 or §5.
- Recommendation: Document the death-test execution mechanism in the §5 seam table. Add a PV or WBS item to verify `abort` behavior configuration on Windows slots and child-spawning behavior on TSan slots, and list both in §13 as limitations until verified.

### V2-C-26 Collector-cycle test does not guarantee cycle formation itself

- Severity: Major
- Location: `plan/test/test-items.md:182` (LIFE-12); `plan/requirements/runtime.md:266` (REQ-RT-27); `plan/architecture/runtime-architecture.md:623` (PV-14 (3)); `test-plan.md:830`~`833`
- Source text: `LIFE-12`: "Two (three) legacy-style components hold each other's last handle in callbacks and release inside their respective callbacks … forming a cycle … cycle diagnostic every time … even a single missed cycle or false positive triggers withdrawal of ADR-009 §3-10." Environment: `os` only (no simulation). PV-14 (3) specifies "both simulation backend and real backend".
- Why this is a defect: On real threads, the order in which two callbacks release each other's last handle depends on the scheduler. If one side releases first and collection completes, no cycle forms and the run finishes without diagnostics. Pass criteria do not distinguish this from a "missed cycle", causing flaky runs or erroneously triggering withdrawal of the design (ADR-009 §3-10) on runs where no cycle formed. PV-14 states it also runs in simulation, yet `LIFE-12` has no simulation column. §13 item 14 mentions only `PV-15` and post-withdrawal changes, omitting this formation problem.
- Recommendation: Restrict pass/fail judgment to runs where instrumentation (collector-list state) confirms a cycle actually formed, and record the count of non-forming runs separately. Add a simulation column to make cycle formation deterministic. Narrow the withdrawal condition to "no diagnostic on a run where cycle formation was confirmed".

## 9. Top Five Findings

1. V2-C-01 (Blocking): Six enabled items appear in no slot of the CI matrix. Mandatory `REQ-PRT-01`, `REQ-TLS-32`, and `REQ-TLS-33` are covered solely by items that never execute.
2. V2-C-05 (Major): No test enforces that `stop()` waits for in-progress callbacks. `SIM-13` structurally cannot construct the scenario, and `INT-11` fails to construct it.
3. V2-C-11 (Major): No `libssl` built with `enable-sslkeylog` exists in the matrix, so key-logging defenses (2) and (3) never execute.
4. V2-C-19 (Major): Among "Behavioral" controls, SC-38 (renegotiation, compression, security level), SC-42 (OCSP), SC-59 (bodies, Close reasons), SC-65 (size 0), and SC-68 (fuzzing gate) lack tests for those verdicts.
5. V2-C-09 (Major): No hand-crafted test covers `chunk-size` overflow (MUST) in the enabled HTTP/1.1 client response parser.
