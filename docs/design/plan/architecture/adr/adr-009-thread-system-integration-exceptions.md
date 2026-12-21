---
doc_id: "NET-ADR-011"
doc_title: "ADR-009 Scope of `thread_system` Usage, Executor Integration, and User Callback Exceptions"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-009 Scope of `thread_system` Usage, Executor Integration, and User Callback Exceptions

- Status: Proposed (2026-12-07, Rev 6 — **User decision D9 applied: Option (f) upstream extension design study confirmed as prerequisite**)
- **User decision (D9, 2026-12-07)**: It has been confirmed to proceed first with the design study for extending `thread_system` itself with I/O multiplexing, timers, and a serialized executor (Option (f)). The final boundary will be adopted based on the upstream extension design study results (upstream architecture, feasibility/acceptance, and impact on existing users); if upstream extension is infeasible or rejected, Decision (d) below is retained as the fallback baseline.
- Hard to reverse: No (as marked in the requirements document). However, exception handling policy and execution environment lifetime rules are exposed in the public contract.
- Related: `runtime-architecture.md` §4, §7, §9.3; ADR-002, ADR-003, ADR-006, ADR-008; `index.md` §3.2 X-01; Scope document D9.

## Context

- The user's request is an "asynchronous network system providing concurrency control using `thread_system`, etc." The scope document's recommendation for D9 (awaiting user confirmation) is that "`thread_system` also owns the I/O loop threads."
- `thread_system` has no I/O multiplexing or socket code (`R3-C98`), no mechanism to serialize tasks by the same key (`R3-C49`), and no shared timer facility (`R3-C45`). The runtime provides these three directly (ADR-001, ADR-002, ADR-007).
- `thread_base` (`R3-C55`):
  - A long-lived single-thread base class. Neither copyable nor movable. Hooks are `should_continue_work()` (default `false`), `before_start()`, `do_work()`, `after_stop()`, and `on_stop_requested()` (`R3-C55`, `R3-C57`).
  - Its loop is `while (!stop_requested || should_continue_work())`. On each iteration it waits on `should_continue_work` as a condition or waits for the wake interval. After waking, if a stop is requested and `should_continue_work()` is `false`, it exits (`R3-C56`).
  - There is no public hook to wake the wait. The only external wakeup path is `stop()` (`R3-C57`). Periodic wakeups exist (`R3-C48`).
  - Calling `stop()` from the same thread returns an error and does not join. The destructor calls `stop()` (`R3-C58`).
  - `do_work()` is called without holding a lock and is allowed to block. An error from `before_start()` at startup is only printed to `std::cerr` and execution continues (`R3-C60`).
  - The worker loop catches only exceptions derived from `std::exception`. On catching one, it sleeps with exponential backoff, and after 10 consecutive failures the thread exits (`R3-C21`). There is no thread-naming support (`R3-C59`).
- Pool (`thread_pool`):
  - `stop()` blocks until workers are joined (`R3-C14`). `stop(false)` does not guarantee draining queued tasks (`R3-C16`).
  - On restart, worker cancellation tokens remain cancelled (`R3-C18`), and an injected queue is replaced by the default queue (`R3-C102`). The default queue is unbounded (`R3-C101`).
  - The destructor calls `stop()` (`R3-C23`). Dropping the last reference to the pool from inside a worker task was not investigated (R3 §4).
- Cancellation tokens:
  - `cancellation_token` is a value type with shared state (`R3-C42`). Callbacks execute on the thread that calls `cancel()`, and there is no deregistration API (`R3-C43`).
  - `enhanced_cancellation_token` supports deregistration, but its timeout uses a thread (`R3-C44`).
- Executor:
  - `common_system`'s `IExecutor` has `execute(unique_ptr<IJob>&&)` returning `Result<std::future<void>>`. Delayed execution cannot be cancelled (`R3-C86`, `R3-C97`).
  - `thread_pool` does not inherit from `IExecutor`; instead `thread_pool_executor_adapter` implements it (`R3-C08`, `R3-C46`).
- The default constructor of `thread_context` uses the default logger from the global `GlobalLoggerRegistry` and `IMonitor` from the global service container (`R3-C61`). This can conflict with `REQ-TST-07` and `REQ-OBS-01` (X-01).
- Wakeup: The runtime already owns the backend wakeup mechanism anyway (ADR-001 §6, `GAP-RT-02`).
- The legacy `network_system` relies on `thread_system` through a single `thread_pool_interface` (`R1-C95`), submitting loops as long-lived pool tasks (`R1-C91`, `R1-C92`; whether all components follow this pattern was judged by grepping `run()` call sites).
- User callback exceptions: The governing requirements are `REQ-RT-15` and `REQ-RT-21`. The runtime document §4.10 deferred the handling policy to design (`api-migration.md` §5.1).
- Thread lifetime: `REQ-TST-07` (no leftover threads, no global state) and `REQ-RT-17` (testable without `thread_system`) must be satisfied together.

## What `thread_system` Owns vs. What This Module Builds Directly (Rev 5)

`thread_system` owns two things: the vessel that creates and joins threads (`thread_base`), and the pool that runs blocking work (name resolution, offloading). The semantics of synchronization, serialization, time, backpressure, cancellation, and shutdown are built directly by this module, because `thread_system` lacks I/O multiplexing, shared timers, and same-key serialization (`R3-C98`, `R3-C45`, `R3-C49`). The table below is compiled from §2, §3, and `runtime-architecture.md` §2–§4, and cross-checked against the table in second-pass verification V2-E §1.2.

| Concurrency Feature | Owner | What Is Used from `thread_system` |
|---------------------|-------|-----------------------------------|
| Loop thread creation and join | `thread_system` | `thread_base`-derived worker (runs the loop function once). Cannot be reused because there is no wakeup hook (`R3-C57`, U1) |
| Name resolution worker | `thread_system` | One `thread_pool` with default `job_queue`. Lazy creation (§3-11) |
| Offloading executor | `thread_system`, `common_system` | `thread_pool` + `IExecutor` adapter |
| Cancellation notification for offloaded work | `thread_system` | `cancel` on `cancellation_token`. Users receive only a read-only view (§2 table) |
| Logging and monitor context | `thread_system` | Explicitly constructed `thread_context` (`ASM-17`) |
| Event loop (iteration, wait, wakeup) | This module | None |
| Cross-thread task channel (post queue) | This module | None (cannot wait on `job_queue` and the I/O backend simultaneously) |
| Per-connection serialization | This module | None (`R3-C49`) |
| Timers and deadlines | This module | None (`R3-C45`) |
| Send queue, backpressure, watermarks | This module | None |
| Cancellation of runtime-internal operations | This module | None (operation-object CAS, ADR-003 §8) |
| Stop gate, remaining-work counter, stop-only pump | This module | None (ADR-003) |
| Callback dispatcher and exception isolation | This module | None (§5) |
| Slot table, generation tokens | This module | None (ADR-004) |
| Execution environment, link handle, in-use counter | This module | Owns the `thread_system` components listed above internally |
| Reap list, reaper thread, cycle detection | This module | Thread is created via the loop thread provider (§3-10) |
| Thread naming | This module | None (`R3-C59`, U4) |

