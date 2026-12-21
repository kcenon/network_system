---
doc_id: "NET-PROJ-009"
doc_title: "Roadmap"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "PROJ"
---

# Roadmap

## 0. How to Read This Document

- This document defines the stages, ordering and dependencies, per-stage exit criteria, decision points, critical path, and when user decisions are required. Individual tasks live in `wbs.md`, risks in `risks.md`, and traceability in `traceability.md`.
- Calendar dates are not used. Ordering is expressed solely through predecessor relationships. Effort is given as ranges in person-weeks (1 person working for 1 week).
- Stage numbers are not strict execution order. Stage 3's I/O-free cores can run in parallel with Stage 1. Parallelizable work is listed in Section 3.
- Stage names match those used by the Migration Lead (`migration.md`).
- This document defines no new global identifiers. Decision points `P-0`~`P-6` are local reference names within this document, while `J-1`~`J-4` belong to ADR-025. Triggers and default conclusions for `J-1`~`J-4` are owned by ADR-025 and referenced from this document (Round 2 review Decision J7).
- Similar-looking identifiers: `U-1`~`U-11` (and `U-12`~`U-14`) are user decisions from Security Plan Section 9, whereas `U1`~`U7` (no hyphen) are upstream `thread_system` change proposals from ADR-009. `K-01`~`K-21` are CI matrix slots from Test Plan Section 4.2 (Round 2 review V2-E-23; the document-wide namespace table was handed off to the main session).
- Statements not derived from research or design documents are marked "judgment" with their rationale.

## 1. Stage Overview

| Stage | Name | Goal | Tasks | Exit Gate |
|-------|------|------|-------|-----------|
| 0 | Preparation and Pre-Verification | User decisions, pre-verifications (PV), supplemental research, upstream change requests, repo and CI skeleton, ADR adoption | `WBS-0.1`~`WBS-0.103` | P-0 (decisions), P-1 (skeleton and provisional values), P-2 (runtime ADR adoption), P-3 partial (TLS & protocol ADR adoption), P-4 partial (API freeze candidate) |
| 1 | Runtime Core | `asio`-free multiplexing, event loop, timers, send queue, execution environment, resolver | `WBS-1.1`~`WBS-1.23` | Test Plan Section 11.2 "Runtime Core" unit |
| 2 | TLS | BIO pair transform layer, policy compiler, `ossl_compat`, secrets and CSPRNG | `WBS-2.1`~`WBS-2.9` | Section 11.2 "TLS" unit |
| 3 | Protocols | HTTP/1.1 parser/serializer/client, WebSocket core and adapters | `WBS-3.1`~`WBS-3.12` | Section 11.2 "Protocols" unit |
| 4 | Compatibility Layer and Public API | Facade, legacy-style path, public interfaces, error values, control markers, package coexistence, migration guide | `WBS-4.1`~`WBS-4.15` | Section 11.2 "Compatibility" unit |
| 5 | Release Preparation | Gates G-1~G-11, `SECURITY.md`, SBOM and signing, first release | `WBS-5.1`~`WBS-5.25` | P-5 (first release) |
| 6 | Migration | Consumer migration, legacy module archival | `WBS-6.1`~`WBS-6.17` | Section 11.2 "Migration" unit and `migration.md` Section 4.3, P-6 (archival) |
| J1~J4 | Post-Decision Points | J-1 HTTP server & compression, J-2 HTTP/2 & gRPC, J-3 QUIC, J-4 DTLS | `WBS-J1.1`~`WBS-J4.3` | New ADR recording the decision outcome (Open, Exclude, Defer) (ADR-025 Section 3) |

## 2. Per-Stage Entry Criteria, Deliverables, and Exit Criteria

Test ID lists in the exit criteria follow `plan/test/test-plan.md` Section 11.2 verbatim. All units are subject to the common rules in Section 11.1 (passing PR jobs `K-01`~`K-08` and 7 consecutive passing nightly runs). "7 nightly runs" is a provisional value in the Test Plan to be finalized by `WBS-0.22`.

### 2.1 Stage 0: Preparation and Pre-Verification

- Goal: lock down hard-to-reverse decisions before implementation (Conventions Section 6 item 4); assemble user decisions, finalized provisional values, and upstream change requests that implementation depends on.
- Entry criteria: none.
- Deliverables: decision records (`D1`~`D11`, `U-1`~`U-11`, Requirements Section 5), repository and CI skeleton, 41 PV reports (`PV-28`~`PV-30` belong to Stage J), research claims (10 supplemental items), upstream issues, finalized provisional-value table, ADR adoption records.
- Exit criteria (Stage 0 does not finish all at once; it is gated by bundle):
  - P-0: decision records for `WBS-0.1`~`WBS-0.3` are confirmed (2026-12-07). Initial confirmation of `D9` (upstream extension investigation first), `D10` and `D11` (recommendations confirmed), and `U-1`~`U-14` is complete; only secondary post-PV confirmations (`WBS-0.91`~`0.93`) remain.
  - P-1: `WBS-0.9`~`WBS-0.13` are complete. `WBS-0.17` (write-stall deadline) and `WBS-0.18` (valueless rows) are complete. `WBS-0.22` is complete.
  - P-2: runtime PVs (`PV-01`~`PV-15`) are complete and ADRs in `WBS-0.5` and `WBS-0.6` are "Accepted". D9 confirmation (`WBS-0.91`) is complete. Post-prototype re-estimation (`WBS-0.96`) is complete, and if the re-estimated upper bound exceeds the pre-re-estimation upper bound, D2 and D4 have been re-confirmed with the user.
  - P-3 (partial entry for Stages 2 and 3): for TLS, TLS PVs (`PV-20`~`PV-27`, `PV-31`, `PV-33`~`PV-36`) are complete, ADRs in `WBS-0.7` are "Accepted", and U-1 and U-3 are confirmed (`WBS-0.93`). For Protocols, `PV-32` is complete, U-8 is confirmed, and ADRs in `WBS-0.94` are "Accepted".
  - P-4 (partial entry for Stage 4): API PVs (`PV-40`~`PV-52`) are complete, D10 and D11 are confirmed (`WBS-0.92`), ADRs in `WBS-0.8` are "Accepted", and the public header freeze candidate exists.
- Stop / Pivot: if any PV yields a "decision-changing outcome", keep the affected ADR in "Proposed" status and return it to the Design Lead. Implementation stages wait for that ADR's adoption (Section 6).

### 2.2 Stage 1: Runtime Core

- Goal: deliver connections, send/receive, timers, stop semantics, and execution environment across three OSes and the simulation backend without `asio`.
- Entry criteria: P-1, P-2.
- Deliverables: core, backend, and integration target code, contract test suite, simulation backend.
- Exit criteria (Section 11.2 "Runtime Core"): `TST-UNIT-01`~`TST-UNIT-03`, all CON, all FLT, `TST-SIM-01`~`TST-SIM-19`, `TST-SIM-31`, `TST-SIM-32`, `TST-INT-01`~`TST-INT-17`, `TST-INT-28`, `TST-LIFE-01`~`TST-LIFE-09`, `TST-SEC-03`, `TST-SEC-04`, `TST-BLD-01`, `03`, `06`~`09`, `11`, `12`, results of `PV-01`~`03`, `06`, `09`, `TST-PERF-01`, `TST-FLT-09`. Additionally, if `PV-14` passed, `TST-LIFE-11` and `TST-LIFE-12` (`WBS-1.11`).
- Stop / Pivot: if `TST-PERF-01` fails on one platform, revisit ADR-001 for that backend. If the Runtime Core stage gate (`WBS-1.20`) fails, hold Stage 2/3 adapters and Stage 4 start, fix each failing item, and re-gate. At every stage gate (`WBS-1.20`, `2.9`, `3.12`, `4.12`, `5.16`), re-run the traceability script and attach its summary line to the gate record (`RISK-18`, `RISK-59`).

