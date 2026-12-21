---
doc_id: "NET-ADR-005"
doc_title: "ADR-003 Shutdown and Cancellation Semantics, and Blocking Calls Permitted in the Public API"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-003 Shutdown and Cancellation Semantics, and Blocking Calls Permitted in the Public API

- Status: Proposed (2026-12-06, Revision 5)
- Hard to reverse: Yes (public contract). Pre-verification required before confirmation: `PV-03`
- Related: `runtime-architecture.md` §§5.5, 9. ADR-002, ADR-004, ADR-006, ADR-009. `index.md` §3.2 X-02

## Context

- The legacy server contract states both "Safe to call from any thread including callbacks" and "The method blocks until shutdown is complete" (`R1-C104`(3)). Inside a callback, a thread cannot wait for its own callback to finish. The legacy implementation appears to wait for its own `run()` to exit from the callback thread (`R1-C155`(b), not verified at runtime). `thread_system`'s `thread_base::stop()` returns an error without joining when called from the same thread (`R3-C58`).
- Consumers rely on "no further callbacks after `stop()` returns" to capture `this` in callbacks, yet still sleep an extra 50 ms (`R4-C106`, `R4-C75`). Another consumer maintains a dedicated close thread and a 500 ms delay to avoid closing inside a callback (`R4-C63`).
- Legacy shutdown intentionally leaks `io_context` with a no-op deleter (`R1-C98`), drains remaining handlers with `restart()` + `poll()` (`R1-C107`), and clients wait up to 100 ms for cleanup completion (`R1-C109`).
- Late cancellation races with normal completion of an operation (`R5-C77`, `R6-C23`). Prior implementations deliver a single completion even for canceled operations (`R6-C30`, `R6-C91`).
- Requirements: `REQ-RT-08` (`stop` inside a callback does not deadlock), `REQ-RT-09` (`stop` from an outer thread returns after callbacks and cleanup complete), `REQ-RT-10` (no callbacks after return), `REQ-RT-11` (exactly one completion per operation), `REQ-RT-13` (idempotent across repeated calls), `REQ-RT-14` (no intentional leaks), `REQ-IO-17` (graceful close flushes pending sends first), `REQ-IO-24` (public methods other than `stop` do not block), `REQ-API-26`–`REQ-API-29`.
- X-02: Which public calls may block the caller must be specified in one place. Legacy contracts mention both "May block if send queue is full" and "blocks until shutdown is complete" (`R2-C115`, `R1-C104`).

## Options

### (a) Branch blocking behavior on call context
When called inside a callback or on a loop thread, initiate shutdown and return immediately. When called from any other thread, block until shutdown completes. Completion can be awaited separately via `wait_for_stop`.
- Pros: Structurally deadlock-free. Upholds "no new callbacks after return" in both cases.
- Cons: The same function behaves differently depending on context. When called inside a callback, it does not wait for callbacks of the same object already running on other loops.

### (b) Return an error when called inside a callback
- Pros: Simple (`thread_base` approach, `R3-C58`).
- Cons: Breaks the public contract "Safe to call from any thread including callbacks" (`R1-C104`(3)) and violates `REQ-RT-08` and `REQ-API-27`. Rejected.

### (c) Block even inside a callback, excluding only the calling callback from the wait set
- Pros: No other callbacks for that object are still running upon return.
- Cons: Deadlocks if callbacks on two loops concurrently stop each other's objects. Deadlocks if called from another component's callback on the same loop, because the stop task is posted to that loop while the loop is blocked inside that callback (due to ADR-002 connection pinning). Also deadlocks if a callback holding a user lock waits for a callback on another loop.

### (d) Make shutdown strictly asynchronous (remove blocking `stop`)
- Pros: Single uniform rule.
- Cons: Breaks the server contract "blocks until shutdown is complete" and `REQ-RT-09`. Cannot remove consumer workarounds (`R4-C106`).

