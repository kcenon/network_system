---
doc_id: "NET-INTR-002"
doc_title: "Integration, Security & Acceptance Test Plan: `network_system`"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "INTR"
---

# Integration, Security & Acceptance Test Plan: `network_system`

> **Document Status**: Draft (2026-12-07). Consolidates the post-unit-test ([`unit-test-plan.md`](unit-test-plan.md)) verification plans covering Integration (`INT`), Lifecycle (`LIFE`), Fuzzing (`FUZ`), Conformance (`CNF`), Interoperability (`IOP`), Performance (`PERF`), Security (`SEC`), API/Build (`API`/`BLD`), Audit Checks (`CHK`), and downstream consumer migration acceptance testing.
> **Canonical Sources**: Item details are governed by [`test-items.md`](../test/test-items.md), the CI matrix by [`test-plan.md`](../test/test-plan.md) §4.2, release gates by [`security-plan.md`](../security/security-plan.md) §5.2, and consumer acceptance procedures by [`migration.md`](../execution/migration.md) §4.3.

---

## 1. Overall Verification Layer Matrix (Post-Unit)

Of the 229 total test items, excluding the 86 unit and deterministic-layer items, **143 items** span the 10 layers below to verify real OS behavior, multithreading, external tools, security mutations, packaging, and downstream consumer acceptance.

| Layer | Item Count (State) | Purpose and Key Verification Scope | Primary CI Cells |
|---|---|---|---|
| **Real-Socket Integration (`INT`)** | 45 (Enabled) | Multi-loop/multithreaded data races (TSan), real RST/`SIGPIPE`/`EINTR`, real TLS handshakes, certificate/hostname verification, early-data blocking, pool worker exception isolation (`INT-40`), TLS-disabled builds (`INT-35`), OpenSSL 3.5 build to 4.0/4.1 runtime (`INT-36`) | `K-01`–`08`, `K-20`, `K-21` |
| **Shutdown & Lifecycle (`LIFE`)** | 12 (Enabled) | Execution environment and runtime creation/destruction, zero lingering threads after destruction (`REQ-TST-07`), post-destruction handle access defense, `F1`/`F2`/`F3` death tests (`LIFE-10`, `12`), reaper thread (`LIFE-11`) | `K-01`–`09` |
| **Fuzzing (`FUZ`)** | 9 (Enabled) | 7 protocol cores (`FUZ-01`–`07`) + corpus regression replay (`FUZ-08`, including macOS and MSan) + TLS transform layer fuzzing over simulation (`FUZ-09`); libFuzzer + ASan/UBSan | `K-11` (PR 600s, batch 3600s/6h; Phase 3 exit 72h), `K-05`, `K-10`, `K-12` |
| **Conformance (`CNF`)** | 7 (Enabled) | Autobahn WebSocket suite, `tlsfuzzer` / `testssl.sh`, HTTP/1.1 & WS RFC MUST cross-check (`CNF-05`), adapter boundary conformance (`CNF-06`) | `K-13`, `K-15` (Docker, OpenSSL 3.5/4.0/4.1) |
| **Interoperability (`IOP`)** | 3 (Enabled) | External TLS implementation interoperability (`IOP-01`), legacy `network_system` <-> new module plaintext TCP wire interoperability (`IOP-02`), external HTTP/WS implementation interoperability (`IOP-03`, Linux only) | `K-15` |
| **Load & Performance (`PERF`)** | 7 (Enabled) | 10,000-connection scale (`PERF-01`), throughput/latency/memory baseline comparison (`PERF-02`, `05`, `06`, `07`), in-flight handshake cap `H` (`PERF-03`), long-running soak leak check (`PERF-04`) | `K-16` (nightly/weekly), `K-17` |
| **Security Controls & Mutation (`SEC`)** | 11 (Enabled) | `CONTROL_POINT` cross-check (`SEC-01`), mutation job (`SEC-02`), rejection of 0/negative limits and deadlines (`SEC-04`), key-logging block and `enable-sslkeylog` check (`SEC-08`, `K-22`), zero excluded-protocol symbols (`SEC-09`), `secret_bytes` cleansing (`SEC-10`) | `K-01`, `05`, `10`, `13`, `14`, `22` |
| **API & Source Compatibility (`API`)** | 14 (Enabled) | Consumer usage corpus compilation (`API-01`), zero `asio` in public headers (`API-06`), simultaneous linking coexistence of legacy and new modules (`API-07`), ABI check (`API-12`), behavior-change table verification | `K-01`, `07`, `14`, `18` |
| **Build & Packaging (`BLD`)** | 18 (Enabled) | Zero `asio` in product/install artifacts (`BLD-01`, `02`), banned API and wall-clock call checks (`BLD-07`, `15`), global mutable state symbol check (`BLD-08`), CI quality gate blocking proof (`BLD-11`), minimum OpenSSL version rejection (`BLD-12`), zero test-seam symbols (`BLD-18`) | `K-01`, `04`, `07`, `14`, `18`, `20` |
| **Artifact Audits (`CHK`)** | 10 (Audit) | 4 mandatory process requirements not covered by automated tests (`REQ-MIG-08`, `09`, `12`, `17` -> `CHK-01`–`04`), procedural control cross-checks, full CI matrix vs. enabled-item reconciliation (`CHK-10`: 0 unassigned) | `K-13` (PR) and release process |
| **Deferred (`HLD`)** | 7 (Deferred) | 38 mandatory requirements activated when decision gates `J-1`–`J-4` (HTTP server/compression, HTTP/2 & gRPC, QUIC, DTLS) and `io_uring` are opened (including deferred `TST-UNIT-08`) | Assigned when decision gate opens |