### 2.3 Stage 2: TLS

- Goal: deliver a BIO pair transform layer and policy compiler that produce identical verdicts across OpenSSL 3.5, 4.0, and 4.1.
- Entry criteria: TLS portion of P-3 (`PV-13`, `PV-20`~`PV-27`, `PV-31`, `PV-34`~`PV-36`, `WBS-0.7`), plus `WBS-1.7` and `WBS-1.9` (timers and send queue). Full Stage 1 completion is not required (judgment: the transform layer is tested on the simulation backend).
- Deliverables: TLS target code, TLS client harness, "TLS disabled" package.
- Exit criteria (Section 11.2 "TLS"): `TST-SIM-20`~`TST-SIM-28`, `TST-SIM-33`, `TST-INT-18`~`TST-INT-27`, `TST-INT-31`, `TST-INT-32`, `TST-SEC-10`, `TST-FUZ-09`, `TST-CNF-03`, `TST-CNF-04`, `TST-IOP-01`, `TST-IOP-03`, `TST-SEC-08`, `TST-BLD-04`, `05`, `15` passing across all three OpenSSL versions; results of `PV-20`~`PV-27`; `tlsfuzzer` results.
- Stop / Pivot: if a failure occurs on only one OpenSSL version, isolate it in `ossl_compat`; if it cannot be isolated, revisit ADR-021 (minimum version).

### 2.4 Stage 3: Protocols

- Goal: implement HTTP/1.1 client and WebSocket (client and server) as I/O-free cores plus adapters.
- Entry criteria: cores (`WBS-3.1`~`3.3`, `3.5`~`3.8`) require only the Protocols portion of P-3 (`PV-32`, U-8, `WBS-0.94`). They do not wait for TLS pre-verifications (Adoption Bundle C was split into TLS and Protocols, Round 2 review V2-E-05). Exception: the frame codec (`WBS-3.6`) waits for masking-key CSPRNG (`WBS-2.6`). Adapters (`WBS-3.4`, `3.9`) require Stage 1 completion (`WBS-1.20`) and `WBS-2.2`.
- Deliverables: seven cores, two adapters, seven fuzz targets with corpora, MUST cross-check job.
- Exit criteria (Section 11.2 "Protocols"): `TST-UNIT-04`~`TST-UNIT-21`, `TST-SIM-29`, `TST-SIM-30`, `TST-FUZ-01`~`TST-FUZ-08`, `TST-CNF-01`, `02`, `05`, `06`, `TST-SEC-01`, `02`, `05`, `06`, `07`, `TST-BLD-10`, 72-hour fuzzing (duration finalized by `WBS-0.22`), Autobahn, `PV-32`.
- Stop / Pivot: if `PV-32` uncovers significantly more unrequested MUSTs than existing requirements, or discovers MUSTs requiring the core to know time directly, re-ask U-8 (in-house implementation) (`RISK-13`).

### 2.5 Stage 4: Compatibility Layer and Public API

- Goal: deliver a public API and migration guide allowing legacy consumers to migrate with source compatibility at the `i_*` level.
- Entry criteria: P-4 (API freeze candidate), Stage 1 passed, Stage 2 passed (`use_ssl` facade), `PV-14` result (legacy-style path).
- Deliverables: facade, legacy-style creation path, public headers and packages, control-linkage job, corpus job, public documentation, behavior change list, migration guide.
- Exit criteria (Section 11.2 "Compatibility"): all API tests, `TST-UNIT-22`, `TST-INT-29`, `30`, `33`, `TST-LIFE-10`, `TST-SEC-09`, `TST-BLD-02`, `13`, `14`, `PV-40`~`PV-52`, Section 9.2 table.
- Stop / Pivot: if the corpus job (`WBS-4.9`) fails on the freeze-candidate headers, revert that change or revisit the compatibility tier classification in ADR-040.

### 2.6 Stage 5: Release Preparation

- Goal: ship the first release.
- Entry criteria: Stages 1~4 passed. Upstream constant integration (`WBS-0.15`) is not an entry criterion for Stage 5, but is a condition of `WBS-5.16`.
- Deliverables: gate configurations, `SECURITY.md`, SBOM / signatures / provenance, release notes, threat model revision, first release tag.
- Exit criteria (P-5): G-1~G-11 all pass (`WBS-5.1`~`5.9`), the `common_system` release containing the five new constants is in dependencies (`api-compatibility.md` Section 19 items 1 and 13), consumer-independent tests from the Section 11.2 "Migration" unit (`TST-PERF-02`~`05`, `TST-PERF-07`, `TST-API-11`, `TST-IOP-02`) pass and `TST-PERF-06` has a recorded result (its criterion is "record only", V2-E-25). No provisional values remain in `REQ-SEC-04`, or any remaining row has user confirmation and a documented known limitation (`WBS-0.19`, Round 2 review V2-E-06).
- Stop / Pivot: if upstream constants are rejected, hold the first release and escalate ADR-048 to a user decision (`RISK-12`).

### 2.7 Stage 6: Migration

- Goal: migrate the 7 code consumers, `dicom_viewer`, and `vcpkg-registry` to the new module, then archive the legacy repository.
- Entry criteria and per-consumer exit criteria are owned by `migration.md` Section 4; this document references that section. The nine entry conditions in Section 4.1 are verified by `WBS-6.1` (Migration Plan Revision 8). Condition 7 is pre-migration re-extraction (`WBS-5.24`, including rebuilding the build table `WBS-5.17`), Condition 8 is the new port applying to vcpkg consumers only (`WBS-5.18`), and Condition 9 is that the legacy-vs-new performance comparison table (`WBS-5.23`) meets the **at-least-equivalent (0% regression allowed, confirmed 2026-12-07)** criterion.
- Deliverables: per-consumer migration records, security defaults inventory table, deprecation decision record. Mapping of `migration.md` Section 16 `W-01`~`W-25` to WBS is in `wbs.md` Section 7.1.
- Exit criteria: every consumer passes Steps 1~5 of `migration.md` Section 4.3 (criteria defined there). Section 11.2 "Migration" unit (all of the above, `TST-IOP-02`, `TST-PERF-02`~`07`, `TST-CHK-01`~`04`, `X-1`~`X-5`, `TST-API-11`). P-6: `TST-CHK-04` passes and `migration.md` Section 11.2 conditions 1~4 are met.
- Stop / Pivot: if a consumer hits a rollback condition in `migration.md` Section 11, pause the next consumer in sequence and determine whether the cause is a compatibility-layer defect (`migration.md` Section 4.2).

### 2.8 Stage J1~J4: Post-Decision Points

Triggers, evaluation inputs, and default conclusions are owned by ADR-025 Section 2 (Revision 4). This document does not restate them and points to that section instead (Decision J7, Round 2 review V2-B-06, V2-B-07). Decision outcomes are recorded in new ADRs (ADR-028 onward) (ADR-025 Section 3).

| Decision Point | ADR-025 Section | Decision Tasks | Work if Opened | Always-Run Post-Decision Work | Relationship to Legacy Repository Archival |
|----------------|-----------------|----------------|----------------|-------------------------------|--------------------------------------------|
| J-1 HTTP/1.1 Server and Compression | Section 2 J-1. Trigger: always opens once `PV-42` results are available. Only if usage exists does Stage 2 evaluation run after ADR-025's "first stage" (runtime, TLS, HTTP/1.1 client, WebSocket—not "Stage 1" of this document) passes tests and `PV-32` completes | `WBS-J1.1`, `WBS-J1.2` | `WBS-J1.3` | `WBS-J1.4` | Predecessor. If no usage exists, closes as Exclude without waiting for the first stage to finish |
| J-2 HTTP/2, gRPC | Section 2 J-2 | `WBS-J2.1`~`WBS-J2.3` | `WBS-J2.4` | None | Unrelated |
| J-3 QUIC | Section 2 J-3. Trigger: `ASM-30` check (always runs). `PV-29` runs only if deployment exists | `WBS-J3.1`, `WBS-J3.3` (`WBS-J3.2` if deployed) | `WBS-J3.4` | `WBS-J3.5` | Predecessor. If no deployment exists, closes as Exclude without prototyping and does not block archival |
| J-4 DTLS | Section 2 J-4 | `WBS-J4.1`, `WBS-J4.2` | `WBS-J4.3` | None | Unrelated |