## Decision

Adopt Option (a).

### 1. Context Definitions (Revision 4: single canonical location)

The thread-local marker (ADR-002 Consequence 4) has two fields:
- **Runtime context**: which runtime's loop this thread is driving (inside the thread-driven loop function, or inside caller-driven `run_once`/`run_until_idle`), and which runtime's user callback it is inside (nesting depth).
- **Owning execution environment** (Revision 4): if this thread is a thread of execution environment `E` (loop worker, pool worker, or reaper thread, ADR-009 item 3-10) or is executing an offloaded task of `E`, the identifier of `E` (address of its link record); otherwise empty. Loop workers and reaper threads set this on startup. Pool workers and threads of a user-supplied executor (ADR-047 item 2) have it set only for the duration of a task by `E`'s task wrapper (ADR-009 Consequence 4).

From this marker, the following terms are defined. Other ADRs and `runtime-architecture.md` reference these definitions:
- **Inner thread** (inside runtime): a thread with a non-empty runtime context—loop threads (including while running internal runtime work outside callbacks), threads inside a user callback, and threads inside caller-driven `run_once`.
- **Outer thread** (outside runtime): a thread with no runtime context—user threads, pool workers, and reaper threads.
- **Thread of `E`**: a thread whose owning execution environment is `E`. **Execution-environment thread**: a thread with any non-empty owning execution environment.
- **User thread**: an outer thread that is NOT an execution-environment thread.

Judgment: a loop thread of *another* runtime is also treated as an inner thread, because callbacks in two runtimes performing blocking stops on each other's objects would deadlock.

**Definition used by each check (Revision 4).**

| Check | Definition Used | Permitted Threads and Behavior | Other Threads |
|---|---|---|---|
| (A) May this call block? Blocking rows in the item 2 table (component `stop()`, final release of component/runtime, runtime `stop()`, `wait_for_stop()`, `try_wait_for_stop()`) | Inner vs. Outer | Outer thread: blocks until completion | Inner thread: initiates and returns immediately. Outcome of wait calls is given in the item 2 table |
| (B) May the user destroy execution environment `E`? | User thread | User thread: blocks following ADR-009 item 3-3 | Inner threads and all execution-environment threads (whether belonging to `E` or another environment): F1. Diagnose and `std::terminate` |
| (C) How does a legacy component's deleter handle its dedicated execution environment `X` (ADR-041 item 3)? | User thread, Owning execution environment | User thread: stops component and destroys `X` inline (blocks). Owning execution environment is `Y` (`Y ≠ X`): initiates stop only and places `X` on `Y`'s reap list (ADR-009 item 3-10) | Owning execution environment is `X`: F1. Inner thread with no owning execution environment (caller-driven driving thread): F1 (ADR-009 item 3-9) |
| (D) May a reaper thread destroy `X` (library-internal path)? | Reap-cycle check (ADR-009 item 3-10) | No cycle: destroys `X` (blocks) | Cycle detected: F3. Diagnose and `std::terminate` |

- Final release of a legacy component follows (C) instead of (A), so legacy handles dropped on pool workers or reaper threads enqueue onto the reap list rather than blocking.
- Rationale for the different scopes of (A) and (B) (judgment):
  - Blocking under (A) waits only for runtime loop progress. Loops never wait on other threads inside the library: blocking calls from inner threads initiate and return immediately, and legacy handle releases enqueue and return. Thus, pool workers or reaper threads blocking under (A) cannot form a library-induced wait cycle.
  - Blocking under (B) proceeds all the way to joining `E`'s threads. `E`'s reaper thread may itself be destroying another execution environment. If the destroying thread belonged to execution environment `Y`, a cycle could form ("a thread of `Y` waits to join `E`, while `E`'s reaper thread transitively destroys `Y` and waits to join `Y`'s threads"). No wait inside the library ever waits on a user thread; restricting (B) to user threads keeps user-initiated destruction out of any wait cycle.
  - This is broader than the original scope ("pool workers of that execution environment," ADR-009 item 3-6 and `REQ-RT-23`): destroying `E` from another execution environment's pool worker is now also F1. The assumption relied upon by ADR-041 Consequence 2(4) ("destruction from another environment's pool worker is allowed") is instead satisfied by the reaper-thread path in (C).
