---
doc_id: "NET-QUAL-003"
doc_title: "Requirements: Testability, Build & Distribution, and Logging & Telemetry"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "QUAL"
---

# Requirements: Testability, Build & Distribution, and Logging & Telemetry

> Domains: `TST` (Testability), `BLD` (Build & Distribution), `OBS` (Logging & Telemetry). Assumption IDs: `ASM-60`–`ASM-79`.
> Date: 2026-12-06. Conventions: `meta/plan-conventions.md`.

## 0. Scope and Reference Documents

### 0.1 Scope

- This document specifies what the product (the new network module) and its build, CI, and distribution pipelines must provide.
- What to test and in what order (test items `TST-<layer>-nn`) is defined by `plan/test/`. Threats and security controls are defined by `plan/security/`. This document specifies the seams and build mechanisms that must be built into the product so that those two plans can rely on them.
- Injection points for the clock and socket layer interface with `runtime.md` (`RT`, `IO`, `TMR`). This document states only the requirements from a testability perspective; touchpoints are documented in Section 5.3.
- Performance does not define numeric targets (`plan/charter/scope.md`, Section 7). Only measurability requirements are specified here.

### 0.2 Reference Documents

- `meta/plan-conventions.md`, `plan/charter/scope.md`
- `research/r09-testing-methods.md`, `r10-secure-development.md`, `r02-existing-api-tests-security.md` (Section 2.4 Tests, Section 2.5 CI, Section 2.8 Dependencies & Build Options, and observability-related Sections 2.1.5 and 2.3)
- Partially consulted for cross-referencing evidence: `r03-thread-system-common-system.md` (`R3-C61`, `R3-C89`, `R3-C91`), `r04-downstream-consumers.md` (`R4-C83`–`R4-C89`, `R4-C104`), `r07-tls-integration.md` (`R7-C83`)
- Verification records: `reviews/v1-research/v1-r09.md`, `v1-r10.md`, `v1-r02.md` (including Section 6.3), `r09-corrections.md`, `r10-corrections.md`, `r02-corrections.md`, `v1-r03-r04.md` (cross-check scope table)

### 0.3 Omitted or Conditionally Used Claims

| Claim | Handling | Reason |
|-------|----------|--------|
| Section 3 (Implications) of each research document | Not cited | Convention 1.2; read only as guidance |
| "roughly 1 trillion CPU-hours" in `R9-C25`, "several days' worth" in `R9-C26` | Not used | `[Secondary]` self-reported numbers; numeric figures are not needed for requirements |
| `R9-C27` (Antithesis) | Used only to describe an option among decision candidates | `[Secondary]` vendor documentation; not used as sole evidence |
| `R9-C28` (DST implementation conditions) | Marked `[Secondary]` and used alongside `[Verified]` claims (`R9-C25`, `R9-C26`, `R9-C30`) | `[Secondary]`. Also, the condition "must be designed from the ground up" applies to the FoundationDB-style approach and targets "systems already in production". The condition is kept intact (`v1-r09.md`, Major 1) |
| `R9-C34` (Relacy) | Referenced by candidate name only | Feature details unverified |
| `R9-C73` (Mull) | Not used | Supported platforms and cost are unverified |
| Current IPv6 status in `R9-C82`, runner configuration in `R9-C83` | Promoted to assumptions (`ASM-62`, `ASM-63`) | Graded as "current status unverified" |
| `R10-C23` | Not used | Primary PDF was not opened |
| `R10-C24`(a), `R10-C25` | Not used | `[Secondary]`. C++26 hardening adoption is not included in the mitigation list; only `R10-C24`(b)(c) (P3471R4 paper, libc++ documentation) are used |
| `R10-C55` (SOUP commentary) | Not used | `[Secondary]`. Version identification requirements are grounded in `R4-C104` and engineering judgment |
| `R2-C24`, `C96`, `C98`, `C101`, `C102`, `C106` | Cited, but never as sole evidence | `v1-r02.md` Section 1: only a sample of cited lines was cross-checked. No Mandatory requirement relies solely on these claims |
| `R3-C90` (`IMonitor`) | Not used | Claim was not cross-checked in `v1-r03-r04.md`. The metrics output interface is deferred to Section 4, Decision Candidate 11 |
| gRPC server statement in `R2-C40` (pre-reverification edition) | Not used | Corrected in `v1-r02.md` Section 6.2. This document uses only the corrected `R2-C40` |

---

## 1. Gaps

"Existing State" describes the state of `network_system@784f226` and its CI. For external tooling gaps, "Existing State" records the facts relevant to this project.

### 1.1 Testability (`TST`)

| Gap | Description | Evidence | Existing State |
|-----|-------------|----------|----------------|
| `GAP-TST-01` | Tests rely on real loopback sockets and real wall-clock time. No socket or clock replacement seams are documented in the research | `R2-C56`, `R2-C57`, `R2-C64`(c)(e) | Even "hermetic" peers open real asio sockets. Time-sensitive failures (intermittent macOS timeouts, SETTINGS timing in coverage builds) are handled by skipping tests. There is no claim confirming via search that clock/socket injection seams are absent |
| `GAP-TST-02` | Global singletons and intentional memory leaks exist | `R2-C26`, `R2-C30`, `R2-C53`, `R2-C62` | Metrics use static functions (`metric_reporter::report_*`). Five singletons—including the thread pool and `io_context_thread_manager`—are intentionally leaked to avoid static destruction order issues and suppressed in LSan |
| `GAP-TST-03` | Test injection relies on `friend` injection and a `PUBLIC` compile definition; tests cannot reach private asynchronous paths | `R2-C56`, `R2-C108`, `R2-C102` (sample-checked) | `NETWORK_ENABLE_TEST_INJECTION` is attached as a `PUBLIC` definition when `BUILD_TESTS` is enabled. Documentation notes that 4,383 lines of hermetic tests increased coverage by only +0.05/+0.07 pp |
| `GAP-TST-04` | Several parsers handling untrusted input lack fuzz targets | `R2-C60`, `R2-C72`, `R2-C114` | Five fuzz targets exist: HTTP/2 frames, HPACK, QUIC frames and varint, and gRPC frames. HTTP/1.1 parsers, WebSocket frames, QUIC packets and transport parameters, and TLS/DTLS boundaries have no fuzz targets. The fuzzing workflow path filter points to parsers that have no fuzz targets. The unfuzzed WebSocket parser has a suspected length-overflow defect |
| `GAP-TST-05` | Test port allocation is racy or hardcoded, and servers do not return their actual bound address | `R2-C58`, `R2-C110` | Port allocation uses three inconsistent methods (kernel-assigned, probe-then-close, and hardcoded `10000` with a static counter). The listener adapter's `local_endpoint()` returns the requested value verbatim |
| `GAP-TST-06` | Tests are excluded from sanitizer runs and project code is suppressed | `R2-C62`, `R2-C64`, `R2-C65` | There are 22 `GTEST_SKIP` sites under sanitizers. The `no_sanitizer` label excludes WebSocket and QUIC E2E tests from sanitizer runs. LSan suppressions target project-owned code |
| `GAP-TST-07` | No CI workflow runs protocol conformance tools | `R2-C66`, `R2-C74` | Among 26 workflows, `conformance.yml` is an ecosystem cross-linter. No workflow in the list runs protocol conformance tools such as h2spec or Autobahn (judgment: derived by comparing workflow names against `R2-C74`) |
| `GAP-TST-08` | No conformance tool for testing HTTP/2 client implementations was found within the research scope | `R9-C45` | The existing implementation includes an HTTP/2 client (`R2-C40`). h2spec tests servers only |
| `GAP-TST-09` | No performance baseline exists, and some benchmarks measure mock objects | `R2-C57`, `R2-C61`, `R2-C100` | Historical numbers lack measurement dates, commands, commits, and raw artifacts. No baseline exists for real network throughput, latency, or memory. `connection_bench` and `session_bench` use mock objects and `sleep_for` |
| `GAP-TST-10` | Coverage measurement excludes much of the implementation, and target values differ across documents | `R2-C69` | `codecov.yml` excludes `src/internal/**/*`, which contains the HTTP parser, WebSocket, QUIC socket, and DTLS. Documents simultaneously state 40%, 80%, and "~80% achieved" |

### 1.2 Build & Distribution (`BLD`)

| Gap | Description | Evidence | Existing State |
|-----|-------------|----------|----------------|
| `GAP-BLD-01` | Tests are not executed on Windows | `R2-C67`, `R4-C89` | CI only builds on `windows-2022`. The vcpkg registry excludes this port from the Windows matrix ("upstream library linker errors") |
| `GAP-BLD-02` | Windows lacks runtime sanitizers for data races and memory leaks | `R9-C02`, `R9-C03`, `R9-C06` | Windows is not on the supported platform list for TSan or LSan. The Windows ASan port is "not as well supported". Existing CI does not run sanitizers on Windows (`R2-C67`, `R2-C68`) |
| `GAP-BLD-03` | Quality gates do not block merges on failure | `R2-C67`, `R2-C68`, `R2-C69`, `R2-C70` | The vcpkg build step, all sanitizer jobs, and clang-tidy/cppcheck/cpplint use `continue-on-error: true`. Sanitizer runs use `halt_on_error=0`. Coverage upload uses `fail_ci_if_error: false` |
| `GAP-BLD-04` | Some tests and checks never actually run | `R2-C64`(f), `R2-C73`, `R2-C74` | The performance regression check looks for a different executable name than the built target, so no comparison runs (static inference). The integration test workflow selects only 4 test groups. There are 85 `GTEST_SKIP` sites and 4 `DISABLED_` lines |
| `GAP-BLD-05` | Build proceeds even when core dependencies (`common_system`, `thread_system`) are missing | `R2-C106` (sample-checked), `R2-C13` | Emits only a warning and continues. When `common_system` is disabled, `Result<T>` falls back to an internal implementation |
| `GAP-BLD-06` | Minimum OpenSSL version is end-of-life | `R2-C104`, `R7-C83` | `find_package(OpenSSL 3.0.0 REQUIRED)`. OpenSSL 3.0 is no longer on the supported list |
| `GAP-BLD-07` | Install rules alone do not produce a self-contained set of public headers | `R4-C87`, `R4-C89` | The vcpkg port manually copies `src/internal/` headers omitted by CMake install rules. Registry e2e checks do not `#include` the headers |
| `GAP-BLD-08` | Version identifiers diverge across artifacts | `R2-C96` (sample-checked), `R4-C83` | Documentation notes that at tag `v0.1.1`, the CMake version was `0.1.1` while the vcpkg manifest was `0.1.0` |
| `GAP-BLD-09` | Support policy states only "Latest" | `R2-C95` | `SECURITY.md` lists supported versions only as "Latest", with no support duration or EOL dates |

### 1.3 Logging & Telemetry (`OBS`)

| Gap | Description | Evidence | Existing State |
|-----|-------------|----------|----------------|
| `GAP-OBS-01` | Only a subset of components emit metrics | `R2-C26` | All 11 `metric_reporter::report_*` call sites are in the TCP server, QUIC server, and sessions; none exist in clients, WebSocket, or HTTP |
| `GAP-OBS-02` | Configured but unimplemented trace exporters silently fall back to console output | `R2-C27` | `otlp_grpc`, `jaeger`, and `zipkin` print "not implemented" and substitute console output |
| `GAP-OBS-03` | Log calls were removed to avoid lifetime defects, and logger integration is off by default | `R2-C53`, `R2-C29`, `R2-C107` | Log calls were removed from some paths "to prevent heap corruption during static destruction". `enable_logger=false` and `KCENON_WITH_LOGGER_SYSTEM OFF` are the defaults |
| `GAP-OBS-04` | Some observability components and protective controls are defined but never wired up | `R2-C50`, `R2-C88`, `R2-C90`, `R2-C91` | `health_monitor` references only itself. Send backpressure, rate limiter, and idle session cleanup are never called. There are no operational metrics indicating whether these controls are active (judgment: no counters for control activations are recorded in the research) |

---

## 2. Requirements

Formatting follows Section 3 of the conventions. Capabilities absent from the existing implementation are marked "New work".

### 2.1 Test Seams (`TST`)

#### REQ-TST-01 Clock Source Injection

- Requirement: All time decisions in the library (timer expiration, connect/handshake/idle timeouts, retry delays) must go through a single per-instance injectable clock source.
- Evidence: TigerBeetle VOPR stubs out the clock `[R9-C26]`. FoundationDB Flow supports both production execution and deterministic simulation on a single runtime `[R9-C25]`. The definition of DST includes making the clock deterministic `[R9-C28]` (`[Secondary]`). Existing tests handle time-sensitive failures by skipping them `[R2-C64]`.
- Judgment: This requirement's level is decided independently of DST adoption (Section 4, Decision 1). Clock injection is needed to deterministically test timeout controls (requirements from `TMR` and `SEC`) without waiting in real wall-clock time. DST's "design from the ground up" condition applies only when choosing the FoundationDB-style approach `[R9-C28]`.
- Level: Mandatory (without this, timeout-related mandatory requirements cannot be tested deterministically)
- Verification:
  - Inspection: Zero direct calls to `std::chrono::steady_clock::now`, `system_clock::now`, `high_resolution_clock::now`, or OS time APIs outside the clock source implementation file(s) (`grep`). Any single match fails.
  - Test: With a fake clock injected and an idle timeout configured on a connection, advancing the fake clock to just before the timeout keeps the connection open, and advancing it to just past the timeout closes it. Actual wall-clock elapsed time during the test is shorter than the timeout value.
