---
doc_id: "NET-GUID-037"
doc_title: "Project Scope"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Project Scope

> Status: Confirmed user-decisions edition (2026-12-07). Incorporates the 10 research documents (`research/`), first cross-review (`reviews/v1-research/`), second cross-review (`reviews/v2-plan/`), and user decisions (§6 D1~D11).
> Assumptions in §4 governed by user decisions (A1, A2, A4) follow the confirmed outcomes in §6.

## 1. Summary of the Original Request

- The legacy `network_system` is built on top of the asio library.
- Without using asio, **build a separate asynchronous network system** that provides concurrency control using the in-house ecosystem (such as `thread_system`) to **replace** the legacy `network_system`.
- To accomplish this, (1) investigate foundational materials, and based on that evidence produce detailed plans covering (2) what is needed, (3) how it should be architected, (4) how it will be tested, and (5) how security will be maintained.
- Conduct a conservative cross-review after assembling the research materials and again after completing the plan.

## 2. Analysis Baseline

| Target | Location | Baseline |
|--------|----------|----------|
| network_system | `scratchpad/refs/network_system` (shallow clone of GitHub `kcenon/network_system`) | `main` @ `784f2260d379879e8e41db7d41b66efb54eb50a2` (2026-10-11) |
| thread_system | `/Users/raphael/Sources/thread_system` (local working copy, treated as read-only) | Pinned at commit `b06b66df` (read via `git show b06b66df:<path>`). This commit sits on fix branches (`fix/773`~`fix/776`) not yet merged into `develop` |
| common_system | `scratchpad/refs/common_system` | `9edf2e5b91461353c296821e33fff1df4a2395e2` (2026-11-09) |
| Downstream consumers | `scratchpad/refs/{pacs_system, messaging_system, file_trans_system, monitoring_system, pacs_bridge, database_system, database_server, logger_system, container_system, dicom_viewer, common_game_server, vcpkg-registry}` | Latest commit on each repository's default branch as of 2026-12-06 |

- Because `network_system`'s `develop` (`cf755691`) was behind `main`, `main` was chosen as the baseline.
- Clones in the scratchpad may be deleted after a session ends; fetching the SHAs above reproduces the exact same contents.
- `thread_system` continued to change under other work during the investigation. The verified facts (2026-12-06, verified via `git merge-base`, `git log`, `git branch -a --contains`) are:
  - The research baseline `b06b66df` is 2 commits ahead of `develop` (`8cbb9460`): `3e8c89d8` (`safe_hazard_pointer` protect/scan ordering) and `b06b66df` (ABA prevention in node-pool pop).
  - Those two commits modify 4 files: `core/safe_hazard_pointer.h`, `lockfree/lockfree_job_queue.h`, `src/lockfree/lockfree_job_queue.cpp`, and `lockfree_job_queue_test.cpp`.
  - The working copy's checked-out branch shifted from `fix/774-…` at the start of research, to `fix/775-…` (HEAD `1d8afe04`, 3 uncommitted files) during R3, and to `docs/777-…` (HEAD `8cbb9460`) after research concluded. Because the research documents read from the pinned commit rather than the working tree, they were unaffected.
  - Accordingly, claims in R3 regarding the internals of the lock-free queue and hazard pointer reflect a pre-merge state. The plan does not rely on those internals and includes a step to re-verify the `thread_system` baseline before implementation begins.

## 3. Research Questions and Where Answers Live

| Question | Research Document | First Review |
|----------|-------------------|--------------|
| What does asio currently do, and what must be built directly if it is removed? | `r01-existing-asio-coupling.md` | `v1-r01.md` |
| What is the current state of the public API, tests, and security? | `r02-existing-api-tests-security.md` | `v1-r02.md` |
| What do `thread_system` and `common_system` already provide, and what is missing? | `r03-thread-system-common-system.md` | `v1-r03-r04.md` |
| Which APIs do downstream repositories depend on, and what breaks on replacement? | `r04-downstream-consumers.md` | `v1-r03-r04.md` |
| What are the semantics and pitfalls of OS asynchronous I/O mechanisms (epoll, kqueue, IOCP, io_uring)? | `r05-os-io-apis.md` | `v1-r05.md` |
| What architectures did prior non-asio implementations choose, and what defects did they encounter? | `r06-prior-art.md` | `v1-r06.md` |
| What is needed to integrate OpenSSL non-blockingly without asio's TLS wrapper? | `r07-tls-integration.md` | `v1-r07.md` |
| What are the known attacks and defense requirements for each supported protocol? | `r08-protocol-attack-surface.md` | `v1-r08.md` |
| What testing techniques and tools validate an asynchronous network runtime? | `r09-testing-methods.md` | `v1-r09.md` |
| What secure development processes and supply-chain requirements apply? | `r10-secure-development.md` | `v1-r10.md` |

