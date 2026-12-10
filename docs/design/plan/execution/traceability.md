# Traceability Matrix

> Generated automatically by `tools/build_trace.py`. Do not edit by hand. Re-run whenever input documents change.
> Run: `python3 -I tools/build_trace.py` from the repository root.
> Convention §7: every mandatory requirement must have at least one decision, test, and task. Empty cells indicate gaps.

## 0. Inputs and Mapping Rules

| Input | Status |
|-------|--------|
| `docs/design/plan/requirements/index.md` | 656 lines, sha256 eb2437702833 |
| `docs/design/plan/architecture/runtime-architecture.md` | 674 lines, sha256 0ff4363fc57b |
| `docs/design/plan/architecture/tls-and-protocols.md` | 974 lines, sha256 325beaef81e6 |
| `docs/design/plan/architecture/api-compatibility.md` | 763 lines, sha256 dd6cc8b79f9c |
| `docs/design/plan/test/test-items.md` | 328 lines, sha256 d9adcd80908b |
| `docs/design/plan/test/test-plan.md` | 1017 lines, sha256 2cca8b1e58f7 |
| `docs/design/plan/security/security-plan.md` | 743 lines, sha256 34122865669c |
| `docs/design/plan/execution/wbs.md` | 385 lines, sha256 b2db9396d04a |
| `docs/design/plan/execution/risks.md` | 138 lines, sha256 768e2ead8d09 |
| `docs/design/plan/execution/roadmap.md` | 404 lines, sha256 8443dec597cf |
| `docs/design/plan/architecture/adr/` | 32 ADR files |
| `docs/design/plan/issues/` | 220 issues (1:1 with WBS) |

Mapping rules (matching the script header):

- Decision cell tags: `(Sat)` judgment starts with "Satisfied" in an ADR "Satisfied Requirements and Remaining Tensions" table. `(Asgn)` ADR assigned in a single-requirement row of a design doc trace section (runtime-architecture.md §11, tls-and-protocols.md §13, api-compatibility.md §20). `(Rng)` ADR assigned in a range row grouping multiple requirements in the same sections. `(Tens)` judgment is Tension/Deferred/Partial in an ADR table. `(N/A)` judgment is "N/A" in an ADR table. `(Out of Scope)` design row containing "Out of Scope" in any cell. Assignments specifying only a section without an ADR are shown as "doc §n.n".
- Decision kind (Decisions J10, J12): precedence order is Satisfied > Process Requirement ("- Kind: Process Requirement" in requirement doc) > Deferred > Assigned > Range/Tension/N/A Only > Out of Scope Only > Empty. Deferred applies when an ADR judgment cell or single-requirement design row references a decision point (J-n, Decision Point, Pre-Decision, Deferred) or when all linked test items are Deferred. "Decision gap" counts Empty and Out of Scope Only. "Decision gap (strict)" counts everything except Satisfied, Process Requirement, Deferred, and Assigned (V2-C-03).
- "Mentions Only" column: requirement IDs appearing in an ADR body or design doc body (`doc:line`) outside the tables above. Populated only when the Decision column is empty; not counted as a decision.
- Control -> Requirement (limits): §2.1 and §2.1a limit tables have "Limit (`REQ-SEC-04` row)" in the header, so each row maps to `REQ-SEC-04`. Other tables use REQ IDs written in the row.
- Test column: `test-items.md` "Target REQ" column. `(Audit)` denotes `TST-CHK`, `(Deferred)` denotes `TST-HLD` activated after a decision point. Both count as linked tests. `(Not Run)` marks an Enabled item absent from every cell of the `test-plan.md` §4.2 CI matrix (V2-C-01).
- Task cycles: WBS IDs in both "Predecessors" and "Details" columns are treated as dependencies. PV IDs in Details are mapped to the task owning that PV. Only IDs inside "(Follow-up ...)" are excluded.
- Task column: reads only the `wbs.md` "Related IDs" column.
- Control -> Requirement & Test: all rows of §2 control tables with a "TH" column header (Requirements); union of the §2.0a machine-readable table ("Tests/Checks") and `test-items.md` ("Control") (Tests).
- Pre-Verification -> Decision: compares Target Decision in design doc PV tables (left) against PV mentions in ADR "Pre-Verification" sections (right); differences are listed under Mismatch.

## 1. Summary

| Target | Count | Gaps / Notes |
|--------|------:|--------------|
| Mandatory Requirements | 211 | Decision 0 (strict 1), Test 0, Task 0 |
| Mandatory Requirement Decision Kinds | 211 | Satisfied 149, Process Requirement 4, Deferred 36, Assigned 21, Range/Tension/N/A Only 1, Out of Scope Only 0, Empty 0 |
| Mandatory Requirement Test Kinds | 211 | Enabled 169, Audit Only 4, Deferred Only 38, Deferred/Audit Only 0, Empty 0. All Enabled tests not run 0 |
| Enabled Tests Not Run | 0 | - |
| Recommended / Optional Requirements (non-gating) | 81 | - |
| Security Controls | 89 | REQ 0, Test 0, Task 0 |
| Pre-Verification (PV) | 45 | Task 0, Decision mismatch 0 |
| Assumptions (ASM) | 79 | Verification task 0 |
| Tasks (WBS) | 220 | Cycles (Predecessors) 0, Cycles (incl. Details) 0, No successors 10 (§6.1) |
| Development Issues (ISS) | 220 | Unmatched WBS 0, No linked test 0, Unique test coverage 229/229 |
| Warnings | 0 | §8 |

## 2. Table 1: Mandatory Requirements — Decisions, Tests, and Tasks

