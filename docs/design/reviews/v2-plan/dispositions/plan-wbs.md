---
doc_id: "NET-GUID-071"
doc_title: "Round 2 Cross-Verification Disposition Record: plan-wbs (`roadmap.md`, `wbs.md`, `risks.md`, `tools/build_trace.py`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Round 2 Cross-Verification Disposition Record: plan-wbs (`roadmap.md`, `wbs.md`, `risks.md`, `tools/build_trace.py`)

Date: 2026-12-06. Disposition rules follow `rulings.md` Section 1. Recorded in each document's revision history (`roadmap.md` Revision 3, `wbs.md` Revision 4, `risks.md` Revision 3; `traceability.md` has script-generated revision rows).

Scope covers findings across the five reports pointing to these four files as a location or recommendation, plus shares assigned to these four files by Rulings J1, J2, J7, J10, and J11. Also incorporated items arising from edits to other documents during disposition (Design Revision 11 `PV-52` & `ASM-35`, Security Plan SC-85–SC-89, Migration Plan R-19).

0 rejected; 1 partially rejected (one claim in V2-C-04). Threat Model AR-18 from the addendum was not accepted into the Risk Register (Section 6). "Pending" means awaiting design or Test Plan revision results.

## 1. Disposition Table

| Finding ID | Disposition | Location Modified (File & Section) | One-Line Summary |
|------------|-------------|------------------------------------|------------------|
| V2-E-01 (Blocking) | Applied | `wbs.md` WBS-0.1; new WBS-0.91, 0.92, 0.93; predecessors of WBS-0.5, 0.8, 1.11, 2.6, 0.94; `build_trace.py` cycle check | `WBS-0.1` handles Round 1 recording only. Split out D9 confirmation (`0.91`, after `PV-09`), D10/D11 confirmation (`0.92`, after `PV-14`, `PV-41`, `0.85`), and U-1/U-3/U-8 confirmation (`0.93`). Script now includes WBS/PV references inside completion criteria when checking cycles; result is 0 cycles (0 including completion criteria). |
| V2-E-02 (Blocking, J7) | Applied | `wbs.md` WBS-J1.1, J1.2, J1.4, J3.1–J3.3, J3.5, 6.15; `roadmap.md` Section 2.8, Section 3.1 diagram, Section 4 P-6, Section 11 | Aligned J-1 and J-3 with ADR-025 Revision 4. If no QUIC deployment exists, closes as excluded without `PV-29` and does not block archival. Conditional predecessors (`WBS-3.12`, `WBS-J3.2`) are listed in completion criteria rather than the predecessor column. |
| V2-E-03 (J2) | Partially Applied | `roadmap.md` Section 5.1 (ownership table), Section 11; `risks.md` RISK-01 | Documented factually that `thread_system` provides only the thread container and blocking work pool while this module builds the rest. Included that table in D9 decision material (`WBS-0.1`). ADR-009 and `scope.md` D9 wording handed off. |
| V2-E-04 | Partially Applied | New `wbs.md` WBS-0.98, WBS-0.32; `risks.md` RISK-01 | Added a task to close `ASM-17` against source and set it as a predecessor to D9 confirmation (`0.91`). Included default-argument `thread_context()` paths in `WBS-0.32`. Mismatch between "(c)" and the false-outcome path inside ADR-009 handed off. |
| V2-E-05 | Applied | `wbs.md` WBS-0.2 (Round 1 only), 0.93, predecessors of 2.3, 2.5, 2.6, 5.7, 5.10, 0.8; `roadmap.md` Section 5.2, Section 5.3 intro | Made tasks receiving U-n and open-question decisions predecessors to the implementation tasks that consume their outputs. |
| V2-E-06 | Applied | `wbs.md` WBS-0.19→5.16, 0.21→0.8/1.10, 0.3→1.14/0.8, 0.76→0.12/1.4, 0.20→2.2, 0.66→0.20, etc.; `roadmap.md` Section 2.6 P-5, Section 4 P-5; `build_trace.py` Section 6.1 "no successor" | If `REQ-SEC-04` provisional values remain (without per-row user confirmation), the initial release does not ship. Wired limit, `H`, `K_max`, default thread count confirmation, and Windows tool checks as predecessors to implementation tasks. Enumerated all tasks with no successors via script; remaining 10 are conclusions, conditionals, decision-point groups, and `WBS-0.16` (intentional, rationale in completion criteria). |
| V2-E-07 | Applied | `wbs.md` WBS-6.1 predecessors (5.17, 5.18, 5.23, 5.24), 6.5/6.9/6.11 predecessors (5.18); `roadmap.md` Section 2.7 | Made the new port a predecessor to consumer migration. Accepted Migration Plan R-19. |
| V2-E-08 | Partially Applied | `roadmap.md` Section 6.2 (fallbacks, "sum of reopened WBS effort" column) | Attached the fallback paths documented in design docs to `PV-01`, `02`, `03`, `13`, and added the sum of reopened WBS effort to all PVs. `PV-06` fallback is absent from design docs, so pending (handed off). |
| V2-E-09 | Applied | New `wbs.md` WBS-1.21 (instrumentation & trace hooks), 4.15 (logger / IMonitor adapter), 6.17 (legacy repo build maintenance), 0.95 (test peer decision); ADR-010 in WBS-1.6 | Added four missing implementation tasks. Test peer decision is a predecessor to `WBS-1.5`. |
| V2-E-10 | Applied | New `wbs.md` WBS-0.97 (baseline), 5.23 (comparison); tolerance question in WBS-0.3; `risks.md` RISK-77; `roadmap.md` Section 5.3 | Added legacy module performance baseline and initial-release comparison as a predecessor to `WBS-6.1`. |
| V2-E-11 | Applied | New `wbs.md` WBS-0.96 (re-estimation); `roadmap.md` Section 9 E8, Section 10 (integer rounding, "excluded effort"), Section 4 P-2 | Placed post-prototype re-estimation at P-2; if upper bound grows, re-ask D2 and D4. Listed eight excluded effort items. |
| V2-E-12 | Applied | `risks.md` Section 1.5 RISK-71–77; new `wbs.md` WBS-1.22, 5.24 | Added risks for design-review independence (J11), `thread_system` baseline drift and `PV-09` re-check, baseline commit staleness, consumer owner scheduling, staffing, end of coexistence, and performance regression. |
| V2-E-13 | Applied | `risks.md` Section 0 (owner rules, no-signal label), "Owner (Role)" column on all rows, RISK-18, 19, 59, 21, 25, 57, Section 2; `wbs.md` WBS-0.3 | Linked RISK-18 and 59 to phase-gate tasks (traceability re-runs) and RISK-19 to `WBS-0.96`. Added RISK-03 to `WBS-0.3` questions. Labeled risks without signals "Accepted, no signal". Owner column was assigned mechanically by mitigation-task phase (judgment). |
| V2-E-14 | Applied (Received) | `wbs.md` WBS-4.13 | Accepted Migration Plan revision W-05 (distinguishing search rows from review, test, and owner-response rows). The Section 6.3 table itself belongs to the Migration Plan. |
| V2-E-15 | Applied | New `wbs.md` WBS-6.16; `roadmap.md` Section 4 P-6; `risks.md` RISK-76 | Added re-evaluation trigger for deferral; on second deferral, ask the user. Aligned with Migration Plan W-24. |
| V2-E-16 | Handed Off | `roadmap.md` Section 12 Item 17 | D2/D5 decision material belongs to `scope.md` (main session). Source table is `migration.md` Section 13.2. |
| V2-E-17 | Partially Applied | `wbs.md` WBS-0.10 (TSan instrumented dependency build), 0.11 (owner cost cap), 0.48 (cross-check by non-author reviewer), 0.86, 1.22 | Fixed `ASM-71`, `ASM-70`, `PV-32`, `ASM-01`. The live deadlock reproduction experiment for in-callback `stop` under `ASM-13` belongs to Test Plan Section 8, so handed off. |
| V2-E-18 | Applied | `wbs.md` WBS-6.2 (per commit, W-13), 5.6 & 5.9 (review checklist, non-author reviewer), 0.21–0.23 (measured values & rationale), 1.20/2.9/3.12/4.12/5.16 (defects and re-evaluation on failure), 0.88 (consumer CI owner and time) | Added decidable verdict criteria to previously undecidable completion criteria. |
| V2-E-19 | Applied | `roadmap.md` Section 8; `risks.md` RISK-20 | Corrected to 31 ADRs. |
| V2-E-20 | Applied | `roadmap.md` Section 1, Section 8.6; `wbs.md` WBS-J1.2, J2.3, J3.3, J4.2 | Decision outcomes are recorded in a new ADR without modifying ADR-025 (ADR-025 Clause 3 Revision 4). |
| V2-E-21 | Applied | `roadmap.md` Section 2.8; `wbs.md` WBS-J1.1, J1.2 | J-1 trigger points to ADR-025 (two stages). |
| V2-E-22 | Applied | `roadmap.md` Section 10 | Recounted to "19 of 22 items in Phase 1". |
| V2-E-23 | Partially Applied | `roadmap.md` Section 0 | Distinguished U-n from U n and K-nn. Conventions Section 2 and README namespace table handed off. |
| V2-E-24 | Applied | `wbs.md` WBS-6.4–6.11 effort rationale; `risks.md` RISK-04, RISK-06 | Marked parallel-maintenance effort as "judgment" (outside E5), 100 MiB as provisional (confirmed by `TST-PERF-07`), and "if possible" as "if `WBS-0.76` judges it feasible". |
| V2-E-25 | Applied | `roadmap.md` Section 2.6; `wbs.md` WBS-5.14, 5.16 | Listed `TST-PERF-06` separately as "record exists". |
| V2-E-26 | Handed Off | `roadmap.md` Section 12 Item 17 | Top-level README belongs to the main session. |
| V2-B-06 (J7) | Applied | `roadmap.md` Section 2.8; `wbs.md` WBS-J1.1, J1.2, J1.4 | Pointed triggers and default conclusions to ADR-025 Clause 2 (Revision 4) instead of duplicating rewritten text. Included `PV-32` server-side MUST count as input to J-1 Stage 2. |
| V2-B-07 (J7) | Applied | `roadmap.md` Section 2.8; `wbs.md` WBS-J3.3 | Documented default conclusion verbatim per ADR-025 wording. |
| V2-B-09 | Applied | `wbs.md` WBS-0.14; `risks.md` RISK-18; `roadmap.md` Section 12 Item 6 | Narrowed remaining "four" to the single table in `api-compatibility.md` Section 3.1. |
| V2-B-10 | Applied | `roadmap.md` Section 12 Item 10, P-4 scope; `wbs.md` WBS-4.12 | Updated API PVs to `PV-40`–`PV-52`. Compatibility unit range in the Test Plan handed off. |
| V2-B-16 | Applied | `wbs.md` WBS-4.2 | Added `TST-LIFE-11` and `TST-LIFE-12` to pass criteria. |
| V2-C-01 | Applied (Script) | `build_trace.py` Section 4.2 matrix cross-check and warning | Warns on enabled tests that do not run. 0 warnings in this run after Test Plan revision. |
| V2-C-02 | Applied (Script), Handed Off | `build_trace.py` `load_design_trace`; `roadmap.md` Section 12 Item 12 | Searches the entire row for "out of scope". `REQ-MIG-08` and `09` appear as decision blanks. Decision placement or Conventions Section 7 exception belongs to main session & Design. |
| V2-C-03 (J10) | Applied | `build_trace.py` decision types, strict blanks, Section 1 table "Decision Type" column, Section 2.1 | Separately counts satisfied, deferred, assigned, range-row/tension/hand-off-only, out-of-scope-only, and blanks. Strict blanks = 8. Reported worsened metrics as-is. |
| V2-C-04 | Applied, Partially Rejected | `build_trace.py` test types (enabled, check-only, deferred-only) | Split header counts by type. "`TST-HLD-02`–`07` are absent from WBS" was wrong: they were already present in the Related Identifiers of `WBS-J1.3` (HLD-02/03), `J2.4` (04/05), `J3.4` (06), and `J4.3` (07) prior to disposition (verified against pre-disposition copy). |
| V2-D-02 (J1) | Partially Applied | `risks.md` RISK-63, RISK-02, Section 0; `wbs.md` WBS-0.1 (question material), 0.92 | Documented that D11 is a recommendation and acceptance holds only upon confirmation (`WBS-0.92`). AR number and TH-53 control column handed off. |
| V2-D-13 (J1) | Partially Applied | `risks.md` RISK-28, RISK-30, RISK-69; `wbs.md` WBS-0.1, 0.92 | Updated D10-dependent acceptances to "acceptance candidate; acceptance holds only upon user confirmation". AR-02/04 owner handed off. |
| V2-D-18 | Handed Off | - | Elevating reproducible builds, G-8 manual review, and MSVC hardening flags to ARs belongs to the Security Plan. WBS tasks (0.67, 5.6, 5.12, 0.76) already exist. |
| V2-A-02 | Partially Applied, Pending | `risks.md` RISK-78 | Registered the two conditions for Windows trust anchors as a risk and linked to `PV-26` and `WBS-2.4`. Design decision awaits TLS Design revision. |
| Ruling J10 | Applied | `build_trace.py` overall, `wbs.md` Section 0 | Separately counts deferred and out-of-scope; warns on non-running tests; checks cycles via dependencies inside completion criteria. Forward task references are written as "(subsequent WBS-x)" to exclude them from cycles. |
| Ruling J11 | Applied | `roadmap.md` Section 8 (d); `wbs.md` WBS-0.4, 0.48, 5.6, 5.9; `risks.md` RISK-71 | Adoption requires review by a reviewer other than the designer and passing linked PVs. |
| (Design Rev 11) `PV-52`, `ASM-35` | Applied | New `wbs.md` WBS-0.100, WBS-0.8 predecessor; `roadmap.md` P-4 scope, Section 6.1 Row 5 | Attached a task to the new pre-verification (Migration Plan W-25). |
| (Security Plan Rev) SC-85–SC-89 | Applied, Pending | `wbs.md` WBS-5.4 (SC-85), 1.1 (SC-86, 87), 1.12 (SC-88), 3.5 (SC-89) | Reached 0 task blanks. Tests for SC-89 belong to Test Plan (pending). |
| (Migration Plan) R-19 | Applied | `wbs.md` WBS-4.13, 6.2, 6.15, predecessors of 6.5/6.9/6.11, Section 7.1 W-22–W-25 | Integrated updated W-05, W-13, W-18 conditions and new W items. |