The conclusions of J-1 and J-3 and their resulting consumer handling (`WBS-J1.4`, `WBS-J3.5`) are predecessors of legacy repository archival (`REQ-MIG-17`, `WBS-6.15`) (`api-compatibility.md` Section 19 item 11).

## 3. Dependencies and Parallelism

### 3.1 Dependency Diagram

![Stage, Pre-Verification, and Decision Point Dependency Diagram](../assets/diagrams/roadmap-dependencies.svg)

### 3.2 Parallelizable Work

| Group | Can Run in Parallel With | Condition |
|-------|--------------------------|-----------|
| API PVs (`PV-40`~`PV-52`) | Runtime PVs, TLS PVs | Needs only the corpus (`WBS-0.55`). Consumer code analysis requires no prototype |
| Most TLS PVs (`PV-20`, `21`, `23`~`27`, `31`, `35`, `36`) | Runtime PVs | Needs only the build skeleton. `PV-22`, `PV-34`, and `PV-13` require the `PV-06` simulation backend |
| Supplemental research (`WBS-0.64`~`0.73`, `WBS-0.90`, `WBS-0.98`, `WBS-0.99`) | All Stage 0 tasks | None. Acts as predecessor to tasks that consume its results |
| Stage 3 cores | Stage 1, Stage 2 | Protocols portion of P-3 (`WBS-0.94`). Only `WBS-3.6` waits for `WBS-2.6` |
| Stage 2 transform layer | Late Stage 1 (`1.10`~`1.20`) | `WBS-1.7`, `WBS-1.9` |
| Stage 5 gate prep (`5.2`, `5.3`, `5.5`, `5.7`, `5.11`) | Stages 3, 4 | CI skeleton |
| Stage J decision inputs | Stages 2~6 | Respective triggers |

## 4. Decision Points

| Point | When | What Is Checked | Resulting Path |
|-------|------|-----------------|----------------|
| P-0 | Start of Stage 0 | User decision records | Any decision differing from recommendations reopens the tasks in Section 5 "Tasks Affected if Changed" |
| P-1 | Before Stage 1 entry | Skeleton, provisional values (especially `REQ-SEC-04` row 38), test pass thresholds | Do not start Stage 1 if values are missing |
| P-2 | Before Stage 1 entry | Runtime PV results, ADR-001~012 adoption, D9 confirmation (`WBS-0.91`), post-prototype re-estimation (`WBS-0.96`) | On decision-changing outcomes, return to design and defer Stage 1 tasks using that ADR. If re-estimated upper bound exceeds pre-re-estimation upper bound, re-confirm scope (D2) and platforms (D4) with the user |
| P-3 | Before Stage 2 & 3 entry | TLS part: TLS PVs, ADR-020~023 & 027 adoption, U-1/U-3/U-14 confirmation. Protocols part: `PV-32`, ADR-024~026 adoption, U-8 confirmation | Same. The two parts are gated independently |
| P-4 | Before Stage 4 entry | API PVs, D10 & D11 confirmation (`WBS-0.92`), ADR-040~050 adoption, public header freeze candidate | Do not start Stage 4 without a freeze candidate |
| P-5 | First release | G-1~G-11, upstream constant release, no unresolved `REQ-SEC-04` provisional values (or user confirmation per row) | Do not cut the first release if any item is missing |
| P-6 | Legacy repository archival | Per-consumer Step 5 records, J-1/J-3 conclusions and consumer handling, notice period | If criteria are unmet, defer archival and record re-evaluation triggers (each new-module minor release, end of end-of-support notice period). On a second deferral, ask the user whether to accept ongoing legacy maintenance costs and keep deferring or exclude remaining paths and archive (`WBS-6.16`, Round 2 review V2-E-15) |
| J-1~J-4 | ADR-025 Section 2 | ADR-025 Section 2 | ADR-025 Section 2 (Section 2.8 of this document maps tasks only) |

## 5. User Decisions

"Needed By" is the first task that must not start without that decision. "Tentative Baseline" is the option this plan assumes. Recommendations come from their respective source documents.

### 5.1 Scope Decisions D1~D11 (`plan/charter/scope.md` Section 6)

| Decision | Needed By | Tentative Baseline in This Plan | Tasks Affected if Changed |
|----------|-----------|---------------------------------|---------------------------|
| D1 Repository structure | Before `WBS-0.9` | New repository | `WBS-0.9`, `WBS-0.10`, `WBS-4.6` (coexistence as two targets in one repo), `WBS-6.2`, `WBS-6.15` (`migration.md` Section 15) |
| D2 Protocol scope | Before `WBS-0.7` (ADR-025 adoption) | Start with consumer-used protocols; rest behind decision points | Stage J bundles move into Stage 3; `WBS-0.48` (MUST list scope) |
| D3 Minimum OpenSSL version | Before `WBS-0.44` (`PV-25`) | 3.5+ (`ASM-55`) | ADR-021, `WBS-2.1`, `WBS-0.81`, Stage 2 version matrix |
| D4 Windows support tier | Before `WBS-0.11` | Tier 1 (including tests, `ASM-60`) | `WBS-1.4`, `WBS-0.11` (K matrix), `WBS-0.76`, `REQ-BLD-01` conditions |
| D5 Compatibility tier | Before `WBS-0.8` (API freeze) | **Confirmed (2026-12-07, recommendation changed)**: `i_*`-level source compatibility + **concrete-class compatibility adapters provided** | Add concrete-class adapter implementation and tests to Stage 4, `WBS-4.14` |
| D6 Regulated-domain support | Before `WBS-5.8` | **Confirmed (2026-12-07)**: SOUP support (known-anomalies list and verification evidence mandatory) | `WBS-5.8`, `WBS-5.21`, `WBS-0.77`; level of `REQ-MIG-08`, `REQ-MIG-16` |
| D7 Scale | Before `WBS-0.24` (`PV-01` measurement target) | **Confirmed (2026-12-07)**: provisional 10,000 connections, 3 timers per connection (`ASM-11`, finalized via `PV-01`) | `WBS-0.24`, `WBS-0.34`, `WBS-1.18` (`TST-PERF-01`), `WBS-0.41` (memory) |
| D8 Minimum Windows version | Before `WBS-1.4`, `WBS-1.13` | **Confirmed (2026-12-07, recommendation changed)**: **Windows 10/11+** (`ASM-07` raised) | `WBS-1.4`, `WBS-1.13` (async resolver calls), `_WIN32_WINNT=0x0A00` |
| D9 Scope of `thread_system` usage | 1st pass `WBS-0.1` (confirmed). Final boundary after upstream extension investigation & `PV-09` in `WBS-0.91`, before `WBS-0.5` | **Confirmed (2026-12-07, recommendation changed — Option B upstream extension)**: first conduct design investigation to extend `thread_system` itself with I/O multiplexing, timers, and serial executors (ADR-009 option (f)). Fall back to the thin-usage option (`thread_base` + `thread_pool`) if upstream extension is infeasible or rejected | `WBS-0.91`, `WBS-1.10`, ADR-002, ADR-003, ADR-008, ADR-009, `WBS-0.16` |
| D10 Compatibility-layer security defaults | 1st pass `WBS-0.1` (confirmed). 2nd confirmation `WBS-0.92`, before `WBS-0.8` | **Confirmed (2026-12-07)**: compatibility keeps plaintext default and all-interfaces bind (`AR-02`, `AR-04` established); new API requires `transport_security` and explicit bind address | `WBS-4.1`, `WBS-4.5`, `WBS-5.22`, `WBS-6.3`, `migration.md` Section 8 |
| D11 Legacy-style creation path | 1st pass `WBS-0.1` (confirmed). After `PV-14`/`PV-41` in `WBS-0.92`, before `WBS-0.8` and `WBS-1.11` | **Confirmed (2026-12-07)**: per-component execution environment, F1/F3 termination (`AR-10` established), reclamation mechanism included only if `PV-14` passes | `WBS-1.11`, `WBS-4.2`, `WBS-6.13`, `REQ-RT-27` |

