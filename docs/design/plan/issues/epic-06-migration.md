---
doc_id: "NET-MIGR-005"
doc_title: "Epic 6: Phase 6 — Downstream Consumer Migration and Legacy Repository Archival"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "MIGR"
---

# Epic 6: Phase 6 — Downstream Consumer Migration and Legacy Repository Archival

> **Epic Scope**: 17 development issues (`ISS-188` ~ `ISS-204`)  
> **Canonical Sources**: [`wbs.md`](../execution/wbs.md), [`test-items.md`](../test/test-items.md), [`test-plan.md`](../test/test-plan.md), [`traceability.md`](../execution/traceability.md)  
> **Auto-generated**: `python3 -I tools/build_issues.py` (do not edit manually; every issue is linked to at least one `TST-*` test item.)

## Epic Issue Summary

| Issue ID | WBS | Task Name | Effort (PW) | Predecessors | Linked Tests (Direct · Transitive · Gate) | CI Cells |
|---|---|---|---|---|---|---|
| [ISS-188](#iss-188) | `WBS-6.1` | Verify Phase 6 Entry Criteria | 0.1~0.3 | `ISS-178`(WBS-5.16), `ISS-162`(WBS-4.12), `ISS-160`(WBS-4.14) +7 more | `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22` +6 more | K-01, K-02, K-04, K-05 +8 more |
| [ISS-189](#iss-189) | `WBS-6.2` | Legacy Repository Change Monitoring | 0.3~0.8 | `ISS-188`(WBS-6.1) | `TST-CHK-03` | Audit/Deferred |
| [ISS-190](#iss-190) | `WBS-6.3` | Security-Default Status Table | 0.3~1 | `ISS-188`(WBS-6.1) | `TST-INT-17`, `TST-INT-33`, `TST-SIM-09`, `TST-SIM-25` +10 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-191](#iss-191) | `WBS-6.4` | Consumer Migration: `database_server` | 0.7~1.6 | `ISS-188`(WBS-6.1) | `TST-CHK-04` | Audit/Deferred |
| [ISS-192](#iss-192) | `WBS-6.5` | Consumer Migration: `messaging_system` | 0.9~2.2 | `ISS-191`(WBS-6.4), `ISS-180`(WBS-5.18) | `TST-CHK-04` | Audit/Deferred |
| [ISS-193](#iss-193) | `WBS-6.6` | Consumer Migration: `common_game_server` | 0.8~2.5 | `ISS-188`(WBS-6.1) | `TST-CHK-04` | Audit/Deferred |
| [ISS-194](#iss-194) | `WBS-6.7` | Consumer Migration: `pacs_bridge` | 0.8~1.9 | `ISS-192`(WBS-6.5) | `TST-CHK-04` | Audit/Deferred |
| [ISS-195](#iss-195) | `WBS-6.8` | Consumer Migration: `file_trans_system` | 1.9~5.2 | `ISS-194`(WBS-6.7), `ISS-068`(WBS-0.89) | `TST-CHK-04` | Audit/Deferred |
| [ISS-196](#iss-196) | `WBS-6.9` | Consumer Migration: `pacs_system` | 1.7~4.6 | `ISS-195`(WBS-6.8), `ISS-183`(WBS-5.21), `ISS-180`(WBS-5.18) | `TST-CHK-04` | Audit/Deferred |
| [ISS-197](#iss-197) | `WBS-6.10` | Consumer Migration: `dicom_viewer` | 0.3~0.8 | `ISS-196`(WBS-6.9) | `TST-CHK-04` | Audit/Deferred |
| [ISS-198](#iss-198) | `WBS-6.11` | Consumer Migration: `monitoring_system` | 0.2~1.5 | `ISS-188`(WBS-6.1), `ISS-180`(WBS-5.18) | `TST-CHK-04` | Audit/Deferred |
| [ISS-199](#iss-199) | `WBS-6.12` | Deprecated Name Removal Conditions | 0.2~0.5 | `ISS-195`(WBS-6.8), `ISS-196`(WBS-6.9) | `TST-INT-39`, `TST-CHK-04` | K-01, K-02, K-03, K-04 +4 more |
| [ISS-200](#iss-200) | `WBS-6.13` | Expanded Audit Scope on `PV-14` Failure (Conditional) | 0.3~1 | `ISS-041`(WBS-0.37), `ISS-188`(WBS-6.1) | `TST-LIFE-10`, `TST-LIFE-11`, `TST-LIFE-12`, `TST-API-01` +5 more | K-01, K-02, K-03, K-04 +9 more |
| [ISS-201](#iss-201) | `WBS-6.14` | Legacy Repository Security Fixes (Conditional) | 0.5~3 | `ISS-101`(WBS-0.86), `ISS-102`(WBS-0.87), `ISS-188`(WBS-6.1) | `TST-CHK-03` | Audit/Deferred |
| [ISS-202](#iss-202) | `WBS-6.15` | Legacy Repository Deprecation Ruling and Archival | 0.3~0.8 | `ISS-191`(WBS-6.4), `ISS-192`(WBS-6.5), `ISS-193`(WBS-6.6) +12 more | `TST-CHK-04` | Audit/Deferred |
| [ISS-203](#iss-203) | `WBS-6.16` | Deferred Archival Re-Evaluation (Conditional) | 0.2~0.5 | `ISS-202`(WBS-6.15) | `TST-CHK-04` | Audit/Deferred |
| [ISS-204](#iss-204) | `WBS-6.17` | Legacy Repository Build Maintenance (Coexistence Period) | 0.5~2 | `ISS-188`(WBS-6.1) | `TST-CHK-03` | Audit/Deferred |

---

## Detailed Development Issue Specifications

### 7.2 Phase 6 Tasks

<a id="iss-188"></a>
#### ISS-188 (`WBS-6.1`): Verify Phase 6 Entry Criteria

- **Category / Effort**: New · `0.1~0.3 PW` (E6)
- **Deliverable**: Entry-gate record
- **Predecessor Issues**: `ISS-178`(WBS-5.16), `ISS-162`(WBS-4.12), `ISS-160`(WBS-4.14), `ISS-177`(WBS-5.15), `ISS-181`(WBS-5.19), `ISS-103`(WBS-0.88), `ISS-179`(WBS-5.17), `ISS-180`(WBS-5.18), `ISS-185`(WBS-5.23), `ISS-186`(WBS-5.24)
- **Traceability Basis**: RISK `RISK-12`, `RISK-20`
- **Definition of Done (DoD)**: All nine entry criteria in `migration.md` §4.1 are logged: initial release, compatibility gate pass, catalog & guide published, coexistence test, owner agreement, wire-interop plaintext rows, baseline commit re-extraction (`WBS-5.24`), new vcpkg port for vcpkg consumers (`WBS-5.18`), and legacy performance comparison within tolerance or user "proceed" decision (`WBS-5.23`). Condition 8 applies only to vcpkg consumers (migration plan rev 8)
- **Predecessor/Phase Gate Tests**: `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-IOP-02`, `TST-CHK-04`, `TST-PERF-01`, `TST-PERF-02`, `TST-PERF-05`, `TST-PERF-06` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-189"></a>
#### ISS-189 (`WBS-6.2`): Legacy Repository Change Monitoring

- **Category / Effort**: New · `0.3~0.8 PW` (E3: 1 check + ongoing operation)
- **Deliverable**: Audit record
- **Predecessor Issues**: `ISS-188`(WBS-6.1)
- **Traceability Basis**: REQ `REQ-MIG-12` | RISK `RISK-14`
- **Definition of Done (DoD)**: Throughout migration, commit-triggered checks extract `include/` diffs on the legacy default branch with 0 changes outside the allowed categories of `migration.md` §10.2 (`TST-CHK-03`, W-13, §19 item 4)
- **Direct Tests**: `TST-CHK-03`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-190"></a>
#### ISS-190 (`WBS-6.3`): Security-Default Status Table

- **Category / Effort**: New · `0.3~1 PW` (E5: 7 consumers × 0.05~0.15)
- **Deliverable**: Status table
- **Predecessor Issues**: `ISS-188`(WBS-6.1)
- **Traceability Basis**: SC `SC-51`, `SC-74` | RISK `RISK-28`, `RISK-30`, `RISK-31`
- **Definition of Done (DoD)**: For each consumer in parallel operation, deliver to its owner the list of "bind-all-interfaces" servers, SC-74 counter values, and plaintext configs with populated TLS fields (W-14)
- **Requirement/Control Linked Tests**: `TST-INT-17`, `TST-INT-33`, `TST-SIM-09`, `TST-SIM-25`, `TST-SIM-26`, `TST-SIM-27`, `TST-SIM-36`, `TST-INT-36`, `TST-INT-37`, `TST-INT-19`, `TST-INT-31`, `TST-SEC-04` (+2 more)
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-191"></a>
#### ISS-191 (`WBS-6.4`): Consumer Migration: `database_server`

- **Category / Effort**: New · `0.7~1.6 PW` (E5: 2 files × 0.1~0.3 + parallel operation 0.5~1 (judgment outside E5: Step 4 dual-build nightly verification and logging). Execution owner per `ASM-28` (if consumer owner, this plan covers support and logging))
- **Deliverable**: Per-consumer migration record
- **Predecessor Issues**: `ISS-188`(WBS-6.1)
- **Traceability Basis**: REQ `REQ-MIG-17` | ASM `ASM-28` | RISK `RISK-11`
- **Definition of Done (DoD)**: 2 touched files (`R4-C100`), interface-only. All Step 1~5 pass criteria from `migration.md` §4.3 recorded and Step 5 commit SHA entered in archival decision record. Step 1 "silent" check (§19 item 6, `WBS-4.13` script output) has 0 "unverified" items
- **Direct Tests**: `TST-CHK-04`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-192"></a>
#### ISS-192 (`WBS-6.5`): Consumer Migration: `messaging_system`

- **Category / Effort**: New · `0.9~2.2 PW` (E5: 4 files × 0.1~0.3 + parallel operation 0.5~1 (judgment outside E5: Step 4 dual-build nightly verification and logging). Execution owner per `ASM-28` (if consumer owner, this plan covers support and logging))
- **Deliverable**: Per-consumer migration record
- **Predecessor Issues**: `ISS-191`(WBS-6.4), `ISS-180`(WBS-5.18)
- **Traceability Basis**: REQ `REQ-MIG-17` | ASM `ASM-28` | RISK `RISK-11`
- **Definition of Done (DoD)**: 4 touched files; some paths may remain until J-1 depending on `http_facade` role. All Step 1~5 pass criteria from `migration.md` §4.3 recorded and Step 5 commit SHA entered in archival decision record. Step 1 "silent" check (§19 item 6, `WBS-4.13` script output) has 0 "unverified" items
- **Direct Tests**: `TST-CHK-04`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-193"></a>
#### ISS-193 (`WBS-6.6`): Consumer Migration: `common_game_server`

- **Category / Effort**: New · `0.8~2.5 PW` (No basis (provisional): touched-file count absent from research; re-estimate after WBS-0.85. Execution owner per `ASM-28` (if consumer owner, this plan covers support and logging))
- **Deliverable**: Per-consumer migration record
- **Predecessor Issues**: `ISS-188`(WBS-6.1)
- **Traceability Basis**: REQ `REQ-MIG-17` | ASM `ASM-28` | RISK `RISK-11`
- **Definition of Done (DoD)**: Interface-only; framing boundaries (`ASM-25`), UDP wire interop (`ASM-34`), and first-time active TLS config. All Step 1~5 pass criteria from `migration.md` §4.3 recorded and Step 5 commit SHA entered in archival decision record. Step 1 "silent" check (§19 item 6, `WBS-4.13` script output) has 0 "unverified" items
- **Direct Tests**: `TST-CHK-04`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-194"></a>
#### ISS-194 (`WBS-6.7`): Consumer Migration: `pacs_bridge`

- **Category / Effort**: New · `0.8~1.9 PW` (E5: 3 files × 0.1~0.3 + parallel operation 0.5~1 (judgment outside E5: Step 4 dual-build nightly verification and logging). Execution owner per `ASM-28` (if consumer owner, this plan covers support and logging))
- **Deliverable**: Per-consumer migration record
- **Predecessor Issues**: `ISS-192`(WBS-6.5)
- **Traceability Basis**: REQ `REQ-MIG-17` | ASM `ASM-28` | RISK `RISK-11`
- **Definition of Done (DoD)**: 3 touched files, concrete classes + asio socket handoff, verification disabled (`ASM-53`). All Step 1~5 pass criteria from `migration.md` §4.3 recorded and Step 5 commit SHA entered in archival decision record. Step 1 "silent" check (§19 item 6, `WBS-4.13` script output) has 0 "unverified" items
- **Direct Tests**: `TST-CHK-04`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-195"></a>
#### ISS-195 (`WBS-6.8`): Consumer Migration: `file_trans_system`

- **Category / Effort**: New · `1.9~5.2 PW` (E5: 14 files × 0.1~0.3 + parallel operation 0.5~1 (judgment outside E5: Step 4 dual-build nightly verification and logging). Execution owner per `ASM-28` (if consumer owner, this plan covers support and logging))
- **Deliverable**: Per-consumer migration record
- **Predecessor Issues**: `ISS-194`(WBS-6.7), `ISS-068`(WBS-0.89)
- **Traceability Basis**: REQ `REQ-MIG-17` | PV `PV-51` | ASM `ASM-28` | RISK `RISK-11`
- **Definition of Done (DoD)**: 14 touched files, 2 public headers exposed, `thread_pool_interface`; QUIC path governed by J-3. All Step 1~5 pass criteria from `migration.md` §4.3 recorded and Step 5 commit SHA entered in archival decision record. Step 1 "silent" check (§19 item 6, `WBS-4.13` script output) has 0 "unverified" items
- **Direct Tests**: `TST-CHK-04`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Consumer-driven contract testing · Shadow/soak testing / Automated ABI regression testing (libabigail/abidiff) / Timing & side-channel testing (dudect)

<a id="iss-196"></a>
#### ISS-196 (`WBS-6.9`): Consumer Migration: `pacs_system`

- **Category / Effort**: New · `1.7~4.6 PW` (E5: 12 files × 0.1~0.3 + parallel operation 0.5~1 (judgment outside E5: Step 4 dual-build nightly verification and logging). Execution owner per `ASM-28` (if consumer owner, this plan covers support and logging))
- **Deliverable**: Per-consumer migration record
- **Predecessor Issues**: `ISS-195`(WBS-6.8), `ISS-183`(WBS-5.21), `ISS-180`(WBS-5.18)
- **Traceability Basis**: REQ `REQ-MIG-17` | ASM `ASM-28` | RISK `RISK-11`
- **Definition of Done (DoD)**: 12 touched files, SOUP management, cast paths and custom interface implementations. All Step 1~5 pass criteria from `migration.md` §4.3 recorded and Step 5 commit SHA entered in archival decision record. Step 1 "silent" check (§19 item 6, `WBS-4.13` script output) has 0 "unverified" items
- **Direct Tests**: `TST-CHK-04`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-197"></a>
#### ISS-197 (`WBS-6.10`): Consumer Migration: `dicom_viewer`

- **Category / Effort**: New · `0.3~0.8 PW` (No basis (provisional): assumes filename alignment only. Execution owner per `ASM-28` (if consumer owner, this plan covers support and logging))
- **Deliverable**: Per-consumer migration record
- **Predecessor Issues**: `ISS-196`(WBS-6.9)
- **Traceability Basis**: REQ `REQ-MIG-17` | ASM `ASM-28` | RISK `RISK-11`
- **Definition of Done (DoD)**: Align `pacs_system` library filename (§19 item 8) in same release as or immediately after WBS-6.9. All Step 1~5 pass criteria from `migration.md` §4.3 recorded and Step 5 commit SHA entered in archival decision record. Step 1 "silent" check (§19 item 6, `WBS-4.13` script output) has 0 "unverified" items
- **Direct Tests**: `TST-CHK-04`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-198"></a>
#### ISS-198 (`WBS-6.11`): Consumer Migration: `monitoring_system`

- **Category / Effort**: New · `0.2~1.5 PW` (No basis (provisional): hinges on ASM-30 answer. Execution owner per `ASM-28` (if consumer owner, this plan covers support and logging))
- **Deliverable**: Per-consumer migration record
- **Predecessor Issues**: `ISS-188`(WBS-6.1), `ISS-180`(WBS-5.18)
- **Traceability Basis**: REQ `REQ-MIG-17` | ASM `ASM-28` | RISK `RISK-11`
- **Definition of Done (DoD)**: Default OFF; if `ASM-30` holds, substituted by a "do not migrate" decision record. Otherwise all Step 1~5 pass criteria from `migration.md` §4.3 recorded and Step 5 commit SHA entered in archival decision record, with 0 "unverified" items in Step 1 "silent" check (§19 item 6, `WBS-4.13`)
- **Direct Tests**: `TST-CHK-04`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-199"></a>
#### ISS-199 (`WBS-6.12`): Deprecated Name Removal Conditions

- **Category / Effort**: New · `0.2~0.5 PW` (E6)
- **Deliverable**: Removal record
- **Predecessor Issues**: `ISS-195`(WBS-6.8), `ISS-196`(WBS-6.9)
- **Traceability Basis**: REQ `REQ-MIG-11`, `REQ-MIG-17`
- **Definition of Done (DoD)**: Deprecated names in `api-compatibility.md` §19 Constraint 5 (rev 5)—`messaging_session`, `secure_session`, `thread_pool_interface`, `basic_thread_pool`, and TCP connection-pool factory/config (§4.2)—remain for at least one minor release after deprecation and are removed only after migration records exist for consumers using them (`pacs_system`: `messaging_session`·`secure_session`, `R4-C80`; `file_trans_system`)
- **Direct Tests**: `TST-INT-39`
- **Requirement/Control Linked Tests**: `TST-CHK-04`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08`
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-200"></a>
#### ISS-200 (`WBS-6.13`): Expanded Audit Scope on `PV-14` Failure (Conditional)

- **Category / Effort**: New · `0.3~1 PW` (E5: 7 consumers)
- **Deliverable**: Search results
- **Predecessor Issues**: `ISS-041`(WBS-0.37), `ISS-188`(WBS-6.1)
- **Traceability Basis**: PV `PV-41` | ASM `ASM-31` | RISK `RISK-02`
- **Definition of Done (DoD)**: Only if `PV-14` fails: search all 7 consumers for every site releasing the last handle of a legacy-form component inside any callback, updating `migration.md` §9 and C-08 (W-16)
- **Predecessor/Phase Gate Tests**: `TST-LIFE-10`, `TST-LIFE-11`, `TST-LIFE-12`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +5 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-201"></a>
#### ISS-201 (`WBS-6.14`): Legacy Repository Security Fixes (Conditional)

- **Category / Effort**: New · `0.5~3 PW` (No basis (provisional): reproduced defect count unknown; re-estimate after WBS-0.86)
- **Deliverable**: Fix record
- **Predecessor Issues**: `ISS-101`(WBS-0.86), `ISS-102`(WBS-0.87), `ISS-188`(WBS-6.1)
- **Traceability Basis**: REQ `REQ-MIG-12` | RISK `RISK-14`, `RISK-66`
- **Definition of Done (DoD)**: Only if user elects an option in `migration.md` §10.3 and U-6: ship fixes for reproduced defects per chosen policy and pass `TST-CHK-03` (W-17). May be out of project scope
- **Direct Tests**: `TST-CHK-03`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-202"></a>
#### ISS-202 (`WBS-6.15`): Legacy Repository Deprecation Ruling and Archival

- **Category / Effort**: New · `0.3~0.8 PW` (E3: 1 check)
- **Deliverable**: Archival ruling record
- **Predecessor Issues**: `ISS-191`(WBS-6.4), `ISS-192`(WBS-6.5), `ISS-193`(WBS-6.6), `ISS-194`(WBS-6.7), `ISS-195`(WBS-6.8), `ISS-196`(WBS-6.9), `ISS-197`(WBS-6.10), `ISS-198`(WBS-6.11), `ISS-199`(WBS-6.12), `ISS-182`(WBS-5.20), `ISS-208`(WBS-J1.4), `ISS-217`(WBS-J3.5), `ISS-189`(WBS-6.2), `ISS-190`(WBS-6.3), `ISS-204`(WBS-6.17)
- **Traceability Basis**: REQ `REQ-MIG-17` | RISK `RISK-14`, `RISK-76`
- **Definition of Done (DoD)**: Record confirms all 5 conditions of `migration.md` §11.2 hold and logs archival execution, after J-1 and J-3 conclusions (new ADRs, ADR-025 §3) and consumer follow-up complete (§19 item 11). J-3 closes as excluded without prototyping when no QUIC deployment exists, so it does not block archival (ruling J7). If outcome is "defer" or blocked by consumer rollback, log deferral and next re-evaluation trigger (Follow-up WBS-6.16). Lists status and SHA for all 7 code consumers. `TST-CHK-04` passes (W-18)
- **Direct Tests**: `TST-CHK-04`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing / Timing & side-channel testing (dudect)

<a id="iss-203"></a>
#### ISS-203 (`WBS-6.16`): Deferred Archival Re-Evaluation (Conditional)

- **Category / Effort**: New · `0.2~0.5 PW` (E6: 0.1 per re-evaluation)
- **Deliverable**: Re-evaluation record
- **Predecessor Issues**: `ISS-202`(WBS-6.15)
- **Traceability Basis**: REQ `REQ-MIG-17` | RISK `RISK-14`, `RISK-76`
- **Definition of Done (DoD)**: While archival is deferred, re-evaluate archival conditions on every minor release of the new module and when the legacy EOL notice period expires. If a second re-evaluation still defers, log user decision on whether to accept ongoing legacy maintenance cost (security fixes, build maintenance) or exclude remaining paths and archive (`roadmap.md` §4 P-6) (`migration.md` W-24, §11.3)
- **Requirement/Control Linked Tests**: `TST-CHK-04`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-204"></a>
#### ISS-204 (`WBS-6.17`): Legacy Repository Build Maintenance (Coexistence Period)

- **Category / Effort**: New · `0.5~2 PW` (No basis (provisional): breakage frequency unknown; re-estimate after first two consumers migrate)
- **Deliverable**: Build log, fix log
- **Predecessor Issues**: `ISS-188`(WBS-6.1)
- **Traceability Basis**: REQ `REQ-MIG-12` | RISK `RISK-62`, `RISK-76`
- **Definition of Done (DoD)**: During coexistence, record builds of the legacy default branch across the coexistence matrix (new `common_system`/`thread_system` versions), logging either fixes within `migration.md` §10.2 allowed categories or "will not fix" decisions with rationale (`migration.md` W-22)
- **Requirement/Control Linked Tests**: `TST-CHK-03`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Consumer-driven contract testing · Shadow/soak testing