---

## 2. CI Execution Matrix (`K-01`–`K-22`) and Platform Strategy

### 2.1 CI Cadence Summary

| Cadence | CI Cells | Core Purpose |
|---|---|---|
| **PR (Merge-Blocking Mandatory)** | `K-01` (L GCC 13 A, OSSL 3.5), `K-02` (L Clang 17 A+TSA, OSSL 4.0), `K-03` (L Clang 17 TSan), `K-04` (L Clang 17 R, OSSL 4.1), `K-05` (M Clang A), `K-07` (W MSVC 2022 Debug Heap), `K-10` (core coverage), `K-11` (fuzzing 600s), `K-13` (SEC-01, CNF-05, CHK-10), `K-14` (on header/build changes), `K-20` (TLS off `N`) | Merge-blocking checks across all supported OSes, 3 OpenSSL versions, ASan/UBSan/TSan/TSA, control cross-checks, and zero `asio` |
| **Nightly (7 Consecutive Passes Gate)** | `K-06` (M TSan), `K-08` (W Release OSSL 4.1), `K-09` (W ASan experimental, non-gating), `K-10` (full coverage), `K-11` (batch fuzzing 3600s/6h), `K-13` (SEC-02 mutation, switches `S-1`–`S-19`), `K-14` (full), `K-15` (Docker conformance & interop), `K-16` (performance), `K-17` (FLT-09 Nth-call failure), `K-18` (shared library & ABI), `K-21` (OSSL 3.5->4.0/4.1 ABI), `K-22` (`enable-sslkeylog`) | Costlier mutation, fuzzing, conformance, interoperability, Nth-call fault injection, and shared-library verification |
| **Weekly / Pre-Release** | `K-12` (core MSan), `K-16`/`17` (soak leak `PERF-04`/`06`/`07`, pre-release allocation-failure injection `FLT-12` G-8), `K-19` (runner environment probe: IPv6, interfaces, ephemeral ports) | Long-term regression, uninitialized memory detection, and pre-release gate verification |

### 2.2 Mitigations for Windows Tooling Gaps (`test-plan.md` §4.4)

- Windows lacks TSan (`[R9-C06]`) and LSan (`[R9-C03]`), and ASan (`K-09`) is kept as a non-gating experimental cell.
- Instead, `K-07` verifies memory safety and leak absence using **MSVC Debug CRT heap checks** and a **test allocation counter** (net allocation delta of 0 before/after each scenario, and exact release count of 1 for pending `WSARecv`/`WSASend` `OVERLAPPED` structures and buffers).

---

## 3. Legacy `network_system` Suspected Defect Reproduction & Regression Tests (`X-1`–`X-7`)