## 2. Hand-offs

| Recipient | Content | Finding |
|-----------|---------|---------|
| Main Session | `scope.md` D9 wording (J2), D2/D5 decision material table, top-level README & namespace table, decision slot for `REQ-MIG-08`/`09` or Conventions Section 7 exception | V2-E-03, E-16, E-23, E-26, C-02 |
| Design (ADR-009) | Ownership description per J2, mismatch between "(c)" and path when `ASM-17` is false | V2-E-03, E-04 |
| Design | Fallback path on `PV-06` failure, "four" in `api-compatibility.md` Section 3.1 | V2-E-08, B-09 |
| Test Plan | SC-89 test, `ASM-13` in-callback `stop` deadlock X-experiment, Section 11.2 "compatibility" unit PV range (`PV-51`, `PV-52`) | V2-E-17, B-10 |
| Migration Plan | Whether to add the predecessors added to `WBS-6.1` (5.17, 5.23) to Section 4.1 start conditions | V2-E-07 |
| Security Plan & Threat Model | TH-53 AR number and control column, AR-02/04 owner, ARs for the three R10 items | V2-D-02, D-13, D-18 |
| Requirements | `REQ-OBS-10` referenced by ADR was missing from index (warning disappeared in this run) | - |

## 3. Pending

- Fallback wording in `roadmap.md` Section 6.2: design is currently under revision; will copy over once updated.
- Mitigation for RISK-78: awaiting TLS Design revision (V2-A-02 disposition).
- 1 test blank for SC-89: awaiting Test Plan revision.