- Waits created by user code (user locks, condition variables, futures) are outside all checks and remain the user's responsibility, just like the prohibition on blocking in callbacks (`REQ-IO-24`).

### 2. List of Permitted Blocking Calls (Answer to X-02)

| Call | Outer Thread | Inner Thread |
|---|---|---|
| Component (server, client) `stop()` | Initiates shutdown and blocks until completion (item 3) | Initiates shutdown and returns immediately. Does not wait for in-flight callbacks (including itself). To wait for completion, call `try_wait_for_stop()` from an outer thread; calling it from an inner thread returns a context error (`wait_in_callback_context`, ADR-048). The return value of `stop()` itself is determined by API design (ADR-049) (Revision 5) |
| Final release of component handle (destructor) | Same as `stop()` | Initiates shutdown and returns immediately |
| `wait_for_stop()` (returns `void`) | Blocks until completion | Returns immediately without blocking. Emits a warning log (once per component) and increments a counter (ADR-049 item 2, Revision 4) |
| `try_wait_for_stop()` | Blocks until completion, then returns success | Returns a "cannot wait in this context" error (context error) without blocking (Revision 4) |
| Runtime `stop()` and final release | Stops all components and blocks until all loop functions return (thread joining belongs to the execution environment, item 5) | Initiates shutdown and returns immediately (item 5) |
| Execution environment destruction (ADR-009 item 3) | User thread: if attached runtimes remain, stops them first (normal path), then blocks until all threads are joined. Pool workers and reaper threads: prohibited (item 1 check (B), Revision 4) | Prohibited. Detected, diagnosed, and `std::terminate` |
| Session `close()` (graceful close), `abort()` (immediate disconnect) | Non-blocking | Same |
| `send()` | Non-blocking. Returns an error on limit exceeded (ADR-006) | Same |
| `start()`, connect initiation, callback setters, `is_connected()`, `id()`, address queries | Non-blocking | Same |

- Final release of a legacy component (one owning a dedicated execution environment) follows item 1 check (C).
- Meaning of "non-blocking": does not wait for network responses, progress of other threads, or passage of time. Short critical sections protected by internal runtime locks that never invoke user code or blocking syscalls are not counted as blocking (judgment; `runtime-architecture.md` §14 requests a wording clarification on `REQ-IO-24`).
- The legacy contract phrase "May block if send queue is full" (`R2-C115`) is NOT followed: `send` never blocks (ADR-006).

### 3. Meaning of "Shutdown Complete"

Shutdown of a component is complete when all of the following hold:
1. No user callbacks for that component or its sessions are currently running, and none will start in the future (the gate is closed).
2. All operations issued by that component (accept, connect, read, write, name resolution) have each executed their completion handling once (including canceled completions).
3. All sockets of that component are closed, backend registrations are removed, and all timers are canceled.
4. User callback objects have been released (`REQ-API-29`). On a blocking stop, they are released on the thread that called `stop()`; on an inner-thread stop, on the loop thread that performs final cleanup.

In-flight `getaddrinfo` calls on name-resolution workers are not awaited. The runtime completes those operations as canceled, and the late-finishing worker discards its result (ADR-008).

### 4. Shutdown Procedure

