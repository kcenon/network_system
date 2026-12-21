---
doc_id: "NET-GUID-069"
doc_title: "Round 2 Cross-Verification Disposition Record: plan-mig (`plan/execution/migration.md`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Round 2 Cross-Verification Disposition Record: plan-mig (`plan/execution/migration.md`)

Date: 2026-12-06. Disposition rules follow `rulings.md` Section 1. These dispositions are recorded in Revision 3 of `migration.md`.

Scope covers findings across the five reports referencing `migration.md` as a location or recommendation, plus shares assigned to the Migration Plan by rulings (J1, J6, J7, J8). Total: 18 items. Rejections: 0.

| Finding | Severity | Disposition | Location Modified | One-Line Summary | Hand-off |
|---------|----------|-------------|-------------------|------------------|----------|
| V2-B-04 (J6) | Major | Applied | `migration.md` Section 6.2 C-06 | Updated category names to `network.runtime`, `network.tls`, `network.http1`, `network.websocket` (provisional names) and `error_kind` comparison. Reviewer is correct (`kcenon.network` does not exist in ADR-048 Clause 1). | Requirements Appendix B C-06 (R-16) |
| V2-B-10 | Minor | Applied | Section 4.1.2 | Updated compatibility layer unit PV range to `PV-40`–`PV-51`. | - |
| V2-B-14 | Minor | Handed Off | Section 6.4 B-10 row (note only) | Source table placement issue. B-10 was already reverted via R-15 in Revision 2, and the B-9 "merged" row belongs to the `api-compatibility.md` owner. | `api-compatibility.md` Section 11 (R-15, B-9) |
| V2-B-15 | Minor | Applied | Section 6.1; Section 6.2 C-19, C-32, counts; Section 6.3 C-19 row; Section 6.4 C-19 row | Removed the fifth classification "Log". Appended "(visible only in logs)" to the four classifications. C-19 became "Undetectable", making 21 rows. | `api-compatibility.md` & Appendix B C-19 (R-17) |
| V2-B-16 | Minor | Applied | Section 6.2 C-08 | Updated test column to `TST-LIFE-10` (F1) and `TST-LIFE-12` (F3). | Test Plan Section 9.2 C-08 (R-18). WBS-4.2 pass criteria belong to WBS. |
| V2-B-06 | Major | Partially Applied | Section 5.3.4 | Documented J-1 in two stages per ADR-025 Revision 4 (always open after `PV-42` and close immediately as excluded if unused; if used, decide after first stage and `PV-32`). Did not modify Roadmap/WBS triggers. | Roadmap & WBS (per ADR-025) |
| V2-B-07 | Major | Partially Applied | Section 5.3.3 | Aligned J-3 default conclusion with ADR-025 wording (exclude if no deployment; if present, (b) on `PV-29` pass, defer on failure). | Roadmap & WBS |
| V2-E-02 (J7) | Blocking | Applied | Sections 5.3.3–5, 5.1, 16 W-18 | If no deployment exists, closes as excluded without `PV-29` and does not block archival. Updated W-18 dependencies to W-19, W-20, and Section 5.3. Re-aligned after ADR-025 Revision 4 (migration Revision 4: two-stage J-1, always check J-3, outcome in new ADR, Section 11.2 Condition 2). | ADR-025 J-3 clarification (R-21), `WBS-6.15` & `WBS-J3.3` dependencies (R-19) |
| V2-E-21 | Minor | Applied | Section 5.3.4 | Aligned J-1 trigger with ADR-025. | - |
| V2-E-07 | Major | Applied | Section 4.1.8 | Consumers pulling via vcpkg (turns 2, 6, separate) start Phase 1 after the new port (W-08). | `WBS-5.18` as predecessor to 6.5, 6.9, 6.11 (R-19) |
| V2-E-09 | Major | Partially Applied | Section 16 W-22 | Added task to maintain legacy repository builds. ADR-012 instrumentation tasks and test peer decisions are outside this document's scope. | WBS (R-19) |
| V2-E-12 | Major | Partially Applied | Section 4.1.7, Section 4.3 Phase 1, Section 6.3 intro, Section 16 W-23 | Item 3 (baseline commit staleness): added condition and task to regenerate corpus, inventory table, and build matrix immediately before Phase 6. Items 1, 2, 4, 5, 6 belong to the Risk Register. | Risk Register, WBS (R-19) |
| V2-E-14 | Major | Applied | Section 6.3 (verdict method table/column, mandatory evidence, B-11 test), Section 4.3 Phase 1 pass criteria, Section 16 W-05 | Distinguished search, review, test, and owner-response per row. Required evidence even for "N/A"; rows without evidence count as "Unverified". Only B-11 placed in Phase 3 testing. C-26 and C-30 concern peer system info, so assigned to owner-response rather than test (judgment). | `WBS-4.13` completion criteria and estimation (R-19) |
| V2-E-15 | Major | Applied | Section 10.1, Section 11.2 (consolidated into Conditions 1–5), Section 11.3 (new), Section 16 W-24 | Unified end-of-life and archival conditions into one list. Re-evaluate at the end of the notice period and each minor release thereafter. If blocked a second time, ask the user to choose among (a) retain, (b) exclude path, or (c) accept pinned copy and archive. | Roadmap decision points (R-19) |
| V2-E-18 | Major | Partially Applied | Section 10.2 monitoring, Section 16 W-13 & W-01, Section 4.3 Phase 4 note | Defined `WBS-6.2` cadence as "per commit on the legacy default branch" (did not invent hour counts). Required W-01 to record the owner of Phase 4 consumer CI changes. Other rows (5.6, 5.9, etc.) are outside this document's scope. | WBS (R-19) |
| V2-D-02 (J1) | Major | Partially Applied | Section 9 intro, Section 9.4 F3 (1)(4) & F1 (1), Section 15 D11 row | Marked D11 as a recommendation. Added wording to the user decision question noting that a remote peer can trigger termination. Added recording method in F3 when the user confirms the recommendation. AR number, SC-58 control column, deferred-destruction alternative, and F1 entry counter belong to the Security Plan and ADR-041. | Threat Model & Security Plan (R-20), ADR-041 (deferred-destruction alternative, F1 counter) |
| V2-D-13 (J1) | Major | Applied | Section 8.1 (intro, "Related Risks" column), Section 8.2, Section 8.3.4, Section 8.5 title, Section 15 intro, Section 18 | Marked D10 as a recommendation (awaiting user confirmation). Documented that AR-02 and AR-04 acceptance holds only upon confirmation. | Threat Model AR-02/04 owner (R-20) |
| V2-A-01 (J8) | Major | Pending | Section 6.2 C-04 note, Section 9.2 note, Section 18 | API Design's disposition (ADR-042, `ASM-24`, `PV-43`) is not yet available. Recorded only as notes for now. The reviewer's source quote is not an R4 claim, so it was not used as a consumer fact (per conventions). Once API Design's disposition arrives, will rewrite the C-04 row, Section 2.1 `messaging_system` row, and Section 9.2. | API Design (R-22) |