Suspected defects discovered by static code inspection during the first cross-verification ([`summary.md`](../../reviews/v1-research/summary.md) §5) are confirmed via reproduction experiments (`X-1`–`X-7`, [`test-plan.md`](../test/test-plan.md) §8) around Phases 5–6 and locked in as permanent regression tests for the new implementation.

| Defect Area | Legacy Suspected Defect (Evidence) | New Implementation Regression Tests |
|---|---|---|
| Authentication & Encryption | Plaintext connections for `wss://` and `secure_ws_*` (`[R2-C81]`, `[R2-C109]`), missing hostname verification and SNI (`[R2-C79]`), inconsistent TLS minimum versions (`[R2-C75]`, `X-1`) | `TST-INT-18`, `TST-INT-20`, `TST-INT-35`, switch `S-15` |
| Memory & Lifetime | Stack variable access after handshake timeout (`[R2-C116]`), WS length integer overflow (`[R2-C114]`), overlapping writes on a single connection (`[R2-C88]`, `[R4-C05]`, `X-5`) | `TST-SIM-25`, `TST-UNIT-16`, `TST-INT-04`, switch `S-13` |
| Resource Limits & DoS | Non-enforced send backpressure, idle cleanup, rate limiter, and connection cap (`[R2-C88]`–`[R2-C91]`), ignored bind address (`[R2-C110]`) | `TST-SIM-03`, `08`, `09`, `TST-SEC-01`, `02`, `04` |

---

## 4. Phase Exit Criteria and Consumer Acceptance Procedure

### 4.1 Development Phase Pass Units (`roadmap.md` §2, `test-plan.md` §11.2)

Every phase exit requires the common baseline (**PR jobs `K-01`–`K-08` green + 7 consecutive nightly passes**) and a clean traceability rebuild (`build_trace.py` with 0 warnings).

1. **Phase 1 (Runtime Core)**: `UNIT-01~03`, all `CON`, all `FLT`, `SIM-01~19, 31, 32`, `INT-01~17, 28`, `LIFE-01~09` (plus `11, 12` if `PV-14` passes), `SEC-03, 04`, `BLD-01, 03, 06~09, 11, 12`, `PERF-01`, `FLT-09`.
2. **Phase 2 (TLS)**: `SIM-20~28, 33`, `INT-18~27, 31, 32`, `SEC-08, 10`, `FUZ-09`, `CNF-03, 04`, `IOP-01, 03`, `BLD-04, 05, 15` (passing across all 3 OpenSSL versions 3.5/4.0/4.1 + `tlsfuzzer`).
3. **Phase 3 (Protocols)**: `UNIT-04~21` (excluding deferred `08`), `24~26`, `SIM-29, 30`, `FUZ-01~08` (72-hour fuzzing), `CNF-01, 02, 05, 06`, `SEC-01, 02, 05~07`, `BLD-10`, Autobahn.
4. **Phase 4 (Compatibility & Public API)**: all `API`, `UNIT-22`, `INT-29, 30, 33`, `LIFE-10`, `SEC-09`, `BLD-02, 13, 14`, `PV-40~52`.
5. **Phase 5 (First Release, `P-5`)**: all release gates `G-1`–`G-11` passed, 5 `common_system` constants integrated, `PERF-02~05, 07`, `API-11`, `IOP-02` passed and `PERF-06` recorded, `REQ-SEC-04` provisional limits finalized.

### 4.2 5-Stage Consumer Migration Acceptance Criteria (Phase 6, `migration.md` §4.3)

Migration proceeds in order: **Wave 0 (`vcpkg-registry`) -> Wave 1 (`database_server`) -> Wave 2 (`messaging_system`) -> Wave 3 (`common_game_server`, parallelizable) -> Wave 4 (`pacs_bridge`) -> Wave 5 (`file_trans_system`) -> Wave 6 (`pacs_system`) -> Wave 7 (`dicom_viewer`)**. Each consumer must pass all 5 stages below before advancing to the next wave.