- Related: `GAP-TST-01`, Section 4 Decisions 1–2, `runtime.md` (`TMR`)
- New work

#### REQ-TST-02 Replaceable Socket Layer

- Requirement: All OS socket calls must go through a single socket layer within the library, and this layer must be replaceable with an in-memory implementation that uses no OS sockets.
- Evidence: `turmoil-net` provides a drop-in simulated socket stack replacing `tokio::net` `[R9-C29]`. `madsim` states that all I/O interfaces must be mocked during simulation `[R9-C30]`. Without this seam, fault injection falls back to external tools or syscall-level injection: `netem` is Linux `tc` `[R9-C37]`, `fail-nth` is a Linux kernel feature `[R9-C41]`, and Toxiproxy is a TCP proxy limited to stream-level faults `[R9-C39]`. Existing tests rely on real loopback sockets `[R2-C57]`.
- Judgment: Handling partial reads/writes, peer resets, and `EAGAIN` errors will be mandatory `IO` behavior. Based on the research, an in-process seam is the only way to reproduce these identically across all three target OSes.
- Level: Mandatory
- Verification:
  - Inspection: Zero calls to OS socket syscalls (`socket`, `connect`, `accept`, `send`, `recv`, `WSASend`, `WSARecv`, etc.) outside the socket layer implementation file(s).
  - Test: Run one TCP-based protocol test suite (e.g., HTTP/1.1 request/response) linked against the in-memory implementation. Verify via link map or symbol table that no OS socket implementation object is linked into the test executable; fail if present.
  - Test: Inject partial writes (accepting only part of the requested bytes) and peer resets via the in-memory implementation, and verify that upper layers react with the defined error or retry behavior.
- Related: `GAP-TST-01`, Section 4 Decision 3, `runtime.md` (`IO`)
- New work

#### REQ-TST-03 Seed Injection for Non-Cryptographic PRNG

- Requirement: Non-cryptographic random numbers used by the library (retry jitter, backoff, randomized ordering) must come from a seedable source.
- Evidence: libFuzzer notes that input-independent randomness makes fuzzing ineffective and gives `srand(0)` under `FUZZING_BUILD_MODE_UNSAFE_FOR_PRODUCTION` as an example `[R9-C13]`. VOPR and turmoil determine and reproduce fault injection via seeds `[R9-C26]`, `[R9-C29]`. curl fixes seeds to reproduce randomized ordering `[R9-C76]`.
- Out of Scope: Cryptographic randomness (TLS, WebSocket masking keys, QUIC connection IDs, etc.) is excluded from this requirement; its source and strength are specified in `tls-protocol-security.md`.
- Level: Recommended
- Verification: Test: Generating a sequence of retry delays twice with the same seed produces identical values; a different seed produces different values. Inspection: Zero calls to `std::random_device` or `rand` outside the non-cryptographic RNG source (cryptographic RNG source files are explicitly allowlisted).
- Related: Section 4 Decision 1
- New work

#### REQ-TST-04 Caller-Thread Step-Driven Event Loop

- Requirement: The event loop must provide a mode driven step-by-step from the calling thread (an entry point that processes only pending completions and expired timers, then returns).
- Evidence: FoundationDB deterministically simulates an entire cluster inside a single-threaded process `[R9-C25]` (one case study). libFuzzer instructs joining threads before returning from the target function and notes that persistent threads undermine result reliability `[R9-C13]`. Many existing defect records involve lifetime and shutdown ordering issues `[R2-C101]` (sample-checked), including post-timeout cleanup defects `[R2-C116]`.
- Judgment: To deterministically verify expiration handling after advancing the fake clock in `REQ-TST-01`, tests must be able to drive the loop directly. This mode does not preclude multi-threaded execution (using the `thread_system` pool); the threading model itself is defined in `runtime.md`.
- Level: Mandatory (testing of `REQ-TST-01` relies on this mode)
- Verification: Test: While running connection establishment, send/receive, and shutdown on an instance created in this mode, the number of threads created by the library is 0 (comparing process thread count before and after). Running twice with identical inputs and seed produces identical event-order logs.
- Related: `GAP-TST-01`, Section 4 Decision 1, `runtime.md` (`RT`)
- New work

#### REQ-TST-05 Single Point for Synchronization Primitives

- Requirement: Mutexes, condition variables, and lock guards in library code must go through a single internal wrapper header annotated with Clang Thread Safety Analysis (TSA) attributes.
- Evidence: Documentation states that TSA is a compile-time analysis with zero runtime cost and is mature enough for industrial deployment `[R9-C59]`. Lock ordering is expressed with `ACQUIRED_BEFORE/AFTER` `[R9-C59]`. Functions lacking annotations emit no warnings (allowing false negatives), and `std::function` and member function pointers are not supported `[R9-C60]`. tokio centralizes synchronization primitives in a single module to swap in a schedule explorer (`loom`) `[R9-C33]`.
- Judgment: Centralizing annotations in one wrapper enables automated checks to prevent false negatives caused by missing attributes. TSA is Clang-only and has no effect in GCC or MSVC builds `[R9-C59]`.
- Level: Recommended
- Verification:
  - Inspection: Zero uses of `std::mutex`, `std::shared_mutex`, `std::lock_guard`, `std::unique_lock`, or `std::condition_variable` outside the wrapper header.
  - Test: Build passes under Clang with `-Wthread-safety -Werror=thread-safety`. A negative test file accessing a guarded member without holding the lock fails to compile with the same flags (if it compiles, annotations are deemed missing/ineffective).
- Related: Section 4 Decision 4
- New work

#### REQ-TST-06 Pure Entry Points for Parsers and State Machines

- Requirement: Every parser and protocol state machine that processes remote input must expose a pure entry point driven by byte sequences without I/O, threads, or global state, and each entry point must have a libFuzzer fuzz target.
- Target: Receive paths of all in-scope protocols. Based on existing scope: HTTP/1.1 request/response parsers, WebSocket frames and handshake, HTTP/2 frames and HPACK, QUIC packets/frames/transport parameters, gRPC frames, and any location where the library directly frames TLS/DTLS records. Client-side receive paths (parsing server responses) are included.
- Evidence: libFuzzer targets must accept a byte array, be deterministic, and have no global state or persistent threads `[R9-C12]`, `[R9-C13]`. nghttp2 keeps fuzz targets along with h2spec and client-recorded corpora in its repository `[R9-C24]`. Existing fuzz targets omit HTTP/1.1, WebSocket, QUIC packets, and TLS/DTLS `[R2-C60]`, and the unfuzzed WebSocket parser has a suspected length-overflow defect `[R2-C114]`. The 5 existing targets are pure targets with no asio references `[R2-C60]`.
- Level: Mandatory (mitigates parser defects, a known attack class against remote inputs; covers malformed inputs not addressed by `REQ-TST-11`)
- Verification:
  - Inspection: The parser/state-machine inventory (maintained in the design document) matches the fuzz target list 1:1; any missing entry fails.
  - Test: Fuzz target executables do not link the OS socket layer implementation or thread-creation code (symbol inspection). Each target runs over its seed corpus under ASan+UBSan with zero crashes.
  - Test (regression): Feeding the WebSocket length value from `R2-C114` (`payload_len >= 2^64 - 14`) returns an error with no undefined behavior reported.
- Related: `GAP-TST-04`, `REQ-BLD-17`
- Partially reuses existing assets (5 fuzz targets); remainder is new work

#### REQ-TST-07 No Mutable Global State and No Lingering Threads

- Requirement: The library must contain no mutable global state (singletons, static registries, static metric stores), and all threads created by the library must be joined when their owning object shuts down.
- Evidence: libFuzzer FAQ: "The target library should not have significant global state that is not reset between the runs." Persistent threads make results unreliable `[R9-C13]`. The existing implementation leaks 5 singletons to avoid static destruction issues and hides them with LSan suppressions `[R2-C30]`, `[R2-C53]`, `[R2-C62]`. Metrics are static functions `[R2-C26]`.
- Level: Mandatory (fuzzing result reliability in `REQ-TST-06` depends on this requirement)
- Verification:
  - Test: With zero LSan suppression entries targeting project code, Linux ASan (leak detection enabled by default) and macOS `ASAN_OPTIONS=detect_leaks=1` runs complete with zero leak reports `[R9-C01]`.
  - Test: Create two instances with different configurations in the same process and shut down one; the remaining instance's behavior and metrics are unaffected.
  - Test: Stop and release the runtime from an external thread, then destroy the execution environment (the object owning the threads, `runtime-architecture.md` Section 3.1.1). Upon return from destruction, the execution environment's internal thread count is 0, and the process thread count equals the baseline measured after warm-up (`ADR-011`, Item 7).
  - Test (self-cleanup path): Release the final references to a component and runtime from inside a runtime callback, then destroy the execution environment from an external thread. Upon return from destruction, the execution environment's internal thread count must be 0 and the process thread count must equal the post-warm-up baseline (`ADR-011`, Item 7). Zero reports under ASan and TSan during shutdown. If any thread created by the library or execution environment remains or is detached, the test fails.
  - The method for querying process thread count in both tests requires pre-verification (`PV-15`).
  - Inspection (global state): Extract all symbols in the library's namespace placed in writable data sections (initialized data, BSS) from the symbol table of the Release library artifact. Zero entries outside an explicit allowlist (each entry with a documented justification) passes. Control: Two demonstration changes—one adding a mutable namespace-scope static variable and one adding a function-local static variable—must each cause the check to fail (otherwise the check is deemed blind to that form). Judgment: The requirement clause "no mutable global state" cannot be verified by the runtime tests alone (Second Verification `V2-C-16`). The symbol-table inspection tool and section-classification method have no supporting claims in the research and require verification.
- Related: `GAP-TST-02`, `REQ-OBS-01`, `ADR-003`, `ADR-011` (Item 7), `PV-15`, `REQ-RT-22`, `REQ-RT-24`, `REQ-RT-26`, Section 5.3 (`thread_system` `thread_context` global registry default)
- New work (existing design intentionally leaks)

#### REQ-TST-08 Nth-Call Fault Injection

- Requirement: Test builds must provide a mechanism to fail the Nth call to external resources (socket layer, TLS backend calls, task submission, memory allocation).
- Evidence: SQLite uses replaceable `malloc` and VFS to fail starting from the Nth allocation/I/O, iterating N by 1 `[R9-C42]`. curl torture tests count allocations and rerun failing each one in turn `[R9-C43]`. libfiu marks failure points in source code `[R9-C40]`. The existing `frame_injector` only injects byte mutations (drop, truncate, malform, slow_write) `[R2-C56]`.
- Level: Recommended
- Verification: Test: Count the number of external calls K for one baseline scenario (connect, send/receive, close), then run with fault injection on each N = 1..K. For every N, the result is either success or an error `Result`, with zero ASan reports and zero leaks.
- Related: `REQ-TST-02`, `REQ-TST-09`
- New work

#### REQ-TST-09 Isolation of Test-Only Hooks

- Requirement: Test-only hooks (fault injection, internal state access, OS RNG call overrides) must exist only in test builds, and their symbols and definitions must be absent from default builds, Release builds, and installed packages.
- Evidence: curl's test DNS server is linked only in debug builds `[R9-C75]`. The existing implementation attaches the test injection macro as a `PUBLIC` definition `[R2-C108]`, and `BUILD_TESTS` defaults to `ON` `[R2-C107]`. Second Verification Ruling J3 (`reviews/v2-plan/rulings.md`) specifies link-time substitution of a test-only translation unit for OS RNG fault injection, verified by artifact symbol inspection confirming its absence from production and installed artifacts.
- Judgment: `PUBLIC` definitions propagate to every downstream target linking the library. If test hooks leak into consumer builds, they expose state-mutation paths outside the public API. If an RNG override remains in production builds, WebSocket masking keys and ticket keys become predictable (`V2-D-07`).
- Level: Mandatory (Rationale: falls under "security controls confirmed non-functional in the existing implementation" (`R2-C108`) and "defense against known attacks" (predictable keys) in Section 3 of the conventions. This requirement guarantees that the Ruling J3 seam is absent from production artifacts. Originally Recommended; see Revision History.)
- Verification:
  - Inspection: CMake config files (`INTERFACE_COMPILE_DEFINITIONS`, `INTERFACE_LINK_LIBRARIES`) of packages installed from default and Release configurations contain no test macros or test-only targets.
  - Inspection: Symbol tables of production build artifacts and installed library files contain 0 symbols defined by test-only translation units (RNG overrides, fault-injection counters and entry points).
  - Control: Running the same inspection against test build artifacts must detect those symbols; if not detected, the inspection itself fails (confirms the check actually locates the symbols).
- Related: `GAP-TST-03`, `REQ-TST-08`, `ADR-011`, Ruling J3, `SC-49`, `SC-63`, `TST-FLT-13`, `TST-BLD-16` (same family of artifact symbol inspections). Threat registration for this path is handed off to the security plan (Section 5.2).
- New work

#### REQ-TST-10 Port-0 Binding and Actual Bound Address Query