## 4. Traceability Summary After Disposition (`python3 -I tools/build_trace.py`)

```
211 Mandatory requirements: 2 decision blanks (8 strict), 0 test blanks, 0 task blanks
  Decisions: 137 satisfied, 36 deferred, 30 assigned, 6 range-row/tension/hand-off-only, 0 out-of-scope-only, 2 blanks
  Tests: 169 enabled, 4 check-only, 38 deferred-only, 0 deferred+check-only, 0 blanks / 0 reqs with all enabled tests not running, 0 enabled tests not running
89 controls: 0 requirement blanks, 1 test blank, 0 task blanks
45 pre-verifications: 0 task blanks, 0 mismatches / 79 assumptions: 0 verification-task blanks
215 tasks, effort 193.2–479.7 person-weeks (166.8–406.7 excluding post-decision-point), 80 without rationale, 0 cycles (0 including completion criteria), 10 no-successor, 0 warnings
```

## 5. Addendum (Items Received During Processing)

| Source | Disposition | Location Modified | One-Line Summary |
|--------|-------------|-------------------|------------------|
| Ruling J12 (Procedural requirements) | Applied | `build_trace.py` `load_procedural`, decision type "procedural requirement" | Reads the `Type: procedural requirement` attribute line in requirements docs, counts them separately, and excludes them from loose/strict blanks. 4 among Mandatory. |
| Script unpack error report | Verified | `build_trace.py` | The line-535 error occurred when running an intermediate revision (`load_adrs` return tuple 4→5) mid-edit. Current revision runs cleanly even after design table updates. This edit was tested on a workspace copy first and swapped in atomically. |
| Requirements Rev 10 (`REQ-SEC-12`) | Applied | `wbs.md` WBS-1.7, 1.9, 1.15 (impl), 4.5 (check job) | 0 and negative values are construction errors on every config path (ADR-007 Clause 8, ADR-006 Clause 7-1, ADR-023 Clause 2). |
| `ASM-85`, IPv6 default prefix | Applied | `wbs.md` WBS-0.18 (predecessor 0.99), 0.99, 1.15 | `WBS-0.18` sets the per-remote-address limit default and IPv6 prefix (TLS Design disposition V2-D-05). |
| `REQ-TST-09` Mandatory | Applied | `wbs.md` WBS-1.1, 5.4 (SC-85) | Test hooks in test builds only; no symbols in artifacts. |
| Core Architecture hand-off | Applied | `wbs.md` WBS-0.98 (expanded research supplement), 1.11 (reap cumulative counter, F1/F3 diagnostic wording), 1.21 (`REQ-OBS-10` resolution elapsed instrumentation), new WBS-1.23; `risks.md` RISK-03 | The two candidate mechanisms (dedicated resolver pool, per-host concurrent resolution cap) are evaluated via Phase 1 measurements rather than pre-verifications (judgment: do not alter public API). |
| TLS Design hand-off (ADR-022 Clause 5-1) | Applied | `wbs.md` WBS-2.5 | Path omitting ticket issuance on server ticket key RNG failure. |
| TLS Design hand-off (Roadmap Section 2.8 wording) | Applied | `roadmap.md` Section 2.8 | J-1 trigger is "once `PV-42` results arrive", J-3 is "`ASM-30` check (always performed)". Clarified that ADR-025's "first stage" is not Roadmap Phase 1. |
| API Design hand-off (V2-B-09 closed) | Applied | `wbs.md` WBS-0.14, `risks.md` RISK-18, `roadmap.md` Section 12 Item 6 | Read source (`arch-api.md` lines 26, 57) and closed. RISK-18 retains only remaining duplications (reclamation mechanism, error categories). |
| API Design hand-off (reconnection source) | Applied | New `wbs.md` WBS-0.101 | Research supplement elevating the `messaging_system` reconnection path to an R4 claim. Predecessor to `WBS-0.8`. |
| Security Plan R-22 | Applied | New `wbs.md` WBS-5.25, `WBS-5.16` predecessor | Cost measurement for enabling checks omitted in release builds. Result either closes UT-09 or moves it to accepted risk. |
| Security Plan R-23 (U-12, U-13) | Applied | `roadmap.md` Section 5.2, `wbs.md` WBS-0.92 | Ask D11 and D10 confirmation questions using U-12 and U-13 wording. Confirmation is a validity condition for AR-02, AR-04, and AR-10. |
| Source check of new controls SC-85–89 | Applied | `wbs.md` WBS-5.4, 1.1, 1.12, 3.5 | Cross-checked control text (Security Plan lines 136–140) against completion criteria of linked tasks. Test Plan attached SC-89's test. |
| `PV-52`, `ASM-35`, W-25 | Applied | `wbs.md` WBS-0.100, Section 7.1 | The same task verifies both the PV and the assumption. |