| Acceptance Stage | Activities | Pass Criteria |
|---|---|---|
| **1. Pre-Check** | Build-failure table against latest baseline commit (`REQ-MIG-15`), row-by-row review of "unobservable" behavior changes (`migration.md` §6.3), consumer-specific assumption PVs | Evidence-backed judgment recorded for every row in §6.3 (0 "unverified" rows); handling decision recorded for pre-gate component paths |
| **2. Build Switch** | Add CMake discovery for the new package; remove `KCENON_WITH_COMMON_SYSTEM` and provider `src/` or build-tree include workarounds | All consumer CI configurations link cleanly; 0 references to provider source or build-tree paths (`REQ-MIG-05`) |
| **3. Source Update & Behavior Verification** | Fix compile errors per the migration guide and address triggered "runtime error" rows | All consumer unit/integration tests pass; at least 1 test or documented rationale for every triggered row |
| **4. Parallel Operation** | Run legacy-module and new-module builds simultaneously in consumer CI and ship a release built on the new module | **7 consecutive nightly passes** (provisional) for both legacy and new builds on the same commit + at least 1 consumer release + no rollback triggers |
| **5. Legacy Dependency Removal** | Remove legacy package discovery, `asio` workaround macros, and `pacs_system` SOUP-006 patch | 0 occurrences of `network_system`/`NetworkSystem`/`kcenon-network-system` in consumer CMake and manifests; commit SHA logged in the deprecation record (`TST-CHK-04`) |

---

## 5. Extended Integration, Security & Migration Testing Techniques (`test-plan.md` §14)

To strengthen coverage of real OS network stacks, adversarial traffic, multi-state-machine deadlocks, and consumer migration safety, the 7 techniques below are introduced by phase (see [`test-plan.md`](../test/test-plan.md) §14 for priorities and adoption rules).

| Technique | Target Phase | Specific Objective and Execution Approach | Representative Tools / Criteria |
|---|---|---|---|
| **Network Impairment & Chaos Testing** | Phases 1, 2, 5 (nightly / pre-release) | Inject packet loss, jitter, reordering, MTU fragmentation, and half-open blackholes into the real kernel TCP stack to prove all 5 deadlines (`write_stall_timeout`, `idle_timeout`, `close_timeout`, etc.) and send/receive backpressure | Linux `tc netem`, `Toxiproxy`, Windows `Clumsy` |
| **Formal Verification & Bounded Model Checking** | Phase 0 (`PV-14`) & Phases 1–3 | Prove deadlock freedom for the [ADR-003](../architecture/adr/adr-003-shutdown-and-cancellation.md) shutdown protocol and [ADR-041](../architecture/adr/adr-041-legacy-runtime-and-execution-env.md) reaper-thread cycles (`I1`–`I4`, `F1`–`F3`), and verify overflow freedom in `L1` length decoders | `TLA+`, `CBMC` |
| **Adversarial DoS Load Testing** | Phase 5 (pre-release / weekly) | Simultaneously launch Slowloris, Slow Read, R.U.D.Y., WebSocket Ping Flood, and massive incomplete TLS handshake attacks while verifying that benign connections preserve p99 latency and throughput (`REQ-RT-21` isolation, `REQ-SEC-04` limit effectiveness) | Attack traffic generator + concurrent benign echo client measurements |
| **Consumer-Driven Contract Testing** | Phases 4–6 (pre-migration) | Complement `TST-API-01` (compile corpus) by locking in actual runtime behavioral expectations of `pacs_system` (DICOM PDU write serialization), `messaging_system` (PIMPL reconnection), and `common_game_server` (WS/UDP) to prevent "unobservable" regressions | Per-consumer contract test harnesses |
| **Shadow Traffic & Soak Testing** | Phase 6 (Parallel Operation Stage 4) | Mirror live workload traffic to both legacy `network_system` and the new module over multiple days to compare response equivalence, long-term memory fragmentation (RSS trend), fd leaks, and p99.9 tail latency drift | Traffic mirroring + long-term metric snapshot diffing |
| **Automated ABI Regression Testing** | Every minor release after first release | Compensate for the symbol-comparison limits of `TST-API-12` (§13.5) by automatically diffing `inline namespace abi` public header struct layouts, vtables, and `-fvisibility=hidden` symbols across releases | `libabigail` (`abidiff`), `abi-compliance-checker` |
| **Timing & Side-Channel Testing** | Conditional (when `J-3`/`J-4` open) | Verify absence of statistical timing leaks whenever secret-comparison paths such as DTLS cookie verification (`J-4`) or QUIC stateless reset tokens (`J-3`) are introduced | `dudect` (constant-time statistical testing) |
