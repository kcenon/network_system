---
doc_id: "NET-ADR-004"
doc_title: "ADR-002 Thread Model, Callback Execution Thread, and Per-Connection Serialization"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-002 Thread Model, Callback Execution Thread, and Per-Connection Serialization

- Status: Proposed (2026-12-06, Revision 5)
- Hard to reverse: Yes (thread model). Pre-verification required before confirmation: `PV-02`
- Related: `runtime-architecture.md` §4. ADR-001, ADR-003, ADR-009

## Context

- The legacy implementation creates an `io_context` per component whose `run()` occupies a pool thread for its entire lifetime (`R1-C91`, `R1-C92`; whether every component follows this pattern was determined by grepping `run()` call sites). To avoid starvation, the pool is sized to at least 32 threads (`R1-C93`). `REQ-RT-20` requires that thread count not scale with the number of objects.
- Callbacks and internal completion handlers for the same connection must not execute concurrently (`REQ-RT-02`, `REQ-API-24`), and receive callbacks must be invoked in the order data was read (`REQ-RT-03`). The legacy contract has no wording for same-connection ordering (`R1-C104`(6)), while noting that callbacks for different connections may run concurrently (`R1-C104`(4)).
- Public methods must not synchronously invoke user callbacks on the calling thread (`REQ-RT-06`, `REQ-API-23`).
- The runtime must be drivable on a single caller thread without a thread pool (`REQ-RT-17`, `REQ-TST-04`).
- `thread_system` has no mechanism for serializing work by key (`R3-C49`), and no completion-order guarantee for its pool was found (same claim).
- On the TLS side, a single `SSL` object must be accessed by only one execution flow at a time (`REQ-TLS-07`), and the error queue must be read on the same thread (`REQ-TLS-06`).
- asio documents that concurrent use of an individual I/O object is unsafe (`R6-C06`), and legacy code also notes SEGVs caused by initiating operations from another thread (`R1-C102`).

## Options

### A. One loop per thread, each connection pinned to one loop
- Prior art: libev ("one loop per thread is usually a good model"), Netty boss/worker, muduo round-robin assignment (`R6-C77`, `R6-C53`, `R6-C58`, `R6-C70`).
- Pros: All work for a connection (completions, timers, callbacks, TLS) occurs on one thread, providing serialization by structure. No strand is needed. Connection state requires almost no locks. Driving a single loop from the caller thread without a pool is straightforward.
- Cons: A long-running callback on one connection blocks other connections on the same loop (`R6-C97`, "IO threads" discussion in `R6-C62`). Uneven distribution of connections across loops causes load skew.

### B. Loop receives readiness only; reads, writes, and callbacks run on a pool
- Prior art: .NET `SocketAsyncEngine` (`R6-C54`, `R6-C112`), brpc (`R6-C62`).
- Pros: A long-running callback does not block other connections.
- Cons: Requires a separate per-connection "one-at-a-time" mechanism (atomic flag or serial queue). The pool would be `thread_system`'s pool, which lacks serialization (`R3-C49`), does not drain queued work on stop (`R3-C16`), and does not catch non-`std::exception` exceptions (`R3-C21`), placing I/O completion handling on top of those semantics. Callbacks and TLS calls migrate across threads.

### C. Multiple threads wait on one completion queue, with a per-connection strand
- Prior art: asio multi-`run()` (`R6-C05`), IOCP multi-waiter threads (`R5-C63`), asio strand (`R6-C19`, `R6-C20`).
- Pros: Load balances naturally across threads.
- Cons: Requires a per-connection strand (serial queue and lock). On readiness backends, multiple threads waiting on one epoll can deliver events for the same fd to two threads, turning ADR-004's stale-event defense into a cross-thread problem (`R6-C90`, `R6-C94`). IOCP dequeue order can differ from packet arrival order (`R5-C62`).

### D. Legacy model: each component occupies a pool task with its own loop
- Cons: Violates `REQ-RT-20` (`R1-C92`, `R1-C93`). Rejected.

### Sub-option: Invoke user callbacks directly on the loop thread vs. offload to another executor
- Direct invocation: Ordering and serialization hold automatically. Trade-off: long callbacks stall the loop.
- Offloading: Loop is not stalled. Trade-off: requires a per-connection serial queue again (same issue as Option B), and offloaded tasks can be silently dropped by the executor (`R3-C31`: `drop_newest` returns success even when dropping).