Summary after Addendum:

```
211 Mandatory requirements: 0 decision blanks (3 strict), 0 test blanks, 0 task blanks
  Decisions: 139 satisfied, 4 procedural requirements, 36 deferred, 29 assigned, 3 range-row/tension/hand-off-only, 0 out-of-scope-only, 0 blanks
  Tests: 169 enabled, 4 check-only, 38 deferred-only, 0 deferred+check-only, 0 blanks / 0 reqs with all enabled tests not running, 0 enabled tests not running
89 controls: 0 requirement blanks, 0 test blanks, 0 task blanks
45 pre-verifications: 0 task blanks, 0 mismatches / 79 assumptions: 0 verification-task blanks
218 tasks, effort 194.1–482.5 person-weeks (167.7–409.5 excluding post-decision-point), 81 without rationale, 0 cycles (0 including completion criteria), 10 no-successor, 0 warnings
```

The Section 4 summary and the `REQ-MIG-08`/`09`, SC-89 test, and `REQ-OBS-10` items from Section 2 hand-offs were closed by this addendum. The SC-89 item in Section 3 Pending was also closed.

## 6. Addendum 2

| Source | Disposition | Location Modified | One-Line Summary |
|--------|-------------|-------------------|------------------|
| "J12 is missing from the script" | Verified (Already Applied) | `build_trace.py` `load_procedural` (around line 231), `DKINDS` | Added in the first addendum. Four of the seven marked items are Mandatory (`REQ-MIG-08`, `09`, `12`, `17`), counted as "procedural requirement" and excluded from blanks and strict blanks. `13`, `15`, and `16` are non-Mandatory so absent from the summary line. Test and task column checks still apply. |
| U-14 (fork, AR-12) | Applied | `wbs.md` WBS-0.93, `roadmap.md` Section 5.2, P-3 | Linked to confirmation task `WBS-0.93`. |
| Migration Plan Rev 8 (nine start conditions) | Applied | `wbs.md` WBS-6.1, `roadmap.md` Section 2.7 | Condition 7 (re-extraction), 8 (vcpkg consumers only, new port), 9 (performance comparison table or user "start" decision). |
| `WBS-5.24` build matrix | Applied | `wbs.md` WBS-5.24 | Reviewer is right: Section 4.1 Condition 7 source text requires regenerating the build matrix. Added `WBS-5.17` as a predecessor. |
| Threat Model AR-18 | Rejected (Not accepted into Risk Register), Partially Applied | `risks.md` Section 0, `wbs.md` WBS-5.6 | Security accepted risks are owned by the Threat Model; since it does not impact schedule or effort, did not accept it as a RISK (judgment). Recorded AR-18 and its closing condition in `WBS-5.6` completion criteria. |
| `PV-06` fallback (Pending resolved) | Applied | `roadmap.md` Section 6.2 `PV-06` row, Section 13 | Copied the per-check fallbacks from Core Architecture (ADR-011 pre-verification clause, `runtime-architecture.md` Section 13). |
| RISK-78 (Pending resolved) | Applied | `risks.md` RISK-78 | Updated mitigation to AR-17 and ADR-022 Clause 4 (exception record, public documentation). |
| Hand-off cleanup | Applied | `roadmap.md` Section 12 Items 15–17 | Marked Scope D9 wording, ADR-009 J2 description, Section 4.1 conditions, and archival condition consolidation as resolved. Only README, namespace table, and D2/D5 material remain with the main session. |

