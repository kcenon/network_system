---
doc_id: "NET-GUID-088"
doc_title: "Epic J: Post-Decision-Point Protocols (J-1 ~ J-4)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Epic J: Post-Decision-Point Protocols (J-1 ~ J-4)

> **Epic Scope**: 16 development issues (`ISS-205` ~ `ISS-220`)  
> **Canonical Sources**: [`wbs.md`](../execution/wbs.md), [`test-items.md`](../test/test-items.md), [`test-plan.md`](../test/test-plan.md), [`traceability.md`](../execution/traceability.md)  
> **Auto-generated**: `python3 -I tools/build_issues.py` (do not edit manually; every issue is linked to at least one `TST-*` test item.)

## Epic Issue Summary

| Issue ID | WBS | Task Name | Effort (PW) | Predecessors | Linked Tests (Direct · Transitive · Gate) | CI Cells |
|---|---|---|---|---|---|---|
| [ISS-205](#iss-205) | `WBS-J1.1` | J-1 Stage 1: Usage Check (HTTP/1.1 Server, Compression) | 0.3~0.8 | `ISS-059`(WBS-0.55), `ISS-100`(WBS-0.85) | `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-UNIT-04` +11 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-206](#iss-206) | `WBS-J1.2` | J-1 Ruling | 0.1~0.3 | `ISS-205`(WBS-J1.1) | `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` +2 more | K-01, K-02, K-04, K-05 +7 more |
| [ISS-207](#iss-207) | `WBS-J1.3` | J-1 Work Package | 4~12 | `ISS-206`(WBS-J1.2), `ISS-147`(WBS-3.12) | `TST-HLD-02`, `TST-HLD-03` | K-01, K-02, K-04, K-05 +5 more |
| [ISS-208](#iss-208) | `WBS-J1.4` | Consumer Follow-Up for J-1 Ruling | 0.2~1 | `ISS-206`(WBS-J1.2) | `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` +6 more | K-01, K-02, K-04, K-05 +8 more |
| [ISS-209](#iss-209) | `WBS-J2.1` | J-2 Input Gathering (HTTP/2, gRPC) | 0.5~1.5 | `ISS-059`(WBS-0.55), `ISS-101`(WBS-0.86) | `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` +6 more | K-01, K-02, K-04, K-05 +8 more |
| [ISS-210](#iss-210) | `WBS-J2.2` | PV-30 `nghttp2` Adapter | 1~2.5 | `ISS-209`(WBS-J2.1) | `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` | K-01, K-02, K-04, K-05 +7 more |
| [ISS-211](#iss-211) | `WBS-J2.3` | J-2 Ruling | 0.1~0.3 | `ISS-210`(WBS-J2.2) | `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` +2 more | K-01, K-02, K-04, K-05 +7 more |
| [ISS-212](#iss-212) | `WBS-J2.4` | J-2 Work Package | 8~20 | `ISS-211`(WBS-J2.3), `ISS-147`(WBS-3.12) | `TST-HLD-04`, `TST-HLD-05` | K-01, K-02, K-03, K-04 +6 more |
| [ISS-213](#iss-213) | `WBS-J3.1` | J-3 Input: QUIC Deployment Check (`ASM-30`) | 0.3~1 | `ISS-100`(WBS-0.85) | `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` +6 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-214](#iss-214) | `WBS-J3.2` | PV-29 OpenSSL QUIC Loop Driving (Conditional) | 1.5~3 | `ISS-213`(WBS-J3.1), `ISS-126`(WBS-1.20), `ISS-135`(WBS-2.9) | `TST-UNIT-01`, `TST-SIM-02`, `TST-SIM-03`, `TST-SIM-04` +11 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-215](#iss-215) | `WBS-J3.3` | J-3 Ruling | 0.1~0.3 | `ISS-213`(WBS-J3.1) | `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-12`, `TST-INT-36` +10 more | K-01, K-02, K-03, K-04 +11 more |
| [ISS-216](#iss-216) | `WBS-J3.4` | J-3 Work Package | 6~18 | `ISS-215`(WBS-J3.3) | `TST-HLD-06` | Audit/Deferred |
| [ISS-217](#iss-217) | `WBS-J3.5` | `file_trans_system` QUIC Path Follow-Up for J-3 Ruling | 0.2~1.5 | `ISS-215`(WBS-J3.3) | `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` +6 more | K-01, K-02, K-03, K-04 +10 more |
| [ISS-218](#iss-218) | `WBS-J4.1` | J-4 Input and PV-28 | 1~2.5 | `ISS-135`(WBS-2.9) | `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-12`, `TST-INT-36` +5 more | K-01, K-02, K-03, K-04 +11 more |
| [ISS-219](#iss-219) | `WBS-J4.2` | J-4 Ruling | 0.1~0.3 | `ISS-218`(WBS-J4.1) | `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` +1 more | K-01, K-02, K-03, K-04 +9 more |
| [ISS-220](#iss-220) | `WBS-J4.3` | J-4 Work Package | 3~8 | `ISS-219`(WBS-J4.2) | `TST-HLD-07` | K-01, K-02, K-03, K-04 +6 more |

---

## Detailed Development Issue Specifications

<a id="iss-205"></a>
#### ISS-205 (`WBS-J1.1`): J-1 Stage 1: Usage Check (HTTP/1.1 Server, Compression)

- **Category / Effort**: New · `0.3~0.8 PW` (E5)
- **Deliverable**: Decision-input record
- **Predecessor Issues**: `ISS-059`(WBS-0.55), `ISS-100`(WBS-0.85)
- **Traceability Basis**: ADR `ADR-025` | RISK `RISK-14`
- **Definition of Done (DoD)**: Trigger and default ruling follow ADR-025 §2 J-1 (rev 4). Stage 1 always runs: check `http_facade::create_server` and compression API usage in the `PV-42` corpus, obtain consumer-owner confirmation, and verify whether zlib/LZ4 offer pure buffer APIs (ADR-025 "needs verification")
- **Predecessor/Phase Gate Tests**: `TST-SIM-07`, `TST-SIM-08`, `TST-FLT-05`, `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-API-01`, `TST-API-06`, `TST-API-07`, `TST-UNIT-22`, `TST-HLD-02`, `TST-UNIT-08`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-206"></a>
#### ISS-206 (`WBS-J1.2`): J-1 Ruling

- **Category / Effort**: New · `0.1~0.3 PW` (E6)
- **Deliverable**: Ruling record
- **Predecessor Issues**: `ISS-205`(WBS-J1.1)
- **Traceability Basis**: ADR `ADR-025` | RISK `RISK-14`, `RISK-17`
- **Definition of Done (DoD)**: If unused, close with default ruling (c) exclude in a new ADR (ADR-028+). If used, run Stage 2: after Stage 1 scope (runtime, TLS, HTTP/1.1 client, WebSocket) passes tests and `PV-32` server MUST count is reviewed, record "open", "exclude", or "defer" with user confirmation in a new ADR (conditional predecessors if used: `WBS-3.12`, `WBS-0.48`)
- **Predecessor/Phase Gate Tests**: `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-HLD-02`, `TST-UNIT-08` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing / Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy)

<a id="iss-207"></a>
#### ISS-207 (`WBS-J1.3`): J-1 Work Package

- **Category / Effort**: New · `4~12 PW` (No basis (provisional): server lines not separated inside R2-C39 2,342 lines; re-estimate upon detailed breakdown)
- **Deliverable**: Detailed WBS, code, tests
- **Predecessor Issues**: `ISS-206`(WBS-J1.2), `ISS-147`(WBS-3.12)
- **Traceability Basis**: REQ `REQ-PRT-09`, `REQ-PRT-31`, `REQ-PRT-46`, `REQ-PRT-47` | SC `SC-06`, `SC-15`
- **Definition of Done (DoD)**: Only if ruled "open": HTTP/1.1 server behavior, bounded decompression wrapper, permessage-deflate, and safe LZ4 functions. Split and enable `TST-HLD-02` and `TST-HLD-03` into per-requirement tests. Evaluate HTTP Garden differential testing
- **Direct Tests**: `TST-HLD-02`, `TST-HLD-03`
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +1 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-208"></a>
#### ISS-208 (`WBS-J1.4`): Consumer Follow-Up for J-1 Ruling

- **Category / Effort**: New · `0.2~1 PW` (No basis (provisional): at most 1 affected consumer (`messaging_system`, per PV-42))
- **Deliverable**: Follow-up record
- **Predecessor Issues**: `ISS-206`(WBS-J1.2)
- **Traceability Basis**: ADR `ADR-025` | RISK `RISK-14`
- **Definition of Done (DoD)**: After J-1 ruling: if "open", migrate affected paths to the new module; if "exclude", record replacement decision and guide entry for affected consumers (`migration.md` W-19). If closed as excluded due to no usage, log "no affected consumers"
- **Predecessor/Phase Gate Tests**: `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-HLD-02`, `TST-UNIT-08`, `TST-API-01`, `TST-API-07`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-209"></a>
#### ISS-209 (`WBS-J2.1`): J-2 Input Gathering (HTTP/2, gRPC)

- **Category / Effort**: New · `0.5~1.5 PW` (E5: 2 candidates + 1 experiment)
- **Deliverable**: Decision-input record
- **Predecessor Issues**: `ISS-059`(WBS-0.55), `ISS-101`(WBS-0.86)
- **Traceability Basis**: ADR `ADR-025` | ASM `ASM-81`, `ASM-68` | RISK `RISK-13`
- **Definition of Done (DoD)**: Trigger and default ruling follow ADR-025 §2 J-2. Gather consumer demand records, run X-6 experiment (legacy HTTP/2 server exceeding advertised values), and verify `nghttp2` and `grpc++` against the four rules (`ASM-81`, ADR-025 "needs verification")
- **Predecessor/Phase Gate Tests**: `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-HLD-03`, `TST-HLD-04`, `TST-API-01`, `TST-API-07`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing

<a id="iss-210"></a>
#### ISS-210 (`WBS-J2.2`): PV-30 `nghttp2` Adapter

- **Category / Effort**: New · `1~2.5 PW` (No basis (provisional))
- **Deliverable**: Prototype, results
- **Predecessor Issues**: `ISS-209`(WBS-J2.1)
- **Traceability Basis**: ADR `ADR-025` | PV `PV-30` | ASM `ASM-81`
- **Definition of Done (DoD)**: Prototype results verify whether an `nghttp2` adapter satisfies the four rules and passes `REQ-PRT-11`, `15`, `18`, and `19` tests via limit settings
- **Predecessor/Phase Gate Tests**: `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-211"></a>
#### ISS-211 (`WBS-J2.3`): J-2 Ruling

- **Category / Effort**: New · `0.1~0.3 PW` (E6)
- **Deliverable**: Ruling record
- **Predecessor Issues**: `ISS-210`(WBS-J2.2)
- **Traceability Basis**: ADR `ADR-025` | RISK `RISK-17`
- **Definition of Done (DoD)**: Ruling and user confirmation recorded in a new ADR (ADR-028+, ADR-025 §3)
- **Predecessor/Phase Gate Tests**: `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-HLD-03`, `TST-HLD-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-10`, `K-12` +3 more

<a id="iss-212"></a>
#### ISS-212 (`WBS-J2.4`): J-2 Work Package

- **Category / Effort**: New · `8~20 PW` (No basis (provisional): adapter basis. In-house reference: R2-C40 6,065 lines + R2-C42 4,371 lines -> 24~68 via E2)
- **Deliverable**: Detailed WBS, code, tests
- **Predecessor Issues**: `ISS-211`(WBS-J2.3), `ISS-147`(WBS-3.12)
- **Traceability Basis**: REQ `REQ-PRT-10`, `REQ-PRT-11`, `REQ-PRT-12`, `REQ-PRT-13`, `REQ-PRT-14`, `REQ-PRT-15`, `REQ-PRT-16`, `REQ-PRT-17`, `REQ-PRT-18`, `REQ-PRT-19`, `REQ-PRT-20`, `REQ-PRT-21`, `REQ-PRT-22`, `REQ-PRT-43`, `REQ-PRT-44` | SC `SC-09`, `SC-10`, `SC-11`, `SC-12`, `SC-13`, `SC-14`, `SC-26`
- **Definition of Done (DoD)**: Only if ruled "open": HTTP/2 (`nghttp2` adapter recommended) and gRPC. Split and enable `TST-HLD-04` and `TST-HLD-05` into per-requirement tests. Run `h2spec`, custom client harness, and gRPC interop
- **Direct Tests**: `TST-HLD-04`, `TST-HLD-05`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +2 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-213"></a>
#### ISS-213 (`WBS-J3.1`): J-3 Input: QUIC Deployment Check (`ASM-30`)

- **Category / Effort**: New · `0.3~1 PW` (E5: 1 consumer)
- **Deliverable**: Decision-input record
- **Predecessor Issues**: `ISS-100`(WBS-0.85)
- **Traceability Basis**: ADR `ADR-025` | ASM `ASM-30`, `ASM-80` | RISK `RISK-14`
- **Definition of Done (DoD)**: Trigger and default ruling follow ADR-025 §2 J-3 (rev 4). `ASM-30` check always runs: record whether any `file_trans_system` deployment enables QUIC and why it relies on QUIC
- **Predecessor/Phase Gate Tests**: `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-HLD-05`, `TST-HLD-06`, `TST-API-01`, `TST-API-07`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing / Timing & side-channel testing (dudect)

<a id="iss-214"></a>
#### ISS-214 (`WBS-J3.2`): PV-29 OpenSSL QUIC Loop Driving (Conditional)

- **Category / Effort**: New · `1.5~3 PW` (No basis (provisional))
- **Deliverable**: Prototype, results
- **Predecessor Issues**: `ISS-213`(WBS-J3.1), `ISS-126`(WBS-1.20), `ISS-135`(WBS-2.9)
- **Traceability Basis**: ADR `ADR-025` | PV `PV-29` | ASM `ASM-56`, `ASM-80`
- **Definition of Done (DoD)**: Runs only if a deployment exists. Prototype drives OpenSSL QUIC server/client without sockets via datagram BIO and loop timers, verifying address-validation and amplification-limit controls (`ASM-56`, `ASM-80`)
- **Predecessor/Phase Gate Tests**: `TST-UNIT-01`, `TST-SIM-02`, `TST-SIM-03`, `TST-SIM-04`, `TST-SIM-05`, `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-12`, `TST-INT-36`, `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-HLD-05`, `TST-HLD-06` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Property-based testing (RapidCheck) / Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Automated mutation testing (Mull) · Adversarial DoS load testing / Timing & side-channel testing (dudect)

<a id="iss-215"></a>
#### ISS-215 (`WBS-J3.3`): J-3 Ruling

- **Category / Effort**: New · `0.1~0.3 PW` (E6)
- **Deliverable**: Ruling record
- **Predecessor Issues**: `ISS-213`(WBS-J3.1)
- **Traceability Basis**: ADR `ADR-025` | RISK `RISK-14`, `RISK-17`
- **Definition of Done (DoD)**: If no deployment exists, close as default ruling (c) exclude in a new ADR (ADR-028+) and note in migration guide. If a deployment exists, review `PV-29` and record (b) OpenSSL QUIC (if passed) or (d) defer with user confirmation in a new ADR (conditional predecessor if deployed: `WBS-J3.2`)
- **Predecessor/Phase Gate Tests**: `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-12`, `TST-INT-36`, `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-HLD-05`, `TST-HLD-06`, `TST-API-01`, `TST-API-07`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +7 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing / Timing & side-channel testing (dudect)

<a id="iss-216"></a>
#### ISS-216 (`WBS-J3.4`): J-3 Work Package

- **Category / Effort**: New · `6~18 PW` (No basis (provisional): OpenSSL QUIC basis. In-house reference: R2-C41 14,063 lines -> 33~91 via E2)
- **Deliverable**: Detailed WBS, code, tests
- **Predecessor Issues**: `ISS-215`(WBS-J3.3)
- **Traceability Basis**: REQ `REQ-PRT-32`, `REQ-PRT-33`, `REQ-PRT-34`, `REQ-PRT-35`, `REQ-PRT-36`, `REQ-PRT-37`, `REQ-PRT-38`, `REQ-PRT-39`, `REQ-PRT-40`, `REQ-PRT-41`, `REQ-TLS-43` | SC `SC-22`, `SC-23`, `SC-24`
- **Definition of Done (DoD)**: Only if ruled "open": QUIC (OpenSSL QUIC recommended). Split and enable `TST-HLD-06` into per-requirement tests. Run QUIC Interop Runner
- **Direct Tests**: `TST-HLD-06`
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing / Automated ABI regression testing (libabigail/abidiff) / Timing & side-channel testing (dudect)

<a id="iss-217"></a>
#### ISS-217 (`WBS-J3.5`): `file_trans_system` QUIC Path Follow-Up for J-3 Ruling

- **Category / Effort**: New · `0.2~1.5 PW` (No basis (provisional))
- **Deliverable**: Follow-up record
- **Predecessor Issues**: `ISS-215`(WBS-J3.3)
- **Traceability Basis**: ADR `ADR-025` | ASM `ASM-30` | RISK `RISK-14`
- **Definition of Done (DoD)**: After J-3 ruling: if excluded, record `file_trans_system` using the TCP path; if opened, record path migration; if deferred, record archival deferral (`migration.md` W-20)
- **Predecessor/Phase Gate Tests**: `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-HLD-05`, `TST-HLD-06`, `TST-API-01`, `TST-API-07`, `TST-IOP-02`, `TST-CHK-04` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +6 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Consumer-driven contract testing · Shadow/soak testing / Timing & side-channel testing (dudect)

<a id="iss-218"></a>
#### ISS-218 (`WBS-J4.1`): J-4 Input and PV-28

- **Category / Effort**: New · `1~2.5 PW` (No basis (provisional))
- **Deliverable**: Prototype, results
- **Predecessor Issues**: `ISS-135`(WBS-2.9)
- **Traceability Basis**: ADR `ADR-025` | PV `PV-28` | ASM `ASM-50`, `ASM-51`
- **Definition of Done (DoD)**: Trigger and default ruling follow ADR-025 §2 J-4. Complete `PV-28` on OpenSSL DTLS 1.2 server, cookies, and 4.1 listeners (`ASM-50`, `ASM-51`) plus DTLS conformance-tool research (test plan "needs verification")
- **Predecessor/Phase Gate Tests**: `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-12`, `TST-INT-36`, `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-HLD-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +7 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Timing & side-channel testing (dudect)

<a id="iss-219"></a>
#### ISS-219 (`WBS-J4.2`): J-4 Ruling

- **Category / Effort**: New · `0.1~0.3 PW` (E6)
- **Deliverable**: Ruling record
- **Predecessor Issues**: `ISS-218`(WBS-J4.1)
- **Traceability Basis**: ADR `ADR-025` | RISK `RISK-17`
- **Definition of Done (DoD)**: Ruling and user confirmation recorded in a new ADR (ADR-028+, ADR-025 §3)
- **Predecessor/Phase Gate Tests**: `TST-UNIT-04`, `TST-UNIT-16`, `TST-CNF-01`, `TST-CNF-05`, `TST-HLD-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +5 more

<a id="iss-220"></a>
#### ISS-220 (`WBS-J4.3`): J-4 Work Package

- **Category / Effort**: New · `3~8 PW` (No basis (provisional): no legacy line-count basis for DTLS over UDP)
- **Deliverable**: Detailed WBS, code, tests
- **Predecessor Issues**: `ISS-219`(WBS-J4.2)
- **Traceability Basis**: REQ `REQ-TLS-37`, `REQ-TLS-38`, `REQ-TLS-39`, `REQ-TLS-40`, `REQ-TLS-41`, `REQ-TLS-42` | SC `SC-25`
- **Definition of Done (DoD)**: Only if ruled "open": DTLS 1.2 (1.3 optional). Split and enable `TST-HLD-07` into per-requirement tests
- **Direct Tests**: `TST-HLD-07`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +2 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing / Automated ABI regression testing (libabigail/abidiff) / Timing & side-channel testing (dudect)