D9, D10, and D11 surfaced during design and were recommendations not yet confirmed by the user (Decision J1). Because PV results can change the answers, they are asked twice: the 1st pass (`WBS-0.1`) at Stage 0 start asks whether to proceed on the recommendations, and the 2nd pass (`WBS-0.91`, `WBS-0.92`) confirms after presenting `PV-09` (D9), `PV-14`/`PV-41` (D11), and `PV-42`/`PV-44`/`WBS-0.85` (D10, `ASM-53`). D11 must be presented together with the complexity of the `PV-14` mechanism and the F1/F3 termination paths (`RISK-02`). Because F1/F3 paths can be triggered by remote peers (Threat TH-53, `RISK-63`), `PV-41` completes before public API freeze (`WBS-0.8`). Accepted risks resting on D10 and D11 (`AR-02`, `AR-04`, residual of `TH-53`) take effect only upon confirmation.

Table attached to the D9 question: responsibilities of `thread_system` vs. responsibilities built directly by this module (Decision J2, condensed from Round 2 review V2-E report Section 1.2 against ADR-009).

| Owner | Responsibility | Basis |
|-------|----------------|-------|
| `thread_system` | Container that creates and joins threads (`thread_base`-derived worker running a single loop function once) | ADR-009, `R3-C57` (no wakeup hook → new object per loop) |
| `thread_system` | Pool for blocking work (`getaddrinfo` name resolution, offloading executor), cancellation notification for offloaded tasks (`cancellation_token`) | ADR-009, ADR-008 |
| `thread_system` | Logging/monitoring context (explicit `thread_context` creation, `ASM-17`) | ADR-009 |
| This module | Event loop (wait, wakeup), cross-thread task channel, per-connection serialization, timers and deadlines, send queue & backpressure, internal operation cancellation, stop gate, callback dispatcher, slot table, execution environment, reclamation mechanism (if `PV-14` passes), thread naming | `R3-C98` (no I/O multiplexing), `R3-C45` (no shared timer), `R3-C49` (no same-key serialization), `R3-C59`, ADR-002~004 |

Even if all upstream changes `U1`~`U7` are accepted, the "This module" row does not move to `thread_system` (except under ADR-009 reconsideration condition 4). If `PV-09` fails, even the loop thread container moves to `std::thread`, leaving `thread_system` responsible only for the blocking-work pool. ADR-009 wording was updated per Decision J2 in Core Design Revision 5, and `scope.md` D9 wording was updated by the main session.

### 5.2 Security Decisions U-1~U-11 (`plan/security/security-plan.md` Section 9)

"Needed By" is enforced via WBS predecessors: `WBS-0.2` precedes `WBS-2.3`, `2.5`, `0.8`, `5.7`, and `5.10`, while `WBS-0.93` precedes `WBS-2.6` and `0.94` (Round 2 review V2-E-05).

| Decision | Needed By | Tentative Baseline (Security Plan Recommendation) | Tasks Affected if Changed |
|----------|-----------|---------------------------------------------------|---------------------------|
| U-1 FIPS | Confirm in `WBS-0.93` (after `WBS-0.65`), before `WBS-2.6` | (a)+(b) | ADR-027 (entropy source), `WBS-2.6`, `WBS-2.3` (cipher suites) |
| U-2 Revocation checking | Before `WBS-2.3` | Disabled by default | `WBS-2.3`, `RISK-29` |
| U-3 Reject keylog env var | Confirm in `WBS-0.93` (after `PV-27`), before `WBS-2.6` | Reject | `WBS-2.6`, ADR-027 Section 4-2 |
| U-4 Profiles | Before `WBS-2.3` | Messaging 1.3, Standard 1.2 | `WBS-2.3`, `TST-INT-38` expected values |
| U-5 Ticket key rotation | Before `WBS-2.5` | 7 days | `WBS-2.5` |
| U-6 Legacy repo defect disclosure | Before `WBS-0.87` | (c) Private report after reproduction | `WBS-0.87`, `WBS-6.14` |
| U-7 Compatibility bind | Before `WBS-0.8` (with D10) | Keep all interfaces | `WBS-1.15`, `WBS-5.22` |
| U-8 In-house HTTP & WebSocket | Confirm in `WBS-0.93` (after `PV-32`, `WBS-0.84`, `WBS-0.90`), before `WBS-0.94` and Stage 3 | In-house implementation | All of Stage 3 |
| U-9 | Deleted | - | - |
| U-10 Embargo list | Before `WBS-5.10` | None | `WBS-5.10` |
| U-14 No detection of post-`fork` child usage (TH-58, AR-12) | `WBS-0.93` | (a) Document as unsupported | `REQ-IO-29` public docs; confirmation establishes AR-12 |
| U-12 D11 confirmation (remote peer can terminate process, AR-10) | `WBS-0.92` (same question as D11 confirmation), before `WBS-0.8` and `WBS-1.11` | (a) Accept as recommended | Section 5.1 D11 row; confirmation establishes AR-10 (Security Plan R-23) |
| U-13 D10 confirmation (compat facade opens without TLS on all interfaces, AR-02/AR-04) | `WBS-0.92` (same question as D10 confirmation), before `WBS-0.8` | (a) Accept as recommended | Section 5.1 D10 row; confirmation establishes AR-02/AR-04 (Security Plan R-23) |
| U-11 CRA / FDA status | Before `WBS-5.7`, `WBS-5.10` | Not a manufacturer (`ASM-66`, `ASM-67`) | `WBS-5.7` (SBOM obligation), `WBS-5.10`, `RISK-55` |

### 5.3 Open Questions from Requirements Section 5

All are collected by `WBS-0.3`, which precedes `WBS-0.8`, `0.21`, `1.14`, `5.23`, and `0.88`.

| Question | Needed By | Tentative Baseline (Requirements Document) | Tasks Affected if Changed |
|----------|-----------|--------------------------------------------|---------------------------|
| Does D5 "adapter" include concrete-class adapters? | Before `WBS-0.8` | No | Same as D5 row |
| Are D6 known-anomalies list and verification evidence mandatory? | Before `WBS-5.8` | Yes | Same as D6 row |
| Consumer migration ownership (`ASM-28`) | Before `WBS-0.88` | Each consumer's owner | Owner of Stage 6 effort; if owned by this project, all of `WBS-6.4`~`6.11` belongs to this plan |
| Legacy repository security fixes | Before `WBS-6.14` | `migration.md` Section 10.3 recommendation (d) | `WBS-6.14` |
| Per-`send` completion notification (`ASM-10`) | Before `WBS-0.8`, after `PV-04` | Not needed | ADR-005, ADR-044, `WBS-1.9` |
| Default loop configuration | Before `WBS-0.21` | Single loop (N=1) | `WBS-0.21`, ADR-002 |
| Automatic reconnection | Before `WBS-0.8` | Not provided | If provided, adds Stage 4 tasks (no basis) |
| UDP send blocking | Before `WBS-1.14` | Architecture limit policy (ADR-006) | `WBS-1.14` |
| FIPS | Same as U-1 | Not required | U-1 row |
| Do consumers rely on plaintext / verification disabled (`ASM-53`)? | Before `WBS-0.8` (D10 2nd confirmation) | No | D10 row |
| (Outside Requirements Section 5) Accept in-flight name resolution holding up execution environment destruction (`RISK-03`)? | Before `WBS-4.10` | Accept (OS resolution calls cannot be cancelled; judgment) | `WBS-4.10` public docs; if rejected, return to Design Lead |
| (`testability-build.md` Section 5.4 item 9) Performance regression tolerance vs. legacy module (throughput, latency quantiles, memory) | Before `WBS-5.23` | None (no basis; user decides) | `WBS-5.23` verdict |