- Requirement: Server and listener APIs must accept port `0` binding and provide a query returning the actual bound address and port after binding.
- Evidence: Calling `listen` on an unbound socket automatically binds to an arbitrary free port `[R9-C84]`. curl uses random ports and port variables to enable parallel runs and avoid collisions with other services `[R9-C75]`. Existing tests use probe-then-close and hardcoded ports `[R2-C58]`, and the listener's `local_endpoint()` returns the requested value verbatim `[R2-C110]`.
- Judgment: If the query returns the requested value, tests cannot connect to a server bound on port `0`. Both `REQ-TST-11` harnesses and parallel tests rely on this requirement. Reflecting the bind address (host) itself is delegated to `IO` and `SEC` requirements (Section 5.3).
- Level: Mandatory
- Verification: Test: The queried port of a server bound to port `0` is non-zero and matches the OS-reported value (`getsockname`). Starting 32 servers simultaneously on port `0` in the same process succeeds for all 32. `32` is a provisional value; confirmation method: read per-runner ephemeral port ranges in the test plan's runner probe job (`K-19`) to finalize it (runner ephemeral port ranges have no factual claim in the research; `R9-C84` describes only auto-binding behavior). Inspection: Zero hardcoded port literals in test code (excluding an explicit allowlist).
- Related: `GAP-TST-05`
- New work

#### REQ-TST-11 Conformance Tool Harness Executables

- Requirement: For every protocol in scope at each phase, it must be possible to build a test server executable and a test client executable that accept configuration and port as command-line arguments.
- Evidence: h2spec tests servers only and expects the target server to respond with `200` and a non-empty body to `GET /` or `POST /` `[R9-C45]`. tlsfuzzer targets servers and overrides host and port via arguments `[R9-C49]`. Autobahn connects the client under test in `fuzzingserver` mode and connects to the server under test in `fuzzingclient` mode `[R9-C44]`. QUIC Interop Runner uses Docker images and the `TESTCASE` environment variable, requiring exit code `127` for unsupported cases `[R9-C47]`. The gRPC interoperability specification defines client arguments and test cases `[R9-C52]`.
- Judgment: Conformance tools verify RFC MUST requirements. Without harnesses, `PRT` MUST requirements cannot be verified by tools. For roles lacking external conformance tools in the research, in-house test peers also use these harnesses.
- Level: Mandatory (limited to protocols in scope for each phase; scope follows `scope.md` D2 and decision gates J-1–J-4)
- Verification: Demonstration: For each in-scope role per phase, run the tools below against the harnesses in CI and archive the reports as artifacts; missing reports fail.
  - Phase 1 scope: Autobahn in both modes (WebSocket server and client) `[R9-C44]`, tlsfuzzer (TLS server) `[R9-C49]`.
  - When J-2 opens: h2spec (HTTP/2 server, JUnit report via `-j`) `[R9-C45]`. Not run before J-2.
  - When J-3 opens: Docker image conforming to QUIC Interop Runner conventions (`TESTCASE`, exit code `127`) `[R9-C47]`.
  - Roles without external conformance tools in the research (HTTP/1.1 client, TLS client, and HTTP/1.1 server when J-1 opens; `ASM-75`): test with in-house harnesses and scripted peers, cross-checking MUST inventories against test items. HTTP/1.1 uses the RFC 9112 MUST list from `PV-32`; TLS client uses the `PV-36` list (RFC MUST clauses cited by `REQ-TLS-nn` that depend on how this library uses OpenSSL, `tls-and-protocols.md` Section 19.10). Any MUST without a corresponding test in the cross-check table fails.
- Related: `GAP-TST-07`, `GAP-TST-08`, `REQ-TST-10`, Section 4 Decision 8, `ASM-68`, `ASM-75`, `PV-32`, `PV-36`
- New work

#### REQ-TST-12 State Machine Observation Points

- Requirement: Connection and stream protocol state machines must expose their current state as an enumeration value to test code.
- Evidence: AFLNet uses server response codes as state feedback, and case studies modified servers to decompose indistinguishable states `[R9-C22]`. VOPR and Antithesis detect defects via in-simulation properties (assertions) `[R9-C26]`, `[R9-C27]` (`[Secondary]`).
- Level: Recommended
- Verification: Test: Trigger every transition in each state machine's transition table (from the design document) via the `REQ-TST-06` entry point, and verify that the queried state after each transition matches the table.
- Related: `REQ-TST-06`, Section 4 Decision 1
- New work

### 2.2 Test Build Configurations (`TST`)

#### REQ-TST-13 Separate Sanitizer Configurations

- Requirement: The build must provide separate ASan+UBSan and TSan configurations, disable `_FORTIFY_SOURCE` in both configurations, and build the TSan configuration as PIE.
- Evidence: Address and Thread sanitizers cannot be combined in one build (Clang `IncompatibleGroups`, GCC docs) `[R9-C09]`. The OpenSSF guide instructs not to enable `_FORTIFY_SOURCE` in instrumented test builds because it is incompatible with sanitizers `[R10-C07]`. TSan does not support non-PIE or static linking `[R9-C07]`. Using libFuzzer on Windows requires ASan `[R9-C14]`.
- Judgment: `scope.md` Section 5 Item 5 flags the new C++ implementation as a risk item requiring mitigations in the plan. Sanitizer execution is one such mitigation, and fuzzing under `REQ-TST-06` depends on the ASan configuration.
- Level: Mandatory
- Verification: Inspection: Each configuration's `compile_commands.json` contains the corresponding `-fsanitize=` flag and omits `-D_FORTIFY_SOURCE`. TSan executables are PIE (`DYN` in `readelf -h`). Test: A test containing an intentional data race is reported as a failure in the TSan configuration.
- Related: `GAP-TST-06`, `REQ-BLD-02`
- Configurations already exist `[R2-C63]`; keep mutual exclusion and enforce gating via `REQ-BLD-02`

#### REQ-TST-14 Instrumented Dependency Builds (TSan)

- Requirement: The TSan configuration must be able to build `thread_system`, `common_system`, and the TLS backend from source with the same `-fsanitize=thread` flag.
- Evidence: TSan generally requires all code to be compiled with the same flag; uninstrumented prebuilt shared libraries can cause missed races or false positives `[R9-C07]`. Functions excluded via an ignorelist can miss atomic synchronization and produce false positives `[R9-C08]`.
- Level: Recommended
- Verification: Demonstration: TSan build logs show all three dependencies compiled from source with instrumentation flags. Inspection: Any entry in a TSan suppression file hiding dependency symbols carries a documented reason and tracking issue.
- Related: `ASM-71`
- New work

#### REQ-TST-15 MSan Configuration

- Requirement: It must be possible to create a Linux MSan configuration with all dependencies—including `libc++`—instrumented.
- Evidence: MSan requires all code including libc/libc++ to be instrumented or it may produce false reports, and it supports only Linux, NetBSD, and FreeBSD `[R9-C05]`. OSS-Fuzz also does not enable MSan by default `[R9-C18]`.
- Level: Optional (ASan, UBSan, TSan, and fuzzing take priority; deferring this does not block other requirements)
- Verification: Demonstration: The entire unit test suite passes under the MSan configuration with zero false-positive suppressions.
- Related: `REQ-TST-14`
- New work

#### REQ-TST-16 Coverage Measurement Scope

- Requirement: Coverage must use all library source files (including internal directories) as its denominator, and the coverage target must be defined in a single place (the test plan).
- Evidence: Existing measurement excludes `src/internal/` (which holds the HTTP parser, WebSocket, QUIC socket, and DTLS), and targets diverge between 40% and 80% `[R2-C69]`. Clang source-based coverage reports line, region, branch, and MC/DC statistics `[R9-C71]`.
- Level: Recommended
- Verification: Inspection: Coverage exclusion lists contain no library source paths (only tests, examples, and third-party code are permitted). The target percentage string appears in only one location across CI configuration and documentation.
- Related: `GAP-TST-10`
- Numeric target is not set here (owned by the test plan)

### 2.3 Performance Measurement (`TST`)

#### REQ-TST-17 Reproducibility Metadata for Benchmark Results

- Requirement: Every benchmark run must archive as artifacts the commit ID, invocation command, build configuration (including hardening flags), compiler and version, and machine/OS information alongside the results, and must distinguish real-socket benchmarks from mock benchmarks by name.
- Evidence: Historical numbers lacked measurement dates, commands, commits, and raw artifacts, leading docs to label them "unverified history" `[R2-C61]`, `[R2-C100]`. Some benchmarks use mock objects and `sleep_for` `[R2-C57]`. Performance impact of hardening flags is qualitative or project-specific across sources (e.g., up to 6% reported for `_GLIBCXX_ASSERTIONS`) `[R10-C06]`.
- Judgment: Measurements taken in a configuration different from the shipping build do not reflect consumer performance; therefore, measuring in the hardened shipping configuration is part of this requirement.
- Level: Recommended
- Verification: Inspection: Every benchmark artifact file contains all required fields above; any file missing a field is rejected as a baseline.
- Related: `GAP-TST-09`, Section 4 Decision 9
- New work

#### REQ-TST-18 Open-Model Latency Measurement

- Requirement: Latency measurements must use an open-model workload that decouples request start times from response completion, and must record latencies in a lossless histogram.
- Evidence: `wrk2` measures latency from the scheduled send time to avoid coordinated omission and records results in `HdrHistogram` `[R9-C53]`. `k6` explains that in closed models response time affects arrival rate (coordinated omission) and provides open-model executors `[R9-C54]`.
- Level: Recommended
- Verification: Inspection: Load generator configs used for latency reporting use a constant arrival rate. Test: Against a test server that intentionally injects a single long response delay, reported upper percentiles reflect that delay (a closed model would mask it).
- Related: `REQ-TST-11` (uses the harness as the target server under load)
- New work

#### REQ-TST-19 Apples-to-Apples Comparison with Existing Implementation

- Requirement: The performance harness must be able to measure both the existing `network_system` and the new module under the same workload, on the same machine, and with the same build configuration.
- Evidence: No current baseline exists for the existing implementation `[R2-C61]`, `[R2-C100]`. Google Benchmark's `compare.py` compares two runs using a Mann-Whitney U test `[R9-C57]`.
- Judgment: Evaluating replacement performance requires relative comparison between the two implementations. Because no absolute numeric targets exist (`scope.md`, Section 7), comparison results serve as gate inputs. A wire-level harness (load generator over sockets) avoids coupling to API differences between the two implementations.
- Level: Recommended
- Verification: Demonstration: Measure TCP echo servers (or harnesses) for both implementations on the same machine with identical load settings and produce a `compare.py`-style comparison report. Measuring the existing implementation must happen first (WBS candidate in Section 5.1).
- Related: `GAP-TST-09`
- New work

### 2.4 CI and Platforms (`BLD`)

#### REQ-BLD-01 Test Execution on Every Supported OS

- Requirement: CI must execute unit and integration tests on every supported OS (Linux, macOS, Windows).
- Evidence: Existing CI only builds on Windows `[R2-C67]`. The vcpkg registry excludes this port from the Windows matrix `[R4-C89]`. The recommendation in `scope.md` D4 is Tier-1 Windows support.
- Level: Mandatory (condition: `ASM-60`, assuming D4 adopts the recommendation; if decided otherwise, downgrade the Windows row to "build only" and revise this requirement)
- Verification: Inspection: The Windows test job is included in required pre-merge checks. Test: `ctest` executes more than 0 tests in the Windows job, and compared to the Linux test list, only tests carrying a platform-exclusion label are omitted.
- Related: `GAP-BLD-01`, `ASM-60`
- New work

#### REQ-BLD-02 Blocking Enforcement of Quality Jobs

- Requirement: Build, unit/integration tests, ASan+UBSan runs, TSan runs, and fuzzing crash checks must block merges on failure and must not swallow failures via `continue-on-error`, `halt_on_error=0`, or `|| true`.
- Evidence: Existing sanitizer jobs all use `continue-on-error: true` and `halt_on_error=0` `[R2-C68]`. The vcpkg build step uses `continue-on-error` `[R2-C67]`. The performance regression check ignores build failures with `|| true`, preventing any comparison `[R2-C73]`. OSPS Baseline places automated CI testing as an L2 control (QA-06.01) `[R10-C32]`.
- Judgment: Non-blocking gates invalidate the verification of `REQ-TST-06`, `REQ-TST-07`, and `REQ-TST-13`.
- Level: Mandatory
- Applicable Platforms: Blocking enforcement for ASan+UBSan and TSan applies to Linux and macOS configurations. TSan does not list Windows as a supported platform `[R9-C06]`. Windows ASan documentation states it is "functional and is used by Chrome and Firefox, but it is not as well supported as the other ports" `[R9-C02]`. Judgment: This requirement does not mandate Windows ASan as a blocking gate. Whether to promote Windows ASan to a gate—and how to verify memory errors on Windows paths when it is not a gate—is decided by the test plan. Any other requirement that uses ASan on Windows as a pass criterion (e.g., `REQ-RT-12`) must explicitly specify an alternative Windows verification mechanism in both the requirement and its test item (Second Verification `V2-C-08`).
- Verification: Inspection: Workflow files for the above jobs contain no failure-swallowing constructs (`grep`). Demonstration: A PR containing an intentional ASan error is blocked from merging.
- Related: `GAP-BLD-03`, `GAP-BLD-04`, `REQ-BLD-01`
- New work

#### REQ-BLD-03 Recording and Counting Test Exclusions