- Judgment: Usage of `thread_system` is not merely nominal, but the substance of "concurrency control" lives in this module. The fact that the reversal cost is "one seam implementation" (below) means `thread_system` is a swappable component. Because legacy `network_system` also ran loops as `thread_system` pool tasks (`R1-C91`, `R1-C92`), `thread_system`'s share in the new design does not grow substantially over legacy. The user inspects this table when answering D9.
- Even if all upstream changes U1–U7 are accepted, the "This module" rows in the table above do not move into `thread_system`. Moving them requires Option (f).

## Re-evaluating Concerns About Using `thread_base` for Loop Threads

The initial decision (Alternative (c)) cited the following four concerns as reasons not to use `thread_base`. They were re-examined in revision.

| Concern | Evidence | Resolved? | How |
|---------|----------|-----------|-----|
| No wakeup hook | `R3-C57` | Resolved | The loop sleeps inside `do_work()` on the backend's wait call. `thread_base`'s condition-variable wait is not used while the loop runs. Other threads wake the loop via the backend wakeup (`eventfd`, `PostQueuedCompletionStatus`, `EVFILT_USER`) |
| Exception backoff and 10-failure exit | `R3-C21` | Resolved | The loop body catches all exceptions itself with `catch (...)`, and `do_work()` always returns success, so the backoff path is never reached |
| `before_start` errors ignored | `R3-C60` | Resolved | Fallible initialization (backend creation, wakeup fd) runs on the calling thread before spawning the thread. Failures are returned as runtime creation errors. `before_start` is not overridden |
| Same-thread `stop` returns error | `R3-C58` | Resolved | Aligns with ADR-003's "inner threads only initiate." A loop thread never calls `stop()` on its own `thread_base`. Joining happens only during execution environment destruction (outer thread, §2) |
| Assigning new work and waking for reuse | `R3-C57` | Unresolved | Because there is no wakeup hook, new work cannot be assigned and woken after startup. Therefore one `thread_base` is created per loop with the loop function supplied before start; a finished worker cannot be reused for another loop → upstream change U1 |
| Wait behavior of a finished worker | `R3-C56` | Conditional | When the loop function returns, `should_continue_work()` becomes `false`. Before stop is requested, the worker enters a condition wait until `stop()`. This behavior comes from static reading → `ASM-19`, `PV-09` |
| Destruction on its own thread | `R3-C58`, R3 §4 uninvestigated | Unresolved | If a `thread_base` object is destroyed on the loop thread, `stop()` returns an error and does not join. The subsequent destruction behavior of the owned `std::thread` (or `jthread`) was not investigated. The design forbids and detects this path (§2) → upstream change U2 |
| Thread naming | `R3-C59` | Unresolved (missing feature) | The runtime sets the name at the start of the loop function via a platform call (through `sys_api`) → upstream change U4 |

## Options (Scope of `thread_system`)

### (a) Build loop threads on `thread_base` and embed directly in core
- Gained: Unifies thread lifetime under `thread_system`.
- Lost: The runtime core takes a link dependency on `thread_system`. Satisfying `REQ-RT-17` ("test without `thread_system`") then requires a separate test substitute. The "Unresolved" items from the table above enter the core.

### (b) Run loops as long-lived pool tasks (legacy approach)
- Lost: Pool size becomes coupled to loop count, forcing the pool to be enlarged to avoid starvation (`R1-C93`). Loops sit on top of worker exception handling and stop semantics (`R3-C16`, `R3-C21`). Rejected.

### (c) Core owns threads directly (initial decision, now alternative)
- Summary: The runtime creates and joins loop threads with `std::thread`. `thread_system` is used only for the name-resolution pool and offloading helper.
- Gained: Simplest design. Does not depend on `thread_base` lifetime behavior (`ASM-19`, U2).
- Lost: The designer narrows the project premise ("provide concurrency control using `thread_system`, etc."). When an inner thread drops the runtime, there is no owner to join the loop thread (the `detach` in pre-revision ADR-003 §5).

### (d) Default configuration behind a seam (recommended fallback)
- Summary: Core defines only narrow seams and does not link against `thread_system`. The product's default configuration (integration layer) fills the seams with `thread_system`. The `std::thread`-backed implementation is kept only for tests, minimal builds, and fallback if pre-verification fails.
- Gained:
  - Partially satisfies the project premise (D9, recommendation awaiting user confirmation). `thread_system` owns only the thread vessel (loop threads) and blocking work pool (name resolution, offloading), while this module builds the substance of concurrency control (loops, serialization, timers, backpressure, cancellation, stop). This is thinner than the request wording ("provide concurrency control using `thread_system`, etc."), matching the Tension row for D9 in the requirements table (Rev 5).
  - Satisfies `REQ-RT-17`.
  - Moving thread ownership outside the runtime eliminates `detach` from ADR-003 (`REQ-TST-07`).
  - Reversing to (c) costs only one seam implementation.
- Lost:
  - Adds one seam.
  - The default configuration relies on static reading of `thread_base` (`ASM-19`).
  - Finished workers cannot be reused, so one thread object is created per loop (U1).

### (e) Do not use `thread_system`
- Lost: Far from the project definition. Rejected.