## 6. Pre-Verification Ordering and Reopening on Decision-Changing Outcomes

### 6.1 Ordering

PVs supporting hard-to-reverse decisions run first (Conventions Section 6 item 4). ADRs with "High" reversal cost are 001, 002, 003, 005, 010, 011 (socket layer), 040, 041, 042 (item 1), 043 (item 3), 045, 046, 048, 049 (item 2), and 022 (item 8).

| Order | PV | Must Finish By | Reason |
|-------|----|----------------|--------|
| 1 | `PV-01`, `PV-06`, `PV-09` | P-2 | Foundation for other runtime prototypes (ADR-001, 011, 009). `PV-09` can change D9 |
| 2 | `PV-02`, `PV-03`, `PV-04`, `PV-05`, `PV-14`, `PV-15` | P-2 | Hard-to-reverse ADR-002, 003, 005, 010, 011 and D11 |
| 3 | `PV-13`, `PV-22`, `PV-34` | P-2 (ADR-005, 006) and P-3 (ADR-020) | Send reservation formula and `K_max`. Must finish before TLS implementation (Stage 2) |
| 4 | `PV-41`, `PV-42`, `PV-45`, `PV-46`, `PV-48`, `PV-49`, `PV-50` | P-4 (API freeze) | Hard-to-reverse PVs from `api-compatibility.md` Section 18; Section 19 item 2 |
| 5 | `PV-40`, `PV-43`, `PV-44`, `PV-47`, `PV-51`, `PV-52` | P-4. `PV-52` before `WBS-0.8` (ADR-050 Section 4). `PV-51` no later than guide finalization (`WBS-4.14`) and `file_trans_system` migration (`WBS-6.8`) | Section 11.2 "Compatibility" unit requires `PV-40`~`PV-50`. `PV-51` precedes `migration.md` W-06 |
| 6 | `PV-20`, `PV-21`, `PV-23`~`PV-27`, `PV-31`, `PV-35`, `PV-36` | P-3 | TLS ADR adoption |
| 7 | `PV-32` | P-3, before Stage 3 cores | U-8 and ADR-024/025 |
| 8 | `PV-33` | Before `WBS-4.5` | Control marker mechanism |
| 9 | `PV-07`, `PV-08`, `PV-10`, `PV-11`, `PV-12` | P-2 | Low-reversal-cost ADR-004, 007, 012 |
| J | `PV-28`, `PV-29`, `PV-30` | Respective decision points | Only when J-4, J-3, or J-2 opens |

### 6.2 ADRs and Tasks Reopened When Results Change Decisions

"Decision-Changing Outcome" condenses the text from the design documents' pre-verification tables. For `PV-01`, `02`, `03`, `06`, and `13`, which underpin hard-to-reverse decisions, the fallback paths documented in the design docs are included (Round 2 review V2-E-08). "Sum of Reopened WBS Effort" sums the effort columns of those WBS tasks. Because PVs finish before the corresponding implementation tasks (P-2~P-4), this figure represents the size of work whose scope changes rather than discarded rework (judgment). Rework from overturning a decision after implementation is excluded from effort totals (Section 10).