- Requirement: Whenever a test is skipped or excluded from a specific configuration (sanitizer, platform), the reason and tracking issue must be recorded in a label or message, and CI must aggregate and report exclusion counts per configuration.
- Evidence: Existing code has 22 sanitizer-specific skips and 85 `GTEST_SKIP` sites `[R2-C64]`, and one label excludes WebSocket and QUIC E2E tests from sanitizer runs `[R2-C65]`. Google uses tooling to mark flaky tests, auto-quarantine them, and file bugs `[R9-C85]`. curl retries only tests tagged with a specific keyword `[R9-C76]`.
- Level: Recommended
- Verification: Inspection: Every skip/exclusion site contains an issue-number string. CI summaries print per-configuration exclusion counts and warn if the count increases relative to the previous default-branch commit.
- Related: `GAP-TST-06`
- New work

#### REQ-BLD-04 Isolation of Windows-Specific Code

- Requirement: Windows-specific code (such as the IOCP backend) must be isolated inside platform-layer files, and all shared code above it must build and run from the same sources on platforms where TSan runs.
- Evidence: TSan does not list Windows as supported `[R9-C06]`, nor does LSan `[R9-C03]`. Windows fault-injection tools were not researched (R9 Section 4.1 Item 10, not a factual claim).
- Judgment: The way to shrink the gap left by lacking dynamic race detection on Windows is to keep Windows-only code small. Investigating Windows tools to fill the gap is tracked in `ASM-61`.
- Level: Recommended
- Verification: Inspection: Zero platform conditional compilation directives (`_WIN32`, etc.) outside the platform-layer directory. CI reports the line count of Windows-only files (for growth tracking; no hard cap is set).
- Related: `GAP-BLD-02`, `ASM-61`, Section 4 Decision 6
- New work

### 2.5 Build Hardening (`BLD`)

#### REQ-BLD-05 Explicit GCC and Clang Hardening Flags

- Requirement: Build scripts must explicitly specify the OpenSSF guide's "enable in all cases" flags and applicable conditional flags (`-fPIC -shared` for shared libraries, `-fcf-protection=full` on x86_64, `-mbranch-protection=standard` on aarch64, etc.) rather than relying on toolchain defaults, and the full test suite must pass in the shipping configuration with all these flags enabled.
- Evidence: Flag list `[R10-C02]`, conditional flags `[R10-C03]`. The guide instructs enabling them explicitly in build scripts because upstream GCC/binutils do not enable them by default `[R10-C05]`. The test suite must pass in both instrumented and production builds `[R10-C04]`. Per-flag version support and performance notes `[R10-C06]`. The guide targets "application binaries" `[R10-C01]`.
- Binding Status: OpenSSF Best Practices WG guidance (advisory), not a law or standard.
- Level: Recommended
- Verification: Inspection: Shipping configuration `compile_commands.json` contains the required flags. Test: Full unit and integration test suites pass in the shipping build. Existing hardening flag status was not researched and is therefore not logged as a gap.
- Related: `REQ-BLD-06`, `REQ-TST-17`
- Counted as new work (existing state not researched)

#### REQ-BLD-06 Linker Hardening for Shared Libraries

- Requirement: Artifacts distributed as shared libraries must be linked with `-Wl,-z,relro -Wl,-z,now` and carry a non-executable stack marking (`-Wl,-z,noexecstack`).
- Evidence: "To benefit from partial and full RELRO both the application executable and any libraries that are linked to the application must be built with the appropriate compiler options. If `ld.so` loads any non-RELRO libraries, RELRO will be disabled for that application." Partial RELRO alone is insufficient to mitigate GOT overwrites `[R10-C71]`(a). Without a stack marking, the kernel or dynamic linker assumes an executable stack is needed `[R10-C71]`(d). `nodlopen` cannot be used by applications that rely on `dlopen` `[R10-C71]`(b).
- Judgment: The guide does not explicitly state a `noexecstack` requirement for libraries; this is an engineering judgment derived from statement (d) (`r10-corrections.md`, Section 1.1). `-z,nodlopen` is not mandated here because it is unknown whether consumers load this library via `dlopen`; it is deferred to Section 4 Decision 5.
- Level: Mandatory (condition: when shared library artifacts are produced; prevents a known weakening where a single non-RELRO library disables RELRO for the entire application)
- Verification: Inspection: For each shared library artifact, `readelf -d` shows `BIND_NOW` (or `NOW` in `FLAGS_1`), `readelf -l` shows `GNU_RELRO`, and `GNU_STACK` is not `RWE`. Any mismatch fails the release job.
- Related: `REQ-BLD-10`, Section 4 Decision 5, `ASM-64`
- New work

#### REQ-BLD-07 MSVC Hardening Options

- Requirement: Windows builds must enable `/guard:cf` (for both compiler and linker), `/sdl`, and `/Qspectre`, enable `/CETCOMPAT` on x64, and must not disable default-on `/GS` or `/DYNAMICBASE`.
- Evidence: `/GS` is on by default `[R10-C11]`. `/guard:cf` is off by default, must be passed to both compiler and linker, and requires `/DYNAMICBASE` `[R10-C12]`. `/sdl` is off by default and is a superset of `/GS` `[R10-C13]`. `/Qspectre` is off by default and recommended for code parsing untrusted input `[R10-C14]`. `/DYNAMICBASE` is on by default; `/CETCOMPAT` applies to x64 only `[R10-C15]`. The OpenSSF guide does not yet cover MSVC `[R10-C01]`.
- Binding Status: Microsoft documentation recommendations.
- Level: Recommended (condition: when Windows is supported)
- Verification: Inspection: Windows shipping build compile commands include `/guard:cf`, `/sdl`, `/Qspectre`; link commands include `/guard:cf` and (on x64) `/CETCOMPAT`; build logs contain neither `/GS-` nor `/DYNAMICBASE:NO`. Binary artifact inspection (e.g., CF Guard, CET compatibility, and `DYNAMIC_BASE` flags via `dumpbin /headers /loadconfig`) has no supporting verification method claim in the research and requires verification (Security Plan Section 10.1 R-14, R10 supplement). Until verified, pass/fail is judged by command-line inspection alone.
- Related: `ASM-60`, `SC-71`
- New work

#### REQ-BLD-08 `-Werror` Restricted to CI Only

- Requirement: Blanket `-Werror` must be enabled only in CI configurations and must not be included in installed or distributed build scripts.
- Evidence: The guide notes that placing blanket `-Werror` in source distributions ties them to specific toolchain versions, and suggests selective `-Werror=<warning-flag>` as an alternative `[R10-C04]`.
- Level: Recommended
- Verification: Inspection: Installed CMake configs and default presets contain no bare `-Werror` (without suffix), while CI presets include it.
- Related: `REQ-BLD-05`
- New work

#### REQ-BLD-09 Dual Testing of Standard Library Hardening

- Requirement: CI must run tests with standard library hardening both enabled (`_GLIBCXX_ASSERTIONS` for libstdc++, `_LIBCPP_HARDENING_MODE_FAST` for libc++) and disabled, ensuring the disabled configuration is genuinely off via optimization (`-O1` or higher) or `_GLIBCXX_NO_ASSERTIONS`.
- Evidence: Neither macro breaks ABI `[R10-C08]`, `[R10-C09]`. libc++ recommends fast mode for most projects `[R10-C09]`. `_GLIBCXX_ASSERTIONS` is defined by default in unoptimized builds `[R10-C10]`. `_GLIBCXX_DEBUG` changes ABI and is for test builds only `[R10-C08]`. P3471R4 defines hardening that converts certain standard library undefined behavior into contract violations `[R10-C24]`(b).
- Judgment: When headers are instantiated in consumer translation units, these macros are controlled by the consumer; therefore, both states must be tested.
- Level: Recommended
- Verification: Inspection: Compile commands for both configurations reflect the respective macro state. Test: A negative test performing an out-of-bounds `operator[]` access aborts in the enabled configuration and does not abort in the disabled configuration (confirming the disabled state is genuinely off).
- Related: `REQ-BLD-10`
- New work

#### REQ-BLD-10 Consumer Build Options Documentation

- Requirement: Each release must publish documentation per distribution form separating "options already applied by this repository" from "options the consumer must configure".
- Evidence: The guide specifies linker options for shared libraries but does not separately address static libraries or header-only distribution `[R10-C71]`(a)(e). Executable PIE is an executable-side option `[R10-C71]`(c). Standard library hardening macros do not alter ABI `[R10-C08]`.
- Judgment: The responsibility split for static and header-only forms is an engineering interpretation rather than a direct quote from the guide. Because linker options do not apply to static archives, RELRO and PIE become the responsibility of the consumer performing the final link.
- Level: Recommended
- Verification: Inspection: Documentation contains both lists for each distribution form, and the "options applied by this repository" list matches the actual flags applied by `REQ-BLD-05` and `REQ-BLD-06` (extracted and cross-checked from build configuration).
- Related: Section 4 Decision 5, `ASM-64`
- New work

### 2.6 Dependencies and Packaging (`BLD`)

#### REQ-BLD-11 Mandatory Core Dependencies

- Requirement: The configure step must fail if `common_system` or `thread_system` is not found, and must not fall back to internal substitute implementations.
- Evidence: Existing configuration emits only a warning and continues when either dependency is missing `[R2-C106]` (sample-checked). When `common_system` is disabled, `Result<T>` switches to an internal implementation `[R2-C13]`. The vcpkg port marks both dependencies as required `[R4-C84]`.
- Judgment: If error types vary by build configuration, the consumer API contract (the concrete type of `Result<T>`) changes. Building the new module on top of these two systems is a project premise (`scope.md`, Section 1).
- Level: Mandatory
- Verification: Test: In an environment hiding either dependency, CMake configure exits with a non-zero exit code.
- Related: `GAP-BLD-05`, `api-migration.md` (`API`)
- New work

#### REQ-BLD-12 Minimum OpenSSL Version Enforcement

- Requirement: The configure step must reject OpenSSL versions older than the minimum version chosen by design decision (`scope.md` D3).
- Evidence: Existing minimum is `3.0.0` `[R2-C104]`. OpenSSL 3.0 is no longer supported; supported versions are 4.1, 4.0, and 3.5 (LTS, until 2030-04-08) `[R7-C83]`.
- Judgment: Building against an end-of-life cryptography library forfeits security patches. The exact minimum version value is not chosen here (`tls-protocol-security.md` and ADR).
- Level: Mandatory
- Verification: Test: Configure fails in an environment pointing to a version immediately below the minimum. Inspection: The version in `find_package(OpenSSL <version>)` matches the ADR value.
- Related: `GAP-BLD-06`
- New work

#### REQ-BLD-13 Self-Contained Installed Package

- Requirement: Every public header in a package installed purely via CMake install rules must compile standalone.
- Evidence: The existing vcpkg port manually copies `src/internal/` headers omitted by install rules, noting that 6 installed headers reference uninstalled headers `[R4-C87]`. Registry e2e checks verify linking only and do not `#include` the headers `[R4-C89]`.
- Judgment: Consumers consume this module via `find_package` and its headers. If the installed header set is not closed, every packager must maintain workarounds that can drift.
- Level: Mandatory (this is the package contract actually relied upon by downstream consumers)
- Verification: Test: CI installs to a temporary prefix via `cmake --install`, and a separate consumer project pointing only to that prefix compiles one translation unit per installed public header, each `#include`-ing a single header. Any single failure fails the check.
- Related: `GAP-BLD-07`, `api-migration.md` (package/target names)
- New work

#### REQ-BLD-14 Direct Dependency Inventory and Pinning

- Requirement: Maintain a repository inventory of direct dependencies, with every dependency pinned to an exact version (lockfile, vcpkg override, or submodule commit SHA).
- Evidence: OSPS Baseline requires a direct language dependency list (QA-02.01, L1) and documentation of dependency selection/tracking (DO-06.01, L2) `[R10-C32]`. Scorecard Pinned-Dependencies requires hash-pinned dependencies `[R10-C30]`. OSV-Scanner detects vendored/submodule C/C++ dependencies via commit-level data with caveats about possible omissions, and lists `conan.lock` but not vcpkg `[R10-C36]`. Existing implementation pins OpenSSL 3.4.1 and asio 1.30.2 via vcpkg overrides `[R2-C104]`. Downstream consumer `pacs_system` pins `network_system` by SHA alongside SOUP registry annotations `[R4-C104]`.
- Binding Status: OSPS Baseline and Scorecard are voluntary OpenSSF standards; no binding mandate is claimed in the research.
- Level: Recommended
- Verification: Inspection: Every item in the dependency inventory has a pinned version that matches the actual version resolved in the build configure log.
- Related: `REQ-BLD-19`, `ASM-74`
- Existing pinning mechanism retained; inventory document is new work

#### REQ-BLD-15 CI Workflow Hardening

