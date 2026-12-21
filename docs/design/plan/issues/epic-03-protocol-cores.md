---
doc_id: "NET-GUID-086"
doc_title: "Epic 3: Phase 3 — Protocol Cores and Adapters (HTTP/1.1 Client · WebSocket)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Epic 3: Phase 3 — Protocol Cores and Adapters (HTTP/1.1 Client · WebSocket)

> **Epic Scope**: 12 development issues (`ISS-136` ~ `ISS-147`)  
> **Canonical Sources**: [`wbs.md`](../execution/wbs.md), [`test-items.md`](../test/test-items.md), [`test-plan.md`](../test/test-plan.md), [`traceability.md`](../execution/traceability.md)  
> **Auto-generated**: `python3 -I tools/build_issues.py` (do not edit manually; every issue is linked to at least one `TST-*` test item.)

## Epic Issue Summary

| Issue ID | WBS | Task Name | Effort (PW) | Predecessors | Linked Tests (Direct · Transitive · Gate) | CI Cells |
|---|---|---|---|---|---|---|
| [ISS-136](#iss-136) | `WBS-3.1` | HTTP/1.1 Request Parser Core | 2.3~5.9 | `ISS-052`(WBS-0.48), `ISS-089`(WBS-0.84), `ISS-012`(WBS-0.94) | `TST-UNIT-04`, `TST-UNIT-05`, `TST-UNIT-06`, `TST-UNIT-07` +22 more | K-01, K-02, K-04, K-05 +6 more |
| [ISS-137](#iss-137) | `WBS-3.2` | HTTP/1.1 Response Parser Core | 2.3~5.9 | `ISS-052`(WBS-0.48), `ISS-012`(WBS-0.94), `ISS-078`(WBS-0.73) | `TST-UNIT-10`, `TST-UNIT-11`, `TST-UNIT-12`, `TST-UNIT-13` +15 more | K-01, K-02, K-04, K-05 +6 more |
| [ISS-138](#iss-138) | `WBS-3.3` | HTTP/1.1 Serializer Core | 1.1~2.8 | `ISS-083`(WBS-0.78), `ISS-012`(WBS-0.94) | `TST-UNIT-09`, `TST-FUZ-03`, `TST-CNF-06`, `TST-UNIT-04` +9 more | K-01, K-02, K-04, K-05 +7 more |
| [ISS-139](#iss-139) | `WBS-3.4` | HTTP/1.1 Client Adapter | 2.8~7.6 | `ISS-137`(WBS-3.2), `ISS-138`(WBS-3.3), `ISS-126`(WBS-1.20) +2 more | `TST-SIM-29`, `TST-CNF-06`, `TST-SEC-05`, `TST-UNIT-12` +1 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-140](#iss-140) | `WBS-3.5` | WebSocket Handshake Core | 1.4~3.7 | `ISS-052`(WBS-0.48), `ISS-083`(WBS-0.78), `ISS-012`(WBS-0.94) | `TST-UNIT-21`, `TST-FUZ-04`, `TST-UNIT-26`, `TST-CNF-02` +7 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-141](#iss-141) | `WBS-3.6` | WebSocket Frame Codec | 1.2~3.3 | `ISS-052`(WBS-0.48), `ISS-132`(WBS-2.6), `ISS-090`(WBS-0.90) +1 more | `TST-UNIT-16`, `TST-UNIT-17`, `TST-FUZ-05`, `TST-CNF-01` +10 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-142](#iss-142) | `WBS-3.7` | WebSocket Message Assembler | 1.3~3.3 | `ISS-141`(WBS-3.6) | `TST-UNIT-18`, `TST-UNIT-19`, `TST-FUZ-06`, `TST-UNIT-25` +7 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-143](#iss-143) | `WBS-3.8` | WebSocket Close State Machine | 0.9~2.3 | `ISS-141`(WBS-3.6) | `TST-UNIT-20`, `TST-FUZ-07`, `TST-UNIT-19`, `TST-CNF-01` +9 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-144](#iss-144) | `WBS-3.9` | WebSocket Adapter | 4.6~12.5 | `ISS-140`(WBS-3.5), `ISS-142`(WBS-3.7), `ISS-143`(WBS-3.8) +3 more | `TST-SIM-30`, `TST-SIM-37`, `TST-CNF-01`, `TST-CNF-02` +17 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-145](#iss-145) | `WBS-3.10` | Fuzz Targets and Corpus Jobs | 1.3~3 | `ISS-136`(WBS-3.1), `ISS-137`(WBS-3.2), `ISS-138`(WBS-3.3) +5 more | `TST-FUZ-08`, `TST-BLD-09`, `TST-BLD-10`, `TST-SEC-07` +17 more | K-01, K-02, K-04, K-05 +6 more |
| [ISS-146](#iss-146) | `WBS-3.11` | MUST-List Audit Job | 0.7~1.5 | `ISS-052`(WBS-0.48) | `TST-CNF-05` | K-13 |
| [ISS-147](#iss-147) | `WBS-3.12` | Protocol Unit Gate | 0.5~1.5 | `ISS-139`(WBS-3.4), `ISS-144`(WBS-3.9), `ISS-145`(WBS-3.10) +1 more | `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` | Audit/Deferred |

---

## Detailed Development Issue Specifications

<a id="iss-136"></a>
#### ISS-136 (`WBS-3.1`): HTTP/1.1 Request Parser Core

- **Category / Effort**: New · `2.3~5.9 PW` (E2: 376 lines × 0.7~1.3 ÷ 200~300 = 0.9~2.4 + E3: 7 tests)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-052`(WBS-0.48), `ISS-089`(WBS-0.84), `ISS-012`(WBS-0.94)
- **Traceability Basis**: REQ `REQ-PRT-02`, `REQ-PRT-03`, `REQ-PRT-04`, `REQ-PRT-05`, `REQ-PRT-06`, `REQ-PRT-07`, `REQ-TST-06` | ADR `ADR-024` | SC `SC-03`, `SC-04`, `SC-05`, `SC-28`, `SC-52`, `SC-53` | RISK `RISK-13`
- **Definition of Done (DoD)**: `http1_request_parser` enforces length ambiguity, syntax, `Host`, and limit rules. `TST-UNIT-04`~`TST-UNIT-08`, `TST-UNIT-24`, and `TST-FUZ-01` pass. Server behavior (`REQ-PRT-09`) belongs to J-1
- **Direct Tests**: `TST-UNIT-04`, `TST-UNIT-05`, `TST-UNIT-06`, `TST-UNIT-07`, `TST-UNIT-08`, `TST-UNIT-24`, `TST-FUZ-01`
- **Requirement/Control Linked Tests**: `TST-UNIT-11`, `TST-UNIT-16`, `TST-FUZ-02`, `TST-FUZ-05`, `TST-HLD-02`, `TST-FUZ-03`, `TST-FUZ-04`, `TST-FUZ-06`, `TST-FUZ-07`, `TST-FUZ-08`, `TST-BLD-08`, `TST-BLD-10` (+7 more)
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-11` +2 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-137"></a>
#### ISS-137 (`WBS-3.2`): HTTP/1.1 Response Parser Core

- **Category / Effort**: New · `2.3~5.9 PW` (E2: 376 lines + E3: 7 tests)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-052`(WBS-0.48), `ISS-012`(WBS-0.94), `ISS-078`(WBS-0.73)
- **Traceability Basis**: REQ `REQ-PRT-02`, `REQ-PRT-48`, `REQ-PRT-49`, `REQ-PRT-50`, `REQ-PRT-51`, `REQ-PRT-52`, `REQ-PRT-53` | ADR `ADR-024` | SC `SC-79`, `SC-80`, `SC-81`, `SC-82`, `SC-84`, `SC-52`, `SC-53` | RISK `RISK-22`
- **Definition of Done (DoD)**: `http1_response_parser` satisfies `REQ-PRT-48`~`53`. `TST-UNIT-10`~`TST-UNIT-15` and `TST-FUZ-02` pass
- **Direct Tests**: `TST-UNIT-10`, `TST-UNIT-11`, `TST-UNIT-12`, `TST-UNIT-13`, `TST-UNIT-14`, `TST-UNIT-15`, `TST-FUZ-02`
- **Requirement/Control Linked Tests**: `TST-UNIT-04`, `TST-UNIT-07`, `TST-UNIT-16`, `TST-FUZ-01`, `TST-FUZ-05`, `TST-CNF-06`, `TST-SIM-29`, `TST-UNIT-08`, `TST-UNIT-24`, `TST-UNIT-09`, `TST-UNIT-05`, `TST-UNIT-06`
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-11` +2 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-138"></a>
#### ISS-138 (`WBS-3.3`): HTTP/1.1 Serializer Core

- **Category / Effort**: New · `1.1~2.8 PW` (E2: R1-C135 types 283 lines + E3: 2 tests)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-083`(WBS-0.78), `ISS-012`(WBS-0.94)
- **Traceability Basis**: REQ `REQ-PRT-08`, `REQ-PRT-54`, `REQ-PRT-57` | ADR `ADR-024`, `ADR-026` | SC `SC-52`, `SC-53`
- **Definition of Done (DoD)**: `http1_serializer` enforces forbidden-character rejection and TE/CL rules. `TST-UNIT-09` and `TST-FUZ-03` pass
- **Direct Tests**: `TST-UNIT-09`, `TST-FUZ-03`
- **Requirement/Control Linked Tests**: `TST-CNF-06`, `TST-UNIT-04`, `TST-UNIT-08`, `TST-UNIT-24`, `TST-UNIT-10`, `TST-UNIT-11`, `TST-UNIT-12`, `TST-UNIT-14`, `TST-UNIT-05`, `TST-UNIT-06`, `TST-UNIT-13`
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-11` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing / Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-139"></a>
#### ISS-139 (`WBS-3.4`): HTTP/1.1 Client Adapter

- **Category / Effort**: New · `2.8~7.6 PW` (E2: R2-C39 2,342 − R1-C135 1,322 = 1,020 lines + E3: 2 tests)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-137`(WBS-3.2), `ISS-138`(WBS-3.3), `ISS-126`(WBS-1.20), `ISS-128`(WBS-2.2), `ISS-076`(WBS-0.71)
- **Traceability Basis**: REQ `REQ-PRT-50` | ADR `ADR-024` | SC `SC-18`, `SC-83`
- **Definition of Done (DoD)**: `http1_client_conn` drives the core over runtime and TLS with response-receive deadlines. `TST-SIM-29`, `TST-CNF-06`, and `TST-SEC-05` (HTTP row) pass
- **Direct Tests**: `TST-SIM-29`, `TST-CNF-06`, `TST-SEC-05`
- **Requirement/Control Linked Tests**: `TST-UNIT-12`, `TST-SIM-36`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing / Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-140"></a>
#### ISS-140 (`WBS-3.5`): WebSocket Handshake Core

- **Category / Effort**: New · `1.4~3.7 PW` (E2: R1-C134 344 lines + E3: 3 tests)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-052`(WBS-0.48), `ISS-083`(WBS-0.78), `ISS-012`(WBS-0.94)
- **Traceability Basis**: REQ `REQ-PRT-28` | ADR `ADR-024` | SC `SC-54`, `SC-89`
- **Definition of Done (DoD)**: `ws_handshake` enforces client and server role rules. `TST-UNIT-21`, `TST-FUZ-04`, and `TST-UNIT-26` pass (test-plan revision, second-review disposition)
- **Direct Tests**: `TST-UNIT-21`, `TST-FUZ-04`, `TST-UNIT-26`
- **Requirement/Control Linked Tests**: `TST-CNF-02`, `TST-UNIT-16`, `TST-UNIT-17`, `TST-UNIT-18`, `TST-UNIT-20`, `TST-UNIT-25`, `TST-SIM-37`, `TST-CNF-01`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-141"></a>
#### ISS-141 (`WBS-3.6`): WebSocket Frame Codec

- **Category / Effort**: New · `1.2~3.3 PW` (E2: R1-C134 271 lines + E3: 3 tests)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-052`(WBS-0.48), `ISS-132`(WBS-2.6), `ISS-090`(WBS-0.90), `ISS-012`(WBS-0.94)
- **Traceability Basis**: REQ `REQ-PRT-23`, `REQ-PRT-24` | ADR `ADR-024` | SC `SC-08`, `SC-54`, `SC-63`
- **Definition of Done (DoD)**: `ws_frame_codec` enforces length, masking, and control-frame rules, using `crypto_random` for masking keys. `TST-UNIT-16`, `TST-UNIT-17`, and `TST-FUZ-05` pass
- **Direct Tests**: `TST-UNIT-16`, `TST-UNIT-17`, `TST-FUZ-05`
- **Requirement/Control Linked Tests**: `TST-CNF-01`, `TST-CNF-02`, `TST-BLD-15`, `TST-UNIT-19`, `TST-UNIT-18`, `TST-UNIT-20`, `TST-UNIT-21`, `TST-UNIT-25`, `TST-SIM-37`, `TST-FLT-13`, `TST-BLD-18`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing / Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-142"></a>
#### ISS-142 (`WBS-3.7`): WebSocket Message Assembler

- **Category / Effort**: New · `1.3~3.3 PW` (E2: 207 lines + E3: 4 tests)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-141`(WBS-3.6)
- **Traceability Basis**: REQ `REQ-PRT-25`, `REQ-PRT-55` | ADR `ADR-024` | SC `SC-07`, `SC-54`
- **Definition of Done (DoD)**: `ws_message_assembler` enforces UTF-8 validation and message-size limits. `TST-UNIT-18`, `TST-UNIT-19`, `TST-FUZ-06`, and `TST-UNIT-25` pass (test-plan revision, second-review disposition)
- **Direct Tests**: `TST-UNIT-18`, `TST-UNIT-19`, `TST-FUZ-06`, `TST-UNIT-25`
- **Requirement/Control Linked Tests**: `TST-CNF-01`, `TST-CNF-02`, `TST-UNIT-16`, `TST-UNIT-17`, `TST-UNIT-20`, `TST-UNIT-21`, `TST-SIM-37`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-143"></a>
#### ISS-143 (`WBS-3.8`): WebSocket Close State Machine

- **Category / Effort**: New · `0.9~2.3 PW` (E2: 207 lines + E3: 2 tests)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-141`(WBS-3.6)
- **Traceability Basis**: REQ `REQ-PRT-26`, `REQ-PRT-27`, `REQ-PRT-56` | ADR `ADR-024` | SC `SC-27`, `SC-54`
- **Definition of Done (DoD)**: `ws_close_machine` enforces Close rules and Ping rate limits. `TST-UNIT-20` and `TST-FUZ-07` pass
- **Direct Tests**: `TST-UNIT-20`, `TST-FUZ-07`
- **Requirement/Control Linked Tests**: `TST-UNIT-19`, `TST-CNF-01`, `TST-SIM-30`, `TST-CNF-02`, `TST-SIM-36`, `TST-UNIT-16`, `TST-UNIT-17`, `TST-UNIT-18`, `TST-UNIT-21`, `TST-UNIT-25`, `TST-SIM-37`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Property-based testing (RapidCheck) / Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-144"></a>
#### ISS-144 (`WBS-3.9`): WebSocket Adapter

- **Category / Effort**: New · `4.6~12.5 PW` (E2: R2-C38 2,590 − R1-C134 1,029 = 1,561 lines + E3: 5 tests)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-140`(WBS-3.5), `ISS-142`(WBS-3.7), `ISS-143`(WBS-3.8), `ISS-126`(WBS-1.20), `ISS-128`(WBS-2.2), `ISS-085`(WBS-0.80)
- **Traceability Basis**: REQ `REQ-PRT-29`, `REQ-SEC-01`, `REQ-TST-11` | ADR `ADR-024` | SC `SC-37`, `SC-54`, `SC-57`
- **Definition of Done (DoD)**: `ws_conn` routes user sends and Pong/Close responses through one send path. `wss://` mandates TLS; server `path` mismatch returns 404. `TST-SIM-30`, `TST-SIM-37`, `TST-CNF-01`, `TST-CNF-02`, and `TST-INT-18` pass
- **Direct Tests**: `TST-SIM-30`, `TST-SIM-37`, `TST-CNF-01`, `TST-CNF-02`, `TST-INT-18`
- **Requirement/Control Linked Tests**: `TST-INT-35`, `TST-BLD-16`, `TST-CNF-03`, `TST-CNF-07`, `TST-SIM-38`, `TST-UNIT-16`, `TST-UNIT-17`, `TST-UNIT-18`, `TST-UNIT-20`, `TST-UNIT-21`, `TST-UNIT-25`, `TST-SIM-21` (+4 more)
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-145"></a>
#### ISS-145 (`WBS-3.10`): Fuzz Targets and Corpus Jobs

- **Category / Effort**: New · `1.3~3 PW` (E3: 4 tests + No basis (provisional) jobs 0.5~1)
- **Deliverable**: Jobs, corpus
- **Predecessor Issues**: `ISS-136`(WBS-3.1), `ISS-137`(WBS-3.2), `ISS-138`(WBS-3.3), `ISS-140`(WBS-3.5), `ISS-141`(WBS-3.6), `ISS-142`(WBS-3.7), `ISS-143`(WBS-3.8), `ISS-084`(WBS-0.79)
- **Traceability Basis**: REQ `REQ-TST-06`, `REQ-SEC-07`, `REQ-PRT-02` | SC `SC-55`, `SC-68` | ASM `ASM-65` | RISK `RISK-27`
- **Definition of Done (DoD)**: 1:1 fuzz target per core, PR corpus replay job, error-return-site audit, and in-memory transport suite exist. `TST-FUZ-08`, `TST-BLD-09`, `TST-BLD-10`, and `TST-SEC-07` pass
- **Direct Tests**: `TST-FUZ-08`, `TST-BLD-09`, `TST-BLD-10`, `TST-SEC-07`
- **Requirement/Control Linked Tests**: `TST-UNIT-16`, `TST-FUZ-01`, `TST-FUZ-02`, `TST-FUZ-03`, `TST-FUZ-04`, `TST-FUZ-05`, `TST-FUZ-06`, `TST-FUZ-07`, `TST-BLD-08`, `TST-UNIT-04`, `TST-UNIT-07`, `TST-UNIT-11` (+5 more)
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-11` +2 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-146"></a>
#### ISS-146 (`WBS-3.11`): MUST-List Audit Job

- **Category / Effort**: New · `0.7~1.5 PW` (E3: 1 test + No basis (provisional) script 0.5~1)
- **Deliverable**: Job
- **Predecessor Issues**: `ISS-052`(WBS-0.48)
- **Traceability Basis**: REQ `REQ-PRT-01` | RISK `RISK-26`
- **Definition of Done (DoD)**: Job verifies every row of the `PV-32` list maps to a test ID. `TST-CNF-05` passes
- **Direct Tests**: `TST-CNF-05`
- **CI Cells**: `K-13`
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing

<a id="iss-147"></a>
#### ISS-147 (`WBS-3.12`): Protocol Unit Gate

- **Category / Effort**: New · `0.5~1.5 PW` (No basis (provisional): fuzz finding count unknown)
- **Deliverable**: Gate record
- **Predecessor Issues**: `ISS-139`(WBS-3.4), `ISS-144`(WBS-3.9), `ISS-145`(WBS-3.10), `ISS-146`(WBS-3.11)
- **Traceability Basis**: RISK `RISK-53`, `RISK-18`, `RISK-59`
- **Definition of Done (DoD)**: Tests in the "Protocols" row of `test-plan.md` §11.2 satisfy §11.1 common rules, and 72-hour fuzzing (value per `WBS-0.22`) plus Autobahn results meet criteria. Gate record attaches `tools/build_trace.py` re-run summary line, with any new gaps assigned to tasks or returns. On failure, each failing item has a defect record and post-fix re-gate record (fix effort excluded here; see `roadmap.md` §10 "Excluded Effort")
- **Predecessor/Phase Gate Tests**: `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing / Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)