| Requirement | Level Condition | Decision Kind | Decision | Mentions Only | Tests | Tasks | Gaps |
|-------------|-----------------|---------------|----------|---------------|-------|-------|------|
| REQ-RT-01 | without this, no other mandatory require | Satisfied | ADR-001(Sat), ADR-001(Asgn), ADR-002(Asgn) |   | TST-BLD-01, TST-CON-01 | WBS-1.6 |   |
| REQ-RT-02 | Hard to reverse (threading model | Satisfied | ADR-002(Sat), ADR-002(Asgn) |   | TST-INT-01, TST-SIM-10 | WBS-1.6 |   |
| REQ-RT-03 | behavior consumers actively rely on | Satisfied | ADR-002(Sat), ADR-002(Asgn), ADR-005(Asgn) |   | TST-INT-08, TST-SIM-06 | WBS-1.6 |   |
| REQ-RT-05 | public API contract | Satisfied | ADR-002(Sat), ADR-002(Asgn), ADR-005(Asgn) |   | TST-INT-02 | WBS-1.6 |   |
| REQ-RT-06 |   | Satisfied | ADR-002(Sat), ADR-010(Sat), ADR-002(Asgn), ADR-003(Asgn) |   | TST-SIM-11 | WBS-1.6 |   |
| REQ-RT-07 | behavior consumers actively use | Assigned | ADR-002(Asgn) |   | TST-INT-43, TST-SIM-12 | WBS-1.6 |   |
| REQ-RT-08 | public API contract | Satisfied | ADR-003(Sat), ADR-003(Asgn) |   | TST-INT-13, TST-SIM-14 | WBS-1.12 |   |
| REQ-RT-09 | public API contract | Satisfied | ADR-003(Sat), ADR-003(Asgn), ADR-008(Tens) |   | TST-INT-11, TST-SIM-13 | WBS-1.12 |   |
| REQ-RT-10 | behavior consumers actively rely on | Satisfied | ADR-003(Sat), ADR-043(Sat), ADR-003(Asgn) |   | TST-INT-11, TST-LIFE-03, TST-SIM-13 | WBS-1.12 |   |
| REQ-RT-11 |   | Satisfied | ADR-003(Sat), ADR-004(Sat), ADR-008(Sat), ADR-010(Sat), ADR-003(Asgn), ADR-004(Asgn), ADR-008(Asgn) |   | TST-CON-08, TST-FLT-06, TST-FLT-09 | WBS-1.6, WBS-1.8 |   |
| REQ-RT-12 | defense against a known defect class | Satisfied | ADR-001(Sat), ADR-004(Sat), ADR-005(Sat), ADR-001(Asgn), ADR-004(Asgn), ADR-005(Asgn) |   | TST-CON-08, TST-FLT-08, TST-FLT-09, TST-FLT-12 | WBS-1.8 |   |
| REQ-RT-13 | public API contract | Satisfied | ADR-003(Sat), ADR-003(Asgn), ADR-004(Asgn) |   | TST-INT-12 | WBS-1.12 |   |
| REQ-RT-15 |   | Satisfied | ADR-009(Sat), ADR-043(Sat), ADR-009(Asgn) |   | TST-FLT-10, TST-INT-40, TST-SIM-17 | WBS-1.6, WBS-1.10 |   |
| REQ-RT-16 |   | Satisfied | ADR-009(Sat), ADR-009(Asgn) |   | TST-LIFE-06 | WBS-1.10 |   |
| REQ-RT-17 | without this, REQ-RT-02, 03, 06, 11 and  | Satisfied | ADR-002(Sat), ADR-008(Sat), ADR-009(Sat), ADR-011(Sat), ADR-002(Asgn), ADR-009(Asgn), ADR-011(Asgn) |   | TST-LIFE-07, TST-SIM-01 | WBS-1.5 |   |
| REQ-RT-18 | without this, REQ-TMR-02, 03, 06 cannot  | Satisfied | ADR-007(Sat), ADR-011(Sat), ADR-046(Sat), ADR-007(Asgn) |   | TST-SIM-02 | WBS-1.7 |   |
| REQ-RT-19 | without this, REQ-IO-02–05, 11, 14 and R | Satisfied | ADR-011(Sat), ADR-011(Asgn) |   | TST-CON-02, TST-FLT-01, TST-FLT-02, TST-FLT-05, TST-FLT-06 | WBS-1.1, WBS-1.5 |   |
| REQ-RT-22 | needed to test mandatory requirement `RE | Satisfied | ADR-009(Sat), ADR-011(Sat), ADR-041(Sat), ADR-003(Asgn), ADR-009(Asgn), ADR-041(Rng), ADR-048(Rng) |   | TST-BLD-07, TST-LIFE-01, TST-LIFE-11 | WBS-1.10 |   |
| REQ-RT-23 | mechanism to surface violations of REQ-R | Satisfied | ADR-009(Sat), ADR-011(Sat), ADR-041(Sat), ADR-003(Asgn), ADR-009(Asgn), ADR-041(Rng), ADR-048(Rng) |   | TST-LIFE-02 | WBS-1.10 |   |
| REQ-RT-24 |   | Satisfied | ADR-009(Sat), ADR-011(Sat), ADR-041(Sat), ADR-003(Asgn), ADR-009(Asgn), ADR-041(Rng), ADR-048(Rng) |   | TST-LIFE-03 | WBS-1.10 |   |
| REQ-RT-25 | defense against a known use-after-free c | Satisfied | ADR-009(Sat), ADR-041(Sat), ADR-048(Sat), ADR-009(Asgn), ADR-041(Rng), ADR-048(Rng) |   | TST-LIFE-04 | WBS-1.10 |   |
| REQ-RT-26 |   | Satisfied | ADR-009(Sat), ADR-009(Asgn), ADR-041(Rng), ADR-048(Rng) |   | TST-LIFE-05 | WBS-1.10 |   |
| REQ-RT-27 | same criterion as REQ-RT-23: mechanism t | Satisfied | ADR-009(Sat), ADR-003(Asgn), ADR-009(Asgn) |   | TST-LIFE-12 | WBS-0.37, WBS-1.11 |   |
| REQ-IO-01 |   | Satisfied | ADR-001(Sat), ADR-001(Asgn) |   | TST-CON-01, TST-PERF-01 | WBS-1.2, WBS-1.3, WBS-1.4, WBS-1.18 |   |
| REQ-IO-02 |   | Satisfied | ADR-001(Sat), ADR-001(Rng) |   | TST-CON-02 | WBS-0.24, WBS-1.2, WBS-1.3 |   |
| REQ-IO-03 |   | Satisfied | ADR-001(Sat), ADR-001(Rng) |   | TST-FLT-01 | WBS-1.2, WBS-1.5 |   |
| REQ-IO-04 | memory safety and misdelivery prevention | Satisfied | ADR-004(Sat), ADR-004(Asgn) |   | TST-FLT-07 | WBS-0.24, WBS-1.2, WBS-1.5, WBS-1.8 |   |
| REQ-IO-05 | defense against a known defect | Satisfied | ADR-004(Sat), ADR-004(Asgn) |   | TST-FLT-03 | WBS-1.2, WBS-1.3, WBS-1.5 |   |
| REQ-IO-06 |   | Assigned | ADR-001(Asgn) |   | TST-CON-09 | WBS-1.2, WBS-1.3 |   |
| REQ-IO-08 | defense against remotely triggerable den | Satisfied | ADR-006(Sat), ADR-006(Rng) |   | TST-FLT-04 | WBS-1.5, WBS-1.15 |   |
| REQ-IO-10 | defense against remotely triggerable pro | Assigned | ADR-001(Asgn) |   | TST-INT-09 | WBS-1.2, WBS-1.3 |   |
| REQ-IO-11 |   | Assigned | ADR-001(Asgn) |   | TST-FLT-02, TST-INT-10 | WBS-1.2, WBS-1.5 |   |
| REQ-IO-12 |   | Assigned | ADR-001(Asgn) |   | TST-CON-05 | WBS-1.2 |   |
| REQ-IO-13 | conditional: when §4.1 selects IOCP `Acc | Satisfied | ADR-001(Sat), ADR-001(Asgn) |   | TST-CON-05, TST-CON-06 | WBS-1.4 |   |
| REQ-IO-14 | conditional: when §4.1 selects the IOCP  | Satisfied | ADR-001(Sat), ADR-004(Sat), ADR-005(Sat), ADR-001(Asgn), ADR-004(Asgn) |   | TST-FLT-08 | WBS-0.24, WBS-1.4 |   |
| REQ-IO-15 | conditional: when §4.1 selects `io_uring | Deferred | ADR-001(Asgn), ADR-001(N/A) |   | TST-HLD-01(Deferred) | WBS-1.19 |   |
| REQ-IO-16 | data loss prevention | Assigned | ADR-003(Asgn) |   | TST-CON-03 | WBS-1.2, WBS-1.3 |   |
| REQ-IO-17 | defect consumers actively work around).  | Satisfied | ADR-003(Sat), ADR-003(Asgn) |   | TST-CON-04 | WBS-1.2 |   |
| REQ-IO-20 | blocking the loop stalls every connectio | Satisfied | ADR-008(Sat), ADR-008(Asgn) |   | TST-SIM-18 | WBS-1.13, WBS-1.23 |   |
| REQ-IO-24 |   | Satisfied | ADR-003(Sat), ADR-006(Sat), ADR-010(Sat), ADR-042(Sat), ADR-003(Asgn), ADR-006(Asgn) |   | TST-BLD-07, TST-SIM-15, TST-SIM-16, TST-SIM-38 | WBS-1.12, WBS-4.1 |   |
| REQ-IO-26 | functionality consumers actively use | Assigned | ADR-005(Asgn), ADR-006(Asgn) |   | TST-CON-07 | WBS-1.14 |   |
| REQ-TMR-01 |   | Satisfied | ADR-007(Sat), ADR-007(Rng) |   | TST-SIM-04 | WBS-1.7 |   |
| REQ-TMR-02 |   | Satisfied | ADR-007(Sat), ADR-007(Rng) |   | TST-UNIT-01 | WBS-1.7 |   |
| REQ-TMR-03 |   | Satisfied | ADR-007(Sat), ADR-007(Rng) |   | TST-UNIT-01 | WBS-1.7 |   |
| REQ-TMR-04 |   | Satisfied | ADR-007(Sat), ADR-011(Sat), ADR-007(Rng) |   | TST-BLD-07, TST-SIM-05 | WBS-1.7 |   |
| REQ-TMR-06 | defense against known resource-exhaustio | Satisfied | ADR-007(Sat), ADR-007(Asgn) |   | TST-CON-05, TST-SIM-03 | WBS-0.17, WBS-1.7 |   |
| REQ-BUF-01 | Hard to reverse (buffer ownership | Satisfied | ADR-005(Sat), ADR-020(Sat), ADR-005(Rng) |   | TST-BLD-07, TST-SIM-27, TST-SIM-30 | WBS-1.9 |   |
| REQ-BUF-02 | public API contract and actual consumer  | Satisfied | ADR-005(Sat), ADR-005(Rng) |   | TST-INT-04 | WBS-1.9 |   |
| REQ-BUF-03 |   | Satisfied | ADR-005(Sat), ADR-005(Rng) |   | TST-CON-04, TST-FLT-05 | WBS-1.9 |   |
| REQ-BUF-04 | public API contract | Satisfied | ADR-001(Sat), ADR-005(Sat), ADR-005(Rng) |   | TST-INT-41, TST-SIM-31 | WBS-1.9 |   |
| REQ-BUF-05 | defense against memory exhaustion by slo | Satisfied | ADR-006(Sat), ADR-006(Rng) |   | TST-SIM-08 | WBS-1.9 |   |
| REQ-BUF-07 | memory exhaustion defense). New work (by | Satisfied | ADR-006(Sat), ADR-006(Rng) |   | TST-PERF-04, TST-SIM-07 | WBS-1.9 |   |
| REQ-BUF-08 | defense against connection flood attacks | Satisfied | ADR-006(Sat), ADR-006(Rng), ADR-006(N/A) |   | TST-SIM-09 | WBS-1.15 |   |
| REQ-BUF-09 |   | Satisfied | ADR-006(Sat), ADR-008(Sat), ADR-009(Sat), ADR-006(Asgn), ADR-009(Asgn) |   | TST-FLT-10, TST-INT-44, TST-SIM-19 | WBS-1.10, WBS-1.13 |   |
| REQ-API-01 |   | Satisfied | ADR-010(Sat), ADR-040(Sat), ADR-041(Sat), ADR-043(Sat), ADR-044(Sat), ADR-049(Sat), ADR-040(Asgn), ADR-045(Asgn), ADR-045(Tens) |   | TST-API-01 | WBS-4.3, WBS-4.9 |   |
| REQ-API-02 |   | Satisfied | ADR-040(Sat), ADR-041(Sat), ADR-042(Sat), ADR-042(Asgn), ADR-044(Asgn) |   | TST-API-01 | WBS-4.1 |   |
| REQ-API-03 |   | Satisfied | ADR-040(Sat), ADR-043(Sat), ADR-049(Sat), ADR-050(Sat), ADR-043(Asgn), ADR-044(Asgn), ADR-049(Asgn) |   | TST-API-02 | WBS-4.3 |   |
| REQ-API-04 |   | Satisfied | ADR-045(Sat), ADR-047(Sat), ADR-045(Rng), ADR-047(Rng) |   | TST-API-06, TST-BLD-01, TST-BLD-02 | WBS-4.6 |   |
| REQ-API-06 |   | Satisfied | ADR-040(Sat), ADR-043(Sat), ADR-043(Rng) |   | TST-API-04 | WBS-4.3 |   |
| REQ-API-07 |   | Satisfied | ADR-043(Sat), ADR-043(Rng) |   | TST-API-05 | WBS-4.3 |   |
| REQ-API-10 |   | Satisfied | ADR-042(Sat), ADR-049(Sat), ADR-042(Asgn), ADR-049(Asgn) |   | TST-API-06, TST-FLT-09, TST-FLT-12, TST-INT-28, TST-UNIT-02 | WBS-4.4 |   |
| REQ-API-11 |   | Satisfied | ADR-042(Sat), ADR-046(Sat), ADR-046(Asgn) |   | TST-API-03 | WBS-4.3 |   |
| REQ-API-12 |   | Satisfied | ADR-048(Sat), ADR-048(Rng) |   | TST-INT-28, TST-UNIT-03, TST-UNIT-22 | WBS-1.16, WBS-4.4 |   |
| REQ-API-14 |   | Satisfied | ADR-023(Sat), ADR-047(Sat), ADR-050(Sat), ADR-047(Asgn), ADR-050(Asgn) |   | TST-SEC-03, TST-UNIT-02 | WBS-4.5 |   |
| REQ-API-15 |   | Satisfied | ADR-005(Sat), ADR-044(Sat), ADR-005(Rng), ADR-006(Rng), ADR-044(Rng) |   | TST-INT-04 | WBS-1.9 |   |
| REQ-API-16 |   | Satisfied | ADR-005(Sat), ADR-044(Sat), ADR-005(Rng), ADR-006(Rng), ADR-044(Rng) |   | TST-INT-05 | WBS-1.9 |   |
| REQ-API-17 |   | Satisfied | ADR-005(Sat), ADR-044(Sat), ADR-005(Rng), ADR-006(Rng), ADR-044(Rng) |   | TST-API-06, TST-INT-06 | WBS-1.9 |   |
| REQ-API-18 |   | Satisfied | ADR-044(Sat), ADR-005(Rng), ADR-006(Rng), ADR-044(Rng) |   | TST-INT-07 | WBS-1.9 |   |
| REQ-API-19 |   | Satisfied | ADR-006(Sat), ADR-044(Sat), ADR-048(Sat), ADR-005(Rng), ADR-006(Rng), ADR-044(Rng) |   | TST-API-13, TST-SIM-08, TST-UNIT-03, TST-UNIT-22 | WBS-0.75, WBS-1.9 |   |
| REQ-API-21 |   | Satisfied | ADR-005(Sat), ADR-044(Sat), ADR-005(Rng), ADR-006(Rng), ADR-044(Rng) |   | TST-API-06, TST-INT-08, TST-IOP-02, TST-SIM-06 | WBS-1.6, WBS-5.15 |   |
| REQ-API-22 |   | Satisfied | ADR-043(Sat), ADR-002(Rng), ADR-003(Rng), ADR-043(Rng) |   | TST-INT-02 | WBS-1.6 |   |
| REQ-API-23 |   | Satisfied | ADR-002(Sat), ADR-010(Sat), ADR-043(Sat), ADR-002(Rng), ADR-003(Rng), ADR-043(Rng) |   | TST-SIM-11 | WBS-1.6 |   |
| REQ-API-24 |   | Satisfied | ADR-002(Sat), ADR-002(Rng), ADR-003(Rng), ADR-043(Rng), ADR-003(Tens), ADR-043(Tens) |   | TST-INT-01, TST-SIM-10, TST-SIM-13, TST-SIM-33 | WBS-1.6 |   |
| REQ-API-25 |   | Satisfied | ADR-043(Sat), ADR-002(Rng), ADR-003(Rng), ADR-043(Rng), ADR-042(N/A) |   | TST-INT-43, TST-SIM-12 | WBS-0.61, WBS-4.3 |   |
| REQ-API-26 |   | Satisfied | ADR-003(Sat), ADR-043(Sat), ADR-049(Sat), ADR-002(Rng), ADR-003(Rng), ADR-048(Rng), ADR-049(Rng) |   | TST-INT-11, TST-SIM-13 | WBS-1.12 |   |
| REQ-API-27 |   | Satisfied | ADR-003(Sat), ADR-041(Sat), ADR-043(Sat), ADR-049(Sat), ADR-002(Rng), ADR-003(Rng), ADR-048(Rng), ADR-049(Rng) |   | TST-INT-13, TST-SIM-14 | WBS-1.12 |   |
| REQ-API-28 |   | Satisfied | ADR-003(Sat), ADR-043(Sat), ADR-002(Rng), ADR-003(Rng), ADR-048(Rng), ADR-049(Rng) |   | TST-INT-14 | WBS-0.76, WBS-1.18 |   |
| REQ-API-30 |   | Satisfied | ADR-042(Sat), ADR-042(Asgn) |   | TST-API-09, TST-INT-29 | WBS-4.1 |   |
| REQ-API-31 |   | Satisfied | ADR-043(Sat), ADR-048(Sat), ADR-043(Rng) |   | TST-INT-40, TST-SIM-17 | WBS-1.6 |   |
| REQ-API-33 |   | Satisfied | ADR-048(Sat), ADR-049(Asgn), ADR-049(Tens) |   | TST-SIM-16 | WBS-1.12 |   |
| REQ-API-34 | The rationale for Mandatory is the test  | Satisfied | ADR-041(Sat), ADR-046(Sat), ADR-041(Asgn) |   | TST-INT-15, TST-SIM-01 | WBS-1.18, WBS-4.1 |   |
| REQ-API-35 |   | Satisfied | ADR-049(Sat), ADR-049(Asgn) |   | TST-API-09, TST-INT-11, TST-SIM-15 | WBS-4.10 |   |
| REQ-API-37 |   | Satisfied | ADR-049(Sat) |   | TST-SIM-16 | WBS-1.12 |   |
| REQ-MIG-01 |   | Range/Tension/N/A Only | ADR-045(Rng), ADR-046(Rng), ADR-045(Tens) |   | TST-API-07 | WBS-4.6, WBS-5.19 | Decision(strict) |
| REQ-MIG-02 |   | Satisfied | ADR-045(Sat), ADR-045(Rng), ADR-046(Rng) |   | TST-API-08 | WBS-4.6 |   |
| REQ-MIG-03 |   | Satisfied | ADR-045(Sat), ADR-045(Rng), ADR-046(Rng) |   | TST-BLD-14 | WBS-5.13, WBS-5.18 |   |
| REQ-MIG-05 |   | Satisfied | ADR-045(Sat), ADR-046(Sat), ADR-045(Rng), ADR-046(Rng) |   | TST-BLD-02 | WBS-0.10, WBS-4.6, WBS-5.18 |   |
| REQ-MIG-06 |   | Satisfied | ADR-040(Sat), ADR-042(Sat), ADR-040(Asgn), ADR-047(Tens) |   | TST-API-11 | WBS-4.14 |   |
| REQ-MIG-07 |   | Assigned | api-compatibility.md §11 |   | TST-API-10, TST-API-14 | WBS-4.11, WBS-5.8, WBS-5.21 |   |
| REQ-MIG-08 |   | Process Requirement |   |   | TST-CHK-01(Audit) | WBS-0.77, WBS-5.8, WBS-5.21 |   |
| REQ-MIG-09 |   | Process Requirement |   |   | TST-CHK-02(Audit) | WBS-5.8 |   |
| REQ-MIG-10 |   | Satisfied | ADR-040(Sat), ADR-040(Rng) |   | TST-API-12 | WBS-4.7 |   |
| REQ-MIG-12 |   | Process Requirement | ADR-045(Rng), ADR-045(Tens) |   | TST-CHK-03(Audit) | WBS-6.2, WBS-6.14, WBS-6.17 |   |
| REQ-MIG-14 |   | Satisfied | ADR-040(Sat), ADR-040(Asgn) |   | TST-API-01 | WBS-4.9 |   |
| REQ-MIG-17 |   | Process Requirement | ADR-045(Rng) |   | TST-CHK-04(Audit) | WBS-0.88, WBS-5.24, WBS-6.4, WBS-6.5, WBS-6.6, WBS-6.7, WBS-6.8, WBS-6.9 (+5 more) |   |
| REQ-TLS-01 |   | Satisfied | ADR-020(Sat), ADR-002(Rng), ADR-020(Rng) |   | TST-BLD-01, TST-BLD-15 | WBS-2.2 |   |
| REQ-TLS-02 |   | Satisfied | ADR-020(Sat), ADR-002(Rng), ADR-020(Rng) |   | TST-SIM-20 | WBS-2.2 |   |
| REQ-TLS-03 |   | Satisfied | ADR-020(Sat), ADR-002(Rng), ADR-020(Rng), ADR-022(N/A) |   | TST-INT-26, TST-IOP-01, TST-SIM-20 | WBS-2.2 |   |
| REQ-TLS-04 |   | Satisfied | ADR-020(Sat), ADR-002(Rng), ADR-004(Rng), ADR-005(Rng), ADR-007(Rng), ADR-020(Rng) |   | TST-BLD-15, TST-SIM-21 | WBS-2.2 |   |
| REQ-TLS-05 |   | Satisfied | ADR-020(Sat), ADR-002(Rng), ADR-020(Rng) |   | TST-SIM-20 | WBS-2.2 |   |
| REQ-TLS-06 |   | Satisfied | ADR-002(Sat), ADR-020(Sat), ADR-002(Rng), ADR-004(Rng), ADR-005(Rng), ADR-007(Rng), ADR-020(Rng) |   | TST-SIM-22 | WBS-2.2 |   |
| REQ-TLS-07 |   | Satisfied | ADR-002(Sat), ADR-020(Sat), ADR-002(Rng), ADR-004(Rng), ADR-005(Rng), ADR-007(Rng), ADR-020(Rng) |   | TST-INT-04 | WBS-2.2 |   |
| REQ-TLS-08 |   | Satisfied | ADR-022(Sat), ADR-022(Asgn) |   | TST-INT-03 | WBS-2.3 |   |
| REQ-TLS-09 |   | Satisfied | ADR-020(Sat), ADR-020(Asgn) |   | TST-CNF-03, TST-FUZ-09, TST-SIM-23 | WBS-2.2 |   |
| REQ-TLS-10 | Verification needed** (`ASM-40 | Satisfied | ADR-020(Sat), ADR-020(Asgn) |   | TST-SIM-24 | WBS-0.39, WBS-2.2 |   |
| REQ-TLS-11 |   | Assigned | ADR-020(Asgn) |   | TST-IOP-01, TST-SIM-25 | WBS-2.2 |   |
| REQ-TLS-12 |   | Satisfied | ADR-020(Sat), ADR-020(Asgn), ADR-043(Rng), ADR-048(Rng) |   | TST-BLD-15, TST-FUZ-09, TST-IOP-01, TST-SIM-25 | WBS-2.2 |   |
| REQ-TLS-14 |   | Satisfied | ADR-004(Sat), ADR-004(Asgn), ADR-007(Asgn), ADR-002(Rng), ADR-004(Rng), ADR-005(Rng), ADR-007(Rng) |   | TST-INT-42, TST-SIM-26 | WBS-2.2 |   |
| REQ-TLS-44 |   | Satisfied | ADR-020(Sat), ADR-020(Asgn) |   | TST-SIM-03, TST-SIM-25 | WBS-2.2 |   |
| REQ-TLS-15 |   | Satisfied | ADR-022(Sat), ADR-022(Rng) |   | TST-INT-19, TST-INT-31, TST-SIM-33 | WBS-2.3 |   |
| REQ-TLS-16 |   | Satisfied | ADR-022(Sat), ADR-022(Rng) |   | TST-INT-20 | WBS-2.3 |   |
| REQ-TLS-17 |   | Satisfied | ADR-022(Sat), ADR-022(Rng) |   | TST-INT-21 | WBS-2.3 |   |
| REQ-TLS-18 |   | Satisfied | ADR-022(Sat), ADR-022(Rng) |   | TST-INT-22 | WBS-2.3 |   |
| REQ-TLS-19 |   | Satisfied | ADR-022(Sat), ADR-022(Rng), ADR-025(Tens) |   | TST-INT-23 | WBS-2.3 |   |
| REQ-TLS-22 | New work (existing implementation has no | Satisfied | ADR-022(Sat), ADR-022(Asgn) |   | TST-INT-24 | WBS-2.3 |   |
| REQ-TLS-23 |   | Satisfied | ADR-022(Sat), ADR-022(Rng) |   | TST-CNF-03, TST-CNF-04, TST-INT-25 | WBS-2.3 |   |
| REQ-TLS-24 |   | Satisfied | ADR-022(Sat), ADR-022(Rng) |   | TST-CNF-04, TST-INT-25 | WBS-2.3 |   |
| REQ-TLS-25 |   | Satisfied | ADR-022(Sat), ADR-022(Rng) |   | TST-CNF-03, TST-CNF-04, TST-INT-25 | WBS-2.3 |   |
| REQ-TLS-26 |   | Satisfied | ADR-022(Sat), ADR-022(Rng) |   | TST-CNF-03, TST-INT-25 | WBS-2.3 |   |
| REQ-TLS-30 |   | Satisfied | ADR-021(Sat), ADR-021(Rng) |   | TST-BLD-04, TST-INT-36 | WBS-2.1 |   |
| REQ-TLS-31 |   | Satisfied | ADR-021(Sat), ADR-021(Rng) |   | TST-BLD-05, TST-BLD-15, TST-INT-36, TST-IOP-01 | WBS-2.1 |   |
| REQ-TLS-32 | New work | Satisfied | ADR-027(Sat), ADR-027(Asgn) |   | TST-SEC-08 | WBS-2.6 |   |
| REQ-TLS-33 | Verification needed** (`ASM-48 | Assigned | ADR-027(Asgn), ADR-027(Tens) |   | TST-SEC-08 | WBS-0.46, WBS-2.6 |   |
| REQ-TLS-34 |   | Satisfied | ADR-022(Sat), ADR-022(Rng) |   | TST-INT-26 | WBS-2.5 |   |
| REQ-TLS-35 |   | Satisfied | ADR-022(Sat), ADR-022(Rng) |   | TST-INT-26 | WBS-2.5 |   |
| REQ-TLS-36 |   | Satisfied | ADR-022(Sat), ADR-022(Rng) |   | TST-INT-27 | WBS-2.3 |   |
| REQ-TLS-37 | New work | Deferred | ADR-020(Rng), ADR-025(Rng) |   | TST-HLD-07(Deferred) | WBS-J4.3 |   |
| REQ-TLS-38 |   | Deferred | ADR-020(Rng), ADR-025(Rng) |   | TST-HLD-07(Deferred) | WBS-J4.3 |   |
| REQ-TLS-39 |   | Deferred | ADR-020(Rng), ADR-025(Rng), ADR-021(Tens) |   | TST-HLD-07(Deferred) | WBS-J4.3 |   |
| REQ-TLS-40 |   | Deferred | ADR-020(Rng), ADR-025(Rng), ADR-021(Tens) |   | TST-HLD-07(Deferred) | WBS-J4.3 |   |
| REQ-TLS-41 |   | Satisfied | ADR-007(Sat), ADR-002(Rng), ADR-004(Rng), ADR-005(Rng), ADR-007(Rng), ADR-020(Rng), ADR-025(Rng) |   | TST-HLD-07(Deferred) | WBS-J4.3 |   |
| REQ-TLS-42 |   | Deferred | ADR-020(Rng), ADR-025(Rng), ADR-020(Tens) |   | TST-HLD-07(Deferred) | WBS-J4.3 |   |
| REQ-TLS-43 |   | Deferred | ADR-025(Asgn), ADR-021(Tens) |   | TST-HLD-06(Deferred) | WBS-J3.4 |   |
| REQ-PRT-01 |   | Satisfied | ADR-024(Sat), ADR-025(Sat), ADR-024(Asgn) |   | TST-CNF-05 | WBS-0.48, WBS-3.11 |   |
| REQ-PRT-02 |   | Satisfied | ADR-024(Sat), ADR-024(Asgn) |   | TST-FUZ-01, TST-FUZ-02, TST-FUZ-05, TST-UNIT-04, TST-UNIT-07, TST-UNIT-11, TST-UNIT-16 | WBS-3.1, WBS-3.2, WBS-3.10 |   |
| REQ-PRT-03 |   | Assigned | ADR-024(Asgn) |   | TST-UNIT-04 | WBS-3.1 |   |
| REQ-PRT-04 |   | Deferred | ADR-024(Asgn) |   | TST-HLD-02(Deferred), TST-UNIT-08(Deferred) | WBS-3.1 |   |
| REQ-PRT-05 |   | Satisfied | ADR-026(Sat), ADR-026(Asgn) |   | TST-UNIT-05 | WBS-3.1 |   |
| REQ-PRT-06 |   | Assigned | ADR-024(Asgn) |   | TST-UNIT-06 | WBS-3.1 |   |
| REQ-PRT-07 |   | Assigned | ADR-023(Asgn), ADR-024(Asgn) |   | TST-UNIT-07 | WBS-3.1 |   |
| REQ-PRT-08 | Verification needed** (`ASM-58 | Satisfied | ADR-026(Sat), ADR-026(Asgn) |   | TST-FUZ-03, TST-UNIT-09 | WBS-0.78, WBS-3.3 |   |
| REQ-PRT-09 |   | Deferred | ADR-025(Asgn) |   | TST-HLD-02(Deferred) | WBS-J1.3 |   |
| REQ-PRT-48 |   | Satisfied | ADR-026(Sat), ADR-024(Rng), ADR-026(Rng) |   | TST-CNF-06, TST-UNIT-10 | WBS-3.2 |   |
| REQ-PRT-49 |   | Satisfied | ADR-026(Sat), ADR-024(Rng), ADR-026(Rng) |   | TST-CNF-06, TST-UNIT-11 | WBS-3.2 |   |
| REQ-PRT-50 |   | Satisfied | ADR-026(Sat), ADR-024(Rng), ADR-026(Rng) |   | TST-CNF-06, TST-SIM-29, TST-UNIT-12 | WBS-3.2, WBS-3.4 |   |
| REQ-PRT-51 |   | Satisfied | ADR-026(Sat), ADR-024(Rng), ADR-026(Rng) |   | TST-CNF-06, TST-UNIT-13 | WBS-3.2 |   |
| REQ-PRT-52 |   | Satisfied | ADR-026(Sat), ADR-024(Rng), ADR-026(Rng) |   | TST-CNF-06, TST-UNIT-14 | WBS-3.2 |   |
| REQ-PRT-53 | New work | Satisfied | ADR-026(Sat), ADR-024(Rng), ADR-026(Rng) |   | TST-CNF-06, TST-SIM-29, TST-UNIT-15 | WBS-3.2 |   |
| REQ-PRT-54 |   | Satisfied | ADR-026(Sat), ADR-024(Rng), ADR-026(Rng) |   | TST-CNF-06, TST-UNIT-09 | WBS-3.3 |   |
| REQ-PRT-57 | Verification needed** (`ASM-58`). New wo | Satisfied | ADR-026(Sat), ADR-026(Asgn) |   | TST-UNIT-09 | WBS-3.3 |   |
| REQ-PRT-10 |   | Deferred | ADR-025(Rng), ADR-026(Tens) |   | TST-HLD-04(Deferred) | WBS-J2.4 |   |
| REQ-PRT-11 |   | Deferred | ADR-025(Rng), ADR-026(Tens) |   | TST-HLD-04(Deferred) | WBS-J2.4 |   |
| REQ-PRT-12 |   | Deferred | ADR-025(Rng) |   | TST-HLD-04(Deferred) | WBS-J2.4 |   |
| REQ-PRT-13 | Stream-identifier portion **Verification | Deferred | ADR-025(Rng) |   | TST-HLD-04(Deferred) | WBS-0.78, WBS-J2.4 |   |
| REQ-PRT-14 | C217 portion **Verification needed** (`A | Deferred | ADR-025(Rng) |   | TST-HLD-04(Deferred) | WBS-0.78, WBS-J2.4 |   |
| REQ-PRT-15 |   | Deferred | ADR-025(Rng) |   | TST-HLD-04(Deferred) | WBS-J2.4 |   |
| REQ-PRT-16 |   | Deferred | ADR-025(Rng) |   | TST-HLD-04(Deferred) | WBS-J2.4 |   |
| REQ-PRT-17 |   | Deferred | ADR-025(Rng) |   | TST-HLD-04(Deferred) | WBS-J2.4 |   |
| REQ-PRT-18 | New work | Deferred | ADR-025(Rng) |   | TST-HLD-04(Deferred) | WBS-J2.4 |   |
| REQ-PRT-19 | New work | Deferred | ADR-025(Rng) |   | TST-HLD-04(Deferred) | WBS-J2.4 |   |
| REQ-PRT-20 |   | Deferred | ADR-025(Rng) |   | TST-HLD-04(Deferred) | WBS-J2.4 |   |
| REQ-PRT-21 |   | Deferred | ADR-025(Rng) |   | TST-HLD-04(Deferred) | WBS-J2.4 |   |
| REQ-PRT-22 |   | Deferred | ADR-025(Rng), ADR-025(Tens) |   | TST-HLD-04(Deferred) | WBS-J2.4 |   |
| REQ-PRT-23 |   | Assigned | ADR-024(Asgn), ADR-027(Asgn), ADR-027(Tens) |   | TST-BLD-15, TST-CNF-01, TST-CNF-02, TST-UNIT-17 | WBS-3.6 |   |
| REQ-PRT-24 |   | Assigned | ADR-024(Asgn) |   | TST-CNF-01, TST-CNF-02, TST-UNIT-16 | WBS-0.90, WBS-3.6 |   |
| REQ-PRT-25 |   | Assigned | ADR-024(Asgn) |   | TST-CNF-01, TST-CNF-02, TST-UNIT-18 | WBS-3.7 |   |
| REQ-PRT-26 |   | Assigned | ADR-023(Asgn), ADR-024(Asgn) |   | TST-CNF-01, TST-UNIT-19 | WBS-3.8 |   |
| REQ-PRT-27 |   | Assigned | ADR-024(Asgn) |   | TST-CNF-01, TST-CNF-02, TST-SIM-30, TST-UNIT-20 | WBS-3.8 |   |
| REQ-PRT-28 | Verification needed** (`ASM-58 | Assigned | ADR-024(Asgn) |   | TST-CNF-02, TST-UNIT-21 | WBS-0.78, WBS-3.5 |   |
| REQ-PRT-29 | New work | Assigned | ADR-020(Asgn), ADR-022(Asgn) |   | TST-INT-18 | WBS-3.9 |   |
| REQ-PRT-31 |   | Deferred | ADR-025(Asgn) |   | TST-HLD-03(Deferred) | WBS-J1.3 |   |
| REQ-PRT-55 | New work | Satisfied | ADR-024(Sat), ADR-024(Rng) |   | TST-UNIT-25 | WBS-3.7 |   |
| REQ-PRT-56 | New work | Satisfied | ADR-024(Sat), ADR-024(Rng) |   | TST-UNIT-20 | WBS-3.8 |   |
| REQ-PRT-32 | New work | Deferred | ADR-025(Rng) |   | TST-HLD-06(Deferred) | WBS-J3.4 |   |
| REQ-PRT-33 |   | Deferred | ADR-025(Rng) |   | TST-HLD-06(Deferred) | WBS-J3.4 |   |
| REQ-PRT-34 |   | Deferred | ADR-025(Rng) |   | TST-HLD-06(Deferred) | WBS-J3.4 |   |
| REQ-PRT-35 |   | Deferred | ADR-025(Rng) |   | TST-HLD-06(Deferred) | WBS-J3.4 |   |
| REQ-PRT-36 |   | Deferred | ADR-025(Rng) |   | TST-HLD-06(Deferred) | WBS-J3.4 |   |
| REQ-PRT-37 |   | Deferred | ADR-025(Rng) |   | TST-HLD-06(Deferred) | WBS-J3.4 |   |
| REQ-PRT-38 | CRYPTO portion **Verification needed** ( | Deferred | ADR-025(Rng) |   | TST-HLD-06(Deferred) | WBS-0.78, WBS-J3.4 |   |
| REQ-PRT-39 |   | Deferred | ADR-025(Rng) |   | TST-HLD-06(Deferred) | WBS-J3.4 |   |
| REQ-PRT-40 |   | Deferred | ADR-025(Rng) |   | TST-HLD-06(Deferred) | WBS-J3.4 |   |
| REQ-PRT-41 | New work | Deferred | ADR-025(Rng) |   | TST-HLD-06(Deferred) | WBS-J3.4 |   |
| REQ-PRT-43 |   | Deferred | ADR-025(Rng) |   | TST-HLD-05(Deferred) | WBS-J2.4 |   |
| REQ-PRT-44 |   | Satisfied | ADR-028(Sat), ADR-025(Rng), ADR-025(Tens) |   | TST-HLD-05(Deferred) | WBS-J2.4 |   |
| REQ-PRT-46 |   | Deferred | ADR-024(Rng), ADR-025(Rng) |   | TST-HLD-03(Deferred) | WBS-J1.3 |   |
| REQ-PRT-47 |   | Deferred | ADR-024(Rng), ADR-025(Rng) |   | TST-HLD-03(Deferred) | WBS-J1.3 |   |
| REQ-SEC-01 | New work | Satisfied | ADR-022(Sat), ADR-022(Asgn) |   | TST-BLD-16, TST-INT-18, TST-INT-35 | WBS-3.9 |   |
| REQ-SEC-03 |   | Satisfied | ADR-023(Sat), ADR-050(Sat), ADR-023(Asgn), ADR-050(Asgn) |   | TST-INT-17, TST-INT-33 | WBS-1.15 |   |
| REQ-SEC-04 | Mostly new work | Satisfied | ADR-006(Sat), ADR-023(Sat), ADR-024(Sat), ADR-006(Asgn), ADR-007(Asgn), ADR-023(Asgn), ADR-024(Asgn), ADR-006(Rng), ADR-007(Rng) |   | TST-FLT-11, TST-INT-42, TST-IOP-03, TST-PERF-03, TST-PERF-06, TST-PERF-07, TST-SEC-04, TST-SEC-05 (+12 more) | WBS-0.17, WBS-0.18, WBS-0.19, WBS-0.20, WBS-0.21, WBS-0.99, WBS-4.5 |   |
| REQ-SEC-05 |   | Satisfied | ADR-006(Sat), ADR-009(Sat), ADR-024(Sat), ADR-006(Asgn), ADR-024(Asgn), ADR-006(Rng), ADR-007(Rng) |   | TST-PERF-02, TST-SIM-35 | WBS-1.18 |   |
| REQ-SEC-12 | New work | Satisfied | ADR-006(Sat), ADR-007(Sat), ADR-023(Sat), ADR-050(Sat), ADR-023(Asgn), ADR-050(Asgn) |   | TST-SEC-04 | WBS-1.7, WBS-1.9, WBS-1.15, WBS-4.5 |   |
| REQ-SEC-06 | New work | Satisfied | ADR-023(Sat), ADR-050(Sat), ADR-023(Asgn) |   | TST-SEC-01, TST-SEC-02 | WBS-0.103, WBS-4.5 |   |
| REQ-SEC-07 |   | Satisfied | ADR-024(Sat), ADR-024(Asgn) |   | TST-FUZ-01, TST-FUZ-02, TST-FUZ-04, TST-FUZ-05, TST-FUZ-06, TST-FUZ-08, TST-SEC-07 | WBS-3.10 |   |
| REQ-SEC-09 | New work | Satisfied | ADR-012(Sat), ADR-027(Sat), ADR-027(Rng) |   | TST-SEC-06 | WBS-2.6 |   |
| REQ-TST-01 | without this, timeout-related mandatory  | Satisfied | ADR-007(Sat), ADR-011(Sat), ADR-007(Rng), ADR-011(Rng) |   | TST-BLD-07, TST-SIM-02 | WBS-1.7 |   |
| REQ-TST-02 |   | Satisfied | ADR-011(Sat), ADR-007(Rng), ADR-011(Rng) |   | TST-BLD-07, TST-BLD-08, TST-BLD-09 | WBS-0.95, WBS-1.1 |   |
| REQ-TST-04 | testing of `REQ-TST-01` relies on this m | Satisfied | ADR-002(Sat), ADR-011(Sat), ADR-007(Rng), ADR-011(Rng) |   | TST-SIM-01 | WBS-1.5 |   |
| REQ-TST-06 | mitigates parser defects, a known attack | Satisfied | ADR-024(Sat), ADR-024(Rng) |   | TST-BLD-08, TST-BLD-10, TST-FUZ-01, TST-FUZ-02, TST-FUZ-03, TST-FUZ-04, TST-FUZ-05, TST-FUZ-06 (+3 more) | WBS-3.1, WBS-3.10 |   |
| REQ-TST-07 | fuzzing result reliability in `REQ-TST-0 | Satisfied | ADR-003(Sat), ADR-007(Sat), ADR-009(Sat), ADR-011(Sat), ADR-012(Sat), ADR-041(Sat), ADR-047(Sat), ADR-007(Rng), ADR-011(Rng), ADR-041(Rng), ADR-046(Rng) |   | TST-BLD-08, TST-LIFE-01, TST-LIFE-08, TST-LIFE-09, TST-LIFE-11, TST-PERF-04 | WBS-1.18 |   |
| REQ-TST-09 | Rationale: falls under "security control | Satisfied | ADR-011(Sat), ADR-046(Sat), ADR-007(Rng), ADR-011(Rng), ADR-041(Rng), ADR-046(Rng) |   | TST-BLD-18 | WBS-1.1, WBS-2.6, WBS-5.4 |   |
| REQ-TST-10 |   | Satisfied | ADR-050(Sat), ADR-050(Asgn) |   | TST-BLD-07, TST-INT-16 | WBS-1.15 |   |
| REQ-TST-11 | limited to protocols in scope for each p | Assigned | ADR-024(Asgn) |   | TST-CNF-01, TST-CNF-02, TST-CNF-03, TST-CNF-07 | WBS-0.52, WBS-0.74, WBS-2.7, WBS-3.9 |   |
| REQ-TST-13 |   | Satisfied | ADR-046(Sat) |   | TST-BLD-06 | WBS-0.12, WBS-5.2 |   |
| REQ-BLD-01 | condition: `ASM-60`, assuming D4 adopts  | Satisfied | ADR-046(Sat) |   | TST-BLD-12 | WBS-0.11, WBS-1.4 |   |
| REQ-BLD-02 |   | Satisfied | ADR-046(Sat) |   | TST-BLD-11 | WBS-0.11 |   |
| REQ-BLD-06 | condition: when shared library artifacts | Satisfied | ADR-046(Sat), ADR-046(Rng) |   | TST-BLD-13 | WBS-4.7 |   |
| REQ-BLD-11 |   | Satisfied | ADR-046(Sat) |   | TST-BLD-03 | WBS-0.10 |   |
| REQ-BLD-12 |   | Satisfied | ADR-021(Sat) |   | TST-BLD-04 | WBS-2.1 |   |
| REQ-BLD-13 | this is the package contract actually re | Satisfied | ADR-045(Sat), ADR-046(Rng), ADR-046(Tens) |   | TST-BLD-02 | WBS-0.10, WBS-4.6 |   |
| REQ-OBS-09 |   | Satisfied | ADR-012(Sat) |   | TST-PERF-05, TST-SIM-32 | WBS-1.17 |   |

### 2.1 Gaps

- Mandatory requirements without a decision (0): None
- Mandatory requirements failing strict decision check (1; not Satisfied, Process Requirement, Deferred, or Assigned): REQ-MIG-01
  - Decision kind "Process Requirement" (4): REQ-MIG-08, REQ-MIG-09, REQ-MIG-12, REQ-MIG-17
  - Decision kind "Deferred" (36): REQ-IO-15, REQ-TLS-37, REQ-TLS-38, REQ-TLS-39, REQ-TLS-40, REQ-TLS-42, REQ-TLS-43, REQ-PRT-04, REQ-PRT-09, REQ-PRT-10, REQ-PRT-11, REQ-PRT-12, REQ-PRT-13, REQ-PRT-14, REQ-PRT-15, REQ-PRT-16, REQ-PRT-17, REQ-PRT-18, REQ-PRT-19, REQ-PRT-20, REQ-PRT-21, REQ-PRT-22, REQ-PRT-31, REQ-PRT-32, REQ-PRT-33, REQ-PRT-34, REQ-PRT-35, REQ-PRT-36, REQ-PRT-37, REQ-PRT-38, REQ-PRT-39, REQ-PRT-40, REQ-PRT-41, REQ-PRT-43, REQ-PRT-46, REQ-PRT-47
  - Decision kind "Assigned" (21): REQ-RT-07, REQ-IO-06, REQ-IO-10, REQ-IO-11, REQ-IO-12, REQ-IO-16, REQ-IO-26, REQ-MIG-07, REQ-TLS-11, REQ-TLS-33, REQ-PRT-03, REQ-PRT-06, REQ-PRT-07, REQ-PRT-23, REQ-PRT-24, REQ-PRT-25, REQ-PRT-26, REQ-PRT-27, REQ-PRT-28, REQ-PRT-29, REQ-TST-11
  - Decision kind "Range/Tension/N/A Only" (1): REQ-MIG-01
  - Decision kind "Out of Scope Only" (0): None
- Mandatory requirements without tests (0): None
- Mandatory requirements whose Enabled tests are all absent from CI matrix (0): None
- Mandatory requirements without tasks (0): None

Note (not counted as a gap): Mandatory requirements linked only to Deferred/Audit items with no Enabled test (42): REQ-IO-15, REQ-MIG-08, REQ-MIG-09, REQ-MIG-12, REQ-MIG-17, REQ-TLS-37, REQ-TLS-38, REQ-TLS-39, REQ-TLS-40, REQ-TLS-41, REQ-TLS-42, REQ-TLS-43, REQ-PRT-04, REQ-PRT-09, REQ-PRT-10, REQ-PRT-11, REQ-PRT-12, REQ-PRT-13, REQ-PRT-14, REQ-PRT-15, REQ-PRT-16, REQ-PRT-17, REQ-PRT-18, REQ-PRT-19, REQ-PRT-20, REQ-PRT-21, REQ-PRT-22, REQ-PRT-31, REQ-PRT-32, REQ-PRT-33, REQ-PRT-34, REQ-PRT-35, REQ-PRT-36, REQ-PRT-37, REQ-PRT-38, REQ-PRT-39, REQ-PRT-40, REQ-PRT-41, REQ-PRT-43, REQ-PRT-44, REQ-PRT-46, REQ-PRT-47

### 2.2 Recommended & Optional Requirements (Reference)

| Requirement | Level | Decision | Tests | Tasks |
|-------------|-------|----------|-------|-------|
| REQ-RT-04 | Recommended | ADR-002(Sat), ADR-002(Asgn) |   |   |
| REQ-RT-14 | Recommended | ADR-003(Sat), ADR-041(Sat), ADR-003(Asgn) |   |   |
| REQ-RT-20 | Recommended | ADR-002(Sat), ADR-009(Sat), ADR-002(Asgn), ADR-008(Asgn), ADR-009(Asgn), ADR-041(Asgn), ADR-041(Tens) |   |   |
| REQ-RT-21 | Recommended | ADR-002(Sat), ADR-002(Asgn), ADR-001(Tens) |   |   |
| REQ-IO-07 | Recommended | ADR-001(Asgn), ADR-001(Tens) |   |   |
| REQ-IO-09 | Recommended | ADR-006(Sat), ADR-006(Rng) |   |   |
| REQ-IO-18 | Recommended | ADR-003(Sat), ADR-003(Asgn) | TST-SIM-34 |   |
| REQ-IO-19 | Optional |   |   |   |
| REQ-IO-21 | Recommended | ADR-008(Sat), ADR-008(Rng) |   |   |
| REQ-IO-22 | Recommended | ADR-008(Sat), ADR-008(Rng) |   |   |
| REQ-IO-23 | Optional | ADR-008(Asgn), ADR-008(Tens) |   |   |
| REQ-IO-25 | Recommended | ADR-001(Asgn) |   |   |
| REQ-IO-27 | Recommended | ADR-004(Asgn) | TST-INT-34, TST-INT-37 |   |
| REQ-IO-28 | Optional | ADR-002(Asgn), ADR-002(Tens) |   |   |
| REQ-IO-29 | Recommended | ADR-049(Sat), runtime-architecture.md §15.2 |   | WBS-0.93 |
| REQ-TMR-05 | Recommended | ADR-007(Sat), ADR-007(Rng) |   |   |
| REQ-BUF-06 | Recommended | ADR-006(Sat), ADR-006(Rng) |   |   |
| REQ-BUF-10 | Recommended |   |   |   |
| REQ-API-05 | Recommended | ADR-045(Sat), ADR-045(Rng), ADR-047(Rng) |   |   |
| REQ-API-08 | Recommended | ADR-045(Sat), ADR-047(Sat), ADR-045(Asgn) |   |   |
| REQ-API-09 | Optional | ADR-047(Sat), ADR-047(Asgn) |   |   |
| REQ-API-13 | Recommended | ADR-048(Sat), ADR-048(Rng) |   |   |
| REQ-API-20 | Recommended | ADR-044(Rng), ADR-005(N/A), ADR-044(N/A) |   |   |
| REQ-API-29 | Recommended | ADR-003(Sat), ADR-043(Sat), ADR-002(Rng), ADR-003(Rng), ADR-043(Rng) |   |   |
| REQ-API-32 | Recommended | ADR-043(Rng), ADR-043(Tens) |   |   |
| REQ-API-36 | Recommended | ADR-041(Sat), ADR-049(Sat), ADR-049(Asgn) | TST-API-09, TST-LIFE-10 | WBS-4.2 |
| REQ-MIG-04 | Recommended | ADR-045(Sat), ADR-045(Rng), ADR-046(Rng) |   |   |
| REQ-MIG-11 | Recommended | ADR-040(Rng), ADR-040(Tens), ADR-047(Tens), ADR-050(Tens) |   | WBS-5.20, WBS-6.12 |
| REQ-MIG-13 | Recommended |   |   |   |
| REQ-MIG-15 | Recommended |   |   | WBS-5.17, WBS-5.24 |
| REQ-MIG-16 | Recommended |   |   | WBS-5.21 |
| REQ-TLS-13 | Recommended | ADR-020(Asgn), ADR-043(Rng), ADR-048(Rng) |   |   |
| REQ-TLS-20 | Recommended | ADR-022(Sat), ADR-050(Sat), ADR-050(Asgn), ADR-022(Rng) |   |   |
| REQ-TLS-21 | Recommended | ADR-022(Sat), ADR-022(Rng) | TST-INT-32 |   |
| REQ-TLS-27 | Recommended | ADR-022(Sat), ADR-022(Rng) |   |   |
| REQ-TLS-28 | Recommended | ADR-022(Sat), ADR-022(Rng) |   |   |
| REQ-TLS-29 | Recommended | ADR-022(Sat), ADR-022(Rng) |   |   |
| REQ-PRT-30 | Recommended | ADR-026(Sat), ADR-026(Asgn) | TST-UNIT-26 |   |
| REQ-PRT-42 | Recommended | ADR-025(Asgn) |   |   |
| REQ-PRT-45 | Recommended | ADR-025(Rng) |   |   |
| REQ-SEC-02 | Recommended | ADR-025(Sat), ADR-028(Sat), ADR-022(Asgn), ADR-022(Tens), ADR-023(Tens), api-compatibility.md §14.1 |   |   |
| REQ-SEC-08 | Recommended | ADR-023(Sat), ADR-025(Sat), ADR-050(Sat), ADR-023(Asgn), ADR-050(Asgn) | TST-SEC-09 |   |
| REQ-SEC-10 | Recommended | ADR-027(Sat), ADR-027(Rng) | TST-SEC-10 |   |
| REQ-SEC-11 | Recommended | ADR-027(Asgn), ADR-027(Tens) |   |   |
| REQ-TST-03 | Recommended | ADR-011(Sat), ADR-007(Rng), ADR-011(Rng) |   |   |
| REQ-TST-05 | Recommended | ADR-011(Sat), ADR-007(Rng), ADR-011(Rng), ADR-010(Tens) |   |   |
| REQ-TST-08 | Recommended | ADR-011(Sat), ADR-007(Rng), ADR-011(Rng) |   |   |
| REQ-TST-12 | Recommended | ADR-024(Sat), ADR-024(Rng) |   |   |
| REQ-TST-14 | Recommended |   |   |   |
| REQ-TST-15 | Optional |   |   |   |
| REQ-TST-16 | Recommended |   |   |   |
| REQ-TST-17 | Recommended |   |   | WBS-0.97 |
| REQ-TST-18 | Recommended |   |   | WBS-0.97 |
| REQ-TST-19 | Recommended |   |   | WBS-0.3, WBS-0.97, WBS-5.23 |
| REQ-BLD-03 | Recommended |   |   |   |
| REQ-BLD-04 | Recommended |   |   |   |
| REQ-BLD-05 | Recommended |   |   |   |
| REQ-BLD-07 | Recommended |   |   |   |
| REQ-BLD-08 | Recommended |   |   |   |
| REQ-BLD-09 | Recommended |   |   |   |
| REQ-BLD-10 | Recommended | ADR-046(Rng), ADR-046(Tens) |   |   |
| REQ-BLD-14 | Recommended |   | TST-CHK-08(Audit), TST-CHK-09(Audit) |   |
| REQ-BLD-15 | Recommended | ADR-028(Sat) | TST-CHK-06(Audit) |   |
| REQ-BLD-16 | Recommended |   | TST-CHK-05(Audit) |   |
| REQ-BLD-17 | Recommended |   |   |   |
| REQ-BLD-18 | Recommended |   | TST-CHK-08(Audit) |   |
| REQ-BLD-19 | Recommended |   | TST-CHK-07(Audit) |   |
| REQ-BLD-20 | Recommended |   |   |   |
| REQ-BLD-21 | Recommended |   | TST-CHK-09(Audit) |   |
| REQ-BLD-22 | Recommended |   |   |   |
| REQ-BLD-23 | Recommended |   |   |   |
| REQ-BLD-24 | Recommended |   |   |   |
| REQ-OBS-01 | Recommended | ADR-009(Sat), ADR-012(Sat), ADR-012(Rng) |   | WBS-4.15 |
| REQ-OBS-02 | Recommended | ADR-012(Sat), ADR-012(Rng) |   | WBS-4.15 |
| REQ-OBS-03 | Recommended | ADR-012(Rng), ADR-012(Tens) |   | WBS-1.21 |
| REQ-OBS-04 | Recommended | ADR-012(Sat), ADR-012(Rng) |   | WBS-1.21 |
| REQ-OBS-05 | Recommended | ADR-006(Sat), ADR-012(Sat), ADR-012(Rng) |   | WBS-1.21 |
| REQ-OBS-06 | Recommended | ADR-012(Rng), ADR-012(N/A) |   | WBS-4.15 |
| REQ-OBS-07 | Recommended |   |   | WBS-1.21 |
| REQ-OBS-08 | Recommended |   |   | WBS-1.21 |
| REQ-OBS-10 | Recommended | ADR-008(Sat), ADR-012(Sat) | TST-INT-45 | WBS-1.21, WBS-1.23 |

## 3. Table 2: Security Controls — Requirements, Tests, and Tasks

| Control | Summary | Requirements | Tests | Tasks | Gaps |
|---------|---------|--------------|-------|-------|------|
| SC-01 | Server connection count (1) | REQ-BUF-08, REQ-SEC-04 | TST-INT-34, TST-INT-37, TST-SEC-05, TST-SIM-09 | WBS-1.15, WBS-4.8 |   |
| SC-02 | Connections per remote address (2) | REQ-SEC-04 | TST-INT-34, TST-INT-37, TST-SIM-09 | WBS-0.18, WBS-0.99, WBS-1.15, WBS-4.8 |   |
| SC-03 | HTTP request line (3) | REQ-PRT-07, REQ-SEC-04 | TST-UNIT-07 | WBS-3.1 |   |
| SC-04 | Header section size (4) | REQ-PRT-07, REQ-SEC-04 | TST-SEC-05, TST-UNIT-07 | WBS-3.1 |   |
| SC-05 | Header field count (5) | REQ-SEC-04 | TST-UNIT-07 | WBS-3.1 |   |
| SC-06 | Body (6) | REQ-SEC-04 | TST-HLD-02(Deferred) | WBS-J1.3 |   |
| SC-07 | WebSocket message (7) | REQ-PRT-24, REQ-SEC-04 | TST-UNIT-19 | WBS-3.7 |   |
| SC-08 | WebSocket frame (8) | REQ-PRT-02, REQ-SEC-04 | TST-UNIT-19 | WBS-3.6 |   |
| SC-09 | HTTP/2 concurrent streams (9) | REQ-PRT-13, REQ-SEC-04 | TST-HLD-04(Deferred) | WBS-J2.4 |   |
| SC-10 | HTTP/2 max frame (10) | REQ-PRT-15, REQ-SEC-04 | TST-HLD-04(Deferred) | WBS-J2.4 |   |
| SC-11 | HTTP/2 high-cost frame rate (11) | REQ-PRT-18, REQ-PRT-19, REQ-SEC-04 | TST-HLD-04(Deferred) | WBS-J2.4 |   |
| SC-12 | HTTP/2 post-limit extra decoding (12) | REQ-PRT-11, REQ-SEC-04 | TST-HLD-04(Deferred) | WBS-J2.4 |   |
| SC-13 | gRPC message (13) | REQ-SEC-04 | TST-HLD-05(Deferred) | WBS-J2.4 |   |
| SC-14 | gRPC metadata (14) | REQ-SEC-04 | TST-HLD-05(Deferred) | WBS-J2.4 |   |
| SC-15 | Decompressed output (15) | REQ-PRT-46, REQ-PRT-47, REQ-SEC-04 | TST-HLD-03(Deferred) | WBS-J1.3 |   |
| SC-16 | TLS handshake time (16) | REQ-SEC-04 | TST-INT-34, TST-INT-42, TST-SIM-26 | WBS-2.2, WBS-4.8 |   |
| SC-17 | TLS shutdown wait (17) = runtime close w | REQ-SEC-04, REQ-TLS-10, REQ-TMR-06 | TST-IOP-03, TST-SIM-03 | WBS-0.18, WBS-1.7 |   |
| SC-18 | HTTP header receive time (18) | REQ-SEC-04 | TST-SEC-05 | WBS-0.18, WBS-3.4 |   |
| SC-19 | Idle connection (19) | REQ-SEC-04 | TST-SIM-03 | WBS-1.7 |   |
| SC-20 | Connection attempt time (20) | REQ-SEC-04 | TST-CON-05, TST-SIM-03, TST-SIM-36 | WBS-0.18, WBS-1.7 |   |
| SC-21 | Send queue (21) | REQ-BUF-05, REQ-BUF-06, REQ-SEC-04 | TST-API-13, TST-PERF-07, TST-SIM-08 | WBS-0.18, WBS-1.9, WBS-5.14 |   |
| SC-22 | QUIC CRYPTO buffer (22) | REQ-SEC-04 | TST-HLD-06(Deferred) | WBS-J3.4 |   |
| SC-23 | QUIC `active_connection_id_limit` (23) | REQ-SEC-04 | TST-HLD-06(Deferred) | WBS-J3.4 |   |
| SC-24 | QUIC server connection count (24) | REQ-SEC-04 | TST-HLD-06(Deferred) | WBS-J3.4 |   |
| SC-25 | DTLS listener pending connections / time | REQ-SEC-04, REQ-TLS-37, REQ-TLS-38 | TST-HLD-07(Deferred) | WBS-J4.3 |   |
| SC-26 | gRPC ping interval / strike count (26) | REQ-SEC-04 | TST-HLD-05(Deferred) | WBS-J2.4 |   |
| SC-27 | WebSocket incoming ping rate (27) | REQ-SEC-04 | TST-SIM-36, TST-UNIT-20 | WBS-0.18, WBS-3.8 |   |
| SC-28 | HTTP chunk extension length (28) | REQ-SEC-04 | TST-UNIT-07 | WBS-0.18, WBS-3.1 |   |
| SC-79 | Response status line length (29) | REQ-PRT-53, REQ-SEC-04 | TST-UNIT-15 | WBS-3.2 |   |
| SC-80 | Response header section size (30) | REQ-SEC-04 | TST-UNIT-15 | WBS-3.2 |   |
| SC-81 | Response header field count (31) | REQ-SEC-04 | TST-UNIT-15 | WBS-3.2 |   |
| SC-82 | Response body size (post-decompression)  | REQ-SEC-04 | TST-UNIT-15 | WBS-0.18, WBS-3.2 |   |
| SC-83 | Response header receive time and body re | REQ-PRT-50, REQ-SEC-04 | TST-SIM-29, TST-SIM-36 | WBS-3.4 |   |
| SC-84 | Total response chunk extension length (3 | REQ-PRT-53, REQ-SEC-04 | TST-UNIT-11, TST-UNIT-15 | WBS-3.2 |   |
| SC-29 | Control output limit `K_max`. If unthrot | REQ-SEC-04 | TST-INT-34, TST-PERF-07, TST-SIM-27 | WBS-0.20, WBS-2.2, WBS-4.8, WBS-5.14 |   |
| SC-30 | In-progress handshake cap `H` | REQ-SEC-04 | TST-PERF-03, TST-PERF-06, TST-SEC-04, TST-SEC-05 | WBS-0.20, WBS-2.2, WBS-5.14 |   |
| SC-31 | Write-stall deadline | REQ-SEC-04, REQ-TMR-06 | TST-SIM-03 | WBS-0.17, WBS-1.7 |   |
| SC-32 | Name resolution queue cap | REQ-BUF-09, REQ-SEC-04 | TST-INT-44, TST-SIM-19 | WBS-0.19, WBS-1.13 |   |
| SC-33 | Accept pause and retry on `EMFILE`/`ENFI | REQ-IO-09, REQ-SEC-04 | TST-FLT-11 | WBS-1.15 |   |
| SC-34 | Receive buffering cap. Runtime receive b | REQ-BUF-07, REQ-SEC-04 | TST-PERF-07, TST-SIM-07, TST-SIM-28 | WBS-1.9, WBS-5.14 |   |
| SC-35 | Server certificate verification enabled  | REQ-TLS-15, REQ-TLS-19, REQ-TLS-20 | TST-INT-19, TST-INT-31, TST-INT-35, TST-SIM-33 | WBS-2.3 |   |
| SC-36 | Hostname verification and SNI always set | REQ-TLS-16, REQ-TLS-17 | TST-INT-20, TST-INT-21 | WBS-2.3 |   |
| SC-37 | TLS enforcement for security-named APIs: | REQ-PRT-29, REQ-SEC-01, REQ-SEC-02 | TST-BLD-16, TST-INT-18, TST-INT-35, TST-SIM-38 | WBS-2.8, WBS-3.9 |   |
| SC-38 | Fixed settings: version floor, ECDHE+AEA | REQ-TLS-23, REQ-TLS-24, REQ-TLS-25, REQ-TLS-26, REQ-TLS-27, REQ-TLS-28 (+1 more) | TST-CNF-03, TST-CNF-04, TST-INT-25 | WBS-0.103, WBS-2.3 |   |
| SC-39 | Reject user cipher strings (error if `ci | REQ-API-14, REQ-TLS-23 | TST-UNIT-02 | WBS-2.3 |   |
| SC-40 | Minimum version profiles (messaging 1.3, | REQ-TLS-23, REQ-TLS-24, REQ-TLS-25 | TST-CNF-04, TST-INT-25, TST-INT-38 | WBS-2.3 |   |
| SC-41 | Role-separated auth fields: `server_auth | REQ-TLS-18, REQ-TLS-19 | TST-INT-22, TST-INT-23 | WBS-2.3 |   |
| SC-42 | Revocation check policy `revocation = no | REQ-TLS-22 | TST-INT-24 | WBS-2.3 |   |
| SC-43 | Session resumption disabled by default.  | REQ-TLS-34 | TST-FLT-13, TST-INT-26 | WBS-2.5 |   |
| SC-44 | 0-RTT prohibited. No API to enable it | REQ-TLS-35, REQ-TLS-36 | TST-INT-27 | WBS-2.3 |   |
| SC-45 | Context creation error if 0 trust anchor | REQ-TLS-21 | TST-INT-32 | WBS-2.4 |   |
| SC-46 | Immutable context. Certificate rotation  | REQ-TLS-08 | TST-INT-03 | WBS-2.3 |   |
| SC-47 | Truncation detection: distinguish clean  | REQ-TLS-10, REQ-TLS-11, REQ-TLS-12, REQ-TLS-44 | TST-SIM-24, TST-SIM-25 | WBS-2.2 |   |
| SC-48 | No SSL calls after fatal error (`failed` | REQ-TLS-09 | TST-CNF-03, TST-FUZ-09, TST-SIM-23 | WBS-2.2 |   |
| SC-49 | Forbidden API/pattern check (CI): `SSL_s | REQ-PRT-46, REQ-SEC-11, REQ-TLS-02 | TST-BLD-15 | WBS-2.1, WBS-5.4 |   |
| SC-50 | OpenSSL version floor 3.5 (configure fai | REQ-BLD-12, REQ-TLS-30, REQ-TLS-31 | TST-BLD-04, TST-BLD-05, TST-INT-36 | WBS-0.81, WBS-2.1 |   |
| SC-51 | New listeners require an explicit bind a | REQ-SEC-03 | TST-INT-17, TST-INT-33 | WBS-1.15, WBS-6.3 |   |
| SC-52 | HTTP/1.1 message-length ambiguity handli | REQ-PRT-03, REQ-PRT-04, REQ-PRT-48, REQ-PRT-49, REQ-PRT-50, REQ-PRT-52 (+1 more) | TST-CNF-06, TST-UNIT-04, TST-UNIT-08(Deferred), TST-UNIT-09, TST-UNIT-10, TST-UNIT-11 (+3 more) | WBS-3.1, WBS-3.2, WBS-3.3 |   |
| SC-53 | Reject forbidden characters, bare CR, an | REQ-PRT-05, REQ-PRT-06, REQ-PRT-08, REQ-PRT-51 | TST-CNF-06, TST-UNIT-05, TST-UNIT-06, TST-UNIT-09, TST-UNIT-13 | WBS-3.1, WBS-3.2, WBS-3.3 |   |
| SC-54 | WebSocket receive validation (masking, c | REQ-PRT-23, REQ-PRT-24, REQ-PRT-25, REQ-PRT-26, REQ-PRT-27, REQ-PRT-28 (+1 more) | TST-CNF-01, TST-CNF-02, TST-SIM-37, TST-UNIT-16, TST-UNIT-17, TST-UNIT-18 (+3 more) | WBS-3.5, WBS-3.6, WBS-3.7, WBS-3.8, WBS-3.9 |   |
| SC-55 | Protocol core rules: overflow-safe compa | REQ-PRT-02, REQ-SEC-05, REQ-SEC-07 | TST-FUZ-01, TST-FUZ-02, TST-FUZ-03, TST-FUZ-04, TST-FUZ-05, TST-FUZ-06 (+8 more) | WBS-3.10 |   |
| SC-56 | Lifetime rules: slot table and generatio | REQ-RT-11, REQ-RT-12, REQ-TLS-14 | TST-CON-08, TST-FLT-07, TST-FLT-08, TST-FLT-09, TST-INT-42, TST-LIFE-11 (+1 more) | WBS-1.8 |   |
| SC-57 | Single send queue and single flush funct | REQ-BUF-01, REQ-BUF-02, REQ-TLS-04 | TST-INT-04, TST-INT-41, TST-SIM-21, TST-SIM-27, TST-SIM-30, TST-SIM-31 | WBS-1.9, WBS-3.9 |   |
| SC-58 | No static objects, runtime holds shared  | REQ-OBS-02, REQ-RT-23, REQ-TST-07 | TST-BLD-08, TST-LIFE-01, TST-LIFE-02, TST-LIFE-08, TST-LIFE-10, TST-LIFE-11 (+1 more) | WBS-1.10 |   |
| SC-86 | (Rev. 2) SIGPIPE suppression: `MSG_NOSIG | REQ-IO-10 | TST-INT-09 | WBS-1.1 |   |
| SC-87 | (Rev. 2) Close-on-exec: every socket cre | REQ-IO-06, REQ-IO-07 | TST-CON-09 | WBS-1.1 |   |
| SC-88 | (Rev. 2) Stop/close inside callbacks nev | REQ-API-27, REQ-API-33, REQ-API-37, REQ-RT-08 | TST-INT-13, TST-SIM-14, TST-SIM-16 | WBS-1.12 |   |
| SC-89 | (Rev. 2) Allowed `Origin` list on WebSoc | REQ-PRT-30 | TST-UNIT-26 | WBS-3.5 |   |
| SC-59 | Logs accept allowlisted fields only. Val | REQ-SEC-09 | TST-SEC-06, TST-SEC-11, TST-SIM-39 | WBS-2.6 |   |
| SC-60 | `secret_bytes`: non-copyable, move-only, | REQ-SEC-10 | TST-SEC-10 | WBS-0.82, WBS-2.6 |   |
| SC-61 | Key-logging callback exists only in `NET | REQ-TLS-32 | TST-SEC-08 | WBS-2.6 |   |
| SC-62 | Three-layer defense against libssl `SSLK | REQ-TLS-33 | TST-SEC-08 | WBS-2.6 |   |
| SC-63 | `crypto_random`: lives in core target `k | REQ-PRT-23, REQ-SEC-11 | TST-BLD-15, TST-BLD-18, TST-FLT-13, TST-UNIT-17 | WBS-2.6, WBS-3.6 |   |
| SC-64 | Control-linkage CI. Keep this document's | REQ-SEC-06, REQ-SEC-08 | TST-SEC-01, TST-SEC-02, TST-SEC-03 | WBS-4.5, WBS-5.1 |   |
| SC-65 | Limit value semantics: `unlimited` is on | REQ-SEC-04, REQ-SEC-06, REQ-SEC-12 | TST-SEC-04, TST-SIM-36, TST-UNIT-02 | WBS-4.5 |   |
| SC-66 | Static analysis gate (clang-tidy, Clang  | REQ-BLD-16 | TST-CHK-05(Audit) | WBS-5.2 |   |
| SC-67 | Sanitizer gate: separate ASan+UBSan and  | REQ-TST-13, REQ-TST-14 | TST-BLD-06, TST-BLD-11 | WBS-0.12, WBS-5.2 |   |
| SC-68 | Fuzzing gate: 1:1 fuzz target per core,  | REQ-BLD-17, REQ-TST-06 | TST-BLD-10, TST-BLD-11, TST-FUZ-08 | WBS-3.10, WBS-5.3 |   |
| SC-69 | Callback exception isolation: dispatcher | REQ-RT-15, REQ-SEC-05 | TST-INT-40, TST-SIM-17 | WBS-1.6 |   |
| SC-70 | Warning rate limiting: same kind limited | REQ-OBS-09 | TST-PERF-05, TST-SIM-32 | WBS-1.17 |   |
| SC-71 | Hardening flags: GCC/Clang OpenSSF bundl | REQ-BLD-05, REQ-BLD-06, REQ-BLD-07, REQ-BLD-08, REQ-BLD-09 | TST-BLD-13 | WBS-4.7 |   |
| SC-72 | Blocking gates and platforms: test on al | REQ-BLD-01, REQ-BLD-02, REQ-BLD-03, REQ-BLD-08 | TST-BLD-11, TST-BLD-12 | WBS-0.11, WBS-5.1 |   |
| SC-73 | No public API for excluded protocols: h2 | REQ-SEC-08 | TST-BLD-16, TST-SEC-09 | WBS-2.8, WBS-5.4 |   |
| SC-74 | Limit and policy activation counters: ac | REQ-OBS-05 | TST-INT-19, TST-INT-31, TST-INT-36, TST-INT-37, TST-SEC-04, TST-SEC-05 (+6 more) | WBS-1.21, WBS-4.5, WBS-6.3 |   |
| SC-75 | CI hardening: pin actions to full commit | REQ-BLD-15 | TST-CHK-06(Audit) | WBS-5.11 |   |
| SC-76 | Release signing and provenance: upload s | REQ-BLD-19 | TST-CHK-07(Audit) | WBS-5.7 |   |
| SC-77 | SBOM: SPDX or CycloneDX per release, 202 | REQ-BLD-14, REQ-BLD-18 | TST-CHK-08(Audit) | WBS-0.83, WBS-5.7 |   |
| SC-78 | Dependency pinning and SCA: pin dependen | REQ-BLD-14, REQ-BLD-21 | TST-CHK-09(Audit) | WBS-5.5 |   |
| SC-85 | (Rev. 2) Production artifacts free of te | REQ-TST-09 | TST-BLD-18 | WBS-5.4 |   |

- Controls without requirements (0): None
- Controls without tests (0): None
- Controls without tasks (0): None

## 4. Table 3: Pre-Verification and Assumptions

### 4.1 Pre-Verification

| PV | Source | Target Decision (Design Doc) | ADR Pre-Verification Section | Mismatch | Row Assumptions | Tasks | Gaps |
|----|--------|------------------------------|------------------------------|----------|-----------------|-------|------|
| PV-01 | runtime-architecture.md §13 | ADR-001, ADR-004, ADR-011 | ADR-001, ADR-004, ADR-011 |   |   | WBS-0.24 |   |
| PV-02 | runtime-architecture.md §13 | ADR-002, ADR-006 | ADR-002, ADR-006 |   |   | WBS-0.25 |   |
| PV-03 | runtime-architecture.md §13 | ADR-003 | ADR-003 |   |   | WBS-0.26 |   |
| PV-04 | runtime-architecture.md §13 | ADR-005 | ADR-005 |   | ASM-10 | WBS-0.27 |   |
| PV-05 | runtime-architecture.md §13 | ADR-010 | ADR-010 |   | ASM-69 | WBS-0.28 |   |
| PV-06 | runtime-architecture.md §13 | ADR-011 | ADR-011 |   |   | WBS-0.29 |   |
| PV-07 | runtime-architecture.md §13 | ADR-001, ADR-004 | ADR-001, ADR-004 |   | ASM-12, ASM-16 | WBS-0.30 |   |
| PV-08 | runtime-architecture.md §13 | ADR-001, ADR-004 | ADR-001, ADR-004 |   | ASM-04, ASM-15 | WBS-0.31 |   |
| PV-09 | runtime-architecture.md §13 | ADR-003, ADR-008, ADR-009 | ADR-003, ADR-008, ADR-009 |   | ASM-01, ASM-17, ASM-19, ASM-101 | WBS-0.32, WBS-1.22 |   |
| PV-10 | runtime-architecture.md §13 | ADR-007 | ADR-007 |   | ASM-14 | WBS-0.33 |   |
| PV-11 | runtime-architecture.md §13 | ADR-007 | ADR-007 |   |   | WBS-0.34 |   |
| PV-12 | runtime-architecture.md §13 | ADR-012 | ADR-012 |   |   | WBS-0.35, WBS-4.15 |   |
| PV-13 | runtime-architecture.md §13 | ADR-005, ADR-006, ADR-011 | ADR-005, ADR-006, ADR-011 |   | ASM-100 | WBS-0.36 |   |
| PV-14 | runtime-architecture.md §13 | ADR-003, ADR-009 | ADR-003, ADR-009 |   | ASM-101 | WBS-0.37 |   |
| PV-15 | runtime-architecture.md §13 | ADR-011 | ADR-011 |   |   | WBS-0.38 |   |
| PV-20 | tls-and-protocols.md §12 | ADR-020 | ADR-020 |   | ASM-40 | WBS-0.39 |   |
| PV-21 | tls-and-protocols.md §12 | ADR-020 | ADR-020 |   | ASM-41 | WBS-0.40 |   |
| PV-22 | tls-and-protocols.md §12 | ADR-020 | ADR-020 |   | ASM-57, ASM-100 | WBS-0.41 |   |
| PV-23 | tls-and-protocols.md §12 | ADR-022 | ADR-022 |   | ASM-44 | WBS-0.42 |   |
| PV-24 | tls-and-protocols.md §12 | ADR-022 | ADR-022 |   | ASM-45, ASM-49 | WBS-0.43 |   |
| PV-25 | tls-and-protocols.md §12 | ADR-021 | ADR-021 |   | ASM-46 | WBS-0.44 |   |
| PV-26 | tls-and-protocols.md §12 | ADR-022 | ADR-022 |   | ASM-47 | WBS-0.45 |   |
| PV-27 | tls-and-protocols.md §12 | ADR-027 | ADR-027 |   | ASM-48 | WBS-0.46 |   |
| PV-28 | tls-and-protocols.md §12 | ADR-025 | ADR-025 |   | ASM-50, ASM-51 | WBS-J4.1 |   |
| PV-29 | tls-and-protocols.md §12 | ADR-025 | ADR-025 |   | ASM-56 | WBS-J3.2 |   |
| PV-30 | tls-and-protocols.md §12 | ADR-025 | ADR-025 |   |   | WBS-J2.2 |   |
| PV-31 | tls-and-protocols.md §12 | ADR-027 | ADR-027 |   | ASM-59 | WBS-0.47 |   |
| PV-32 | tls-and-protocols.md §12 | ADR-024, ADR-025, ADR-026 | ADR-024, ADR-025, ADR-026 |   | ASM-52 | WBS-0.48 |   |
| PV-33 | tls-and-protocols.md §12 | ADR-023 | ADR-023 |   |   | WBS-0.49 |   |
| PV-34 | tls-and-protocols.md §12 | ADR-020, ADR-023 | ADR-020, ADR-023 |   |   | WBS-0.50 |   |
| PV-35 | tls-and-protocols.md §12 | ADR-022 | ADR-022 |   |   | WBS-0.51 |   |
| PV-36 | tls-and-protocols.md §12 |   |   |   |   | WBS-0.52 |   |
| PV-40 | api-compatibility.md §18 | ADR-043, ADR-050 | ADR-043, ADR-050 |   |   | WBS-0.53 |   |
| PV-41 | api-compatibility.md §18 | ADR-041 | ADR-041 |   |   | WBS-0.54, WBS-6.13 |   |
| PV-42 | api-compatibility.md §18 | ADR-040, ADR-042 | ADR-040, ADR-042 |   |   | WBS-0.55, WBS-5.24 |   |
| PV-43 | api-compatibility.md §18 | ADR-042 | ADR-042 |   |   | WBS-0.56, WBS-0.101 |   |
| PV-44 | api-compatibility.md §18 | ADR-044 | ADR-044 |   |   | WBS-0.57 |   |
| PV-45 | api-compatibility.md §18 | ADR-045 | ADR-045 |   |   | WBS-0.58, WBS-5.19 |   |
| PV-46 | api-compatibility.md §18 | ADR-046 | ADR-046 |   |   | WBS-0.59 |   |
| PV-47 | api-compatibility.md §18 | ADR-047 | ADR-047 |   |   | WBS-0.60 |   |
| PV-48 | api-compatibility.md §18 | ADR-043 | ADR-043 |   |   | WBS-0.61 |   |
| PV-49 | api-compatibility.md §18 | ADR-048 | ADR-048 |   | ASM-22 | WBS-0.62 |   |
| PV-50 | api-compatibility.md §18 | ADR-049 | ADR-049 |   |   | WBS-0.63 |   |
| PV-51 | api-compatibility.md §18 |   |   |   |   | WBS-0.89, WBS-4.12, WBS-4.14, WBS-6.8 |   |
| PV-52 | api-compatibility.md §18 | ADR-050 | ADR-050 |   | ASM-35 | WBS-0.100 |   |

- Pre-Verification items without tasks (0): None
- Pre-Verification items with design doc vs. ADR mismatch (0): None

### 4.2 Assumptions

| Assumption | Document | Linked PVs (Design Doc) | Verification Tasks | Gaps |
|------------|----------|-------------------------|--------------------|------|
| ASM-01 | runtime.md | PV-09 | WBS-0.16, WBS-0.32, WBS-1.22 |   |
| ASM-02 | runtime.md |   | WBS-0.32 |   |
| ASM-03 | runtime.md |   | WBS-0.5 |   |
| ASM-04 | runtime.md | PV-08 | WBS-0.31 |   |
| ASM-05 | runtime.md |   | WBS-1.3 |   |
| ASM-06 | runtime.md |   | WBS-1.3 |   |
| ASM-07 | runtime.md |   | WBS-0.1, WBS-1.4, WBS-1.13 |   |
| ASM-08 | runtime.md |   | WBS-1.2 |   |
| ASM-09 | runtime.md |   | WBS-0.25 |   |
| ASM-10 | runtime.md | PV-04 | WBS-0.3, WBS-0.27 |   |
| ASM-11 | runtime.md |   | WBS-0.1, WBS-1.18 |   |
| ASM-12 | runtime.md | PV-07 | WBS-0.30 |   |
| ASM-13 | runtime.md |   | WBS-0.85, WBS-0.86 |   |
| ASM-14 | runtime.md | PV-10 | WBS-0.33 |   |
| ASM-15 | runtime.md | PV-08 | WBS-0.31 |   |
| ASM-16 | runtime.md | PV-07 | WBS-0.30 |   |
| ASM-17 | runtime.md | PV-09 | WBS-0.32, WBS-0.98 |   |
| ASM-18 | runtime.md |   | WBS-0.29 |   |
| ASM-19 | runtime.md | PV-09 | WBS-0.32, WBS-1.22 |   |
| ASM-100 | runtime.md | PV-13, PV-22 | WBS-0.36, WBS-0.41, WBS-0.64 |   |
| ASM-101 | runtime.md | PV-09, PV-14 | WBS-0.32, WBS-0.37, WBS-0.54, WBS-1.22 |   |
| ASM-20 | api-migration.md |   | WBS-0.55, WBS-0.85 |   |
| ASM-21 | api-migration.md |   | WBS-0.55 |   |
| ASM-22 | api-migration.md | PV-49 | WBS-0.62, WBS-4.13 |   |
| ASM-23 | api-migration.md |   | WBS-0.57 |   |
| ASM-24 | api-migration.md |   | WBS-0.55, WBS-0.85, WBS-0.101 |   |
| ASM-25 | api-migration.md |   | WBS-0.85, WBS-4.13 |   |
| ASM-26 | api-migration.md |   | WBS-0.85 |   |
| ASM-27 | api-migration.md |   | WBS-0.77, WBS-5.21 |   |
| ASM-28 | api-migration.md |   | WBS-0.3, WBS-0.88, WBS-5.18, WBS-6.4, WBS-6.5, WBS-6.6, WBS-6.7, WBS-6.8, WBS-6.9, WBS-6.10, WBS-6.11 |   |
| ASM-29 | api-migration.md |   | WBS-0.85 |   |
| ASM-30 | api-migration.md |   | WBS-0.85, WBS-0.89, WBS-J3.1, WBS-J3.5 |   |
| ASM-31 | api-migration.md |   | WBS-0.54, WBS-6.13 |   |
| ASM-32 | api-migration.md |   | WBS-0.58 |   |
| ASM-33 | api-migration.md |   | WBS-0.14, WBS-0.15, WBS-1.16, WBS-4.4 |   |
| ASM-34 | api-migration.md |   | WBS-0.85, WBS-5.15 |   |
| ASM-35 | api-migration.md | PV-52 | WBS-0.100 |   |
| ASM-40 | tls-protocol-security.md | PV-20 | WBS-0.39 |   |
| ASM-41 | tls-protocol-security.md | PV-21 | WBS-0.40 |   |
| ASM-42 | tls-protocol-security.md |   | WBS-0.40 |   |
| ASM-43 | tls-protocol-security.md |   | WBS-0.7 |   |
| ASM-44 | tls-protocol-security.md | PV-23 | WBS-0.42 |   |
| ASM-45 | tls-protocol-security.md | PV-24 | WBS-0.43 |   |
| ASM-46 | tls-protocol-security.md | PV-25 | WBS-0.44 |   |
| ASM-47 | tls-protocol-security.md | PV-26 | WBS-0.45, WBS-2.4 |   |
| ASM-48 | tls-protocol-security.md | PV-27 | WBS-0.46 |   |
| ASM-49 | tls-protocol-security.md | PV-24 | WBS-0.43 |   |
| ASM-50 | tls-protocol-security.md | PV-28 | WBS-J4.1 |   |
| ASM-51 | tls-protocol-security.md | PV-28 | WBS-J4.1 |   |
| ASM-52 | tls-protocol-security.md | PV-32 | WBS-0.48 |   |
| ASM-53 | tls-protocol-security.md |   | WBS-0.3, WBS-0.85 |   |
| ASM-54 | tls-protocol-security.md |   | WBS-0.19 |   |
| ASM-55 | tls-protocol-security.md |   | WBS-0.1 |   |
| ASM-56 | tls-protocol-security.md | PV-29 | WBS-J3.2 |   |
| ASM-57 | tls-protocol-security.md | PV-22 | WBS-0.41 |   |
| ASM-58 | tls-protocol-security.md |   | WBS-0.78 |   |
| ASM-59 | tls-protocol-security.md | PV-31 | WBS-0.47, WBS-0.69 |   |
| ASM-80 | tls-protocol-security.md |   | WBS-J3.1, WBS-J3.2 |   |
| ASM-81 | tls-protocol-security.md |   | WBS-J2.1, WBS-J2.2 |   |
| ASM-82 | tls-protocol-security.md |   | WBS-0.46 |   |
| ASM-83 | tls-protocol-security.md |   | WBS-0.20, WBS-0.36, WBS-0.50 |   |
| ASM-84 | tls-protocol-security.md |   | WBS-0.36, WBS-0.41 |   |
| ASM-85 | tls-protocol-security.md |   | WBS-0.18, WBS-0.99 |   |
| ASM-60 | testability-build.md |   | WBS-0.1, WBS-0.11 |   |
| ASM-61 | testability-build.md |   | WBS-0.76 |   |
| ASM-62 | testability-build.md |   | WBS-0.13 |   |
| ASM-63 | testability-build.md |   | WBS-0.5, WBS-0.13, WBS-1.19 |   |
| ASM-64 | testability-build.md |   | WBS-0.59 |   |
| ASM-65 | testability-build.md |   | WBS-3.10, WBS-5.3 |   |
| ASM-66 | testability-build.md |   | WBS-0.2 |   |
| ASM-67 | testability-build.md |   | WBS-0.2 |   |
| ASM-68 | testability-build.md |   | WBS-0.71, WBS-J2.1 |   |
| ASM-69 | testability-build.md | PV-05 | WBS-0.28 |   |
| ASM-70 | testability-build.md |   | WBS-0.11 |   |
| ASM-71 | testability-build.md |   | WBS-0.10 |   |
| ASM-72 | testability-build.md |   | WBS-1.18, WBS-5.14 |   |
| ASM-73 | testability-build.md |   | WBS-0.80 |   |
| ASM-74 | testability-build.md |   | WBS-5.5 |   |
| ASM-75 | testability-build.md |   | WBS-0.71 |   |

- Assumptions without verification tasks (0): None

## 5. Table 4: Task Count and Effort by Phase (Person-Weeks)

Sums of lower and upper effort bounds from `wbs.md`. Estimation assumptions are documented in `roadmap.md` §9.

| Phase | Tasks | Effort Min Sum | Effort Max Sum | "No basis (provisional)" Tasks | "New" Tasks |
|-------|------:|---------------:|---------------:|-------------------------------:|------------:|
| Phase 0 | 103 | 49.4 | 116.8 | 17 | 85 |
| Phase 1 | 23 | 41.9 | 94 | 20 | 23 |
| Phase 2 | 9 | 18.2 | 44 | 7 | 9 |
| Phase 3 | 12 | 20.4 | 53.3 | 3 | 12 |
| Phase 4 | 15 | 19.5 | 47.5 | 13 | 12 |
| Phase 5 | 25 | 11.5 | 31.8 | 7 | 24 |
| Phase 6 | 17 | 10 | 30.2 | 5 | 17 |
| Phase J1 | 4 | 4.6 | 14.1 | 2 | 4 |
| Phase J2 | 4 | 9.6 | 24.3 | 2 | 4 |
| Phase J3 | 5 | 8.1 | 23.8 | 3 | 5 |
| Phase J4 | 3 | 4.1 | 10.8 | 2 | 3 |
| Total | 220 | 197.3 | 490.6 | 81 | 198 |
| Total (Phases 0-6, excl. post-decision) | 204 | 170.9 | 417.6 | 72 | 182 |

## 6. Table 5: Critical Path

Longest effort chain following `wbs.md` "Predecessors". Lower bounds are summed with lower bounds, upper with upper. Represents minimum elapsed effort assuming one engineer per task and unlimited parallelism across independent branches; external wait times are excluded.

| Basis | Chain Effort (PW) | Chain |
|-------|------------------:|-------|
| Min | 47.1 | WBS-0.1 → WBS-0.9 → WBS-0.10 → WBS-0.24 → WBS-0.29 → WBS-0.41 → WBS-0.36 → WBS-0.5 → WBS-1.1 → WBS-1.5 → WBS-1.2 → WBS-1.6 → WBS-1.9 → WBS-2.2 → WBS-2.8 → WBS-2.9 → WBS-4.1 → WBS-4.3 → WBS-4.6 → WBS-4.9 → WBS-4.14 → WBS-4.12 → WBS-5.14 → WBS-5.25 → WBS-5.16 → WBS-5.18 → WBS-6.1 → WBS-6.4 → WBS-6.5 → WBS-6.7 → WBS-6.8 → WBS-6.9 → WBS-6.10 → WBS-6.15 |
| Max | 110.8 | WBS-0.1 → WBS-0.9 → WBS-0.10 → WBS-0.24 → WBS-0.29 → WBS-0.41 → WBS-0.36 → WBS-0.5 → WBS-1.1 → WBS-1.5 → WBS-1.2 → WBS-1.6 → WBS-1.9 → WBS-2.2 → WBS-2.8 → WBS-2.9 → WBS-4.1 → WBS-4.3 → WBS-4.6 → WBS-4.9 → WBS-4.14 → WBS-4.12 → WBS-5.14 → WBS-5.25 → WBS-5.16 → WBS-5.18 → WBS-6.1 → WBS-6.4 → WBS-6.5 → WBS-6.7 → WBS-6.8 → WBS-6.9 → WBS-6.10 → WBS-6.15 |

| Milestone | Min Effort | Max Effort |
|-----------|-----------:|-----------:|
| WBS-0.8 | 7 | 14.9 |
| WBS-1.20 | 27.3 | 60.1 |
| WBS-2.9 | 28.4 | 64.6 |
| WBS-3.12 | 32.4 | 76.1 |
| WBS-4.12 | 38.3 | 87.6 |
| WBS-5.16 | 39.9 | 91.9 |
| WBS-6.15 | 47.1 | 110.8 |

### 6.1 Tasks Without Successors

Tasks that do not appear in any other task's "Predecessors" column. If a confirmation or decision-prep task appears here, no downstream task may be consuming its output (V2-E-06). Terminal tasks (archiving, decision points, conditional tasks) are expected to appear here.

| Task | Name |
|------|------|
| WBS-0.16 | Propose U1~U7 to `thread_system` |
| WBS-5.22 | Bind-Default Change Deprecation Release (Condition |
| WBS-6.13 | Expanded Audit Scope on `PV-14` Failure (Condition |
| WBS-6.14 | Legacy Repository Security Fixes (Conditional) |
| WBS-6.16 | Deferred Archival Re-Evaluation (Conditional) |
| WBS-J1.3 | J-1 Work Package |
| WBS-J2.4 | J-2 Work Package |
| WBS-J3.2 | PV-29 OpenSSL QUIC Loop Driving (Conditional) |
| WBS-J3.4 | J-3 Work Package |
| WBS-J4.3 | J-4 Work Package |

## 7. ADR List and Status

| ADR | Title | Status | PVs in Pre-Verification Section |
|-----|-------|--------|---------------------------------|
| ADR-001 | Multiplexing Backends and Their Abstraction | Proposed (2026-12-06, Revision | PV-01, PV-07, PV-08 |
| ADR-002 | Thread Model, Callback Execution Thread, and Per-C | Proposed (2026-12-06, Revision | PV-02 |
| ADR-003 | Shutdown and Cancellation Semantics, and Blocking  | Proposed (2026-12-06, Revision | PV-03, PV-09, PV-14 |
| ADR-004 | Handle Lifetime and Stale-Event Defense for Closed | Proposed (2026-12-06) | PV-01, PV-07, PV-08 |
| ADR-005 | Buffer Ownership, Send/Receive Shape, and Single W | Proposed (2026-12-06, Revision | PV-04, PV-13 |
| ADR-006 | Limits, Backpressure Mechanisms, and Limit-Reached | Proposed (2026-12-06, Revision | PV-02, PV-13 |
| ADR-007 | Timer Data Structure, Clock Injection, and Per-Con | Proposed (2026-12-06, Revision | PV-10, PV-11 |
| ADR-008 | Name Resolution | Proposed (2026-12-06, Revision | PV-09 |
| ADR-009 | Scope of `thread_system` Usage, Executor Integrati | Proposed (2026-12-07, Rev 6 —  | PV-09, PV-14 |
| ADR-010 | Completion Delivery Form (Callbacks, Futures, Coro | Proposed (2026-12-06) | PV-05 |
| ADR-011 | Test Seams: Socket Layer Placement, Step Driving,  | Proposed (2026-12-06, Rev 5) | PV-01, PV-06, PV-13, PV-15 |
| ADR-012 | Observability: Where to Place Logging, Metrics, an | Proposed (2026-12-06, Revision | PV-12 |
| ADR-020 | TLS Coupling Model, Backend Abstraction, and Opera | Proposed (2026-12-06, Revision | PV-20, PV-21, PV-22, PV-34 |
| ADR-021 | Minimum OpenSSL Version and Cross-Version Branchin | Proposed (2026-12-06) | PV-25 |
| ADR-022 | TLS Policy and Secure Defaults: Minimum Version, V | Proposed (2026-12-06, Revision | PV-23, PV-24, PV-26, PV-35 |
| ADR-023 | Bind Address Defaults, Limits Configuration Surfac | Proposed (2026-12-06, Rev 5) | PV-33, PV-34 |
| ADR-024 | Protocol Layer Structure: Sans-I/O Core, Limit Enf | Proposed (2026-12-06, Rev 1) | PV-32 |
| ADR-025 | Protocol Scope and Implementation Strategy: In-Hou | Proposed (2026-12-06, Rev 4) | PV-28, PV-29, PV-30, PV-32 |
| ADR-026 | Protocol Detail Policies: Oversized HTTP/2 Field B | Proposed (2026-12-06) | PV-32 |
| ADR-027 | Secrets and Cryptographic Randomness: Key Material | Proposed (2026-12-06) | PV-27, PV-31 |
| ADR-028 | Protocol Adoption: HTTP/2, gRPC, QUIC, and HTTP/3  | Accepted (2026-12-10) |   |
| ADR-040 | Compatibility Baseline and Levels, Classification  | Proposed (2026-12-07, Revision | PV-42 |
| ADR-041 | Runtime, Execution Environment, and Runtime Inject | Proposed (2026-12-06, Revision | PV-41 |
| ADR-042 | Facade Return Types, Start Rules, and Synchronous  | Proposed (2026-12-06, Revision | PV-42, PV-43 |
| ADR-043 | Public Callback Contract: Threading and Ordering,  | Proposed (2026-12-06, Revision | PV-40, PV-48 |
| ADR-044 | Public Send Contract: Saturation Errors, Preventin | Proposed (2026-12-06, Revision | PV-44 |
| ADR-045 | Header Paths, Namespaces, Package Names, and Coexi | Proposed (2026-12-06, Revision | PV-45 |
| ADR-046 | Distribution Format, ABI Policy, and Public Scope  | Proposed (2026-12-06, Revision | PV-46 |
| ADR-047 | External Socket Adoption Entry Point and Handling  | Proposed (2026-12-06, Revision | PV-47 |
| ADR-048 | Error Value System: `std::error_code` in Callbacks | Proposed (2026-12-06, Revision | PV-49 |
| ADR-049 | Public Blocking Rules, `wait_for_stop` Return Type | Proposed (2026-12-06, Revision | PV-50 |
| ADR-050 | Security-Facing Public Surface: Control Markers on | Proposed (2026-12-06, Revision | PV-40, PV-52 |

## 8. Warnings

None.

## 9. Note: Non-REQ Rows in ADR Requirement Tables

Rows describing non-requirement criteria (performance, operations, consumer compatibility, etc.). Not an error; excluded from requirement-to-decision mapping.

| File | Line | First Cell |
|------|-----:|------------|
| `docs/design/plan/architecture/adr/adr-002-thread-model.md` | 72 | `ASM-09` |
| `docs/design/plan/architecture/adr/adr-005-buffer-ownership-write-path.md` | 102 | Performance |
| `docs/design/plan/architecture/adr/adr-006-limits-and-backpressure.md` | 181 | Legacy contract "May block if send queue is full"  |
| `docs/design/plan/architecture/adr/adr-009-thread-system-integration-exceptions.md` | 310 | Project premise (D9, recommendation awaiting user  |
| `docs/design/plan/architecture/adr/adr-009-thread-system-integration-exceptions.md` | 323 | Legacy pool injection API (`R1-C93`, `R1-C95`) |
| `docs/design/plan/architecture/adr/adr-012-observability.md` | 69 | (`TH-59` log forging, no requirement) |
| `docs/design/plan/architecture/adr/adr-020-tls-coupling-and-engine.md` | 176 | Performance |
| `docs/design/plan/architecture/adr/adr-020-tls-coupling-and-engine.md` | 177 | `ASM-43` (kTLS) |
| `docs/design/plan/architecture/adr/adr-021-openssl-minimum-version.md` | 77 | Operations |
| `docs/design/plan/architecture/adr/adr-023-bind-defaults-and-limits-surface.md` | 143 | `ASM-54` |
| `docs/design/plan/architecture/adr/adr-024-protocol-layer-structure.md` | 164 | Performance |
| `docs/design/plan/architecture/adr/adr-024-protocol-layer-structure.md` | 165 | `ASM-52` |
| `docs/design/plan/architecture/adr/adr-025-protocol-scope-and-implementation.md` | 116 | Conditional requirements in Sections 2.10–2.15 |
| `docs/design/plan/architecture/adr/adr-025-protocol-scope-and-implementation.md` | 121 | HTTP/1.1 client |
| `docs/design/plan/architecture/adr/adr-025-protocol-scope-and-implementation.md` | 122 | Consumer compatibility |
| `docs/design/plan/architecture/adr/adr-026-protocol-detail-policies.md` | 91 | Interoperability |
| `docs/design/plan/architecture/adr/adr-027-secrets-random-and-keylog.md` | 95 | X-08 |
| `docs/design/plan/architecture/adr/adr-027-secrets-random-and-keylog.md` | 96 | X-09 (FIPS) |
| `docs/design/plan/architecture/adr/adr-027-secrets-random-and-keylog.md` | 97 | Operations |
| `docs/design/plan/architecture/adr/adr-040-compat-baseline-and-levels.md` | 125 | D5 |
| `docs/design/plan/architecture/adr/adr-041-legacy-runtime-and-execution-env.md` | 193 | Section 15.2 item 7 (a)–(e) |
| `docs/design/plan/architecture/adr/adr-042-facade-return-start-sync.md` | 102 | Direct `shared_ptr` usage by three consumers (`R4- |
| `docs/design/plan/architecture/adr/adr-043-callback-contract.md` | 159 | Silent failure in `R4-C96` |
| `docs/design/plan/architecture/adr/adr-044-send-contract.md` | 125 | `ASM-23` |
| `docs/design/plan/architecture/adr/adr-045-names-headers-packages-coexistence.md` | 118 | Consumer CMake files |
| `docs/design/plan/architecture/adr/adr-046-distribution-and-abi.md` | 118 | Consumer filename-based linking |
| `docs/design/plan/architecture/adr/adr-047-socket-adoption-and-pool-injection.md` | 116 | `pacs_bridge` asio socket path |
| `docs/design/plan/architecture/adr/adr-048-error-values.md` | 158 | `ASM-22` |
| `docs/design/plan/architecture/adr/adr-050-security-facing-config-surface.md` | 145 | (`TH-59` log forging, no requirement) |

## 10. Low-Confidence Areas

- Requirement -> Decision mapping relies strictly on table rows and ID notation. It does not verify whether an ADR body truly satisfies a requirement; "Satisfied" judgments reflect the ADR author's own assessment.
- Range rows grouping multiple requirements in design doc trace tables are counted separately as `(Rng)`. Decision-point notes on range rows cannot be attributed to a specific requirement, so partially deferred requirements in a range row may remain classified as "Range/Tension/N/A Only" or "Assigned".
- "Deferred" detection relies on keywords (J-n, Decision Point, Pre-Decision, Deferred) and whether all linked tests are Deferred. Alternative phrasing in an ADR judgment cell will be missed.
- Counting "Assigned" (single-requirement design rows) as a decision is a policy choice: it records that a design owner assigned the requirement to a decision slot, not that an ADR verified satisfaction.
- The not-run test check treats layer names in CI matrix cells (e.g. "INT (excluding T items)") as covering the whole layer, so partial omissions such as excluded subsets are not flagged.
- Mapping §2.1 and §2.1a limit table rows to `REQ-SEC-04` relies on header wording.
- The Test column checks linkage only; it does not verify that linked tests cover every edge case of a requirement (Test Plan §13 item 10).
- The Task column reads only `wbs.md` "Related IDs"; authors are responsible for ensuring listed IDs are genuinely related to the task.
- The critical path sums effort, not calendar duration. See `roadmap.md` §13 for confidence levels on effort estimates.
- ID expansion rules (shorthand numbers, `~` ranges) could misinterpret unrelated numeric expressions. Cross-check §8 warnings against source documents if anything looks suspicious.

## Revision History

| Date | Summary |
|------|---------|
| 2026-12-06 | Initial script implementation: Tables 1-5, warnings, and reference notes |
| 2026-12-06 | Second-pass review Decision J10: decision kinds (Satisfied, Deferred, Assigned, Range/Tension/N/A Only, Out of Scope Only, Empty) and strict gaps, test kinds (Enabled, Audit Only, Deferred Only), not-run test check (§4.2 matrix cross-check), row-wide "Out of Scope" detection, cycle check including WBS IDs in Details, and no-successor task list |
| 2026-12-06 | Decision J12: parse "- Kind: Process Requirement" in requirement documents as a separate decision kind excluded from gaps |
| 2026-12-07 | Integrated `docs/design/plan/issues/` (`ISS-nnn`) <-> `WBS` 1:1 mapping and `TST-*` linkage checks into summary and warnings |