Summary after Addendum 2:

```
211 Mandatory requirements: 0 decision blanks (1 strict), 0 test blanks, 0 task blanks
  Decisions: 141 satisfied, 4 procedural requirements, 36 deferred, 29 assigned, 1 range-row/tension/hand-off-only, 0 out-of-scope-only, 0 blanks
  Tests: 169 enabled, 4 check-only, 38 deferred-only, 0 deferred+check-only, 0 blanks / 0 reqs with all enabled tests not running, 0 enabled tests not running
89 controls: 0 requirement blanks, 0 test blanks, 0 task blanks
45 pre-verifications: 0 task blanks, 0 mismatches / 79 assumptions: 0 verification-task blanks
218 tasks, effort 194.1–482.5 person-weeks (167.7–409.5 excluding post-decision-point), 81 without rationale, 0 cycles (0 including completion criteria), 10 no-successor, 0 warnings
```

Both pending items in Section 3 are now cleared. Remaining Section 2 hand-offs are to the main session (README, namespace table, D2/D5 material) and Test Plan (`ASM-13` X-experiment, compatibility unit PV range). Main session handles forwarding to the remaining owners.

## 7. Addendum 3 (Test Plan Disposition Record Section 4, `test-plan.md` R-30)

| Incoming Item | Disposition | Location Modified | One-Line Summary |
|---------------|-------------|-------------------|------------------|
| Linking `TST-HLD-02`–`07`, `TST-LIFE-11`/`12` in `WBS-4.2`, `TST-PERF-06` in P-5 | Already Applied | `wbs.md` WBS-J1.3/J2.4/J3.4/J4.3, 4.2, 5.14/5.16, `roadmap.md` Section 2.6 | Passed through. |
| `TST-BLD-01` test target scope | Applied | `wbs.md` WBS-0.95 | Added deciding whether to inspect test targets under either option and notifying Test Plan to completion criteria. |
| X-7 | Applied | `wbs.md` WBS-0.86, `roadmap.md` Section 12 Item 14 | Judges `ASM-13`'s in-callback `stop` deadlock via live execution. Hand-off 14 closed. |
| R-30 (1) Autobahn classification | Already Applied | `wbs.md` WBS-0.80 | Already records elevation to an R9 claim. |
| R-30 (2)(3)(5) | Applied | New `wbs.md` WBS-0.102 (predecessors: 1.1, 1.11, 2.6) | Elevate death-test Windows `abort` / TSan child, `O-kl` build, and writable data-segment inspection tool to R9 claims. |
| R-30 (4) | Applied | New `wbs.md` WBS-0.103 (predecessors: 2.3, 5.16) | OCSP staple server and renegotiation/compression/weak-key peers. Placed before initial release since it governs SC-38 mutation verdicts. |
| New items and K-22 | Applied | `wbs.md` 3.7 (`UNIT-25`), 3.5 (`UNIT-26`), 4.3 (`SIM-39`, `INT-43`), 1.10 (`INT-40`), 1.9 (`INT-41`), 2.2 (`INT-42`), 1.13 (`INT-44`), 1.21 (`INT-45`), 2.6 (`SEC-11`, K-22), 1.17 (`SEC-11`-related), 5.4 (`BLD-18`), 0.11 (`CHK-10`) | Attached to tasks linked to the target requirements/controls. Increased effort by E3 (0.2–0.5 per item). |

