---
doc_id: "NET-GUID-087"
doc_title: "Epic 5: Phase 5 — Release Readiness and Gates G-1~G-11"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Epic 5: Phase 5 — Release Readiness and Gates G-1~G-11

> **Epic Scope**: 25 development issues (`ISS-163` ~ `ISS-187`)  
> **Canonical Sources**: [`wbs.md`](../execution/wbs.md), [`test-items.md`](../test/test-items.md), [`test-plan.md`](../test/test-plan.md), [`traceability.md`](../execution/traceability.md)  
> **Auto-generated**: `python3 -I tools/build_issues.py` (do not edit manually; every issue is linked to at least one `TST-*` test item.)

## Epic Issue Summary

| Issue ID | WBS | Task Name | Effort (PW) | Predecessors | Linked Tests (Direct · Transitive · Gate) | CI Cells |
|---|---|---|---|---|---|---|
| [ISS-163](#iss-163) | `WBS-5.1` | G-1, G-5: Blocking Gates and Control-Linkage Jobs | 0.3~0.8 | `ISS-015`(WBS-0.11), `ISS-152`(WBS-4.5) | `TST-BLD-11`, `TST-BLD-12`, `TST-SEC-01`, `TST-SEC-02` +1 more | K-01, K-07, K-13, K-19 |
| [ISS-164](#iss-164) | `WBS-5.2` | G-2, G-3: Sanitizer and Static Analysis Gates | 0.5~1.5 | `ISS-016`(WBS-0.12) | `TST-BLD-06`, `TST-CHK-05`, `TST-BLD-11` | K-01 |
| [ISS-165](#iss-165) | `WBS-5.3` | G-4: Fuzzing Gate and Batch Fuzzing | 0.5~1.5 | `ISS-145`(WBS-3.10) | `TST-FUZ-08`, `TST-BLD-10`, `TST-BLD-11` | K-01, K-05, K-10, K-12 |
| [ISS-166](#iss-166) | `WBS-5.4` | G-6: Banned APIs and Excluded Protocols | 0.5~1.3 | `ISS-127`(WBS-2.1), `ISS-153`(WBS-4.6) | `TST-BLD-15`, `TST-SEC-09`, `TST-BLD-18`, `TST-BLD-16` | K-14, K-20 |
| [ISS-167](#iss-167) | `WBS-5.5` | G-7: Dependency Pinning and SCA | 0.5~1.5 | `ISS-014`(WBS-0.10) | `TST-CHK-09` | Audit/Deferred |
| [ISS-168](#iss-168) | `WBS-5.6` | G-8: Allocation-Failure Manual Review | 0.5~1 | `ISS-108`(WBS-1.5) | `TST-FLT-12` | K-17 |
| [ISS-169](#iss-169) | `WBS-5.7` | G-9: SBOM, Signatures, and Provenance | 1~2 | `ISS-015`(WBS-0.11), `ISS-002`(WBS-0.2) | `TST-CHK-07`, `TST-CHK-08` | Audit/Deferred |
| [ISS-170](#iss-170) | `WBS-5.8` | G-10: Release Notes, Known Defects, and Changelog | 0.5~1.5 | `ISS-158`(WBS-4.11), `ISS-160`(WBS-4.14), `ISS-082`(WBS-0.77) | `TST-CHK-01`, `TST-CHK-02`, `TST-API-10`, `TST-API-14` | K-01 |
| [ISS-171](#iss-171) | `WBS-5.9` | G-11: Threat Model Revision | 0.5~1.5 | `ISS-162`(WBS-4.12) | `TST-SEC-01`, `TST-SEC-02`, `TST-BLD-11`, `TST-BLD-18` +1 more | K-01, K-13, K-16, K-20 |
| [ISS-172](#iss-172) | `WBS-5.10` | `SECURITY.md` and Vulnerability Handling | 0.3~1 | `ISS-027`(WBS-0.23), `ISS-013`(WBS-0.9), `ISS-002`(WBS-0.2) | `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` | Audit/Deferred |
| [ISS-173](#iss-173) | `WBS-5.11` | CI Hardening (Scorecard) | 0.3~0.8 | `ISS-015`(WBS-0.11) | `TST-CHK-06` | Audit/Deferred |
| [ISS-174](#iss-174) | `WBS-5.12` | Reproducible Build Job | 0.5~1.5 | `ISS-072`(WBS-0.67), `ISS-169`(WBS-5.7) | `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` | Audit/Deferred |
| [ISS-175](#iss-175) | `WBS-5.13` | Four-Way Version Consistency | 0.2~0.5 | `ISS-153`(WBS-4.6) | `TST-BLD-14` | K-01 |
| [ISS-176](#iss-176) | `WBS-5.14` | Performance and Soak Tests | 1~2.5 | `ISS-162`(WBS-4.12) | `TST-PERF-03`, `TST-PERF-04`, `TST-PERF-07`, `TST-PERF-06` +8 more | K-01, K-02, K-03, K-04 +9 more |
| [ISS-177](#iss-177) | `WBS-5.15` | Wire Interop with Legacy Module | 0.5~1.5 | `ISS-162`(WBS-4.12), `ISS-101`(WBS-0.86) | `TST-IOP-02`, `TST-SIM-06`, `TST-INT-08`, `TST-API-06` | K-01, K-02, K-03, K-04 +8 more |
| [ISS-178](#iss-178) | `WBS-5.16` | Initial Release | 0.3~0.8 | `ISS-163`(WBS-5.1), `ISS-164`(WBS-5.2), `ISS-165`(WBS-5.3) +16 more | `TST-PERF-02`, `TST-PERF-03`, `TST-PERF-04`, `TST-PERF-05` +3 more | K-01, K-16, K-17 |
| [ISS-179](#iss-179) | `WBS-5.17` | Pinned Consumer Commit Build Table | 0.5~1.5 | `ISS-156`(WBS-4.9) | `TST-INT-18`, `TST-INT-20`, `TST-INT-21`, `TST-API-01` +3 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-180](#iss-180) | `WBS-5.18` | New vcpkg Port and Dependent Port Updates | 0.5~1.5 | `ISS-178`(WBS-5.16) | `TST-BLD-14`, `TST-BLD-02` | K-01, K-14 |
| [ISS-181](#iss-181) | `WBS-5.19` | Real Consumer Combination Coexistence Test | 0.8~2 | `ISS-153`(WBS-4.6), `ISS-100`(WBS-0.85) | `TST-API-07` | K-18 |
| [ISS-182](#iss-182) | `WBS-5.20` | Legacy EOL Notice and Deprecation Marking | 0.2~0.5 | `ISS-188`(WBS-6.1) | `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` +4 more | K-07, K-14, K-15, K-18 |
| [ISS-183](#iss-183) | `WBS-5.21` | `pacs_system` SOUP Change Evidence Package | 0.3~0.8 | `ISS-101`(WBS-0.86), `ISS-158`(WBS-4.11), `ISS-170`(WBS-5.8) | `TST-API-10`, `TST-API-14`, `TST-CHK-01` | K-01 |
| [ISS-184](#iss-184) | `WBS-5.22` | Bind-Default Change Deprecation Release (Conditional) | 0.2~0.8 | `ISS-001`(WBS-0.1), `ISS-178`(WBS-5.16) | `TST-SIM-32`, `TST-SEC-11`, `TST-INT-45`, `TST-API-01` +5 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-185](#iss-185) | `WBS-5.23` | New vs Legacy Performance Comparison | 0.3~1 | `ISS-176`(WBS-5.14), `ISS-099`(WBS-0.97), `ISS-003`(WBS-0.3) | `TST-PERF-01`, `TST-PERF-02`, `TST-PERF-05`, `TST-PERF-06` | K-16 |
| [ISS-186](#iss-186) | `WBS-5.24` | Pre-Migration Corpus and Status-Table Re-Extraction | 0.5~1.5 | `ISS-178`(WBS-5.16), `ISS-156`(WBS-4.9), `ISS-159`(WBS-4.13) +2 more | `TST-CHK-04` | Audit/Deferred |
| [ISS-187](#iss-187) | `WBS-5.25` | Cost Measurement of Enabling Release-Omitted Checks | 0.3~1 | `ISS-176`(WBS-5.14) | `TST-PERF-03`, `TST-PERF-04` | K-16, K-17 |

---

## Detailed Development Issue Specifications

<a id="iss-163"></a>
#### ISS-163 (`WBS-5.1`): G-1, G-5: Blocking Gates and Control-Linkage Jobs

- **Category / Effort**: New · `0.3~0.8 PW` (E3: 2 gates)
- **Deliverable**: Configuration record
- **Predecessor Issues**: `ISS-015`(WBS-0.11), `ISS-152`(WBS-4.5)
- **Traceability Basis**: SC `SC-72`, `SC-64` | RISK `RISK-54`
- **Definition of Done (DoD)**: All supported-OS test jobs and the three control-linkage jobs (audit, mutation, config-effectiveness) are required checks on the release branch, with a record verifying enforcement on a gate-disabled test branch
- **Direct Tests**: `TST-BLD-11`, `TST-BLD-12`
- **Requirement/Control Linked Tests**: `TST-SEC-01`, `TST-SEC-02`, `TST-SEC-03`
- **CI Cells**: `K-01`, `K-07`, `K-13`, `K-19`
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-164"></a>
#### ISS-164 (`WBS-5.2`): G-2, G-3: Sanitizer and Static Analysis Gates

- **Category / Effort**: New · `0.5~1.5 PW` (E3: 2 gates + No basis (provisional) warning cleanup)
- **Deliverable**: Jobs
- **Predecessor Issues**: `ISS-016`(WBS-0.12)
- **Traceability Basis**: REQ `REQ-TST-13` | SC `SC-66`, `SC-67` | RISK `RISK-27`
- **Definition of Done (DoD)**: ASan+UBSan, TSan, and `clang-tidy`/Clang Static Analyzer jobs are blocking gates. `TST-BLD-06` and `TST-CHK-05` pass
- **Direct Tests**: `TST-BLD-06`, `TST-CHK-05`
- **Requirement/Control Linked Tests**: `TST-BLD-11`
- **CI Cells**: `K-01`
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-165"></a>
#### ISS-165 (`WBS-5.3`): G-4: Fuzzing Gate and Batch Fuzzing

- **Category / Effort**: New · `0.5~1.5 PW` (No basis (provisional): fuzzing infrastructure setup experience)
- **Deliverable**: Jobs
- **Predecessor Issues**: `ISS-145`(WBS-3.10)
- **Traceability Basis**: SC `SC-68` | ASM `ASM-65` | RISK `RISK-27`
- **Definition of Done (DoD)**: ClusterFuzzLite jobs run 600 s on PRs and 3,600 s every 6 hours in batch (`ASM-65`), with 72 cumulative hours recorded
- **Direct Tests**: `TST-FUZ-08`
- **Requirement/Control Linked Tests**: `TST-BLD-10`, `TST-BLD-11`
- **CI Cells**: `K-01`, `K-05`, `K-10`, `K-12`
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-166"></a>
#### ISS-166 (`WBS-5.4`): G-6: Banned APIs and Excluded Protocols

- **Category / Effort**: New · `0.5~1.3 PW` (E3: 3 tests)
- **Deliverable**: Jobs
- **Predecessor Issues**: `ISS-127`(WBS-2.1), `ISS-153`(WBS-4.6)
- **Traceability Basis**: REQ `REQ-TST-09` | SC `SC-49`, `SC-73`, `SC-85`
- **Definition of Done (DoD)**: Banned API/pattern check and zero public API check for excluded protocols are blocking gates. `TST-BLD-15`, `TST-SEC-09`, and `TST-BLD-18` pass (test-plan revision, second-review disposition)
- **Direct Tests**: `TST-BLD-15`, `TST-SEC-09`, `TST-BLD-18`
- **Requirement/Control Linked Tests**: `TST-BLD-16`
- **CI Cells**: `K-14`, `K-20`
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing / Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-167"></a>
#### ISS-167 (`WBS-5.5`): G-7: Dependency Pinning and SCA

- **Category / Effort**: New · `0.5~1.5 PW` (E3 + No basis (provisional) tool selection)
- **Deliverable**: Job
- **Predecessor Issues**: `ISS-014`(WBS-0.10)
- **Traceability Basis**: SC `SC-78` | ASM `ASM-74`
- **Definition of Done (DoD)**: Dependency version pinning and SCA (60-day rule) run, with a record confirming the SCA tool recognizes vcpkg dependencies (`ASM-74`). `TST-CHK-09` passes
- **Direct Tests**: `TST-CHK-09`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-168"></a>
#### ISS-168 (`WBS-5.6`): G-8: Allocation-Failure Manual Review

- **Category / Effort**: New · `0.5~1 PW` (No basis (provisional): allocation-site count unknown)
- **Deliverable**: Review record
- **Predecessor Issues**: `ISS-108`(WBS-1.5)
- **Traceability Basis**: RISK `RISK-27`
- **Definition of Done (DoD)**: Every row of the allocation-failure path list (all injection sites of `TST-FLT-12`) has sign-off and verdict ("OK" or defect ID) by a reviewer other than the author; any defect ID has fix and re-review records. Ruled whether `TST-FLT-12` is narrowed to our own allocations (test plan §13 item 13). Non-automated gate status is listed in release-notes known limitations (V2-D-18, threat model AR-18; once test plan confirms pass criteria, promote G-8 to CI gate and close AR-18)
- **Direct Tests**: `TST-FLT-12`
- **CI Cells**: `K-17`
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-169"></a>
#### ISS-169 (`WBS-5.7`): G-9: SBOM, Signatures, and Provenance

- **Category / Effort**: New · `1~2 PW` (E3: 3 artifact types × 0.3~0.6)
- **Deliverable**: Release job
- **Predecessor Issues**: `ISS-015`(WBS-0.11), `ISS-002`(WBS-0.2)
- **Traceability Basis**: SC `SC-76`, `SC-77`
- **Definition of Done (DoD)**: Every release attaches SBOM (SPDX or CycloneDX), signature files, and SLSA provenance as assets. `TST-CHK-07` and `TST-CHK-08` pass
- **Direct Tests**: `TST-CHK-07`, `TST-CHK-08`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-170"></a>
#### ISS-170 (`WBS-5.8`): G-10: Release Notes, Known Defects, and Changelog

- **Category / Effort**: New · `0.5~1.5 PW` (E3: 3 checks)
- **Deliverable**: Docs, check scripts
- **Predecessor Issues**: `ISS-158`(WBS-4.11), `ISS-160`(WBS-4.14), `ISS-082`(WBS-0.77)
- **Traceability Basis**: REQ `REQ-MIG-07`, `REQ-MIG-08`, `REQ-MIG-09`
- **Definition of Done (DoD)**: Release notes, known-defects list (five fields), and a single changelog file exist. `TST-CHK-01`, `TST-CHK-02`, and `TST-API-10` pass
- **Direct Tests**: `TST-CHK-01`, `TST-CHK-02`, `TST-API-10`
- **Requirement/Control Linked Tests**: `TST-API-14`
- **CI Cells**: `K-01`

<a id="iss-171"></a>
#### ISS-171 (`WBS-5.9`): G-11: Threat Model Revision

- **Category / Effort**: New · `0.5~1.5 PW` (No basis (provisional))
- **Deliverable**: Revised threat model
- **Predecessor Issues**: `ISS-162`(WBS-4.12)
- **Traceability Basis**: RISK `RISK-21`, `RISK-23`, `RISK-24`, `RISK-25`, `RISK-27`
- **Definition of Done (DoD)**: Every TH row in `threat-model.md` is marked "checked against implemented build" with changes (including "none") and updated control/test records. All rows in §5.1 (unmitigated threats) and §5.2 (accepted risks) have refreshed statuses. Reviewer is not the threat-model author
- **Predecessor/Phase Gate Tests**: `TST-SEC-01`, `TST-SEC-02`, `TST-BLD-11`, `TST-BLD-18`, `TST-PERF-02` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-13`, `K-16`, `K-20`
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-172"></a>
#### ISS-172 (`WBS-5.10`): `SECURITY.md` and Vulnerability Handling

- **Category / Effort**: New · `0.3~1 PW` (E6)
- **Deliverable**: `SECURITY.md`, procedure
- **Predecessor Issues**: `ISS-027`(WBS-0.23), `ISS-013`(WBS-0.9), `ISS-002`(WBS-0.2)
- **Traceability Basis**: RISK `RISK-14`
- **Definition of Done (DoD)**: `SECURITY.md` per security plan §6 (2-day ack, 14-day triage, 60-day fix, 90-day embargo), private reporting channel, and handling procedure exist in the repository using cadences from `WBS-0.23`
- **Predecessor/Phase Gate Tests**: `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated ABI regression testing (libabigail/abidiff)

<a id="iss-173"></a>
#### ISS-173 (`WBS-5.11`): CI Hardening (Scorecard)

- **Category / Effort**: New · `0.3~0.8 PW` (E3: 1 check)
- **Deliverable**: Job
- **Predecessor Issues**: `ISS-015`(WBS-0.11)
- **Traceability Basis**: SC `SC-75`
- **Definition of Done (DoD)**: Action SHA pinning and Scorecard checks exist. `TST-CHK-06` passes
- **Direct Tests**: `TST-CHK-06`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-174"></a>
#### ISS-174 (`WBS-5.12`): Reproducible Build Job

- **Category / Effort**: New · `0.5~1.5 PW` (No basis (provisional))
- **Deliverable**: Job
- **Predecessor Issues**: `ISS-072`(WBS-0.67), `ISS-169`(WBS-5.7)
- **Traceability Basis**: RISK `RISK-52`
- **Definition of Done (DoD)**: Job verifies identical inputs produce identical outputs per `WBS-0.67` ("judgment" item from security plan §5.4)
- **Predecessor/Phase Gate Tests**: `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)

<a id="iss-175"></a>
#### ISS-175 (`WBS-5.13`): Four-Way Version Consistency

- **Category / Effort**: New · `0.2~0.5 PW` (E3: 1 check)
- **Deliverable**: Job
- **Predecessor Issues**: `ISS-153`(WBS-4.6)
- **Traceability Basis**: REQ `REQ-MIG-03`
- **Definition of Done (DoD)**: Release job compares CMake version, package version, header macro, and Git tag. `TST-BLD-14` passes
- **Direct Tests**: `TST-BLD-14`
- **CI Cells**: `K-01`
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated ABI regression testing (libabigail/abidiff)

<a id="iss-176"></a>
#### ISS-176 (`WBS-5.14`): Performance and Soak Tests

- **Category / Effort**: New · `1~2.5 PW` (E3: 4 tests × 0.25~0.6)
- **Deliverable**: Measurement record
- **Predecessor Issues**: `ISS-162`(WBS-4.12)
- **Traceability Basis**: SC `SC-21`, `SC-29`, `SC-30`, `SC-34` | ASM `ASM-72` | RISK `RISK-04`, `RISK-23`, `RISK-44`
- **Definition of Done (DoD)**: `TST-PERF-03`, `TST-PERF-04`, and `TST-PERF-07` are adjudicated against pass criteria; `TST-PERF-06` is checked only for record presence since its criterion is "record only" (V2-E-25). Runner noise ruling (`ASM-72`) is recorded
- **Direct Tests**: `TST-PERF-03`, `TST-PERF-04`, `TST-PERF-07`, `TST-PERF-06`
- **Requirement/Control Linked Tests**: `TST-SIM-08`, `TST-API-13`, `TST-SIM-27`, `TST-INT-34`, `TST-SEC-04`, `TST-SEC-05`, `TST-SIM-07`, `TST-SIM-28`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +5 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-177"></a>
#### ISS-177 (`WBS-5.15`): Wire Interop with Legacy Module

- **Category / Effort**: New · `0.5~1.5 PW` (E3: 1 test, 7 rows × 0.07~0.2)
- **Deliverable**: Test record
- **Predecessor Issues**: `ISS-162`(WBS-4.12), `ISS-101`(WBS-0.86)
- **Traceability Basis**: REQ `REQ-API-21` | ASM `ASM-34`
- **Definition of Done (DoD)**: `TST-IOP-02` connects legacy (784f226) and new modules over the wire covering plaintext TCP, UDP, and all five TLS combinations from `migration.md` §10.4, with results logged (`migration.md` W-10). Pass criteria for TLS rows (marked "defined by TLS doc, needs verification") received from TLS design owners
- **Direct Tests**: `TST-IOP-02`
- **Requirement/Control Linked Tests**: `TST-SIM-06`, `TST-INT-08`, `TST-API-06`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-178"></a>
#### ISS-178 (`WBS-5.16`): Initial Release

- **Category / Effort**: New · `0.3~0.8 PW` (E6)
- **Deliverable**: Release tag
- **Predecessor Issues**: `ISS-163`(WBS-5.1), `ISS-164`(WBS-5.2), `ISS-165`(WBS-5.3), `ISS-166`(WBS-5.4), `ISS-167`(WBS-5.5), `ISS-168`(WBS-5.6), `ISS-169`(WBS-5.7), `ISS-170`(WBS-5.8), `ISS-171`(WBS-5.9), `ISS-172`(WBS-5.10), `ISS-173`(WBS-5.11), `ISS-174`(WBS-5.12), `ISS-175`(WBS-5.13), `ISS-176`(WBS-5.14), `ISS-177`(WBS-5.15), `ISS-019`(WBS-0.15), `ISS-023`(WBS-0.19), `ISS-187`(WBS-5.25), `ISS-096`(WBS-0.103)
- **Traceability Basis**: RISK `RISK-12`, `RISK-20`, `RISK-18`, `RISK-39`, `RISK-59`
- **Definition of Done (DoD)**: `WBS-5.1`~`WBS-5.15` complete and `common_system` constants revision (`WBS-0.15`) is pinned. Pre-migration items in §11.2 "Migration" row (`TST-PERF-02`~`05`, `TST-PERF-07`, `TST-API-11`) pass and `TST-PERF-06` is recorded. Either zero `REQ-SEC-04` provisional values remain, or each remaining row has user confirmation and a known-limitations entry (`WBS-0.19`). Gate record attaches `tools/build_trace.py` re-run summary line, with any new gaps assigned to tasks or returns. Any gate failure has a defect record and post-fix re-gate record (fix effort excluded; see `roadmap.md` §10 "Excluded Effort"). Tag is cut and public headers are finally frozen
- **Direct Tests**: `TST-PERF-02`, `TST-PERF-03`, `TST-PERF-04`, `TST-PERF-05`, `TST-PERF-07`, `TST-API-11`, `TST-PERF-06`
- **CI Cells**: `K-01`, `K-16`, `K-17`
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated mutation testing (Mull) · Adversarial DoS load testing / Consumer-driven contract testing · Shadow/soak testing / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-179"></a>
#### ISS-179 (`WBS-5.17`): Pinned Consumer Commit Build Table

- **Category / Effort**: Existing material (corpus) · `0.5~1.5 PW` (E5: 7 consumers × 0.07~0.2)
- **Deliverable**: Build table
- **Predecessor Issues**: `ISS-156`(WBS-4.9)
- **Traceability Basis**: REQ `REQ-MIG-15`
- **Definition of Done (DoD)**: Build results (builds cleanly vs N edits required) for all 7 pinned code-consumer commits against the new module are included in release artifacts (`migration.md` W-07)
- **Predecessor/Phase Gate Tests**: `TST-INT-18`, `TST-INT-20`, `TST-INT-21`, `TST-API-01`, `TST-API-07`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-180"></a>
#### ISS-180 (`WBS-5.18`): New vcpkg Port and Dependent Port Updates

- **Category / Effort**: New · `0.5~1.5 PW` (No basis (provisional): port authoring experience)
- **Deliverable**: Port, update PR
- **Predecessor Issues**: `ISS-178`(WBS-5.16)
- **Traceability Basis**: REQ `REQ-MIG-03`, `REQ-MIG-05` | ASM `ASM-28`
- **Definition of Done (DoD)**: New port exists in registry with an e2e test compiling public headers; updates pointing `monitoring` and `pacs` ports to the new port are prepared (`migration.md` W-08). Registry edit ownership follows `ASM-28`
- **Requirement/Control Linked Tests**: `TST-BLD-14`, `TST-BLD-02`
- **CI Cells**: `K-01`, `K-14`
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-181"></a>
#### ISS-181 (`WBS-5.19`): Real Consumer Combination Coexistence Test

- **Category / Effort**: New · `0.8~2 PW` (E3: 2 combinations × 0.4~1)
- **Deliverable**: Test record
- **Predecessor Issues**: `ISS-153`(WBS-4.6), `ISS-100`(WBS-0.85)
- **Traceability Basis**: REQ `REQ-MIG-01` | PV `PV-45` | RISK `RISK-11`
- **Definition of Done (DoD)**: Combinations from `migration.md` §3.4 (`pacs_bridge` non-standalone build with new `messaging_system` + legacy `pacs_system`, and vice versa) built with consumers' `common_system`/`thread_system` versions pass with 0 link errors, 0 ASan ODR findings, 0 TSan findings, and echo passing on both sides (`migration.md` W-09)
- **Direct Tests**: `TST-API-07`
- **CI Cells**: `K-18`
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-182"></a>
#### ISS-182 (`WBS-5.20`): Legacy EOL Notice and Deprecation Marking

- **Category / Effort**: New · `0.2~0.5 PW` (E6)
- **Deliverable**: Notice record
- **Predecessor Issues**: `ISS-188`(WBS-6.1)
- **Traceability Basis**: REQ `REQ-MIG-11` | RISK `RISK-14`
- **Definition of Done (DoD)**: Legacy repo `README`, `SECURITY.md`, and legacy port carry deprecation notice and EOL criteria with notice start timestamp recorded (`migration.md` W-11). Executed when the first consumer enters Phase 6
- **Predecessor/Phase Gate Tests**: `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07`, `TST-API-01`, `TST-API-07`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-07`, `K-14`, `K-15`, `K-18`
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-183"></a>
#### ISS-183 (`WBS-5.21`): `pacs_system` SOUP Change Evidence Package

- **Category / Effort**: New · `0.3~0.8 PW` (E6)
- **Deliverable**: Delivery record
- **Predecessor Issues**: `ISS-101`(WBS-0.86), `ISS-158`(WBS-4.11), `ISS-170`(WBS-5.8)
- **Traceability Basis**: REQ `REQ-MIG-07`, `REQ-MIG-08`, `REQ-MIG-16` | ASM `ASM-27`
- **Definition of Done (DoD)**: Full consolidated behavior-change catalog, known-defects list, X-5 results, and verification evidence delivered to `pacs_system` owners (`migration.md` W-12, `api-compatibility.md` §19 item 7)
- **Requirement/Control Linked Tests**: `TST-API-10`, `TST-API-14`, `TST-CHK-01`
- **CI Cells**: `K-01`
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-184"></a>
#### ISS-184 (`WBS-5.22`): Bind-Default Change Deprecation Release (Conditional)

- **Category / Effort**: New · `0.2~0.8 PW` (E6)
- **Deliverable**: Release record
- **Predecessor Issues**: `ISS-001`(WBS-0.1), `ISS-178`(WBS-5.16)
- **Traceability Basis**: RISK `RISK-28`, `RISK-30`
- **Definition of Done (DoD)**: Only if D10 changes default bind to loopback: ship a release logging warnings on empty bind address, then ship the default-change release after recording consumers specify explicit addresses (`migration.md` W-21, `api-compatibility.md` §19 item 12); otherwise log N/A
- **Predecessor/Phase Gate Tests**: `TST-SIM-32`, `TST-SEC-11`, `TST-INT-45`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-185"></a>
#### ISS-185 (`WBS-5.23`): New vs Legacy Performance Comparison

- **Category / Effort**: New · `0.3~1 PW` (E3: 3 metrics × 0.1~0.3)
- **Deliverable**: Comparison table
- **Predecessor Issues**: `ISS-176`(WBS-5.14), `ISS-099`(WBS-0.97), `ISS-003`(WBS-0.3)
- **Traceability Basis**: REQ `REQ-TST-19` | RISK `RISK-77`
- **Definition of Done (DoD)**: Comparison table of initial release vs 784f226 baseline (`WBS-0.97`) on identical harness and runner, ruling whether throughput, latency (p99), and memory all meet **equal-or-better (0% regression disallowed, confirmed 2026-12-07)**. Any regressed metric is logged as a defect, fixed, and re-measured
- **Predecessor/Phase Gate Tests**: `TST-PERF-01`, `TST-PERF-02`, `TST-PERF-05`, `TST-PERF-06` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-16`

<a id="iss-186"></a>
#### ISS-186 (`WBS-5.24`): Pre-Migration Corpus and Status-Table Re-Extraction

- **Category / Effort**: New · `0.5~1.5 PW` (E5: 7 consumers × 0.05~0.15 (incl. build table rebuild) + corpus job rerun)
- **Deliverable**: Re-extraction record
- **Predecessor Issues**: `ISS-178`(WBS-5.16), `ISS-156`(WBS-4.9), `ISS-159`(WBS-4.13), `ISS-100`(WBS-0.85), `ISS-179`(WBS-5.17)
- **Traceability Basis**: REQ `REQ-MIG-17`, `REQ-MIG-15` | PV `PV-42` | RISK `RISK-73`
- **Definition of Done (DoD)**: Immediately before Phase 6 starts, regenerate corpus (`PV-42`), `migration.md` §2.1 status table, pinned consumer build table (same method as `WBS-5.17`, `REQ-MIG-15`), and "silent" search results from current commits of all 7 code consumers (`migration.md` §4.1 Condition 7). Deltas vs pinned commits are reflected in the behavior-change catalog and guide or documented with reasons (`migration.md` W-23, §4.1 item 7)
- **Requirement/Control Linked Tests**: `TST-CHK-04`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-187"></a>
#### ISS-187 (`WBS-5.25`): Cost Measurement of Enabling Release-Omitted Checks

- **Category / Effort**: New · `0.3~1 PW` (E3: 2 measurements × 2 configs (judgment))
- **Deliverable**: Measurement record, ruling
- **Predecessor Issues**: `ISS-176`(WBS-5.14)
- **Traceability Basis**: RISK `RISK-44`
- **Definition of Done (DoD)**: Measure `TST-PERF-03` and `TST-PERF-04` delta when enabling vs disabling `runtime-architecture.md` §8 "checks omitted in release builds" (loop-thread affinity assert, reaper-list assert, F1 debug assert) in release builds. Define provisional overhead threshold; enable in release if below threshold, or hand off to security plan as accepted risk if above (security plan §4.8, R-22, threat model UT-09)
- **Direct Tests**: `TST-PERF-03`, `TST-PERF-04`
- **CI Cells**: `K-16`, `K-17`
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)
