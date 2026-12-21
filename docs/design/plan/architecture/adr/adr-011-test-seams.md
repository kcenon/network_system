---
doc_id: "NET-ADR-013"
doc_title: "ADR-011 Test Seams: Socket Layer Placement, Step Driving, Deterministic Simulation, and Synchronization Wrappers"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-011 Test Seams: Socket Layer Placement, Step Driving, Deterministic Simulation, and Synchronization Wrappers

- Status: Proposed (2026-12-06, Rev 5)
- Hard to reverse: Yes for socket layer placement (pre-verification before confirmation: `PV-06`); No for the rest.
- Related: `runtime-architecture.md` §8; ADR-001, ADR-002, ADR-007, ADR-008; Test plan decisions 1, 3, 4; `index.md` §3.2 X-04.

## Context

- Legacy tests manipulate `asio` objects directly (`R1-C88`) and rely on real loopback sockets and real wall time (`R2-C57`, `R2-C64`).
- Requirements: a swappable layer for socket and multiplexing syscalls (`REQ-RT-19`); all OS socket calls pass through one socket layer and can be replaced with an in-memory implementation using no OS sockets, verified by checking that test executables linked against the in-memory implementation do not link the OS socket implementation (`REQ-TST-02`); step-wise driving on the calling thread (`REQ-RT-17`, `REQ-TST-04`); injectable time source (`REQ-RT-18`, `REQ-TST-01`, ADR-007); Nth-call failure injection (`REQ-TST-08`); test hooks gated behind a separate build option (`REQ-TST-09`); all synchronization primitives wrapped in one TSA-annotated header (`REQ-TST-05`, X-04).
- The events `REQ-RT-19` requires injecting (`EINTR` `R5-C112`, short writes, spurious readiness `R5-C89`, late events on closed fds `R5-C14`, missing IOCP completion packets `R5-C70`, `R5-C77`, `R5-C78`) differ by backend.
- Precedents: `turmoil-net` provides a simulated socket stack drop-in for `tokio::net` (`R9-C29`); `madsim` mocks all I/O interfaces (`R9-C30`); TigerBeetle VOPR stubs clock, network, and disk (`R9-C26`); FoundationDB supports both production execution and deterministic simulation in one runtime (`R9-C25`). The FoundationDB-style DST approach requires building the entire system and its dependencies on that premise (`R9-C28`, `[secondary]`).
- TSA is static analysis with zero runtime cost (`R9-C59`), Clang-only, and does not support `std::function` or member function pointers (`R9-C60`). `tokio` swaps synchronization primitives from a single module to plug in `loom` (`R9-C33`).
- Test document Decision 3: whether to place the socket layer (a) below the backend (syscall level) or (b) above the backend (completion-event level), and which model serves as the abstraction baseline.

## Options (Socket Layer Placement)

### (a) Single layer below the backend: syscall seam
- Gained: Tests real backend code and injects `REQ-RT-19` events accurately.
- Lost: The in-memory implementation must emulate `epoll`, `kqueue`, and IOCP semantics separately; protocol tests behave differently per platform.

### (b) Single layer above the backend: completion-event backend interface
- Gained: A single in-memory implementation (simulation backend) runs protocol tests identically across all platforms. Fits deterministic simulation.
- Lost: Cannot test real backend code (drain rules, IOCP packet rules, platform pitfalls).

### (c) Both layers
- Gained: Achieves both (a) and (b), each serving a distinct purpose.
- Lost: Two indirection layers and two interfaces to maintain.

## Decision

