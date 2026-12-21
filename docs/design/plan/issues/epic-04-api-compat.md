---
doc_id: "NET-API-007"
doc_title: "Epic 4: Phase 4 — Public API, Compatibility Layer, and Packaging"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "API"
---

# Epic 4: Phase 4 — Public API, Compatibility Layer, and Packaging

> **Epic Scope**: 15 development issues (`ISS-148` ~ `ISS-162`)  
> **Canonical Sources**: [`wbs.md`](../execution/wbs.md), [`test-items.md`](../test/test-items.md), [`test-plan.md`](../test/test-plan.md), [`traceability.md`](../execution/traceability.md)  
> **Auto-generated**: `python3 -I tools/build_issues.py` (do not edit manually; every issue is linked to at least one `TST-*` test item.)

## Epic Issue Summary

| Issue ID | WBS | Task Name | Effort (PW) | Predecessors | Linked Tests (Direct · Transitive · Gate) | CI Cells |
|---|---|---|---|---|---|---|
| [ISS-148](#iss-148) | `WBS-4.1` | Facades | 2.6~6.5 | `ISS-011`(WBS-0.8), `ISS-126`(WBS-1.20), `ISS-135`(WBS-2.9) +1 more | `TST-INT-29`, `TST-SIM-38`, `TST-INT-39`, `TST-API-01` +6 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-149](#iss-149) | `WBS-4.2` | Legacy Construction Path | 1.6~4.5 | `ISS-148`(WBS-4.1), `ISS-114`(WBS-1.11), `ISS-058`(WBS-0.54) | `TST-INT-30`, `TST-LIFE-10`, `TST-SIM-36`, `TST-LIFE-11` +2 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-150](#iss-150) | `WBS-4.3` | Public Interfaces and Session Types | 2.2~5 | `ISS-148`(WBS-4.1), `ISS-065`(WBS-0.61) | `TST-API-02`, `TST-API-03`, `TST-API-04`, `TST-API-05` +4 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-151](#iss-151) | `WBS-4.4` | Public Error Values and `Result` Mapping | 1~2.5 | `ISS-119`(WBS-1.16), `ISS-066`(WBS-0.62), `ISS-019`(WBS-0.15) | `TST-FLT-12`, `TST-INT-28`, `TST-API-06`, `TST-UNIT-02` +3 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-152](#iss-152) | `WBS-4.5` | Control Markers and Control-Linkage Jobs | 2.2~5 | `ISS-053`(WBS-0.49), `ISS-148`(WBS-4.1), `ISS-129`(WBS-2.3) +1 more | `TST-SEC-01`, `TST-SEC-02`, `TST-SEC-03`, `TST-SEC-04` +27 more | K-01, K-02, K-03, K-04 +9 more |
| [ISS-153](#iss-153) | `WBS-4.6` | Headers, Namespaces, and Package Coexistence | 2~4.5 | `ISS-062`(WBS-0.58), `ISS-150`(WBS-4.3) | `TST-API-06`, `TST-API-07`, `TST-API-08`, `TST-BLD-01` +1 more | K-01, K-14, K-18 |
| [ISS-154](#iss-154) | `WBS-4.7` | Distribution Forms and ABI Checks | 0.9~2.5 | `ISS-063`(WBS-0.59), `ISS-073`(WBS-0.68), `ISS-153`(WBS-4.6) | `TST-API-12`, `TST-BLD-13` | K-18 |
| [ISS-155](#iss-155) | `WBS-4.8` | Socket Adoption and Pool Injection | 0.9~2.5 | `ISS-064`(WBS-0.60), `ISS-148`(WBS-4.1) | `TST-INT-34`, `TST-INT-37`, `TST-SIM-09`, `TST-SEC-05` +4 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-156](#iss-156) | `WBS-4.9` | Consumer Corpus Compile Job | 1.4~3 | `ISS-059`(WBS-0.55), `ISS-153`(WBS-4.6) | `TST-API-01`, `TST-API-14` | K-01, K-07, K-14 |
| [ISS-157](#iss-157) | `WBS-4.10` | Public Docs: Blocking Rules, Unsupported Uses, Error Values | 1.2~2.5 | `ISS-151`(WBS-4.4), `ISS-115`(WBS-1.12) | `TST-API-09`, `TST-SIM-15`, `TST-INT-11` | K-01, K-02, K-03, K-04 +7 more |
| [ISS-158](#iss-158) | `WBS-4.11` | Public Edition of Consolidated Behavior-Change Catalog | 0.8~2 | `ISS-150`(WBS-4.3), `ISS-101`(WBS-0.86) | `TST-API-10`, `TST-API-14` | K-01 |
| [ISS-159](#iss-159) | `WBS-4.13` | Search Script for "Silent" Behavior Changes | 0.5~1.5 | `ISS-158`(WBS-4.11) | `TST-INT-18`, `TST-INT-20`, `TST-INT-21`, `TST-API-01` +5 more | K-01, K-02, K-03, K-04 +9 more |
| [ISS-160](#iss-160) | `WBS-4.14` | Migration Guide | 1.2~3 | `ISS-158`(WBS-4.11), `ISS-156`(WBS-4.9), `ISS-068`(WBS-0.89) | `TST-API-11` | K-01 |
| [ISS-161](#iss-161) | `WBS-4.15` | Queue Logger and `IMonitor` Adapters | 0.5~1.5 | `ISS-148`(WBS-4.1), `ISS-039`(WBS-0.35), `ISS-123`(WBS-1.21) | `TST-SIM-32`, `TST-SEC-11`, `TST-INT-45` | K-01, K-02, K-03, K-04 +7 more |
| [ISS-162](#iss-162) | `WBS-4.12` | Compatibility Unit Gate | 0.5~1 | `ISS-148`(WBS-4.1), `ISS-149`(WBS-4.2), `ISS-150`(WBS-4.3) +12 more | `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22` +4 more | K-01, K-02, K-04, K-05 +6 more |

---

## Detailed Development Issue Specifications

<a id="iss-148"></a>
#### ISS-148 (`WBS-4.1`): Facades

- **Category / Effort**: New · `2.6~6.5 PW` (E3: 3 tests + No basis (provisional) code 2~5)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-011`(WBS-0.8), `ISS-126`(WBS-1.20), `ISS-135`(WBS-2.9), `ISS-068`(WBS-0.89)
- **Traceability Basis**: REQ `REQ-API-02`, `REQ-API-30`, `REQ-API-34`, `REQ-IO-24` | ADR `ADR-042`, `ADR-049` | RISK `RISK-45`
- **Definition of Done (DoD)**: `tcp_facade`, `udp_facade`, WebSocket and HTTP facades implement ADR-042 return types and start rules; `use_ssl` paths use Phase 2. Includes HTTP/1.1 client public surface (`api-compatibility.md` §4.4, §4.6) and deprecated TCP connection pool (§4.2). `TST-INT-29`, `TST-SIM-38`, and `TST-INT-39` pass
- **Direct Tests**: `TST-INT-29`, `TST-SIM-38`, `TST-INT-39`
- **Requirement/Control Linked Tests**: `TST-API-01`, `TST-API-09`, `TST-SIM-01`, `TST-INT-15`, `TST-SIM-15`, `TST-SIM-16`, `TST-BLD-07`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-149"></a>
#### ISS-149 (`WBS-4.2`): Legacy Construction Path

- **Category / Effort**: New · `1.6~4.5 PW` (E3: 3 tests + No basis (provisional) code 1~3)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-148`(WBS-4.1), `ISS-114`(WBS-1.11), `ISS-058`(WBS-0.54)
- **Traceability Basis**: REQ `REQ-API-36` | ADR `ADR-041` | RISK `RISK-02`, `RISK-40`
- **Definition of Done (DoD)**: Per-component execution environment (1~3 threads), self-thread release F1, and reaper hookup (when `PV-14` passes) exist. `TST-INT-30`, `TST-LIFE-10`, `TST-SIM-36`, and F1/F3 diagnostic termination tests `TST-LIFE-11` and `TST-LIFE-12` pass (V2-B-16)
- **Direct Tests**: `TST-INT-30`, `TST-LIFE-10`, `TST-SIM-36`, `TST-LIFE-11`, `TST-LIFE-12`
- **Requirement/Control Linked Tests**: `TST-API-09`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)

<a id="iss-150"></a>
#### ISS-150 (`WBS-4.3`): Public Interfaces and Session Types

- **Category / Effort**: New · `2.2~5 PW` (E3: 6 tests + No basis (provisional) code 1~2)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-148`(WBS-4.1), `ISS-065`(WBS-0.61)
- **Traceability Basis**: REQ `REQ-API-01`, `REQ-API-03`, `REQ-API-06`, `REQ-API-07`, `REQ-API-11`, `REQ-API-25` | ADR `ADR-043`
- **Definition of Done (DoD)**: `i_*` interfaces, `messaging_session` name handling, and per-session callback rules exist. `TST-API-02`~`TST-API-05`, `TST-SIM-39`, and `TST-INT-43` pass (test-plan revision, second-review disposition)
- **Direct Tests**: `TST-API-02`, `TST-API-03`, `TST-API-04`, `TST-API-05`, `TST-SIM-39`, `TST-INT-43`
- **Requirement/Control Linked Tests**: `TST-API-01`, `TST-SIM-12`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-151"></a>
#### ISS-151 (`WBS-4.4`): Public Error Values and `Result` Mapping

- **Category / Effort**: New · `1~2.5 PW` (E3: 2 tests + No basis (provisional) code 0.5~1.5)
- **Deliverable**: Code, table
- **Predecessor Issues**: `ISS-119`(WBS-1.16), `ISS-066`(WBS-0.62), `ISS-019`(WBS-0.15)
- **Traceability Basis**: REQ `REQ-API-10`, `REQ-API-12` | ADR `ADR-048` | ASM `ASM-33` | RISK `RISK-12`
- **Definition of Done (DoD)**: Public functions never throw exceptions; public error-value table and `Result` mapping exist. `TST-FLT-12` (public paths), `TST-INT-28`, and `TST-API-06` (exception check) pass
- **Direct Tests**: `TST-FLT-12`, `TST-INT-28`, `TST-API-06`
- **Requirement/Control Linked Tests**: `TST-UNIT-02`, `TST-FLT-09`, `TST-UNIT-03`, `TST-UNIT-22`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +4 more

<a id="iss-152"></a>
#### ISS-152 (`WBS-4.5`): Control Markers and Control-Linkage Jobs

- **Category / Effort**: New · `2.2~5 PW` (E3: 6 tests + No basis (provisional) jobs 1~2)
- **Deliverable**: Code, jobs
- **Predecessor Issues**: `ISS-053`(WBS-0.49), `ISS-148`(WBS-4.1), `ISS-129`(WBS-2.3), `ISS-088`(WBS-0.83)
- **Traceability Basis**: REQ `REQ-SEC-06`, `REQ-SEC-04`, `REQ-API-14`, `REQ-SEC-12` | ADR `ADR-023`, `ADR-050` | SC `SC-64`, `SC-65`, `SC-74` | RISK `RISK-32`, `RISK-54`
- **Definition of Done (DoD)**: `control: SC-nn` markers on config fields and `CONTROL_POINT` macros, control-audit job, mutation job, config-effectiveness job, limit-default checks, verification that numeric 0/negative values never disable limits (`REQ-SEC-12`), and activation counters exist. `TST-SEC-01`~`TST-SEC-05` and `TST-UNIT-02` pass
- **Direct Tests**: `TST-SEC-01`, `TST-SEC-02`, `TST-SEC-03`, `TST-SEC-04`, `TST-SEC-05`, `TST-UNIT-02`
- **Requirement/Control Linked Tests**: `TST-UNIT-07`, `TST-UNIT-15`, `TST-UNIT-19`, `TST-UNIT-20`, `TST-FLT-11`, `TST-SIM-03`, `TST-SIM-08`, `TST-SIM-09`, `TST-SIM-19`, `TST-SIM-26`, `TST-SIM-27`, `TST-SIM-28` (+13 more)
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +5 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-153"></a>
#### ISS-153 (`WBS-4.6`): Headers, Namespaces, and Package Coexistence

- **Category / Effort**: New · `2~4.5 PW` (E3: 5 tests + No basis (provisional) 1~2)
- **Deliverable**: Build config, tests
- **Predecessor Issues**: `ISS-062`(WBS-0.58), `ISS-150`(WBS-4.3)
- **Traceability Basis**: REQ `REQ-API-04`, `REQ-MIG-01`, `REQ-MIG-02`, `REQ-MIG-05`, `REQ-BLD-13` | ADR `ADR-045` | RISK `RISK-11`
- **Definition of Done (DoD)**: Header paths, `inline namespace abi`, and package names follow ADR-045 and coexist in one prefix with the legacy module. `TST-API-06`~`TST-API-08`, `TST-BLD-01`, and `TST-BLD-02` pass
- **Direct Tests**: `TST-API-06`, `TST-API-07`, `TST-API-08`, `TST-BLD-01`, `TST-BLD-02`
- **CI Cells**: `K-01`, `K-14`, `K-18`
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated ABI regression testing (libabigail/abidiff)

<a id="iss-154"></a>
#### ISS-154 (`WBS-4.7`): Distribution Forms and ABI Checks

- **Category / Effort**: New · `0.9~2.5 PW` (E3: 2 tests + No basis (provisional) 0.5~1.5)
- **Deliverable**: Build config, jobs
- **Predecessor Issues**: `ISS-063`(WBS-0.59), `ISS-073`(WBS-0.68), `ISS-153`(WBS-4.6)
- **Traceability Basis**: REQ `REQ-MIG-10`, `REQ-BLD-06` | ADR `ADR-046` | SC `SC-71` | RISK `RISK-09`
- **Definition of Done (DoD)**: Static default, optional shared build with hardening flags, and patch-to-patch public symbol comparison job exist (tool chosen from `WBS-0.68`). `TST-API-12` and `TST-BLD-13` pass
- **Direct Tests**: `TST-API-12`, `TST-BLD-13`
- **CI Cells**: `K-18`
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-155"></a>
#### ISS-155 (`WBS-4.8`): Socket Adoption and Pool Injection

- **Category / Effort**: New · `0.9~2.5 PW` (E3: 2 tests + No basis (provisional) 0.5~1.5)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-064`(WBS-0.60), `ISS-148`(WBS-4.1)
- **Traceability Basis**: ADR `ADR-047` | SC `SC-01`, `SC-02`, `SC-16`, `SC-29` | RISK `RISK-58`
- **Definition of Done (DoD)**: `adopt_stream_socket`, per-`adoption_group` connection caps (ADR-047 rev 4, SC-01·SC-02, TH-54), and legacy pool-injection API handling exist. `TST-INT-34` and `TST-INT-37` pass
- **Direct Tests**: `TST-INT-34`, `TST-INT-37`
- **Requirement/Control Linked Tests**: `TST-SIM-09`, `TST-SEC-05`, `TST-SIM-26`, `TST-INT-42`, `TST-SIM-27`, `TST-PERF-07`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-156"></a>
#### ISS-156 (`WBS-4.9`): Consumer Corpus Compile Job

- **Category / Effort**: Existing material (corpus) · `1.4~3 PW` (E3: 2 tests + No basis (provisional) job 1~2)
- **Deliverable**: Job
- **Predecessor Issues**: `ISS-059`(WBS-0.55), `ISS-153`(WBS-4.6)
- **Traceability Basis**: REQ `REQ-API-01`, `REQ-MIG-14` | ADR `ADR-040` | RISK `RISK-11`
- **Definition of Done (DoD)**: Required CI job compiles the `WBS-0.55` corpus on every public-header-changing PR along with a negative-compile suite. `TST-API-01` and `TST-API-14` pass
- **Direct Tests**: `TST-API-01`, `TST-API-14`
- **CI Cells**: `K-01`, `K-07`, `K-14`
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-157"></a>
#### ISS-157 (`WBS-4.10`): Public Docs: Blocking Rules, Unsupported Uses, Error Values

- **Category / Effort**: New · `1.2~2.5 PW` (E3: 1 test + No basis (provisional) docs 1~2)
- **Deliverable**: Public documentation
- **Predecessor Issues**: `ISS-151`(WBS-4.4), `ISS-115`(WBS-1.12)
- **Traceability Basis**: REQ `REQ-API-35` | ADR `ADR-049`
- **Definition of Done (DoD)**: Blocking-rules table (matching ADR-003 §2), unsupported uses (`api-compatibility.md` §17), and error-value catalog exist in public docs. `TST-API-09` passes
- **Direct Tests**: `TST-API-09`
- **Requirement/Control Linked Tests**: `TST-SIM-15`, `TST-INT-11`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-158"></a>
#### ISS-158 (`WBS-4.11`): Public Edition of Consolidated Behavior-Change Catalog

- **Category / Effort**: Existing material (migration.md §6, api-compatibility.md §11) · `0.8~2 PW` (E5: 56 rows × 0.015~0.035)
- **Deliverable**: Behavior-change catalog
- **Predecessor Issues**: `ISS-150`(WBS-4.3), `ISS-101`(WBS-0.86)
- **Traceability Basis**: REQ `REQ-MIG-07` | RISK `RISK-10`
- **Definition of Done (DoD)**: All 56 effective rows of `migration.md` §6 specify legacy behavior, new behavior, detection method, impact, and test ID, with 0 empty or "returned" test cells. `TST-API-10` passes (`migration.md` W-04)
- **Direct Tests**: `TST-API-10`
- **Requirement/Control Linked Tests**: `TST-API-14`
- **CI Cells**: `K-01`
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-159"></a>
#### ISS-159 (`WBS-4.13`): Search Script for "Silent" Behavior Changes

- **Category / Effort**: New · `0.5~1.5 PW` (E5: 20 patterns × 0.02~0.05 + No basis (provisional) verification 0.1~0.4)
- **Deliverable**: Script, results list
- **Predecessor Issues**: `ISS-158`(WBS-4.11)
- **Traceability Basis**: ASM `ASM-22`, `ASM-25` | RISK `RISK-11`
- **Definition of Done (DoD)**: Script implements search patterns for every row in `migration.md` §6.3 whose detection method includes "search", plus recording templates for review/test/owner-answer rows, producing per-row results across the 7 pinned consumer commits and detecting known positive examples (`R4-C69`, `R4-C77`) (`migration.md` W-05, `api-compatibility.md` §19 item 6)
- **Predecessor/Phase Gate Tests**: `TST-INT-18`, `TST-INT-20`, `TST-INT-21`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +5 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-160"></a>
#### ISS-160 (`WBS-4.14`): Migration Guide

- **Category / Effort**: Existing material (migration.md §13) · `1.2~3 PW` (E5: 17 items × 0.05~0.15 + E3: 1 test)
- **Deliverable**: Migration guide
- **Predecessor Issues**: `ISS-158`(WBS-4.11), `ISS-156`(WBS-4.9), `ISS-068`(WBS-0.89)
- **Traceability Basis**: REQ `REQ-MIG-06` | PV `PV-51`
- **Definition of Done (DoD)**: All 17 TOC items from `migration.md` §13.1 exist, every Appendix A row has a guide entry, and per-consumer CMake find lines (§19 item 9) are included. `TST-API-11` passes (`migration.md` W-06). Content is defined by `migration.md`; this task publishes it in the repository and passes the test. `PV-51` results must precede guide finalization
- **Direct Tests**: `TST-API-11`
- **CI Cells**: `K-01`
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-161"></a>
#### ISS-161 (`WBS-4.15`): Queue Logger and `IMonitor` Adapters

- **Category / Effort**: New · `0.5~1.5 PW` (No basis (provisional): code size of both adapters unknown; re-estimated in WBS-0.96)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-148`(WBS-4.1), `ISS-039`(WBS-0.35), `ISS-123`(WBS-1.21)
- **Traceability Basis**: REQ `REQ-OBS-01`, `REQ-OBS-02`, `REQ-OBS-06` | ADR `ADR-012` | PV `PV-12`
- **Definition of Done (DoD)**: Integration-layer queue logger adapter and `IMonitor` adapter per ADR-012 §2 exist, with logger latency within `PV-12` tolerance
- **Predecessor/Phase Gate Tests**: `TST-SIM-32`, `TST-SEC-11`, `TST-INT-45` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Property-based testing (RapidCheck)

<a id="iss-162"></a>
#### ISS-162 (`WBS-4.12`): Compatibility Unit Gate

- **Category / Effort**: New · `0.5~1 PW` (No basis (provisional))
- **Deliverable**: Gate record
- **Predecessor Issues**: `ISS-148`(WBS-4.1), `ISS-149`(WBS-4.2), `ISS-150`(WBS-4.3), `ISS-151`(WBS-4.4), `ISS-152`(WBS-4.5), `ISS-153`(WBS-4.6), `ISS-154`(WBS-4.7), `ISS-155`(WBS-4.8), `ISS-156`(WBS-4.9), `ISS-157`(WBS-4.10), `ISS-158`(WBS-4.11), `ISS-159`(WBS-4.13), `ISS-160`(WBS-4.14), `ISS-068`(WBS-0.89), `ISS-161`(WBS-4.15)
- **Traceability Basis**: PV `PV-51` | RISK `RISK-53`, `RISK-18`, `RISK-59`
- **Definition of Done (DoD)**: Tests in the "Compatibility" row of `test-plan.md` §11.2, `PV-40`~`PV-52` results, and §9.2 table satisfy §11.1 common rules. Gate record attaches `tools/build_trace.py` re-run summary line, with any new gaps assigned to tasks or returns. On failure, each failing item has a defect record and post-fix re-gate record (fix effort excluded here; see `roadmap.md` §10 "Excluded Effort")
- **Predecessor/Phase Gate Tests**: `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +2 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Consumer-driven contract testing · Shadow/soak testing