| PV | Decision-Changing Outcome | Reopened ADRs | Reopened WBS | Sum of Reopened WBS Effort (person-weeks) |
|----|---------------------------|---------------|--------------|------------------------------------------:|
| `PV-01` | Readiness backend >=2 copies per receive, IOCP fails `REQ-IO-14`, or IOCP idle memory >4x epoll → Path: revisit ADR-001 option A (common readiness abstraction); if IOCP fails, escalate option E (Windows build-only) to user; if memory exceeds limit, investigate not pre-posting receive buffers (`runtime-architecture.md` Section 13) | ADR-001, 004, 011 | `WBS-1.2`~`1.5` | 12~26 |
| `PV-02` | Model A fails `REQ-RT-21` or consumer races appear at N=4 → Path: Model C; keep default N=1 with guidance (`runtime-architecture.md` Section 13) | ADR-002, 006 | `WBS-1.6`, `WBS-0.21` | 3.7~8 |
| `PV-03` | Another callback runs during pump, stop gate triggers TSan report, or memory access after return → Path: revert caller-driven mode's `REQ-RT-09` (`runtime-architecture.md` Section 16) | ADR-003 | `WBS-1.12`, `WBS-1.10` | 6.7~15 |
| `PV-04` | Ownership-transferring receive needed by multiple consumers; `ASM-10` violated | ADR-005 | `WBS-1.9`, `WBS-4.3` | 5.4~12.5 |
| `PV-05` | Cannot suspend/resume without core changes; tool false positives/negatives | ADR-010 | None (coroutine layer is optional) | - |
| `PV-06` | OS socket calls remain → move into table, or consolidate into platform socket layer if unmovable / Injection tests fail to run → move injection into simulation backend and return that `REQ-RT-19` row to Test Plan / Seed replay fails → inject missing non-determinism source, or narrow deterministic replay scope / Four backends fail same contract tests → revisit dropping `io_backend` simulation layer to keep only `sys_api` and return `REQ-TST-02` unlinked verification / Indirect-call overhead is record-only (ADR-011 Pre-Verification section, `runtime-architecture.md` Section 13) | ADR-011 | `WBS-1.1`, `WBS-1.5` | 6~14.5 |
| `PV-07` | Cannot associate socket with another loop's port | ADR-001, 004 | `WBS-1.4` | 3~6 |
| `PV-08` | fd remains open after `close` EINTR | ADR-001, 004 | `WBS-1.3`, `WBS-1.8` | 3~6 |
| `PV-09` | `ASM-19` false → switch loop thread provider to `std::thread`; `ASM-17` false → switch entire execution environment to `std::thread` (option (e), request U3; ADR-009 Revision 5) | ADR-003, 008, 009 (D9) | `WBS-1.10`, `WBS-1.13`, `WBS-0.16`, `WBS-0.91` | 5.8~13.8 |
| `PV-10` | Clock behavior differs across platforms | ADR-007 | `WBS-1.7` | 2~4.5 |
| `PV-11` | Ratio exceeds 10x | ADR-007 | `WBS-1.7` | 2~4.5 |
| `PV-12` | Exceeds allowed latency | ADR-012 | `WBS-1.17` | 1~2 |
| `PV-13` | `B > C`, legitimate peer hits `K_max`, or `F` cannot be determined → Path: adjust reservation formula, `K_max` headroom, `F` (as configured measured upper bound), `E12`, and receive buffer lower bound (`runtime-architecture.md` Section 13) | ADR-005, 006, 011 | `WBS-1.9`, `WBS-2.2`, `WBS-0.20` | 8.6~21.5 |
| `PV-14` | Missed cycles or false positives → withdraw reclamation mechanism and withdraw `REQ-RT-27` | ADR-003, 009, 041 (D11) | `WBS-1.11`, `WBS-4.2`, `WBS-6.13` | 3.9~9.5 |
| `PV-15` | Query is noisy; external threads appear | ADR-011 | Verdict method of `WBS-1.18`, `WBS-1.10` | 4.9~11.5 |
| `PV-20` | `WANT_*` required after 0 return | ADR-020 | `WBS-2.2` | 5.2~13.5 |
| `PV-21` | Cannot distinguish via `RECEIVED_SHUTDOWN` | ADR-020 | `WBS-2.2` | 5.2~13.5 |
| `PV-22` | Residual `WANT_WRITE`, memory issue, or TLS 1.2 expansion | ADR-020 | `WBS-2.2`, `WBS-0.20` | 5.4~14 |
| `PV-23` | Ticket issued despite disabled configuration | ADR-022 | `WBS-2.5` | 1~2.5 |
| `PV-24` | System config overrides library config | ADR-022 | `WBS-2.3` | 4.7~10.5 |
| `PV-25` | FFDHE remains enabled | ADR-021 | `WBS-2.1` | 1.5~3.5 |
| `PV-26` | No macOS mechanism → CA bundle mandatory | ADR-022 | `WBS-2.4` | 1~2.5 |
| `PV-27` | Undetectable | ADR-027 (U-3) | `WBS-2.6` | 2.2~4.5 |
| `PV-31` | Weak values or silent failure on minimum OS | ADR-027 | `WBS-2.6` | 2.2~4.5 |
| `PV-32` | MUSTs requiring time awareness; many missing MUSTs | ADR-024, 025 (U-8) | Stage 3 | 20.4~53.3 |
| `PV-33` | Many controls cannot be wrapped by a single marker | ADR-023 | `WBS-4.5` | 2.2~5 |
| `PV-34` | Measured > formula; cannot disable chain append | ADR-020, 023 | `WBS-2.2`, `WBS-0.20` | 5.4~14 |
| `PV-35` | Cannot verify via callback → real-time test | ADR-022 | `WBS-2.5` | 1~2.5 |
| `PV-36` | Library-owned MUSTs missing from requirements, or architecture-changing MUSTs | ADR-020, 022 | `WBS-2.7`, `WBS-0.74` | 1.7~5 |
| `PV-40` | Legacy emits notification and consumers rely on it | ADR-043 | `WBS-4.3`, `WBS-4.11` | 3~7 |
| `PV-41` | Release-inside-callback or F3 cycles exist; more threads than legacy | ADR-041 (D11) | `WBS-4.2`, `WBS-0.21` | 1.8~5 |
| `PV-42` | Many pinned SHAs return `shared_ptr` and <=half the lines need edits | ADR-040, 042 | `WBS-4.1`, `WBS-4.9`, J-1 input | 4~9.5 |
| `PV-43` | Repeated `start` behavior differs | ADR-042 | `WBS-4.1` | 2.6~6.5 |
| `PV-44` | Heavy retry usage; no `-Werror` | ADR-044 | `WBS-1.9`, `WBS-4.3` | 5.4~12.5 |
| `PV-45` | Unfixable forward declarations | ADR-045 | `WBS-4.6` | 2~4.5 |
| `PV-46` | No shared usage, no `dlopen` | ADR-046 | `WBS-4.7` | 0.9~2.5 |
| `PV-47` | No exposure | ADR-047 | `WBS-4.8` | 0.9~2.5 |
| `PV-48` | Cannot align by return type alone; cast path fails | ADR-043 | `WBS-4.3` | 2.2~5 |
| `PV-49` | `asio` constant or numeric comparisons exist | ADR-048 | `WBS-4.4`, `WBS-4.14` | 2.2~5.5 |
| `PV-50` | No overrides | ADR-049 | `WBS-4.10` | 1.2~2.5 |
| `PV-51` | Calls relying on blocking occur inside callbacks | None (migration guide) | `WBS-4.14` | 1.2~3 |
| `PV-28`, `29`, `30` | Inputs to respective decision points | ADR-025 | Stage J | - |

## 7. Cross-Check of the 13 Constraints in `api-compatibility.md` Section 19

| Constraint | Enforcing Tasks |
|------------|-----------------|
| 1, 13 First release after `common_system` release containing the five constants | `WBS-0.14`, `WBS-0.15`, `WBS-5.16` |
| 2 Hard-to-reverse PVs before API freeze | `WBS-0.8` (PV tasks as predecessors), `WBS-5.16` |
| 3 One module per target; co-migrate consumers sharing type boundaries | `WBS-0.58`, `WBS-5.19`, `WBS-6.4`~`6.11` ordering |
| 4 Legacy repository receives security and build fixes only | `WBS-6.2` |
| 5 Retention period for deprecated names | `WBS-6.12` |
| 6 Verify "silent" changes before migration | `WBS-4.13`, `WBS-6.4`~`6.11` Step 1 |
| 7 Deliver change list and known-anomalies list to `pacs_system` | `WBS-5.21` |
| 8 `dicom_viewer` follows `pacs_system` | `WBS-6.10` |
| 9 Per-consumer CMake snippets in migration guide | `WBS-4.14` |
| 10 Thread-count load test for legacy-style facade consumers | `WBS-6.4`~`6.11` Step 3 (`migration.md` Section 6.3 C-07), `TST-INT-30` |
| 11 Pre-decision protocols and archival | `WBS-J1.4`, `WBS-J3.5`, `WBS-6.15` |
| 12 Advance-warning release before changing bind default | `WBS-5.22` |

## 8. ADR Adoption Procedure (Stage 0 Task `WBS-0.4`)

There are 31 ADR files (12 in ADR-001~012, 8 in ADR-020~027, and 11 in ADR-040~050). All are currently "Proposed". The "50 ADRs" mentioned in the prompt refers to the numbering ceiling, not the file count.

1. Adoption criteria: (a) all PVs listed in the ADR's "Pre-Verification" section are complete; (b) none of those PVs produced a "decision-changing outcome"; (c) all user decisions (`D`, `U`) linked to the ADR are confirmed; (d) at least one reviewer who did not participate in authoring that ADR or its design document has read the ADR and PV reports and signed off (Decision J11, `RISK-71`).
2. If an outcome changes the decision: keep status "Proposed" and hand the results back to the Design Lead. After the Design Lead revises it, return to step 1.
3. ADRs with no PVs in their Pre-Verification section (ADR-050): adopt using (c) and (d) alone. ADR-050 is reviewed alongside `PV-33` (judgment: control markers are bundled with ADR-023).
4. For the 7 cases where the design document PV table and the ADR "Pre-Verification" section disagreed (Section 12 item 2), treat all PVs linked on either side as required conditions (judgment: conservative choice).
5. Adoption bundles: A (hard-to-reverse runtime, `WBS-0.5`), B (remaining runtime, `WBS-0.6`), C (TLS, `WBS-0.7`), C2 (Protocols, `WBS-0.94`), D (API, `WBS-0.8`). Each bundle is an entry criterion for its corresponding stage.
6. ADR-025 adopts only the definitions of the decision points. Decision outcomes are recorded in new ADRs (ADR-028 onward) without modifying ADR-025 (ADR-025 Section 3 Revision 4, Round 2 review V2-E-20).

## 9. Estimation Assumptions (All Judgments)