## Decision

Adopt Option A, and invoke user callbacks directly on the loop thread that owns the connection.

1. **Loop group.** Each runtime instance owns `N` loops. `N` is fixed at construction and never changes. Default `N = 1` (provisional value; finalized by `PV-02` measurements and user confirmation; provisional answer to the open question "is the default single-loop or multi-threaded?").
2. **Two driving modes.**
   - Thread-driven: The runtime requests one thread per loop from the execution environment's loop-thread provider (ADR-009 item 1). In the default configuration, those threads are workers derived from `thread_system` `thread_base`. Thread count is fixed at `N`. Thread ownership and joining belong to the execution environment (ADR-003 item 5).
   - Caller-driven: The runtime creates no threads. The caller steps the loop with `run_once(timeout)` and `run_until_idle()` (`REQ-RT-17`). At most one thread drives a given loop at any time (one drive token per loop).
3. **Connection pinning.** Each connection (TCP stream, UDP socket, listener) is assigned to one loop at creation and never migrated. All operation completions, timers, user callbacks, and TLS engine calls for that connection run on that loop thread.
4. **Assignment.** A listener lives on one loop. Accepted connections are assigned to loops round-robin (`R6-C58`). Client connections are assigned round-robin at creation. Multiple listeners on the same port (`REQ-IO-28`, Optional) are deferred.
5. **Iteration budget.** Each loop iteration caps the amount of read/write work per connection. A connection hitting the cap is moved to the tail of the "still-ready" list and resumed on the next iteration (round-robin solution in `R5-C06`). Posted tasks already queued at the start of an iteration are processed in that iteration; tasks posted during processing are deferred to the next iteration (`R6-C95`). Provisional caps: 64 KiB read, 64 KiB write (no basis; finalized by the `REQ-RT-21` test in `PV-02`).
6. **Execution site of public methods.** Public methods may be called from any thread. Mutations to connection state are posted to the connection's loop and executed on the loop thread. Even if the caller is already on that loop thread, any user notification triggered by the call is deferred to a dispatch after the currently executing callback returns (`REQ-RT-06`, `REQ-API-23`). Judgment: same rule as folly's "always enqueue" entry point (`R6-C95`).
7. **Offloading is the user's responsibility.** Users offload long-running work from callbacks to their own executor. The runtime does not currently provide a configuration that offloads callbacks to another executor (deferred; see Re-evaluation Triggers).

Rationale:
- Option A satisfies `REQ-RT-02`, `REQ-RT-03`, `REQ-TLS-06`, `REQ-TLS-07`, and `REQ-TMR-02` by structure without extra synchronization. Options B and C must build per-connection serialization for the same guarantees, and Option B must layer it on `thread_system` pool semantics (`R3-C16`, `R3-C21`, `R3-C31`).
- Direct invocation leaves nowhere for received bytes to accumulate before reaching the callback. If a callback is slow, the loop stops reading and TCP flow control throttles the peer, reducing the `REQ-BUF-07` receive-queue bound to a single receive buffer (ADR-006).
- The drawback (a long callback blocking the same loop) is not hidden. `REQ-RT-21` addresses starvation by always-ready connections, which item 5 prevents. Long-running user callbacks are outside `REQ-RT-21` and are mitigated by item 7 and `N > 1`.

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|---|---|
| `REQ-RT-02`, `REQ-RT-03`, `REQ-API-24` | Satisfied (by structure) |
| `REQ-RT-04` | Satisfied when `N ≥ 2`. With default `N = 1`, callbacks for other connections are also serialized; requires user confirmation alongside the default value |
| `REQ-RT-05`, `REQ-RT-06`, `REQ-API-23` | Satisfied (item 6) |
| `REQ-RT-17`, `REQ-TST-04` | Satisfied (caller-driven mode in item 2) |
| `REQ-RT-20` | Satisfied. Thread count per runtime is "`N` + name-resolution worker count," independent of connection and component counts (ADR-008, `runtime-architecture.md` §4.4). Holds only when components share a runtime; does not hold if each component creates a separate runtime (passed as a constraint to API design) |
| `REQ-RT-21` | Satisfied for always-ready connection starvation (item 5); long-running user callbacks remain a tension |
| `REQ-TLS-06`, `REQ-TLS-07` | Satisfied (item 3) |
| `REQ-IO-28` | Deferred (optional requirement) |
| `ASM-09` | Tension. When `N ≥ 2`, callbacks for different connections genuinely execute concurrently, which may expose hidden races in consumers |