- Requirement: GitHub Actions workflows must pin actions to full commit SHAs, set top-level `permissions` to read-only, and never combine `pull_request_target` or `workflow_run` with untrusted PR checkouts.
- Evidence: GitHub security hardening guidance (SHA pinning, read-only `GITHUB_TOKEN` default, prohibiting unsafe `pull_request_target` combinations, discouraging self-hosted runners on public repos) `[R10-C37]`. Scorecard Token-Permissions and Dangerous-Workflow checks `[R10-C30]`. OSPS handling of untrusted CI inputs (BR-01.01, L1) and least-privilege CI defaults (AC-04.01, L2) `[R10-C32]`.
- Binding Status: GitHub documentation recommendations and voluntary OpenSSF standards.
- Level: Recommended
- Verification: Inspection: Running the Scorecard action in CI reports 0 violations for Pinned-Dependencies, Token-Permissions, and Dangerous-Workflow.
- Related: Section 4 Decision 9 (tension between self-hosted runners and performance measurement)
- New work (existing workflow hardening state was not researched)

#### REQ-BLD-16 Static Analysis Gate

- Requirement: CI must run static analysis tools beyond compiler warnings (`clang-tidy` and Clang Static Analyzer) on every PR and block merges when new warnings exceed the configured threshold.
- Evidence: OpenSSF Best Practices Badge requires at least one static analysis tool as MUST (`static_analysis`) and running it frequently as SUGGESTED (`static_analysis_often`) `[R10-C31]`. OSPS places SAST thresholds and automated blocking at L3 (VM-06.01, VM-06.02) `[R10-C32]`. Check coverage of `clang-tidy` and CSA `[R9-C61]`, `[R9-C62]`. Existing static analysis jobs all use `continue-on-error` `[R2-C70]`.
- Binding Status: Voluntary OpenSSF standards.
- Level: Recommended
- Verification: Demonstration: A PR introducing a new `bugprone-use-after-move` violation is blocked from merging. Inspection: Static analysis jobs contain no failure-swallowing constructs.
- Related: `GAP-BLD-03`, `REQ-TST-05`
- New work

#### REQ-BLD-17 CI Fuzzing Duration, Corpus Persistence, and Coverage Regression Monitoring

- Requirement: CI must run affected fuzz targets for at least 600 seconds per target on each PR, persist corpora across runs, and alert when per-target fuzzing coverage drops below its baseline.
- Evidence: CIFuzz defaults `fuzz-seconds` to 600 and states it "should be at minimum 600 seconds" `[R9-C19]`. ClusterFuzzLite provides PR fuzzing, batch fuzzing, corpus storage (`storage-repo`), and coverage reporting `[R9-C20]`. The curl HTTP/3 audit found a major coverage drop due to a fuzz test regression and recommended: "Implement measures to detect regressions in fuzzing coverage" `[R10-C70]`. Existing fuzzing runs 300 seconds per target with a PR path filter `[R2-C72]`. GitHub-hosted runners have a 6-hour job limit `[R9-C81]`.
- Level: Recommended
- Verification: Inspection: PR fuzzing configuration is >= 600 seconds. Demonstration: A PR that intentionally blocks a branch at a fuzz target entry point triggers a coverage-drop alert.
- Related: `REQ-TST-06`, Section 4 Decision 7, `ASM-65`
- New work (exceeds existing 300-second weekly fuzzing)

### 2.7 Supply Chain and Releases (`BLD`)

#### REQ-BLD-18 Release SBOM

- Requirement: Every release must generate an SBOM in SPDX or CycloneDX format, distribute it alongside any compiled release assets, and populate the 2026 minimum elements (authoring tool and version, generation context, component hashes, licenses, etc.).
- Evidence: The joint CISA et al. "2026 Minimum Elements for a SBOM" supersedes the 2021 NTIA minimum elements and introduces new fields `[R10-C33]`. Current format versions are SPDX 3.0 and CycloneDX 1.7 `[R10-C34]`. OSPS QA-02.02 (L3) requires an SBOM for compiled release assets `[R10-C32]`. FDA 524B(b)(3) requires cyber device manufacturers to provide an SBOM including open-source components `[R10-C50]`. CRA Annex I Part II requires manufacturers to produce a machine-readable SBOM, though the preamble does not mandate public disclosure `[R10-C60]`. Existing CI generates CycloneDX and SPDX via Syft `[R2-C71]`.
- Binding Status and Applicability: FDA 524B is law applying to cyber device manufacturers (consumers). CRA is law applying to manufacturers placing products on the EU market in the course of a commercial activity; non-monetized FOSS provision is not a commercial activity `[R10-C58]`. Whether either directly binds this library is unknown (`ASM-66`). OSPS and CISA documents are voluntary standards (no binding status for the CISA document is stated in the research).
- Level: Recommended (promote to Mandatory if `ASM-66` determines that this library is a directly obligated regulated supplier)
- Verification: Inspection: Release assets include the SBOM file, all new 2026 minimum elements (tool name/version, generation context, component hash/algorithm, license) are populated, and every entry in the direct dependency inventory (`REQ-BLD-14`) appears in the SBOM.
- Related: `REQ-BLD-14`, `ASM-66`
- Existing SBOM generation is present; 2026 elements and release-asset bundling are new work

#### REQ-BLD-19 Release Signing and Build Provenance

- Requirement: Release assets must be published with explicit signatures (Sigstore signature or signed hash manifest) and SLSA provenance as explicit release assets.
- Evidence: SLSA states producers "MUST distribute provenance" `[R10-C28]`. Build L1 provides provenance, L2 has the hosted platform sign provenance, and L3 uses isolated builds `[R10-C27]`. Scorecard Signed-Releases ignores GitHub's auto-generated source-only tarballs and awards top marks when all release assets have `*.intoto.jsonl` `[R10-C30]`. Sigstore provides keyless signing and a transparency log `[R10-C35]`. OSPS BR-06.01 (L2) covers release signing or signed hash manifests, and DO-03.01/03.02 (L3) cover integrity and identity verification instructions `[R10-C32]`.
- Binding Status: SLSA's MUST applies when claiming an SLSA level; adopting SLSA itself is voluntary.
- Level: Recommended
- Verification: Inspection: The latest release assets contain signature files and `*.intoto.jsonl`. Demonstration: Following the documented verification procedure, a consumer successfully verifies the signature and provenance on an unmodified asset and fails on a tampered asset.
- Related: Section 4 Decision 10
- New work (whether existing `release.yml` signs assets was not researched)

#### REQ-BLD-20 Single Source of Truth for Version

- Requirement: The version number must be defined in one place and propagate identically to the CMake project version, package manifests, installed version header, and release tag.
- Evidence: Documentation notes that at tag `v0.1.1`, the CMake version and vcpkg manifest version diverged `[R2-C96]` (sample-checked). The registry port uses `version-semver 0.1.1` `[R4-C83]`. Consumers pin versions based on their SOUP registry `[R4-C104]`.
- Judgment: For consumers to manage the library as SOUP, the version read from every artifact must agree.
- Level: Recommended
- Verification: Inspection: The release job extracts version values from all four locations and fails if any differ.
- Related: `GAP-BLD-08`
- New work

#### REQ-BLD-21 Dependency Vulnerability Scanning

- Requirement: CI must run dependency vulnerability scanning on PRs and on a recurring schedule, blocking merges and releases when vulnerabilities meet or exceed the configured severity threshold.
- Evidence: OpenSSF Best Practices Badge `vulnerabilities_fixed_60_days` is a MUST requiring no unpatched medium-or-higher vulnerabilities older than 60 days `[R10-C31]`. OSPS VM-05.01–05.03 (L3) define SCA thresholds and automated blocking `[R10-C32]`. OSV's C/C++ support relies on commit-level data and may miss items `[R10-C36]`. Existing CI fails on `CRITICAL,HIGH` via Trivy (`exit-code: '1'`) and also runs Grype `[R2-C71]`.
- Level: Recommended
- Verification: Demonstration: A PR bumping a dependency to a known-vulnerable version is blocked. Inspection: Cross-check the scanner's component inventory against the direct dependency inventory (`REQ-BLD-14`); any unrecognized dependencies are emitted to a manual-review list.
- Related: `REQ-BLD-14`, `ASM-74`
- Existing blocking behavior is present; coverage cross-checking is new work

#### REQ-BLD-22 Vulnerability Intake and Disclosure Process

- Requirement: The repository must maintain a `SECURITY.md` documenting supported versions, a private reporting channel, and response timelines, enable GitHub private vulnerability reporting, and list fixed CVEs in release notes.
- Evidence: Badge MUST criteria: published reporting process, private reporting, initial response within 14 days for reports over the last 6 months, and listing fixed CVE-assigned vulnerabilities in release notes (`release_notes_vulns`) `[R10-C31]`. OSPS VM-01.01 (L2) CVD policy and response timeline, VM-03.01 (L2) private reporting channel `[R10-C32]`. OpenSSF CVD guide suggests acknowledgment "say within 1-2 days" and outlines embargo practices `[R10-C38]`, `[R10-C39]`. GitHub private vulnerability reporting, repository security advisories, and CVE requests via GitHub CNA `[R10-C40]`, `[R10-C41]`. CRA Annex I Part II(5) requires manufacturers to enforce a CVD policy `[R10-C60]`; FDA 524B(b)(1) requires cyber device manufacturers to maintain a plan including CVD `[R10-C50]`. Existing `SECURITY.md` specifies 7-day acknowledgment and 14-day initial assessment `[R2-C95]`.
- Binding Status and Applicability: CRA and FDA are laws applying to manufacturers (`ASM-66`). Badge and OSPS are voluntary standards; the CVD guide is advisory. Exact response timeline values are set by Security Plan Section 6.1 (noting the distinction above: 14 days is a Badge MUST, 1–2 days is a guide example). This requirement defers the numeric values to that section.
- Level: Recommended
- Verification: Inspection: `SECURITY.md` contains all three items and its timelines match Security Plan Section 6.1. Repository settings have private vulnerability reporting enabled. Release note templates include a CVE section.
- Related: `GAP-BLD-09`, `plan/security/security-plan.md` Section 6.1
- Existing document exists; recreating it in the new repository and adding the CVE section are new work

#### REQ-BLD-23 Support Policy

- Requirement: The repository must document the scope of supported versions, the security-patch duration per version, and the end-of-life notification process.
- Evidence: OSPS DO-04.01 and DO-05.01 (L3) cover support scope/duration and end-of-security-updates notification `[R10-C32]`. FDA recommends device manufacturers report support level and EOL dates for every SBOM component `[R10-C49]`. CRA Article 13(8)'s 5-year support obligation applies to manufacturers placing products on the market `[R10-C59]`, and non-monetized FOSS provision is not a commercial activity `[R10-C58]`.
- Judgment: This library's support policy is input data that downstream consumers (device manufacturers) need to satisfy FDA recommendations and CRA obligations. Exact support durations are not decided in this document.
- Level: Recommended
- Verification: Inspection: The document covers all three items, and the per-version EOL table is updated on every release (the release job cross-checks the latest table entry against the tag).
- Related: `GAP-BLD-09`, `ASM-66`
- New work

#### REQ-BLD-24 Memory Safety Mitigation Documentation

- Requirement: The repository must publish a public document stating the rationale for implementing in C++, the active memory-safety mitigations (compiler/linker hardening, standard library hardening, sanitizers, fuzzing), and the plan for handling C/C++ third-party dependencies (such as OpenSSL).
- Evidence: CISA/FBI "Product Security Bad Practices" characterizes as "dangerous" both (1) developing a new product line for critical infrastructure/NCF in C/C++ when memory-safe alternatives are "readily available", and (2) lacking a public memory-safety roadmap for existing products, while recommending memory-safe languages for new product lines; the document is "voluntary guidance" and "non-binding" `[R10-C22]`. "The Case for Memory Safe Roadmaps" lists a plan for C/C++ external dependencies as a roadmap element `[R10-C21]`.
- Judgment: This documentation does not satisfy (1); it only communicates mitigations. The conflict with (1) is handed off as a risk candidate in Section 5.2. Whether the applicability conditions (critical infrastructure/NCF use, availability of alternatives) apply is tracked in `ASM-67`.
- Level: Recommended
- Verification: Inspection: Every item in the document's mitigation list references an actual CI job or build setting (`REQ-BLD-05`, `REQ-BLD-09`, `REQ-TST-06`, `REQ-TST-13`), and every referenced job exists.
- Related: `ASM-67`, Section 5.2 risk candidate
- New work

### 2.8 Logging & Telemetry (`OBS`)

#### REQ-OBS-01 Per-Instance Logger Injection

- Requirement: Library instances must accept a `common_system` `ILogger` implementation at construction and emit logs exclusively through it; if none is injected, they must emit no logs.
- Evidence: `common_system` `ILogger` defines leveled `log`, `is_enabled`, `set_level`, and `flush`, and `GlobalLoggerRegistry` registers/looks up loggers by name `[R3-C89]`. The default constructor of `thread_system` `thread_context` uses the default logger from the global registry `[R3-C61]`. The existing implementation injects a logger via bridge configuration and defaults to disabled `[R2-C29]`.
- Judgment: Implicitly querying a global registry prevents two instances in the same process from routing logs independently and conflicts with `REQ-TST-07`'s ban on global state. This requirement governs log-sink wiring; `REQ-TST-07` governs the library's own global state.
- Level: Recommended
- Verification: Test: Two instances injected with distinct test `ILogger`s each receive only their own records. While running an instance with no injected logger, a sentinel logger registered in the global registry receives zero records.
- Related: `GAP-OBS-03`, `REQ-TST-07`, Section 5.3
- New work

#### REQ-OBS-02 Logging Safety on Shutdown Paths