| ID | Assumption | Rationale |
|----|------------|-----------|
| E1 | Unit is person-weeks; do not convert to calendar dates | Directive; headcount is undetermined |
| E2 | New code for a component with legacy line count L = L × 0.7~1.3, at productivity 200~300 LOC/person-week (excluding test code) | Judgment; no empirical claim exists. Legacy sits on `asio` so new code may be larger, while legacy duplication and dead paths may make it smaller; range covers both directions |
| E3 | Implementing one test item: 0.2~0.5 person-weeks; one CI check: 0.1~0.25 person-weeks | Judgment; based on 217 test items. Items requiring harnesses add separate effort |
| E4 | One PV: 0.2~1 person-weeks for consumer code inspection, 0.5~4 person-weeks for prototype/measurement; 0.15~0.4 per check item when itemized | Judgment |
| E5 | One supplemental research question: 0.2~0.5 person-weeks; checking one table row or consumer: 0.02~0.3 person-weeks | Judgment |
| E6 | Decision meeting/record or one request document: 0.1~0.5 person-weeks | Judgment |
| E7 | External waits (upstream changes, consumer owner replies, user decisions) are excluded from effort | They affect calendar duration, not effort |
| E8 | "No basis (tentative)" effort in Stages 1~4 is re-estimated using actual LOC and person-weeks from the `WBS-0.24`, `WBS-0.29`, and `WBS-0.41` prototypes (`WBS-0.96`, P-2) | Prototypes provide the project's first empirical measurements |

## 10. Effort

`traceability.md` Section 5 (Table 4) sums the values from `wbs.md`. The table below rounds those values at the time of writing to integers (because all assumptions are judgments, decimal digits carry no meaning, Round 2 review V2-E-11). Consult that table after re-running the script.

| Stage | Task Count | Effort Range (person-weeks) | Tasks with "No Basis (Tentative)" |
|-------|-----------:|-----------------------------|----------------------------------:|
| 0 | 103 | 49~117 | 17 |
| 1 | 23 | 42~94 | 20 |
| 2 | 9 | 18~44 | 7 |
| 3 | 12 | 20~53 | 3 |
| 4 | 15 | 20~48 | 13 |
| 5 | 25 | 12~32 | 7 |
| 6 | 17 | 10~30 | 5 |
| Stages 0~6 Total | 204 | 171~418 | 72 |
| J1~J4 (only if opened) | 16 | 26~73 | 9 |
| Grand Total | 220 | 197~491 | 81 |

- The range spans a factor of 2.4x. In Stage 1, 20 of 23 tasks lack an empirical code-effort basis; in Stage 4, 13 of 15 do. Until re-estimated by `WBS-0.96` (E8), Stage 1~4 numbers provide order-of-magnitude guidance only.
- The Stage J bundle assumes the recommended approach (external libraries). For reference, in-house implementation estimates are 24~68 person-weeks for HTTP/2 & gRPC and 33~91 person-weeks for QUIC (applying E2 to `R2-C40`, `R2-C42`, `R2-C41`).
- Excluded effort (Round 2 review V2-E-11): the ranges above do not include the following. `WBS-0.96` will decide whether to include each item and at what value:
  - Code review (branch protection requires 1 reviewer, `WBS-0.9`) and design reviews outside ADR adoption sign-off. E3 test-item effort covers authoring only, excluding review and failure analysis (judgment).
  - CI maintenance: triaging flaky nightly jobs, updating runners and tools.
  - Defect fixing: fixing defects found by fuzzing, sanitizers, or conformance tools, and fixing/re-gating when a stage gate (`WBS-1.20`, `2.9`, `3.12`, `4.12`, `5.16`) fails.
  - Post-implementation rework if a PV overturns a decision after coding starts ("Sum of Reopened WBS Effort" in Section 6.2 measures only the size of scope-changed tasks).
  - Follow-up on upstream coordination (review iterations on U1~U7 issues, revisions to `common_system` constant PRs).
  - Consumer migration support (when `ASM-28` is "each consumer's owner", only partial support effort is included in `WBS-6.4`~`6.11`).
  - Post-release vulnerability response operations (`WBS-5.10` covers establishing the process only).
  - Project management (scheduling, staffing allocation, reporting).

## 11. Critical Path

This is the longest chain following predecessor relationships alone. It represents the minimum elapsed effort assuming a dedicated person per parallelizable branch and one person per task (judgment). External waits (E7) are excluded. It is computed by summing lower bounds and upper bounds along the "Predecessors" column of `wbs.md`.

![Critical Path](../assets/diagrams/roadmap-critical-path.svg)

- Chain effort: ~40~92 person-weeks to first release (`WBS-5.16`), ~47~111 person-weeks to archival (`WBS-6.15`). Endpoints exclude conditional tasks (`WBS-6.16`, etc.) and Stage J. `WBS-0.96` (re-estimation) and `WBS-0.91` (D9 confirmation) also feed into `WBS-0.5` on the chain, but their paths are shorter.
- Factors off the chain that can still govern calendar duration:
  - `common_system` constant integration (`WBS-0.14` → `WBS-0.15`): external wait; blocks the first release (`RISK-12`).
  - D9 confirmation (`WBS-0.91`) blocks P-2, and D10/D11 confirmation (`WBS-0.92`) blocks P-4. User replies are external waits (E7).
  - J-1 and J-3 decisions: predecessors of archival. If no usage or deployment exists, they close under the default conclusion (Exclude) and add almost nothing to the chain. If usage/deployment exists, J-1 slips past the Stage 3 gate (`WBS-3.12`) and J-3 slips past `PV-29` (`WBS-J3.2`).
  - Consumer owner schedules (`ASM-28`): most of the Stage 6 chain is consumer-side work.
- `thread_system` U1~U7 (`WBS-0.16`) is not a predecessor. `thread_system` owns only the thread container and blocking-work pool (Section 5.1 table), while this module builds the rest of concurrency control directly. If `PV-09` fails, even the loop thread container switches to the `std::thread` provider (ADR-009), leaving `thread_system` with only the blocking-work pool (Decision J2).

## 12. Items to Feed Back to Other Documents

