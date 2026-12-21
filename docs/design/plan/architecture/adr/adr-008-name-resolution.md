---
doc_id: "NET-ADR-010"
doc_title: "ADR-008 Name Resolution"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-008 Name Resolution

- Status: Proposed (2026-12-06, Revision 5)
- Hard to reverse: No (implementation behind the resolver interface). The resolver injection slot is exposed in public options
- Related: `runtime-architecture.md` §3.9, §7. ADR-003, ADR-006, ADR-009

## Context

- Existing code uses Asio resolver asynchronously in 3 places and synchronously in 8 places, and UDP resolves IPv4 only (`R1-C117`, `R1-C154`). Synchronous resolution blocks the calling thread or loop.
- Prior art: libuv calls `getaddrinfo`/`GetAddrInfoW` synchronously on worker threads on both Unix and Windows (`R5-C100`, `R5-C101`). Asio creates one resolver thread per `io_context` by default (`R5-C102`). libuv's default pool size is 4 (`R6-C28`).
- Other mechanisms: glibc `getaddrinfo_a` (GNU extension, `R5-C103`), Windows `GetAddrInfoExW` async (Windows 8+, cancellable, no documented way to receive completion via IOCP, `R5-C88`), and c-ares (asynchronous stub resolver, `R5-C104`).
- Asio comments directly note that `getaddrinfo` blocks (`R5-C105`).
- RFC 8305 queries AAAA and A concurrently and staggers connection attempts (`R5-C106`, `R5-C107`). Requirement level is Optional (`REQ-IO-23`).
- Requirements: `REQ-IO-20` (resolution does not block the loop or calling thread), `REQ-IO-21` (IPv6), `REQ-IO-22` (try multiple addresses sequentially), `REQ-RT-11`, `REQ-BUF-09`, `REQ-RT-17` (run without a thread pool), `ASM-07` (Windows 8+).

## Options

### A. Blocking `getaddrinfo` on Worker Threads
- Pros: Identical code across all platforms. OS handles system resolver configuration (`hosts` file, etc.).
- Cons: In-flight calls cannot be cancelled; results can only be discarded. Workers remain tied up for the duration of the lookup.

### B. Platform Async APIs (`getaddrinfo_a`, `GetAddrInfoExW`)
- Pros: Eliminates or reduces worker threads. Windows supports cancellation.
- Cons: `getaddrinfo_a` is GNU-only and delivers completion via signals or a new thread (`R5-C103`). macOS equivalents are not in the research corpus. Code diverges per platform.

### C. c-ares
- Pros: Asynchronous and supports concurrent queries (`R5-C104`). Sockets can be registered on the loop without worker threads.
- Cons: Adds a dependency and supply-chain item (SEC). Behavioral parity with the system resolver has not been researched.

### D. Remove Resolution from Scope (Accept Addresses Only)
- Cons: Breaks existing hostname-based APIs (API domain).

## Decision

