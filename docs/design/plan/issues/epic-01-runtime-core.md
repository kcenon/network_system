---
doc_id: "NET-GUID-084"
doc_title: "Epic 1: Phase 1 — Core Runtime (OS Multiplexing · Loop · Timers · Backpressure · Execution Environment)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Epic 1: Phase 1 — Core Runtime (OS Multiplexing · Loop · Timers · Backpressure · Execution Environment)

> **Epic Scope**: 23 development issues (`ISS-104` ~ `ISS-126`)  
> **Canonical Sources**: [`wbs.md`](../execution/wbs.md), [`test-items.md`](../test/test-items.md), [`test-plan.md`](../test/test-plan.md), [`traceability.md`](../execution/traceability.md)  
> **Auto-generated**: `python3 -I tools/build_issues.py` (do not edit manually; every issue is linked to at least one `TST-*` test item.)

## Epic Issue Summary

| Issue ID | WBS | Task Name | Effort (PW) | Predecessors | Linked Tests (Direct · Transitive · Gate) | CI Cells |
|---|---|---|---|---|---|---|
| [ISS-104](#iss-104) | `WBS-1.1` | `sys_api` and Decorators | 1~2.5 | `ISS-008`(WBS-0.5), `ISS-095`(WBS-0.102) | `TST-BLD-07`, `TST-BLD-08`, `TST-CON-02`, `TST-FLT-01` +7 more | K-01, K-02, K-03, K-04 +5 more |
| [ISS-105](#iss-105) | `WBS-1.2` | Linux epoll Backend | 2~4 | `ISS-104`(WBS-1.1), `ISS-108`(WBS-1.5) | `TST-CON-01`, `TST-CON-02`, `TST-CON-03`, `TST-CON-04` +10 more | K-01, K-02, K-03, K-04 +5 more |
| [ISS-106](#iss-106) | `WBS-1.3` | macOS kqueue Backend | 2~4 | `ISS-104`(WBS-1.1), `ISS-108`(WBS-1.5), `ISS-035`(WBS-0.31) | `TST-INT-09`, `TST-CON-09`, `TST-CON-01`, `TST-PERF-01` +3 more | K-01, K-02, K-03, K-04 +5 more |
| [ISS-107](#iss-107) | `WBS-1.4` | Windows IOCP Backend | 3~6 | `ISS-104`(WBS-1.1), `ISS-108`(WBS-1.5), `ISS-034`(WBS-0.30) +1 more | `TST-CON-05`, `TST-CON-06`, `TST-FLT-08`, `TST-CON-01` +2 more | K-01, K-02, K-04, K-05 +3 more |
| [ISS-108](#iss-108) | `WBS-1.5` | Simulation Backend and Contract Test Suite | 5~12 | `ISS-104`(WBS-1.1), `ISS-097`(WBS-0.95) | `TST-CON-01`, `TST-CON-02`, `TST-CON-03`, `TST-CON-04` +17 more | K-01, K-02, K-04, K-05 +2 more |
| [ISS-109](#iss-109) | `WBS-1.6` | Event Loop and Per-Connection Serialization | 3.5~7.5 | `ISS-105`(WBS-1.2), `ISS-008`(WBS-0.5) | `TST-SIM-06`, `TST-SIM-10`, `TST-SIM-11`, `TST-SIM-12` +16 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-110](#iss-110) | `WBS-1.7` | Timers and Per-Connection Deadlines | 2~4.5 | `ISS-109`(WBS-1.6), `ISS-021`(WBS-0.17), `ISS-009`(WBS-0.6) | `TST-UNIT-01`, `TST-SIM-02`, `TST-SIM-03`, `TST-SIM-04` +6 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-111](#iss-111) | `WBS-1.8` | Slot Table and Generation Tokens | 1~2 | `ISS-109`(WBS-1.6) | `TST-CON-08`, `TST-FLT-07`, `TST-FLT-09`, `TST-FLT-12` +5 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-112](#iss-112) | `WBS-1.9` | Send Queue and Reservation Check | 3.2~7.5 | `ISS-109`(WBS-1.6) | `TST-SIM-07`, `TST-SIM-08`, `TST-SIM-31`, `TST-INT-04` +18 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-113](#iss-113) | `WBS-1.10` | Execution Environment | 3.7~8.5 | `ISS-109`(WBS-1.6), `ISS-008`(WBS-0.5), `ISS-025`(WBS-0.21) | `TST-LIFE-01`, `TST-LIFE-02`, `TST-LIFE-03`, `TST-LIFE-04` +15 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-114](#iss-114) | `WBS-1.11` | Affiliation Links and Reaper Mechanism | 2~4 | `ISS-113`(WBS-1.10), `ISS-041`(WBS-0.37), `ISS-005`(WBS-0.92) +1 more | `TST-LIFE-11`, `TST-LIFE-12` | K-01, K-02, K-03, K-04 +4 more |
| [ISS-115](#iss-115) | `WBS-1.12` | Stop/Close Gate and Blocking Rules | 3~6.5 | `ISS-113`(WBS-1.10) | `TST-SIM-13`, `TST-SIM-14`, `TST-SIM-15`, `TST-SIM-16` +6 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-116](#iss-116) | `WBS-1.13` | Name Resolver | 1.7~4 | `ISS-113`(WBS-1.10) | `TST-SIM-18`, `TST-SIM-19`, `TST-FLT-10`, `TST-INT-44` | K-01, K-02, K-03, K-04 +7 more |
| [ISS-117](#iss-117) | `WBS-1.14` | UDP | 1~3 | `ISS-109`(WBS-1.6), `ISS-003`(WBS-0.3) | `TST-CON-07` | K-01, K-02, K-04, K-05 +2 more |
| [ISS-118](#iss-118) | `WBS-1.15` | Listener: Accept, Connection Caps, and Bind | 2~4 | `ISS-109`(WBS-1.6), `ISS-092`(WBS-0.99) | `TST-SIM-09`, `TST-INT-16`, `TST-INT-17`, `TST-FLT-04` +7 more | K-01, K-02, K-03, K-04 +7 more |
| [ISS-119](#iss-119) | `WBS-1.16` | Error Categories and Error-Value Table | 1~2 | `ISS-109`(WBS-1.6) | `TST-UNIT-03`, `TST-UNIT-22`, `TST-INT-28` | K-01, K-02, K-03, K-04 +7 more |
| [ISS-120](#iss-120) | `WBS-1.17` | Warning-Log Rate Limiting | 1~2 | `ISS-109`(WBS-1.6), `ISS-039`(WBS-0.35) | `TST-SIM-32`, `TST-PERF-05`, `TST-SEC-11` | K-01, K-02, K-03, K-04 +6 more |
| [ISS-121](#iss-121) | `WBS-1.18` | Runtime Core Integration, Lifetime, and Performance Tests | 1.2~3 | `ISS-105`(WBS-1.2), `ISS-106`(WBS-1.3), `ISS-107`(WBS-1.4) +1 more | `TST-LIFE-08`, `TST-INT-15`, `TST-INT-14`, `TST-SIM-35` +9 more | K-01, K-02, K-03, K-04 +9 more |
| [ISS-122](#iss-122) | `WBS-1.19` | Record `io_uring` Non-Adoption | 0.1~0.2 | `ISS-008`(WBS-0.5) | `TST-HLD-01` | K-01, K-02, K-05 |
| [ISS-123](#iss-123) | `WBS-1.21` | Metrics and Trace Hooks | 1.2~3.5 | `ISS-109`(WBS-1.6), `ISS-009`(WBS-0.6), `ISS-116`(WBS-1.13) | `TST-SIM-32`, `TST-INT-45`, `TST-SIM-09`, `TST-SIM-25` +10 more | K-01, K-02, K-03, K-04 +8 more |
| [ISS-124](#iss-124) | `WBS-1.22` | Pin `PV-09` Re-Verification Tests in CI | 0.3~0.8 | `ISS-036`(WBS-0.32), `ISS-015`(WBS-0.11) | `TST-LIFE-01`, `TST-LIFE-02`, `TST-INT-40` | K-01, K-02, K-03, K-04 +4 more |
| [ISS-125](#iss-125) | `WBS-1.23` | Resolver Worker Exhaustion Measurement and Mitigation Ruling | 0.5~1.5 | `ISS-116`(WBS-1.13), `ISS-123`(WBS-1.21) | `TST-INT-45`, `TST-SIM-18` | K-01, K-02, K-03, K-04 +7 more |
| [ISS-126](#iss-126) | `WBS-1.20` | Runtime Core Unit Gate | 0.5~1 | `ISS-105`(WBS-1.2), `ISS-106`(WBS-1.3), `ISS-107`(WBS-1.4) +19 more | `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` | Audit/Deferred |

---

## Detailed Development Issue Specifications

<a id="iss-104"></a>
#### ISS-104 (`WBS-1.1`): `sys_api` and Decorators

- **Category / Effort**: New · `1~2.5 PW` (No basis (provisional): refining WBS-0.29 prototype; re-estimate via E8)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-008`(WBS-0.5), `ISS-095`(WBS-0.102)
- **Traceability Basis**: REQ `REQ-RT-19`, `REQ-TST-02`, `REQ-TST-09` | ADR `ADR-011` | SC `SC-86`, `SC-87`
- **Definition of Done (DoD)**: Indirection layer for socket/multiplexing calls and fault-injection decorator exist. `TST-BLD-07` (0 direct clock/socket calls) and `TST-BLD-08` (in-memory backend link) pass
- **Direct Tests**: `TST-BLD-07`, `TST-BLD-08`
- **Requirement/Control Linked Tests**: `TST-CON-02`, `TST-FLT-01`, `TST-FLT-02`, `TST-FLT-05`, `TST-FLT-06`, `TST-BLD-09`, `TST-BLD-18`, `TST-INT-09`, `TST-CON-09`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +1 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-105"></a>
#### ISS-105 (`WBS-1.2`): Linux epoll Backend

- **Category / Effort**: New · `2~4 PW` (No basis (provisional): WBS-0.24 prototype size × 1.5~3; re-estimate via E8)
- **Deliverable**: Code
- **Predecessor Issues**: `ISS-104`(WBS-1.1), `ISS-108`(WBS-1.5)
- **Traceability Basis**: REQ `REQ-IO-01`, `REQ-IO-02`, `REQ-IO-03`, `REQ-IO-04`, `REQ-IO-05`, `REQ-IO-06`, `REQ-IO-10`, `REQ-IO-11`, `REQ-IO-12`, `REQ-IO-16`, `REQ-IO-17` | ASM `ASM-08`
- **Definition of Done (DoD)**: Edge-triggered epoll backend passes all contract tests (`WBS-1.5`) plus `TST-CON-01`~`TST-CON-06`, `TST-CON-09`, `TST-INT-09`, and `TST-INT-10` on Linux. Minimum kernel version (`ASM-08`) is documented in build docs
- **Direct Tests**: `TST-CON-01`, `TST-CON-02`, `TST-CON-03`, `TST-CON-04`, `TST-CON-05`, `TST-CON-06`, `TST-CON-09`, `TST-INT-09`, `TST-INT-10`
- **Requirement/Control Linked Tests**: `TST-PERF-01`, `TST-FLT-01`, `TST-FLT-07`, `TST-FLT-03`, `TST-FLT-02`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +1 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy)

<a id="iss-106"></a>
#### ISS-106 (`WBS-1.3`): macOS kqueue Backend

- **Category / Effort**: New · `2~4 PW` (No basis (provisional): re-estimate via E8)
- **Deliverable**: Code
- **Predecessor Issues**: `ISS-104`(WBS-1.1), `ISS-108`(WBS-1.5), `ISS-035`(WBS-0.31)
- **Traceability Basis**: REQ `REQ-IO-01`, `REQ-IO-02`, `REQ-IO-05`, `REQ-IO-06`, `REQ-IO-10`, `REQ-IO-16` | ASM `ASM-05`, `ASM-06`
- **Definition of Done (DoD)**: `EV_CLEAR` kqueue backend passes the same tests on macOS. Handling of `SO_NOSIGPIPE` (`ASM-05`) and lack of `accept4` (`ASM-06`) is present in code and tests (`TST-INT-09`, `TST-CON-09`)
- **Direct Tests**: `TST-INT-09`, `TST-CON-09`, `TST-CON-01`
- **Requirement/Control Linked Tests**: `TST-PERF-01`, `TST-CON-02`, `TST-FLT-03`, `TST-CON-03`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +1 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Property-based testing (RapidCheck) / Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy)

<a id="iss-107"></a>
#### ISS-107 (`WBS-1.4`): Windows IOCP Backend

- **Category / Effort**: New · `3~6 PW` (No basis (provisional): 1.5× epoll due to completion-model difference (judgment); re-estimate via E8)
- **Deliverable**: Code
- **Predecessor Issues**: `ISS-104`(WBS-1.1), `ISS-108`(WBS-1.5), `ISS-034`(WBS-0.30), `ISS-081`(WBS-0.76)
- **Traceability Basis**: REQ `REQ-IO-01`, `REQ-IO-13`, `REQ-IO-14`, `REQ-BLD-01` | ASM `ASM-07` | RISK `RISK-06`, `RISK-38`
- **Definition of Done (DoD)**: IOCP backend passes contract tests plus `TST-CON-05`, `TST-CON-06`, and `TST-FLT-08` on Windows. `AcceptEx`/`ConnectEx` paths and `OVERLAPPED` lifetimes satisfy `REQ-IO-13` and `14`
- **Direct Tests**: `TST-CON-05`, `TST-CON-06`, `TST-FLT-08`
- **Requirement/Control Linked Tests**: `TST-CON-01`, `TST-PERF-01`, `TST-BLD-12`
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`, `K-16`
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy)

<a id="iss-108"></a>
#### ISS-108 (`WBS-1.5`): Simulation Backend and Contract Test Suite

- **Category / Effort**: New · `5~12 PW` (E3: 20 tests × 0.2~0.5 + No basis (provisional) code 1~2)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-104`(WBS-1.1), `ISS-097`(WBS-0.95)
- **Traceability Basis**: REQ `REQ-RT-17`, `REQ-RT-19`, `REQ-TST-04`, `REQ-IO-03`, `REQ-IO-04`, `REQ-IO-05`, `REQ-IO-08`, `REQ-IO-11` | RISK `RISK-07`
- **Definition of Done (DoD)**: Simulation backend, contract tests (`TST-CON-01`~`TST-CON-09`), and fault-injection tests (`TST-FLT-01`~`TST-FLT-07`, `TST-FLT-09`, `TST-FLT-12`) produce identical verdicts across all four backends and reproduce deterministically from seeds
- **Direct Tests**: `TST-CON-01`, `TST-CON-02`, `TST-CON-03`, `TST-CON-04`, `TST-CON-05`, `TST-CON-06`, `TST-CON-07`, `TST-CON-08`, `TST-CON-09`, `TST-FLT-01`, `TST-FLT-02`, `TST-FLT-03`, `TST-FLT-04`, `TST-FLT-05`, `TST-FLT-06`, `TST-FLT-07`, `TST-FLT-09`, `TST-FLT-12`, `TST-SIM-01`
- **Requirement/Control Linked Tests**: `TST-LIFE-07`, `TST-INT-10`
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy)

<a id="iss-109"></a>
#### ISS-109 (`WBS-1.6`): Event Loop and Per-Connection Serialization

- **Category / Effort**: New · `3.5~7.5 PW` (E3: 7 tests + No basis (provisional) code 2~4)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-105`(WBS-1.2), `ISS-008`(WBS-0.5)
- **Traceability Basis**: REQ `REQ-RT-01`, `REQ-RT-02`, `REQ-RT-03`, `REQ-RT-05`, `REQ-RT-06`, `REQ-RT-07`, `REQ-RT-11`, `REQ-RT-15`, `REQ-API-21`, `REQ-API-22`, `REQ-API-23`, `REQ-API-24`, `REQ-API-31` | ADR `ADR-002`, `ADR-010` | SC `SC-69`
- **Definition of Done (DoD)**: Event loop, per-connection serialization, and callback dispatcher (with exception isolation) exist. `TST-SIM-06`, `TST-SIM-10`, `TST-SIM-11`, `TST-SIM-12`, `TST-SIM-17`, `TST-INT-01`, and `TST-INT-02` pass
- **Direct Tests**: `TST-SIM-06`, `TST-SIM-10`, `TST-SIM-11`, `TST-SIM-12`, `TST-SIM-17`, `TST-INT-01`, `TST-INT-02`
- **Requirement/Control Linked Tests**: `TST-CON-01`, `TST-BLD-01`, `TST-INT-08`, `TST-INT-43`, `TST-CON-08`, `TST-FLT-06`, `TST-FLT-09`, `TST-FLT-10`, `TST-INT-40`, `TST-IOP-02`, `TST-API-06`, `TST-SIM-13` (+1 more)
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Differential testing · Grammar-based fuzzing / Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-110"></a>
#### ISS-110 (`WBS-1.7`): Timers and Per-Connection Deadlines

- **Category / Effort**: New · `2~4.5 PW` (E3: 5 tests + No basis (provisional) code 1~2)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-109`(WBS-1.6), `ISS-021`(WBS-0.17), `ISS-009`(WBS-0.6)
- **Traceability Basis**: REQ `REQ-TMR-01`, `REQ-TMR-02`, `REQ-TMR-03`, `REQ-TMR-04`, `REQ-TMR-06`, `REQ-RT-18`, `REQ-TST-01`, `REQ-SEC-12` | ADR `ADR-007` | SC `SC-17`, `SC-19`, `SC-20`, `SC-31` | RISK `RISK-15`, `RISK-37`
- **Definition of Done (DoD)**: Heap timer, injected monotonic clock, and five per-connection deadlines (connect, read-idle, write-stall, total-idle, close) exist. Write-stall deadline defaults to `WBS-0.17` value. `TST-UNIT-01` and `TST-SIM-02`~`TST-SIM-05` pass. Zero or negative deadline values fail construction; disabling requires a named sentinel and emits one warning log and counter increment (`REQ-SEC-12`, ADR-007 §8)
- **Direct Tests**: `TST-UNIT-01`, `TST-SIM-02`, `TST-SIM-03`, `TST-SIM-04`, `TST-SIM-05`
- **Requirement/Control Linked Tests**: `TST-BLD-07`, `TST-CON-05`, `TST-SEC-04`, `TST-IOP-03`, `TST-SIM-36`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Property-based testing (RapidCheck) / Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-111"></a>
#### ISS-111 (`WBS-1.8`): Slot Table and Generation Tokens

- **Category / Effort**: New · `1~2 PW` (No basis (provisional): tests counted in WBS-1.5; re-estimate via E8)
- **Deliverable**: Code
- **Predecessor Issues**: `ISS-109`(WBS-1.6)
- **Traceability Basis**: REQ `REQ-RT-11`, `REQ-RT-12`, `REQ-IO-04` | ADR `ADR-004` | SC `SC-56`
- **Definition of Done (DoD)**: Slot table, generation tokens, and end-of-iteration reclamation exist. `TST-CON-08`, `TST-FLT-07`, `TST-FLT-09`, and `TST-FLT-12` pass on all four backends
- **Direct Tests**: `TST-CON-08`, `TST-FLT-07`, `TST-FLT-09`, `TST-FLT-12`
- **Requirement/Control Linked Tests**: `TST-FLT-06`, `TST-FLT-08`, `TST-SIM-26`, `TST-INT-42`, `TST-LIFE-11`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy) / Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated mutation testing (Mull) · Adversarial DoS load testing / Timing & side-channel testing (dudect)

<a id="iss-112"></a>
#### ISS-112 (`WBS-1.9`): Send Queue and Reservation Check

- **Category / Effort**: New · `3.2~7.5 PW` (E3: 9 tests + No basis (provisional) code 1.5~3)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-109`(WBS-1.6)
- **Traceability Basis**: REQ `REQ-BUF-01`, `REQ-BUF-02`, `REQ-BUF-03`, `REQ-BUF-04`, `REQ-BUF-05`, `REQ-BUF-07`, `REQ-API-15`, `REQ-API-16`, `REQ-API-17`, `REQ-API-18`, `REQ-API-19`, `REQ-SEC-12` | ADR `ADR-005`, `ADR-006`, `ADR-044` | SC `SC-21`, `SC-34`, `SC-57`
- **Definition of Done (DoD)**: Single per-connection send queue and drain function, reservation formula `r(m)=f(m)+e(f(m))`, and receive-buffering cap exist. `TST-SIM-07`, `TST-SIM-08`, `TST-SIM-31`, `TST-INT-04`~`TST-INT-07`, and `TST-API-13` pass. Zero or negative send-queue or receive-buffer limits fail construction (`REQ-SEC-12`, ADR-006 §7-1). `TST-INT-41` passes (test-plan revision, second-review disposition)
- **Direct Tests**: `TST-SIM-07`, `TST-SIM-08`, `TST-SIM-31`, `TST-INT-04`, `TST-INT-05`, `TST-INT-06`, `TST-INT-07`, `TST-API-13`, `TST-INT-41`
- **Requirement/Control Linked Tests**: `TST-SIM-27`, `TST-SIM-30`, `TST-BLD-07`, `TST-CON-04`, `TST-FLT-05`, `TST-PERF-04`, `TST-API-06`, `TST-UNIT-03`, `TST-UNIT-22`, `TST-SEC-04`, `TST-PERF-07`, `TST-SIM-28` (+1 more)
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Property-based testing (RapidCheck) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-113"></a>
#### ISS-113 (`WBS-1.10`): Execution Environment

- **Category / Effort**: New · `3.7~8.5 PW` (E3: 9 tests + No basis (provisional) code 2~4)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-109`(WBS-1.6), `ISS-008`(WBS-0.5), `ISS-025`(WBS-0.21)
- **Traceability Basis**: REQ `REQ-RT-15`, `REQ-RT-16`, `REQ-RT-22`, `REQ-RT-23`, `REQ-RT-24`, `REQ-RT-25`, `REQ-RT-26`, `REQ-BUF-09` | ADR `ADR-009` | SC `SC-58` | RISK `RISK-01`, `RISK-03`, `RISK-40`
- **Definition of Done (DoD)**: `thread_base` loop-worker provider, resolver/offload `thread_pool`, `IExecutor` integration, and cancellation tokens exist; destroyed only on user threads. `TST-LIFE-01`~`TST-LIFE-07` and `TST-LIFE-09` pass. If `PV-09` failed, built with `std::thread` provider (`RISK-01`). `TST-INT-40` passes (test-plan revision, second-review disposition)
- **Direct Tests**: `TST-LIFE-01`, `TST-LIFE-02`, `TST-LIFE-03`, `TST-LIFE-04`, `TST-LIFE-05`, `TST-LIFE-06`, `TST-LIFE-07`, `TST-LIFE-09`, `TST-INT-40`
- **Requirement/Control Linked Tests**: `TST-FLT-10`, `TST-SIM-17`, `TST-LIFE-11`, `TST-BLD-07`, `TST-SIM-19`, `TST-INT-44`, `TST-LIFE-08`, `TST-LIFE-10`, `TST-LIFE-12`, `TST-BLD-08`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated mutation testing (Mull) · Adversarial DoS load testing / Timing & side-channel testing (dudect)

<a id="iss-114"></a>
#### ISS-114 (`WBS-1.11`): Affiliation Links and Reaper Mechanism

- **Category / Effort**: New · `2~4 PW` (E3: 2 tests + No basis (provisional) code 1.5~3 (reuses PV-14 prototype))
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-113`(WBS-1.10), `ISS-041`(WBS-0.37), `ISS-005`(WBS-0.92), `ISS-095`(WBS-0.102)
- **Traceability Basis**: REQ `REQ-RT-27` | ADR `ADR-009`, `ADR-003` | RISK `RISK-02`
- **Definition of Done (DoD)**: Executed only if `PV-14` passed. Environment-affiliation tagging, reaper list and thread, and cycle detection exist. `TST-LIFE-11` and `TST-LIFE-12` pass. If `PV-14` failed, replaced by a recorded death test treating legacy-form release on any other execution-environment thread as F1. Cumulative reaper counter and F1/F3 diagnostic messages match ADR-009 §3-6 and §3-10
- **Direct Tests**: `TST-LIFE-11`, `TST-LIFE-12`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08`
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)

<a id="iss-115"></a>
#### ISS-115 (`WBS-1.12`): Stop/Close Gate and Blocking Rules

- **Category / Effort**: New · `3~6.5 PW` (E3: 7 tests + No basis (provisional) code 1.5~3)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-113`(WBS-1.10)
- **Traceability Basis**: REQ `REQ-RT-08`, `REQ-RT-09`, `REQ-RT-10`, `REQ-RT-13`, `REQ-API-26`, `REQ-API-27`, `REQ-API-33`, `REQ-API-37`, `REQ-IO-24` | ADR `ADR-003`, `ADR-049` | SC `SC-88` | RISK `RISK-35`
- **Definition of Done (DoD)**: Gate, in-flight counter, stop-only pump, blocking-table semantics, and refusal to wait in callback context exist. `TST-SIM-13`~`TST-SIM-16` and `TST-INT-11`~`TST-INT-13` pass
- **Direct Tests**: `TST-SIM-13`, `TST-SIM-14`, `TST-SIM-15`, `TST-SIM-16`, `TST-INT-11`, `TST-INT-12`, `TST-INT-13`
- **Requirement/Control Linked Tests**: `TST-LIFE-03`, `TST-SIM-38`, `TST-BLD-07`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-116"></a>
#### ISS-116 (`WBS-1.13`): Name Resolver

- **Category / Effort**: New · `1.7~4 PW` (E3: 4 tests + No basis (provisional) code 1~2)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-113`(WBS-1.10)
- **Traceability Basis**: REQ `REQ-IO-20`, `REQ-BUF-09` | ADR `ADR-008` | SC `SC-32` | ASM `ASM-07` | RISK `RISK-03`
- **Definition of Done (DoD)**: Pool-backed resolver and resolution queue cap exist. `TST-SIM-18`, `TST-SIM-19`, and `TST-FLT-10` pass. Upper bound on how long pending `getaddrinfo` can hold execution-environment destruction (`RISK-03`) is documented. `TST-INT-44` passes (test-plan revision, second-review disposition)
- **Direct Tests**: `TST-SIM-18`, `TST-SIM-19`, `TST-FLT-10`, `TST-INT-44`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Property-based testing (RapidCheck) / Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-117"></a>
#### ISS-117 (`WBS-1.14`): UDP

- **Category / Effort**: New · `1~3 PW` (No basis (provisional): R2-C36 2,390 UDP lines include asio facade so not scaled)
- **Deliverable**: Code
- **Predecessor Issues**: `ISS-109`(WBS-1.6), `ISS-003`(WBS-0.3)
- **Traceability Basis**: REQ `REQ-IO-26`
- **Definition of Done (DoD)**: Asynchronous UDP receive (with sender address) and targeted send exist. `TST-CON-07` passes on all three OSes
- **Direct Tests**: `TST-CON-07`
- **CI Cells**: `K-01`, `K-02`, `K-04`, `K-05`, `K-07`, `K-08`

<a id="iss-118"></a>
#### ISS-118 (`WBS-1.15`): Listener: Accept, Connection Caps, and Bind

- **Category / Effort**: New · `2~4 PW` (E3: 4 tests + No basis (provisional) code 1~2)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-109`(WBS-1.6), `ISS-092`(WBS-0.99)
- **Traceability Basis**: REQ `REQ-IO-08`, `REQ-BUF-08`, `REQ-SEC-03`, `REQ-TST-10`, `REQ-SEC-12` | ADR `ADR-023` | SC `SC-01`, `SC-02`, `SC-33`, `SC-51` | RISK `RISK-21`, `RISK-30`
- **Definition of Done (DoD)**: Transient accept error and `EMFILE` handling, per-listener and per-address connection caps, mandatory bind address, and actual bound-address query exist. `TST-SIM-09`, `TST-INT-16`, `TST-INT-17`, `TST-FLT-04`, and `TST-FLT-11` pass. Zero or negative connection/per-address caps fail construction (`REQ-SEC-12`, ADR-023 §2)
- **Direct Tests**: `TST-SIM-09`, `TST-INT-16`, `TST-INT-17`, `TST-FLT-04`, `TST-FLT-11`
- **Requirement/Control Linked Tests**: `TST-INT-33`, `TST-BLD-07`, `TST-SEC-04`, `TST-INT-34`, `TST-INT-37`, `TST-SEC-05`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-119"></a>
#### ISS-119 (`WBS-1.16`): Error Categories and Error-Value Table

- **Category / Effort**: New · `1~2 PW` (E3: 2 tests + No basis (provisional) code 0.5~1)
- **Deliverable**: Code, table
- **Predecessor Issues**: `ISS-109`(WBS-1.6)
- **Traceability Basis**: REQ `REQ-API-12` | ADR `ADR-048` | ASM `ASM-33` | RISK `RISK-12`, `RISK-18`
- **Definition of Done (DoD)**: Categories (`network.runtime`, `network.tls`, etc.) and error-value mapping table exist. `TST-UNIT-03` and `TST-UNIT-22` pass. If `common_system` constants (`ASM-33`) have not landed yet, temporary mappings are marked and replaced after `WBS-0.15`
- **Direct Tests**: `TST-UNIT-03`, `TST-UNIT-22`
- **Requirement/Control Linked Tests**: `TST-INT-28`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more

<a id="iss-120"></a>
#### ISS-120 (`WBS-1.17`): Warning-Log Rate Limiting

- **Category / Effort**: New · `1~2 PW` (E3: 2 tests + No basis (provisional) code 0.5~1)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-109`(WBS-1.6), `ISS-039`(WBS-0.35)
- **Traceability Basis**: REQ `REQ-OBS-09` | ADR `ADR-012` | SC `SC-70`
- **Definition of Done (DoD)**: Per-connection and per-listener rate limiting for identical warning categories exists. `TST-SIM-32` and `TST-PERF-05` pass
- **Direct Tests**: `TST-SIM-32`, `TST-PERF-05`, `TST-SEC-11`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-07`, `K-08`, `K-09` +2 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing

<a id="iss-121"></a>
#### ISS-121 (`WBS-1.18`): Runtime Core Integration, Lifetime, and Performance Tests

- **Category / Effort**: New · `1.2~3 PW` (E3: 6 tests)
- **Deliverable**: Tests
- **Predecessor Issues**: `ISS-105`(WBS-1.2), `ISS-106`(WBS-1.3), `ISS-107`(WBS-1.4), `ISS-115`(WBS-1.12)
- **Traceability Basis**: REQ `REQ-TST-07`, `REQ-IO-01`, `REQ-SEC-05`, `REQ-API-34`, `REQ-API-28` | ASM `ASM-11`, `ASM-72` | RISK `RISK-04`
- **Definition of Done (DoD)**: `TST-LIFE-08` (leaks), `TST-INT-15`, `TST-INT-14`, `TST-SIM-35`, `TST-PERF-01`, and `TST-PERF-02` exist and pass
- **Direct Tests**: `TST-LIFE-08`, `TST-INT-15`, `TST-INT-14`, `TST-SIM-35`, `TST-PERF-01`, `TST-PERF-02`
- **Requirement/Control Linked Tests**: `TST-LIFE-01`, `TST-LIFE-09`, `TST-LIFE-11`, `TST-PERF-04`, `TST-BLD-08`, `TST-CON-01`, `TST-SIM-01`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +5 more

<a id="iss-122"></a>
#### ISS-122 (`WBS-1.19`): Record `io_uring` Non-Adoption

- **Category / Effort**: New · `0.1~0.2 PW` (E6)
- **Deliverable**: Documentation
- **Predecessor Issues**: `ISS-008`(WBS-0.5)
- **Traceability Basis**: REQ `REQ-IO-15` | ASM `ASM-63`
- **Definition of Done (DoD)**: ADR-001's `io_uring` non-adoption and revisit conditions are documented in build docs, and `TST-HLD-01` is recorded as deferred
- **Direct Tests**: `TST-HLD-01`
- **CI Cells**: `K-01`, `K-02`, `K-05`

<a id="iss-123"></a>
#### ISS-123 (`WBS-1.21`): Metrics and Trace Hooks

- **Category / Effort**: New · `1.2~3.5 PW` (E3: +1 test + No basis (provisional): code size of 15+ metric items unknown; re-estimated in WBS-0.96)
- **Deliverable**: Code, tests
- **Predecessor Issues**: `ISS-109`(WBS-1.6), `ISS-009`(WBS-0.6), `ISS-116`(WBS-1.13)
- **Traceability Basis**: REQ `REQ-OBS-03`, `REQ-OBS-04`, `REQ-OBS-05`, `REQ-OBS-07`, `REQ-OBS-08`, `REQ-OBS-10` | ADR `ADR-012` | SC `SC-74`
- **Definition of Done (DoD)**: ADR-012 §3 per-loop counters/gauges and `metrics_snapshot()`, plus §4 connection-lifetime trace hooks exist. Contract that hooks/loggers do not block the loop (`REQ-OBS-07`) and call-latency metrics (`REQ-OBS-08`) exist. Feeds SC-74 counters for the migration status table and suppression counts for `TST-SIM-32`. In-flight name-resolution elapsed-time metric (`REQ-OBS-10`, ADR-008) exists. `TST-INT-45` passes (test-plan revision, second-review disposition)
- **Direct Tests**: `TST-SIM-32`, `TST-INT-45`
- **Requirement/Control Linked Tests**: `TST-SIM-09`, `TST-SIM-25`, `TST-SIM-26`, `TST-SIM-27`, `TST-SIM-36`, `TST-INT-36`, `TST-INT-37`, `TST-INT-19`, `TST-INT-31`, `TST-SEC-04`, `TST-SEC-05`, `TST-SEC-08`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +4 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Automated mutation testing (Mull) · Adversarial DoS load testing / Consumer-driven contract testing · Shadow/soak testing

<a id="iss-124"></a>
#### ISS-124 (`WBS-1.22`): Pin `PV-09` Re-Verification Tests in CI

- **Category / Effort**: New · `0.3~0.8 PW` (E3: 2~3 CI checks × 0.1~0.25)
- **Deliverable**: CI job
- **Predecessor Issues**: `ISS-036`(WBS-0.32), `ISS-015`(WBS-0.11)
- **Traceability Basis**: PV `PV-09` | ASM `ASM-01`, `ASM-19`, `ASM-101` | RISK `RISK-72`
- **Definition of Done (DoD)**: `PV-09` tests (1)~(6) run as a CI job and are required checks on PRs bumping the `thread_system` dependency pin. Initial run results are logged
- **Predecessor/Phase Gate Tests**: `TST-LIFE-01`, `TST-LIFE-02`, `TST-INT-40` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08`
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)

<a id="iss-125"></a>
#### ISS-125 (`WBS-1.23`): Resolver Worker Exhaustion Measurement and Mitigation Ruling

- **Category / Effort**: New · `0.5~1.5 PW` (No basis (provisional): scenario count unknown (judgment))
- **Deliverable**: Measurement and ruling record
- **Predecessor Issues**: `ISS-116`(WBS-1.13), `ISS-123`(WBS-1.21)
- **Traceability Basis**: REQ `REQ-OBS-10`, `REQ-IO-20` | ADR `ADR-008` | RISK `RISK-03`
- **Definition of Done (DoD)**: Measure resolver-worker exhaustion conditions under injected resolution delay and repeated same-host requests on the simulation backend using `WBS-1.21` metrics (`REQ-OBS-10`). Record "include / exclude" rulings with measured data for both candidate mitigations left by core design (dedicated resolver pool, per-hostname concurrent resolution cap); if included, request ADR-008 revision from design owners. Placed as a Phase 1 measurement rather than a PV (judgment: both candidates can be added inside the resolver without changing public APIs)
- **Requirement/Control Linked Tests**: `TST-INT-45`, `TST-SIM-18`
- **CI Cells**: `K-01`, `K-02`, `K-03`, `K-04`, `K-05`, `K-06`, `K-07`, `K-08` +3 more
- **Recommended Extended Testing (`test-plan.md` §14)**: Network degradation & chaos testing (tc netem/Toxiproxy/Clumsy)

<a id="iss-126"></a>
#### ISS-126 (`WBS-1.20`): Runtime Core Unit Gate

- **Category / Effort**: New · `0.5~1 PW` (No basis (provisional): failure-triage count unknown)
- **Deliverable**: Gate record
- **Predecessor Issues**: `ISS-105`(WBS-1.2), `ISS-106`(WBS-1.3), `ISS-107`(WBS-1.4), `ISS-108`(WBS-1.5), `ISS-109`(WBS-1.6), `ISS-110`(WBS-1.7), `ISS-111`(WBS-1.8), `ISS-112`(WBS-1.9), `ISS-113`(WBS-1.10), `ISS-114`(WBS-1.11), `ISS-115`(WBS-1.12), `ISS-116`(WBS-1.13), `ISS-117`(WBS-1.14), `ISS-118`(WBS-1.15), `ISS-119`(WBS-1.16), `ISS-120`(WBS-1.17), `ISS-121`(WBS-1.18), `ISS-026`(WBS-0.22), `ISS-122`(WBS-1.19), `ISS-123`(WBS-1.21), `ISS-124`(WBS-1.22), `ISS-125`(WBS-1.23)
- **Traceability Basis**: RISK `RISK-53`, `RISK-18`, `RISK-59`
- **Definition of Done (DoD)**: Tests in the "Runtime Core" row of `test-plan.md` §11.2 satisfy §11.1 common rules (K-01~K-08 PR pass + 7 consecutive nightly passes). Gate record attaches `tools/build_trace.py` re-run summary line, with any new gaps assigned to tasks or returns. On failure, each failing item has a defect record and post-fix re-gate record (fix effort excluded here; see `roadmap.md` §10 "Excluded Effort")
- **Predecessor/Phase Gate Tests**: `TST-CHK-01`, `TST-CHK-05`, `TST-CHK-06`, `TST-CHK-07` *(verified by these gate tests once the deliverable/decision/PV completes)*
- **CI Cells**: Artifact Audit (`CHK`) or Deferred (`HLD`)
- **Recommended Extended Testing (`test-plan.md` §14)**: Concurrency model checking (Relacy/CDSChecker) · Formal verification (TLA+/CBMC)