| No. | Target | Content | Reason |
|-----|--------|---------|--------|
| 1 | Design (`runtime-architecture.md` Section 11, `tls-and-protocols.md` Section 13, `api-compatibility.md` Section 20, relevant ADRs) | (Resolved; 0 blanks on re-run) 14 mandatory requirements lacked decisions: `REQ-RT-27`, `REQ-TLS-44`, `REQ-PRT-48`~`54`, `REQ-TST-11`, `REQ-TST-13`, `REQ-BLD-01`, `REQ-BLD-02`, `REQ-OBS-09` (16 on initial run; `REQ-API-37` and `REQ-BLD-11` were filled by design revisions). Add rows to the requirement traceability sections or ADR "Satisfied Requirements" tables; several already appear in prose (`REQ-TLS-44` in TLS Section 19.4, `REQ-RT-27` in ADR-009 Section 3-10) | Conventions Section 7; Traceability Section 2.1 |
| 2 | Design (ADR "Pre-Verification" sections and design doc PV tables) | (Resolved; 0 on re-run) 7 mismatches: `PV-01` (ADR-004 and 011 link it, table lists ADR-001 only), `PV-02` (ADR-006), `PV-09` (ADR-008), `PV-13` (missing from ADR-005, 006, 011 Pre-Verification sections), `PV-32` (ADR-026), `PV-34` (missing from ADR-023 Pre-Verification section), `PV-35` (missing from ADR-022 Pre-Verification section) | Adoption criteria diverge across documents; Traceability Section 4.1 |
| 3 | Security Plan Section 2.2, Requirements `REQ-SEC-04` | `SC-32` (resolver queue limit) is not linked to any requirement. If it corresponds to row 39 (1024), cite the row and add a verification line | Traceability Section 3; Security Plan R-1 |
| 4 | Requirements `REQ-SEC-04` table | Row 38 (write-stall deadline) has no provisional value. Rows 2, 17, 20, 21 (upper bound), 27, 28, and 32 have no values, and rows 22 and 23 have only "≥". This plan sets and proposes provisional values via `WBS-0.17` and `WBS-0.18` | Implementation may default to 0 (disabled) (`RISK-15`) |
| 5 | Requirements `testability-build.md` Section 5.4 item 7 | "No PV builds the TLS client MUST list" was answered by `PV-36` in TLS Design Revision 3. Update the wording | `WBS-0.74` |
| 6 | `api-compatibility.md` Section 3.1 ADR table row 048 | (Resolved) Remaining "four" updated to "five" by Design (Round 2 review V2-B-09). Removed this item from `WBS-0.14` and `RISK-18` | `RISK-18` |
| 7 | Conventions `meta/plan-conventions.md` Section 2 or prompt | TLS PV range grew to `PV-20`~`PV-36` and API to `PV-40`~`PV-51`. Still within the reserved ranges (`PV-39`, `PV-59`), so no conflict; prompt's "TLS PV-20~35, API PV-40~50" is outdated | Informational |
| 8 | ADR-025 | Comparison of external alternatives (`llhttp`) for this stage's in-house HTTP/1.1 & WebSocket remains "not in research". Record the comparison using `WBS-0.84` results | Conventions Section 6.2 (alternatives), `RISK-13` |
| 9 | Requirements Section 3.4 R-5 | Proposed wording for `GAP-PRT-09/10` will be handed back via `WBS-0.73` after `PV-32` | Handling items delegated from requirements to the detailed plan |
| 10 | Test Plan Section 11.2 | (Resolved) "Compatibility" unit updated to `PV-40`~`PV-52` | `api-compatibility.md` Section 18 Revisions 5 and 11 |
| 11 | Design (`runtime-architecture.md` Section 14.2 item 6) | (Resolved) Public documentation wording for in-flight `getaddrinfo` holding up execution environment destruction (`RISK-03` accepted) was added to that section | Users must be informed of accepted risks |
| 12 | Main session (Conventions Section 7) or Design (`api-compatibility.md` Section 20) | `REQ-MIG-08` and `REQ-MIG-09` have only "Out of Scope (release process, detailed plan)" in their Decision column, so strict aggregation counts them as missing decisions. If they are process requirements needing no design decision, list them as exceptions in Conventions Section 7; otherwise assign a decision location. Tasks in this plan are `WBS-5.8` and `WBS-5.21` | Round 2 review V2-C-02, Decision J10 |
| 13 | Test Plan | (Resolved) Test attached to SC-89; unrun-test warnings are 0 | Traceability |
| 14 | Test Plan Section 8 | (Resolved) Test Plan added X-7 (self `stop()` inside callback, executed on real `784f226`), run by `WBS-0.86` | Round 2 review V2-E-17 |
| 15 | Migration Plan Sections 4.1, 10.1, 11.2, 6.3 | (Resolved) (a) Section 4.1 expanded to nine conditions (Revision 8); (b) Sections 10.1 and 11.2 lists unified; (c) Section 6.3 gained verification method and basis columns | Round 2 review V2-E-07, V2-E-15, V2-E-14 |
| 16 | Design (ADR-009) | (Resolved) Core Design Revision 5 updated Decision J2 wording and the fallback path when `ASM-17` is false | Round 2 review V2-E-03, V2-E-04. Section 5.1 table and `WBS-0.32`/`WBS-0.98` follow this |
| 17 | Main session | Top-level README (document map, canonical rules, consolidated user decisions, namespace table), "Excluded from First Release" table in `scope.md` D2/D5 decision materials. (D9 wording resolved) | Round 2 review V2-E-26, V2-E-23, V2-E-16 |
| 18 | Requirements | (Resolved) `REQ-OBS-10` added to index. Tasks are `WBS-1.21` and `WBS-1.23` | - |

## 13. Low-Confidence Items

- Effort. Stage 1 has no empirical basis for any code effort because the legacy implementation sits on `asio` and offers no comparable line count. Both the conversion factor (E2) and test-item effort (E3) are judgments. A 2.4x range is coarse for planning decisions and must be re-estimated after the first prototype (`WBS-0.24`).
- The critical path sums effort only. Actual calendar duration depends on headcount, external waits, and PV outcomes. In particular, placing the `PV-01` prototype ahead of most runtime prototypes is a judgment (`RISK-61`); splitting prototypes by platform can shorten the path.
- Starting Stage 2 before full Stage 1 completion (testing on the simulation backend) is a judgment. If Stage 1 changes the send queue, Stage 2 will rework.
- Asking D9, D10, and D11 twice is a judgment. If the user prefers to confirm once, those decisions must wait until PV results arrive.
- Stage 6 effort and ordering rely on `migration.md`. If consumer owners (`ASM-28`) perform the work, this plan's share drops substantially.
- Decision points `P-0`~`P-6` are defined by this plan and do not map 1:1 to Test Plan Section 11.2 units (`P-0`~`P-2` are bundles within Stage 0).
- Input documents were revised during plan authoring (`PV-51`, added test items, requirements/security/design/test plan revisions during Round 2 review, `PV-52`). This plan reflects the documents as of 2026-12-06 (`RISK-59`). Re-running traceability may surface new gaps.
- Addressing Round 2 review increased tasks from 198 to 220. Most of the added effort (~10~29 person-weeks) is decisions, verifications, and re-extraction, while instrumentation, adapters, baselines, and build maintenance lack an empirical basis.
- Conditional predecessors for J-1 and J-3 are not placed in the Predecessors column. If usage or deployment exists, the chain to archival lengthens accordingly.
- Fallback paths in Section 6.2 were copied from Design Document Sections 13 and 16 and ADR Pre-Verification "decision-changing outcome" clauses (`PV-06` reflects the four per-check paths from Core Design Revision 5). If designs are revised again, this table changes too.

## Revision History

| Date | Description |
|------|-------------|
| 2026-12-06 | Revision 3 Addendum (re-check `v2-recheck-de.md`): updated `ASM-17` false path in Section 6.2 `PV-09` row to (e); re-summed all Section 6.2 effort totals from current WBS effort (15 rows updated; `PV-01` covers `WBS-1.2`~`1.5`, `PV-32` covers all of Stage 3) |
| 2026-12-06 | Revision 3: addressed Round 2 cross-review (`reviews/v2-plan/dispositions/plan-wbs.md`). Pointed Stage J triggers and default conclusions to ADR-025 and decoupled archival from QUIC prototype (Decision J7); marked D9~D11 as recommendations awaiting user confirmation (J1); added `thread_system` ownership table (J2); required independent reviewer for ADR adoption (J11); added re-estimation to P-2, split P-3 into TLS and Protocols, added provisional-limit gate to P-5, added deferral re-evaluation to P-6; added fallback paths and effort sums to Section 6.2; rounded Section 10 to integers and listed excluded effort; added Section 12 items 12~18 and `PV-52` task (`WBS-0.100`). Addendum: Test Plan handoffs (R-30 checks `WBS-0.102`/`0.103`, new test links, X-7, `TST-BLD-01` scope), `PV-06` fallback paths (Core Design Revision 5), nine entry conditions in Section 2.7, U-14, marked Section 12 items 15~17 resolved. Decision J12 (process requirements), Section 2.8 trigger wording (`PV-42` result, `ASM-30` check, "first stage" ≠ Stage 1), Section 5.2 U-12/U-13 (Security Plan R-23), new tasks `WBS-0.101`, `1.23`, `5.25`, updated Section 10 counts |
| 2026-12-06 | Revision 2: added `WBS-0.90`, updated effort table, marked Section 12 items 1, 2, and 11 resolved (re-run after design revisions) |
| 2026-12-06 | Revision 1: Migration Plan Revision 1 (`W-04`~`W-06`, `PV-51` timing), assigned Stage 6 criteria ownership to `migration.md` Section 4, added TH-53 and `PV-41` timing, updated missing-decision count to 14 |
| 2026-12-06 | Initial version. Values after incorporating `migration.md` Section 16 `W-01`~`W-21` into WBS |