## Consequences (Obligations and Constraints)

1. Connection state (socket, send queue, timers, TLS engine) is accessed only by its owning loop thread. Requests from other threads are posted to the loop. Exceptions: enqueuing onto the send queue, updating its byte count, and replacing callback slots are lock-protected and may run from any thread (ADR-005, ADR-006).
2. Each loop has a post queue (MPSC) and a wakeup mechanism (ADR-001 item 6). Runtime-internal posted tasks are coalesced to at most one per connection per kind (e.g., do not enqueue another "flush send" if one is already pending), keeping post-queue length bounded by a constant multiple of the connection count.
3. The order of phases in one iteration is fixed: (1) process post queue, (2) process expired timers, (3) backend wait (timeout 0 if the "still-ready" list or post queue is non-empty, otherwise until the earliest timer), (4) process completions and the "still-ready" list (within budget), (5) reclaim slots closed during this iteration (ADR-004).
4. Maintain a thread-local "current context" marker recording which runtime's loop this thread is driving, whether it is inside a user callback (nesting depth), and which execution environment the thread belongs to (Revision 4). ADR-003's blocking rules, item 6's deferral rule, and execution-environment destruction/reaping checks all read this marker. Its fields and the terms defined from it (inner, outer, user thread) live in a single canonical location in ADR-003 item 1.
5. Provide no API to migrate a connection between loops.
6. Loop threads must never execute blocking calls (synchronous name resolution, `future::get`, condition-variable waits) (`REQ-IO-24`), verified by automated checks.

## Reversal Cost

High. Switching to Option B or C changes connection-state synchronization, TLS call threading, deterministic timer cancellation, and stale-event defense (ADR-004). The public-contract statement that "callbacks are invoked serially on the connection's loop thread" is visible to consumers. Changing the default `N` is low cost.

## Pre-Verification

- `PV-02` Thread-model comparison prototype. Implement Options A and C (shared completion queue + per-connection serial queue) over the same `io_backend`. Tests to run: `REQ-RT-02` (100 connections, 4 workers, entry counter), `REQ-RT-04` (barrier), `REQ-RT-20` (200 clients, thread count), `REQ-RT-21` (round-trip latency of another connection while one connection is continuously saturated). Measure: round-trip latency distribution (median, p99) of other connections under a hot connection, for loop counts 1, 2, and 4.
  - Decision-reversing outcome: If Option A with the item 5 budget fails the `REQ-RT-21` test while Option C passes, revisit Option C. How much worse Option A's latency distribution is than Option C's is recorded only (no performance target is set).
  - Determining default `N`: Run consumer integration tests under TSan with `N = 1` and `N = 4` (same verification as `ASM-09`). If `N = 4` exposes consumer-side races, keep the default at `1` and document it in the migration guide.

## Re-evaluation Triggers

- Measurements show consumers doing long-running work in callbacks that stalls other connections on the same loop. In that case, add an optional "callback executor delegation" configuration with per-connection serial queues (sub-option of Option B).
- Measurements show skewed connection assignment (switch to load-based assignment or `SO_REUSEPORT`, `R6-C78`).
- `PV-02` shows Option C passing `REQ-RT-21` while Option A fails.

## Revision History

- **Revision 1 (2026-12-06).** Updated thread-driven mode in item 2 to align with ADR-009 Revision 1. Previously it read "the runtime creates a thread per loop"; it now reads "requests from the execution environment's loop-thread provider; default configuration is `thread_system` `thread_base`-derived workers." The thread model (Option A, `N` loops, connection pinning) did not change.
- **Revision 4 (2026-12-06).** Added owning execution environment to the thread-local marker in Consequence 4 (`api-compatibility.md` §13 K-02). Consolidated definitions into ADR-003 item 1.
- **Revision 5 (2026-12-06).** Addressed findings from the second cross-verification (`reviews/v2-plan/`). Disposition record: `reviews/v2-plan/dispositions/arch-core.md`. V2-A-12: added the grep caveat to the `R1-C92` citation in Context.