The consolidated review summary is in `reviews/v1-research/summary.md`.

## 4. Assumptions and Research Findings

| No. | Assumption | Research Finding | Status |
|-----|------------|------------------|--------|
| A1 | The new module is built in a separate repository (or separate directory) and replaces the legacy module once ready | Derived from "build separately … to replace" in the original request; repository layout cannot be determined by research alone | Confirmed (§6 D1: new repository) |
| A2 | Target platforms match the legacy system: Linux, macOS, Windows | Legacy CI builds ubuntu-24.04 (gcc, clang), macos-15, and windows-2022, but does not run tests on Windows `[R2-C67]`. Thus Windows was only verified as "builds" | Confirmed (§6 D4: Windows tier-1 support, D8: Windows 10/11+) |
| A3 | C++20 and ecosystem-wide compiler floors (GCC 13+, Clang 17+, MSVC 2022+) | `thread_system` requires C++20 with minimum GCC 13.0, Clang 17.0, AppleClang 12.0, MSVC 19.30 `[R3-C76]`; `network_system` also requires C++20 `[R2-C105]` | Supported |
| A4 | OpenSSL 3.x is retained for TLS; only asio (and the `asio::ssl` wrapper) is removed | OpenSSL 3.0 is EOL; 3.5 is LTS (until 2030-04-08), and 4.0 and 4.1 have been released `[R7-C83]`. "3.x" must be narrowed to actively supported versions | Confirmed (§6 D3: OpenSSL 3.5 LTS or newer) |
| A5 | Error handling follows `common::Result<T>` | Both `common_system` and `thread_system` use this convention (R3 §2) | Supported |

## 5. Scope Additions Discovered After Research

These are findings from research and review that altered the project scope. Details and evidence live in the requirements documents (`plan/requirements/`).

1. **"Replacement" is not behavior-for-behavior cloning.** The legacy implementation contains non-functional security controls and limits (R2 §2). Implementing them properly in the new module counts as "new work", not "compatibility maintenance" (`meta/plan-conventions.md` §6).
2. **The supported protocol list is grounded in actual implementation and consumer usage, not legacy documentation.** Some items labeled `production` in legacy docs are stubs that do not receive traffic (the in-house gRPC server, `[R2-C40]`, `[R2-C42]`).
3. **Compatibility is defined by public interface contracts and actual downstream consumer usage.** Depth of coupling varies by consumer (interface-only, concrete classes, or direct asio types; R4 §2).
4. **Suspected defects found in legacy `network_system` during research** are not in scope for fixing under this project. They are cataloged separately for disclosure (`reviews/v1-research/summary.md`) and used as regression-test candidates for the new implementation. They were identified by static reasoning and were not reproduced at runtime.
5. **Building a new product in C and C++ is itself a risk item** (CISA guidance, R10). It is logged in the risk register with mitigations built into the plan.

## 6. User Decisions (Confirmed 2026-12-07)

All items D1~D11 below were **confirmed via user Q&A on 2026-12-07**. Among them, **D5 (provide concrete-class compatibility adapters), D8 (raise floor to Windows 10/11+), and D9 (precede with `thread_system` upstream-extension design investigation)** diverged from the initial recommendations; all remaining items were confirmed as recommended.