1. Transition state via CAS from "running → stopping." If CAS fails (already stopping or stopped), an outer thread waits for completion and an inner thread returns immediately (`REQ-RT-13`).
2. **Close the callback gate** (item 4-7). Before invoking a user callback, the dispatcher increments the in-flight counter and checks the gate; if closed, it decrements the counter and does not invoke the callback. The stopper closes the gate and then reads the counter. Both sides use `seq_cst` atomic operations, guaranteeing no new callback starts after the gate closes (`REQ-RT-10`).
3. Post a "partial stop" task to every loop holding a part of the component (listener, sessions, client connection). On each loop thread, that task closes the listener, discards session send queues, closes sockets via immediate abort (ADR-004's close path), and cancels timers. Pending operations complete as canceled (internal handlers only).
4. The component tracks a "remaining work" count (`in-flight callbacks + unstopped parts + pending operations`). When it reaches 0, the component transitions to "stopped" and notifies waiters.
5. An outer thread waits for the notification in step 4. However, if any loop used by the component currently has no driving thread (caller-driven mode with nobody calling `run_once`), `stop()` acquires that loop's drive token and runs a **stop-only pump**. The stop-only pump processes only completions and posted tasks belonging to the stopping component; completions for other components are queued on the loop's "deferred completions" list for the next normal drive, and readiness flags of other fds are left untouched on readiness backends. Thus `stop()` never invokes user callbacks of other components (`REQ-RT-06`).
6. Sessions discard queued outgoing data on `stop()`. To flush outgoing data before closing, the user calls session `close()` before `stop()` and awaits disconnect notification. This aligns with legacy TCP close (`cancel` followed by `shutdown`, `close`, `R1-C107`).
7. **No disconnect notification is emitted for sessions on `stop()` (Revision 4, ADR-043 item 6).**
   - Step 4-2 transitions the gate directly to "closed." Pending operations complete via internal handlers only. Connections terminated by component `stop()` or execution-environment destruction receive neither disconnect nor error notifications.
   - `REQ-API-24`'s statement that "disconnect notification arrives last" requires adding the exception "except when terminated by `stop`" (`runtime-architecture.md` §14.1 item 3).
   - The gate has three states: "open → notifications-only → closed." "Notifications-only" is unused at present. If `PV-40` leads API compatibility design to switch to emitting notifications, the deferred path below is enabled:
     - Step 4-2 transitions to "notifications-only." The partial-stop task in 4-3 invokes the disconnect notification once per session via the dispatcher. Once all parts finish, the gate transitions to "closed" and proceeds to step 4-4 completion.
     - Because an inner-thread `stop()` returns before notifications run, `REQ-RT-10` must be read as "no callbacks after shutdown completion."
     - In caller-driven mode, the stop-only pump (4-5) would otherwise invoke notifications inside `stop()`, conflicting with `REQ-RT-06`; in that mode, notifications and completion are deferred to the next normal drive (deferred-notification path).
     - Waiting inside a disconnect notification on a thread that is itself waiting on `stop()` deadlocks; this must be documented publicly.
   - Currently, only the direct-to-"closed" path is built and tested; the deferred path (notification dispatch and deferred-notification path) is not implemented. Judgment: implementing an unused path only expands the test surface. If reversed later, the core additions are one gate transition, notification dispatch in partial stop, and the caller-driven deferred-notification path with tests.
   - In either case, the cleanup function (ADR-004) and pending-operation completion are identical.

### 5. Dropping the Last Reference to a Runtime on an Inner Thread

Thread ownership lives outside the runtime, in the execution environment (ADR-009 items 1, 3), so the runtime never joins any thread. The procedure is:

1. When the last reference to the runtime is dropped on an inner thread, the runtime initiates shutdown (item 4), signals all loops to exit (post + backend wakeup), and returns immediately.
2. Each loop function holds a shared reference to the runtime's internal state. When a loop exits, it drops its reference. Internal state is destroyed on the last loop thread to drop its reference; this destruction joins nothing. Name-resolution tasks remaining in the execution environment's pool hold weak references to the state and discard their results (ADR-008).
3. After returning, a loop function never touches runtime memory again. The thread remains idle in the execution environment's provider (default: condition wait in `thread_base`, `ASM-19`) and is joined on an outer thread when the execution environment is destroyed.
4. When the last reference is dropped on an outer thread, step 1 runs and the caller waits until all loop functions have returned. The wait target is not a thread join, but a completion signal separately shared-owned by the runtime.

**Validity conditions and failure cases.**
- Valid condition: the execution environment is destroyed on an outer thread (ADR-009 item 3).
- Destroying an execution environment on an outer thread while runtimes are still attached is a normal path (ADR-009 item 3, Revision 2). The execution environment stops remaining runtimes first, clears the link-record pointer, and releases them. Any runtime, component, or session handles still held by the user never touch freed memory afterward: method calls return "execution environment shut down" or "connection closed," and `stop` succeeds immediately (ADR-009 item 3-4).
- Invalid case F1: the user destroys an execution environment from a non-user thread (item 1 check (B), broadened in Revision 4)—for example, a callback dropping the last owner of the execution environment. On a thread of that environment, self-joining has no valid progress path; on a thread of another environment, a wait cycle cannot be ruled out (judgment under the item 1 table).
- Invalid case F2: placing an execution environment in static storage, which causes both static destruction order issues and a `REQ-TST-07` violation.
- Invalid case F3 (Revision 4): a cycle of reaper threads destroying each other's execution environments (ADR-009 item 3-10). Handled the same way as F1 when detected.

**Options for F1 and F2.**

| Option | Pros | Cons |
|---|---|---|
| (i) Define as prohibited use and detect: assert in debug, diagnose and `std::terminate` otherwise | Upholds `REQ-TST-07`. Violations never pass silently | Users must structure ownership properly; violations terminate the process |
| (ii) Give only the compatibility layer a default execution environment with explicit lifetime | Legacy API users need not know about execution environments | Belongs to compatibility-layer design; does not replace the core rule (F1 remains) |
| (iii) Detach threads | No constraint on users | Violates `REQ-TST-07`; breaks sanitizers, leak checks, and library unloading |

**Decision.** Adopt (i). (ii) can be used alongside (i) and is decided by API compatibility design; core constraints are in `runtime-architecture.md` §15.2. (iii) is rejected.
- Detection mechanism: thread-local marker from item 1 (runtime context and owning execution environment). F3 uses the "currently reaping execution environment" field on the link record (ADR-009 item 3-10).
- A runtime does not hold shared ownership of its execution environment, so dropping a runtime never triggers execution-environment destruction (ADR-009 item 3-7).

**Caller-driven mode.** There is no execution environment and no threads. If the last reference is dropped inside `run_once` (inner), the runtime initiates shutdown and returns; internal state is destroyed when that `run_once` returns.

### 6. Session Close

- `close()` (graceful close): rejects new `send` calls, delivers all already-accepted sends to the kernel, and then shuts down the write half (`REQ-IO-17`). Continues posting receives and passing received bytes to the **receive sink** (Revision 3).
  - Without a transform layer, the receive sink is "discard"; with a transform layer, it is the transform layer.
  - Termination occurs on whichever comes first of four conditions: peer transport EOF, connection error or RST, close-wait deadline (ADR-007 item 8), or the transform layer's "shutdown complete" signal.
  - This operation ("drain send queue, shut down write half, feed receives to sink until termination condition") is the runtime operation defined for `runtime-architecture.md` §15.1 item 6. Judgment: closing with unread receive data causes Linux to send RST, which can make the peer lose our final data (`R5-C120`). If writes stall, the write-stall deadline (ADR-007) terminates it. Finally, the disconnect notification is invoked once.
  - If terminated by the close-wait deadline, the socket is closed via immediate abort, the error callback is invoked once with "close-wait timed out," and then the disconnect notification is invoked. If a transform layer is present, the error value is the one reported by that layer (Revision 4, ADR-007 item 8).
- `abort()`, `abort(reason)` (immediate disconnect): discards queued outgoing data and closes with linger 0 (RST on Linux, `R5-C121`). Invokes the error notification once followed by the disconnect notification once (`REQ-IO-18`).
  - Connections ended by component `stop()` or execution-environment destruction differ: neither error nor disconnect notification is emitted (item 4-7). `abort()` tears down a single connection at the user's request, whereas `stop()` reaps the entire component.
  - The error callback is invoked once immediately before the disconnect notification (Revision 4). The uniform rule for both plaintext and TLS is: "on non-normal termination, an error notification carrying the reason arrives once immediately before the disconnect notification" (ADR-043 item 1).
    - For user-invoked `abort()`, the reason is `operation_cancelled` in `network.runtime`.
    - For internal `abort(reason)` (compatibility-path saturation disconnect, limit exceeded, deadline expired, ADR-044 item 2), that reason value is passed through without interpretation by the runtime (same as layer errors, `runtime-architecture.md` §9.2).
  - A connection's termination reason is the first one recorded (same CAS as item 8). If the connection is already terminating or terminated for another reason (error, deadline, callback exception, prior `abort`), `abort(reason)` is a no-op, ensuring the error callback runs at most once per connection.
  - Calling `abort` during a graceful `close()` switches to immediate abort with that reason.
  - Calling from another thread posts to the loop and never blocks (item 2 table).
- Graceful close ordering for TLS connections (enqueueing `close_notify` first) is specified by TLS design (`tls-and-protocols.md` §4.3). On a connection with a transform layer, user `close()` first enters the transform layer's shutdown procedure; after enqueueing `close_notify`, the transform layer invokes the runtime operation above. Upon receiving the peer's `close_notify`, the transform layer signals "shutdown complete."
- **Transport EOF ordering (Revision 3).** The runtime signals EOF only after all bytes received prior to EOF have been delivered to the receive sink (user callback or transform layer). If receive is paused and buffered bytes remain undelivered, EOF delivery is also deferred. To a transform layer, it is delivered as a "transport EOF" event distinct from errors (same rule as `REQ-IO-16`).

### 7. Handles After Shutdown

User-held session handles hold shared ownership of internal state. After shutdown or destruction, `send` returns "connection closed," `is_connected` returns `false`, `id` returns the original value, and `close`/`abort` are no-ops returning success. If the loop has already exited, internal state returns the result directly without posting to the loop (`REQ-API-28`).

### 8. Operation Cancellation and "Exactly Once"

Every operation object transitions its state (`pending → completed`) exactly once via atomic CAS. All completion paths (normal backend completion, cancellation, forced completion on stop, late name-resolution result) pass through this CAS, and the loser does nothing (`REQ-RT-11`). Memory deallocation timing for operation objects is defined in ADR-004 and ADR-005.

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|---|---|
| `REQ-RT-08`, `REQ-API-27` | Satisfied (inner threads initiate and return immediately) |
| `REQ-RT-09` | Satisfied (outer-thread column in item 2 table: initiates shutdown and blocks until completion per item 3. Requirement wording is already narrowed to "outer thread" per item 1) |
| `REQ-API-26` | Satisfied (outer-thread column in item 2 table and gate in item 4-7: no new callbacks after return, in-flight callbacks finish). Inner-thread case is split into `REQ-API-27` (row above) |
| `REQ-RT-10` | Satisfied (gate). After an inner-thread stop, callbacks for that object already running on other loops run to completion; "no new invocations" is upheld |
| `REQ-RT-11` | Satisfied (item 8) |
| `REQ-RT-13` | Satisfied (item 4-1) |
| `REQ-RT-14` | Satisfied |
| `REQ-IO-17`, `REQ-IO-18` | Satisfied (item 6) |
| `REQ-IO-24` | Satisfied by the list in item 2. Requirement wording exempts only `stop`, whereas this decision also blocks in `wait_for_stop` and destructors; wording adjustment is returned |
| `REQ-API-28`, `REQ-API-29` | Satisfied (item 7, item 3-4) |
| `REQ-TST-07` | Satisfied (item 5). All threads are joined on execution-environment destruction. Prohibited uses F1 and F2 are detected and terminated |
| `REQ-API-24` | Tension: no disconnect notification is emitted on stop (item 4-7, ADR-043 item 6). Requires a wording exception (`runtime-architecture.md` §14.1 item 3) |

## Consequences (Obligations and Constraints)

1. The dispatcher wraps every user callback invocation with the gate and in-flight counter. The dispatcher is the sole callback invocation site (verifiable by static check).
2. Public API documentation publishes the item 2 table verbatim and instructs users that after calling `stop()` from a callback, they must call `wait_for_stop()` from an outer thread before destroying the object.
3. Loops in caller-driven mode maintain a drive token (one thread at a time) and a "deferred completions" list.
4. Cleanup paths are driven by resource presence (ADR-004); state flags are used solely to ensure shutdown starts only once.
5. Runtime destruction does not wait on name-resolution workers; instead, execution-environment destruction may block until in-flight `getaddrinfo` calls finish (ADR-008). The upper bound is the OS resolver timeout and cannot be set by the runtime; escalated as a risk-register candidate.
6. Execution-environment lifetime rules (ADR-009 item 3) are part of the public contract and are published alongside the item 2 table.

## Reversal Cost

High. The item 2 table is a public contract on which consumers build shutdown ordering. Item 4-6 (discarding sends on stop) is a default, so changing it alters the behavioral-change list (medium). Item 4-7 keeps three gate states, so switching to emitting notifications has low core cost (one gate transition, notification dispatch, caller-driven deferred-notification path, and tests). Narrowing item 1 check (B) again requires re-doing the cycle analysis in item 3-10 (medium).

## Pre-Verification

- `PV-03` Shutdown semantics prototype. Implement the gate (item 4-7 "closed" path), remaining-work counter, stop-only pump, and item 5 execution-environment ownership on top of ADR-002's loop. Run with both the `std::thread` and `thread_base` (`PV-09`) loop-thread providers. Tests: `REQ-RT-08` (`stop` inside all four callback kinds, 1,000 iterations, thread-driven and caller-driven), `REQ-RT-09` (outer `stop` while callback sleeps 200 ms), `REQ-RT-10` (50 connections, destroy immediately after `stop`, ASan), `REQ-RT-13` (16 threads calling `stop` concurrently, 10,000 iterations, TSan), two runtimes whose callbacks concurrently stop each other's servers, and dropping the last runtime reference inside a callback. Verify that process thread count after execution-environment destruction equals the pre-test count, with zero LSan/TSan reports. Also run a death test destroying an execution environment inside a callback (must detect and terminate). Also test destroying an execution environment from an outer thread while runtimes are attached: (1) after destruction, invoke every method on remaining runtime/component/session handles and release them—expected errors must be returned; (2) concurrently with destruction, 8 other threads create runtimes on the same handle (1,000 iterations)—only success (followed by stop) or "execution environment shut down" errors may occur. Both tests must report 0 ASan/TSan findings.
  - Decision-reversing outcome: If the stop-only pump ever invokes a user callback of another component (`REQ-RT-06` violation), change caller-driven `stop()` to "initiate only and complete on next drive" and return the scope of `REQ-RT-09`. If gate tests produce TSan reports, switch the gate implementation to a lock-based one.
- `PV-14` Reap list, cycle detection (F3), owning-execution-environment marker, death tests for checks (B) and (C), `abort(reason)`, and `try_wait_for_stop` (Revision 4). Details in `runtime-architecture.md` §13.

## Re-evaluation Triggers

- Consumers require `stop()` inside a callback to also wait for in-flight callbacks on other loops.
- `PV-40` results lead API compatibility design to emit disconnect notifications on stop (enabling the deferred path in item 4-7).
- `PV-03` or `PV-09` discovers a path where a thread touches runtime memory after its loop function returns (item 5-3).
- Users require supporting F1 (destroying an execution environment inside a callback).

## Revision History

- **Revision 1 (2026-12-06).** Revised per team-lead request:
  - Item 5: Originally "when dropping the last runtime reference on an inner thread, the last loop thread joins the other threads and detaches itself," which violated mandatory `REQ-TST-07`. Moved thread ownership to the execution environment (ADR-009) to eliminate `detach`. Documented invalid cases F1 and F2, compared options, and chose (i) prohibit and detect; retained `detach` as Option (iii).
  - Item 4-7: Originally "do not invoke disconnect notifications during or after stop." Because this is a public contract requiring consumer evidence, changed to "decided by API compatibility design," documenting core obligations for both sides with a two-step gate. Original decision remains the "no notification" side.
  - Item 2 table: Changed runtime stop's blocking target from "join" to "return of loop functions"; added the execution-environment destruction row.
  - Consequence 5: Moved the `getaddrinfo` wait from runtime destruction to execution-environment destruction.
- **Revision 2 (2026-12-06).** Aligned with ADR-009 Revision 2: destroying an execution environment on an outer thread while runtimes are attached is now a normal path. Updated in three places:
  - Execution-environment row in the item 2 table.
  - Removed "execution environment outlives runtime" from item 5's validity conditions and documented the path's behavior instead.
  - Added post-destruction handle call/release and concurrent-attach tests to `PV-03` (0 ASan/TSan findings).
- **Revision 3 (2026-12-06).** Incorporated items returned by TLS/protocol design (`tls-and-protocols.md` §15 items 1, 6):
  - Item 6 `close()`: changed from "read and discard" after write-half shutdown to passing receives to a receive sink (still "discard" for plaintext connections).
  - Added transport EOF ordering rules.
- **Revision 4 (2026-12-06).** Incorporated items returned by API compatibility design (`api-compatibility.md` §13 K-02, K-03, K-06, K-07, K-08, K-10):
  - Item 1: Previously defined only "outer = not driving any runtime loop and not inside a callback; inner = everything else," while execution-environment destruction scope lived separately in ADR-009 item 3-6 and `REQ-RT-23` ("pool workers of that execution environment"). Added owning execution environment to the thread-local marker (K-02), consolidated definitions here, and tabulated the definition used for each check (A)–(D) (K-03). Narrowed execution-environment destruction (B) to user threads, making destruction from another environment's thread F1 as well.
  - Item 2 table: Split `wait_for_stop()` into `void` immediate return and `try_wait_for_stop()` returning a context error (K-08); noted check (B) in the execution-environment row.
  - Item 4-7: Changed from "decided by API compatibility design" to "do not emit" (K-07); kept the emit path as deferred and unimplemented.
  - Item 5: Moved F1's scope to check (B) and added F3 (reap cycle).
  - Item 6: Added `abort(reason)` (K-06) and close-wait deadline error value (K-10). Per team-lead request, reasonless `abort()` also emits an `operation_cancelled` error notification once before the disconnect notification (ADR-043 item 1); the initial Revision 4 draft had "disconnect notification only when no reason is given."
  - Added `PV-14` to Pre-Verification.
- **Revision 5 (2026-12-06).** Resolved the `REQ-API-26` tension row: requirement wording is already split into outer thread (`REQ-API-26`) and inner thread (`REQ-API-27`), closing the narrowing return. Split the combined `REQ-RT-09`/`REQ-API-26` row in the table into individual "Satisfied" rows. Added "does not wait for itself" and the completion-check path (`try_wait_for_stop`, `wait_in_callback_context`) to the inner-thread `stop()` cell in the item 2 table. Disposition record: `reviews/v2-plan/dispositions/arch-core.md`.