- Requirement: Log calls must not cause lifetime defects on library object shutdown paths or during process termination.
- Evidence: The existing implementation removed log calls from some paths "to prevent heap corruption during static destruction" `[R2-C53]`. `thread_system` `thread_context` handles static-destruction scenarios specially `[R3-C61]`.
- Judgment: The existing code avoided the defect by deleting logs. The new implementation must keep logs without defects. While `REQ-TST-07` (no singletons) eliminates one root cause, the case where an injected logger has a shorter lifetime than the instance must be tested separately.
- Level: Recommended
- Verification: Test: Run both scenarios—shutting down an instance while connections are open with a trace-level logger injected, and returning from `main` without explicit shutdown—under ASan with zero reports.
- Related: `GAP-OBS-03`
- New work

#### REQ-OBS-03 No Synchronous Execution of Metric/Event Subscribers on the Loop Thread

- Requirement: Metrics and events must not synchronously invoke subscriber code on the event loop thread.
- Evidence: `common_system` `event_bus::publish` invokes handlers synchronously on the calling thread `[R3-C91]`. Existing metric events are published through `common_system` `EventBus` `[R2-C26]`.
- Judgment: Slow subscribers delay timers and I/O processing on the same thread. Loggers and trace hooks are addressed separately by `REQ-OBS-07` and `REQ-OBS-08`.
- Level: Recommended
- Verification: Test: In real wall-clock time, register a metric/event subscriber that sleeps for a fixed duration per event and emit events continuously. Timer firing jitter on the same loop must not grow proportionally with the subscriber's sleep duration. Sleep duration and allowable jitter are provisional values to be finalized in the test plan.
- Related: Section 4 Decision 11, `ADR-012`, `runtime.md` (`RT`)
- New work

#### REQ-OBS-04 Consistent Metric Coverage

- Requirement: Metrics for connection establishment/termination, bytes sent/received, errors, and timeouts must be emitted under a consistent naming scheme across both clients and servers and across all in-scope protocols.
- Evidence: All 11 existing metric call sites reside only in TCP server, QUIC server, and sessions, leaving clients, WebSocket, and HTTP uninstrumented `[R2-C26]`. `health_monitor` references only itself `[R2-C50]`.
- Level: Recommended
- Verification: Inspection: Every row of the metric-name table (in the design document) has an emission site for every protocol × role cell. Test: After one client-server round trip per protocol, a test metric receiver receives all metrics in the table.
- Related: `GAP-OBS-01`, Section 4 Decision 11
- New work

#### REQ-OBS-05 Observability of Limits and Rejections

- Requirement: Every limit enforced by the library (size limits, connection caps, rate limits, timeouts, backpressure) must increment a counter distinguishing the limit kind whenever it triggers.
- Evidence: Existing send backpressure, rate limiter, and idle session cleanup are defined but never called `[R2-C88]`, `[R2-C90]`, `[R2-C91]`. Session backpressure values update statistics only and are not used for acceptance decisions `[R2-C49]`.
- Judgment: That "defined-only controls" persisted because operators could not observe whether they were active is an engineering interpretation. Per-limit counters enable verifying control activation in both testing and production. Limit values and categories are defined by `SEC` and `BUF`.
- Level: Recommended
- Verification: Test: For each limit, feed input exceeding that limit and verify that only the corresponding counter increments by 1 while all other limit counters remain unchanged. Inspection: The limit list in `SEC`/`BUF` requirements matches the counter list 1:1.
- Related: `GAP-OBS-04`, `tls-protocol-security.md` (`SEC`), `runtime.md` (`BUF`)
- New work

#### REQ-OBS-06 Rejection of Unimplemented Exporters

- Requirement: If the configuration specifies a trace or metric exporter not included in the current build, the library must return a configuration error rather than silently substituting another exporter.
- Evidence: Three existing trace exporters print "not implemented" and fall back to console output `[R2-C27]`. The existing codebase implements W3C `traceparent` serialization/parsing `[R2-C26]`.
- Level: Recommended
- Verification: Test: Initializing with an unavailable exporter name returns an error `Result` and starts no exporter.
- Related: `GAP-OBS-02`, Section 4 Decision 11
- New work

#### REQ-OBS-07 Non-Blocking Contract for Loop-Thread Loggers and Trace Hooks