| No. | Decision | Confirmed Outcome (2026-12-07) | Notes / Impacted Documents |
|-----|----------|--------------------------------|----------------------------|
| D1 | Repository layout | **Confirmed (recommended)**: Independent new repository; legacy repository remains untouched until migration completes | `plan/execution/migration.md` |
| D2 | Protocol scope and ordering | **Confirmed (recommended)**: Include protocols actively used by consumers (TCP/UDP/TLS/HTTP/1.1 client/WebSocket) in the initial release. HTTP/1.1 server & compression (J-1), HTTP/2 & gRPC (J-2), QUIC (J-3), and DTLS (J-4) are decided at later decision points among "in-house implementation, external library, or exclude" | `plan/requirements/`, `plan/execution/roadmap.md` |
| D3 | Minimum OpenSSL version | **Confirmed (recommended)**: OpenSSL 3.5 LTS or newer; differences with 4.x are absorbed at build time | `plan/architecture/adr/adr-021-*.md`, `plan/security/` |
| D4 | Windows support tier | **Confirmed (recommended)**: Tier-1 support (build + full test suite in CI). Because legacy CI only built on Windows, this is new work | `plan/test/`, `plan/execution/wbs.md` |
| D5 | Compatibility level | **Confirmed (changed from recommendation)**: In addition to source compatibility at the public interface (`i_*`) level, **provide compatibility adapters for legacy concrete classes** (`messaging_server`, `messaging_client`, `secure_messaging_client`, `http_client`, `messaging_udp_client`, etc.). Constructors exposing asio types directly and removed items are handled via the migration guide | `plan/architecture/api-compatibility.md`, `adr-040`, `plan/execution/migration.md`, `wbs.md` Phase 4 |
| D6 | Regulatory status | **Confirmed (recommended)**: Support `pacs_system`'s SOUP change procedure, mandating a known-defects list and verification evidence (`REQ-MIG-08`, `REQ-MIG-16`). Maintainer status assumes "non-manufacturer" (U-11) | `plan/security/security-plan.md` |
| D7 | Design scale | **Confirmed (recommended)**: Design provisionally for 10,000 concurrent connections and 3 timers per connection (`ASM-11`), finalizing from `PV-01` measurements | `plan/requirements/runtime.md`, `plan/architecture/adr/` |
| D8 | Minimum platform versions | **Confirmed (changed from recommendation)**: Raise Windows floor to **Windows 10/11 or newer**. Linux and macOS retain the latest CI baselines in `ASM-05`~`ASM-08` | `plan/requirements/runtime.md`, `plan/test/` |
| D9 | Scope of `thread_system` usage | **Confirmed (changed from recommendation — Option B upstream extension)**: Conduct a **new design investigation to extend `thread_system` itself with I/O multiplexing, timers, and a serial executor** (`ADR-009` option (f)). Run the upstream-extension design study (upstream structure, feasibility, impact on existing users) as a Phase 0 gate before finalizing the boundary; if upstream extension is infeasible or rejected, fall back to the thin-usage option (`thread_base` + `thread_pool`) | `plan/architecture/adr/adr-009-*.md`, `adr-002`, `adr-003`, `plan/execution/roadmap.md`, `wbs.md` |
| D10 | Compatibility layer security defaults | **Confirmed (recommended, includes U-13 & U-7)**: The compatibility facade retains plaintext default and bind-all-interfaces (`AR-02`, `AR-04` accepted). New APIs require `transport_security` and bind address as mandatory parameters. Paths where `use_ssl=true` silently proceeds in plaintext are removed (`SC-37`). The compatibility layer logs the actual bound address (`SC-51`) and emits a warning log + counter when certificate verification is disabled (`SC-74`) | `plan/architecture/adr/adr-022`, `adr-023`, `plan/architecture/api-compatibility.md`, `plan/security/security-plan.md`, `threat-model.md` |
| D11 | Legacy construction path & releasing last handle inside callback | **Confirmed (recommended, includes U-12)**: Legacy calls continue to compile and run. Each component gets a dedicated execution environment (1~3 threads) and a reaper thread; releasing the last handle inside its own callback (F1) or a reaper cycle (F3) terminates the process after emitting a diagnostic (`AR-10` accepted). The reaper is retained if `PV-14` passes; any consumer for which `PV-41` finds a counterexample breaks the cycle or migrates to the runtime form before transition | `plan/architecture/adr/adr-041`, `adr-003`, `adr-009`, `plan/architecture/api-compatibility.md`, `threat-model.md` |

## 7. Out of Scope for This Document Set

- Actual implementation code for the new module
- Actual modifications to downstream repositories (each consumer repository maintainer performs the migration; Open Question 3 confirmed)
- Fixing defects in legacy `network_system` (however, the policy for behavior-preserving memory-safety fixes during transition follows the confirmed rule in `migration.md` §10.3 (d))
- Absolute performance target numbers. However, **zero performance regression relative to legacy `network_system` across throughput, latency (p99), and memory (equal or better, 0% regression tolerance)** is confirmed by the user (`WBS-5.23`, `migration.md` §4.1 Condition 9) and verified via baseline measurements