Notes (findings touching this document with no edits required):
- V2-E-16 (D2/D5 decision material): belongs to `scope.md`. The "items absent in the initial release and their consumers" table already exists in `migration.md` Section 13.2, so the decision material can simply point to it.
- V2-E-24 (judgment label on parallel-maintenance effort): belongs to `wbs.md`.
- V2-E-26 (document map and canonical source rules): belongs to the main session. This document agrees that `migration.md` Section 4 is the canonical source for Phase 6 criteria.

## Hand-offs Summary

| Recipient | Content | `migration.md` Section 17 |
|-----------|---------|---------------------------|
| Requirements (Appendix B) | C-06 category names, C-19 classification, B-10 | R-16, R-17, R-15 |
| API Design | C-19 classification, B-9 merged row, B-10 table placement, reconnection handling (J8) | R-15, R-17, R-22 |
| Test Plan | C-08 F3 test `TST-LIFE-12` | R-18 |
| WBS & Roadmap | W-22–W-24; W-01, W-05, W-13, W-18 conditions; `WBS-5.18` predecessor; W-23 → `WBS-6.1` predecessor; Section 11.3 re-evaluation point; J-1/J-3 triggers and default conclusions | R-19 |
| Security Plan & Threat Model | `TH-53` accepted risk number and owner, AR-02/04 owner | R-20 |
| ADR-025 | Explicit "if no deployment, exclude without `PV-29`" in J-3 | R-21 |
| ADR-041 | Evaluation of deferred-destruction alternative, F1 entry counter (V2-D-02 Recommendation 4) | (Absent from Section 17; handled by V2-D-02 owner) |