### (f) Extend `thread_system` upstream to take on more (Rev 5)
- Summary: Add I/O multiplexing (backends), shared timers, a serialized executor (strand-equivalent), and wakeable workers to `thread_system`, and have this module handle only sockets and connection state on top of it.
- Gained: Closest to the request wording ("provide concurrency control using `thread_system`, etc."). Among the "This module" rows in the table above, loops, timers, and serialization move into `thread_system`, allowing other `thread_system` users to reuse those facilities.
- Lost:
  - OS multiplexing (`epoll`, `kqueue`, IOCP) and its platform pitfalls (`runtime-architecture.md` §6.3) enter `thread_system`, which currently contains no such code (`R3-C98`).
  - Two repositories must be modified together. `thread_system`'s baseline commit sits on an unmerged branch (`ASM-01`). Whether changes overlap with in-flight files and whether upstream will accept them is not in the research.
  - With loops and timers in `thread_system`, the seam required to satisfy `REQ-RT-17` (testing without `thread_system`) becomes wider than it is now.
  - Stop semantics (ADR-003) and lifetime rules (§3) split across two repositories, so a change in one can break the other's contract.
- Basis of comparison: Only what is missing from `thread_system` (`R3-C98`, `R3-C45`, `R3-C49`, `R3-C57`) is in the research. The design for adding them, upstream acceptance, and impact on existing `thread_system` users are **not in the research**.
- Judgment: (Rev 6, 2026-12-07 D9 confirmed) While initial design review recommended rejection due to the burden of co-modifying two repositories, **the user selected Option (f) in D9 (upstream extension design study first)**. Therefore, as a Phase 0 prerequisite task, an upstream extension design study for `thread_system` (design for adopting I/O multiplexing, timers, and serialized executor, plus existing-user impact) is conducted first, after which this ADR will be revised to finalize the boundary. Decision (d) below is used as fallback only if upstream extension proves technically or operationally infeasible.

## Decision

### 1. Upstream Extension Study First (Option (f), D9 Confirmed) and Fallback Baseline (Option (d))

> **2026-12-07 D9 confirmation note**: The detailed design in §1–§5 below reflects the initial recommendation (Option (d)). Once the `thread_system` upstream extension design study completes, this ADR along with `ADR-002` and `ADR-003` will be revised to reflect any capabilities migrated upstream (I/O multiplexing, timers, serialized executor). If upstream extension is infeasible, the three seams of (d) below apply as the fallback.

The core (no dependency on `thread_system`) defines the three seams below. They are grouped into a single object called the **execution environment**. The execution environment lives outside the runtime and is created and owned by the user (or compatibility layer). The runtime does not own the execution environment; it only references it.

1. **Loop thread provider.**
   - Responsibility: Takes a function and runs it once on a new thread. Returns a handle that can wait for that thread's completion. When the execution environment is destroyed, it joins all threads it created.
   - Invariants:
     - Never stops the thread before the given function finishes; ending the loop is the runtime's responsibility.
     - The provider never sees exceptions from inside the loop function; the loop function catches all of them.
2. **Cross-thread task channel.**
   - Responsibility: Allows other threads to post tasks to the loop and wake it.
   - Owned by the loop (core), not by the execution environment. Implemented as a post queue plus backend wakeup (ADR-001 §6, ADR-002). Defined as a seam, but its default implementation is not swapped to `thread_system` (see §2 table).
3. **Offloading executor.**
   - Responsibility: Offloads long-running work from inside a callback to another thread and posts the result back to that connection's loop.
   - Name-resolution workers also sit behind this seam (ADR-008).
   - Runtime-internal paths do not use this executor except for name resolution (ADR-006 §6).

Illustrative sketch (shape only):

```cpp
// Example: names and signatures are not final
class loop_thread_provider {
 public:
  virtual ~loop_thread_provider() = default;
  // fn runs once. wait() on the returned handle blocks until fn returns.
  virtual result<thread_handle> spawn(std::string_view name,
                                      move_only_function<void()> fn) = 0;
};
```

### 2. Default Configuration: Filling the Seams with `thread_system`

| Facility | Used in Default Configuration | Where Used | Not Used and Why |
|----------|-------------------------------|------------|------------------|
| Thread lifetime | `thread_base`-derived worker. Receives the loop function at construction. `should_continue_work()` returns `true` only while "not yet run." `do_work()` runs the loop function once and returns success. No wake interval is set | Loop thread provider | `before_start` (`R3-C60`) is not used. `thread_base`'s condition wait is not used for wakeups (`R3-C57`) |
| Cross-thread task queue | Not used | N/A | The loop sleeps in the backend wait call and cannot wait simultaneously on `job_queue`'s condition variable. The lock-free queue is in unmerged modified files (`ASM-01`) |
| Work pool | One `thread_pool`. Worker count is a configurable value ≥ 1, created lazily on first name resolution or offload (§3-11, Rev 4). Uses default `job_queue` (`R3-C101`), started once and stopped once | Name-resolution worker, offloading executor | Restart (`R3-C17`, `R3-C18`, `R3-C102`), backpressure queues and policies (`R3-C29`–`R3-C31`), and typed pools are not used |
| Executor interface | Accepts `common_system` `IExecutor` (`R3-C86`) as the public shape of the offloading executor. Default implementation is `thread_pool_executor_adapter` (`R3-C46`) | Offloading executor | Delayed execution (`execute_delayed`) is not used because it sleeps a worker (`R3-C47`) and cannot be cancelled (`R3-C97`). Delays use loop timers (ADR-007) |
| Cancellation token | `cancellation_token` (`R3-C42`). The token stays strictly inside the runtime. User offloaded tasks do not receive the token object; they receive a read-only view (runtime type) exposing only `is_cancelled()` (Rev 5). When a connection closes, the loop thread calls `cancel()`. Since nobody registers callbacks on the token, no user code runs inside `cancel()` | Offloading executor | `register_callback` is not used because there is no deregistration API and callbacks run on the `cancel()` caller thread (the loop, `R3-C43`). `enhanced_cancellation_token`'s timeout uses a thread (`R3-C44`). Internal runtime operation cancellation uses operation-object CAS (ADR-003 §8); no token is allocated per operation (`R3-C25`) |
| Logging context | Explicitly constructs `thread_context` with injected `ILogger` and `IMonitor` (`ASM-17`) | Execution environment's pool and workers | Default constructor (`R3-C61`) is not used |
| Thread naming | Not used (absent, `R3-C59`) | N/A | Runtime sets the name directly at the start of the loop function |