Summary after Addendum 3:

```
211 Mandatory requirements: 0 decision blanks (1 strict), 0 test blanks, 0 task blanks
  Decisions: 141 satisfied, 4 procedural requirements, 36 deferred, 29 assigned, 1 range-row/tension/hand-off-only, 0 out-of-scope-only, 0 blanks
  Tests: 169 enabled, 4 check-only, 38 deferred-only, 0 deferred+check-only, 0 blanks / 0 reqs with all enabled tests not running, 0 enabled tests not running
89 controls: 0 requirement blanks, 0 test blanks, 0 task blanks
45 pre-verifications: 0 task blanks, 0 mismatches / 79 assumptions: 0 verification-task blanks
220 tasks, effort 197.3–490.6 person-weeks (170.9–417.6 excluding post-decision-point), 81 without rationale, 0 cycles (0 including completion criteria), 10 no-successor, 0 warnings
```

The Test Plan share of hand-offs (`ASM-13` X-experiment) is closed. The compatibility unit PV range was updated to `PV-40`–`PV-52` in the Test Plan revision (Migration Plan Section 4.1 Condition 2 cites the same range).

## 8. Re-verification (`v2-recheck-de.md`) Findings

| Finding | Disposition | Location Modified | One-Line Summary |
|---------|-------------|-------------------|------------------|
| "`ASM-17` false → (c)" on `PV-09` row | Applied | `roadmap.md` Section 6.2 | Updated per ADR-009 Revision 5 (line 350) to Option (e) (entire execution context on `std::thread`, U3 request). |
| Effort sums for `PV-03`, `PV-13` in Section 6.2 | Applied | `roadmap.md` Section 6.2 | Reviewer is right: WBS effort increased after computing the sums without re-summing. Recomputed all rows with current effort and updated 15 rows. |
| "22 rows" in `WBS-4.13` | Applied | `wbs.md` WBS-4.13 | Migration Plan has 23 rows. Reworded without hardcoding the row count. |
| "UT-01–07, AR-01–09" in `WBS-5.9` | Applied | `wbs.md` WBS-5.9 | Changed to "all rows in Threat Model Sections 5.1 and 5.2". |