### 1. Socket Layer: (c) Both Layers
- **Lower layer `sys_api` (syscall seam).** Collects all OS calls invoked by the runtime per platform (socket creation, accept, connect, read/write, close, `epoll_ctl`/`epoll_wait`, `kevent`, `WSARecv`/`WSASend`/`AcceptEx`/`ConnectEx`/`CancelIoEx`/`GetQueuedCompletionStatusEx`, `getaddrinfo`, etc.) into a single function table. OS randomness calls are excluded from this table (see below, Rev 5). The default implementation forwards directly to the OS. Test builds provide a decorator wrapping this table to inject `EINTR`, `EAGAIN`, short writes, errors, spurious readiness, missing packets, and Nth-call failures (`REQ-RT-19`, `REQ-TST-08`). This layer tests real backends and the platform socket layer against real sockets.
- **OS randomness calls are outside `sys_api` (Rev 5, Judgment J3).** Rev 4 placed these calls in `sys_api`, but that conflicted with security controls (`SC-49`, `SC-63`, `TST-BLD-15`) and was reverted.
  - OS randomness calls (`getrandom`, `arc4random_buf`, `BCryptGenRandom`) reside exclusively in a single `crypto_random` implementation file (ADR-027 §3-1). They are neither placed in the production `sys_api` table nor exposed as runtime-mutable function pointers.
  - Failure injection (`TST-FLT-13`) uses a test-build-only seam: the test-support target swaps in a test-only translation unit at link time in place of the translation unit containing `crypto_random`'s OS calls. The test translation unit can return errors and short reads. Because `arc4random_buf` never reports failure from the OS, injection on that platform means "the test translation unit returns an error" and is used solely to exercise caller error paths.
  - Artifact verification (`TST-BLD-16` series in the test plan) confirms that symbols from the test translation unit are absent from production builds and installed artifacts.
- **Upper layer `io_backend` (backend interface).** The completion-model interface from ADR-001, with four implementations: `epoll`, `kqueue`, IOCP, and the **simulation backend**. The simulation backend emulates connections, send/receive, latency, disconnects, resets, and partial writes in memory without OS sockets, using a seeded PRNG to determine event ordering (`REQ-TST-02`).
- **What the simulation backend can inject (Rev 3).** Required so TLS and protocol tests can run real OpenSSL on top of the simulation backend:
  - Arbitrary chunk boundaries: seed-determined sizes, including 1-byte chunks.
  - Transport EOF: half-close in one direction only.
  - RST.
  - Latency: integrated with the fake clock.
  - Peer not reading: emulates a zero peer receive window, used for send-count upper-bound testing (`PV-13`).
  - Identical seed produces identical event order.
- **Link separation.** The runtime core target does not include OS backends. OS backends and default backend selection reside in a separate target. Test executables built with the simulation backend do not link the OS backend target (link-map verification for `REQ-TST-02`).
- Rationale: `REQ-RT-19` requires testing platform pitfalls in real backends, while `REQ-TST-02` requires platform-independent in-memory sockets. A single layer cannot satisfy both (judgment).

### 2. Step Driving
- The loop provides `run_once(time_limit)` (one iteration), `run_until_idle()` (until no posted tasks, expired timers, or ready completions remain), and `run()` (until stopped) (ADR-002 §2). In caller-driven mode, the runtime creates zero threads ("0 library-created threads" in `REQ-TST-04`).

### 3. Scope of Deterministic Simulation
- Adopt Test Decision 1 Option (a) (FoundationDB-style) **scoped to the runtime core and protocol layers**. All sources of non-determinism are injectable: backend (simulation backend), clock (ADR-007), non-cryptographic randomness (`REQ-TST-03`, seed source in runtime options), resolver (fake resolver from ADR-008), and loop driving (caller-driven, single loop).
- Under this combination, the same seed and same inputs produce identical callback-order traces (`REQ-RT-17`, `REQ-TST-04` verification).
- Out of scope: multi-loop (N ≥ 2) configurations, `thread_system` pools, and real OS backends. These are covered by TSan, stress tests, and `sys_api` injection tests. Judgment: Making multi-threaded interleaving deterministic would require replacing `thread_system` and the OS scheduler, which is out of scope (the "entire dependency stack" condition in `R9-C28`, used only as supporting context since it is `[secondary]`).