- The `std::thread`-backed provider and simple worker executor live in the test-support target and minimal-build option. The default installed configuration uses the `thread_system` implementation.
- Judgment: Not filling the cross-thread task channel with `thread_system` follows from the reason in the table above (loops sleeping inside the backend). However, the task channel is not the only thing outside `thread_system`: loops, serialization, timers, backpressure, internal cancellation, stop, and reaping also belong to this module (see the table after Context, Rev 5). The earlier sentence ("does not narrow the project premise") read more broadly than the facts and was revised. The user judges the narrowness of `thread_system`'s role relative to the project premise in D9.

### 3. Execution Environment Lifetime Rules (Basis of ADR-003 §5)

**Destroying an execution environment from an outer thread while runtimes are still attached is a supported normal path (Rev 2).**

1. The recommended order is "stop and drop runtimes and components first, then destroy the execution environment." This order is not a strict usage rule; violating it still terminates safely via the procedure in §3-2.
   - Judgment: Making this path a violation would force the compatibility layer and users to coordinate destruction order, failing with diagnostics or termination if missed. Conversely, the procedure in §3-2 is the same work the execution environment already performs (stop runtimes then join). There is no reason to forbid it.
2. **Link handle.** A runtime does not point directly to the execution environment object. Instead, both co-own a small shared object called the **link handle**, which holds:
   - State: `open`, `closing`, `closed`
   - Pointer to the execution environment: null when `closed`
   - List of attached runtimes
   - In-use counter
   - One lock
   - Reap list, reaper thread, and "currently reaping execution environment" slot (§3-10, Rev 4)
   - Whenever a runtime uses an execution environment facility (requesting a loop thread, submitting resolution work, submitting offloaded work), it checks under the link handle's lock whether the state is `open`. If `open`, it increments the in-use counter, releases the lock, calls the facility, and decrements the counter when done. If not `open`, it does not call the facility and returns an "execution environment shut down" error.
   - Users create runtimes from a **handle** (a shared reference to the link handle) issued by the execution environment, not from the execution environment object directly. Thus, attempting to create a runtime after the execution environment object is freed never touches freed memory and returns an error (§3-5 below).
3. **Destruction procedure** (user thread, ADR-003 §1 Judgment (B); internal destruction by a reaper thread is Judgment (D)):
   1. Transition the link handle to `closing`. All subsequent attachments and facility uses fail with an error.
   2. Stop all attached runtimes, identical to runtime `stop()` in ADR-003 §2. Block until all loop functions return and mark each runtime as "stopped (execution environment shut down)." If a caller-driven runtime has no driver, run the stop-only pump (ADR-003 §4-5).
   3. Wait until the in-use counter reaches 0. Because the counter is held only across a single facility call (submission or thread request), this never waits on user code.
   4. If the offloading/resolution pool was created, stop it and join its workers (`R3-C14`). If a `getaddrinfo` call is in progress, this blocks for its duration (ADR-008 §4). A user-supplied `IExecutor` is neither stopped nor joined (see §3-4). Next, if a reaper thread exists, signal it to finish and join it, then destroy any remaining execution environments in the reap list one by one on this thread (§3-10, Rev 4).
   5. Call `stop()` on and join all loop thread workers.
   6. Clear the execution environment pointer in the link handle and transition to `closed`, then free the execution environment object. The link handle itself is freed when the last shared owner (e.g., a surviving runtime handle) drops it.
4. **Handles surviving destruction** (why use-after-free cannot occur):
   - Runtimes, components, and sessions retain only their own internal state and the link handle. No pointer directly targets the execution environment object's memory. The sole path to the execution environment is the pointer inside the link handle, which is cleared in step 3-6 before freeing the object. Step 3-3's counter wait ensures no in-flight call still holds that pointer.
   - Runtime internal state and operation objects were already cleaned up when loop functions returned (step 3-2). Resolution tasks hold weak references to operations (ADR-008 §3), and the internal pool is joined in step 3-4. Therefore, no internal pool code can touch runtime memory after the execution environment is freed.
   - A user-supplied `IExecutor` (ADR-047 §2) is owned by the user; execution environment destruction neither stops nor waits for it (Rev 4). Rules for task wrappers still running on that executor after destruction:
     - The wrapper holds only a shared reference to the link handle, a weak reference to the operation, and a copy of the connection's `cancellation_token`. It never points directly to the execution environment object or runtime internal state. The wrapper does not pass the token copy to user work; it passes only a read-only view (§2 table, Rev 5). Thus user code cannot call `register_callback`, and there is no path where user code runs inside the loop thread's `cancel()` outside the dispatcher's `catch (...)` (`R3-C43`).
     - If the link handle is not `open` or the token is cancelled, the wrapper exits without invoking the user task. If the user task was already running, its result is discarded upon completion. Posting the result back goes through the operation's weak reference and completion CAS (ADR-003 §8).
     - The library must not be unloaded while a user executor still holds wrappers. Document this publicly.
   - Post-destruction call outcomes:
     - Runtime: component creation and `start` return "execution environment shut down." `stop()` and `wait_for_stop()` succeed immediately.
     - Component: `start` returns "execution environment shut down." `stop` succeeds immediately.
     - Session: follows ADR-003 §7 (`send` returns "connection closed").
     - Releasing a handle drops only its own internal state and its link-handle reference.
   - Judgment: `R2-C116` represents the class of defect where cleanup relies on a state flag and skips releasing resources. Here, the link handle owns the very existence of the resource pointer, clearing it before freeing the object, consistent with ADR-004 §4's "resource existence as truth" principle.
5. **Attaching during or after destruction.**
   - If another thread attempts to create a new runtime from the same handle while the link handle is `closing` or `closed`, runtime creation fails with "execution environment shut down" and spawns no threads.
   - If attachment checks `open` and completes just before destruction begins, that runtime becomes a stop target in step 3-2. Checking `open` and inserting into the attached list occur under the same link-handle lock, so an "attached but not listed" state cannot occur.
6. **Destruction from any non-user thread is a violation (F1).** Definition and scope follow ADR-003 §1 Judgment (B) (Rev 4). Forbidden threads are inner threads (of any runtime) and all execution environment threads (whether of this execution environment or another: loop workers, pool workers, reaper threads, inside offloaded work). On detection, emit a diagnostic and call `std::terminate`. Diagnostic content (Rev 5): violation name (`F1`), kind of destroying thread (inner thread, loop worker, pool worker, reaper thread, offloaded work, caller-driven thread), target being dropped (execution environment or legacy component kind), and alternatives ("release from a user thread", "migrate to runtime form"). Emitted through the same channel as F3 diagnostics (§3-10).
   - The initial scope was "loop thread, inside user callback, or pool worker of that execution environment." Expanding to threads of other execution environments follows the judgment under the ADR-003 §1 table (ruling out wait cycles).
   - Judgment: On a thread of this execution environment, steps 3-2 and 3-5 would wait on or join the current thread, leaving no valid forward path. Standard `std::thread`'s destructor likewise calls `std::terminate` on an unjoined thread; this rule matches that precedent.
   - Caught earlier via assertion in debug builds.
