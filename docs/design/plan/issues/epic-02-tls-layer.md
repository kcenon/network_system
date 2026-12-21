---
doc_id: "NET-GUID-085"
doc_title: "Epic 2: Phase 2 — TLS Transform Layer and Crypto Policy (OpenSSL 3.5/4.0/4.1)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Epic 2: Phase 2 — TLS Transform Layer and Crypto Policy (OpenSSL 3.5/4.0/4.1)

> **Epic Scope**: 9 development issues (`ISS-127` ~ `ISS-135`)  
> **Canonical Sources**: [`wbs.md`](../execution/wbs.md), [`test-items.md`](../test/test-items.md), [`test-plan.md`](../test/test-plan.md), [`traceability.md`](../execution/traceability.md)  
> **Auto-generated**: `python3 -I tools/build_issues.py` (do not edit manually; every issue is linked to at least one `TST-*` test item.)

## Epic Issue Summary

| Issue ID | WBS | Task Name | Effort (PW) | Predecessors | Linked Tests (Direct · Transitive · Gate) | CI Cells |
|---|---|---|---|---|---|---|
| [ISS-127](#iss-127) | `WBS-2.1` | `ossl_compat` and OpenSSL Version Checks | 1.5~3.5 | `ISS-010`(WBS-0.7), `ISS-086`(WBS-0.81) | `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-15`, `TST-INT-36` +1 more | K-04, K-14, K-15, K-20 +1 more |
| [ISS-128](#iss-128) | `WBS-2.2` | Stream TLS Transform Layer | 5.2~13.5 | `ISS-045`(WBS-0.41), `ISS-112`(WBS-1.9), `ISS-110`(WBS-1.7) +2 more | `TST-SIM-20`, `TST-SIM-21`, `TST-SIM-22`, `TST-SIM-23` +21 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-129](#iss-129) | `WBS-2.3` | TLS Policy Compiler and Profiles | 4.7~10.5 | `ISS-047`(WBS-0.43), `ISS-127`(WBS-2.1), `ISS-002`(WBS-0.2) +1 more | `TST-INT-03`, `TST-INT-19`, `TST-INT-20`, `TST-INT-21` +12 more | K-01, K-02, K-03, K-04 +5 more |
| [ISS-130](#iss-130) | `WBS-2.4` | Trust-Anchor Loading | 1~2.5 | `ISS-049`(WBS-0.45), `ISS-129`(WBS-2.3) | `TST-INT-32` | K-01, K-02, K-03, K-04 +4 more |
| [ISS-131](#iss-131) | `WBS-2.5` | Session Resumption and Ticket Keys | 1~2.5 | `ISS-055`(WBS-0.51), `ISS-129`(WBS-2.3), `ISS-002`(WBS-0.2) | `TST-INT-26`, `TST-FLT-13` | K-01, K-02, K-03, K-04 +5 more |
| [ISS-132](#iss-132) | `WBS-2.6` | Secrets, Cryptographic Randomness, and Keylog Defense | 2.2~4.5 | `ISS-050`(WBS-0.46), `ISS-051`(WBS-0.47), `ISS-087`(WBS-0.82) +3 more | `TST-SEC-06`, `TST-SEC-08`, `TST-SEC-10`, `TST-FLT-13` +5 more | K-01, K-02, K-03, K-04 +9 more |
| [ISS-133](#iss-133) | `WBS-2.7` | TLS Client Harness and Interoperability | 1.5~4.5 | `ISS-056`(WBS-0.52), `ISS-129`(WBS-2.3), `ISS-076`(WBS-0.71) +1 more | `TST-CNF-07`, `TST-IOP-01`, `TST-IOP-03`, `TST-CNF-01` +2 more | K-15 |
| [ISS-134](#iss-134) | `WBS-2.8` | "TLS Disabled" Package | 0.6~1.5 | `ISS-128`(WBS-2.2) | `TST-INT-35`, `TST-BLD-16`, `TST-BLD-17`, `TST-SIM-38` +2 more | K-01, K-02, K-03, K-04 +9 more |
| [ISS-135](#iss-135) | `WBS-2.9` | TLS Unit Gate | 0.5~1 | `ISS-128`(WBS-2.2), `ISS-129`(WBS-2.3), `ISS-130`(WBS-2.4) +4 more | `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-12`, `TST-INT-36` +4 more | K-04, K-07, K-14, K-21 |

---

## Detailed Development Issue Specifications

<a id="iss-127"></a>
#### ISS-127 (`WBS-2.1`): `ossl_compat` and OpenSSL Version Checks

- **Category / Effort**: New · `1.5~3.5 PW` (E3: 4 tests + No basis (provisional) code 0.7~1.5)
- **Deliverable**: Code, checks
- **Predecessor Issues**: `ISS-010`(WBS-0.7), `ISS-086`(WBS-0.81)
- **Traceability Basis**: REQ `REQ-TLS-30`, `REQ-TLS-31`, `REQ-BLD-12` | ADR `ADR-021` | SC `SC-49`, `SC-50`
- **Definition of Done (DoD)**: `ossl_compat` isolates all cross-version branches and enforces the minimum OpenSSL floor. `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-15`, and `TST-INT-36` pass
- **Direct Tests**: `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-15`, `TST-INT-36`
- **Requirement/Control Linked Tests**: `TST-IOP-01`
- **CI Cells**: `K-04`, `K-14`, `K-15`, `K-20`, `K-21`
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-128"></a>
#### ISS-128 (`WBS-2.2`): Stream TLS Transform Layer

- **Category / Effort**: New · `5.2~13.5 PW` (E2: R2-C35 1,265 lines × 0.7~1.3 ÷ 200~300 = 3~8.2 + E3: 13 tests)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-045`(WBS-0.41), `ISS-112`(WBS-1.9), `ISS-110`(WBS-1.7), `ISS-127`(WBS-2.1), `ISS-024`(WBS-0.20)
- **Traceability Basis**: REQ `REQ-TLS-01`, `REQ-TLS-02`, `REQ-TLS-03`, `REQ-TLS-04`, `REQ-TLS-05`, `REQ-TLS-06`, `REQ-TLS-07`, `REQ-TLS-09`, `REQ-TLS-10`, `REQ-TLS-11`, `REQ-TLS-12`, `REQ-TLS-14`, `REQ-TLS-44` | ADR `ADR-020` | SC `SC-16`, `SC-29`, `SC-30`, `SC-47`, `SC-48` | RISK `RISK-05`, `RISK-43`, `RISK-44`
- **Definition of Done (DoD)**: BIO pair, `tls_call`/pump, `WANT_*` handling, close vs truncation detection, handshake deadline, and `abort()` error notification exist. `TST-SIM-20`~`TST-SIM-28`, `TST-SIM-34`, and `TST-FUZ-09` pass across all three OpenSSL versions. `TST-INT-42` passes (test-plan revision, second-review disposition)
- **Direct Tests**: `TST-SIM-20`, `TST-SIM-21`, `TST-SIM-22`, `TST-SIM-23`, `TST-SIM-24`, `TST-SIM-25`, `TST-SIM-26`, `TST-SIM-27`, `TST-SIM-28`, `TST-SIM-34`, `TST-FUZ-09`, `TST-INT-42`
- **Requirement/Control Linked Tests**: `TST-BLD-01`, `TST-BLD-15`, `TST-INT-26`, `TST-IOP-01`, `TST-INT-04`, `TST-CNF-03`, `TST-SIM-03`, `TST-INT-34`, `TST-PERF-07`, `TST-PERF-03`, `TST-PERF-06`, `TST-SEC-04` (+1 more)
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Property-based testing (RapidCheck) / Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-129"></a>
#### ISS-129 (`WBS-2.3`): TLS Policy Compiler and Profiles

- **Category / Effort**: New · `4.7~10.5 PW` (E3: 15 tests + No basis (provisional) code 1.5~3)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-047`(WBS-0.43), `ISS-127`(WBS-2.1), `ISS-002`(WBS-0.2), `ISS-096`(WBS-0.103)
- **Traceability Basis**: REQ `REQ-TLS-08`, `REQ-TLS-15`, `REQ-TLS-16`, `REQ-TLS-17`, `REQ-TLS-18`, `REQ-TLS-19`, `REQ-TLS-22`, `REQ-TLS-23`, `REQ-TLS-24`, `REQ-TLS-25`, `REQ-TLS-26`, `REQ-TLS-36` | ADR `ADR-022` | SC `SC-35`, `SC-36`, `SC-38`, `SC-39`, `SC-40`, `SC-41`, `SC-42`, `SC-44`, `SC-46` | RISK `RISK-29`, `RISK-31`, `RISK-42`
- **Definition of Done (DoD)**: Policy compiler generating `SSL_CTX` settings, messaging/standard profiles, role-specific fields, revocation-check policy, 0-RTT disabled, and immutable contexts exist. `TST-INT-03`, `TST-INT-19`~`TST-INT-25`, `TST-INT-27`, `TST-INT-31`, `TST-INT-38` (compat-path minimum version), `TST-CNF-03`, `TST-CNF-04`, `TST-SIM-33`, and `TST-UNIT-02` (TLS fields) pass
- **Direct Tests**: `TST-INT-03`, `TST-INT-19`, `TST-INT-20`, `TST-INT-21`, `TST-INT-22`, `TST-INT-23`, `TST-INT-24`, `TST-INT-25`, `TST-INT-27`, `TST-INT-31`, `TST-INT-38`, `TST-CNF-03`, `TST-CNF-04`, `TST-SIM-33`, `TST-UNIT-02`
- **Requirement/Control Linked Tests**: `TST-INT-35`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +1 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-130"></a>
#### ISS-130 (`WBS-2.4`): Trust-Anchor Loading

- **Category / Effort**: New · `1~2.5 PW` (E3: 1 test + No basis (provisional) code 0.8~2)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-049`(WBS-0.45), `ISS-129`(WBS-2.3)
- **Traceability Basis**: SC `SC-45` | ASM `ASM-47`
- **Definition of Done (DoD)**: Three-platform trust-anchor loading and zero-anchor error handling exist. `TST-INT-32` passes on all three OSes
- **Direct Tests**: `TST-INT-32`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08`
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-131"></a>
#### ISS-131 (`WBS-2.5`): Session Resumption and Ticket Keys

- **Category / Effort**: New · `1~2.5 PW` (E3: 1 test + No basis (provisional) code 0.8~2)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-055`(WBS-0.51), `ISS-129`(WBS-2.3), `ISS-002`(WBS-0.2)
- **Traceability Basis**: REQ `REQ-TLS-34`, `REQ-TLS-35` | ADR `ADR-022` | SC `SC-43` | RISK `RISK-34`
- **Definition of Done (DoD)**: Session resumption disabled by default, server ticket-key rotation, and client 7-day check exist. `TST-INT-26` passes. Path suppressing ticket issuance on RNG failure when generating server ticket keys (ADR-022 §5-1, rev 4 return value) is implemented and tested
- **Direct Tests**: `TST-INT-26`
- **Requirement/Control Linked Tests**: `TST-FLT-13`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +1 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-132"></a>
#### ISS-132 (`WBS-2.6`): Secrets, Cryptographic Randomness, and Keylog Defense

- **Category / Effort**: New · `2.2~4.5 PW` (E3: 5 tests + No basis (provisional) code 1~2)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-050`(WBS-0.46), `ISS-051`(WBS-0.47), `ISS-087`(WBS-0.82), `ISS-127`(WBS-2.1), `ISS-006`(WBS-0.93), `ISS-095`(WBS-0.102)
- **Traceability Basis**: REQ `REQ-TLS-32`, `REQ-TLS-33`, `REQ-SEC-09`, `REQ-TST-09` | ADR `ADR-027` | SC `SC-59`, `SC-60`, `SC-61`, `SC-62`, `SC-63` | RISK `RISK-16`, `RISK-33`, `RISK-41`
- **Definition of Done (DoD)**: `secret_bytes`, log field allowlist, `crypto_random` (OS calls), compile-time exclusion of keylog callback, and `SSLKEYLOGFILE` defense exist. `TST-SEC-06`, `TST-SEC-08`, `TST-SEC-10`, `TST-FLT-13`, and `TST-SEC-11` pass. Sanitization of runtime log fields (hostnames, callback exception `what()`, OS/resolver error text) shares the rate-limited logger path of `WBS-1.17` (test-plan revision, second-review disposition). CI cell K-22 (`O-kl` `libssl` built with `enable-sslkeylog`) runs `TST-SEC-08` (2)(3)
- **Direct Tests**: `TST-SEC-06`, `TST-SEC-08`, `TST-SEC-10`, `TST-FLT-13`, `TST-SEC-11`
- **Requirement/Control Linked Tests**: `TST-BLD-18`, `TST-SIM-39`, `TST-UNIT-17`, `TST-BLD-15`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +5 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing / Timing & side-channel testing (dudect)

<a id="iss-133"></a>
#### ISS-133 (`WBS-2.7`): TLS Client Harness and Interoperability

- **Category / Effort**: New · `1.5~4.5 PW` (E3: 3 tests + No basis (provisional) harness 1~3)
- **Deliverable**: Harness, tests
- **Predecessor Issues**: `ISS-056`(WBS-0.52), `ISS-129`(WBS-2.3), `ISS-076`(WBS-0.71), `ISS-079`(WBS-0.74)
- **Traceability Basis**: REQ `REQ-TST-11` | RISK `RISK-08`, `RISK-26`
- **Definition of Done (DoD)**: Scripted-peer harness executing the `PV-36` list and interop tests against other TLS implementations exist. `TST-CNF-07`, `TST-IOP-01`, and `TST-IOP-03` pass
- **Direct Tests**: `TST-CNF-07`, `TST-IOP-01`, `TST-IOP-03`
- **Requirement/Control Linked Tests**: `TST-CNF-01`, `TST-CNF-02`, `TST-CNF-03`
- **CI Cells**: `K-15`
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated ABI regression testing (libabigail/abidiff)

<a id="iss-134"></a>
#### ISS-134 (`WBS-2.8`): "TLS Disabled" Package

- **Category / Effort**: New · `0.6~1.5 PW` (E3: 3 tests)
- **Deliverable**: Build config, tests
- **Predecessor Issues**: `ISS-128`(WBS-2.2)
- **Traceability Basis**: SC `SC-37`, `SC-73`
- **Definition of Done (DoD)**: In TLS-disabled builds, all secure entry points fail construction with an error. `TST-INT-35`, `TST-BLD-16`, and `TST-BLD-17` pass
- **Direct Tests**: `TST-INT-35`, `TST-BLD-16`, `TST-BLD-17`
- **Requirement/Control Linked Tests**: `TST-SIM-38`, `TST-INT-18`, `TST-SEC-09`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +5 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing / Automated ABI regression testing (libabigail/abidiff)

<a id="iss-135"></a>
#### ISS-135 (`WBS-2.9`): TLS Unit Gate

- **Category / Effort**: New · `0.5~1 PW` (No basis (provisional))
- **Deliverable**: Gate record
- **Predecessor Issues**: `ISS-128`(WBS-2.2), `ISS-129`(WBS-2.3), `ISS-130`(WBS-2.4), `ISS-131`(WBS-2.5), `ISS-132`(WBS-2.6), `ISS-133`(WBS-2.7), `ISS-134`(WBS-2.8)
- **Traceability Basis**: RISK `RISK-53`, `RISK-18`, `RISK-59`
- **Definition of Done (DoD)**: Tests in the "TLS" row of `test-plan.md` §11.2 satisfy §11.1 common rules across all three OpenSSL versions and `tlsfuzzer` results meet pass criteria. Gate record attaches `tools/build_trace.py` re-run summary line, with any new gaps assigned to tasks or returns. On failure, each failing item has a defect record and post-fix re-gate record (fix effort excluded here; see `roadmap.md` §10 "Excluded Effort")
- **Predecessor/Phase Gate Tests**: `TST-BLD-04`, `TST-BLD-05`, `TST-BLD-12`, `TST-INT-36`, `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-04`, `K-07`, `K-14`, `K-21`
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)