1. **Resolver interface.** The runtime depends only on a `resolver` interface (host, service, address-family hint → address list or error, single completion callback), injectable at runtime creation. Tests inject a fake resolver (`REQ-RT-17`: run without `thread_system`).
2. **Default implementation is Option A.** Call `getaddrinfo` (`GetAddrInfoW` on Windows) on workers of the `thread_system` `thread_pool` created by the execution environment (ADR-009 Item 1) (same approach as libuv, `R5-C100`, `R5-C101`). Worker count is configurable (≥ 1) with a provisional default of 2. Rationale: sits between Asio's default of 1 (`R5-C102`) and libuv's default of 4 (`R6-C28`); judgment: with 1 worker, a single slow query blocks all others. Finalization: measure consumer connect-initiation frequency. A value of 1 is allowed (legacy-style per-instance execution environment, ADR-041 Item 2), accepting the head-of-line blocking above. The pool is created lazily on first resolution or offload (ADR-009 Item 3-11, Revision 4).
3. **Result delivery.** The worker posts the result to the connection's loop. Completion handling (initiating connect attempts or invoking the error callback) runs on the loop thread. The worker holds a weak reference to the resolution operation object and attempts the operation's completion CAS (ADR-003 Item 8) before posting to the loop; if already completed as cancelled, the result is discarded.
4. **Cancellation and stop.** Closing a connection or stopping a component while resolving completes the resolution operation as cancelled. Any in-flight `getaddrinfo` continues running and discards its result upon return. Component stop and runtime destruction do not wait for it. Execution-environment destruction waits for in-flight `getaddrinfo` because it joins workers (ADR-003 Consequence 5).
5. **Concurrency cap and wait list.** Follow ADR-006 Item 6.
   - **Worker exhaustion (Revision 5, second cross-review V2-D-01).** The connect-attempt deadline (`REQ-SEC-04` row 20 "connection attempt time") and cancellation only release the caller. Workers remain tied up until the in-flight `getaddrinfo` hits the OS resolver's timeout (Items 2 and 4). Therefore, if remote input can select slow-responding hostnames, a number of queries equal to the worker count can stall name resolution for that execution environment, and once the wait list fills, new resolutions fail with "resource exhausted." Execution-environment destruction is delayed by the same duration (ADR-003 Consequence 5).
   - Existing mitigations in the current design: (a) configurable worker count (Item 2); (b) bounded memory via the wait-list cap (ADR-006 Item 6); (c) resolver injection (Item 1), allowing consumers resolving remote-supplied hostnames to inject a timeout-bounded async resolver; (d) observability via the "pending resolution count" metric (ADR-012) showing wait-list buildup.
   - There is no separate dedicated resolver pool. In the default configuration, resolution and user offloading share the same pool (ADR-009 Item 2). If the user supplies an `IExecutor`, offloading moves there and the pool serves resolution only.
   - **Adopted: in-flight resolution instrumentation (main-session ruling).** The execution environment exposes two metrics in the telemetry snapshot (ADR-012 Item 3, `REQ-OBS-10`): the count of workers currently inside `getaddrinfo` (Windows `GetAddrInfoW`), and the elapsed duration of the longest-running in-flight resolution. Operators can see pinned workers via these two values even before the wait list fills.
     - Recording: each worker writes its start timestamp into its own slot immediately before the call and clears it afterward. Snapshot reads the slots and computes the values, adding no lock to the resolution path.
     - Clock: uses the execution environment's monotonic clock. These values are strictly observational and are never used for deadlines or control decisions. Judgment: this does not conflict with the rule that the runtime has a single `clock_source` (ADR-011 Item 8), and avoids depending on the runtime's clock since values must remain available even if a runtime is destroyed first (Item 4).
   - **Candidate, not yet adopted: dedicated resolver pool separation.** Effect is limited to preventing slow resolutions from starving user offloading; it does not prevent exhaustion of resolution itself. Deciding measurement: how much offload task wait latency increases while slow resolutions occupy workers, measured alongside the in-flight resolution count metric above.
   - **Candidate, not yet adopted: per-hostname concurrent resolution cap.** Effect is limited to preventing a single hostname from occupying all workers; ineffective if the OS resolver or DNS server itself is slow. Deciding measurement: how many workers are concurrently occupied by resolutions for a single hostname, measured by adding per-name in-flight counts to the metric above.
   - Detailed planning decides whether measurements for the two candidates belong in pre-verification or operational telemetry. The residual risk (in-flight resolutions cannot be cancelled and tie up workers until the OS resolver timeout) is recorded by the security plan as an accepted risk or unmitigated threat.
6. **Multiple addresses.** When resolution returns multiple addresses, attempt connections sequentially in result order; if one fails, try the next. The connect deadline applies across the entire sequence (`REQ-IO-22`). RFC 8305 behavior (`REQ-IO-23`) is deferred.
7. **Address families.** Resolution, connect, and bind support both IPv4 and IPv6. The runtime address type represents both (`REQ-IO-21`).
8. **Options B and C are deferred.** They can be added behind the resolver interface later. Windows `GetAddrInfoExW` supports cancellation and may be revisited to reduce destruction wait times (assuming `ASM-07` holds).