- Requirement: Public documentation must state the contract that user code invoked on the loop thread (injected `ILogger` and trace hooks) must not block the calling thread.
- Evidence: `common_system` `ILogger` defines leveled `log` and `flush` `[R3-C89]`. `ADR-012` invokes loggers and trace hooks directly on the loop thread and places this contract on the caller.
- Judgment: Because the runtime does not offload logging to another thread (a queued logger adapter is not the runtime's responsibility), non-blocking behavior is the injector's responsibility and must be documented for consumers. Detecting contract violations is handled by `REQ-OBS-08`.
- Level: Recommended
- Verification: Inspection: Public API documentation for both `ILogger` injection and trace hooks contains the non-blocking contract statement; omitting either fails.
- Related: `REQ-OBS-01`, `REQ-OBS-08`, `ADR-012`
- New work

#### REQ-OBS-08 Latency Telemetry for Logger and Trace Hook Calls

- Requirement: The runtime must measure the duration of each logger and trace hook invocation on the loop thread, count calls exceeding a threshold in a counter, and notify a hook whenever the threshold is exceeded.
- Threshold: `1 ms` (provisional value without empirical basis). Confirmation method: finalize from core-design pre-verification `PV-12` (measuring loop timer jitter with a logger sleeping 1 ms per call) and the test plan's allowable jitter. The threshold must be configurable as a runtime option.
- Evidence: As seen in `common_system` `event_bus` synchronous dispatch, invoking user code on the calling thread transfers its latency onto the calling thread `[R3-C91]`. `ADR-012` invokes loggers directly on the loop thread.
- Judgment: The contract in `REQ-OBS-07` alone cannot distinguish pass from fail in tests. Telemetry exposing violations is needed so that slow loggers delaying the loop are visible in both testing and operations.
- Level: Recommended
- Verification: Test: Inject a test logger that sleeps for 2× the threshold per call and trigger N logs; the counter increments by N and the notification hook is called N times. With a logger sleeping for 0.5× the threshold, the counter stays 0 and the hook is never called. Run the same test for trace hooks.
- Related: `REQ-OBS-07`, `ADR-012`, `PV-12`, `runtime.md` (`RT`)
- New work

#### REQ-OBS-09 Rate Limiting of Warning Logs Triggered by Remote Input

- Requirement: The runtime and protocol layers must not emit warnings of the same kind exceeding a configured rate per connection or per listener, and must include the count of suppressed warnings in the next emitted record of that kind.
- Rate Limit: 1 per second per connection/listener per warning kind (provisional value without empirical basis). Confirmation method: finalize by measuring log volume under load tests mixing warning-inducing inputs in the test plan (Security Plan `SC-70`). The rate must be configurable as a runtime option.
- Evidence: CWE-770 is "Allocation of Resources Without Limits or Throttling" `[R8-C131]`. `ADR-012` Item 2 applies rate limiting to warnings of the same kind.
- Judgment: If a remote peer repeatedly sends warning-inducing input, log volume, logger CPU usage, and log storage grow proportionally with peer send rate. Because this is a resource expandable without bound by remote input, it falls under `REQ-SEC-04`'s principle (all limits are finite, evidence `R8-C131`) and is therefore classified as Mandatory under "defense against known attacks" in Section 3 of the conventions. Moreover, because `REQ-OBS-07` invokes the logger on the loop thread, unbounded logging allows one connection to stall other connections on the same loop (`REQ-OBS-08` surfaces that delay).
- Level: Mandatory
- Verification: Test: On a runtime with an injected clock (`REQ-TST-01`), feed 1,000 warning-inducing inputs on a single connection within 1 second. Exactly 1 warning record of that kind passes; 2 or more fails. Advance the clock past 1 second and feed 1 more identical input; 1 record is emitted containing suppressed count `999` (missing or different count fails). Feeding the same input across two connections emits 1 record per connection (verifies per-connection accounting). Repeat for listener-level warnings (e.g., accept rejection). Control: Triggering two different warning kinds within the same second emits both.
- Related: `SC-70`, `ADR-012` (Item 2), `REQ-SEC-04`, `REQ-OBS-07`, `REQ-OBS-08`, `REQ-TST-01`, `plan/security/security-plan.md` Section 2.6
- New work

#### REQ-OBS-10 Telemetry for In-Flight Name Resolutions

- Requirement: The execution environment must expose the count of in-flight name resolutions and the elapsed time of the oldest one in its telemetry snapshot.
- Evidence: libuv invokes `getaddrinfo(3)` synchronously on a worker thread `[R5-C100]`. Direct statements about its blocking nature appear only in asio source comments `[R5-C105]`. The design notes that in-flight `getaddrinfo` cannot be cancelled, so connection-attempt deadlines and cancellations release only the caller while the worker remains blocked until the OS resolver's timeout (`ADR-008` Option A, Item 5). If remote input chooses slow-resolving names, all workers become occupied and the queue fills up (Second Verification `V2-D-01`, Ruling J9, `TH-12`).
- Judgment: Looking only at caller-side outcomes (deadline expiration, cancellation) hides the blocked-worker state. Exposing in-flight count and oldest elapsed time allows operators to observe worker saturation before the queue fills. Reason for Recommended level: this requirement provides visibility rather than blocking the threat; mitigation (resolution queue cap, connection-attempt deadline) is owned by `REQ-SEC-04` (Row 39, Row 20).
- Level: Recommended
- Verification: Test: Inject a fake clock (`REQ-TST-01`) and replace the resolver function called by workers with a test resolver that blocks until signaled.
  - Start 3 resolutions at times `0`, `1 s`, and `2 s`, then advance the clock to `5 s`. The snapshot must report in-flight count `3` and oldest elapsed time `5 s`.
  - Complete all three caller-side operations via deadline expiration or cancellation. Afterward, in-flight count must remain `3`, and advancing the clock by `1 s` must report oldest elapsed time `6 s`. This is the key pass criterion; dropping to `0` on caller completion fails.
  - Release the oldest resolution (started at `0`); in-flight count becomes `2` and oldest elapsed time becomes `5 s` (relative to the `1 s` resolution). Releasing all brings in-flight count to `0`.
  - In-flight count never exceeds the worker count. Additional resolutions arriving when all workers are blocked appear in the pending-resolution queue count.
- Related: `REQ-IO-20`, `REQ-SEC-04` (Row 39 resolution queue, Row 20 connect deadline), `TH-12`, `ADR-008` (Item 5), `ADR-012` (Item 3, snapshot fields), `REQ-OBS-05`, Ruling J9
- New work

---

## 3. Assumptions

Verification tasks are listed as WBS candidates for `plan/execution/wbs.md`; IDs are assigned when authoring the WBS.

| ID | Assumption | Impact if False | Verification Task (WBS Candidate) |
|----|------------|-----------------|-----------------------------------|
| `ASM-60` | Windows is confirmed as Tier-1 support (including test execution; `scope.md` D4 recommendation) | Levels and scopes of `REQ-BLD-01`, `REQ-BLD-04`, and `REQ-BLD-07` change. Build-only support lowers Windows test cost but leaves `GAP-BLD-01` open | Obtain user decision D4 |
| `ASM-61` | A dynamic race/leak detection substitute for TSan can be found on Windows | Otherwise, concurrency defects in Windows-only code are caught only by review and static analysis; isolation under `REQ-BLD-04` becomes the sole mitigation | Add Windows dynamic analysis tools (e.g., unresearched Application Verifier) as claims in the research doc and verify |
| `ASM-62` | IPv6 loopback (`::1`) is usable on CI runners | IPv6 paths (`IO` domain) cannot be tested in CI. A 2020 issue reported lack of external IPv6 connectivity on runners; current status is unverified `[R9-C82]` | Run a probe job attempting `::1` bind and connect on each runner OS |
| `ASM-63` | If the runtime selects a Linux `io_uring` backend, CI runners allow it | If `kernel.io_uring_disabled` is `1` or `2`, `io_uring_setup()` returns `-EPERM` `[R9-C83]`, preventing CI testing of `io_uring` paths | Run a probe job reading the sysctl value and kernel version on runners; withdraw if runtime design does not adopt `io_uring` |
| `ASM-64` | Static library is the default distribution form, and it is unknown whether any consumer or packager uses shared libraries | If shared-library consumers exist, `REQ-BLD-06` applies from the outset. Existing default is `BUILD_SHARED_LIBS OFF` `[R2-C107]` | Check vcpkg port triplet settings and link forms of the 7 downstream consumers |
| `ASM-65` | The new repository will not initially meet OSS-Fuzz onboarding requirements | OSS-Fuzz requires a "significant user base and/or be critical to the global IT infrastructure" `[R9-C17]`. If eligible, OSS-Fuzz and CIFuzz can be used, changing Section 4 Decision 7 | Review eligibility once public visibility (D1 and repo visibility) is decided |
| `ASM-66` | Maintainers of this library are neither CRA manufacturers/stewards nor FDA 524B manufacturers; regulatory obligations fall on consumers (PACS device manufacturers) | If directly obligated, `REQ-BLD-18`, `REQ-BLD-22`, and `REQ-BLD-23` become Mandatory, and CRA Article 14 reporting deadlines (24h, 72h) `[R10-C59]` enter as process requirements. Medical devices may be excluded from CRA `[R10-C57]` | User decision D6 and legal review (outside the scope of this plan) |
| `ASM-67` | Whether CISA Bad Practices (1) applicability conditions (critical infrastructure/NCF use, "readily available" safe alternatives) apply to this library is undecided | If applicable, a new C++ implementation directly conflicts with the guidance, raising risk severity (guidance is non-binding `[R10-C22]`) | Obtain user judgment in the risk register (`plan/execution/risks.md`) |
| `ASM-68` | No HTTP/2 client conformance tool exists outside the research scope, or existing ones are impractical to use | If a usable tool exists, custom harness work under Section 4 Decision 8 decreases | Add HTTP/2 client test tools as claims in research doc (R9) and verify |
| `ASM-69` | Sanitizers, coverage, TSA, and `clang-tidy` work properly on C++20 coroutine code | If the runtime uses coroutines, false positives/negatives may arise. R9 did not research this (R9 Section 4.1 Item 13). TSA does not support `std::function` `[R9-C60]` | Run each tool on a small coroutine prototype; withdraw if the runtime does not use coroutines |
| `ASM-70` | CI budget for the new repository can sustain 3 sanitizers, fuzzing, and a 3-OS matrix on every PR | Standard runners on private repos have lower specs (Linux/Windows 2 CPU / 8 GB) and bill minutes `[R9-C80]`. TSan is 5×–15× slower `[R9-C06]`. If budget is exceeded, some jobs must move to scheduled runs and `REQ-BLD-02`'s per-PR blocking scope must shrink | After deciding repo visibility, measure per-job runtime and billable minutes per PR in Phase 1. Pass criterion: projected monthly cost <= user-defined budget cap. Because a cap is a budget decision rather than a measurable value, no provisional value is set; escalate to user decision (Section 5.4 Item 2) |
| `ASM-71` | OpenSSL, `thread_system`, and `common_system` can be built with TSan instrumentation flags via vcpkg or source builds | If not, `REQ-TST-14` cannot be met and TSan runs will retain false positives or missed races `[R9-C07]` | Demonstrate building all three dependencies in the TSan configuration |
| `ASM-72` | Performance measurements on GitHub-hosted runners are stable enough for within-run relative comparisons | Noise on hosted runners was not verified in research (`R9-C58` noted no statement found). If too noisy, `REQ-TST-19` comparisons must move to other runners, while self-hosted runners are discouraged on public repos `[R10-C37]` | Measure the same commit multiple times and record inter-run variance |
| `ASM-73` | Conformance tools for in-scope protocols (h2spec, Autobahn, tlsfuzzer) can run on CI runners | The Autobahn image is pinned to Python 2.7 and OpenSSL 1.1.1w `[R9-C44]`, and h2spec docs reference RFC 7540 with unknown RFC 9113 coverage `[R9-C45]`. If tools fail to run or diverge from current RFCs, `REQ-TST-11` verification must be adjusted per tool | Demonstrate running each tool on CI runners against the existing or a reference implementation |
| `ASM-74` | The chosen SCA tool recognizes C/C++ dependencies installed via vcpkg | OSV-Scanner's supported list does not include vcpkg `[R10-C36]`. Otherwise `REQ-BLD-21` will miss dependencies | Cross-check the dependency inventory against the scanner's component list (same task as `REQ-BLD-21` verification) |
| `ASM-75` | No external conformance tool for HTTP/1.1 clients (and HTTP/1.1 servers if J-1 opens) or TLS clients exists outside the research scope, or existing ones are impractical. Among researched tools, h2spec and tlsfuzzer test servers only `[R9-C45]`, `[R9-C49]` | Testing solely with in-house harnesses and scripted peers risks shared misinterpretation of RFCs when the same authors write both implementation and test; those misunderstandings pass tests. MUST-list cross-checks (`PV-32`) catch omissions but not misinterpretations. A usable external tool reduces `REQ-TST-11` harness effort and lowers this risk | Add HTTP/1.1 client/server and TLS client conformance/interoperability tools as claims in research doc (R9) and verify (research-supplement task in detailed plan) |

---

## 4. Decisions Handed Off to Architecture Design

ADR numbers are assigned in `plan/architecture/adr/`. "Hard to reverse" markings follow Section 6 Item 4 of the conventions.

| # | Decision | Options | Constraining Requirements and Facts |
|---|----------|---------|-------------------------------------|
| 1 | Whether and how to adopt Deterministic Simulation Testing (DST) | (a) FoundationDB-style: design all non-deterministic components to be replaceable. (b) Run unmodified software under a deterministic hypervisor (Antithesis, commercial) `[R9-C27]` (`[Secondary]`). (c) No DST; seeded deterministic unit/integration tests only | (a) requires building the entire system and dependencies on that premise and is described as generally impractical for "systems already in production" `[R9-C28]` (`[Secondary]`). Because this is a greenfield build, (a) is viable, provided `REQ-TST-01`–`04` seams are included from the start; `thread_system` threads and time also become replacement targets. Lacking seams does not preclude DST via (b) |
| 2 | Clock source injection mechanism (hard to reverse: may surface in public API or ABI) | (a) Template parameter (compile-time). (b) Virtual interface (runtime injection). (c) Link-time substitution | `REQ-TST-01` (per-instance injection), `REQ-TST-07` (no global state: (c) is process-global). Decide jointly with timer design in `runtime.md` |
| 3 | Position and model of socket layer abstraction (hard to reverse) | (a) Below OS multiplexing backend (syscall level). (b) Above backend (completion-event level). Whether readiness-notification or completion model is the abstraction baseline | `REQ-TST-02` (in-memory replacement), `REQ-TST-08` (Nth-call fault injection). (a) also tests real backend code but may require per-backend memory implementations. Decide jointly with `runtime.md` (`IO`) |
| 4 | Scope of synchronization wrappers and static lock analysis | (a) Wrap all locks with TSA-annotated wrappers. (b) Extend to representing event-loop thread affinity as a capability `[R9-C59]`. (c) Wrappers only, without TSA | `REQ-TST-05`. TSA is Clang-only and does not support `std::function` `[R9-C59]`, `[R9-C60]`. Callback-heavy designs will have blind spots |
| 5 | Distribution form and ABI policy (hard to reverse) | (a) Static only. (b) Shared only. (c) Both. (d) Increase header-only share | (b)/(c) trigger mandatory `REQ-BLD-06` and shared-object ABI management. (d) shifts hardening macros and compiler flags to consumer translation units, increasing the weight of `REQ-BLD-09` and `REQ-BLD-10` `[R10-C08]`, `[R10-C71]`. Decide `-z,nodlopen` here as well `[R10-C71]`(b). `ASM-64` |
| 6 | Handling the Windows concurrency-checking gap | (a) Rely on Linux/macOS TSan for shared code and minimize Windows-only code. (b) Adopt Windows-specific dynamic tools (`ASM-61`). (c) Add static analysis and review checklists for Windows-only code | `REQ-BLD-01`, `REQ-BLD-04`. TSan and LSan are unavailable on Windows `[R9-C03]`, `[R9-C06]` |
| 7 | Fuzzing infrastructure | (a) OSS-Fuzz (+CIFuzz). (b) ClusterFuzzLite (PR + batch, corpus repo). (c) Custom workflows | `REQ-TST-06`, `REQ-BLD-17`. (a) has onboarding criteria `[R9-C17]` (`ASM-65`). Batch duration is bounded by 6h on hosted runners and 5d on self-hosted runners `[R9-C81]`. Scorecard Fuzzing checks detect OSS-Fuzz, ClusterFuzzLite, etc., and other setups may score lower `[R10-C30]` |
| 8 | How to verify HTTP/2 client conformance | (a) Cross-interoperability tests against other HTTP/2 server implementations. (b) Custom scripted server peer sending frames (using `REQ-TST-06` client entry point). (c) Defer HTTP/2 client from scope (D2) | `GAP-TST-08`, `REQ-TST-06`, `REQ-TST-11`. h2spec tests servers only `[R9-C45]`. gRPC interop tests cover clients at the gRPC semantic layer `[R9-C52]`. `ASM-68` |
| 9 | Where performance measurements run | (a) Within-run relative comparison on GitHub-hosted runners. (b) Self-hosted runners. (c) Manual runs on dedicated off-CI machines | `REQ-TST-17`–`19`, `REQ-BLD-15`. `github-action-benchmark` supports self-hosted runners `[R9-C58]`, but GitHub guidance says "almost never" use self-hosted runners on public repos `[R10-C37]`. `ASM-72` |
| 10 | Target build provenance level and signing method | SLSA Build: (a) L2, (b) L3. Signing: (c) Sigstore keyless, (d) signed hash manifest | `REQ-BLD-19`. SLSA designates L3 for "Most software releases" `[R10-C27]`. L2+ is a target choice, not an inherent requirement of SLSA |
| 11 | Observability output path: whether trace/metric exporters live inside the library | (a) Library directly embeds OTLP and other exporters. (b) Library provides hooks and `common_system` interfaces only, leaving exporters to `monitoring_system` or consumers | `REQ-OBS-03`, `REQ-OBS-07`, `REQ-OBS-08` (non-blocking loop), `REQ-OBS-04`, `REQ-OBS-06`. Existing code implemented only 2 of 5 exporters `[R2-C27]`. (a) increases dependencies and attack surface (judgment). Whether to use `common_system` `IMonitor` for metrics output awaits verification of `R3-C90` |

---

## 5. Handoffs to Other Documents and Open Questions

### 5.1 Handoffs to the Test Plan (`plan/test/`)

- Translate the verification methods of every `REQ-TST-*` and `REQ-BLD-*` into test items (`TST-<layer>-nn`). In particular, tests for `REQ-TST-01`, `02`, `04`, `07`, and `10` verify that core seams actually function and belong in Phase 1.
- Regression scenario candidates: existing defect records and suspected defects `R2-C64` (high-frequency send lifetime, cleanup right after connect failure, send during shutdown), `R2-C101` (sample-checked), `R2-C112` (reference to erased element on HTTP limit-exceeded path), `R2-C114` (WebSocket length overflow), `R2-C116` (dangling promise reference after TLS handshake timeout), `R2-C117` (unbounded HTTP/2 receive buffer). All are static inferences without runtime reproductions.
- HTTP/2 client conformance (Section 4 Decision 8) and the Docker/`linux/amd64` requirement of QUIC Interop Runner `[R9-C47]`.
- Flaky test policy: retry only keyword-tagged tests and log seeds `[R9-C76]`; quarantine flaky tests and file issues `[R9-C85]`. Policy values are set by the test plan.
- Test asset migration: existing `tests/support/` peers sit on top of asio `[R2-C56]`, `[R2-C57]`. Options: (a) Keep asio as a test-only dependency; if chosen, the zero-asio inspection (`TST-BLD-01`) must explicitly scope itself to production and installed artifacts only. (b) Rewrite peers on top of the in-memory socket layer (`REQ-TST-02`) or this module's public API. Judgment: (b) is recommended. Peers relying on a separate I/O runtime cannot participate in step-driven (`REQ-TST-04`) or simulated tests, and mixing two runtimes' threads in one test process clouds `REQ-TST-07` thread-count assertions. The decision task is handed off to Phase 0 of the detailed plan (Second Verification `V2-E-09`).
- Performance: Measure the existing `network_system` baseline first using the `REQ-TST-17`–`19` harness (Phase 0 task, same harness and same runner). Both a comparison task against the new module and an allowable regression margin are required. Because no evidence determines the margin, it is escalated to a user decision (Section 5.4 Item 9). Tasks are handed off to the detailed plan (Second Verification `V2-E-10`). No absolute numeric targets are set.
- Coverage target percentage and whether to use MC/DC. Tension between 100% MC/DC and fuzzing resilience has been reported `[R9-C74]`.
- Baseline scenario selection for torture tests (`REQ-TST-08`).

### 5.2 Handoffs to the Security Plan (`plan/security/`) and Risk Register

- Details of data prohibited from logs (private keys, session keys and tickets, PSKs, authorization headers, payload bytes, etc.) and redaction points. This document covers only sink wiring under `REQ-OBS-01`.
- Cryptographic RNG source (excluded from `REQ-TST-03`).
- CVD policy response timelines, default embargo duration, and CNA workflow (`REQ-BLD-22`); finalized in Security Plan Section 6.1.
- Risk candidate: "New C++ implementation may conflict with CISA Bad Practices (1)" `[R10-C22]`. Non-binding guidance with applicability conditions (`ASM-67`). Mitigations are the controls referenced by `REQ-BLD-24`.
- Risk candidate: "No dynamic means to detect concurrency defects in Windows-only code" (`GAP-BLD-02`, `ASM-61`).
- Risk candidate: "Gap in HTTP/2 client conformance verification tooling" (`GAP-TST-08`).
- Threat model documentation and absence of a threat model in `SECURITY.md` `[R2-C95]` belong to the security plan.
- Register the threat of test hooks entering production builds (`R2-C108` family, including RNG overrides) and link `REQ-TST-09` inspections as controls (Second Verification `V2-D-07`, `V2-D-08`).
- Risk candidates (security plan decides whether to record as accepted risks, `V2-D-18`): no reproducible-build requirement (Section 5.4 Item 6), unverified MSVC binary inspection method (`REQ-BLD-07`), and Windows ASan not serving as a blocking gate (`REQ-BLD-02`).
- Inventory of checks omitted depending on build type (`V2-D-10`) belongs to the security plan. Among requirements in this document, `REQ-BLD-09` (standard library hardening) varies by build type and requires testing both on and off states.

### 5.3 Touchpoints with Other Requirements Documents

| Document | Touchpoints |
|----------|-------------|
| `runtime.md` (`RT`, `IO`, `TMR`, `BUF`) | Clock injection point and timers (`REQ-TST-01`, Decision 2). Socket layer position and model (`REQ-TST-02`, Decision 3). Step-driven mode and threading model (`REQ-TST-04`). Synchronization wrapper (`REQ-TST-05`). Because `thread_system` `thread_context`'s default constructor queries the global logger registry `[R3-C61]`, whether the runtime explicitly passes a context when using `thread_system` (`REQ-TST-07`, `REQ-OBS-01`). Another global path in `thread_system` (global logger call in `thread_base`, observed in source by Second Verification `V2-A-04`) has no research claim yet; add here after supplementing R3, and document the judgment that this module never hits that path in design (`ADR-009`). `io_uring` adoption (`ASM-63`). Execution thread for observability calls and logger call telemetry (`REQ-OBS-03`, `REQ-OBS-08`). Backpressure limit counters (`REQ-OBS-05`). |
| `api-migration.md` (`API`, `MIG`) | Actual bound address query API (`REQ-TST-10`) and reflecting bind address `[R2-C110]`. Exclusion of test hooks from public headers and installed packages (`REQ-TST-09`). Package/target names and install self-containment (`REQ-BLD-13`, `R4-C88`). Single version source (`REQ-BLD-20`). Distribution form and ABI policy (Decision 5). Error types invariant across build options (`REQ-BLD-11`). |
| `tls-protocol-security.md` (`TLS`, `PRT`, `SEC`) | Minimum OpenSSL version value (`REQ-BLD-12`, D3). Limit inventory and counter mapping (`REQ-OBS-05`). In-scope protocol list determines fuzz target and harness lists (`REQ-TST-06`, `REQ-TST-11`). TLS backend call fault-injection points (`REQ-TST-08`). Cryptographic RNG. |

### 5.4 Open Questions

1. (Confirmed, 2026-12-07) `scope.md` D4 (Tier-1 Windows support) and D6 (`pacs_system` SOUP change procedure/evidence mandatory; maintainers are "not manufacturers") are confirmed. `ASM-60`, `ASM-66`.
2. Will the new repository be public? CI cost (`ASM-70`), OSS-Fuzz eligibility (`ASM-65`), and self-hosted runner policy (Decision 9) depend on this. If private, the user must set a monthly CI budget cap (billable minutes) to evaluate `ASM-70`.
3. Do any consumers use this library as a shared library (`ASM-64`)?
4. Will the runtime use C++20 coroutines? If so, tool compatibility verification (`ASM-69`) must precede Phase 1.
5. `common_system` `IMonitor` (`R3-C90`) was not cross-checked during verification; it must be cross-checked before adopting it as the metrics output interface (Decision 11).
6. Reproducible builds were omitted as a requirement due to lack of research evidence; revisit after supplementing research.
7. (Resolved) The TLS client MUST inventory is produced by TLS design `PV-36` (`tls-and-protocols.md` Sections 12 and 19.10). Its scope covers RFC MUST clauses cited by `REQ-TLS-nn` that depend on how this library uses OpenSSL, marking OpenSSL-owned MUSTs separately. `REQ-TST-11` uses this inventory (`ASM-75`).
8. Supplemental research on ABI comparison tools is needed (research-supplement task in the detailed plan). `ADR-046` delegates tool selection to the test plan, but R9 contains no factual claims on ABI comparison tools. Requirements in this document do not assume any specific ABI comparison tool.
9. (Confirmed, 2026-12-07) The allowable performance regression margin relative to the legacy module (throughput, latency percentiles, memory) is user-confirmed as **equal or better (0% regression allowed)**. Any regression against the baseline in the `REQ-TST-19` and `WBS-5.23` comparison blocks the cutover gate (`migration.md` Section 4.1 Condition 9).

---

## Revision History

| Date | Changed Requirement | Before | After | Reason |
|------|---------------------|--------|-------|--------|
| 2026-12-06 | `REQ-OBS-03`, `REQ-OBS-07` (new), `REQ-OBS-08` (new) | `REQ-OBS-03`: Logging, metrics, and event publication must not synchronously execute subscriber code on I/O threads; verified by one timer-delay test with a slow subscriber | `REQ-OBS-03` narrowed to forbidding synchronous execution of metric/event subscribers (existing test retained). `REQ-OBS-07`: document non-blocking contract for loop-thread `ILogger` and trace hooks in public docs (inspection). `REQ-OBS-08`: measure call duration and expose threshold breaches (provisional `1 ms`, finalized via `PV-12`) via counter and hook (tested with loggers above/below threshold). All three Recommended. Total requirements 49 → 51 | `runtime-architecture.md` Section 14.1 Item 6. `ADR-012` calls loggers directly on the loop thread by contract; telemetry was added because a contract alone cannot distinguish pass/fail. Initially bundled into `REQ-OBS-03`, then split into three per Convention Section 3 (one requirement per sentence) |
| 2026-12-06 | `REQ-TST-07` | `ADR-003` not listed in Related; verification lacked releasing final reference from a callback | Requirement text unchanged ("all joined", no exceptions). Added `ADR-003` to Related. Added verification test: releasing final component and runtime references inside a callback leaves 0 lingering threads just before `main` returns and zero sanitizer reports during shutdown | `runtime-architecture.md` Section 14.1 Item 4. The detach exception proposed by design was rejected (team-lead ruling); design is to be fixed, so that path was added to verification |
| 2026-12-06 | `REQ-TST-07` | Thread-count measurement point was "after instance shutdown", and self-cleanup test was "just before `main` returns" | Changed both measurement points to "after destroying the execution environment from an external thread" and aligned baseline to "before creating the runtime and execution environment". Requirement text ("all joined", no exceptions) unchanged | `runtime-architecture.md` Section 14.1 Item 4 and Section 3.1.1, `ADR-003` Item 5 revision. Detach was eliminated; threads are owned by the external execution environment and joined on its destruction |
| 2026-12-06 | `REQ-OBS-09` (new) | No requirement for rate-limiting warning logs triggered by remote input | Do not log warnings of the same kind above a configured rate per connection/listener (provisional 1/s, finalized via load-test log volume), and report suppressed count on the next record. Mandatory (judgment: resource expandable without bound by remote input, falling under `REQ-SEC-04` and `R8-C131`). Verified by emitted count and suppressed count under repeated input. OBS count 8 → 9, total 51 → 52 | `security-plan.md` Section 10.1 R-6. Control `SC-70` (Section 2.6) and `ADR-012` Item 2 lacked a corresponding requirement and verification line |
| 2026-12-06 | `REQ-BLD-22` | Binding Status line said timelines "will be set by the security plan"; Related listed `plan/security/`; verification had no timeline cross-check | Requirement text unchanged (no numeric values). Updated Binding Status to "set by Security Plan Section 6.1", Related to `security-plan.md` Section 6.1, added inspection confirming `SECURITY.md` timelines match Section 6.1, and noted "set by Section 6.1" in Section 5.2 | `security-plan.md` Section 10.1 R-7 |
| 2026-12-06 | Section 5.4 Item 6 (new) | No mention of reproducible builds | Added open question noting reproducible builds were omitted for lack of research evidence and will be revisited after supplemental research; no requirement added | `security-plan.md` Section 10.1 R-8 |
| 2026-12-06 | `REQ-TST-11`, `ASM-75` (new), Section 5.4 Item 7 (new) | Requirement: harnesses "for every in-scope protocol"; verification ran h2spec, both Autobahn modes, and tlsfuzzer together | Requirement: "for every protocol in scope at each phase". Split verification by phase (Phase 1 Autobahn/tlsfuzzer, J-2 h2spec, J-3 QUIC Runner). Roles lacking tools (HTTP/1.1 client, TLS client, J-1 HTTP/1.1 server) use in-house harnesses and MUST-list cross-checks (`PV-32` for HTTP/1.1), failing on any untested MUST. Logged missing tools as `ASM-75` and TLS client MUST-list source as Open Question 7. Level remains Mandatory | `test-plan.md` Section 12 R-5. h2spec has no target before J-2, and both client roles lack tools in research; J-1 HTTP/1.1 server also lacked a tool in R9 and was grouped in |
| 2026-12-06 | `REQ-TST-10` | Parallel server count "`32` is provisional, to be set by test plan" | Kept `32` as provisional; specified confirmation method as reading per-runner ephemeral port ranges in runner probe job `K-19`, noting ephemeral port ranges have no factual claim in research | `test-plan.md` Section 12 R-18 |
| 2026-12-06 | Section 5.4 Item 8 (new) | No mention of ABI comparison tools | Added item noting supplemental research is needed on ABI comparison tools; no "verification needed" marker added since this document's requirements assume no specific tool | `test-plan.md` Section 12 R-16. `ADR-046` Item 3 delegated tool choice to the test plan, but R9 had no claims |
| 2026-12-06 | `REQ-TST-07` | Both thread tests checked "process thread count equals value before creating runtime and execution environment" | Updated criterion to "execution environment internal thread count is 0 and process thread count equals post-warm-up baseline (`ADR-011` Item 7)". Query method marked needing pre-verification (`PV-15`). Added `ADR-011`, `PV-15`, `REQ-RT-22`/`24`/`26` to Related. Requirement text unchanged | `runtime-architecture.md` Section 14.4 Item 10. Aligned wording with runtime requirements `REQ-RT-22`/`24`/`26` |
| 2026-12-06 | `REQ-TST-11`, Section 5.4 Item 7 | Verification noted TLS client MUST-list source undecided (Section 5.4 Item 7); Item 7 was an open question about missing pre-verification | Updated verification to reference `PV-36` for TLS client and added `PV-36` to Related. Marked Section 5.4 Item 7 as Resolved, citing `PV-36` and its scope (MUSTs depending on how this library uses OpenSSL). Requirement text and level unchanged | TLS design added `PV-36` (`tls-and-protocols.md` Sections 12 and 19.10, Revision 3) |
| 2026-12-06 | `REQ-TST-09` | Requirement: test hooks enabled only by a separate build option and off in default builds/installed packages; Recommended; inspection checked installed package macros and release symbol names for fault-injection functions | Requirement: test hooks (including RNG overrides) exist only in test builds and have zero symbols/definitions in default/Release builds and installed packages. Promoted to Mandatory (non-functional control `R2-C108` and defense against predictable keys). Added zero-symbol inspection, test-build control check, and `INTERFACE_LINK_LIBRARIES`. TST Mandatory 8 → 9, Recommended 10 → 9 | Second Verification `V2-D-07`, Ruling J3 |
| 2026-12-06 | `REQ-TST-07` | No inspection verifying absence of mutable global state | Added writable data-section symbol-table inspection (0 outside allowlist, verified by two demonstration changes). Tooling marked needing verification. Requirement text and level unchanged | Second Verification `V2-C-16` |
| 2026-12-06 | `REQ-BLD-02` | Platforms for blocking sanitizers were unspecified | Added "Applicable Platforms" line: ASan+UBSan and TSan blocking apply to Linux and macOS; Windows ASan is not required as a gate (judgment, `R9-C02`, `R9-C06`). Requirements using ASan as a Windows pass criterion must specify a separate Windows verification method | Second Verification `V2-C-08` |
| 2026-12-06 | `REQ-BLD-07` | Verification: `dumpbin` artifact inspection and build log inspection | Set compile/link command inspection as the pass criterion and marked binary artifact inspection as needing verification due to lack of research claim. Added `SC-71` to Related | Second Verification `V2-D-18`, `V2-C-21`; Security Plan R-14 |
| 2026-12-06 | `ASM-70`, Section 5.4 Item 2 | Verification task had no pass criterion | Added pass criterion: projected monthly cost <= user-defined cap. Because a cap is a budget decision, omitted provisional value and escalated to user decision | Second Verification `V2-E-17` (documented why a user decision was used instead of the recommended provisional value) |
| 2026-12-06 | Sections 5.1, 5.2, 5.3, 5.4 Item 9 (new) | asio test peers were only an open question; baseline was only a WBS candidate; Section 5.2 lacked test-hook threat, risk candidates, and build-type check list; Section 5.3 covered only `thread_context` | Section 5.1: asio peer options and recommendation ((b)), baseline comparison and regression margin. Section 5.2: test-hook threat registration, three risk candidates, build-type check list handoff. Section 5.3: deferred `thread_base` global logger path pending research supplement. Section 5.4 Item 9: regression margin | Second Verification `V2-E-09`, `V2-E-10`, `V2-D-07`, `V2-D-08`, `V2-D-10`, `V2-D-18`, `V2-A-04` |
| 2026-12-06 | `REQ-OBS-10` (new) | No telemetry requirement exposing in-flight name resolutions | Execution environment exposes in-flight resolution count and oldest elapsed time in its snapshot. Recommended (judgment: visibility rather than blocking). Verified with a blocking test resolver confirming count persists after caller completion. OBS 9 → 10, total 52 → 53 | Second Verification `V2-D-01`, Ruling J9; decisions in `ADR-008` Item 5 and `ADR-012` Item 3 (snapshot fields) |