7. A runtime does not own the execution environment object; it co-owns only the link handle. Thus dropping a runtime from a user callback never triggers execution environment destruction on a loop thread.
8. Do not place an execution environment in static storage duration (`REQ-TST-07`, F2). The compatibility layer's default execution environment is specified by API compatibility design; constraints on it are in `runtime-architecture.md` §15.2.
9. Omitting the execution environment from runtime creation restricts the runtime to caller-driven mode. No threads are created, and name resolution uses an injected resolver (ADR-008) (`REQ-RT-17`).
   - Dropping the last handle of a legacy component (ADR-041 §2) on the driving thread of a caller-driven runtime (inside `run_once`) has no owning execution environment and therefore no reap list to hand off to; thus it is F1 (ADR-003 §1 Judgment (C), Rev 4).
10. **Reap list and reaper thread (Rev 4).** When a handle owning execution environment X (the deleter of a legacy component, ADR-041 §3) is dropped on a thread belonging to another execution environment Y, X's destruction is handed off to Y.
    - **Enqueue.** The deleter initiates component stop (non-blocking), inserts X into Y's reap list under Y's link-handle lock, and returns. Accepted while Y is `open` or `closing`. While any thread of Y is alive, Y cannot become `closed` (step 3-3-6 runs after all of Y's threads are joined), so enqueuing in `closed` cannot occur and is asserted against.
    - **The processor is Y's dedicated reaper thread, not a pool worker.** The first enqueuer while Y is `open` creates the reaper thread via the loop thread provider (lazy creation, `ASM-101`). If Y is `closing`, no reaper thread is created; entries enqueued then are drained by the destroying thread in step 3-3-4.
      - Judgment: If a pool worker destroyed X, that worker would block on X's loop return and any in-flight `getaddrinfo` (ADR-008 §4). With 1 pool worker (§3-11), Y's name resolution and offloading would stall for an unbounded time (user callback duration, OS resolver timeout). A dedicated reaper thread keeps Y's loops and pool independent of reaping.
    - **Reaper thread work.** Pops one X from the list, records X in the "currently reaping execution environment" slot, destroys X via §3-3, and clears the slot. Because the reaper is an outer thread, it may block on X's runtime stop and joins (ADR-003 §1 Judgments (A), (D)). Any other legacy handle dropped during X's destruction (e.g., W captured in X's callback) sees this thread as Y's thread and enqueues back onto Y's reap list without blocking. Clears the slot before exiting.
    - **Destroying Y.** In step 3-3-4, after joining the internal pool, signal the reaper thread to exit and join it. The reaper finishes its current item and exits. The thread destroying Y then destroys any remaining items in the reap list one by one via §3-3. Legacy handles dropped during that process follow ADR-003 §1 Judgment (C): if the destroying thread is a user thread, they are destroyed inline; if it is another execution environment P's reaper thread, they enqueue onto P's list. In neither case do they re-enter Y's list.
    - **Invariants.**
      - I1. Only threads of Y enqueue onto Y's reap list (ADR-003 §1 Judgment (C)).
      - I2. Once step 3-3-2 (Y's loop functions return) and step 3-3-4 (internal pool join and reaper thread join) finish, no thread of Y runs user code or destruction. Hence when step 3-3-4 completes, Y's reap list is empty and stays empty.
      - I3. Only one handle owns X and it is dropped once; therefore X enters any reap list at most once.
      - I4. When Y's destruction returns, the destruction of every X ever placed on Y's reap list has also returned. Each X's destruction joins all of X's threads, so no threads created by X survive Y's destruction (`REQ-RT-22`, `REQ-TST-07`). Because Y owns the list, no X is silently lost. While X waits in the list (before reaping), X's threads remain alive—not detached, bounded by Y's destruction.
    - **Deadlock analysis (judgment).**
      - X's callback waiting on Y during X's destruction: X's callback runs on an inner thread. All blocking library calls only initiate and return, and releasing a legacy handle enqueues onto X's list and returns, so the library introduces no wait. Waiting on Y's loop via a user lock is user responsibility, equivalent to blocking in a callback (`REQ-IO-24` violation). Because reaping runs on a separate thread from Y's loop, it does not block Y's loop.
      - Chain Z → Y → X (Z's reaper destroys Y, which joins Y's reaper while Y is destroying X): each wait waits on the next execution environment in the chain. Without a cycle, the chain is finite and terminates. Total time is the sum of destructions in the chain and is not runtime-bounded (same class as ADR-003 Consequence 5).
      - Cycle (X's reaper destroys W while W's reaper destroys X): arises when two components mutually hold each other's last handles (callback capture cycle) and break the cycle inside their own callbacks. The library cannot prevent this, so it detects it.
    - **Cycle detection (F3).** Before any destruction joins execution environment Q's reaper thread, if the destroying thread is execution environment P's reaper thread, follow the "currently reaping execution environment" slots starting from Q. Reaching P proves a cycle. Emit a diagnostic (component kinds in the cycle, rule, alternatives "break callback capture cycles from a user thread", "migrate to runtime form") and call `std::terminate`. Slots are read and written under the link-handle lock. No check is needed when the destroying thread is a user thread (no library wait waits on a user thread).
      - Why no cycle is missed (judgment): Every reaper thread in a cycle executes "write slot → proceed with destruction → traverse slots before join." The thread that performs the latest slot write begins its traversal strictly afterward and therefore observes the full cycle. Because writes and reads go through the same link-handle lock, this ordering is visible.
      - Why no false positives occur (judgment): An execution environment with a non-empty slot has a live reaper thread and has not finished destruction, so the slot pointing to it has not yet changed. Thus all edges traversed at the time of the last read hold simultaneously. Since P's reaper thread is alive while reading, any path reaching P is a genuine cycle.
      - Judgment: F3 is handled like F1. Without the reaping mechanism, this usage would already have hit F1 on the first release. Without detection, both reaper threads would remain alive forever (`REQ-TST-07` violation), undetected until process exit.
    - **Instrumentation and failure.** Reap list length, reaped count, reaper-thread creation failure count, and cumulative count of releases enqueued onto the reap list (legacy releases routed through the reap path, `api-compatibility.md` K-12) are exposed via ADR-012's registration point. The enqueued counter is incremented under the link-handle lock on enqueue. Judgment: Although the reap path is permitted, it is an ownership pattern close to F1, so operators can monitor how often it occurs before hitting F1 (F1 and F3 terminate after diagnostics and cannot be observed via counters). If creating the reaper thread fails, log a warning and leave the item in the list; retry on the next enqueue, and if still uncreated, step 3-3-4 drains it.
11. **Pool worker count and lazy creation (Rev 4).**
    - Pool worker count is a configurable value ≥ 1, tentatively defaulting to 2 (ADR-008 §2). Choosing 1 means one slow query blocks other resolutions and offloads on that execution environment (ADR-008 §2 judgment). Legacy per-component execution environments use 1 (ADR-041 §2).
    - The pool is created on the first name-resolution or offload submission, once under the link-handle lock inside §3-2's "open check and in-use counter" region. Concurrent first submissions create only one pool. In `closing`, no pool is created and "execution environment shut down" is returned.
    - First submission typically comes from a loop thread (resolution on connect start), so pool creation and reaper creation (§3-10) can happen on a loop thread. For this not to count as blocking ("waiting on another thread's progress", ADR-003 §2), thread startup must not wait for the new thread to become ready. There is no research evidence for this (`ASM-101`, `PV-09`). If false, create the pool and reaper thread at execution environment construction time (user thread), increasing a legacy component's threads from 1 to 3.
    - If pool creation fails, that resolution or offload fails with "resource exhausted" and retries on the next submission.
    - If no pool was created, step 3-3-4 has nothing to stop or join.

### 4. X-01: Global Lookup in `thread_context`

- When creating a `thread_pool` or worker, the execution environment never uses `thread_context`'s default constructor. It explicitly constructs `thread_context` from its injected `ILogger` and `IMonitor` (or no-op implementations if none were injected).
- Whether an explicit constructor exists is not in the research (`R3-C61` documents only the default constructor). Tracked as `ASM-17` and verified in `PV-09`. Second-pass verification (V2-E-04) reported an explicit constructor taking logger and monitor in the baseline commit source; once elevated to a claim in the research document, `ASM-17` closes (Rev 5; supplementing research is outside this document).
- Default-argument paths: V2-E-04 reported that `thread_pool` and `thread_worker` constructors take `thread_context` as a default argument, and that the pool builder falls back to default construction (not yet a research claim). The execution environment always passes `thread_context` explicitly when constructing pools and workers and never uses the builder (Rev 5). The check in Consequence 3 covers these paths.
- Global logger in `thread_base`: V2-A-04 reported paths in `thread_base` (backoff, stop failure) that use a global logger singleton independent of `thread_context` (not yet a research claim). Judgment: Because the default configuration always succeeds in `do_work()`, catches all exceptions (§2, §5), and does not override `after_stop()`, those paths are never reached. Include call sites of this logger in the `PV-09` re-read.

### 5. User Callback Exceptions (Unchanged from Initial Decision)

**Where caught.** User callbacks are invoked from a single place: the dispatcher (ADR-003 Consequence 1). The dispatcher catches all exceptions with `try { ... } catch (...)`, regardless of whether they derive from `std::exception` (`REQ-RT-15`).

**Default policy: terminate that connection.**
- If a connection-associated callback (receive, writability change, connect success) throws, execute in order:
  1. Close the connection immediately (abortive close, ADR-003 §6).
  2. Invoke the error callback once with a "callback exception" error.
  3. Invoke the close notification.
- If the error callback or close notification throws, do not invoke further callbacks; continue connection cleanup.
- If a server's accept callback throws, close that new session immediately; the server continues accepting.
- If a non-connection callback (runtime-level notification) throws, log only.
- In all cases, log the exception kind (and `what()` if available, passed through the text-field rule in ADR-012 §6) at warning level and increment the "callback exception" counter. Never sleep or retry (`REQ-RT-21`).

**User handler.**
- Runtime options may provide `on_callback_exception(exception_ptr, context)`.
- Instead of the default policy, the handler returns either "keep connection" or "close connection."
- To terminate the process, the user calls `std::terminate` inside the handler.
- Any exception thrown by the handler itself is caught, logged, and the default policy is applied.

**Runtime-internal exceptions and execution environment work.**
- The loop function, resolution worker tasks, and offloading task wrappers are all wrapped in `catch (...)`, so no exception ever escapes into `thread_system`'s worker loop (`R3-C21`) or out of a thread.
- If an offloaded user task throws, log it and deliver a "callback exception" error back to the connection.

**Rationale.**
- The legacy contract has no exception-handling rule (`api-migration.md` §5.1).
- Why "close the connection" (judgment): A throwing callback may have left per-connection state (e.g., framing buffers) inconsistent.
- Why not "terminate the process" by default: One connection's failure must not bring down other connections (`REQ-SEC-05`).

### 6. Degree of Dependence on `ASM-01`

| Used Behavior | Supporting Claims | Overlaps Unmerged Modified Files? |
|---------------|-------------------|-----------------------------------|
| Subclassing `thread_base`, overriding hooks, `start`/`stop` | `R3-C55`, `R3-C56`, `R3-C58`, `ASM-19` | No |
| Constructing `thread_pool` with explicit context | `R1-C95`, `ASM-17` | No |
| Default `job_queue` (unbounded) | `R3-C101` | No |
| Task submission, single start, single stop | `R3-C07`, `R3-C14` | No |
| `thread_pool_executor_adapter`, `IExecutor::execute` | `R3-C46`, `R3-C86` | No |
| `cancel` and `is_cancelled` on `cancellation_token` | `R3-C42` | No |

- Not used: restart, draining queued tasks on stop, worker exception handling, backpressure queues, lock-free queues and hazard pointers (modified files, `R3-C02`), token callbacks, delayed execution.
- Judgment: Dependence on `ASM-01` is low. Used behaviors do not overlap the 4 modified files (scope document §2), and the default configuration sits behind a seam so it can be swapped to `std::thread`.
- However, the dependency surface is wider than the initial decision; `thread_base` lifetime behavior is verified separately via `ASM-19`.

## Changes Needed in `thread_system` (Upstream Modification Candidates)

Identifiers U1–U7 in this table are local to this ADR and distinct from security decisions U-1–U-11 in the roadmap (Rev 5).

`thread_system` is owned by the same user. The items below are workarounds in this design that can be removed if accepted upstream. None is a prerequisite for this design; U2 alone improves the safety of the default configuration.

| ID | Change | Reason | Workaround When Absent |
|----|--------|--------|------------------------|
| U1 | Add a `protected` or public wakeup hook (`notify`, etc.) to `thread_base` | `R3-C57`. Cannot assign new work and wake after startup | Create a new worker per loop and do not reuse it |
| U2 | Define behavior when `thread_base` is destroyed on its own thread (diagnostic + terminate, or safe detach) | `R3-C58`. Not investigated in R3 §4 | Execution environment forbids and detects destruction from non-user threads (§3-6) |
| U3 | Explicit constructor of `thread_context` (logger, monitor) | `R3-C61`, X-01 | If absent, switch according to `PV-09` outcome |
| U4 | Thread naming support | `R3-C59` | Runtime sets thread names directly |
| U5 | Catch non-`std::exception` exceptions in workers and treat as task failure without backoff | `R3-C21`, `REQ-RT-15` | All task wrappers enclose work in `catch (...)` |
| U6 | Propagate `before_start()` errors as `start()` errors | `R3-C60` | Do not use `before_start` |
| U7 | Align `IExecutor` header examples with actual signatures | `R3-C87` | Do not rely on header docs as evidence |

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| Project premise (D9, recommendation awaiting user confirmation) | Tension. `thread_system` and `common_system` own the thread vessel (loop threads), blocking work pool (name resolution, offloading), cancellation notification, and executor interface. Loops, task channels, serialization, timers, backpressure, internal cancellation, stop, and reaping are built directly by this module (table after Context, Rev 5). Option (f), which is closer to the request wording, is surfaced for user decision along with its rejection rationale |
| `REQ-RT-15` | Satisfied (§5) |
| `REQ-RT-22`, `REQ-RT-24` | Satisfied (§3-3, §3-10 I4) |
| `REQ-RT-23` | Satisfied (§3-6, ADR-003 §1 Judgment (B)) |
| `REQ-RT-25`, `REQ-RT-26` | Satisfied (§3-4, §3-5) |
| `REQ-RT-27` | Satisfied (cycle detection F3 in §3-10). If `PV-14` fails and §3-10 is withdrawn, withdraw together with the requirement |
| `REQ-RT-16` | Satisfied (pool is started once) |
| `REQ-RT-17` | Satisfied (core does not link against `thread_system`, §3-9) |
| `REQ-RT-20` | Satisfied. Threads = N loops + resolution/offloading workers. When multiple runtimes share one execution environment, worker counts do not add up |
| `REQ-TST-07` | Satisfied. All threads are joined on execution environment destruction. Threads of execution environments on the reap list are also joined when the owning execution environment is destroyed (§3-10 I4). Violations (F1, F3) are detected and terminate |
| `REQ-TST-07`, `REQ-OBS-01` (X-01) | Satisfied via §4. Relies on `ASM-17` and on the judgment (§4) that `thread_base`'s global logger path is never reached; both are verified by `PV-09` |
| `REQ-BUF-09` | Satisfied (ADR-006 §6) |
| `REQ-SEC-05` | Satisfied (callback exception terminates only that connection) |
| Legacy pool injection API (`R1-C93`, `R1-C95`) | Deferred to API design (`REQ-API-14`): a path now exists to accept a user pool as the execution environment's offloading executor; it is not used for loop threads |

## Consequences (Obligations and Constraints)

1. Build targets: runtime core (no `thread_system` dependency), `thread_system` integration (default implementation of execution environment), and test support (includes `std::thread` implementation, not installed). The default installed configuration combines core and integration.
2. Public API documentation states execution environment lifetime rules (§3) and exception policy (§5). Error values must include "callback exception."
3. Every `thread_context` created by the runtime and execution environment is constructed explicitly. Check items: 0 calls to the default constructor, 0 calls omitting the `thread_context` argument in `thread_pool`/`thread_worker` construction, and 0 uses of the pool builder (§4, Rev 5).
4. Loop functions, resolution tasks, and offloading wrappers are enclosed in `catch (...)`. Check item: every function object submitted to `thread_system` passes through the shared wrapper.
5. The shared wrapper sets the owning execution environment marker (ADR-003 §1) for the duration of the task and restores it afterward, including for tasks submitted to a user-supplied executor (Rev 4).
6. Reap list, reaper thread, and cycle detection (§3-10) are part of the execution environment implementation; the `std::thread` implementation (Alternative (c)) follows the same rules (Rev 4).

## Cost of Reversal

Low. Default configuration vs. Alternative (c) differs by one seam implementation, which also reflects that `thread_system` is a swappable component (table after Context). Exception policy and execution environment lifetime rules are public contracts, so their reversal cost is medium.

## Pre-Verification

- `PV-09` `thread_system` re-verification and `thread_base` loop worker test.
  - Re-read (expanded in Rev 5 to include `thread_context` default-argument paths in `thread_pool`/`thread_worker`, pool builder, and call sites of the global logger used by `thread_base`): On the `thread_system` baseline branch at implementation start, re-read `R3-C07`, `R3-C14`, `R3-C55`–`R3-C58`, `R3-C101`, and `thread_context`'s constructors, and promote findings to claims in the research document (`ASM-01`, `ASM-17`).
  - Build: The `thread_base`-derived worker from §2's table and a loop thread provider backed by it.
  - Verify (1): After the loop function returns, does the worker enter a condition wait without consuming CPU (`ASM-19`)?
  - Verify (2): Does `stop()` from another thread wake and join that worker?
  - Verify (3): What happens when another thread calls `stop()` while the loop function is running? Expected: `on_stop_requested` is called and join waits for loop exit.
  - Verify (4): 1,000 create/stop cycles under TSan and LSan produce zero reports.
  - Verify (5): Destroying the execution environment from a non-user thread (ADR-003 §1 Judgment (B)) is detected.
  - Verify (6): Do `thread_pool` startup and `thread_base` worker startup wait for the new thread to become ready (`ASM-101`, Rev 4)? Check by source inspection and timing startup calls.
- `PV-14` Reap list, cycle detection, lazy pool creation, and user executor path (Rev 4). Details in `runtime-architecture.md` §13.
  - Decision-changing outcomes:
    - If (1) or (2) fails expectations (worker busy-waits or join hangs), switch the loop thread provider's default implementation to `std::thread`, keep `thread_system` for the resolution/offloading pool, and request upstream changes U1 and U2.
    - If no explicit `thread_context` constructor exists (`ASM-17` false), switch the entire execution environment to the `std::thread` implementation and request U3. Note that this corresponds to Option (e) (not using `thread_system`), not Alternative (c) (which still uses `thread_system` for resolution/offloading), because the resolution pool also reaches the global registry via `thread_context` (corrected from "(c)" in Rev 5), violating `REQ-TST-07` and `REQ-OBS-01`.
    - In both cases, notify the user because the answer to D9 changes.

## Conditions for Re-evaluation

- If `PV-41` discovers a consumer whose components mutually capture each other's handles in callbacks (which could hit F3, §3-10).
- If `PV-14` shows cycle detection misses a cycle or produces false positives, withdraw §3-10 and make legacy release from another execution environment's thread F1 as well.
- If the user selects "core owns threads directly" (Alternative (c)) in D9.
- If `thread_system` gains U1 (wakeup hook), revisit reusable workers and moving the cross-thread task channel into `thread_system`.
- If callback executor delegation (ADR-002 re-evaluation condition) is added, redesign defenses against `R3-C16`, `R3-C21`, and `R3-C31` because a user pool then enters runtime-internal paths.

## Revision History

- **Rev 1 (2026-12-06).** Revised per team-lead request.
  - What changed:
    - Demoted initial decision ("scope is (c): `std::thread` for loop threads, `thread_system` only for resolution and offloading helpers") to Alternative (c).
    - Changed recommendation to (d) "default configuration behind a seam."
    - Added the execution environment object and its lifetime rules (§3).
    - Added the per-facility `thread_system` usage table (§2), `thread_base` re-evaluation table, and upstream change list U1–U7.
    - Added `ASM-19` and expanded `PV-09`.
  - Why changed:
    - Narrowing the project premise ("provide concurrency control using `thread_system`, etc.") is a user decision (D9), not a designer's.
    - Re-examining the four `thread_base` issues cited in the initial decision (`R3-C57`, `R3-C21`, `R3-C60`, `R3-C58`) showed all four can be worked around (re-evaluation table). Supporting claims were preserved.
    - Moving thread ownership to the execution environment eliminates `detach` in ADR-003.
  - Unchanged: Exception policy (§5), X-01 handling (§4), and the principle that runtime-internal paths do not rely on user pools (ADR-006 §6).
- **Rev 2 (2026-12-06).** Resolved a contradiction found by the requirements owner while writing `REQ-RT-24` between §3-1 ("execution environment outlives attached runtimes" as a usage rule) and §3-2-1 ("destruction stops attached runtimes" as a normal path).
  - Decision: Made destroying the execution environment from an outer thread while runtimes are attached a **normal path**; downgraded §3-1 to "recommended order."
  - Added: Link handle (§3-2), destruction state transitions and in-use counter wait (§3-3), post-destruction handle outcomes and use-after-free safety rationale (§3-4), attachment during destruction (§3-5), and "execution environment shut down" error.
  - Unchanged: Destruction from an inner thread is a violation that detects and terminates (§3-6); static storage prohibited (§3-8).
- **Rev 4 (2026-12-06).** Incorporated feedback from API compatibility design (`api-compatibility.md` §13 K-01, K-03, K-04, K-05, K-11).
  - Accepted K-01 with modification (§3-10): instead of "Y's pool worker destroys X" (which would stall Y's name resolution unboundedly when pool worker count is 1), added one lazily created reaper thread per execution environment, cycle detection (F3), enqueue vs. `closing` race handling, and zero-threads-after-destruction invariants (I1–I4).
  - K-03: Moved the "inner thread" definition in §3-6 to ADR-003 §1 Judgment (B) and expanded scope to threads of other execution environments (previously "loop thread, inside user callback, or pool worker of that execution environment").
  - K-04: Allowed pool worker count of 1 and lazy creation (§3-11, §2 table); added `ASM-101` and `PV-09` verify (6).
  - K-05: Destruction does not join user-supplied `IExecutor`; narrowed §3-4 pool join to the internal pool and documented wrapper rules.
  - K-11: Noted in §3-9 that legacy release on a caller-driven runtime's driving thread is F1.
  - Updated §3-2 link-handle fields, §3-3-4, Consequences 5–6, re-evaluation conditions, and `PV-14`.
  - Added `REQ-RT-22`–`REQ-RT-27` to the requirements table (closed traceability gaps).
- **Rev 5 (2026-12-06).** Addressed findings from second-pass cross-verification (`reviews/v2-plan/`); dispositions recorded in `reviews/v2-plan/dispositions/arch-core.md`.
  - J2, V2-E-03: Added "What `thread_system` Owns vs. What This Module Builds Directly" table after Context and Option (f) (upstream extension) with rejection rationale and evidence gaps; revised the judgment under §2's table and the D9 row in the requirements table (removing earlier claims that only the task channel was in core and that the premise was not narrowed).
  - V2-A-03: Passed a read-only view instead of the token object to user offloaded tasks (§2 table, §3-4).
  - V2-E-04: Corrected the fallback when `ASM-17` is false from (c) to (e), and added default-argument paths to §4, Consequence 3, and `PV-09`.
  - V2-A-04: Documented `thread_base`'s global logger path in §4, the requirements table, and `PV-09`.
  - V2-A-12: Added the grep caveat to the `R1-C92` citation in Context. V2-E-23: Noted that U1–U7 are distinct from security decisions U-1–U-11.
  - Same day: Accepted `api-compatibility.md` K-12, adding the cumulative enqueued-release counter to §3-10 instrumentation; added explicit diagnostic fields to F1 in §3-6 (matching F3).
  - Same day: Specified in §5 that logging `what()` passes through ADR-012 §6's text-field rule (log-forging defense).
  - Same day (narrow re-verification `v2-recheck-de.md`): Aligned Option (d)'s phrasing ("satisfies the project premise") with the Tension judgment in the D9 row of the requirements table.
