---
doc_id: "NET-GUID-083"
doc_title: "Epic 0: Phase 0 — Preparation, User Decisions, CI Skeleton, and Pre-Verification (PV)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Epic 0: Phase 0 — Preparation, User Decisions, CI Skeleton, and Pre-Verification (PV)

> **Epic Scope**: 103 development issues (`ISS-001` ~ `ISS-103`)  
> **Canonical Sources**: [`wbs.md`](../execution/wbs.md), [`test-items.md`](../test/test-items.md), [`test-plan.md`](../test/test-plan.md), [`traceability.md`](../execution/traceability.md)  
> **Auto-generated**: `python3 -I tools/build_issues.py` (do not edit manually; every issue is linked to at least one `TST-*` test item.)

## Epic Issue Summary

| Issue ID | WBS | Task Name | Effort (PW) | Predecessors | Linked Tests (Direct · Transitive · Gate) | CI Cells |
|---|---|---|---|---|---|---|
| [ISS-001](#iss-001) | `WBS-0.1` | Obtain Scope Decisions D1~D11 (Initial confirmation completed 2026-12-07) | 0.5~1 | None | `TST-CON-05`, `TST-CON-06`, `TST-FLT-08`, `TST-LIFE-01` +17 more | K-01, K-02, K-03, K-04 +6 more |
| [ISS-002](#iss-002) | `WBS-0.2` | Obtain Security Decisions U-1~U-14 (Initial confirmation completed 2026-12-07) | 0.5~1 | None | `TST-SIM-32`, `TST-SEC-11`, `TST-INT-45`, `TST-CHK-01` +9 more | K-01, K-02, K-03, K-04 +9 more |
| [ISS-003](#iss-003) | `WBS-0.3` | Resolve Requirements §5 Open Questions (Confirmed 2026-12-07) | 0.3~0.8 | `ISS-001`(WBS-0.1) | `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22` +4 more | K-01, K-02, K-04, K-05 +7 more |
| [ISS-004](#iss-004) | `WBS-0.91` | D9 Upstream-Extension Design Investigation and Final Boundary Confirmation | 0.1~0.3 | `ISS-001`(WBS-0.1), `ISS-036`(WBS-0.32), `ISS-091`(WBS-0.98) | `TST-SIM-10`, `TST-INT-01`, `TST-INT-02`, `TST-SIM-13` +15 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-005](#iss-005) | `WBS-0.92` | D10 and D11 Second Confirmation | 0.1~0.3 | `ISS-001`(WBS-0.1), `ISS-041`(WBS-0.37), `ISS-058`(WBS-0.54) +3 more | `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-LIFE-10` +12 more | K-01, K-02, K-03, K-04 +9 more |
| [ISS-006](#iss-006) | `WBS-0.93` | Confirm U-1, U-3, U-8, and U-14 | 0.1~0.3 | `ISS-002`(WBS-0.2), `ISS-070`(WBS-0.65), `ISS-050`(WBS-0.46) +3 more | `TST-SEC-08`, `TST-SEC-10`, `TST-UNIT-04`, `TST-UNIT-16` +4 more | K-01, K-02, K-03, K-04 +11 more |
| [ISS-007](#iss-007) | `WBS-0.4` | Define ADR Adoption Procedure | 0.2~0.5 | None | `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` | Audit/Deferred |
| [ISS-008](#iss-008) | `WBS-0.5` | ADR Adoption Batch A: Hard-to-Reverse Runtime Decisions | 0.3~0.8 | `ISS-007`(WBS-0.4), `ISS-028`(WBS-0.24), `ISS-029`(WBS-0.25) +10 more | `TST-CON-01`, `TST-CON-02`, `TST-PERF-01`, `TST-SIM-10` +14 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-009](#iss-009) | `WBS-0.6` | ADR Adoption Batch B: Remaining Runtime Decisions | 0.2~0.5 | `ISS-007`(WBS-0.4), `ISS-034`(WBS-0.30), `ISS-035`(WBS-0.31) +3 more | `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-UNIT-01` +7 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-010](#iss-010) | `WBS-0.7` | ADR Adoption Batch C: TLS Decisions | 0.2~0.5 | `ISS-007`(WBS-0.4), `ISS-043`(WBS-0.39), `ISS-044`(WBS-0.40) +11 more | `TST-SIM-20`, `TST-SIM-21`, `TST-SIM-24`, `TST-SIM-25` +16 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-011](#iss-011) | `WBS-0.8` | ADR Adoption Batch D and Initial Public Header Freeze | 0.3~0.8 | `ISS-007`(WBS-0.4), `ISS-057`(WBS-0.53), `ISS-058`(WBS-0.54) +16 more | `TST-LIFE-10`, `TST-LIFE-11`, `TST-LIFE-12`, `TST-SEC-01` +7 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-012](#iss-012) | `WBS-0.94` | ADR Adoption Batch C2: Protocol Decisions | 0.1~0.3 | `ISS-007`(WBS-0.4), `ISS-052`(WBS-0.48), `ISS-006`(WBS-0.93) | `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` +3 more | K-01, K-02, K-03, K-04 +9 more |
| [ISS-013](#iss-013) | `WBS-0.9` | Repository Creation and Protection Rules | 0.1~0.3 | `ISS-001`(WBS-0.1) | `TST-BLD-11`, `TST-CHK-10` | K-01, K-13 |
| [ISS-014](#iss-014) | `WBS-0.10` | Build Skeleton and Dependency Pinning | 1~2 | `ISS-013`(WBS-0.9) | `TST-BLD-02`, `TST-BLD-03` | K-14 |
| [ISS-015](#iss-015) | `WBS-0.11` | CI PR Jobs K-01~K-08 and Blocking Enforcement | 1.2~2.5 | `ISS-014`(WBS-0.10) | `TST-BLD-11`, `TST-BLD-12`, `TST-CHK-10` | K-01, K-07, K-13 |
| [ISS-016](#iss-016) | `WBS-0.12` | CI Nightly/Weekly Jobs K-09~K-18 Skeleton | 1~2 | `ISS-015`(WBS-0.11), `ISS-081`(WBS-0.76) | `TST-BLD-06`, `TST-BLD-11` | K-01 |
| [ISS-017](#iss-017) | `WBS-0.13` | Runner Probe Job K-19 | 0.3~0.8 | `ISS-015`(WBS-0.11), `ISS-077`(WBS-0.72) | `TST-BLD-11`, `TST-CHK-10` | K-01, K-13 |
| [ISS-018](#iss-018) | `WBS-0.14` | Request Five New Error Constants in `common_system` | 0.3~0.8 | None | `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-SIM-32` +11 more | K-01, K-02, K-03, K-04 +9 more |
| [ISS-019](#iss-019) | `WBS-0.15` | Verify `common_system` Constants Landed | 0.1~0.3 | `ISS-018`(WBS-0.14) | `TST-UNIT-03`, `TST-UNIT-22` | K-01, K-02, K-04, K-05 +5 more |
| [ISS-020](#iss-020) | `WBS-0.16` | Propose U1~U7 to `thread_system` | 0.3~1 | `ISS-036`(WBS-0.32) | `TST-LIFE-01`, `TST-LIFE-02`, `TST-INT-40` | K-01, K-02, K-03, K-04 +4 more |
| [ISS-021](#iss-021) | `WBS-0.17` | Set Provisional Value for Write-Stall Deadline (`REQ-SEC-04` Row 38) | 0.1~0.3 | None | `TST-UNIT-07`, `TST-UNIT-15`, `TST-UNIT-19`, `TST-UNIT-20` +17 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-022](#iss-022) | `WBS-0.18` | Set Provisional Values for Unvalued Rows of `REQ-SEC-04` | 0.3~0.8 | `ISS-021`(WBS-0.17), `ISS-092`(WBS-0.99) | `TST-UNIT-07`, `TST-UNIT-15`, `TST-UNIT-19`, `TST-UNIT-20` +21 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-023](#iss-023) | `WBS-0.19` | Confirmation Measurement for `REQ-SEC-04` Provisional Values | 1~2 | `ISS-022`(WBS-0.18), `ISS-058`(WBS-0.54), `ISS-092`(WBS-0.99) | `TST-UNIT-07`, `TST-UNIT-15`, `TST-UNIT-19`, `TST-UNIT-20` +17 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-024](#iss-024) | `WBS-0.20` | Finalize `H` and `K_max` Headroom | 0.2~0.5 | `ISS-040`(WBS-0.36), `ISS-054`(WBS-0.50), `ISS-071`(WBS-0.66) | `TST-UNIT-07`, `TST-UNIT-15`, `TST-UNIT-19`, `TST-UNIT-20` +17 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-025](#iss-025) | `WBS-0.21` | Finalize Default Loop Count and Pool Worker Counts | 0.2~0.5 | `ISS-029`(WBS-0.25), `ISS-042`(WBS-0.38), `ISS-058`(WBS-0.54) +1 more | `TST-UNIT-07`, `TST-UNIT-15`, `TST-UNIT-19`, `TST-UNIT-20` +16 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-026](#iss-026) | `WBS-0.22` | Finalize Test Plan §11.4 Provisional Values | 0.2~0.5 | `ISS-015`(WBS-0.11) | `TST-SIM-27`, `TST-PERF-03`, `TST-SEC-05`, `TST-SEC-01` +6 more | K-01, K-02, K-03, K-04 +9 more |
| [ISS-027](#iss-027) | `WBS-0.23` | Finalize Security Plan §6 Cadences | 0.1~0.3 | `ISS-002`(WBS-0.2) | `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` | Audit/Deferred |
| [ISS-028](#iss-028) | `WBS-0.24` | PV-01 Three-Platform Backend Prototype | 2~4 | `ISS-014`(WBS-0.10) | `TST-CON-02`, `TST-FLT-07`, `TST-FLT-08` | K-01, K-02, K-04, K-05 +2 more |
| [ISS-029](#iss-029) | `WBS-0.25` | PV-02 Thread Model A & C Prototype | 1~2 | `ISS-028`(WBS-0.24) | `TST-SIM-10`, `TST-INT-01`, `TST-INT-02`, `TST-SIM-07` +6 more | K-01, K-02, K-03, K-04 +9 more |
| [ISS-030](#iss-030) | `WBS-0.26` | PV-03 Stop Gate and Stop-Only Pump | 1~2.5 | `ISS-028`(WBS-0.24) | `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13` | K-01, K-02, K-03, K-04 +7 more |
| [ISS-031](#iss-031) | `WBS-0.27` | PV-04 Buffer Path | 0.5~1 | `ISS-028`(WBS-0.24), `ISS-058`(WBS-0.54) | `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-API-01` +3 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-032](#iss-032) | `WBS-0.28` | PV-05 Coroutine Awaitable | 0.5~1 | `ISS-028`(WBS-0.24) | `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13` +2 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-033](#iss-033) | `WBS-0.29` | PV-06 Test-Seam Prototype | 1~2 | `ISS-028`(WBS-0.24) | `TST-CON-01`, `TST-CON-02`, `TST-PERF-01`, `TST-FLT-01` +1 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-034](#iss-034) | `WBS-0.30` | PV-07 Windows Details | 0.5~1 | `ISS-028`(WBS-0.24) | `TST-CON-01`, `TST-CON-02`, `TST-PERF-01`, `TST-CON-05` +2 more | K-01, K-02, K-04, K-05 +3 more |
| [ISS-035](#iss-035) | `WBS-0.31` | PV-08 macOS Details | 0.5~1 | `ISS-028`(WBS-0.24) | `TST-CON-01`, `TST-CON-02`, `TST-PERF-01`, `TST-FLT-03` | K-01, K-02, K-04, K-05 +3 more |
| [ISS-036](#iss-036) | `WBS-0.32` | PV-09 `thread_system` Re-Verification | 1~2 | `ISS-014`(WBS-0.10) | `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13` +6 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-037](#iss-037) | `WBS-0.33` | PV-10 Clock Verification | 0.3~0.8 | None | `TST-UNIT-01`, `TST-SIM-02`, `TST-SIM-03`, `TST-SIM-04` +1 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-038](#iss-038) | `WBS-0.34` | PV-11 Timer Scale | 0.5~1 | `ISS-028`(WBS-0.24) | `TST-UNIT-01`, `TST-SIM-02`, `TST-SIM-03`, `TST-SIM-04` +5 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-039](#iss-039) | `WBS-0.35` | PV-12 Observability Verification | 0.3~0.8 | `ISS-028`(WBS-0.24) | `TST-SIM-32`, `TST-SEC-11`, `TST-INT-45` | K-01, K-02, K-03, K-04 +7 more |
| [ISS-040](#iss-040) | `WBS-0.36` | PV-13 `B` and `K` Measurement | 1~2 | `ISS-033`(WBS-0.29), `ISS-045`(WBS-0.41), `ISS-069`(WBS-0.64) | `TST-CON-01`, `TST-CON-02`, `TST-PERF-01`, `TST-SIM-07` +11 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-041](#iss-041) | `WBS-0.37` | PV-14 Reaper Mechanism | 2~4 | `ISS-030`(WBS-0.26), `ISS-036`(WBS-0.32) | `TST-LIFE-12` | K-01, K-02, K-03, K-04 +4 more |
| [ISS-042](#iss-042) | `WBS-0.38` | PV-15 Thread-Count Query | 0.5~1 | `ISS-075`(WBS-0.70) | `TST-CON-01`, `TST-FLT-01`, `TST-SIM-01`, `TST-LIFE-01` | K-01, K-02, K-03, K-04 +7 more |
| [ISS-043](#iss-043) | `WBS-0.39` | PV-20 `SSL_shutdown` Return Values | 0.5~1.5 | `ISS-014`(WBS-0.10) | `TST-SIM-24` | K-01, K-02, K-03, K-04 +6 more |
| [ISS-044](#iss-044) | `WBS-0.40` | PV-21 Transport EOF Determination | 0.3~1 | `ISS-043`(WBS-0.39) | `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13` +4 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-045](#iss-045) | `WBS-0.41` | PV-22 Transform-Layer Prototype | 1.5~3 | `ISS-033`(WBS-0.29), `ISS-043`(WBS-0.39) | `TST-CON-01`, `TST-CON-02`, `TST-PERF-01`, `TST-SIM-07` +12 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-046](#iss-046) | `WBS-0.42` | PV-23 Ticket-Disabled Server and Key Callback | 0.3~1 | `ISS-043`(WBS-0.39) | `TST-INT-26`, `TST-FLT-13`, `TST-INT-18`, `TST-INT-20` +1 more | K-01, K-02, K-03, K-04 +5 more |
| [ISS-047](#iss-047) | `WBS-0.43` | PV-24 Pinned Settings and System Config | 0.3~1 | `ISS-043`(WBS-0.39) | `TST-INT-18`, `TST-INT-20`, `TST-INT-21`, `TST-BLD-04` +7 more | K-01, K-02, K-03, K-04 +6 more |
| [ISS-048](#iss-048) | `WBS-0.44` | PV-25 `ossl_compat` Three-Version Build | 0.3~1 | `ISS-014`(WBS-0.10) | `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-12`, `TST-INT-36` +4 more | K-01, K-02, K-04, K-05 +7 more |
| [ISS-049](#iss-049) | `WBS-0.45` | PV-26 Trust-Anchor Loading | 0.5~1.5 | `ISS-014`(WBS-0.10) | `TST-INT-18`, `TST-INT-20`, `TST-INT-21` | K-01, K-02, K-03, K-04 +4 more |
| [ISS-050](#iss-050) | `WBS-0.46` | PV-27 Keylog Detection | 0.5~1.5 | `ISS-014`(WBS-0.10) | `TST-SEC-08` | K-14, K-22 |
| [ISS-051](#iss-051) | `WBS-0.47` | PV-31 OS Random-Call Verification | 0.3~1 | `ISS-074`(WBS-0.69) | `TST-SEC-08`, `TST-SEC-10`, `TST-UNIT-17`, `TST-FLT-13` +1 more | K-01, K-05, K-14, K-20 +1 more |
| [ISS-052](#iss-052) | `WBS-0.48` | PV-32 Exhaustive HTTP/WebSocket MUST List | 2~4 | None | `TST-CNF-05` | K-13 |
| [ISS-053](#iss-053) | `WBS-0.49` | PV-33 Control Markers and Mutation-Build Prototype | 0.5~1.5 | `ISS-033`(WBS-0.29) | `TST-SEC-01`, `TST-SEC-02`, `TST-SEC-03` | K-01, K-13, K-19 |
| [ISS-054](#iss-054) | `WBS-0.50` | PV-34 First-Flight Bytes and Chain Appending | 1~2 | `ISS-045`(WBS-0.41) | `TST-SIM-27`, `TST-PERF-03`, `TST-SEC-05`, `TST-SIM-20` +14 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-055](#iss-055) | `WBS-0.51` | PV-35 Ticket and Session Callbacks | 0.5~1 | `ISS-046`(WBS-0.42) | `TST-INT-26` | K-01, K-02, K-03, K-04 +4 more |
| [ISS-056](#iss-056) | `WBS-0.52` | PV-36 TLS Client MUST List | 1~3 | None | `TST-CNF-01`, `TST-CNF-02`, `TST-CNF-03`, `TST-CNF-07` | K-15 |
| [ISS-057](#iss-057) | `WBS-0.53` | PV-40 Close Notification on Stop | 0.5~1 | None | `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13` +14 more | K-01, K-02, K-03, K-04 +9 more |
| [ISS-058](#iss-058) | `WBS-0.54` | PV-41 Release Inside Callback and Per-Component Environment | 1~2 | `ISS-036`(WBS-0.32) | `TST-LIFE-10`, `TST-LIFE-11`, `TST-LIFE-12`, `TST-LIFE-01` +7 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-059](#iss-059) | `WBS-0.55` | PV-42 Consumer Usage Corpus | 1~2 | `ISS-014`(WBS-0.10) | `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` +8 more | K-01, K-02, K-04, K-05 +8 more |
| [ISS-060](#iss-060) | `WBS-0.56` | PV-43 Repeated `start` and Auto-Start | 0.3~0.8 | `ISS-059`(WBS-0.55) | `TST-INT-18`, `TST-INT-20`, `TST-INT-21`, `TST-API-01` +3 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-061](#iss-061) | `WBS-0.57` | PV-44 `send` Return-Value Handling | 0.3~0.8 | `ISS-059`(WBS-0.55) | `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-API-01` +9 more | K-01, K-02, K-03, K-04 +9 more |
| [ISS-062](#iss-062) | `WBS-0.58` | PV-45 Forward Declarations and Coexistence Prototype | 0.5~1.5 | `ISS-059`(WBS-0.55) | `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22` +2 more | K-01, K-02, K-04, K-05 +7 more |
| [ISS-063](#iss-063) | `WBS-0.59` | PV-46 Distribution Form | 0.3~0.8 | `ISS-059`(WBS-0.55) | `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22` +2 more | K-01, K-02, K-04, K-05 +7 more |
| [ISS-064](#iss-064) | `WBS-0.60` | PV-47 Socket Adoption and Pool Injection | 0.3~0.8 | `ISS-059`(WBS-0.55) | `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22` +2 more | K-01, K-02, K-04, K-05 +7 more |
| [ISS-065](#iss-065) | `WBS-0.61` | PV-48 Setter Signatures and Per-Session Callbacks | 0.5~1.5 | `ISS-059`(WBS-0.55) | `TST-SIM-12`, `TST-INT-43` | K-01, K-02, K-03, K-04 +7 more |
| [ISS-066](#iss-066) | `WBS-0.62` | PV-49 Error-Value Comparisons | 0.3~0.8 | `ISS-059`(WBS-0.55) | `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22` +3 more | K-01, K-02, K-04, K-05 +7 more |
| [ISS-067](#iss-067) | `WBS-0.63` | PV-50 `wait_for_stop` | 0.2~0.5 | `ISS-059`(WBS-0.55) | `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13` +6 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-068](#iss-068) | `WBS-0.89` | PV-51 Legacy `http_client` Blocking Behavior | 0.2~0.5 | `ISS-059`(WBS-0.55) | `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` +6 more | K-01, K-02, K-04, K-05 +8 more |
| [ISS-069](#iss-069) | `WBS-0.64` | TLS 1.2 Record Size and AEAD Expansion | 0.2~0.5 | None | `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` | Audit/Deferred |
| [ISS-070](#iss-070) | `WBS-0.65` | FIPS-Approved Algorithms (R-9) | 0.5~1 | None | `TST-UNIT-17`, `TST-FLT-13`, `TST-BLD-15`, `TST-CHK-01` +5 more | K-01, K-02, K-03, K-04 +6 more |
| [ISS-071](#iss-071) | `WBS-0.66` | Slow Read and Handshake CPU Asymmetry (R-10) | 0.5~1 | None | `TST-UNIT-01`, `TST-SIM-02`, `TST-SIM-03`, `TST-SIM-04` +8 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-072](#iss-072) | `WBS-0.67` | Reproducible Builds | 0.3~0.8 | None | `TST-BLD-11`, `TST-CHK-10` | K-01, K-13 |
| [ISS-073](#iss-073) | `WBS-0.68` | ABI Comparison Tools (R-16) | 0.3~1 | None | `TST-BLD-11`, `TST-CHK-10` | K-01, K-13 |
| [ISS-074](#iss-074) | `WBS-0.69` | OS Random-Call Properties | 0.3~0.8 | None | `TST-UNIT-17`, `TST-FLT-13`, `TST-BLD-15` | K-20 |
| [ISS-075](#iss-075) | `WBS-0.70` | Three-OS Thread-Count Query Methods (R-17) | 0.2~0.5 | None | `TST-CON-01`, `TST-FLT-01`, `TST-SIM-01`, `TST-CON-05` +4 more | K-01, K-02, K-03, K-04 +6 more |
| [ISS-076](#iss-076) | `WBS-0.71` | Client-Side Conformance Tools | 0.5~1.5 | None | `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` +2 more | K-01, K-02, K-04, K-05 +7 more |
| [ISS-077](#iss-077) | `WBS-0.72` | Runner Ephemeral Port Ranges (R-18) | 0.1~0.3 | None | `TST-BLD-11`, `TST-CHK-10` | K-01, K-13 |
| [ISS-078](#iss-078) | `WBS-0.73` | Requirements Change Request for GAP-PRT-09/10 | 0.2~0.5 | `ISS-052`(WBS-0.48) | `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` | K-01, K-02, K-04, K-05 +7 more |
| [ISS-079](#iss-079) | `WBS-0.74` | Requirements Change Request for TLS Client MUST List | 0.2~0.5 | `ISS-056`(WBS-0.52) | `TST-CNF-01`, `TST-CNF-02`, `TST-CNF-03`, `TST-CNF-07` | K-15 |
| [ISS-080](#iss-080) | `WBS-0.75` | Re-Verify `R4-C107` | 0.2~0.5 | `ISS-059`(WBS-0.55) | `TST-UNIT-03`, `TST-UNIT-22`, `TST-SIM-08`, `TST-API-13` | K-01, K-02, K-03, K-04 +7 more |
| [ISS-081](#iss-081) | `WBS-0.76` | Windows Toolchain Verification | 0.5~1.5 | None | `TST-INT-14`, `TST-BLD-13` | K-09, K-18 |
| [ISS-082](#iss-082) | `WBS-0.77` | Verify `ASM-27` `pacs_system` SOUP Fields | 0.1~0.3 | None | `TST-CHK-01` | Audit/Deferred |
| [ISS-083](#iss-083) | `WBS-0.78` | Re-Verify Un-Cross-Checked R8 Claims | 0.5~1 | None | `TST-UNIT-09`, `TST-FUZ-03`, `TST-HLD-04`, `TST-UNIT-21` +2 more | K-01, K-02, K-04, K-05 +7 more |
| [ISS-084](#iss-084) | `WBS-0.79` | Fuzzing Toolchain Verification | 0.3~0.8 | `ISS-045`(WBS-0.41) | `TST-FUZ-09` | K-11 |
| [ISS-085](#iss-085) | `WBS-0.80` | Conformance Tooling Operational Check | 0.5~1 | `ISS-017`(WBS-0.13) | `TST-CNF-01`, `TST-CNF-02`, `TST-CNF-03`, `TST-CNF-04` | K-15 |
| [ISS-086](#iss-086) | `WBS-0.81` | Loading 4.x `libssl` with 3.5-Built Binary | 0.2~0.5 | `ISS-048`(WBS-0.44) | `TST-INT-36`, `TST-BLD-04`, `TST-BLD-05` | K-04, K-14, K-21 |
| [ISS-087](#iss-087) | `WBS-0.82` | Secret-Zeroization Observation Method | 0.2~0.5 | None | `TST-SEC-10` | K-01, K-05 |
| [ISS-088](#iss-088) | `WBS-0.83` | Feasibility of Demonstration Tests for Audit-Only Controls | 0.2~0.5 | `ISS-053`(WBS-0.49) | `TST-CHK-08` | Audit/Deferred |
| [ISS-089](#iss-089) | `WBS-0.84` | Direct-Implementation Alternative Comparison (`llhttp`) | 0.5~1 | None | `TST-UNIT-01`, `TST-SIM-02`, `TST-SIM-03`, `TST-SIM-04` +13 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-090](#iss-090) | `WBS-0.90` | External Alternatives Study for WebSocket Frame Codec | 0.5~1 | None | `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-02` | K-01, K-02, K-04, K-05 +6 more |
| [ISS-091](#iss-091) | `WBS-0.98` | Research Supplement for Explicit `thread_context` Constructor (`ASM-17`) | 0.1~0.3 | None | `TST-LIFE-01`, `TST-LIFE-02`, `TST-INT-40`, `TST-SIM-32` +9 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-092](#iss-092) | `WBS-0.99` | Research Supplement for IPv6 Address Allocation Granularity (`ASM-85`) | 0.2~0.5 | None | `TST-UNIT-07`, `TST-UNIT-15`, `TST-UNIT-19`, `TST-UNIT-20` +18 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-093](#iss-093) | `WBS-0.100` | PV-52 Legacy Zero-Value Numeric Field Handling | 0.2~0.5 | `ISS-059`(WBS-0.55) | `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` +13 more | K-01, K-02, K-04, K-05 +9 more |
| [ISS-094](#iss-094) | `WBS-0.101` | Research Supplement for `messaging_system` Reconnect Path | 0.1~0.3 | None | `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13` +17 more | K-01, K-02, K-03, K-04 +11 more |
| [ISS-095](#iss-095) | `WBS-0.102` | Test Plan R-30 Verification Bundle (Death Tests, `O-kl` Build, Writable Data Section Check) | 0.3~0.8 | `ISS-014`(WBS-0.10) | `TST-BLD-08`, `TST-SEC-08`, `TST-LIFE-11`, `TST-LIFE-12` | K-01, K-02, K-03, K-04 +6 more |
| [ISS-096](#iss-096) | `WBS-0.103` | Building OCSP-Staple Server and Renegotiation/Compression/Weak-Key Peers (R-30 (4)) | 0.3~0.8 | `ISS-017`(WBS-0.13) | `TST-INT-24`, `TST-INT-25`, `TST-SEC-01`, `TST-SEC-02` +2 more | K-01, K-02, K-03, K-04 +6 more |
| [ISS-097](#iss-097) | `WBS-0.95` | Disposition of Legacy Test Peers | 0.3~1 | None | `TST-BLD-01`, `TST-BLD-07`, `TST-BLD-08`, `TST-BLD-09` | K-01, K-14 |
| [ISS-098](#iss-098) | `WBS-0.96` | Post-Prototype Effort Re-Estimation | 0.3~0.8 | `ISS-028`(WBS-0.24), `ISS-033`(WBS-0.29), `ISS-045`(WBS-0.41) | `TST-BLD-11`, `TST-CHK-10` | K-01, K-13 |
| [ISS-099](#iss-099) | `WBS-0.97` | Legacy Module Performance Baseline Measurement | 1~2.5 | `ISS-016`(WBS-0.12) | `TST-PERF-01`, `TST-PERF-02`, `TST-PERF-05`, `TST-PERF-06` | K-16 |
| [ISS-100](#iss-100) | `WBS-0.85` | Consumer Assumption Verification Bundle and Status-Table Gaps | 1~2.5 | `ISS-059`(WBS-0.55) | `TST-INT-18`, `TST-INT-20`, `TST-INT-21`, `TST-UNIT-04` +13 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-101](#iss-101) | `WBS-0.86` | Legacy Module Reproduction Experiments X-1~X-5, X-7 | 1.2~3 | `ISS-014`(WBS-0.10) | `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13` +13 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-102](#iss-102) | `WBS-0.87` | Legacy Suspected Defects Handling (U-6) | 0.3~1 | `ISS-002`(WBS-0.2), `ISS-101`(WBS-0.86) | `TST-BLD-11`, `TST-CHK-10` | K-01, K-13 |
| [ISS-103](#iss-103) | `WBS-0.88` | Consumer Migration Owners and Order Agreement | 0.3~1 | `ISS-003`(WBS-0.3) | `TST-CHK-04` | Audit/Deferred |

---

## Detailed Development Issue Specifications

### 1.1 User Decisions and Decision Records

<a id="iss-001"></a>
#### ISS-001 (`WBS-0.1`): Obtain Scope Decisions D1~D11 (Initial confirmation completed 2026-12-07)

- **Category / Effort**: Existing material (confirmed scope.md) · `0.5~1 PW` (E6: 11 decisions, meeting prep and record)
- **Deliverable**: Decision record (D1~D11, confirmed)
- **Predecessor Issues**: None
- **Traceability Basis**: ASM `ASM-07`, `ASM-11`, `ASM-55`, `ASM-60` | RISK `RISK-17`, `RISK-28`, `RISK-63`
- **Definition of Done (DoD)**: D1~D11 in `plan/charter/scope.md` were all confirmed via user Q&A on 2026-12-07: recommendations confirmed for D1~D4, D6~D7, D10, D11; **D5 concrete-class compatibility adapters provided**; **D8 Windows 10/11 or newer**; **D9 precede with `thread_system` upstream-extension design investigation (option (f))**. Final confirmation based on related PV and upstream-extension investigation results is performed by follow-up tasks (Follow-up WBS-0.91, WBS-0.92)
- **Predecessor/Phase Gate Tests**: `TST-CON-05`, `TST-CON-06`, `TST-FLT-08`, `TST-LIFE-01`, `TST-LIFE-02`, `TST-INT-40`, `TST-LIFE-10`, `TST-LIFE-11`, `TST-LIFE-12`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07`, `TST-PERF-01`, `TST-PERF-02`, `TST-PERF-05`, `TST-PERF-06` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +2 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-002"></a>
#### ISS-002 (`WBS-0.2`): Obtain Security Decisions U-1~U-14 (Initial confirmation completed 2026-12-07)

- **Category / Effort**: Existing material (security-plan.md §9) · `0.5~1 PW` (E6: 10 decisions)
- **Deliverable**: Decision record (U-n, confirmed)
- **Predecessor Issues**: None
- **Traceability Basis**: ASM `ASM-66`, `ASM-67` | RISK `RISK-16`, `RISK-17`, `RISK-29`, `RISK-41`
- **Definition of Done (DoD)**: All items U-1~U-14 (excluding U-9) in `security-plan.md` §9 were confirmed as recommended on 2026-12-07. Acceptance of `AR-02`, `AR-03`, `AR-04`, `AR-10`, and `AR-12` is established. Final post-PV confirmation of U-1 (FIPS), U-3 (key-logging environment), and U-8 (in-house implementation) is performed by a follow-up task (Follow-up WBS-0.93)
- **Predecessor/Phase Gate Tests**: `TST-SIM-32`, `TST-SEC-11`, `TST-INT-45`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07`, `TST-PERF-01`, `TST-PERF-02`, `TST-PERF-05`, `TST-PERF-06`, `TST-BLD-04`, `TST-INT-18` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +5 more

<a id="iss-003"></a>
#### ISS-003 (`WBS-0.3`): Resolve Requirements §5 Open Questions (Confirmed 2026-12-07)

- **Category / Effort**: Existing material (index.md §5) · `0.3~0.8 PW` (E6: 12 questions)
- **Deliverable**: Decision record (open questions, confirmed)
- **Predecessor Issues**: `ISS-001`(WBS-0.1)
- **Traceability Basis**: REQ `REQ-TST-19` | ASM `ASM-28`, `ASM-10`, `ASM-53` | RISK `RISK-17`, `RISK-03`
- **Definition of Done (DoD)**: The 10 open questions in `index.md` §5, `RISK-03` (acceptance confirmed), and `testability-build.md` §5.4 item 9 (**performance regression tolerance: equal or better, 0% regression confirmed**) were confirmed on 2026-12-07. D5 concrete-class compatibility adapters (Open Question 1) and the 0% performance regression criterion are reflected in the relevant documents
- **Predecessor/Phase Gate Tests**: `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-PERF-01`, `TST-PERF-02`, `TST-PERF-05`, `TST-PERF-06` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-004"></a>
#### ISS-004 (`WBS-0.91`): D9 Upstream-Extension Design Investigation and Final Boundary Confirmation

- **Category / Effort**: New · `0.1~0.3 PW` (E6: 1 decision (upstream study effort re-estimated in WBS-0.96))
- **Deliverable**: Upstream-extension design study, D9 final boundary record
- **Predecessor Issues**: `ISS-001`(WBS-0.1), `ISS-036`(WBS-0.32), `ISS-091`(WBS-0.98)
- **Traceability Basis**: ADR `ADR-009` | RISK `RISK-01`, `RISK-17`, `RISK-72`
- **Definition of Done (DoD)**: Per the 2026-12-07 D9 confirmation (option (f) upstream extension), synthesize the design investigation for extending `thread_system` with I/O multiplexing, timers, and a serial executor (upstream structure, acceptability, impact on existing users) with `PV-09` results to finalize the boundary. If upstream extension is feasible, revise `ADR-009`, `ADR-002`, and `ADR-003` accordingly; if infeasible or rejected, record fallback to the thin-usage option (option (d))
- **Predecessor/Phase Gate Tests**: `TST-SIM-10`, `TST-INT-01`, `TST-INT-02`, `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13`, `TST-LIFE-01`, `TST-LIFE-02`, `TST-INT-40`, `TST-UNIT-01`, `TST-SIM-02`, `TST-SIM-03`, `TST-SIM-04`, `TST-SIM-05`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Property-based testing (RapidCheck) / Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-005"></a>
#### ISS-005 (`WBS-0.92`): D10 and D11 Second Confirmation

- **Category / Effort**: New · `0.1~0.3 PW` (E6: 2 decisions)
- **Deliverable**: Decision record (D10, D11 confirmed)
- **Predecessor Issues**: `ISS-001`(WBS-0.1), `ISS-041`(WBS-0.37), `ISS-058`(WBS-0.54), `ISS-059`(WBS-0.55), `ISS-061`(WBS-0.57), `ISS-100`(WBS-0.85)
- **Traceability Basis**: ADR `ADR-041` | RISK `RISK-02`, `RISK-17`, `RISK-28`, `RISK-30`, `RISK-63`
- **Definition of Done (DoD)**: Present results of `PV-14` (reaper), `PV-41` (release inside callback, F3 cycles, per-component execution environment thread count), `PV-42`·`PV-44` (corpus, `send` return handling), and `WBS-0.85` (`ASM-53` plaintext/no-verify reliance), and record confirmed answers for D10 and D11. Questions use the exact wording of `security-plan.md` §9 U-12 (D11 confirmation: remote peer can terminate process, AR-10) and U-13 (D10 confirmation: compatibility facade listens on all interfaces without TLS) (security plan R-23). Before confirmation, status is "Recommended (awaiting user confirmation)" (ruling J1). The decision record states that accepted risks relying on D10·D11 (AR-02, AR-04, AR-10) take effect only upon this confirmation. If answers differ, reopen affected tasks listed in `roadmap.md` §5.1
- **Predecessor/Phase Gate Tests**: `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-LIFE-10`, `TST-LIFE-11`, `TST-LIFE-12`, `TST-LIFE-01`, `TST-SIM-01`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +5 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-006"></a>
#### ISS-006 (`WBS-0.93`): Confirm U-1, U-3, U-8, and U-14

- **Category / Effort**: New · `0.1~0.3 PW` (E6: 3 decisions)
- **Deliverable**: Decision record (U-1, U-3, U-8 confirmed)
- **Predecessor Issues**: `ISS-002`(WBS-0.2), `ISS-070`(WBS-0.65), `ISS-050`(WBS-0.46), `ISS-052`(WBS-0.48), `ISS-089`(WBS-0.84), `ISS-090`(WBS-0.90)
- **Traceability Basis**: REQ `REQ-IO-29` | RISK `RISK-13`, `RISK-16`, `RISK-17`, `RISK-41`
- **Definition of Done (DoD)**: Confirmed answers recorded after FIPS research (`WBS-0.65`) for U-1, after `PV-27` for U-3, and after `PV-32`, llhttp comparison (`WBS-0.84`), and WebSocket codec alternatives study (`WBS-0.90`) for U-8. Also records answer for U-14 (no detection of post-fork use in child process; threat model TH-58·AR-12), which is the prerequisite for AR-12 acceptance. If any answer differs from the recommendation, keep ADR-027 (U-1, U-3) or ADR-024·025 (U-8) in "Proposed" and log return to architecture owners
- **Predecessor/Phase Gate Tests**: `TST-SEC-08`, `TST-SEC-10`, `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-BLD-04`, `TST-INT-18` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +7 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy)

<a id="iss-007"></a>
#### ISS-007 (`WBS-0.4`): Define ADR Adoption Procedure

- **Category / Effort**: New · `0.2~0.5 PW` (E6)
- **Deliverable**: Adoption procedure document
- **Predecessor Issues**: None
- **Traceability Basis**: RISK `RISK-20`, `RISK-71`
- **Definition of Done (DoD)**: An adoption checklist exists specifying per ADR: (1) PV results from its "Pre-Verification" section, (2) ruling that no "decision-reversing outcome" occurred, (3) related user decisions, and (4) sign-off by at least one reviewer who did not author that ADR or design document (ruling J11). Defines who transitions status from "Proposed" to "Accepted", where it is recorded, and the return path to architecture owners if results reverse the decision
- **Predecessor/Phase Gate Tests**: `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)

<a id="iss-008"></a>
#### ISS-008 (`WBS-0.5`): ADR Adoption Batch A: Hard-to-Reverse Runtime Decisions

- **Category / Effort**: New · `0.3~0.8 PW` (E6: 7 ADRs)
- **Deliverable**: ADR status updates, adoption record
- **Predecessor Issues**: `ISS-007`(WBS-0.4), `ISS-028`(WBS-0.24), `ISS-029`(WBS-0.25), `ISS-030`(WBS-0.26), `ISS-031`(WBS-0.27), `ISS-032`(WBS-0.28), `ISS-033`(WBS-0.29), `ISS-036`(WBS-0.32), `ISS-040`(WBS-0.36), `ISS-041`(WBS-0.37), `ISS-042`(WBS-0.38), `ISS-004`(WBS-0.91), `ISS-098`(WBS-0.96)
- **Traceability Basis**: ADR `ADR-001`, `ADR-002`, `ADR-003`, `ADR-005`, `ADR-009`, `ADR-010`, `ADR-011` | ASM `ASM-03`, `ASM-63` | RISK `RISK-20`
- **Definition of Done (DoD)**: ADR-001, 002, 003, 005, 009, 010, and 011 are marked "Accepted" or have reasons for non-adoption and return records logged. All PVs for each ADR are complete. Disposition records exist for `ASM-03` (N/A since level-triggered is not chosen) and `ASM-63` (io_uring not adopted)
- **Predecessor/Phase Gate Tests**: `TST-CON-01`, `TST-CON-02`, `TST-PERF-01`, `TST-SIM-10`, `TST-INT-01`, `TST-INT-02`, `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13`, `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-SIM-01`, `TST-FLT-01`, `TST-LIFE-01`, `TST-LIFE-02`, `TST-INT-40` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +4 more

<a id="iss-009"></a>
#### ISS-009 (`WBS-0.6`): ADR Adoption Batch B: Remaining Runtime Decisions

- **Category / Effort**: New · `0.2~0.5 PW` (E6: 5 ADRs)
- **Deliverable**: ADR status updates
- **Predecessor Issues**: `ISS-007`(WBS-0.4), `ISS-034`(WBS-0.30), `ISS-035`(WBS-0.31), `ISS-037`(WBS-0.33), `ISS-038`(WBS-0.34), `ISS-039`(WBS-0.35)
- **Traceability Basis**: ADR `ADR-004`, `ADR-006`, `ADR-007`, `ADR-008`, `ADR-012` | RISK `RISK-20`
- **Definition of Done (DoD)**: ADR-004, 006, 007, 008, and 012 are marked "Accepted" or have non-adoption reasons logged
- **Predecessor/Phase Gate Tests**: `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-UNIT-01`, `TST-SIM-02`, `TST-SIM-03`, `TST-SIM-04`, `TST-SIM-05`, `TST-SIM-32`, `TST-SEC-11`, `TST-INT-45` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +4 more

<a id="iss-010"></a>
#### ISS-010 (`WBS-0.7`): ADR Adoption Batch C: TLS Decisions

- **Category / Effort**: New · `0.2~0.5 PW` (E6: 5 ADRs)
- **Deliverable**: ADR status updates
- **Predecessor Issues**: `ISS-007`(WBS-0.4), `ISS-043`(WBS-0.39), `ISS-044`(WBS-0.40), `ISS-045`(WBS-0.41), `ISS-046`(WBS-0.42), `ISS-047`(WBS-0.43), `ISS-048`(WBS-0.44), `ISS-049`(WBS-0.45), `ISS-050`(WBS-0.46), `ISS-051`(WBS-0.47), `ISS-053`(WBS-0.49), `ISS-054`(WBS-0.50), `ISS-055`(WBS-0.51), `ISS-056`(WBS-0.52)
- **Traceability Basis**: ADR `ADR-020`, `ADR-021`, `ADR-022`, `ADR-023`, `ADR-027` | ASM `ASM-43` | RISK `RISK-20`
- **Definition of Done (DoD)**: ADR-020, 021, 022, 023, and 027 are marked "Accepted" or have non-adoption reasons logged. Disposition record exists for `ASM-43` (kTLS out of scope). Protocol decisions (ADR-024~026) are adopted separately in Batch C2 so Phase 3 cores do not wait on TLS PV (V2-E-05)
- **Predecessor/Phase Gate Tests**: `TST-SIM-20`, `TST-SIM-21`, `TST-SIM-24`, `TST-SIM-25`, `TST-INT-18`, `TST-INT-20`, `TST-INT-21`, `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-12`, `TST-INT-36`, `TST-SEC-08`, `TST-SEC-10`, `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-SEC-01`, `TST-SEC-02`, `TST-SEC-03` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing

<a id="iss-011"></a>
#### ISS-011 (`WBS-0.8`): ADR Adoption Batch D and Initial Public Header Freeze

- **Category / Effort**: New · `0.3~0.8 PW` (E6: 11 ADRs)
- **Deliverable**: ADR status updates, freeze-candidate header list
- **Predecessor Issues**: `ISS-007`(WBS-0.4), `ISS-057`(WBS-0.53), `ISS-058`(WBS-0.54), `ISS-059`(WBS-0.55), `ISS-060`(WBS-0.56), `ISS-061`(WBS-0.57), `ISS-062`(WBS-0.58), `ISS-063`(WBS-0.59), `ISS-064`(WBS-0.60), `ISS-065`(WBS-0.61), `ISS-066`(WBS-0.62), `ISS-067`(WBS-0.63), `ISS-005`(WBS-0.92), `ISS-025`(WBS-0.21), `ISS-003`(WBS-0.3), `ISS-002`(WBS-0.2), `ISS-080`(WBS-0.75), `ISS-093`(WBS-0.100), `ISS-094`(WBS-0.101)
- **Traceability Basis**: ADR `ADR-040`, `ADR-041`, `ADR-042`, `ADR-043`, `ADR-044`, `ADR-045`, `ADR-046`, `ADR-047`, `ADR-048`, `ADR-049`, `ADR-050` | RISK `RISK-20`
- **Definition of Done (DoD)**: ADR-040~050 are marked "Accepted" or have non-adoption reasons logged. Adopted only after all hard-to-reverse PVs in `api-compatibility.md` §18 (`PV-41`, `42`, `45`, `46`, `48`, `49`, `50`) complete (`api-compatibility.md` §19 item 2). The public header list and its revision hash are recorded as "freeze candidate". Subsequent public header changes go through the corpus job (Follow-up WBS-4.9). Final freeze occurs at the initial release tag (Follow-up WBS-5.16)
- **Predecessor/Phase Gate Tests**: `TST-LIFE-10`, `TST-LIFE-11`, `TST-LIFE-12`, `TST-SEC-01`, `TST-SEC-02`, `TST-SEC-03`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-UNIT-03` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-012"></a>
#### ISS-012 (`WBS-0.94`): ADR Adoption Batch C2: Protocol Decisions

- **Category / Effort**: New · `0.1~0.3 PW` (E6: 3 ADRs)
- **Deliverable**: ADR status updates
- **Predecessor Issues**: `ISS-007`(WBS-0.4), `ISS-052`(WBS-0.48), `ISS-006`(WBS-0.93)
- **Traceability Basis**: ADR `ADR-024`, `ADR-025`, `ADR-026` | RISK `RISK-13`, `RISK-20`
- **Definition of Done (DoD)**: ADR-024, 025, and 026 are marked "Accepted" or have non-adoption reasons logged. For ADR-025, only the J-1~J-4 decision-point definitions are adopted; decision outcomes are recorded in new ADRs (ADR-028 onward, ADR-025 §3 rev 4). U-8 confirmation is in place
- **Predecessor/Phase Gate Tests**: `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-HLD-02`, `TST-UNIT-08`, `TST-HLD-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +5 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing

### 1.2 Repository, Build, and CI Skeleton

<a id="iss-013"></a>
#### ISS-013 (`WBS-0.9`): Repository Creation and Protection Rules

- **Category / Effort**: New · `0.1~0.3 PW` (E6)
- **Deliverable**: Repository, branch-protection record
- **Predecessor Issues**: `ISS-001`(WBS-0.1)
- **Traceability Basis**: RISK `RISK-17`
- **Definition of Done (DoD)**: Repository exists per D1. Default branch protection (no direct push, required status checks, 1 reviewer) is configured
- **Predecessor/Phase Gate Tests**: `TST-BLD-11`, `TST-CHK-10` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-13`

<a id="iss-014"></a>
#### ISS-014 (`WBS-0.10`): Build Skeleton and Dependency Pinning

- **Category / Effort**: New · `1~2 PW` (No basis (provisional): experience with empty target setup; re-estimated from WBS-0.24 prototype build time)
- **Deliverable**: CMake skeleton, pinned dependency manifest
- **Predecessor Issues**: `ISS-013`(WBS-0.9)
- **Traceability Basis**: REQ `REQ-BLD-11`, `REQ-BLD-13`, `REQ-MIG-05` | ASM `ASM-71`
- **Definition of Done (DoD)**: Empty CMake targets exist for `runtime-architecture.md` §2 targets (core, OS backends, integration, test support) and `ADR-046` target table. `thread_system`, `common_system`, and OpenSSL are version-pinned (vcpkg baseline or source SHA). `TST-BLD-02` and `TST-BLD-03` pass on the empty targets. Build results exist for `thread_system`, `common_system`, and OpenSSL built with TSan instrumentation (K-03 configuration) (`ASM-71`)
- **Direct Tests**: `TST-BLD-02`, `TST-BLD-03`
- **CI Cells**: `K-14`
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)

<a id="iss-015"></a>
#### ISS-015 (`WBS-0.11`): CI PR Jobs K-01~K-08 and Blocking Enforcement

- **Category / Effort**: New · `1.2~2.5 PW` (E3: +1 test + E3: 8 jobs × 0.1~0.25)
- **Deliverable**: Workflow files, cost log
- **Predecessor Issues**: `ISS-014`(WBS-0.10)
- **Traceability Basis**: REQ `REQ-BLD-01`, `REQ-BLD-02` | SC `SC-72` | ASM `ASM-70`, `ASM-60` | RISK `RISK-06`
- **Definition of Done (DoD)**: K-01~K-08 from `test-plan.md` §4.2 run on every PR. No failure-swallowing constructs exist and all are registered as required checks (`TST-BLD-11`). Windows job executes `ctest` (`TST-BLD-12`). Per-PR runtime cost (minutes) is logged and evaluated against the repository owner's provisional cost cap to adjudicate `ASM-70`; if no cap is provided, `ASM-70` is marked "undetermined" and escalated to the risk register (`RISK-53`). `TST-CHK-10` passes and re-runs whenever the matrix grows (test-plan revision, second-review disposition)
- **Direct Tests**: `TST-BLD-11`, `TST-BLD-12`, `TST-CHK-10`
- **CI Cells**: `K-01`, `K-07`, `K-13`
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-016"></a>
#### ISS-016 (`WBS-0.12`): CI Nightly/Weekly Jobs K-09~K-18 Skeleton

- **Category / Effort**: New · `1~2 PW` (E3: 10 jobs × 0.1~0.2)
- **Deliverable**: Workflow files
- **Predecessor Issues**: `ISS-015`(WBS-0.11), `ISS-081`(WBS-0.76)
- **Traceability Basis**: REQ `REQ-TST-13` | SC `SC-67` | RISK `RISK-06`
- **Definition of Done (DoD)**: K-09~K-18 run on their defined schedules. K-09 (Windows ASan) is marked experimental and non-gating in the workflow. If an instrumented standard library is unavailable for K-12 (MSan), its exclusion is recorded
- **Direct Tests**: `TST-BLD-06`
- **Requirement/Control Linked Tests**: `TST-BLD-11`
- **CI Cells**: `K-01`
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-017"></a>
#### ISS-017 (`WBS-0.13`): Runner Probe Job K-19

- **Category / Effort**: New · `0.3~0.8 PW` (E3: 5 probe items × 0.05~0.15)
- **Deliverable**: Probe job, initial output
- **Predecessor Issues**: `ISS-015`(WBS-0.11), `ISS-077`(WBS-0.72)
- **Traceability Basis**: ASM `ASM-62`, `ASM-63` | RISK `RISK-07`
- **Definition of Done (DoD)**: Weekly job reports IPv6 loopback (`ASM-62`), non-loopback addresses, ephemeral port range, Docker availability on `M` and `W` runners, and `io_uring` creation capability (`ASM-63`, log only). Initial run results are recorded
- **Predecessor/Phase Gate Tests**: `TST-BLD-11`, `TST-CHK-10` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-13`
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated ABI regression testing (libabigail/abidiff)

### 1.3 Upstream Changes

<a id="iss-018"></a>
#### ISS-018 (`WBS-0.14`): Request Five New Error Constants in `common_system`

- **Category / Effort**: New · `0.3~0.8 PW` (E6: 5 constants, 1 PR)
- **Deliverable**: Upstream issue/PR
- **Predecessor Issues**: None
- **Traceability Basis**: ADR `ADR-048` | ASM `ASM-33` | RISK `RISK-12`
- **Definition of Done (DoD)**: An issue or PR requests adding `send_queue_full`, `wait_in_callback_context`, `execution_environment_shut_down`, `operation_not_supported`, and `secure_transport_unavailable` to `common_system` with proposed values in the -600 range. (The "four" vs "five" mismatch was closed by updating `api-compatibility.md` §3.1; second review V2-B-09.) Usage of `secure_transport_unavailable` in the request matches ADR-048 §1 (key-logging environment, OpenSSL version mismatch, OpenSSL internal RNG init failure; ruling J4)
- **Predecessor/Phase Gate Tests**: `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-SIM-32`, `TST-SEC-11`, `TST-INT-45`, `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-12`, `TST-INT-36`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-UNIT-03` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +5 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Property-based testing (RapidCheck) / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-019"></a>
#### ISS-019 (`WBS-0.15`): Verify `common_system` Constants Landed

- **Category / Effort**: New · `0.1~0.3 PW` (E6)
- **Deliverable**: Dependency pin update
- **Predecessor Issues**: `ISS-018`(WBS-0.14)
- **Traceability Basis**: ASM `ASM-33` | RISK `RISK-12`
- **Definition of Done (DoD)**: A `common_system` revision (tag or SHA) contains all five constants and the new module's dependency pin points to it. Without this, the initial release is blocked (Follow-up WBS-5.16)
- **Predecessor/Phase Gate Tests**: `TST-UNIT-03`, `TST-UNIT-22` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +1 more

<a id="iss-020"></a>
#### ISS-020 (`WBS-0.16`): Propose U1~U7 to `thread_system`

- **Category / Effort**: New · `0.3~1 PW` (E6: 7 proposals × 0.05~0.15)
- **Deliverable**: 7 upstream issues
- **Predecessor Issues**: `ISS-036`(WBS-0.32)
- **Traceability Basis**: ADR `ADR-009` | ASM `ASM-01` | RISK `RISK-01`
- **Definition of Done (DoD)**: Issues exist proposing ADR-009's U1 (`thread_base` wakeup hook), U2 (self-thread destruction behavior), U3 (explicit `thread_context` constructor), U4 (thread naming), U5 (non-`std` exception capture), U6 (`before_start` error), and U7 (`IExecutor` documentation) to `thread_system`, explicitly noting they are non-blocking. Having no successor is intentional: even if all of U1~U7 are accepted, the responsibilities built directly by this module (`roadmap.md` §5.1 table) do not move into `thread_system` (except ADR-009 revisit condition 4). If `PV-09` shows U1, U2, or U3 is needed, attach the results to those issues
- **Predecessor/Phase Gate Tests**: `TST-LIFE-01`, `TST-LIFE-02`, `TST-INT-40` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08`
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)

### 1.4 Finalizing Provisional Values

<a id="iss-021"></a>
#### ISS-021 (`WBS-0.17`): Set Provisional Value for Write-Stall Deadline (`REQ-SEC-04` Row 38)

- **Category / Effort**: New · `0.1~0.3 PW` (E6)
- **Deliverable**: Provisional value record, requirements CR
- **Predecessor Issues**: None
- **Traceability Basis**: REQ `REQ-SEC-04`, `REQ-TMR-06` | SC `SC-31` | RISK `RISK-15`
- **Definition of Done (DoD)**: A change request with a finite provisional value and confirmation method for row 38 has been sent to the requirements owner, and the working value used by this plan until answered is in the decision record. Phase 1 timer implementation does not start without this value (Follow-up WBS-1.7) (otherwise implementation could default to 0 = disabled)
- **Requirement/Control Linked Tests**: `TST-UNIT-07`, `TST-UNIT-15`, `TST-UNIT-19`, `TST-UNIT-20`, `TST-FLT-11`, `TST-SIM-03`, `TST-SIM-08`, `TST-SIM-09`, `TST-SIM-19`, `TST-SIM-26`, `TST-SIM-27`, `TST-SIM-28` (+9 more)
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Property-based testing (RapidCheck) / Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-022"></a>
#### ISS-022 (`WBS-0.18`): Set Provisional Values for Unvalued Rows of `REQ-SEC-04`

- **Category / Effort**: New · `0.3~0.8 PW` (E6: 9 rows)
- **Deliverable**: Provisional value record
- **Predecessor Issues**: `ISS-021`(WBS-0.17), `ISS-092`(WBS-0.99)
- **Traceability Basis**: REQ `REQ-SEC-04` | SC `SC-02`, `SC-17`, `SC-18`, `SC-20`, `SC-21`, `SC-27`, `SC-28`, `SC-82` | ASM `ASM-85` | RISK `RISK-39`
- **Definition of Done (DoD)**: Numeric provisional values exist for rows without values (2, 17, 20, 21 upper bound, 27, 28, 32) and "≥, provisional" rows (22, 23), each paired with its confirmation measurement target. ADR-023 §2 per-remote-address default limit and IPv6 default prefix length are also set provisionally here (from `WBS-0.99`, `ASM-85`)
- **Requirement/Control Linked Tests**: `TST-UNIT-07`, `TST-UNIT-15`, `TST-UNIT-19`, `TST-UNIT-20`, `TST-FLT-11`, `TST-SIM-03`, `TST-SIM-08`, `TST-SIM-09`, `TST-SIM-19`, `TST-SIM-26`, `TST-SIM-27`, `TST-SIM-28` (+13 more)
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-023"></a>
#### ISS-023 (`WBS-0.19`): Confirmation Measurement for `REQ-SEC-04` Provisional Values

- **Category / Effort**: New · `1~2 PW` (E5: 40 rows × 0.02~0.05)
- **Deliverable**: Confirmed limits table
- **Predecessor Issues**: `ISS-022`(WBS-0.18), `ISS-058`(WBS-0.54), `ISS-092`(WBS-0.99)
- **Traceability Basis**: REQ `REQ-SEC-04` | SC `SC-32` | ASM `ASM-54` | RISK `RISK-39`
- **Definition of Done (DoD)**: A table evaluates normal consumer usage (response sizes, concurrent connect attempts, message sizes) gathered from consumer code and maintainers, ruling "does not block" (`ASM-54`) for each provisional value; blocking values have revised numbers and rationale. Any row remaining provisional has both user confirmation ("ship initial release with provisional value") and a record placing it in release-notes known limitations; without both, initial release is blocked (Follow-up WBS-5.16, V2-E-06)
- **Requirement/Control Linked Tests**: `TST-UNIT-07`, `TST-UNIT-15`, `TST-UNIT-19`, `TST-UNIT-20`, `TST-FLT-11`, `TST-SIM-03`, `TST-SIM-08`, `TST-SIM-09`, `TST-SIM-19`, `TST-SIM-26`, `TST-SIM-27`, `TST-SIM-28` (+9 more)
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-024"></a>
#### ISS-024 (`WBS-0.20`): Finalize `H` and `K_max` Headroom

- **Category / Effort**: New · `0.2~0.5 PW` (E5)
- **Deliverable**: Confirmation record
- **Predecessor Issues**: `ISS-040`(WBS-0.36), `ISS-054`(WBS-0.50), `ISS-071`(WBS-0.66)
- **Traceability Basis**: REQ `REQ-SEC-04` | SC `SC-29`, `SC-30` | ASM `ASM-83` | RISK `RISK-05`
- **Definition of Done (DoD)**: Row 36 `H = ⌈N/4⌉` and row 37 `K_max` 64 KiB headroom are re-evaluated using `PV-13` and `PV-34` measurements. Kept if 0 normal peers hit `K_max`; otherwise a revised formula is recorded
- **Requirement/Control Linked Tests**: `TST-UNIT-07`, `TST-UNIT-15`, `TST-UNIT-19`, `TST-UNIT-20`, `TST-FLT-11`, `TST-SIM-03`, `TST-SIM-08`, `TST-SIM-09`, `TST-SIM-19`, `TST-SIM-26`, `TST-SIM-27`, `TST-SIM-28` (+9 more)
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-025"></a>
#### ISS-025 (`WBS-0.21`): Finalize Default Loop Count and Pool Worker Counts

- **Category / Effort**: New · `0.2~0.5 PW` (E5)
- **Deliverable**: Confirmation record
- **Predecessor Issues**: `ISS-029`(WBS-0.25), `ISS-042`(WBS-0.38), `ISS-058`(WBS-0.54), `ISS-003`(WBS-0.3)
- **Traceability Basis**: REQ `REQ-SEC-04` | ADR `ADR-002`, `ADR-008`, `ADR-041` | RISK `RISK-36`, `RISK-39`
- **Definition of Done (DoD)**: Retention or revision of default loop count N=1, 2 resolver workers, 1 per-component pool worker, 17 KiB receive buffer, 64 KiB per-iteration budget, and 100 ms accept retry is recorded based on `PV-02`, `PV-41`, and `PV-15` measurements (throughput, thread count, resolution latency). Any value kept without measurement is marked "provisionally retained" with a confirmation milestone
- **Requirement/Control Linked Tests**: `TST-UNIT-07`, `TST-UNIT-15`, `TST-UNIT-19`, `TST-UNIT-20`, `TST-FLT-11`, `TST-SIM-03`, `TST-SIM-08`, `TST-SIM-09`, `TST-SIM-19`, `TST-SIM-26`, `TST-SIM-27`, `TST-SIM-28` (+8 more)
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-026"></a>
#### ISS-026 (`WBS-0.22`): Finalize Test Plan §11.4 Provisional Values

- **Category / Effort**: New · `0.2~0.5 PW` (E6: 10 values)
- **Deliverable**: Confirmation record
- **Predecessor Issues**: `ISS-015`(WBS-0.11)
- **Traceability Basis**: RISK `RISK-53`
- **Definition of Done (DoD)**: Retention or revision with basis (measurement, research claim, or "judgment" with rationale) is recorded for each of: CON-02 5 s, CON-08 10k, UNIT-15 4 KiB, PERF-04 1 MiB/h, W×10, T×5, 1,000 seeds, 72 h fuzzing, 7 nightly runs, and mutation target scope. Completed before Phase 1 pass gate
- **Predecessor/Phase Gate Tests**: `TST-SIM-27`, `TST-PERF-03`, `TST-SEC-05`, `TST-SEC-01`, `TST-SEC-02`, `TST-SEC-03`, `TST-PERF-01`, `TST-PERF-02`, `TST-PERF-05`, `TST-PERF-06` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +5 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-027"></a>
#### ISS-027 (`WBS-0.23`): Finalize Security Plan §6 Cadences

- **Category / Effort**: New · `0.1~0.3 PW` (E6: 5 values)
- **Deliverable**: Confirmation record
- **Predecessor Issues**: `ISS-002`(WBS-0.2)
- **Traceability Basis**: RISK `RISK-53`
- **Definition of Done (DoD)**: Retention or revision with basis (research claim or "judgment" with rationale) is recorded for: threat model 6 months, limits 6 months, advisories weekly, batch fuzzing weekly, and EOL notice 6 months
- **Predecessor/Phase Gate Tests**: `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

### 1.5 Pre-Verification (PV)

<a id="iss-028"></a>
#### ISS-028 (`WBS-0.24`): PV-01 Three-Platform Backend Prototype

- **Category / Effort**: New · `2~4 PW` (No basis (provisional): 3 prototypes; re-estimate remaining two after first platform completes)
- **Deliverable**: Prototype code, measurement report
- **Predecessor Issues**: `ISS-014`(WBS-0.10)
- **Traceability Basis**: REQ `REQ-IO-02`, `REQ-IO-04`, `REQ-IO-14` | ADR `ADR-001` | PV `PV-01` | RISK `RISK-19`
- **Definition of Done (DoD)**: Three-platform `io_backend` echo prototypes report results for `REQ-IO-02`, `04`, and `14` tests, memory for 10,000 idle connections, and syscalls per round-trip. Prototype line counts and person-weeks spent are logged as inputs to E8 (measured productivity)
- **Requirement/Control Linked Tests**: `TST-CON-02`, `TST-FLT-07`, `TST-FLT-08`
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy)

<a id="iss-029"></a>
#### ISS-029 (`WBS-0.25`): PV-02 Thread Model A & C Prototype

- **Category / Effort**: New · `1~2 PW` (No basis (provisional): depends on reuse of WBS-0.24 prototype)
- **Deliverable**: Prototype, measurement report
- **Predecessor Issues**: `ISS-028`(WBS-0.24)
- **Traceability Basis**: ADR `ADR-002`, `ADR-006` | PV `PV-02` | ASM `ASM-09` | RISK `RISK-36`
- **Definition of Done (DoD)**: Model A and C prototypes report `REQ-RT-02`, `04`, `20`, and `21` test results and latency distribution of other connections under one hot connection. Consumer integration test results exist for N=1 and N=4 (TSan)
- **Predecessor/Phase Gate Tests**: `TST-SIM-10`, `TST-INT-01`, `TST-INT-02`, `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-API-01`, `TST-API-07`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +5 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Consumer-driven contract testing · Shadow/soak testing / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-030"></a>
#### ISS-030 (`WBS-0.26`): PV-03 Stop Gate and Stop-Only Pump

- **Category / Effort**: New · `1~2.5 PW` (No basis (provisional): ~6 test cases)
- **Deliverable**: Prototype, test results
- **Predecessor Issues**: `ISS-028`(WBS-0.24)
- **Traceability Basis**: ADR `ADR-003` | PV `PV-03` | RISK `RISK-35`
- **Definition of Done (DoD)**: Prototype of gate, in-flight counter, stop-only pump, and execution-environment ownership passes `REQ-RT-08`, `09`, `10`, and `13` tests (two driving modes, two provider implementations), cross-stop of two runtimes, and runtime release inside callback followed by environment destruction with 0 LSan/TSan findings, or records a "decision-reversing outcome"
- **Predecessor/Phase Gate Tests**: `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)

<a id="iss-031"></a>
#### ISS-031 (`WBS-0.27`): PV-04 Buffer Path

- **Category / Effort**: New · `0.5~1 PW` (No basis (provisional))
- **Deliverable**: Measurement report
- **Predecessor Issues**: `ISS-028`(WBS-0.24), `ISS-058`(WBS-0.54)
- **Traceability Basis**: ADR `ADR-005` | PV `PV-04` | ASM `ASM-10`
- **Definition of Done (DoD)**: Copies and allocations per byte for plaintext and TLS echo, plus corpus compile results comparing borrowed-view vs `vector` options. `ASM-10` violation status is ruled
- **Predecessor/Phase Gate Tests**: `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-032"></a>
#### ISS-032 (`WBS-0.28`): PV-05 Coroutine Awaitable

- **Category / Effort**: New · `0.5~1 PW` (No basis (provisional))
- **Deliverable**: Prototype, report
- **Predecessor Issues**: `ISS-028`(WBS-0.24)
- **Traceability Basis**: ADR `ADR-010` | PV `PV-05` | ASM `ASM-69`
- **Definition of Done (DoD)**: Resume thread, resume-on-stop, frame leaks, and sanitizer behavior of awaitables over core handlers are reported. `ASM-69` is adjudicated
- **Predecessor/Phase Gate Tests**: `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13`, `TST-SIM-01`, `TST-INT-01` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing / Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)

<a id="iss-033"></a>
#### ISS-033 (`WBS-0.29`): PV-06 Test-Seam Prototype

- **Category / Effort**: New · `1~2 PW` (No basis (provisional))
- **Deliverable**: Prototype, measurement report
- **Predecessor Issues**: `ISS-028`(WBS-0.24)
- **Traceability Basis**: ADR `ADR-011` | PV `PV-06` | ASM `ASM-18` | RISK `RISK-07`
- **Definition of Done (DoD)**: `sys_api` decorator, simulation backend, and contract test suite pass identical contract tests across all four backends (three OSes + simulation) with indirect-call overhead measured. `ASM-18` ruling and decision on expanding contract cases are recorded
- **Predecessor/Phase Gate Tests**: `TST-CON-01`, `TST-CON-02`, `TST-PERF-01`, `TST-FLT-01`, `TST-SIM-01` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)

<a id="iss-034"></a>
#### ISS-034 (`WBS-0.30`): PV-07 Windows Details

- **Category / Effort**: New · `0.5~1 PW` (No basis (provisional))
- **Deliverable**: Test results
- **Predecessor Issues**: `ISS-028`(WBS-0.24)
- **Traceability Basis**: ADR `ADR-001`, `ADR-004` | PV `PV-07` | ASM `ASM-12`, `ASM-16`
- **Definition of Done (DoD)**: Test results for `ASM-16`, `ConnectEx` path, `SO_UPDATE_*`, handle-inheritance prevention (`ASM-12`), and IOCP completion-packet edge cases
- **Predecessor/Phase Gate Tests**: `TST-CON-01`, `TST-CON-02`, `TST-PERF-01`, `TST-CON-05`, `TST-CON-06`, `TST-FLT-08` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-16`
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)

<a id="iss-035"></a>
#### ISS-035 (`WBS-0.31`): PV-08 macOS Details

- **Category / Effort**: New · `0.5~1 PW` (No basis (provisional))
- **Deliverable**: Verification report
- **Predecessor Issues**: `ISS-028`(WBS-0.24)
- **Traceability Basis**: ADR `ADR-001`, `ADR-004` | PV `PV-08` | ASM `ASM-04`, `ASM-15`
- **Definition of Done (DoD)**: Verification results for `ASM-15`, `ASM-04` (xnu source inspection), and `EV_CLEAR` re-reporting after drain
- **Predecessor/Phase Gate Tests**: `TST-CON-01`, `TST-CON-02`, `TST-PERF-01`, `TST-FLT-03` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-16`

<a id="iss-036"></a>
#### ISS-036 (`WBS-0.32`): PV-09 `thread_system` Re-Verification

- **Category / Effort**: New · `1~2 PW` (E4: 6 checks × 0.15~0.3)
- **Deliverable**: Verification report, prototype
- **Predecessor Issues**: `ISS-014`(WBS-0.10)
- **Traceability Basis**: ADR `ADR-003`, `ADR-008`, `ADR-009` | PV `PV-09` | ASM `ASM-01`, `ASM-02`, `ASM-17`, `ASM-19`, `ASM-101` | RISK `RISK-01`
- **Definition of Done (DoD)**: Re-reading of `R3-C07`, `C14`, `C55`~`C58`, `C101`, and `thread_context` constructor at the pinned SHA, plus results of tests (1)~(6) on the `thread_base` loop-worker prototype. Truth values of `ASM-01`, `ASM-02`, `ASM-17`, `ASM-19`, and `ASM-101` are recorded with runtime evidence. Confirmed that default-argument `thread_context()` constructor paths (`thread_pool`, `thread_worker`, builder) are not used (V2-E-04). Results feed D9 second confirmation (Follow-up WBS-0.91)
- **Predecessor/Phase Gate Tests**: `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13`, `TST-LIFE-01`, `TST-LIFE-02`, `TST-INT-40`, `TST-INT-18`, `TST-INT-20`, `TST-INT-21` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)

<a id="iss-037"></a>
#### ISS-037 (`WBS-0.33`): PV-10 Clock Verification

- **Category / Effort**: New · `0.3~0.8 PW` (E4: 3 platforms)
- **Deliverable**: Verification report
- **Predecessor Issues**: None
- **Traceability Basis**: ADR `ADR-007` | PV `PV-10` | ASM `ASM-14`
- **Definition of Done (DoD)**: OS mapping of `steady_clock` per platform and whether system sleep is included (`ASM-14`) are recorded
- **Predecessor/Phase Gate Tests**: `TST-UNIT-01`, `TST-SIM-02`, `TST-SIM-03`, `TST-SIM-04`, `TST-SIM-05` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +3 more

<a id="iss-038"></a>
#### ISS-038 (`WBS-0.34`): PV-11 Timer Scale

- **Category / Effort**: New · `0.5~1 PW` (No basis (provisional))
- **Deliverable**: Measurement report
- **Predecessor Issues**: `ISS-028`(WBS-0.24)
- **Traceability Basis**: ADR `ADR-007` | PV `PV-11` | RISK `RISK-37`
- **Definition of Done (DoD)**: Comparison of add/cancel overhead at 1k vs 100k timers and deadline implementation strategies
- **Predecessor/Phase Gate Tests**: `TST-UNIT-01`, `TST-SIM-02`, `TST-SIM-03`, `TST-SIM-04`, `TST-SIM-05`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Property-based testing (RapidCheck) / Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy)

<a id="iss-039"></a>
#### ISS-039 (`WBS-0.35`): PV-12 Observability Verification

- **Category / Effort**: New · `0.3~0.8 PW` (No basis (provisional))
- **Deliverable**: Measurement report
- **Predecessor Issues**: `ISS-028`(WBS-0.24)
- **Traceability Basis**: ADR `ADR-012` | PV `PV-12`
- **Definition of Done (DoD)**: Cross-check against `R3-C90` and loop-latency measurement with a slow logger
- **Predecessor/Phase Gate Tests**: `TST-SIM-32`, `TST-SEC-11`, `TST-INT-45` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated ABI regression testing (libabigail/abidiff)

<a id="iss-040"></a>
#### ISS-040 (`WBS-0.36`): PV-13 `B` and `K` Measurement

- **Category / Effort**: New · `1~2 PW` (No basis (provisional): 6 patterns)
- **Deliverable**: Measurement report
- **Predecessor Issues**: `ISS-033`(WBS-0.29), `ISS-045`(WBS-0.41), `ISS-069`(WBS-0.64)
- **Traceability Basis**: ADR `ADR-005`, `ADR-006`, `ADR-011` | PV `PV-13` | ASM `ASM-100`, `ASM-83`, `ASM-84` | RISK `RISK-05`
- **Definition of Done (DoD)**: Maximum `B`, `K`, and `B + K` across defined traffic patterns on TLS/WebSocket connections over the simulation backend, ruling whether `B > C` is 0. Uses TLS 1.2 record-size upper bound claim (`WBS-0.64`) as input. Adjudicates `ASM-83`, `ASM-84`, and `ASM-100`
- **Predecessor/Phase Gate Tests**: `TST-CON-01`, `TST-CON-02`, `TST-PERF-01`, `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-FLT-01`, `TST-SIM-01`, `TST-SIM-27`, `TST-PERF-03`, `TST-SEC-05`, `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy)

<a id="iss-041"></a>
#### ISS-041 (`WBS-0.37`): PV-14 Reaper Mechanism

- **Category / Effort**: New · `2~4 PW` (E4: 10 tests × 0.2~0.4)
- **Deliverable**: Prototype, test results
- **Predecessor Issues**: `ISS-030`(WBS-0.26), `ISS-036`(WBS-0.32)
- **Traceability Basis**: REQ `REQ-RT-27` | ADR `ADR-003`, `ADR-009` | PV `PV-14` | ASM `ASM-101` | RISK `RISK-02`
- **Definition of Done (DoD)**: Tests (1)~(10) from the design table meet criteria on both simulation and real backends. If test (3) exhibits even one missed cycle or false positive, ADR-009 §3-10 is withdrawn and `REQ-RT-27` withdrawal is sent to requirements owners. D11 is re-confirmed based on results
- **Requirement/Control Linked Tests**: `TST-LIFE-12`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08`
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy)

<a id="iss-042"></a>
#### ISS-042 (`WBS-0.38`): PV-15 Thread-Count Query

- **Category / Effort**: New · `0.5~1 PW` (E4: 3 platforms)
- **Deliverable**: Query implementation, measurement report
- **Predecessor Issues**: `ISS-075`(WBS-0.70)
- **Traceability Basis**: ADR `ADR-011` | PV `PV-15`
- **Definition of Done (DoD)**: Three-platform query implementations backed by research claim (`WBS-0.70`), delta checks on create/join, jitter across 1,000 queries, and external thread measurement after `getaddrinfo`. Platforms showing jitter are recorded as "internal counter only"
- **Predecessor/Phase Gate Tests**: `TST-CON-01`, `TST-FLT-01`, `TST-SIM-01`, `TST-LIFE-01` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)

<a id="iss-043"></a>
#### ISS-043 (`WBS-0.39`): PV-20 `SSL_shutdown` Return Values

- **Category / Effort**: New · `0.5~1.5 PW` (E4: 3 cases × 3 versions)
- **Deliverable**: Test harness, results
- **Predecessor Issues**: `ISS-014`(WBS-0.10)
- **Traceability Basis**: REQ `REQ-TLS-10` | ADR `ADR-020` | PV `PV-20` | ASM `ASM-40` | RISK `RISK-43`
- **Definition of Done (DoD)**: Two-endpoint memory BIO pair harness records `SSL_shutdown` return values and `SSL_get_error` across three scenarios on OpenSSL 3.5, 4.0, and 4.1 (`ASM-40`). Closes the "needs verification" note on `REQ-TLS-10`
- **Requirement/Control Linked Tests**: `TST-SIM-24`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +2 more

<a id="iss-044"></a>
#### ISS-044 (`WBS-0.40`): PV-21 Transport EOF Determination

- **Category / Effort**: New · `0.3~1 PW` (E4)
- **Deliverable**: Results
- **Predecessor Issues**: `ISS-043`(WBS-0.39)
- **Traceability Basis**: ADR `ADR-020` | PV `PV-21` | ASM `ASM-41`, `ASM-42` | RISK `RISK-43`
- **Definition of Done (DoD)**: Same harness checks whether `SSL_read` after `BIO_shutdown_wr` and `SSL_RECEIVED_SHUTDOWN` distinguish truncation from graceful close (`ASM-41`, `ASM-42`)
- **Predecessor/Phase Gate Tests**: `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13`, `TST-SIM-20`, `TST-SIM-21`, `TST-SIM-24`, `TST-SIM-25` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more

<a id="iss-045"></a>
#### ISS-045 (`WBS-0.41`): PV-22 Transform-Layer Prototype

- **Category / Effort**: New · `1.5~3 PW` (E4: 7 reqs × 3 versions)
- **Deliverable**: Prototype, results
- **Predecessor Issues**: `ISS-033`(WBS-0.29), `ISS-043`(WBS-0.39)
- **Traceability Basis**: ADR `ADR-020` | PV `PV-22` | ASM `ASM-57`, `ASM-84`, `ASM-100` | RISK `RISK-43`, `RISK-44`
- **Definition of Done (DoD)**: Transform-layer prototype over simulation backend reports `REQ-TLS-02`~`05`, `09`, `12`, `14` test results across three OpenSSL versions, residual `WANT_WRITE`, read-buffer swap impact, and memory usage (`ASM-57`, `ASM-84`)
- **Predecessor/Phase Gate Tests**: `TST-CON-01`, `TST-CON-02`, `TST-PERF-01`, `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-FLT-01`, `TST-SIM-01`, `TST-SIM-20`, `TST-SIM-21`, `TST-SIM-24`, `TST-SIM-25`, `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-12`, `TST-INT-36` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy)

<a id="iss-046"></a>
#### ISS-046 (`WBS-0.42`): PV-23 Ticket-Disabled Server and Key Callback

- **Category / Effort**: New · `0.3~1 PW` (E4)
- **Deliverable**: Results
- **Predecessor Issues**: `ISS-043`(WBS-0.39)
- **Traceability Basis**: ADR `ADR-022` | PV `PV-23` | ASM `ASM-44` | RISK `RISK-34`
- **Definition of Done (DoD)**: Results for zero-ticket issuance and ticket key rotation tests (`ASM-44`)
- **Predecessor/Phase Gate Tests**: `TST-INT-26`, `TST-FLT-13`, `TST-INT-18`, `TST-INT-20`, `TST-INT-21` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +1 more

<a id="iss-047"></a>
#### ISS-047 (`WBS-0.43`): PV-24 Pinned Settings and System Config

- **Category / Effort**: New · `0.3~1 PW` (E4)
- **Deliverable**: Results
- **Predecessor Issues**: `ISS-043`(WBS-0.39)
- **Traceability Basis**: ADR `ADR-022` | PV `PV-24` | ASM `ASM-45`, `ASM-49` | RISK `RISK-33`
- **Definition of Done (DoD)**: Results for rejecting servers without `renegotiation_info` and verifying whether a weakened `openssl.cnf` lowers minimum version or security level (`ASM-45`, `ASM-49`)
- **Predecessor/Phase Gate Tests**: `TST-INT-18`, `TST-INT-20`, `TST-INT-21`, `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-12`, `TST-INT-36`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +2 more

<a id="iss-048"></a>
#### ISS-048 (`WBS-0.44`): PV-25 `ossl_compat` Three-Version Build

- **Category / Effort**: New · `0.3~1 PW` (E4: 3 versions)
- **Deliverable**: Results
- **Predecessor Issues**: `ISS-014`(WBS-0.10)
- **Traceability Basis**: ADR `ADR-021` | PV `PV-25` | ASM `ASM-46`
- **Definition of Done (DoD)**: Zero deprecated warnings across three versions, absence of `SSL_set1_dnsname` in 3.5, and FFDHE blocking in 4.0 verified (`ASM-46`)
- **Predecessor/Phase Gate Tests**: `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-12`, `TST-INT-36`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-049"></a>
#### ISS-049 (`WBS-0.45`): PV-26 Trust-Anchor Loading

- **Category / Effort**: New · `0.5~1.5 PW` (E4: 3 platforms)
- **Deliverable**: Results
- **Predecessor Issues**: `ISS-014`(WBS-0.10)
- **Traceability Basis**: ADR `ADR-022` | PV `PV-26` | ASM `ASM-47`
- **Definition of Done (DoD)**: Loading method per platform, anchor-counting method, and empty-store error behavior verified across three platforms (`ASM-47`)
- **Predecessor/Phase Gate Tests**: `TST-INT-18`, `TST-INT-20`, `TST-INT-21` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08`

<a id="iss-050"></a>
#### ISS-050 (`WBS-0.46`): PV-27 Keylog Detection

- **Category / Effort**: New · `0.5~1.5 PW` (E4)
- **Deliverable**: Results
- **Predecessor Issues**: `ISS-014`(WBS-0.10)
- **Traceability Basis**: REQ `REQ-TLS-33` | ADR `ADR-027` | PV `PV-27` | ASM `ASM-48`, `ASM-82` | RISK `RISK-33`, `RISK-41`
- **Definition of Done (DoD)**: Env-var behavior on builds with/without `enable-sslkeylog` and distro `libssl`, detection method, and black-box test results (`ASM-48`, `ASM-82`). Closes `REQ-TLS-33` "needs verification". Feeds U-3 confirmation (`WBS-0.2`)
- **Requirement/Control Linked Tests**: `TST-SEC-08`
- **CI Cells**: `K-14`, `K-22`

<a id="iss-051"></a>
#### ISS-051 (`WBS-0.47`): PV-31 OS Random-Call Verification

- **Category / Effort**: New · `0.3~1 PW` (E4: 3 platforms)
- **Deliverable**: Verification report
- **Predecessor Issues**: `ISS-074`(WBS-0.69)
- **Traceability Basis**: ADR `ADR-027` | PV `PV-31` | ASM `ASM-59` | RISK `RISK-16`
- **Definition of Done (DoD)**: Pre-init behavior, post-fork behavior, and failure conditions of `getrandom`, `arc4random_buf`, and `BCryptGenRandom` logged as research claims (`WBS-0.69`), with rulings for each minimum supported OS (`ASM-59`)
- **Predecessor/Phase Gate Tests**: `TST-SEC-08`, `TST-SEC-10`, `TST-UNIT-17`, `TST-FLT-13`, `TST-BLD-15` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-05`, `K-14`, `K-20`, `K-22`

<a id="iss-052"></a>
#### ISS-052 (`WBS-0.48`): PV-32 Exhaustive HTTP/WebSocket MUST List

- **Category / Effort**: New · `2~4 PW` (E5: 3 RFCs. No basis (provisional): MUST count unknown; re-estimate after first RFC (6455))
- **Deliverable**: MUST list
- **Predecessor Issues**: None
- **Traceability Basis**: REQ `REQ-PRT-01` | ADR `ADR-024`, `ADR-025`, `ADR-026` | PV `PV-32` | ASM `ASM-52` | RISK `RISK-13`, `RISK-22`, `RISK-26`
- **Definition of Done (DoD)**: Complete list of MUST / MUST NOT clauses from RFC 9110, 9112, and 6455 with responsibility, mapped requirement, and test ID per row. Counts unmapped MUSTs and rules whether any MUST alters architecture (`ASM-52`). Signed off by a reviewer other than the author against RFC text (V2-E-17). Feeds U-8 confirmation
- **Requirement/Control Linked Tests**: `TST-CNF-05`
- **CI Cells**: `K-13`
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing / Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy)

<a id="iss-053"></a>
#### ISS-053 (`WBS-0.49`): PV-33 Control Markers and Mutation-Build Prototype

- **Category / Effort**: New · `0.5~1.5 PW` (No basis (provisional))
- **Deliverable**: Prototype, results
- **Predecessor Issues**: `ISS-033`(WBS-0.29)
- **Traceability Basis**: ADR `ADR-023`, `ADR-050` | PV `PV-33`
- **Definition of Done (DoD)**: Markers, catalog, and mutation build applied to three limits and one policy demonstrate that every mutation fails its tagged test and the audit job detects empty cells
- **Predecessor/Phase Gate Tests**: `TST-SEC-01`, `TST-SEC-02`, `TST-SEC-03` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-13`, `K-19`
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-054"></a>
#### ISS-054 (`WBS-0.50`): PV-34 First-Flight Bytes and Chain Appending

- **Category / Effort**: New · `1~2 PW` (E4: combination count)
- **Deliverable**: Measurement report
- **Predecessor Issues**: `ISS-045`(WBS-0.41)
- **Traceability Basis**: ADR `ADR-020`, `ADR-023` | PV `PV-34` | ASM `ASM-83` | RISK `RISK-05`
- **Definition of Done (DoD)**: Max contiguous handshake bytes vs `F` formula across chain lengths 1~4, key types, CA-name list sizes, three profiles, TLS 1.2/1.3, and HRR. Verifies whether OpenSSL appends chain certs from trust store and how to disable it (closes TLS design §3.6 "needs verification")
- **Predecessor/Phase Gate Tests**: `TST-SIM-27`, `TST-PERF-03`, `TST-SEC-05`, `TST-SIM-20`, `TST-SIM-21`, `TST-SIM-24`, `TST-SIM-25`, `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-12`, `TST-INT-36`, `TST-SEC-01`, `TST-SEC-02`, `TST-SEC-03`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-055"></a>
#### ISS-055 (`WBS-0.51`): PV-35 Ticket and Session Callbacks

- **Category / Effort**: New · `0.5~1 PW` (E4: 3 versions)
- **Deliverable**: Results
- **Predecessor Issues**: `ISS-046`(WBS-0.42)
- **Traceability Basis**: ADR `ADR-022` | PV `PV-35` | RISK `RISK-34`
- **Definition of Done (DoD)**: Return-value semantics, invocation timing, and injected-clock feasibility of server ticket-key callback and client new-session callback across 3.5, 4.0, and 4.1. If injected clock is infeasible, log request to test owner to convert `TST-INT-26` to real-time
- **Direct Tests**: `TST-INT-26`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08`

<a id="iss-056"></a>
#### ISS-056 (`WBS-0.52`): PV-36 TLS Client MUST List

- **Category / Effort**: New · `1~3 PW` (E5. No basis (provisional): MUST count unknown)
- **Deliverable**: MUST list
- **Predecessor Issues**: None
- **Traceability Basis**: REQ `REQ-TST-11` | ADR `ADR-020`, `ADR-022` | PV `PV-36` | RISK `RISK-08`, `RISK-26`
- **Definition of Done (DoD)**: List of MUSTs in RFC sections cited by `REQ-TLS-nn` that fall on "how this library uses OpenSSL", with responsibility, mapped requirement, and test ID per row. Unmapped "this library's responsibility" MUSTs are forwarded to requirements owners. Answers `testability-build.md` §5.4 item 7 (no PV builds this list)
- **Requirement/Control Linked Tests**: `TST-CNF-01`, `TST-CNF-02`, `TST-CNF-03`, `TST-CNF-07`
- **CI Cells**: `K-15`
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-057"></a>
#### ISS-057 (`WBS-0.53`): PV-40 Close Notification on Stop

- **Category / Effort**: Existing material (R4 consumer list) · `0.5~1 PW` (E4: 7 consumers)
- **Deliverable**: Investigation report
- **Predecessor Issues**: None
- **Traceability Basis**: ADR `ADR-043` | PV `PV-40` | RISK `RISK-10`
- **Definition of Done (DoD)**: Inspect 784f226 stop-path code/tests and consumer close-callback bodies to tabulate close-callback invocation counts during stop and cleanup performed exclusively inside close callbacks. If results overturn ADR-043 §6, log return to design owners
- **Predecessor/Phase Gate Tests**: `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07`, `TST-IOP-02`, `TST-CHK-04`, `TST-PERF-01`, `TST-PERF-02`, `TST-PERF-05`, `TST-PERF-06` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +5 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-058"></a>
#### ISS-058 (`WBS-0.54`): PV-41 Release Inside Callback and Per-Component Environment

- **Category / Effort**: New · `1~2 PW` (E4: 7 consumers + prototype)
- **Deliverable**: Investigation report, prototype measurements
- **Predecessor Issues**: `ISS-036`(WBS-0.32)
- **Traceability Basis**: ADR `ADR-041` | PV `PV-41` | ASM `ASM-31`, `ASM-101` | RISK `RISK-02`, `RISK-11`
- **Definition of Done (DoD)**: Survey of consumer component release inside callbacks, self-cycles, and F3 cycles, plus prototype measurements of thread count and resolution latency for 1, 8, and 64 per-component environments (`ASM-31`, `ASM-101`). Feeds D11 second confirmation and pool worker finalization (Follow-up WBS-0.92, WBS-0.21)
- **Predecessor/Phase Gate Tests**: `TST-LIFE-10`, `TST-LIFE-11`, `TST-LIFE-12`, `TST-LIFE-01`, `TST-SIM-01`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-059"></a>
#### ISS-059 (`WBS-0.55`): PV-42 Consumer Usage Corpus

- **Category / Effort**: Existing material (R4 consumer usage records) · `1~2 PW` (E4: 7 consumers)
- **Deliverable**: Corpus, compile report
- **Predecessor Issues**: `ISS-014`(WBS-0.10)
- **Traceability Basis**: ADR `ADR-040`, `ADR-042` | PV `PV-42` | ASM `ASM-20`, `ASM-21`, `ASM-24` | RISK `RISK-11`
- **Definition of Done (DoD)**: Appendix A consumer usage corpus is in the repository, with compile comparison of both return-type options (lines to edit, required headers, warning levels). Records `http_facade::create_server` and compression usage as J-1 inputs (`ASM-20`, `ASM-21`, `ASM-24`)
- **Predecessor/Phase Gate Tests**: `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-HLD-02`, `TST-UNIT-08`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-060"></a>
#### ISS-060 (`WBS-0.56`): PV-43 Repeated `start` and Auto-Start

- **Category / Effort**: Existing material (784f226) · `0.3~0.8 PW` (E4)
- **Deliverable**: Investigation report
- **Predecessor Issues**: `ISS-059`(WBS-0.55)
- **Traceability Basis**: ADR `ADR-042` | PV `PV-43`
- **Definition of Done (DoD)**: Table of 784f226 repeated `start` return values and auto-start behavior at pinned SHA
- **Predecessor/Phase Gate Tests**: `TST-INT-18`, `TST-INT-20`, `TST-INT-21`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +4 more

<a id="iss-061"></a>
#### ISS-061 (`WBS-0.57`): PV-44 `send` Return-Value Handling

- **Category / Effort**: Existing material (corpus) · `0.3~0.8 PW` (E4)
- **Deliverable**: Investigation report
- **Predecessor Issues**: `ISS-059`(WBS-0.55)
- **Traceability Basis**: ADR `ADR-044` | PV `PV-44` | ASM `ASM-23` | RISK `RISK-11`
- **Definition of Done (DoD)**: Counts of consumers discarding, retrying, or disconnecting on `send` return values, plus `-Werror` usage (`ASM-23`)
- **Predecessor/Phase Gate Tests**: `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +5 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-062"></a>
#### ISS-062 (`WBS-0.58`): PV-45 Forward Declarations and Coexistence Prototype

- **Category / Effort**: New · `0.5~1.5 PW` (E4)
- **Deliverable**: Investigation report, prototype
- **Predecessor Issues**: `ISS-059`(WBS-0.55)
- **Traceability Basis**: ADR `ADR-045` | PV `PV-45` | ASM `ASM-32` | RISK `RISK-11`
- **Definition of Done (DoD)**: Inventory of forward declarations, legacy version macros, and cross-consumer network type boundaries, plus coexistence prototype link tests, mixed includes, and same-prefix install results (`ASM-32`)
- **Predecessor/Phase Gate Tests**: `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-063"></a>
#### ISS-063 (`WBS-0.59`): PV-46 Distribution Form

- **Category / Effort**: Existing material (corpus) · `0.3~0.8 PW` (E4)
- **Deliverable**: Investigation report
- **Predecessor Issues**: `ISS-059`(WBS-0.55)
- **Traceability Basis**: ADR `ADR-046` | PV `PV-46` | ASM `ASM-64` | RISK `RISK-09`
- **Definition of Done (DoD)**: Per-consumer triplets, link modes, `dlopen`, and reasons for `/WHOLEARCHIVE` (`ASM-64`)
- **Predecessor/Phase Gate Tests**: `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-064"></a>
#### ISS-064 (`WBS-0.60`): PV-47 Socket Adoption and Pool Injection

- **Category / Effort**: Existing material (corpus) · `0.3~0.8 PW` (E4)
- **Deliverable**: Investigation report
- **Predecessor Issues**: `ISS-059`(WBS-0.55)
- **Traceability Basis**: ADR `ADR-047` | PV `PV-47`
- **Definition of Done (DoD)**: `pacs_bridge` asio-path deployment, asio handle extraction, `file_trans_system` public header usage, and per-platform feasibility
- **Predecessor/Phase Gate Tests**: `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Consumer-driven contract testing · Shadow/soak testing / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-065"></a>
#### ISS-065 (`WBS-0.61`): PV-48 Setter Signatures and Per-Session Callbacks

- **Category / Effort**: New · `0.5~1.5 PW` (E4)
- **Deliverable**: Investigation report, prototype
- **Predecessor Issues**: `ISS-059`(WBS-0.55)
- **Traceability Basis**: REQ `REQ-API-25` | ADR `ADR-043` | PV `PV-48`
- **Definition of Done (DoD)**: 784f226 `messaging_session` setter signatures, observer precedence, session vs server callback relationship, `pacs_system` path prototype `REQ-API-25` results, and identically named member list
- **Requirement/Control Linked Tests**: `TST-SIM-12`, `TST-INT-43`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-066"></a>
#### ISS-066 (`WBS-0.62`): PV-49 Error-Value Comparisons

- **Category / Effort**: Existing material (corpus) · `0.3~0.8 PW` (E4)
- **Deliverable**: Investigation report
- **Predecessor Issues**: `ISS-059`(WBS-0.55)
- **Traceability Basis**: ADR `ADR-048` | PV `PV-49` | ASM `ASM-22` | RISK `RISK-11`
- **Definition of Done (DoD)**: Inventory of consumer comparisons against asio error constants or numeric codes (`ASM-22`)
- **Predecessor/Phase Gate Tests**: `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-UNIT-03`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-067"></a>
#### ISS-067 (`WBS-0.63`): PV-50 `wait_for_stop`

- **Category / Effort**: Existing material (corpus) · `0.2~0.5 PW` (E4)
- **Deliverable**: Investigation report
- **Predecessor Issues**: `ISS-059`(WBS-0.55)
- **Traceability Basis**: ADR `ADR-049` | PV `PV-50`
- **Definition of Done (DoD)**: Pure-virtual status and inventory of consumer overrides and calls inside callbacks
- **Predecessor/Phase Gate Tests**: `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-068"></a>
#### ISS-068 (`WBS-0.89`): PV-51 Legacy `http_client` Blocking Behavior

- **Category / Effort**: Existing material (784f226) · `0.2~0.5 PW` (E4: 2 consumers)
- **Deliverable**: Investigation report
- **Predecessor Issues**: `ISS-059`(WBS-0.55)
- **Traceability Basis**: PV `PV-51` | ASM `ASM-30`
- **Definition of Done (DoD)**: Tabulate whether 784f226 `src/internal/http/http_client` `get/post` block until completion and the call contexts in consumers (`file_trans_system` `cloud_http_client`, `monitoring_system` `http_transport`). If any blocking-dependent call occurs inside a callback, submit a guide-update request. Completes before guide finalization and no later than `file_trans_system` migration (Follow-up WBS-4.14, WBS-6.8)
- **Predecessor/Phase Gate Tests**: `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

### 1.6 Research Supplements

<a id="iss-069"></a>
#### ISS-069 (`WBS-0.64`): TLS 1.2 Record Size and AEAD Expansion

- **Category / Effort**: New · `0.2~0.5 PW` (E5: 1 question)
- **Deliverable**: Research claim
- **Predecessor Issues**: None
- **Traceability Basis**: ASM `ASM-100` | RISK `RISK-05`
- **Definition of Done (DoD)**: Verified claim answers `tls-protocol-security.md` §5.5a (maximum single TLS 1.2 record size and expansion for ECDHE+AEAD suites)
- **Predecessor/Phase Gate Tests**: `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing

<a id="iss-070"></a>
#### ISS-070 (`WBS-0.65`): FIPS-Approved Algorithms (R-9)

- **Category / Effort**: New · `0.5~1 PW` (E5: 2 questions)
- **Deliverable**: Research claim
- **Predecessor Issues**: None
- **Traceability Basis**: RISK `RISK-16`
- **Definition of Done (DoD)**: Verified claim answers `security-plan.md` §10.1 R-9 and adjudicates the relationship between OS random calls and FIPS-approved entropy sources (X-09). Feeds U-1 decision
- **Predecessor/Phase Gate Tests**: `TST-UNIT-17`, `TST-FLT-13`, `TST-BLD-15`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07`, `TST-BLD-04`, `TST-INT-18` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +2 more

<a id="iss-071"></a>
#### ISS-071 (`WBS-0.66`): Slow Read and Handshake CPU Asymmetry (R-10)

- **Category / Effort**: New · `0.5~1 PW` (E5: 2 questions)
- **Deliverable**: Research claim
- **Predecessor Issues**: None
- **Traceability Basis**: RISK `RISK-23`
- **Definition of Done (DoD)**: Verified claim answers security plan R-10; provides evidence for UT-03 defenses (`H`, handshake deadline)
- **Predecessor/Phase Gate Tests**: `TST-UNIT-01`, `TST-SIM-02`, `TST-SIM-03`, `TST-SIM-04`, `TST-SIM-05`, `TST-SIM-27`, `TST-PERF-03`, `TST-SEC-05`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-072"></a>
#### ISS-072 (`WBS-0.67`): Reproducible Builds

- **Category / Effort**: New · `0.3~0.8 PW` (E5: 1 question)
- **Deliverable**: Research claim
- **Predecessor Issues**: None
- **Traceability Basis**: RISK `RISK-52`
- **Definition of Done (DoD)**: Verified claim documents conditions (timestamps, paths, compiler flags) and verification methods for reproducible builds. Answers `testability-build.md` §5.4 item 6
- **Predecessor/Phase Gate Tests**: `TST-BLD-11`, `TST-CHK-10` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-13`
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated ABI regression testing (libabigail/abidiff)

<a id="iss-073"></a>
#### ISS-073 (`WBS-0.68`): ABI Comparison Tools (R-16)

- **Category / Effort**: New · `0.3~1 PW` (E5: 1 question, candidate comparison)
- **Deliverable**: Research claim
- **Predecessor Issues**: None
- **Traceability Basis**: RISK `RISK-09`
- **Definition of Done (DoD)**: Verified claim evaluates candidate tools for public symbol and layout comparison, including C++20 and MSVC support. Answers `testability-build.md` §5.4 item 8 and test plan R-16
- **Predecessor/Phase Gate Tests**: `TST-BLD-11`, `TST-CHK-10` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-13`
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated ABI regression testing (libabigail/abidiff)

<a id="iss-074"></a>
#### ISS-074 (`WBS-0.69`): OS Random-Call Properties

- **Category / Effort**: New · `0.3~0.8 PW` (E5: 3 calls)
- **Deliverable**: Research claim
- **Predecessor Issues**: None
- **Traceability Basis**: ASM `ASM-59` | RISK `RISK-16`
- **Definition of Done (DoD)**: Verified claim documents pre-init, post-fork, and failure semantics of `getrandom`, `arc4random_buf`, and `BCryptGenRandom`. Feeds OS random-call verification (Follow-up WBS-0.47, `PV-31`)
- **Predecessor/Phase Gate Tests**: `TST-UNIT-17`, `TST-FLT-13`, `TST-BLD-15` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-20`

<a id="iss-075"></a>
#### ISS-075 (`WBS-0.70`): Three-OS Thread-Count Query Methods (R-17)

- **Category / Effort**: New · `0.2~0.5 PW` (E5: 3 OSes)
- **Deliverable**: Research claim
- **Predecessor Issues**: None
- **Traceability Basis**: RISK `RISK-51`
- **Definition of Done (DoD)**: Verified claim documents process thread-count query APIs on Linux, macOS, and Windows. Closes "needs verification" in `runtime-architecture.md` §8, ADR-011 §7, and `testability-build.md`
- **Predecessor/Phase Gate Tests**: `TST-CON-01`, `TST-FLT-01`, `TST-SIM-01`, `TST-CON-05`, `TST-CON-06`, `TST-FLT-08`, `TST-CON-02`, `TST-FLT-03` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +2 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-076"></a>
#### ISS-076 (`WBS-0.71`): Client-Side Conformance Tools

- **Category / Effort**: New · `0.5~1.5 PW` (E5: 4 questions)
- **Deliverable**: Research claim
- **Predecessor Issues**: None
- **Traceability Basis**: ASM `ASM-68`, `ASM-75` | RISK `RISK-08`
- **Definition of Done (DoD)**: Verified claim documents tools for testing HTTP/1.1, TLS, and HTTP/2 clients (TLS-Attacker server role, peer HTTP server for client tests, integrating parser into HTTP Garden) (`ASM-68`, `ASM-75`)
- **Predecessor/Phase Gate Tests**: `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-HLD-03`, `TST-HLD-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing

<a id="iss-077"></a>
#### ISS-077 (`WBS-0.72`): Runner Ephemeral Port Ranges (R-18)

- **Category / Effort**: New · `0.1~0.3 PW` (E5: 3 OSes)
- **Deliverable**: Research claim
- **Predecessor Issues**: None
- **Traceability Basis**: RISK `RISK-07`
- **Definition of Done (DoD)**: Verified claim documents ephemeral port ranges on all three GitHub-hosted runner OSes, cross-checked empirically by the probe job (Follow-up WBS-0.13)
- **Predecessor/Phase Gate Tests**: `TST-BLD-11`, `TST-CHK-10` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-13`

<a id="iss-078"></a>
#### ISS-078 (`WBS-0.73`): Requirements Change Request for GAP-PRT-09/10

- **Category / Effort**: New · `0.2~0.5 PW` (E6)
- **Deliverable**: Requirements CR
- **Predecessor Issues**: `ISS-052`(WBS-0.48)
- **Traceability Basis**: RISK `RISK-22`
- **Definition of Done (DoD)**: Draft wording promoting GAP-PRT-09/10 (missing HTTP client-side MUSTs) to requirements based on `PV-32` has been delivered to requirements owners
- **Predecessor/Phase Gate Tests**: `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing

<a id="iss-079"></a>
#### ISS-079 (`WBS-0.74`): Requirements Change Request for TLS Client MUST List

- **Category / Effort**: New · `0.2~0.5 PW` (E6)
- **Deliverable**: Requirements CR
- **Predecessor Issues**: `ISS-056`(WBS-0.52)
- **Traceability Basis**: REQ `REQ-TST-11` | RISK `RISK-26`
- **Definition of Done (DoD)**: Requirements owners notified that `testability-build.md` §5.4 item 7 ("no PV produces the list") is answered by TLS design rev 3 `PV-36`, and unmapped "this library's responsibility" MUSTs from `PV-36` have been submitted as draft requirements
- **Requirement/Control Linked Tests**: `TST-CNF-01`, `TST-CNF-02`, `TST-CNF-03`, `TST-CNF-07`
- **CI Cells**: `K-15`
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing / Automated ABI regression testing (libabigail/abidiff)

### 1.7 Resolving "Needs Verification" Items

<a id="iss-080"></a>
#### ISS-080 (`WBS-0.75`): Re-Verify `R4-C107`

- **Category / Effort**: Existing material (R4) · `0.2~0.5 PW` (E5: 1 claim)
- **Deliverable**: Verification record
- **Predecessor Issues**: `ISS-059`(WBS-0.55)
- **Traceability Basis**: REQ `REQ-API-19` | RISK `RISK-11`
- **Definition of Done (DoD)**: Re-verified claim that none of the 11 consumers use the provider's backpressure API (`api-migration.md` §2, basis for `REQ-API-19`). If false, logged return to requirements owners
- **Requirement/Control Linked Tests**: `TST-UNIT-03`, `TST-UNIT-22`, `TST-SIM-08`, `TST-API-13`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Property-based testing (RapidCheck) / Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-081"></a>
#### ISS-081 (`WBS-0.76`): Windows Toolchain Verification

- **Category / Effort**: New · `0.5~1.5 PW` (E5: 4 questions)
- **Deliverable**: Verification report
- **Predecessor Issues**: None
- **Traceability Basis**: REQ `REQ-API-28` | ASM `ASM-61` | RISK `RISK-06`
- **Definition of Done (DoD)**: Verified whether MSVC ASan and MSVC UBSan can adjudicate `REQ-API-28` and `TST-INT-14`, whether Windows sources can be compiled with Clang for TSA, and how to inspect MSVC hardening flags. Adjudicates TSan alternative (`ASM-61`)
- **Direct Tests**: `TST-INT-14`, `TST-BLD-13`
- **CI Cells**: `K-09`, `K-18`

<a id="iss-082"></a>
#### ISS-082 (`WBS-0.77`): Verify `ASM-27` `pacs_system` SOUP Fields

- **Category / Effort**: New · `0.1~0.3 PW` (E6)
- **Deliverable**: Confirmation record
- **Predecessor Issues**: None
- **Traceability Basis**: REQ `REQ-MIG-08` | ASM `ASM-27`
- **Definition of Done (DoD)**: Consumer maintainer confirms that the five fields of `REQ-MIG-08` match the known-defects list fields accepted by `pacs_system`'s SOUP procedure
- **Requirement/Control Linked Tests**: `TST-CHK-01`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-083"></a>
#### ISS-083 (`WBS-0.78`): Re-Verify Un-Cross-Checked R8 Claims

- **Category / Effort**: New · `0.5~1 PW` (E5: 5 claims)
- **Deliverable**: Verification record
- **Predecessor Issues**: None
- **Traceability Basis**: REQ `REQ-PRT-08`, `REQ-PRT-13`, `REQ-PRT-14`, `REQ-PRT-28`, `REQ-PRT-38` | ASM `ASM-58`
- **Definition of Done (DoD)**: `R8-C213`, `C217`, `C227`, `C240`, and `C244` re-checked against RFC primary text. "Needs verification" markers on mandatory requirements relying solely on them (`REQ-PRT-08`, `REQ-PRT-13` stream-ID part, `REQ-PRT-14` C217 part, `REQ-PRT-28`, `REQ-PRT-38` CRYPTO part) are closed or returned to requirements owners (`ASM-58`)
- **Requirement/Control Linked Tests**: `TST-UNIT-09`, `TST-FUZ-03`, `TST-HLD-04`, `TST-UNIT-21`, `TST-CNF-02`, `TST-HLD-06`
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-11` +3 more

<a id="iss-084"></a>
#### ISS-084 (`WBS-0.79`): Fuzzing Toolchain Verification

- **Category / Effort**: New · `0.3~0.8 PW` (E5: 2 questions)
- **Deliverable**: Verification report
- **Predecessor Issues**: `ISS-045`(WBS-0.41)
- **Traceability Basis**: RISK `RISK-46`
- **Definition of Done (DoD)**: Verified whether AFL++ can run `LLVMFuzzerTestOneInput` entry points directly and whether `TST-FUZ-09` (TLS transform layer wrapping OpenSSL) satisfies fuzz-target invariants (no mutable global state, deterministic)
- **Direct Tests**: `TST-FUZ-09`
- **CI Cells**: `K-11`
- **Recommended Extended Testing (`test-plan.md` §14)**: Property-based testing (RapidCheck)

<a id="iss-085"></a>
#### ISS-085 (`WBS-0.80`): Conformance Tooling Operational Check

- **Category / Effort**: New · `0.5~1 PW` (E5: 4 questions)
- **Deliverable**: Verification report
- **Predecessor Issues**: `ISS-017`(WBS-0.13)
- **Traceability Basis**: ASM `ASM-73` | RISK `RISK-08`
- **Definition of Done (DoD)**: Verified Autobahn report result category names and intermediate-category handling, Docker availability on hosted `M` and `W` runners, OpenSSL CLI options (`s_client -early_data`, etc.), and CI operation of `tlsfuzzer` and `testssl.sh` (`ASM-73`). Autobahn category names satisfy test plan R-30 (1) and are added as an R9 claim
- **Direct Tests**: `TST-CNF-01`, `TST-CNF-02`, `TST-CNF-03`, `TST-CNF-04`
- **CI Cells**: `K-15`
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated ABI regression testing (libabigail/abidiff)

<a id="iss-086"></a>
#### ISS-086 (`WBS-0.81`): Loading 4.x `libssl` with 3.5-Built Binary

- **Category / Effort**: New · `0.2~0.5 PW` (E5)
- **Deliverable**: Verification report
- **Predecessor Issues**: `ISS-048`(WBS-0.44)
- **Traceability Basis**: SC `SC-50`
- **Definition of Done (DoD)**: Verified whether a binary built against OpenSSL 3.5 can load 4.x `libssl` (SONAME and symbol versions), determining feasibility of `TST-INT-36`
- **Direct Tests**: `TST-INT-36`
- **Requirement/Control Linked Tests**: `TST-BLD-04`, `TST-BLD-05`
- **CI Cells**: `K-04`, `K-14`, `K-21`
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-087"></a>
#### ISS-087 (`WBS-0.82`): Secret-Zeroization Observation Method

- **Category / Effort**: New · `0.2~0.5 PW` (E5)
- **Deliverable**: Method record
- **Predecessor Issues**: None
- **Traceability Basis**: SC `SC-60`
- **Definition of Done (DoD)**: Test-only observation point method defined for verifying that original bytes do not remain after `secret_bytes` destruction (`TST-SEC-10`)
- **Direct Tests**: `TST-SEC-10`
- **CI Cells**: `K-01`, `K-05`
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing / Timing & side-channel testing (dudect)

<a id="iss-088"></a>
#### ISS-088 (`WBS-0.83`): Feasibility of Demonstration Tests for Audit-Only Controls

- **Category / Effort**: New · `0.2~0.5 PW` (E5)
- **Deliverable**: Ruling record
- **Predecessor Issues**: `ISS-053`(WBS-0.49)
- **Traceability Basis**: SC `SC-77` | RISK `RISK-54`
- **Definition of Done (DoD)**: Ruled whether demonstration tests can be added for the three "audit-only" controls in test plan §3.6; if feasible, handed off to test owners
- **Requirement/Control Linked Tests**: `TST-CHK-08`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-089"></a>
#### ISS-089 (`WBS-0.84`): Direct-Implementation Alternative Comparison (`llhttp`)

- **Category / Effort**: New · `0.5~1 PW` (E5: 1 candidate × 4 rules)
- **Deliverable**: Comparison report
- **Predecessor Issues**: None
- **Traceability Basis**: ADR `ADR-025` | RISK `RISK-13`
- **Definition of Done (DoD)**: Verified whether `llhttp` (in-scope candidate from ADR-025) satisfies all four rules (no own threads, no socket I/O, no blocking, loop-timer driven) and is a pure I/O-free callback parser. Feeds U-8 confirmation (`WBS-0.2`). `nghttp2`, `grpc++`, OpenSSL QUIC, and zlib/LZ4 are evaluated in their respective decision-point tasks
- **Predecessor/Phase Gate Tests**: `TST-UNIT-01`, `TST-SIM-02`, `TST-SIM-03`, `TST-SIM-04`, `TST-SIM-05`, `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-12`, `TST-INT-36`, `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-HLD-03`, `TST-HLD-04`, `TST-HLD-05`, `TST-HLD-06` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing / Property-based testing (RapidCheck) / Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Timing & side-channel testing (dudect)

<a id="iss-090"></a>
#### ISS-090 (`WBS-0.90`): External Alternatives Study for WebSocket Frame Codec

- **Category / Effort**: New · `0.5~1 PW` (E5: 4 questions × candidate count (No basis (provisional): candidate count unknown; re-estimate once listed))
- **Deliverable**: Research claim, ADR-025 table update request
- **Predecessor Issues**: None
- **Traceability Basis**: REQ `REQ-PRT-24` | ADR `ADR-025` | RISK `RISK-13`
- **Definition of Done (DoD)**: For the WebSocket frame-codec row in ADR-025's current-phase parser comparison table, each external candidate's I/O model (pure byte exchange without own threads or socket I/O), strict mode (rejecting malformed frames), license, and maintenance status are recorded as research claims and populate ADR-025's table. Feeds U-8 confirmation (`WBS-0.2`)
- **Requirement/Control Linked Tests**: `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-02`
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +2 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing / Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)

<a id="iss-091"></a>
#### ISS-091 (`WBS-0.98`): Research Supplement for Explicit `thread_context` Constructor (`ASM-17`)

- **Category / Effort**: Existing material (source read in V2-E-04) · `0.1~0.3 PW` (E5: 1 question)
- **Deliverable**: Research claim
- **Predecessor Issues**: None
- **Traceability Basis**: ADR `ADR-009` | ASM `ASM-17` | RISK `RISK-01`
- **Definition of Done (DoD)**: Explicit `thread_context` constructor (accepting `ILogger`, `IMonitor`) and `thread_context_builder` at pinned `thread_system` SHA are added as research claims passing first-review verification, recording truth value of `ASM-17`. Default-argument `thread_context()` paths in `thread_pool`·`thread_worker`, pool builder paths, and `thread_base` global logger paths (V2-A-04) are also logged as research claims. If already closed by design/research owners, reference that record
- **Predecessor/Phase Gate Tests**: `TST-LIFE-01`, `TST-LIFE-02`, `TST-INT-40`, `TST-SIM-32`, `TST-SEC-11`, `TST-INT-45`, `TST-INT-18`, `TST-INT-20`, `TST-INT-21`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)

<a id="iss-092"></a>
#### ISS-092 (`WBS-0.99`): Research Supplement for IPv6 Address Allocation Granularity (`ASM-85`)

- **Category / Effort**: New · `0.2~0.5 PW` (E5: 1 question)
- **Deliverable**: Research claim, requirements CR
- **Predecessor Issues**: None
- **Traceability Basis**: REQ `REQ-SEC-04` | SC `SC-02` | ASM `ASM-85` | RISK `RISK-21`
- **Definition of Done (DoD)**: Research claim passing first-review verification documents the prefix unit within which an IPv6 peer can rotate source addresses. Feeds requirements owners' ruling on whether per-remote-address limits (`REQ-SEC-04` row 2) count by single address or by prefix
- **Requirement/Control Linked Tests**: `TST-UNIT-07`, `TST-UNIT-15`, `TST-UNIT-19`, `TST-UNIT-20`, `TST-FLT-11`, `TST-SIM-03`, `TST-SIM-08`, `TST-SIM-09`, `TST-SIM-19`, `TST-SIM-26`, `TST-SIM-27`, `TST-SIM-28` (+10 more)
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-093"></a>
#### ISS-093 (`WBS-0.100`): PV-52 Legacy Zero-Value Numeric Field Handling

- **Category / Effort**: Existing material (784f226) · `0.2~0.5 PW` (E4: 3 fields vs consumer configs)
- **Deliverable**: Investigation report
- **Predecessor Issues**: `ISS-059`(WBS-0.55)
- **Traceability Basis**: ADR `ADR-050` | PV `PV-52` | ASM `ASM-35` | RISK `RISK-11`
- **Definition of Done (DoD)**: Read and execute 784f226 `http_client` and `connection_pool` validation code to tabulate how legacy handled HTTP client `timeout <= 0`, pool `pool_size <= 0`, and pool `acquire_timeout < 0`, plus whether consumer configs contain such values (`ASM-35`). If results trigger a "decision-reversing outcome" in `api-compatibility.md` §18 `PV-52`, hand off to design owners (`migration.md` W-25)
- **Predecessor/Phase Gate Tests**: `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-SEC-01`, `TST-SEC-02`, `TST-SEC-03`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +5 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-094"></a>
#### ISS-094 (`WBS-0.101`): Research Supplement for `messaging_system` Reconnect Path

- **Category / Effort**: Existing material (R4) · `0.1~0.3 PW` (E5: 1 claim)
- **Deliverable**: Research claim
- **Predecessor Issues**: None
- **Traceability Basis**: ADR `ADR-042` | PV `PV-43` | ASM `ASM-24`
- **Definition of Done (DoD)**: Reconnect path in `messaging_system` `websocket_transport.cpp` (close notification -> `schedule_reconnect` -> `start` without `stop`) added as an R4 claim with pinned-commit file:line and verified through first review (V2-A-01, API design handoff)
- **Predecessor/Phase Gate Tests**: `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13`, `TST-INT-18`, `TST-INT-20`, `TST-INT-21`, `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +7 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-095"></a>
#### ISS-095 (`WBS-0.102`): Test Plan R-30 Verification Bundle (Death Tests, `O-kl` Build, Writable Data Section Check)

- **Category / Effort**: New · `0.3~0.8 PW` (E5: 3 questions)
- **Deliverable**: Research claim
- **Predecessor Issues**: `ISS-014`(WBS-0.10)
- **Traceability Basis**: Phase/process task
- **Definition of Done (DoD)**: Test plan §12 R-30 items (2) disabling the `abort` dialog on K-07 (Windows) and running death-test child processes under T (TSan), (3) building OpenSSL 3.5 `libssl` with `enable-sslkeylog` (K-22 `O-kl` cell), and (5) tooling to inspect writable data-section symbols (`TST-BLD-08`) are added as R9 claims passing first review. Item (1) Autobahn categories is handled by `WBS-0.80`
- **Direct Tests**: `TST-BLD-08`, `TST-SEC-08`, `TST-LIFE-11`, `TST-LIFE-12`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +2 more

<a id="iss-096"></a>
#### ISS-096 (`WBS-0.103`): Building OCSP-Staple Server and Renegotiation/Compression/Weak-Key Peers (R-30 (4))

- **Category / Effort**: New · `0.3~0.8 PW` (E5: 4 peer types)
- **Deliverable**: Research claim, ruling record
- **Predecessor Issues**: `ISS-017`(WBS-0.13)
- **Traceability Basis**: REQ `REQ-SEC-06` | SC `SC-38`
- **Definition of Done (DoD)**: Methods for building an OpenSSL OCSP-stapling server and peers offering renegotiation, compression, and weak keys are added as R9 claims passing first review, with a ruling on whether `TST-INT-24` and `TST-INT-25` can run against them. Any unbuildable peer is reported to test and security plans as an SC-38 mutation gap. Verified prior to initial release
- **Direct Tests**: `TST-INT-24`, `TST-INT-25`
- **Requirement/Control Linked Tests**: `TST-SEC-01`, `TST-SEC-02`, `TST-CNF-03`, `TST-CNF-04`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +2 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-097"></a>
#### ISS-097 (`WBS-0.95`): Disposition of Legacy Test Peers

- **Category / Effort**: Existing material (testability-build.md §5.1) · `0.3~1 PW` (E5: peer audit + E6: 1 decision)
- **Deliverable**: Decision record, peer list
- **Predecessor Issues**: None
- **Traceability Basis**: REQ `REQ-TST-02` | RISK `RISK-07`
- **Definition of Done (DoD)**: Decision record inventories asio-based test peers in 784f226 `tests/support/` (`R2-C56`, `R2-C57`) and assigns each to an option from `testability-build.md` §5.1: (a) keep asio as a test-only dependency (with a scope ruling that `TST-BLD-01` checks only product/install artifacts and not test targets), (b) rewrite over the simulation backend (`REQ-TST-02`) or new public API (recommended), or (c) drop. If (b), rewritten peers are listed in the simulation backend task (Follow-up WBS-1.5). Regardless of option, the `TST-BLD-01` scope ruling is recorded and communicated to the test plan
- **Direct Tests**: `TST-BLD-01`
- **Requirement/Control Linked Tests**: `TST-BLD-07`, `TST-BLD-08`, `TST-BLD-09`
- **CI Cells**: `K-01`, `K-14`
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-098"></a>
#### ISS-098 (`WBS-0.96`): Post-Prototype Effort Re-Estimation

- **Category / Effort**: New · `0.3~0.8 PW` (E5: 4 phases + E6: user consultation)
- **Deliverable**: Re-estimation table
- **Predecessor Issues**: `ISS-028`(WBS-0.24), `ISS-033`(WBS-0.29), `ISS-045`(WBS-0.41)
- **Traceability Basis**: RISK `RISK-19`, `RISK-61`, `RISK-75`
- **Definition of Done (DoD)**: Re-estimation table recalculating Phase 1~4 `No basis (provisional)` efforts from `WBS-0.24`, `WBS-0.29`, and `WBS-0.41` line counts and person-weeks (E8), updating `wbs.md` effort cells and `roadmap.md` §10. If the revised Phase 0~6 upper bound exceeds the prior upper bound, record user re-confirmation of scope (D2) and platforms (D4) (`roadmap.md` §4 P-2). Each item in `roadmap.md` §10 "Excluded Effort" has an inclusion decision and value recorded
- **Predecessor/Phase Gate Tests**: `TST-BLD-11`, `TST-CHK-10` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-13`

<a id="iss-099"></a>
#### ISS-099 (`WBS-0.97`): Legacy Module Performance Baseline Measurement

- **Category / Effort**: New · `1~2.5 PW` (No basis (provisional): harness size over legacy API unknown; re-estimate after performance test harness design)
- **Deliverable**: Baseline measurement record
- **Predecessor Issues**: `ISS-016`(WBS-0.12)
- **Traceability Basis**: REQ `REQ-TST-17`, `REQ-TST-18`, `REQ-TST-19` | RISK `RISK-77`
- **Definition of Done (DoD)**: Throughput, latency percentiles, and per-connection memory of 784f226 measured with the `REQ-TST-17`~`19` harness on the same runner class as the new performance job (K-16), stored with full reproducibility metadata (date, command, commit, raw output). Legacy mock-object benchmarks (`R2-C57`, `R2-C61`) are not used as baselines. No absolute numeric targets are set (`scope.md` §7)
- **Predecessor/Phase Gate Tests**: `TST-PERF-01`, `TST-PERF-02`, `TST-PERF-05`, `TST-PERF-06` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-16`

### 1.8 Assumption Verification and Legacy Module Experiments

<a id="iss-100"></a>
#### ISS-100 (`WBS-0.85`): Consumer Assumption Verification Bundle and Status-Table Gaps

- **Category / Effort**: Existing material (corpus) · `1~2.5 PW` (E5: 8 assumptions + 9 status columns × 7 consumers)
- **Deliverable**: Assumption table, status-table evidence
- **Predecessor Issues**: `ISS-059`(WBS-0.55)
- **Traceability Basis**: ASM `ASM-13`, `ASM-20`, `ASM-24`, `ASM-25`, `ASM-26`, `ASM-29`, `ASM-30`, `ASM-34`, `ASM-53` | RISK `RISK-11`
- **Definition of Done (DoD)**: Truth values with evidence recorded for `ASM-13`, `ASM-24`, `ASM-25`, `ASM-26`, `ASM-29`, `ASM-30`, `ASM-34`, and `ASM-53` from corpus and consumer maintainers. Every "not in research" / "needs verification" cell in `migration.md` §2.1 status table (`-Werror`/`/WX` across 7 consumers, `monitoring_system` pinning, `pacs_bridge` `verify_cert` and peer TLS version, `http_facade` role, deployments enabling default-OFF paths, inter-consumer wire links and UDP interop, `wss://` usage, `cipher_list` usage) has file:line evidence or maintainer response (`migration.md` W-02). Cells overlapping PVs defer to PV results. `ASM-53` (no reliance on plaintext default, disabled verification, or TLS 1.2 pinning) has one row per consumer. False assumptions are escalated to risk register and requirements owners
- **Predecessor/Phase Gate Tests**: `TST-INT-18`, `TST-INT-20`, `TST-INT-21`, `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-101"></a>
#### ISS-101 (`WBS-0.86`): Legacy Module Reproduction Experiments X-1~X-5, X-7

- **Category / Effort**: New · `1.2~3 PW` (E4: 6 experiments × 0.2~0.5)
- **Deliverable**: Experiment report
- **Predecessor Issues**: `ISS-014`(WBS-0.10)
- **Traceability Basis**: ASM `ASM-13` | RISK `RISK-14`
- **Definition of Done (DoD)**: Results of running test plan §8 experiments on 784f226: X-1 (TLS floor), X-2 (HTTP limit+1 ASan), X-3 (WebSocket length overflow UBSan), X-4 (stack access after TLS timeout ASan), and X-5 (concurrent `send`). Feeds Appendix B and U-6 handling. Also runs X-7 (self `stop()` inside legacy server/client receive callback on 784f226; deadlock if not returned within 10 s provisional) to adjudicate the callback-`stop` deadlock portion of `ASM-13`. X-6 runs in J-2 (same task as `migration.md` W-03)
- **Predecessor/Phase Gate Tests**: `TST-SIM-13`, `TST-SIM-14`, `TST-INT-11`, `TST-INT-13`, `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-HLD-03`, `TST-HLD-04`, `TST-API-01`, `TST-API-07`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated mutation testing (Mull) · Adversarial DoS load testing / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-102"></a>
#### ISS-102 (`WBS-0.87`): Legacy Suspected Defects Handling (U-6)

- **Category / Effort**: New · `0.3~1 PW` (E6: 6 items)
- **Deliverable**: Private disclosure record
- **Predecessor Issues**: `ISS-002`(WBS-0.2), `ISS-101`(WBS-0.86)
- **Traceability Basis**: RISK `RISK-14`, `RISK-17`
- **Definition of Done (DoD)**: Per U-6 decision (recommended option (c)), reproduction results for the six statically inferred items (`R2-C75`, `C111`, `C112`, `C114`, `C116`, `C117`) are privately disclosed to legacy repository maintainers (or handled per alternate U-6 choice if changed)
- **Predecessor/Phase Gate Tests**: `TST-BLD-11`, `TST-CHK-10` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-13`

<a id="iss-103"></a>
#### ISS-103 (`WBS-0.88`): Consumer Migration Owners and Order Agreement

- **Category / Effort**: New · `0.3~1 PW` (E6: 9 targets)
- **Deliverable**: Agreement record
- **Predecessor Issues**: `ISS-003`(WBS-0.3)
- **Traceability Basis**: REQ `REQ-MIG-17` | ASM `ASM-28` | RISK `RISK-17`, `RISK-74`
- **Definition of Done (DoD)**: Named owners and `migration.md` §4.2 sequence (or alternate sequence with rationale) recorded for all 7 code consumers, `dicom_viewer`, and `vcpkg-registry`. User decision on whether migration is performed directly or delegated is recorded (`migration.md` W-01). Records who updates consumer CI for Step 4 (dual-build nightly runs) and each owner's available capacity; unavailability feeds sequence revision
- **Requirement/Control Linked Tests**: `TST-CHK-04`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Consumer-driven contract testing · Shadow/soak testing / Automated ABI regression testing (libabigail/abidiff)