Summary line after re-verification: 139 satisfied, 4 procedural requirements, 38 deferred (two moved from satisfied to deferred due to revisions in other documents); all other figures match Section 7.

## Low-Confidence Items

- Task assignment for new test items followed the tasks linked to their target requirements/controls. `TST-SIM-39` (compatibility observer) and `TST-CHK-10` (CI matrix cross-check) did not map uniquely to a single task, so placed in the closest tasks `WBS-4.3` and `WBS-0.11` (judgment).
- The "Owner (Role)" column in `risks.md` was assigned mechanically from the mitigation-task phase; it may differ from actual ownership.
- Did not inspect each source row individually to confirm whether the 1 remaining strict blank ("range-row/tension/hand-off-only": `REQ-MIG-01`) truly lacks a decision; relied solely on the script's classification.
- Cycle checking relies on "(subsequent …)" annotations in completion criteria. Leaving a forward reference unmarked creates a false cycle, while erroneously putting a backward reference inside "(subsequent …)" hides a real cycle.
- The partial rejection of V2-C-04 rests on comparison against a pre-disposition copy (workspace backup), assuming the revision reviewed was identical to that copy.

## Revision History

| Date | Summary |
|------|---------|
| 2026-12-06 | Initial write |
| 2026-12-06 | Section 8 four re-verification findings |
| 2026-12-06 | Section 7 Addendum 3 (Test Plan hand-offs and R-30) |
| 2026-12-06 | Section 6 Addendum 2 (U-14, nine start conditions, build matrix, AR-18, pending cleared) |
| 2026-12-06 | Section 5 Addendum (Ruling J12, hand-offs from Requirements, Design, and Security Plan processing) |