Rationale:
- Option A uses identical code across all three platforms, follows prior art, and requires the least custom implementation.
- Option C was not chosen because it adds a dependency (SEC supply-chain item) and behavioral differences from the system resolver were not researched.
- The interface in Item 1 is driven by `REQ-RT-17` and test seams (ADR-011).

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-IO-20` | Satisfied (does not block the loop or calling thread) |
| `REQ-IO-21`, `REQ-IO-22` | Satisfied |
| `REQ-OBS-10` | Satisfied (Item 5: in-flight resolution count and longest elapsed time, snapshot fields in ADR-012 Item 3) |
| `REQ-IO-23` | Deferred (optional requirement) |
| `REQ-RT-11` | Satisfied (CAS in Items 3 and 4) |
| `REQ-BUF-09` | Satisfied (ADR-006 Item 6) |
| `REQ-RT-17` | Satisfied (fake resolver injection) |
| `REQ-RT-09` | Tension (component stop is satisfied; runtime/execution-environment destruction may block for the duration of an in-flight `getaddrinfo`; candidate for the risk register) |

## Consequences (Obligations and Constraints)

1. Resolver workers never invoke user callbacks; results are delivered solely via loop posting.
2. Worker tasks catch all exceptions via `catch (...)` (ADR-009) and never let exceptions escape to the `thread_system` worker loop (`REQ-RT-15`).
3. Execution-environment thread count is "sum of loop counts N + resolver worker count (once pool is created) + reaper thread (1 once created, ADR-009 Item 3-10)." The "fixed constant" in `REQ-RT-20` is the resolver worker count plus 1 reaper thread (Revision 4).
4. The public API exposes a resolver injection slot in runtime options and distinguishes resolution failure errors (host not found, temporary failure, cancelled, resource exhausted).

## Cost of Reversal

Low. Only the implementation behind the interface changes.

## Pre-Verification

No separate item. The `REQ-IO-20` test (echoing on another connection while the resolver seam stalls for 5 seconds) and `PV-09` (verifying how to construct a `thread_system` `thread_pool` with an explicit context) validate this decision.

## Conditions for Re-Evaluation

- When execution-environment destruction wait times (Item 4) become an operational problem (platform async APIs or c-ares).
- When consumers initiate many concurrent connections and 2 workers measure as a bottleneck.
- When a consumer is confirmed to require RFC 8305 behavior.

## Revision History

- **Revision 1 (2026-12-06).** Aligned with ADR-009 Revision 1.
  - Item 2: Changed resolver pool owner from "runtime" to "execution environment."
  - Item 4: Shifted waiting for in-flight `getaddrinfo` from "runtime destruction" to "execution-environment destruction." Runtime destruction no longer waits for resolver workers.
  - Read "runtime destruction wait" in Conditions for Re-Evaluation as "execution-environment destruction wait."
- **Revision 4 (2026-12-06).** Item 2: Allowed worker count 1 and documented lazy pool creation (`api-compatibility.md` §13 K-04). Consequence 3: Added the reaper thread to the thread count (ADR-009 Item 3-10).
- **Revision 5 (2026-12-06).** Addressed findings from the second cross-review (`reviews/v2-plan/`). Disposition record in `reviews/v2-plan/dispositions/arch-core.md`. J9, V2-D-01: Documented worker exhaustion path, existing mitigations, and absent mitigations in Item 5 without adding new mechanisms.
  - J9 main-session ruling (same day): Adopted in-flight resolution count and longest elapsed time instrumentation in Item 5 and ADR-012 Item 3. Recorded dedicated resolver pool separation and per-hostname caps as "Candidate, not yet adopted" with their limitations and deciding measurements.
  - Same-day reference correction: Corrected the Item 5 connect-attempt deadline reference from `REQ-IO-22` (next-address attempt) to `REQ-SEC-04` row 20, and the snapshot field location from ADR-012 Item 2 to Item 3. Linked the new supporting requirement `REQ-OBS-10` (Recommended) in Item 5 and the satisfaction table.