### 4. Synchronization Wrappers and Static Lock Analysis (X-04, Test Decision 4)
- Adopt both (a) and (b) of Test Decision 4:
  - (a) All runtime mutexes, lock guards, and condition variables use types from a single wrapper header annotated with Clang TSA attributes (`CAPABILITY`, `GUARDED_BY`, `ACQUIRE`/`RELEASE`, etc.) (`REQ-TST-05`).
  - (b) Represent "running on this loop thread" as a capability. Loop-owned data (slot table, connection state, timer heap) is annotated as guarded by that capability, and loop entry points assert it via `ASSERT_CAPABILITY`. In debug builds, this assertion checks the current thread against the loop-owning thread at runtime.
- Limitations: TSA does not cross callback boundaries (function objects) (`R9-C60`); debug-build runtime assertions cover those boundaries. Annotations have no effect on GCC and MSVC builds.
- The wrapper also provides the hook point for plugging in a schedule explorer in test builds (like `tokio`'s `loom` approach, `R9-C33`); no specific tool is selected now.

### 5. Separation of Test Hooks
- `sys_api` injection decorators, the simulation backend, and internal state inspection live exclusively in a separate target enabled by a separate build option; they are excluded from default builds and installed packages (`REQ-TST-09`).
- The `sys_api` table is a constant object fixed at runtime instance creation; there is no mutable global pointer. The constructor argument that swaps in a decorated table exists only in headers of the test-support target, so no code in a production process can alter the table (Rev 5, V2-D-07).
- The randomness test seam is a link-time swappable translation unit (§1, Rev 5).
- Clock and resolver injection slots are also operational features, so they live in the default build's runtime options (ADR-007, ADR-008); fake implementations live in the test target.

### 6. Observation Points
- The runtime exposes metrics readable by tests: per-connection pending send bytes, receive-paused flag, pending operation count, per-loop post-queue length, pending resolution count, and limit counters (ADR-006 §7, ADR-012). Used to verify `REQ-RT-09` (0 pending operations after stop), `REQ-BUF-05`, `REQ-BUF-07`, and `REQ-BUF-09`.

### 7. Thread Count Inspection (Rev 4, Test Plan §12 R-17)

Tests for `REQ-RT-22`–`REQ-RT-24` and `REQ-TST-07` verify that "no threads remain after execution environment destruction." Two mechanisms are used together:

- **(A) Internal counter.** The execution environment increments a counter when creating any of its threads (loop worker, pool worker, reaper thread) and decrements it when `join` finishes. Exposed via metrics inspection (§6, ADR-012) and present in default builds. Must be 0 after destruction returns. For execution environments handed to a reap list, their counters must be 0 after the reaping execution environment's destruction returns (ADR-009 §3-10 I4).
  - Limitation: Cannot catch threads unknown to the runtime (e.g., extra threads created inside `thread_system`, OS resolver/socket API threads, or user executor threads), nor bugs in the counter itself (decrementing without joining).
- **(B) Process thread-count query seam.** Exists only in the test-support target (§5, not installed): a single function returning "current thread count of this process." Platform methods are not in the research; candidates below all **require verification** (`PV-15`):
  - Linux: entry count in `/proc/self/task`, or the `Threads` line in `/proc/self/status`.
  - macOS: thread count from Mach `task_threads`.
  - Windows: thread list from `CreateToolhelp32Snapshot` filtered by process ID.
  - Limitation (judgment): The OS or external libraries may spawn background threads inside the process, causing counts to drift and producing false failures (e.g., in tests using real `getaddrinfo`).
- **Pass rule.** A test passes when (A) is 0 and (B) equals the baseline. The baseline is measured by the test harness after one warm-up under the same conditions before the test. If (A) is 0 but (B) differs, inspect the platform thread list and thread names (runtime-assigned names, ADR-009 §2 table) to determine whether the extra thread belongs to the runtime. If not, switch that test to the simulated resolver and record the finding.
- Judgment: Relying on (A) alone misses leaks of threads unknown to the runtime (e.g., an unjoined `thread_system` thread). Relying on (B) alone cannot distinguish leaks from platform noise. Therefore both are kept together.

### 8. Time Source (Rev 4, Test Plan §12 R-3)

- **The runtime never reads the wall clock. Its sole time source is the monotonic clock of `clock_source`** (ADR-007 §6). No wall-clock seam is provided. Judgment: Adding a wall-clock seam would create a place where the runtime could read a clock it must not read.
- Check: 0 calls to wall-clock APIs (`std::chrono::system_clock`, `gettimeofday`, `time`, `clock_gettime(CLOCK_REALTIME)`, `GetSystemTime` family) in runtime code (core, backends, execution environment), enforced mechanically via a banned-call list (`REQ-TMR-04`, test plan `TST-BLD-07`).
- Exceptions exist only outside the runtime:
  - Log timestamps: the runtime does not attach timestamps to log entries; timestamps are added by the injected `ILogger` (ADR-012), so no exception is needed inside the runtime.
  - Metrics snapshots needing a timestamp use `clock_source`'s monotonic time.
  - Wall-clock checks such as TLS certificate validity belong to the TLS layer (TLS library), not covered by the runtime banned-call check; clock injection there is defined by TLS design.

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-RT-19` | Satisfied (`sys_api`) |
| `REQ-TST-02` | Satisfied (simulation backend and link separation) |
| `REQ-RT-17`, `REQ-TST-04` | Satisfied (§2) |
| `REQ-RT-18`, `REQ-TST-01` | Satisfied via ADR-007 |
| `REQ-TST-03` | Satisfied (seed source injection slot); cryptographic randomness is out of scope |
| `REQ-TST-05` | Satisfied (§4); tension at callback boundaries |
| `REQ-TST-08` | Satisfied (`sys_api` decorator). Allocation failure injection and TLS backend call failure injection are outside this layer (handled by a test allocator and TLS design, respectively) |
| `REQ-TST-09` | Satisfied (§5) |
| `REQ-TST-07` | Satisfied (all injections are per-instance); zero-remaining-threads judgment uses the two mechanisms in §7 (Rev 4) |
| `REQ-RT-22`, `REQ-RT-23`, `REQ-RT-24` | Satisfied for test thread-count judgment via §7 (Rev 4) |
| `REQ-TMR-04` | Satisfied (§8, banned-call check and injected-clock-only expiration tests, Rev 4) |

## Consequences (Obligations and Constraints)

1. 0 OS socket or multiplexing calls outside `sys_api` in runtime code (checked using the same mechanism as `REQ-TST-02` and `REQ-IO-05`).
2. 0 direct uses of `std::mutex`, `std::lock_guard`, `std::unique_lock`, or `std::condition_variable` outside the wrapper header in runtime code (checked).
3. TLS and protocol layers build on the runtime's connection abstraction rather than raw sockets so they run unchanged on the simulation backend. Parsers expose pure entry points callable on byte arrays (`REQ-TST-06`).
4. The simulation backend obeys the exact same `io_backend` contract (completions exactly once, on the loop thread) as real backends. One contract test suite runs against all four backends.
5. 0 wall-clock API calls in runtime code (checked, §8, Rev 4).
6. The execution environment exposes its created thread count via metrics; the test-support target provides process thread-count inspection (§7, Rev 4).

## Cost of Reversal

High for socket layer placement: changing `io_backend`'s shape changes all four backends and simulation test assets together. Low for adding entries to `sys_api`.

## Pre-Verification

- `PV-06` Seam prototype. Attach the `sys_api` decorator and simulation backend to `PV-01`'s backend prototype. Verify: (1) an echo test executable built with the simulation backend contains no OS socket functions in its symbol table; (2) injection tests for `REQ-IO-03`, `REQ-IO-05`, `REQ-IO-11`, and `REQ-BUF-03` run via the `sys_api` decorator; (3) two runs with the same seed produce identical callback-order traces; (4) the same contract test suite passes on `epoll`, `kqueue`, IOCP, and the simulation backend. Measure: percentage overhead added by `sys_api` indirection to echo round-trip latency (recorded only).
  - Decision-changing outcomes (Rev 5 added branches for (1)–(3)):
    - (1) fails (OS socket functions remain in test executable): find the call bypassing `sys_api` and move it into the table. If a direct OS call outside the platform socket layer (in a backend or resolver) cannot be moved, revisit "socket layer placement" (the hard-to-reverse part in the header) and consolidate that call inside the platform socket layer.
    - (2) fails (injection tests do not run): if the decorator cannot emulate an OS failure semantic (e.g., whether an IOCP completion packet arrives), move that case's injection to the simulation backend and report the corresponding `REQ-RT-19` row back to the test plan as "verified via simulation only."
    - (3) fails (ordering differs for the same seed): find the uninjected source of non-determinism (beyond clock, resolver, PRNG) and add an injection slot. If none can be isolated, narrow "Scope of Deterministic Reproduction" in `runtime-architecture.md` §8 and notify the test plan.
    - (4) fails: see below.
    - Indirection overhead is recorded only and does not change the decision.
  - Decision-changing outcome for (4): If the contract test suite cannot pass uniformly across all four backends (simulation cannot match the completion model semantics), drop the upper layer and revisit keeping only (a), reversing `REQ-TST-02`'s "OS sockets not linked" verification.

- `PV-13` Measures send counts of TLS and WebSocket connections under simulation-backend injections (chunking, EOF, "peer not reading"). What this ADR verifies is whether §1's injections can drive that test. Details in `runtime-architecture.md` §13.
- `PV-15` Thread-count inspection (Rev 4). Confirm the three platform methods in §7(B) against official documentation and man pages and elevate them to claims in the research document. On each platform, measure: (1) creating and joining one thread increments and decrements the reported count by 1; (2) 1,000 consecutive queries in an idle test process remain constant; (3) whether calling real `getaddrinfo` spawns external threads. Decision-changing outcomes: if (2) fluctuates on a platform, judge that platform using (A) alone and log (B) only; if (3) spawns external threads, run thread-count tests exclusively with the simulated resolver.

## Conditions for Re-evaluation

- When another backend (`io_uring`) is added and the contract test suite must be realigned.
- When the test plan decides deterministic reproduction of multi-loop configurations is required.

## Revision History

- **Rev 3 (2026-12-06).** Incorporated feedback from TLS and protocol design (`tls-and-protocols.md` §15 item 10), adding simulation-backend injection capabilities to §1.
- **Rev 4 (2026-12-06).** Incorporated 2 items returned by the test plan (`plan/test/test-plan.md` §12 R-17, R-3): added §7 (thread-count inspection: internal counter + test-support process thread-count seam and pass rule) and §8 (single `clock_source` time source, no wall-clock seam, banned-call check), along with Consequences 5–6, requirements table updates, and `PV-15`. Previously there was no decision on measuring thread counts or wall-clock handling.
  - Same revision: added OS randomness calls (`getrandom`, `arc4random_buf`, `BCryptGenRandom`) to §1's `sys_api` scope and explained what injection means for `arc4random_buf` (Test Plan §12 R-25, ADR-027 §3-1).
  - Same revision: added `PV-13` to Pre-Verification (traceability matrix §4.1).
- **Rev 5 (2026-12-06).** Addressed findings from second-pass cross-verification (`reviews/v2-plan/`); dispositions recorded in `reviews/v2-plan/dispositions/arch-core.md`. J3, V2-B-03, V2-D-07: removed OS randomness calls from `sys_api` and isolated them in a single `crypto_random` file, with failure injection via a link-time swappable translation unit in test builds; clarified in §5 that `sys_api` is an instance-level constant with no global pointer. Reverted Rev 4's R-25 addition of randomness to `sys_api`.
- **Same day (appended to Rev 5).** Addressed detailed-plan feedback that `PV-06` listed a decision-changing outcome only for (4); added explicit outcomes for failures of (1)–(3).
