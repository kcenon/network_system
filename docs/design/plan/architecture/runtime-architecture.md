---
doc_id: "NET-ARCH-006"
doc_title: "Core Runtime Architecture"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# Core Runtime Architecture

> Status: Proposed (2026-12-06, Rev 5). Not yet approved by the user. The scope of `thread_system` (§7, ADR-009) requires user confirmation (Scope Document D9).
> Conventions: `../../meta/plan-conventions.md`. Scope: `../charter/scope.md` (written on top of the recommendations D1–D9 in §6).
> Inputs: `../requirements/index.md` (§4 decision bundles, §3.2 X-01–X-09), `runtime.md`, `testability-build.md` §2.1 & §4, `api-migration.md` §2.3–2.5 & §4, `tls-protocol-security.md` §2.18 & §5.
> Individual decisions live in `adr/ADR-001`–`ADR-012`. This document integrates those decisions into a single structure, traces them to requirements, and states the constraints imposed on other design documents.
> Decisions for TLS, protocols, public API compatibility, packaging, and ABI are not made here (ADR-020 onward). §15 specifies what those documents must follow.

## 0. How to Read This Document

- Interfaces are specified by responsibilities and invariants. Short C++ declarations appear only where explicitly marked "Example"; examples do not fix exact names or signatures.
- "Judgment" denotes a design call that does not follow directly from a research claim; its rationale is recorded alongside it.
- `PV-nn` denotes a pre-verification item to be executed before finalizing decisions. These move into `WBS` tasks in the detailed plan (§13).
- `ASM-15`–`ASM-19`, `ASM-100`, and `ASM-101` are newly proposed assumptions from this document. Because their number ranges belong to `runtime.md`, §14 requests registering them in §3 of that document.

## 1. Design Pillars

The following eight pillars drive the remaining decisions (decision documents in parentheses):

1. **The internal abstraction is a completion model.** Operations are submitted with attached buffers and complete exactly once. Windows uses IOCP, Linux uses edge-triggered epoll, and macOS uses `EV_CLEAR` kqueue. `io_uring` is deferred (ADR-001).
2. **Each connection is pinned to a single loop thread.** All completions, timers, user callbacks, and TLS calls for a connection execute on that thread. Serialization and ordering arise from structure (ADR-002).
3. **Blocking behavior is determined by calling context.** No public call blocks on a loop thread or inside a callback. On external threads, only `stop`, `wait_for_stop`, and destructors block (ADR-003).
4. **Cleanup is driven by resource presence.** Every termination path calls the same cleanup function, which inspects resource ownership rather than state flags (ADR-004).
5. **One outbound queue and one drain function per connection.** Output from TLS and upper protocols passes through the same queue (ADR-005).
6. **Backpressure is accounted for by the runtime.** Send saturation fails immediately without blocking, rather than relying on `thread_system` pool queues (ADR-006).
7. **Every source of non-determinism is injected per instance.** Backend, system calls, clock, resolver, PRNG seed, and logger—there is no global state (ADR-007, 008, 011, 012).
8. **Threads are owned by an execution environment outside the runtime.** The core defines only seams: a loop-thread provider, a cross-thread work channel, and an offload executor. The default product configuration fills these seams with `thread_system`. The runtime never joins any thread; all threads are joined when the execution environment is destroyed on an external thread (ADR-009, ADR-003 §5).

## 2. Layers and Components

### 2.1 Layer Diagram

![Core runtime layer diagram](../assets/diagrams/runtime-layers.svg)

### 2.2 Build Target Boundaries

| Target | Contents | Dependencies |
|--------|----------|--------------|
| Runtime Core | Loop, connection, timer, buffer, dispatcher, interfaces (`io_backend`, `clock_source`, `resolver`, execution environment seams) | `common_system` (`Result`, `ILogger` interface) |
| OS Backends | epoll, kqueue, and IOCP backends, platform socket layer, default `sys_api` implementation | Runtime Core, OS |
| Integration (Default Execution Environment) | `thread_base` loop-thread provider, resolve/offload pool, default resolver, offload executor, queued logger, monitor adapter | Runtime Core, `thread_system`, `common_system` |
| Test Support (Not Installed) | `sim_backend`, `sys_api` injection decorator, fake clock, fake resolver, internal state inspection, `std::thread` execution environment | Runtime Core |

- The Runtime Core target does not include OS backends, ensuring test executables linked only with the simulation backend contain no OS socket implementations (`REQ-TST-02`, ADR-011 §1).
- The Runtime Core does not link against `thread_system` (`REQ-RT-17`, ADR-009 §1).
- The Test Support target is excluded from default builds and install packages (`REQ-TST-09`).

## 3. Component Responsibilities and Invariants

### 3.1 `runtime` (Loop Group)

- Responsibilities: Creates and owns `N` loops. Configures the driving mode (thread-driven or caller-driven). In thread-driven mode, requests loop threads from the execution environment's provider without owning those threads. Distributes the injected backend factory, clock, resolver, logger, hooks, exception handler, and seed source to each loop. Assigns components to loops (round-robin).
- Invariants:
  - `N` does not change after construction (ADR-002 §1).
  - The only threads requested by a runtime are `N` loop threads (in thread-driven mode). Resolve/offload workers belong to the execution environment and are shared across runtimes (`REQ-RT-20`).
  - The runtime uses no static objects or global registries (`REQ-TST-07`).
  - The runtime never joins any thread and does not hold shared ownership of the execution environment (ADR-009 §3).
  - Releasing the last reference to a runtime follows the context rules of ADR-003 §2 and §5.

### 3.1.1 Execution Environment

- Responsibilities: Owns the loop-thread provider, the resolve/offload pool, and the offload executor. The default implementation is the `thread_system` implementation in the Integration layer (facility table in ADR-009 §2).
- Invariants:
  - Connects to runtimes solely through a shared "link handle" object. A runtime never points directly to the execution environment object. Users construct runtimes from the handle (link handle) issued by the execution environment.
  - Destruction is permitted only on a user thread (ADR-003 §1 Judgment (B)). Sequence: transition link handle to "closing" → stop attached runtimes (normal path even if runtimes remain attached) → wait until the in-use count reaches 0 → if the internal pool was created, stop and join it → finish and join the reaper thread, then destroy any execution environments remaining in the reap list → join loop workers → clear the link handle and transition it to "closed" → free memory (ADR-009 §3-3).
  - Handles surviving destruction never touch freed memory. `start` and creation on runtimes and components return an "execution environment terminated" error, and `stop` succeeds immediately. Sessions follow ADR-003 §7. Attempting to attach during or after destruction returns an "execution environment terminated" error (ADR-009 §3-4, §3-5).
  - The recommended order is to stop and release runtimes before destroying the execution environment, though this is not a hard usage rule.
  - Destroying an execution environment on a non-user thread (any inner thread, or any thread belonging to any execution environment) emits a diagnostic and calls `std::terminate` (F1, ADR-009 §3-6, ADR-003 §1 and §5).
  - Reap list (Rev 4): If a legacy-style handle owning execution environment X is released on a thread of another execution environment Y, X is placed on Y's reap list and destroyed by Y's reaper thread. When Y's destruction returns, all threads of every X on the reap list have also been joined. Cycles between reaper threads are detected and terminated (F3). ADR-009 §3-10.
  - Pool worker count is a configurable value ≥ 1, and the pool is created lazily on the first resolve or offload request (Rev 4, ADR-009 §3-11).
  - A user-supplied `IExecutor` is neither stopped nor joined by execution environment destruction. Late task wrappers running on that executor inspect only the link handle and weak references (Rev 4, ADR-009 §3-4).
  - Must not be placed in static storage duration.

### 3.2 `loop`

- Responsibilities: Drives iterations on a single thread. Each iteration follows a fixed sequence (ADR-002 Consequence 3).

![Five stages of a single loop iteration](../assets/diagrams/runtime-loop-cycle.svg)

- Invariants:
  - At most one thread drives a loop at any given time (driving token). If `run_once` is called concurrently in caller-driven mode, the second caller fails to acquire the driving token and returns immediately.
  - The slot table, pending-operation table, timer heap, `ready_list`, and `deferred_list` are accessed solely by the thread holding the driving token. Other threads submit requests only via the post queue.
  - Runtime self-posted tasks are coalesced to at most one per kind per connection (scheduled drain, close request, watermark notification). Post queue length is bounded by a constant multiple of the connection count.
  - Wakeup: Posting from another thread wakes the loop (Linux `eventfd`, Windows `PostQueuedCompletionStatus`, macOS `EVFILT_USER` or pipe; ADR-001 §6).

### 3.3 Dispatcher and Callback Gate

- Responsibilities: The sole point that invokes user callbacks. Copies the callable out of the callback slot (copied under the slot lock, invoked outside the lock), wraps the invocation with the gate and in-flight counter, and catches all exceptions.
- Invariants:
  - No new user callback starts after the gate closes (ADR-003 §4-2, `REQ-RT-10`).
  - Callbacks for a connection start only on that connection's loop thread (`REQ-RT-02`).
  - Notifications for events produced inside a public method are deferred until the currently executing callback finishes (`REQ-RT-06`).
  - Replacing a callback slot from inside a callback routes subsequent dispatched events to the new callable (`REQ-RT-07`, `REQ-API-25`). Because receive notifications for a connection do not start until its connect callback returns, a receive callback installed inside the connect callback receives data starting from the first byte.
  - The dispatcher maintains thread-local context (whether a loop is being driven, callback nesting depth), which ADR-003's blocking rules read.

### 3.4 `io_backend`

- Responsibilities: Operation submission (accept, connect, receive, send, datagram receive/send), registration and deregistration, waiting, completion retrieval, and wakeup.
- Invariants:
  - Every operation completes exactly once: success, error, or cancellation (`REQ-RT-11`).
  - Completions are retrieved on the thread of the loop that submitted the operation.
  - Buffers and OS structures held by an operation remain alive until its completion is processed (`REQ-RT-12`).
  - User data passed to the backend is a token `(slot index, generation)` (ADR-004).
  - Readiness backends never surface `EAGAIN` as an error. While an operation is pending, they drive I/O until `EAGAIN` or until the per-iteration budget is exhausted, leaving the connection on `ready_list` (`REQ-IO-02`, `REQ-IO-03`).

Example (illustrative shape only):

```cpp
// Example: names and signatures are not final
struct io_token { uint32_t slot; uint32_t generation; };
class io_backend {
 public:
  virtual ~io_backend() = default;
  virtual result<void> attach(native_socket s, io_token t) = 0;   // register
  virtual void detach(native_socket s, io_token t) noexcept = 0;  // deregister
  virtual void submit(op_base* op) = 0;     // op owns buffer and completion handler
  virtual size_t wait(std::chrono::milliseconds timeout,
                      completion_sink& out) = 0;  // deliver completions to out
  virtual void wake() noexcept = 0;         // only method callable from other threads
};
```

### 3.5 Slot Table and Pending-Operation Table

- Slot table: One per loop. Each slot points to a connection's internal state and holds a generation counter. Closing increments the generation; slot reclamation happens at the end of the iteration (ADR-004 §2).
- Pending-operation table: One per loop. Owns operation objects. An operation object's memory is freed only after its completion is processed; on IOCP, this happens only after dequeuing the completion packet or upon immediate error from the initiating call (ADR-001 Consequence 3).
- Each operation object transitions its state once via atomic CAS. Backend completion, cancellation, forced completion on stop, and late resolver results all go through this CAS (ADR-003 §8).

### 3.6 `stream_conn`, `datagram_sock`, `listener`

- Common: Pinned to a single loop (ADR-002 §3). Internal state is shared-owned by public handles, pending operation objects, and the loop slot (ADR-005 Consequence 4).
- `stream_conn`:
  - Outbound queue (enqueued from any thread, drained only on the loop thread), byte counter, and watermark state (ADR-005, ADR-006).
  - Single receive buffer (provisional 17 KiB) and one continuously armed receive operation. No receive operation is submitted while receive is paused.
  - Transform layer slot (TLS). When a transform layer is installed, receive views go to the transform layer, and plaintext produced by the transform layer goes to the user callback.
  - Deadline set (connect, read-idle, write-stall, total-idle, close-wait, handshake) backed by a single heap timer (ADR-007 §8).
  - Receive-pause reason set (user, transform layer, protocol adapter) and receive sink (ADR-005 §3, ADR-006 §3).
  - Send byte counter `B` (including reservations) and control byte counter `K` (ADR-006 §1-1).
  - Single cleanup function (ADR-004 §4).
- `datagram_sock`: Datagram queue (byte limit), receive buffer (provisional 64 KiB), sender address. Deadlines are not used because there is no connection lifecycle.
- `listener`: Accept operation, open-connection counter, optional per-remote-address counter table, retry timer for accept resource errors (ADR-006 §4, §5).

### 3.7 Component Core (Server, Client)

- Responsibilities: Stop state machine (running → stopping → stopped), callback gate, remaining-work counter, completion notification (condition variable), and list of owned sub-objects.
- Invariants: Stop starts at most once (CAS). The "stopped" state is reached only after all four conditions in ADR-003 §3 are satisfied.

### 3.8 Timers and Clock

- One binary heap per loop. All timer mutations run on the loop thread. Cancellation results are deterministic. Rescheduling increments the generation (ADR-007).
- One `clock_source` per instance. The loop reads it once per iteration as the loop timestamp.

Example:

```cpp
// Example
class clock_source {
 public:
  virtual ~clock_source() = default;
  virtual std::chrono::steady_clock::time_point now() const noexcept = 0;
};
```

### 3.9 Resolver

- `resolver` interface: `(host, service, address-family hint)` → address list or error. Completion is delivered via loop post. The default implementation calls `getaddrinfo` on a worker in the execution environment's `thread_system` pool (ADR-008).
- Concurrency is counted by the runtime. Requests exceeding the limit are placed in a runtime-owned wait list; if the wait list is full, the request completes immediately with an error (ADR-006 §6).

## 4. Threading Model

### 4.1 Thread Types

| Thread | Created By | Count | Responsibilities | Prohibited Actions |
|--------|------------|-------|------------------|--------------------|
| Loop thread | Execution environment provider (thread-driven; default is a `thread_base`-derived worker) or caller (caller-driven) | `N` | Loop iterations, all connection state mutations, user callbacks | Blocking calls, mutating another loop's state, joining itself |
| Resolve/offload worker | Execution environment's `thread_system` pool | ≥ 1, provisional default 2; created lazily on first resolve/offload (Rev 4) | `getaddrinfo`, user-submitted offload tasks | User callbacks, mutating connection state, destroying another execution environment |
| Reaper thread (Rev 4) | Execution environment's loop-thread provider; created lazily on first reap-list insertion | 0 or 1 | Destroying execution environments on the reap list (ADR-009 §3-10) | User callbacks, mutating connection state |
| User thread | User | Arbitrary | Calling public methods, destroying execution environments | Directly mutating connection state (runtime converts to posts) |

- After its loop function returns, a loop thread never touches runtime memory; it parks inside the execution environment until joined during execution environment destruction (ADR-003 §5, `ASM-19`).
- Definitions of inner thread, external thread, and user thread—and which definition applies to each decision—are centralized in ADR-003 §1 (Rev 4). Pool workers and the reaper thread are external threads, but not user threads.

### 4.2 Thread Ownership for a Single Connection

![Thread responsibilities for a single connection](../assets/diagrams/runtime-thread-sequence.svg)

- Every state mutation on connection C occurs on loop thread L. Thread T performs only enqueuing, slot replacement, and posting.
- The same applies when T is L itself (e.g., `send` inside a callback), except that instead of posting and waking, it can mark the connection "drain on this iteration" directly and omit the wakeup. User notifications still wait until the current callback finishes.

### 4.3 Across Different Connections

- When `N ≥ 2`, callbacks for connections on different loops execute concurrently (`REQ-RT-04`). Callbacks for connections on the same loop are serialized.
- The default `N` is 1 (provisional, ADR-002 §1). This is the provisional answer to the open question "is the default single-loop or multi-threaded?", to be finalized by user confirmation and `PV-02` measurements.

### 4.4 Thread Count

- Threads per execution environment = sum of `N` across attached runtimes (in thread-driven mode) + pool worker count (once created) + reaper thread (1 once created). Independent of connection, server, or client count (in `REQ-RT-20`'s "configured value + fixed constant", the constant is the pool worker count plus 1 reaper thread). A legacy-style standalone execution environment uses 1–3 threads: 1 loop thread plus 1 pool worker and 1 reaper thread only when needed (Rev 4).
- Loop workers are not reused (ADR-009 U1). Therefore, repeatedly creating and releasing runtimes would accumulate exited loop workers until execution environment destruction. Judgment: on the next `spawn`, the execution environment reaps workers whose loop function has already returned via `stop()` and join. Only workers waiting on their condition variable are targeted, so reaping never waits on network I/O or user code; the current thread cannot be a target because its loop function has not returned. This reaping scheme is verified in `PV-09`.
- However, creating a separate runtime per component adds `N` threads per component. §15.2 places a constraint on the public API to make runtime sharing the default.

## 5. Lifecycle of a Single Connection

### 5.1 State Machine (`stream_conn`)

![stream_conn state machine](../assets/diagrams/runtime-stream-conn-states.svg)

- State flags are used only to ensure "cleanup starts once" and to track "what has already been notified." The cleanup function never skips work based on flags (ADR-004 §4).

### 5.2 Creation

- **Client connection**: (1) Public `start`/`connect` creates the connection object, assigns a loop, and posts a "start" task. The call returns immediately (`REQ-IO-24`). (2) The loop invokes the resolver (skipped if an address is already given). (3) For each returned address, creates a non-blocking socket (platform socket layer, §6.3) and submits a connect operation. POSIX checks `SO_ERROR` after writability (`REQ-IO-12`). Windows submits `ConnectEx` on a pre-bound socket and sets `SO_UPDATE_CONNECT_CONTEXT` on completion (`REQ-IO-13`). (4) On failure, tries the next address; if all fail, invokes the error callback (`REQ-IO-22`). (5) On success, applies socket options (`TCP_NODELAY`, keepalive, `REQ-IO-25`). Without a transform layer, dispatches the connect callback and then arms the receive operation. With a transform layer, arms the handshake deadline, arms the receive operation, and starts the handshake; the connect callback is dispatched only after the transform layer reports completion of the handshake and post-handshake checks. If the handshake fails, no connect callback is invoked—only one error callback and one close notification.
- **Accept**: When accept completes on the listener loop (on Windows, `AcceptEx` followed by `SO_UPDATE_ACCEPT_CONTEXT`, `REQ-IO-13`), checks the connection limit. If exceeded, closes with an immediate abort (ADR-006 §4). Otherwise selects a target loop round-robin and posts the socket to that loop for registration. On the target loop, dispatches the connect callback and then arms the receive operation. If the listener has a transform layer:
  - Checks the in-handshake connection limit `H` immediately after accept; if exceeded, closes with an immediate abort.
  - On the target loop, arms the handshake deadline, arms the receive operation, and starts the handshake.
  - Dispatches the connect callback after the handshake and post-handshake checks finish (same as the client path).
  - Both total connection count and per-remote-address count start at accept time, so in-handshake connections are counted (ADR-006 §4, Rev 3). How an accepted socket on Windows is associated with a different loop's IOCP is determined by `PV-07` (`ASM-16`).
- **Adopted handle** (`REQ-IO-27`, Rev 4): The entry point takes the handle together with an initial callback bundle (receive, error, close) (ADR-047 §1).
  - On the calling thread: validates the handle (connected stream socket), configures non-blocking, close-on-exec, and SIGPIPE suppression. On Windows, associates it with the target loop's IOCP ("not supported" if already bound to another port). On failure here, returns an error and leaves the handle with the caller without closing it.
  - On returning success, ownership transfers to the runtime. Posts an "adopt" task to the target loop. On the loop thread: register slot → install callbacks → check connection limit → arm first receive. The limit counter is not a listener's counter: an adopted connection is an independent connection not belonging to a server component, governed by an "adoption group" enforcing total and per-remote-address limits; if no group is provided, it joins the runtime's default group (ADR-047 §1 and Consequence 5, Rev 4). Counters are decremented when cleanup finishes, as in ADR-006 §4. While a listener's counters change only on its single loop, an adoption group's connections span loops, so the group uses an atomic counter and a per-remote-address table under a short lock ("short critical section" in ADR-003 §2). Because the first receive is armed only after callbacks are installed, no event is dispatched without callbacks. If the limit is exceeded, closes with an immediate abort and invokes the error callback (`connection_limit_exceeded` in `network.runtime`) and close notification once each. If registration fails, also aborts immediately and invokes the error callback and close notification once each (the runtime owns the handle and must close it).
  - The connect callback is not invoked (ADR-047 §1). Judgment: bytes buffered in the kernel prior to registration are read by the first receive operation. Whether readiness backends deliver an initial notification when data is already readable at registration time is verified in the backend contract tests (`PV-06`, `PV-14`).

### 5.3 Reading

- Whenever a connection is open and has no active receive-pause reasons (user, transform layer, protocol adapter), one receive operation is continuously armed (ADR-006 §3).
- On completion, passes a borrowed view to the receive sink: the user receive callback (via the dispatcher), the transform layer, or "discard" during graceful close (ADR-005 §3). Once the callback returns, the buffer is reused and the next receive is attempted immediately if budget remains; when the budget is exhausted, the connection moves to `ready_list` (ADR-002 §5).
- 0-byte read (EOF): delivers all remaining data to the sink before signaling EOF. If bytes cannot yet be delivered due to a pause reason, EOF is also deferred. To a transform layer, EOF is delivered as a "transport EOF" event distinct from errors (`REQ-IO-16`, ADR-003 §6). On readiness backends, even after receiving `EPOLLRDHUP`/`EV_EOF`, reading continues until `read` returns 0 (`R5-C10`, `R5-C53`).
- Updates the read-idle deadline reference timestamp (a single store).

### 5.4 Writing

- `send`: under the send lock, check closed → check limit (if exceeded, return "send queue full" error) → enqueue chunk → update byte counter → record high-watermark crossing → post scheduled drain (skipped if already scheduled). Success means enqueued (`REQ-API-17`).
- Enqueuing on layered connections (TLS, protocols) follows ADR-006 §1-1 (Rev 3):
  - The topmost public `send` performs a single admission check `B + r(m) ≤ C` using reservation `r(m)`.
  - Lower layers enqueue without re-checking, deducting from that reservation.
  - TLS self-generated output and protocol automatic responses are accounted for separately under control counter `K ≤ K_max`.
  - Total outbound bytes per connection never exceed `C + K_max`.
- Drain (loop thread): if no write is in flight, gathers chunks and submits a single write operation. Pops completed bytes; on a short write, continues with the remainder (`REQ-BUF-03`). Notifies when dropping below the low watermark.
- Write error (`EPIPE`, `ECONNRESET`, etc.): discards the queue, invokes error callback and close notification (`REQ-API-18`). `SIGPIPE` is suppressed by the platform socket layer (`REQ-IO-10`).
- Write-stall deadline: expires if the queue is non-empty and makes no progress for the configured duration.

### 5.5 Close and Stop

| Action | Pending Outbound Data | Socket Close Method | User Notification |
|--------|-----------------------|---------------------|-------------------|
| Session `close()` | Flushed in full (`REQ-IO-17`) | (If TLS, enqueue `close_notify`) → drain → half-close write side → feed incoming data to sink (discard for plaintext, transform layer for TLS) until termination condition (peer EOF, error, close-wait deadline, transform-layer shutdown complete) → close | One close notification. If terminated by the close-wait deadline, preceded by one error callback (Rev 4) |
| Session `abort()` | Discarded | Close with linger 0 (`REQ-IO-18`) | One error callback (`operation_cancelled` for user `abort()`, or the supplied value for internal `abort(reason)`) followed by one close notification. None if a terminal reason is already recorded (Rev 4, ADR-043 §1). Same for plaintext and TLS |
| Error, deadline expiry, callback exception | Discarded | Linger 0 | One error callback, one close notification |
| Component `stop()` | Discarded | Linger 0 | None. Neither error nor close notification (ADR-003 §4-7, ADR-043 §6, Rev 4) |
| Execution environment destruction (with attached runtimes remaining) | Discarded | Linger 0 | None. Same as `stop()`. Unlike `abort()`, this tears down entire components rather than a single connection (Rev 4) |

- Blocking rules for stop, the stop-only pump, and releasing a runtime on an inner thread are specified in ADR-003. Summary:

![Close and stop() call flow](../assets/diagrams/runtime-stop-flow.svg)

### 5.6 Blocking Behavior of Public Methods (X-02)

The table in ADR-003 §2 is authoritative, with definitions in ADR-003 §1. Summary: the only calls that may block are component `stop()`, releasing the last component handle, `wait_for_stop()` and `try_wait_for_stop()`, and runtime `stop()` and last-handle release (until loop functions return), and only on external threads. On an inner thread, `wait_for_stop()` returns immediately and `try_wait_for_stop()` returns a context error (Rev 4). Execution environment destruction (through thread join) is permitted only on a user thread; destroying it elsewhere is detected and terminates the process (Judgment (B)). Releasing the last reference to a legacy-style component follows Judgment (C). `send` never blocks (ADR-006 §1).

Flow when releasing the last reference to a runtime on an inner thread (ADR-003 §5):

![Flow when dropping the last runtime reference inside a callback](../assets/diagrams/runtime-callback-drop.svg)

## 6. Platform Backends

### 6.1 Backend Summary

| Aspect | Linux epoll | macOS kqueue | Windows IOCP |
|--------|-------------|--------------|--------------|
| Registration | Once with `EPOLLIN\|EPOLLOUT\|EPOLLRDHUP\|EPOLLET` | `EV_ADD\|EV_CLEAR` on `EVFILT_READ` and `EVFILT_WRITE` | Associate with loop's port via `CreateIoCompletionPort` |
| Receive | Readiness flag + `recv` (until `EAGAIN`, within budget) | Same | `WSARecv` (pre-attached buffer) |
| Send | Readiness flag + `sendmsg`/`writev` | Same | `WSASend` (buffer array) |
| Accept | `accept4(SOCK_NONBLOCK\|SOCK_CLOEXEC)` | `accept` + `fcntl` | `AcceptEx` + `SO_UPDATE_ACCEPT_CONTEXT` |
| Connect | Non-blocking `connect` + `SO_ERROR` | Same | Pre-bind + `ConnectEx` + `SO_UPDATE_CONNECT_CONTEXT` |
| Wakeup | `eventfd` | `EVFILT_USER` (`ASM-15`) or pipe | `PostQueuedCompletionStatus` |
| Wait | `epoll_wait` (ms) | `kevent` (`timespec`) | `GetQueuedCompletionStatusEx` (ms) |
| User data | `data.u64` = token | `udata` = token | Completion key = token; `OVERLAPPED` inside operation object |

### 6.2 Completion Emulation on Readiness Backends

![Completion model emulation on readiness backends](../assets/diagrams/runtime-readiness-emulation.svg)

### 6.3 Where Platform Pitfalls Are Absorbed

| Pitfall | Evidence | Absorbed By | Requirement |
|---------|----------|-------------|-------------|
| Stalling in edge-triggered mode after partial read | `R5-C03`, `R5-C05` | Readiness backend drain rule (§6.2) | `REQ-IO-02` |
| Spurious readiness notifications | `R5-C89` | Readiness backend: `EAGAIN` only clears the readiness flag | `REQ-IO-03` |
| Starving other fds while draining | `R5-C06`, `R6-C97` | Loop per-connection budget and `ready_list` | `REQ-RT-21` |
| Stale events for closed fd, lingering registration on dup'd fd | `R5-C13`, `R5-C14` | Slot generation, `EPOLL_CTL_DEL` before close, end-of-iteration reclamation (ADR-004) | `REQ-IO-04` |
| `EINTR` on `close` (no retry on Linux; unconfirmed on macOS) | `R5-C124`, `ASM-04` | Single close wrapper in platform socket layer | `REQ-IO-05` |
| `EINTR` on wait calls (independent of `SA_RESTART`) | `R5-C112`, `R5-C16` | Backend `wait` returns 0 completions on `EINTR` and loop advances to next iteration | `REQ-IO-11` |
| `EINTR` on socket calls | `R5-C112` | Retried in platform socket layer | `REQ-IO-11` |
| Opposite `O_NONBLOCK` inheritance on accepted sockets across platforms | `R5-C21`, `R5-C125` | Platform socket layer: never rely on inheritance; set explicitly on all platforms (`accept4` flags on Linux) | `REQ-IO-06` |
| Close-on-exec race | `R5-C109`, `R5-C110`, `R5-C59` | Creation flags on Linux; `fcntl` immediately after creation on macOS (race remains, documented) | `REQ-IO-06`, `REQ-IO-07` |
| `SIGPIPE` | `R5-C24`, `R5-C58`, `R5-C129` | `MSG_NOSIGNAL` per send on Linux; `SO_NOSIGPIPE` per socket on macOS (`ASM-05`). Never alters global signal handlers | `REQ-IO-10` |
| Transient accept errors | `R5-C22`, `R5-C73` | Listener ignores and submits next accept | `REQ-IO-08` |
| Busy-looping accept at fd limit | `R5-C23`, `R5-C111` | Listener pauses accept and retries on a timer (ADR-006 §5) | `REQ-IO-09` |
| Async connect outcome | `R5-C26` | Platform socket layer: `SO_ERROR` after writability | `REQ-IO-12` |
| Context update after `AcceptEx`/`ConnectEx`, pre-bind for `ConnectEx` | `R5-C73`, `R5-C74`, `R5-C126` | Platform socket layer (Windows) | `REQ-IO-13` |
| When IOCP delivers or omits a completion packet | `R5-C68`, `R5-C70`, `R5-C77`, `R5-C78`, `R5-C79` | IOCP backend: skip-completion-on-success disabled. Free points are solely "immediate start error" or "after dequeuing packet" | `REQ-IO-14` |
| No `OVERLAPPED` reuse; keep alive after cancel until completion | `R5-C69`, `R5-C76` | One `OVERLAPPED` per operation object, owned by pending-operation table | `REQ-RT-12` |
| Pending operations surviving `closesocket` | `R5-C79` | Operation object holds shared ownership of connection internal state | `REQ-RT-12` |
| EOF notification with unread data remaining | `R5-C10`, `R5-C53` | Receive path: read until `read` returns 0 before signaling EOF | `REQ-IO-16` |
| Closing with unread receive data sends RST | `R5-C120` | Graceful close half-closes write side, then reads and discards until peer EOF (§5.5) | `REQ-IO-17` |
| Shared epoll after `fork`; non-inherited kqueue | `R5-C115`, `R5-C116`, `R5-C130` | Documented as unsupported (§15.2) | `REQ-IO-29` |
| Child inheritance of Windows sockets | Uninvestigated (`ASM-12`) | `PV-07` | Windows counterpart of `REQ-IO-06` |

## 7. Integration with `thread_system` and `common_system`

> The decision in this section (ADR-009 Rev 1) requires user confirmation (Scope Document D9; recommendation awaiting user sign-off).

- **Share owned by `thread_system` (Rev 5, Decision J2).** `thread_system` provides two things: the thread container (`thread_base`) and the blocking-work pool (name resolution, offloading). The event loop, connection serialization, timers, backpressure, cancellation, shutdown, reaping, and cross-thread work channel are built directly by this module. The facility table and the "upstream `thread_system` extension" option (f) are in ADR-009.

- The Runtime Core does not link against `thread_system` (`REQ-RT-17`). Instead, it defines execution environment seams (loop-thread provider, cross-thread work channel, offload executor). The default product configuration (Integration layer) fills these seams with `thread_system` (ADR-009 §1, §2).
- Per-facility usage (summary of the table in ADR-009 §2):

| Facility | Default Configuration | Unused Parts |
|----------|-----------------------|--------------|
| Thread lifetime | `thread_base`-derived worker runs the loop function once (`R3-C55`, `R3-C56`) | `before_start` (`R3-C60`), using condition wait for wakeup (`R3-C57`) |
| Cross-thread work queue | Unused; loop's post queue and backend wakeup | Loop sleeps in the I/O backend and cannot wait on `job_queue` simultaneously; lock-free queue is in `ASM-01` modified files |
| Work pool | Single `thread_pool`, default `job_queue` (`R3-C101`), start-once / stop-once (`R3-C14`) | Restart, backpressure queue, typed pool |
| Executor | `common_system` `IExecutor` (`R3-C86`), `thread_pool_executor_adapter` (`R3-C46`) | Delayed execution (`R3-C47`, `R3-C97`) |
| Cancellation token | `cancellation_token::cancel` (`R3-C42`) notifies offloaded tasks of connection close; user tasks receive a read-only view exposing only `is_cancelled()` rather than the token itself (Rev 5) | `register_callback` (`R3-C43`), `enhanced_cancellation_token` timeout (`R3-C44`). Internal op cancellation uses CAS |
| Logging context | Explicitly constructed `thread_context` (`ASM-17`) | Default constructor (`R3-C61`) |

- X-01: The `thread_context` created by the execution environment is explicitly constructed with the injected logger and monitor. The existence of this constructor is `ASM-17` (`PV-09`).
- Runtime internal paths (I/O, timers, shutdown) never enqueue work to the pool. Only name resolution and user-requested offloading use the pool. Resolution runs exclusively on the execution environment's dedicated pool, so silent job-drop paths on executors (`R3-C31`, `R3-C16`) cannot violate runtime invariants (ADR-006 §6).
- Execution environment lifetime rules: §3.1.1, ADR-009 §3.
- A `std::thread`-backed execution environment is kept for tests, minimal builds, and fallback if `PV-09` fails. The original design (core directly owning threads) remains recorded as ADR-009 alternative (c).
- Upstream `thread_system` change candidates U1–U7 are recorded in ADR-009; none are prerequisites.
- Used from `common_system`: `Result<T>` (public API, `REQ-API-11`), `ILogger` interface (`R3-C89`), error code range `-600` to `-699` (`R3-C84`; new constants are needed, §15.2). `event_bus` is not used (ADR-012 §5).

### 7.1 Reliance on `ASM-01` (Baseline Commit on an Unmerged Branch)

The table in ADR-009 §6 is authoritative. The `thread_system` behaviors used by this design (`thread_base`, `thread_pool`, executor adapter, cancellation token) do not overlap with the four files under modification (`safe_hazard_pointer.h`, `lockfree_job_queue.h`, `lockfree_job_queue.cpp`, and their tests; Scope Document §2). Even if `ASM-01` proves false, the impact is confined to one execution environment implementation and can be swapped behind the seam for the `std::thread` implementation. **Dependency level: low.** However, Rev 1 expanded the dependency surface to `thread_base` lifetime behavior (`ASM-19`). Pre-implementation re-verification is performed by `PV-09`.

## 8. Test Seams

ADR-011 is authoritative.

| Seam | Location | Substituted in Tests | Requirement |
|------|----------|----------------------|-------------|
| `sys_api` | Below platform socket layer; per-instance constant table (ADR-011 §5) | `EINTR`, `EAGAIN`, short I/O, errors, spurious readiness, missing IOCP packet, Nth-call failure | `REQ-RT-19`, `REQ-TST-08` |
| PRNG/CSPRNG test translation unit (Rev 5) | OS-call portion of `crypto_random`; swapped at link time in test builds only (not in product `sys_api` table) | Random call errors and short returns (`arc4random_buf` covers caller error path only) | `TST-FLT-13` (ADR-011 §1, Decision J3) |
| `io_backend` | Below loop | Simulation backend (no OS sockets, seed-deterministic) | `REQ-TST-02` |
| Driving mode | Loop | Caller-driven: `run_once`, `run_until_idle` | `REQ-RT-17`, `REQ-TST-04` |
| `clock_source` | Runtime options | Fake clock; sole time source for the runtime, with no wall-clock seam (ADR-011 §8, Rev 4) | `REQ-RT-18`, `REQ-TST-01`, `REQ-TMR-04` |
| `resolver` | Runtime options | Fake resolver (delay, failure, multiple addresses) | `REQ-IO-20`, `REQ-IO-22` |
| Seed source | Runtime options | Non-cryptographic RNG (retry jitter, etc.) | `REQ-TST-03` |
| Synchronization wrappers | Across runtime | TSA annotations, loop capability, schedule-exploration hooks in test builds | `REQ-TST-05` |
| Instrumentation queries | Runtime | Pending op count, queued bytes, limit counters, live thread count created by execution environment (Rev 4) | `REQ-RT-09`, `REQ-BUF-05`, `07`, `09`, `REQ-RT-22` |
| Process thread-count query | Test Support target (not installed) | Platform-specific query (method TBD, `PV-15`); evaluated alongside internal counter (ADR-011 §7, Rev 4) | `REQ-RT-22`~`24`, `REQ-TST-07` |

- Scope of deterministic reproduction: single loop, caller-driven, simulation backend, fake clock, fake resolver, fixed seed. Multi-loop and real backends are covered via TSan and `sys_api` injection (ADR-011 §3).
- The same contract test suite runs against epoll, kqueue, IOCP, and the simulation backend (ADR-011 Consequence 4).
- **Checks omitted in Release builds (Rev 5, V2-D-10).** Collected here so the security plan can reference them. The following are enabled only in Debug builds:
  - Loop-thread affinity assertions: checking whether a non-loop thread touches loop-owned data (capability assertions in ADR-011 §4).
  - Reap-list insertion-when-closed assertion (ADR-009 §3-10).
  - Debug assertion for F1 (ADR-009 §3-6). Release builds still detect F1, emit a diagnostic, and call `std::terminate`; only the earlier assertion is omitted.
  - Judgment: public entry points never mutate connection state directly—they post to the loop (§4.2). Thus loop-affinity assertions catch internal runtime defects. Whether to enable them in Release builds will be decided after measuring overhead; measurement and acceptance belong to the security plan and detailed plan.

## 9. Error and Cancellation Flow

### 9.1 Operation Result Flow

![Operation result flow](../assets/diagrams/runtime-completion-flow.svg)

### 9.2 Error Classification

- **Configuration value validation (Rev 5, `REQ-SEC-12`).** On all user-facing configuration paths (including `runtime_options`), 0 and negative values never mean "disabled" or "unlimited." Disabling or removing limits on deadlines and caps is selected only via named values, and conversion to internal representation happens in a single validation function. A value of 0 for runtime settings that cannot be disabled (loop count, worker count, resolve wait-list limit, iteration budget, accept retry interval, warning rate limit) is a construction error. Per-setting table: ADR-006 §7-1; deadlines: ADR-007 §8.

| Category | Examples | Runtime Handling | User-Visible Effect |
|----------|----------|------------------|---------------------|
| Retry | `EINTR`, `EAGAIN`, transient accept errors | Handled internally | None |
| Connect failure | `ECONNREFUSED`, resolution failure, connect deadline | Try next address; if all fail, run cleanup | Error callback (per-cause value) |
| Active-connection error | `ECONNRESET`, `EPIPE`, write error | Cleanup function | Error callback, close notification |
| Deadline expiry | Read-idle, write-stall, total-idle, handshake | Cleanup function; all timers are armed by runtime | Error callback (per-deadline value), close notification. Exception (Rev 4): handshake deadline expiry delivers the value supplied by the transform layer (`handshake_timeout` in `network.tls` for TLS) (ADR-007 §8) |
| Limit | Send queue full | `send` returns error; connection stays open | Return value of `send` |
| Limit | Connection count cap | Close immediately on accept | None (counter) |
| Limit | Adoption-group total / per-remote-address cap (§5.2) | Immediate abort | Error callback (`connection_limit_exceeded`), close notification (Rev 4, ADR-047 Consequence 5) |
| Resource | `EMFILE`, `ENFILE`, resolve wait-list full | Pause accept and retry; immediate error on resolve | None for listener (counter, warning log); error callback for resolve |
| Control output limit exceeded | Peer stops reading while TLS self-output or auto-responses exceed `K_max` | Immediate abort | Error callback, close notification |
| Close-wait timeout | Termination condition does not arrive within deadline during graceful close | Immediate abort (for TLS, transform layer reports "shutdown timeout") | Error callback, close notification (Rev 4). Value is runtime's "close-wait timeout" for plaintext, or transform layer's `shutdown_timeout` in `network.tls` for TLS |
| Caller-specified abort reason | `abort(reason)` (e.g., compatibility-path send-saturation abort, ADR-044 §2) | Immediate abort; value not interpreted | Error callback (that value), close notification. None if a terminal reason already exists (Rev 4) |
| Not supported | Adopted handle already bound to another completion port (Windows, ADR-047 §1); also used by default-implementation setters in public API layer (ADR-048) | Create nothing; handle remains with caller | Return value of call (Rev 4) |
| Layer error | Error defined by TLS/protocol layer (`tls-and-protocols.md` §15 #9) | Handled by that layer | Error callback with that layer's error value |
| Execution environment terminated | Runtime creation or component `start` called while or after execution environment is destroyed | Create nothing | Return value of call |
| Cancellation | `close`, `abort`, `stop`, execution environment destruction | Complete pending ops as cancelled | `close` (normal end): close notification only. `abort()`: error callback (`operation_cancelled`) then close notification (Rev 4, ADR-043 §1). `stop` and execution environment destruction: no notification (ADR-003 §4-7, ADR-043 §6) |
| Callback exception | User callback throws | ADR-009 §5 | Error callback ("callback exception"), close notification |
| Context error | `try_wait_for_stop` on an inner thread | Does not block | Error return. `void`-returning `wait_for_stop` returns immediately without error, recording only a warning log and counter (Rev 4, ADR-049 §2) |

- Runtime error values are passed as `std::error_code` with a non-empty `message()` (`REQ-API-12`). TLS and protocol errors use the same representation, with each layer defining its own category and values; the runtime dispatches them without interpreting them (Rev 3). Mapping to public `Result` error codes is defined by the API design.
- One category per layer: runtime `network.runtime`, TLS `network.tls`, HTTP/1.1 `network.http1`, WebSocket `network.websocket` (provisional names, finalized in v1; TLS Design §19.6, ADR-048 Rev 1). Cross-layer comparison is handled by a common condition `error_kind` (Rev 4).
- The runtime arms all deadline timers, while the error value's owner depends on the deadline kind: for handshake deadlines and close-wait deadlines on connections with a transform layer, the transform layer supplies the value (ADR-007 §8, Rev 4).

### 9.3 Exceptions

- User callbacks: caught by `catch (...)` in the dispatcher. Default policy terminates that connection; customizable via an exception handler (ADR-009 §5).
- Runtime internals: caught at loop iteration boundaries. Loop functions, resolve tasks, and offload task wrappers never let any exception escape into the `thread_system` worker loop (`R3-C21`) or out of a thread (`REQ-RT-15`, ADR-009 §5).
- Public methods never throw (`REQ-API-10`). Internal exceptions such as allocation failures are converted to `Result` errors.

## 10. Observability

ADR-012 is authoritative. The runtime includes no exporters. Logs go exclusively through the injected `ILogger` (no logging if absent), metrics via pull snapshots, and tracing via connection lifecycle hooks. `event_bus` is not used (X-05). Log fields are restricted to a fixed allowlist and never contain payloads (`REQ-SEC-09`).

## 11. Requirement Traceability

### 11.1 Runtime Requirements (`runtime.md`)

| Requirement | Level | Decision | Architectural Location |
|-------------|-------|----------|------------------------|
| `REQ-RT-01` | Mandatory | ADR-001, 002 | Loop, backends |
| `REQ-RT-02` | Mandatory | ADR-002 | Connection pinning, dispatcher |
| `REQ-RT-03` | Mandatory | ADR-002, 005 | Connection pinning, receive path |
| `REQ-RT-04` | Recommended | ADR-002 | `N ≥ 2` |
| `REQ-RT-05` | Mandatory | ADR-002, 005 | Post queue, send lock, slot lock |
| `REQ-RT-06` | Mandatory | ADR-002, 003 | Dispatcher deferral rule, stop-only pump |
| `REQ-RT-07` | Mandatory | ADR-002 | Callback slots |
| `REQ-RT-08` | Mandatory | ADR-003 | Context rules |
| `REQ-RT-09` | Mandatory | ADR-003 | Remaining-work counter, notification, pump |
| `REQ-RT-10` | Mandatory | ADR-003 | Callback gate |
| `REQ-RT-11` | Mandatory | ADR-003, 004, 008 | Operation CAS |
| `REQ-RT-12` | Mandatory | ADR-001, 004, 005 | Pending-operation table, shared ownership |
| `REQ-RT-13` | Mandatory | ADR-003, 004 | Stop CAS, cleanup function |
| `REQ-RT-14` | Recommended | ADR-003 | No intentional leaks |
| `REQ-RT-15` | Mandatory | ADR-009 | Dispatcher `catch (...)` |
| `REQ-RT-16` | Mandatory | ADR-009 | Start-once resolve pool |
| `REQ-RT-17` | Mandatory | ADR-002, 009, 011 | Caller-driven mode, core independence from `thread_system` (execution environment seams) |
| `REQ-RT-18` | Mandatory | ADR-007 | `clock_source` |
| `REQ-RT-19` | Mandatory | ADR-011 | `sys_api` |
| `REQ-RT-20` | Recommended | ADR-002, 008, 009 | Threads = `N` loops + execution environment pool workers |
| `REQ-RT-21` | Recommended | ADR-002 | Iteration budget, `ready_list` |
| `REQ-RT-22` | Mandatory | ADR-009, 003 | Join on execution environment destruction, reap list I4 (§3.1.1) |
| `REQ-RT-23` | Mandatory | ADR-003, 009 | §1 Judgment (B), F1 detection |
| `REQ-RT-24` | Mandatory | ADR-009, 003 | Destruction procedure §3-3 (§3.1.1) |
| `REQ-RT-25` | Mandatory | ADR-009 | Link handle, post-destruction handle behavior (§3-4) |
| `REQ-RT-26` | Mandatory | ADR-009 | Link handle states "closing" / "closed" (§3-5) |
| `REQ-RT-27` | Mandatory | ADR-009, 003 | Reap cycle detection F3 (§3-10), Judgment (D); withdrawn together if `PV-14` fails and §3-10 is retracted |
| `REQ-IO-01` | Mandatory | ADR-001 | Three OS backends |
| `REQ-IO-02`, `03` | Mandatory | ADR-001 | §6.2 |
| `REQ-IO-04` | Mandatory | ADR-004 | Slot generation |
| `REQ-IO-05` | Mandatory | ADR-004 | Close wrapper |
| `REQ-IO-06` | Mandatory | ADR-001 | Platform socket layer (§6.3 `O_NONBLOCK` inheritance, close-on-exec, Windows inheritance rows) |
| `REQ-IO-07` | Recommended | ADR-001 | Platform socket layer (§6.3 close-on-exec row); tension on macOS wakeup pipe (ADR-001) |
| `REQ-IO-08`, `09` | Mandatory, Recommended | ADR-006 | Listener |
| `REQ-IO-10` | Mandatory | ADR-001 | Platform socket layer (§6.3 `SIGPIPE` row) |
| `REQ-IO-11` | Mandatory | ADR-001 | Platform socket layer and backend `wait` (§6.3 two `EINTR` rows) |
| `REQ-IO-12` | Mandatory | ADR-001 | Platform socket layer (§6.3 async connect outcome row, §5.2) |
| `REQ-IO-13` | Mandatory (conditional, applicable) | ADR-001 | IOCP backend and platform socket layer (§6.3 `AcceptEx`/`ConnectEx` row, `PV-07`) |
| `REQ-IO-14` | Mandatory (conditional, applicable) | ADR-001, 004 | IOCP backend |
| `REQ-IO-15` | Mandatory (conditional) | ADR-001 | N/A (`io_uring` not adopted) |
| `REQ-IO-16` | Mandatory | ADR-003 | Receive path (§5.3, §6.3 EOF row, ADR-003 §6 transport EOF ordering) |
| `REQ-IO-17` | Mandatory | ADR-003 | `close()` |
| `REQ-IO-18` | Recommended | ADR-003 | `abort()` |
| `REQ-IO-19` | Optional | None | Deferred (operation exists in platform socket layer) |
| `REQ-IO-20` | Mandatory | ADR-008 | Resolver |
| `REQ-IO-21`, `22` | Recommended | ADR-008 | Address type, sequential attempts |
| `REQ-IO-23` | Optional | ADR-008 | Deferred |
| `REQ-IO-24` | Mandatory | ADR-003, 006 | §5.6 |
| `REQ-IO-25` | Recommended | ADR-001 | §5.2 |
| `REQ-IO-26` | Mandatory | ADR-005, 006 | `datagram_sock` |
| `REQ-IO-27` | Recommended | ADR-004 | §5.2 adopted handle |
| `REQ-IO-28` | Optional | ADR-002 | Deferred |
| `REQ-IO-29` | Recommended | §15.2 | Documentation |
| `REQ-TMR-01`~`05` | Mandatory, Recommended | ADR-007 | Timer heap |
| `REQ-TMR-06` | Mandatory | ADR-007 | Deadline set |
| `REQ-BUF-01`~`04` | Mandatory | ADR-005 | Outbound queue, drain function |
| `REQ-BUF-05`~`08` | Mandatory, Recommended | ADR-006 | Limit mechanisms |
| `REQ-BUF-09` | Mandatory | ADR-006, 009 | Resolve concurrency cap |

### 11.2 Requirements Received from Other Domains

| Requirement | Decision |
|-------------|----------|
| `REQ-API-15`~`19`, `21` | ADR-005, 006 |
| `REQ-API-22`~`29` | ADR-002, 003 |
| `REQ-TLS-04`, `06`, `07`, `14`, `41` | ADR-002, 004, 005, 007 |
| `REQ-SEC-04` (mechanisms), `REQ-SEC-05` | ADR-006, 007 |
| `REQ-TST-01`~`05`, `07`~`09` | ADR-007, 011 |
| `REQ-OBS-01`~`06` | ADR-012 |

## 12. Assumptions

### 12.1 Existing Assumptions Relied Upon

`ASM-01` (§7.1, low dependency), `ASM-02` (small impact due to minimal usage), `ASM-04` (macOS `close` `EINTR`, ADR-004 §5), `ASM-05` (`SO_NOSIGPIPE`), `ASM-06` (no `accept4` on macOS), `ASM-07` (Windows 8+, small impact as `GetAddrInfoExW` is not used), `ASM-09` (consumer races under `N ≥ 2`), `ASM-10` (no send-completion notification needed), `ASM-11` (design scale), `ASM-12` (Windows handle inheritance), `ASM-14` (sleep time in monotonic clocks). `ASM-03` is no longer needed because ADR-001 chose `EV_CLEAR`.

### 12.2 Newly Proposed Assumptions

Because their number ranges belong to `runtime.md`, registration in §3 of that document is requested (§14).

| Proposed ID | Assumption | Impact if False | Verification Task |
|-------------|------------|-----------------|-------------------|
| `ASM-15` | On macOS kqueue, `EVFILT_USER` can wake a loop from another thread | Must fall back to a pipe, whose close-on-exec is set after creation, leaving the `R5-C109` race | `PV-08`: verify in minimum supported macOS SDK headers and man source and record as a research claim |
| `ASM-16` | On Windows, a socket accepted via `AcceptEx` can be associated with a different loop's IOCP than the loop that created the accept socket | Target loop must be chosen when pre-creating the accept socket, changing round-robin assignment | `PV-07` |
| `ASM-17` | `thread_system::thread_context` has a constructor taking an explicit logger and monitor | Cannot avoid global registry; replace the entire execution environment with the `std::thread` implementation (ADR-009 option (e), not using `thread_system`; corrected from (c) in Rev 5) | `PV-09` |
| `ASM-18` | Indirect call layers in Runtime Core (`sys_api`, `io_backend`, `clock_source`) do not cause unacceptable overhead under production load | Must switch seams to compile-time selection (high reversal cost in ADR-011) | `PV-06` measurement; since no performance target is set, present measurements against the baseline (existing `network_system`) to the user |
| `ASM-100` | For TLS 1.2 cipher suites allowed by ADR-022 (ECDHE+AEAD), per-record expansion does not exceed 256 bytes. Evidence `R7-C108` covers TLS 1.3 only | (1) If the unverified default `E12` (provisional 2048) is smaller than actual expansion, reservations fall short; overflow spills to `K` so `B > C` never occurs, but healthy TLS 1.2 connections could abort with "control output limit exceeded." (2) Receive buffer lower bound (ADR-005 §4) could be smaller than a TLS 1.2 record | `PV-13` (together with `PV-22`) |
| `ASM-101` | Starting `thread_system::thread_pool` and `thread_base`-derived workers only spawns threads and does not block the caller waiting for the new thread to become ready. Unverified in research (Rev 4) | Lazy pool creation and reaper thread creation on a loop thread would block waiting on another thread's progress. Both would then have to be created at execution environment construction (user thread), raising legacy-style component thread count from 1 to 3 | `PV-09` check (6) |
| `ASM-19` | In a `thread_system::thread_base`-derived worker, once `do_work()` runs the loop function once and `should_continue_work()` returns `false`, the worker parks on a condition variable until stopped (no busy wait), and `stop()` from another thread wakes and joins it. Evidence is static reading of `R3-C56`, `R3-C57` only | Replace the default loop-thread provider with `std::thread` and request upstream changes U1, U2 | `PV-09` |

## 13. Pre-Verification List

These items move into `WBS` tasks in the detailed plan. Decisions rated "hard to reverse" (ADR-001, 002, 003, 005, 010, and the socket layer of ADR-011) are not moved to "Accepted" until their corresponding items complete.

| ID | Target Decision | Artifact to Build | What to Measure and Observe | Outcome That Changes the Decision |
|----|-----------------|-------------------|-----------------------------|-----------------------------------|
| `PV-01` | ADR-001, 004, 011 | Echo prototype on all three `io_backend` platforms | `REQ-IO-02`, `04`, `14` tests (`REQ-IO-04` verifies ADR-004). This prototype is the foundation for `PV-06` (ADR-011). Memory at 10k idle connections, syscalls per round-trip | Readiness backend requires ≥ 2 copies per receive → revisit ADR-001 option (a) (readiness common abstraction) / IOCP fails `REQ-IO-14` → escalate option (e) (Windows build only) to user / IOCP idle memory exceeds 4× epoll (provisional) → open a research item on zero-byte / deferred receive buffer posting (branch paths recorded in Rev 5, ADR-001 Pre-Verification) |
| `PV-02` | ADR-002, 006 | Prototypes of Models A and C | `REQ-RT-02`, `04`, `20`, `21` tests. Measure ADR-006 provisional values (accept retry 100 ms, resolve wait-list 1024) in the same harness. Latency distribution of other connections alongside one hot connection. Consumer integration tests at `N=1`, `N=4` (TSan) | Model A fails `REQ-RT-21` while C passes / consumer races found at `N=4` (keep default `N=1` and document) |
| `PV-03` | ADR-003 | Callback gate ("closed" path of §4-7), remaining-work counter, stop-only pump, execution environment ownership scheme | `REQ-RT-08`, `09`, `10`, `13` tests (both driving modes, both provider implementations), cross-stop of two runtimes, thread-count restoration + LSan/TSan after dropping runtime in callback then destroying execution environment, death test for destroying execution environment inside callback, handle calls/drops and concurrent attach during/after execution environment destruction with attached runtimes (0 ASan/TSan findings) | Another component's callback runs during pump / TSan report on gate / runtime memory access after loop function returns |
| `PV-04` | ADR-005 | Plaintext and TLS echo buffer paths | Copies and allocations per byte. Compile corpus against both borrowed-view and `vector` designs. Inspect consumers carrying received data out of callbacks | Majority of consumers require ownership-transferring receive / `ASM-10` violated |
| `PV-05` | ADR-010 | Coroutine awaitables layered over core handlers | Resume thread, resume on stop, frame leaks, sanitizer behavior (`ASM-69`) | Cannot resume on stop without core changes / sanitizer false positives or negatives |
| `PV-06` | ADR-011 | `sys_api` decorator, simulation backend, contract test suite | Unlinked-symbol check, fault injection tests, seed reproducibility, four-backend contract tests, indirect-call overhead | OS socket symbols remain → move into table, or if structurally impossible revisit socket-layer placement / injection test fails to run → move that case to simulation backend injection and return that `REQ-RT-19` row to the test plan / seed reproducibility fails → inject missing non-determinism source, or if impossible narrow §8 determinism scope / four backends do not pass the same contract tests → drop upper `io_backend` simulation and revisit `sys_api`-only approach, returning `REQ-TST-02` unlinked-symbol check / indirect-call overhead is recorded only (Rev 5, ADR-011 Pre-Verification) |
| `PV-07` | ADR-001, 004 | Windows-specific tests | `ASM-16`, `ConnectEx` path, `SO_UPDATE_*`, handle inheritance prevention (`ASM-12`), IOCP packet edge cases | Cannot associate with another loop's port (change loop assignment scheme) |
| `PV-08` | ADR-001, 004 | macOS-specific checks | `ASM-15`, `ASM-04` (read XNU source), `EV_CLEAR` re-arming after drain | fd stays open after `close` `EINTR` (change close rule) |
| `PV-09` | ADR-009, 003, 008 | `thread_system` re-verification, `thread_base` loop worker and provider built on it | Re-read `R3-C07`, `C14`, `C55`~`C58`, `C101`, and `thread_context` constructor (`ASM-01`, `ASM-17`; explicit `thread_context` construction also applies to ADR-008's resolve pool). Post-loop-return wait and `stop()` join (`ASM-19`), `stop()` while running, 1,000 create/stop cycles under TSan/LSan, reaping finished workers, detection of destruction on non-user threads, whether pool/worker start blocks on new thread readiness (`ASM-101`) | `ASM-19` false → switch loop-thread provider to `std::thread` (request U1, U2) / `ASM-17` false → switch entire execution environment to `std::thread`, ADR-009 option (e) (request U3). Both change the answer to D9, so notify the user |
| `PV-10` | ADR-007 | Clock verification | OS backing of `steady_clock` per platform, whether system sleep is included (`ASM-14`) | Platforms diverge → select default clock per platform |
| `PV-11` | ADR-007 | Timer scale benchmark | Add/cancel ratio at 1k vs. 100k timers; compare deadline implementation approaches | Ratio exceeds 10× (provisional) → switch to timer wheel |
| `PV-13` | ADR-006 §1-1, ADR-005 §4, ADR-011 | TLS and WebSocket connections on simulation backend with "peer not reading" injection; plus promoting TLS 1.2 record-size upper bound to a research claim (`ASM-100`) | Measure max `B`, `K`, and `B + K` under: repeated 1-byte `send`, messages spanning 16 KiB boundaries, mixed sizes, repeated `KeyUpdate` requests, repeated Pings, stop immediately after handshake. Reservation-overflow assertions (scope: protocol layer `f(m)` and enqueues on connections without a transform layer) must be 0. Transform-layer overflow is observed via `tls.write_output_excess` counter. Normal peer interop (`PV-22`) must not hit `K_max`. Measure actual max record expansion for TLS 1.3 and each TLS 1.2 suite allowed by ADR-022. Verify receive progresses when a single record exceeds the receive buffer | Any `B > C` → fix reservation formula / normal peer hits `K_max` → adjust `K_max` headroom / `F` cannot be known at context creation → make `F` a configurable measured cap / TLS 1.2 expansion confirmed ≤ 256 → lower `E12` to 256 and restore abort on TLS 1.2 reservation overflow; if > 256, parameterize `E` and `R` by negotiated version/suite / receive stalls on large record → adjust receive buffer lower bound or input buffer cap |
| `PV-12` | ADR-012 | Observability check | Cross-check `R3-C90`, loop latency under a slow logger | Exceeds acceptable latency → wire queued logger by default |
| `PV-14` | ADR-009 §3-10 & §3-11, ADR-003 §1 & §6, §5.2 (Rev 4) | Owning-environment marker, reap list and reaper thread, cycle detection, lazy pool creation, user executor path, adopt entry point, `abort(reason)`; on both simulation and real backends | (1) 1,000 drops of legacy-style components inside another execution environment's callback: process thread count matches baseline after reaping and after all environments are destroyed, 0 LSan/TSan findings. (2) Chain (depth 3): destroying top on user thread finishes all and restores thread count. (3) Reap cycle (2 and 3 environments), 1,000 runs: force cycle formation via Test Support hook (reaper thread waits at barrier just before join), and count only runs where instrumentation confirms the "currently reaping" slots formed a cycle; record non-formed runs separately. Every counted run must end with F3 diagnostic (death test), with 0 runs exceeding the timeout (provisional 10 s) (Rev 5, V2-C-26). (4) 1,000 runs of 8 callbacks in Y dropping legacy-style components concurrently with Y's destruction start: 0 leftover threads, 0 insert-when-closed assertions. (5) Y has 1 pool worker; while Y's reaper thread destroys X blocked on an injected 5 s (provisional) resolve, verify Y's own name resolution completes. (6) Death tests: destroying execution environment from another environment's pool worker or reaper thread, dropping legacy-style component on caller-driven loop thread, dropping legacy-style component inside its own callback. (7) Legacy-style server without resolution uses 1 thread; 16 concurrent first submissions create 1 pool. (8) Queue tasks on a user `IExecutor`, destroy execution environment, then drain executor: 0 ASan findings, 0 user task invocations. (9) Bytes sent by peer before adoption arrive at first receive callback (all three backends), 0 dispatches without callbacks. (10) `abort(reason)`: one error callback then one close notification; 0 error callbacks if already terminating | Any confirmed cycle in (3) without diagnostic, or any false positive on an acyclic chain → retract ADR-009 §3-10 and treat legacy-style drops on another environment's thread as F1 (notify API compatibility design) / Y's resolution stalls in (5) → revisit reaping architecture / `ASM-101` false → create pool and reaper thread at execution environment construction / backend misses initial readiness in (9) → have the adopt task attempt one read after registration |
| `PV-15` | ADR-011 §7 (Rev 4) | Process thread-count query implementation on all three platforms | Record method as a research claim (currently unverified). Increment/decrement on spawning/joining 1 thread, jitter across 1,000 queries in an idle test process, whether real `getaddrinfo` spawns external threads | On platforms with jitter, judge solely by internal counter and record OS query for info only / if external threads appear, use simulation resolver only in thread-count verification tests |

## 14. Feedback to Requirements

Requirements documents are not modified directly; items are logged here for the requirements owner to decide on adoption.

### 14.1 Conflicts and Wording Adjustments

1. **`REQ-IO-24` exception list.** The requirement states "public methods other than `stop` must not block." ADR-003 also allows `wait_for_stop()`, last-handle release (destructor) of a component, and runtime `stop()`/destruction to block on external threads. Please add these three to the exception list and note that "short internal critical sections do not count as blocking." The verification check's allowed locations for `condition_variable::wait*` should also add `wait_for_stop` alongside the stop path.
2. **"Outside callbacks" in `REQ-RT-09` and `REQ-API-26`.** ADR-003 defines "external thread" as "a thread neither driving a loop nor inside any runtime callback." A `stop` called on a loop thread outside a callback (e.g., from a posted task or another runtime's callback) does not block. Please narrow "outside callbacks" to this definition.
3. **`REQ-RT-10` and `REQ-API-24`.** The API compatibility design decided not to emit close notifications on stop (ADR-043 §6, ADR-003 §4-7, Rev 4). Please add to `REQ-API-24` ("close notification must come last") the clause "connections terminated by component stop or execution environment destruction do not receive a close notification." `REQ-RT-10` holds as written. If `PV-40` reverses this decision, "after return" in `REQ-RT-10` will need to be read as "after stop completes." Because this may differ from legacy behavior, it is a candidate for the `REQ-MIG-07` list.
4. **`REQ-TST-07` and execution environment lifetime rules.** Rev 1 eliminated `detach`, so `REQ-TST-07` is now satisfied directly (ADR-003 §5). In exchange, a usage rule was introduced: "destroy the execution environment on an external thread, and keep it alive longer than attached runtimes" (violations emit a diagnostic and terminate). Please decide whether to record this rule as an API or runtime requirement, and specify "after execution environment destruction" as the measurement point for `REQ-TST-07`'s "all threads joined" check.
5. **`REQ-IO-14` verification method.** Requires testing "both with skip-completion mode enabled and disabled." ADR-001 never enables skip-completion mode. Please change the verification wording to "the configuration used by the runtime."
6. **`REQ-OBS-03` and logging.** ADR-012 forwards logs directly to the injected `ILogger` on the loop thread, placing "logger must not block" in the contract. If the requirement implies runtime enforcement, there is a conflict; please decide whether a contract is sufficient.
7. **`REQ-BUF-09` upper-bound formula.** Verification checks that pending pool jobs do not exceed "connections × constant." In this design, only name resolution submits to the pool and the cap is "resolve worker count." Please confirm whether the verification formula can be updated accordingly.
8. **`REQ-BUF-08` and `REQ-SEC-04` row 1.** The runtime requirement leaves "defer accept or close immediately" open, while the security requirement mandates "close immediately on accept." This design follows the security requirement. Please confirm whether "defer accept" can be removed from the runtime requirement's verification wording.
9. **`REQ-RT-04` and default `N=1`.** With a single loop by default, `REQ-RT-04` concurrency does not occur under default settings. This is not a conflict because the requirement asks to "provide a configuration," but please record default `N=1` as the answer to Open Question 3.

### 14.2 Missing Items

1. **Receive pause/resume.** Provided by ADR-006 §3 as a backpressure mechanism for consumers processing received data asynchronously outside callbacks. No corresponding requirement exists; please decide whether to add a Recommended requirement.
2. **Public contract for callback exceptions.** `api-migration.md` (§5.1) noted that the policy in ADR-009 §5 (terminate connection, "callback exception" error, customizable handler) should be fed back into §2.5 as a requirement. Needs to be added.
3. **Behavior of `wait_for_stop` on an inner thread.** "Do not block; return an error" should be fixed as an API requirement.
4. **Assumption registration.** Register `ASM-15`–`ASM-19` and `ASM-100` (§12.2) in `runtime.md` §3.
5. **Runtime sharing.** `REQ-RT-20` holds only when components share a runtime. There is no requirement for the public API to accept an injected runtime (passed as a constraint in §15.2); please decide whether to make it an API requirement.
6. **Blocking bound on execution environment destruction.** In-flight `getaddrinfo` calls can block execution environment destruction for up to the OS resolver timeout (ADR-008 §4). Runtime destruction no longer waits for this. The detailed plan marked `RISK-03` as "Accepted" (Rev 4). Public blocking-rule documentation (§15.2 #17) will include: "Destruction of an execution environment may block until in-flight name resolutions (`getaddrinfo`) finish. That duration is governed by the OS resolver's timeout and configuration rather than this library. If a bounded destruction time is required, stop initiating new connections before destruction and inject a custom resolver (e.g., a test resolver or one with an explicit timeout)."

### 14.3 Additions in Rev 3

1. **Candidate row for `REQ-SEC-04`: concurrent in-handshake connections (`H`).** ADR-006 §4 (Rev 3) provides the mechanism with provisional default `⌈N/4⌉`. Please decide whether to add the value and action ("close immediately on accept") to the table.
2. **Candidate row for `REQ-SEC-04`: per-connection control output cap (`K_max`).** Formula `K_max ≥ F + R × (t + 2)`, provisional default formula + 64 KiB (ADR-006 §1-1). Controls attacks where a peer stops reading while repeatedly triggering `KeyUpdate` or Ping.
3. **Meaning of `REQ-SEC-04` row 21.** Send cap `C` applies to user data and reservations for its framing and TLS expansion; total per-connection send memory is bounded by `C + K_max`. If row 21 means "total outbound bytes per connection," please update it to `C + K_max` or list control output separately.
4. **`REQ-SEC-04` row 17 and close-wait deadline.** Plaintext graceful close and TLS shutdown wait share a single deadline (ADR-007 §8, Rev 3). Matches TLS Design §14 #6.
5. **Verification of `REQ-IO-17`.** Post-half-close receive feeds the sink rather than unconditionally discarding. Plaintext behavior is unchanged, so no wording change is needed; please confirm that TLS verification (receiving peer `close_notify`) is covered by `REQ-TLS-11` and `13`.
6. **`ASM-100` registration (Rev 3 addendum).** TLS 1.2 record expansion assumption (§12.2). Because the runtime range (`ASM-01`–`ASM-19`) is full, please register it as the first number of the second range in `runtime.md` §3. Related: R7 lacks a claim for TLS 1.2 maximum record size; supplemental research is needed (`PV-13`).

### 14.4 Additions in Rev 4

1. **Scope of `REQ-RT-23`.** Current wording says "inner thread (loop thread, inside user callback, pool worker of that execution environment)." ADR-003 §1 Judgment (B) (Rev 4) covers "any non-user thread." Please update the wording to "if an execution environment is destroyed on a non-user thread (any runtime's loop thread, inside `run_once`, inside a user callback, or any execution environment's loop worker, pool worker, reaper thread, or offload task)" and add "destruction on another execution environment's pool worker" to the death-test verification.
2. **"External thread" in `REQ-RT-24`.** Please change "must be destroyable from an external thread" to "from a user thread (ADR-003 §1)." Pool workers and reaper threads are external threads but cannot destroy an execution environment.
3. **`REQ-IO-24` allowed blocking list.** Qualify "execution environment destruction" with "on user threads only," and list `wait_for_stop()` alongside `try_wait_for_stop()`. `wait_for_stop()` on an inner thread returns immediately without blocking, matching the requirement. "External thread" in `REQ-RT-09` already matches ADR-003 §1 and needs no change.
4. **Reap cycle detection (F3).** Needs a detection requirement akin to `REQ-RT-23`: "If a cycle forms where reaper threads destroy each other's execution environments, the runtime must detect it and emit a diagnostic." Verification: death test in `PV-14` (3). Please decide whether to merge into `REQ-RT-23` or keep separate.
5. **Scope of `REQ-RT-22`.** Threads of an execution environment X on a reap list do not remain after destroying execution environment Y that reaps X (ADR-009 §3-10 I4). Please decide whether the current wording suffices or whether verification should explicitly add "threads of an execution environment handed off to another environment for reaping."
6. **`REQ-IO-27`.** Please include in the requirement or verification that the entry point accepts initial callbacks, arms the first read only after registration and callback installation, and transfers ownership upon returning success (§5.2, ADR-047 §1).
7. **`REQ-IO-18` and `abort()`.** `abort()` invokes the error callback once before the close notification (`operation_cancelled` for user calls, or the supplied value for internal reasoned aborts), unless a terminal reason is already recorded (ADR-003 §6, ADR-043 §1). If the current requirement mentions only "one close notification," please add the error notification to verification.
8. **`ASM-101` registration.** Register the assumption from §12.2 in `runtime.md` §3.
9. **`REQ-TMR-06`.** Verification already states "for TLS connections, transform layer reports shutdown timeout," and handshake is not among the five deadlines—no change needed. Please confirm that the handshake deadline value (`handshake_timeout` in `network.tls`) is verified under TLS requirement `REQ-TLS-14`.
10. **Thread verification in `REQ-TST-07` and `REQ-RT-22`–`24`.** Please update "thread count equals pre-creation count" to "execution environment's internal thread counter is 0 and process thread count equals the post-warmup baseline" (ADR-011 §7). Process thread-count query method is TBD (`PV-15`).
11. **`REQ-TMR-04`.** Verification is already updated to "static check forbidding wall-clock APIs + expiry solely via injected clock," matching the design (ADR-011 §8, ADR-007 §6). No change needed.

## 15. Constraints on Other Design Documents

### 15.1 TLS and Protocol Design (ADR-020 Onward)

1. **Threading.** TLS engines (`SSL` objects, BIOs, error queues) and protocol state machines are accessed solely on the connection's loop thread without locks. Requests from other threads arrive via runtime posts (ADR-002 §3). This satisfies `REQ-TLS-06` and `REQ-TLS-07`.
2. **Placement.** TLS is the connection's transform layer. On receive, it takes a borrowed ciphertext view from the runtime, copies it into its input BIO inside the callback, and passes plaintext upward. On send, it takes plaintext and enqueues ciphertext into the connection's outbound queue. It never reads or writes sockets directly (ADR-005 §3, `REQ-BUF-01`). Thus integration (`DC-01`) cannot use `SSL_set_fd` (socket BIO) and must choose between BIO pair and memory BIO.
3. **Write retries and enqueue paths.** The runtime notifies the transform layer of "outbound queue empty" and "writable." Enqueues from transform and protocol layers use only the two paths in ADR-006 §1-1: reserved enqueue for bytes derived from user data, and control enqueue for self-generated output and automatic responses. Topmost `send` reserves `r(m) = f(m) + e(f(m))`. Protocol layers must compute `f(m)` ≥ actual framing bytes. The TLS layer must report `F` (maximum handshake flight bytes) at context creation. Enqueuing beyond a reservation is a programming error. `SSL_write` retry rules (`REQ-TLS-04`) and operations permitted during `WANT_WRITE` (`DC-07`) are defined by the TLS design.
4. **Byte accounting and receive pause.** TLS reports its held outbound bytes (unencrypted plaintext, retry plaintext, output-BIO ciphertext) to the connection's send byte counter; the send cap applies to this sum (ADR-006 §1, §1-1). TLS bounds its own buffered inbound ciphertext and plaintext. When an upper layer pauses, the transform layer pauses receive under its own reason ("transform layer"), tracked separately from user pause; on receiving a resume event, it processes buffered input first (ADR-006 §3). The TLS input buffer cap scales with the runtime receive buffer size (ADR-005 §4).
5. **Deadlines and timers.** The handshake deadline uses the "handshake" entry of the runtime connection deadline set. On expiry, the runtime calls cleanup and TLS state is freed on the same loop thread; late bytes are discarded by slot generation checks (ADR-004 §4, `REQ-TLS-14`). DTLS and QUIC retransmission timers use loop timers and rescheduling (ADR-007, `REQ-TLS-41`), manipulated only on the loop thread.
6. **Close.** On graceful close, TLS enqueues `close_notify` into the outbound queue and invokes the runtime's "half-close write side after draining queue" operation (`REQ-TLS-11`). That operation continues feeding receive views to the transform layer after half-closing until a termination condition is reached: peer EOF, error, close-wait deadline, or transform-layer "shutdown complete" signal (ADR-003 §6, Rev 3). The runtime distinguishes transport EOF from errors and delivers it only after all preceding bytes. Truncation detection (`REQ-TLS-12`) belongs to TLS. TLS shutdown wait uses the runtime's close-wait deadline (ADR-007 §8). Component `stop()` discards pending outbound data, so `close_notify` may not be sent; if sending `close_notify` on stop is required, the TLS design must direct the public API to call `close()` before `stop()`.
7. **No blocking.** TLS and protocol layers must never perform blocking calls (synchronous handshake wait, `future::get`, `sleep_for`) on the loop thread (`REQ-IO-24`). Legacy blocking handshake waits (`R1-C114`) are not carried over.
8. **Parsers.** Remote-input parsers expose pure entry points callable on byte slices without a runtime (`REQ-TST-06`). Protocol tests run over the simulation backend (ADR-011 Consequence 3).
9. **Observability.** Metrics register into the runtime snapshot rather than publishing to `event_bus`. Warning logs triggered by remote input use the same rate limiter as the runtime (ADR-012 §2) (`REQ-OBS-09`, Rev 4). Keeping secrets and auth headers out of logs (`REQ-SEC-09`) is enforced by TLS and protocol layers in their own logging (ADR-012).
10. **Randomness.** The runtime supplies only non-cryptographic PRNG seeds. Cryptographic randomness is owned by the TLS/security design (X-08).
11. **UDP and DTLS.** `datagram_sock` preserves datagram boundaries (one view = one datagram). DTLS ciphertext transport (`REQ-TLS-42`) builds on top of this.
12. **External protocol libraries.** If external libraries are adopted for QUIC, HTTP/2, or gRPC (`DC-11`), they must be integrated while preserving loop-thread pinning, single outbound queue, and no-blocking rules. Libraries requiring their own threads or socket I/O are incompatible with this architecture and would require revisiting this document's decisions.
13. **Connect callback and connection counts.** With a transform layer, the connect callback fires after handshake and post-handshake checks complete; the transform layer notifies the runtime, which dispatches it (§5.2). In-handshake connections count toward both total connections and the in-handshake cap `H` (ADR-006 §4). Configuration surfaces for `H` and `K_max` are defined by ADR-023.
14. **Errors and metrics.** TLS and protocol error values are defined in their own categories and dispatched verbatim by the runtime (§9.2). Metrics are added via the registration hook in ADR-012 §3.
15. **Testing.** Transform-layer tests use the simulation backend's fragmentation, EOF, RST, delay, and "peer not reading" injection (ADR-011 §1). `PV-13` shares test infrastructure with `PV-22` of the TLS design.

### 15.2 Public API Compatibility Design (ADR-040 Onward)

1. **Blocking rules.** Publish the table from ADR-003 §2 in public documentation. `stop()` inside a callback only initiates stop and returns; guide consumers capturing `this` in callbacks to call `wait_for_stop()` on an external thread before destruction (eliminating the `R4-C106` workaround).
2. **Sending.** `send` never blocks; saturation is an immediate error. Only option (a) of API Decision 4.5 is viable (ADR-006 Consequence 1). The "send queue full" error value must be distinct from "connection closed." Because `common_system`'s `-600` range lacks a constant for this (`R3-C84`), the API design selects the constant.
3. **Receiving.** The runtime delivers borrowed views. Where legacy callbacks expect a `vector`, the API layer copies (ADR-005 Consequence 2).
4. **Callback thread and ordering.** Callbacks for a connection are serialized on its loop thread; connect precedes the first receive, and close is last. Connections ended by `stop` receive no close notification (ADR-043 §6, ADR-003 §4-7, Rev 4). The gate keeps three states, but the "emit notification" path is not built unless `PV-40` reverses the decision (in which case the core adds notification dispatch and a deferred-notification path for caller-driven mode). Callbacks for different connections run concurrently when `N ≥ 2`. Document this in public header comments (filling the gap in `R1-C104` (6)).
5. **Callback setters.** Safe to call at any time and apply to events dispatched after returning. Update the legacy `callback_adapter` comment "Setting callbacks should be done before starting the client" (`R1-C104` (4)).
6. **Exceptions.** Document the callback exception policy (ADR-009 §5) and expose a "callback exception" error value. Public functions never throw (`REQ-API-10`).
7. **Runtime injection.** The public API must accept a runtime instance so multiple components can share it (`REQ-RT-20`). A global default runtime (static object or lazy singleton) is disallowed by `REQ-TST-07`. Default behavior for legacy facade paths that take no runtime (e.g., creating a runtime per component) is decided by the API design, and if per-component runtimes are created, documentation must state that thread count scales with component count.
   - **Legacy constructors and execution environments.** Legacy APIs have no runtime or execution environment objects. Which runtime and execution environment legacy constructors use is decided by the API compatibility design, subject to these core constraints:
     - (a) Execution environments cannot be static-storage objects or lazy singletons (`REQ-TST-07`).
     - (b) Execution environment destruction is permitted only on a user thread (ADR-003 §1). Destroying it with attached runtimes is a normal path: remaining runtimes are stopped and subsequently return "execution environment terminated" (ADR-009 §3). The compatibility layer decides how to surface this error in legacy APIs.
     - (c) Runtimes and components cannot hold shared ownership of an execution environment. Therefore, "component owns its execution environment and destroys it when the last component drops" triggers prohibited path F1 when dropped inside a callback. Supporting that pattern requires a handoff mechanism that leaves no lingering threads. Rev 4 provides the reap list and reaper thread for this (ADR-009 §3-10): handles dropped on another execution environment's thread can be handed off; drops on the environment's own thread or a caller-driven driving thread remain F1, and cycles between reaper threads are F3. Public documentation for thread count (1–3 per legacy component) and F1/F3 conditions must align with this.
     - (d) Any default execution environment must have an explicit lifetime (e.g., a user-held context object or explicit init/shutdown calls), documented publicly.
     - (e) Document under "Unsupported Usage" that destroying an execution environment on a non-user thread terminates the process, including from another execution environment's pool workers and offload tasks (Rev 4).
8. **Pool injection API.** Legacy `thread_system` pool injection (`R1-C93`, `R1-C95`) is not used for loop threads or name resolution: loop threads come from the execution environment provider and resolution runs on its dedicated pool (ADR-009, ADR-006 §6). Keeping the API unchanged risks violating `REQ-API-14` (no unread configuration). Options: remove it, repurpose it as the execution environment's offload executor (accepting `IExecutor`), or deprecate it. ADR-047 chose `IExecutor` injection. Public documentation must note that execution environment destruction neither stops nor joins a user executor, and that the library must not be unloaded while wrappers remain queued (ADR-009 §3-4, Rev 4).
9. **Session handle lifetime.** Results of session methods after stop or destruction follow ADR-003 §7 (`REQ-API-28`).
10. **Stop and pending sends.** `stop` discards queued outbound data. To guarantee delivery of final sends, call `close()`, wait for the close notification, and then call `stop()`. Include in the behavior-changes list.
11. **Start rules.** `start` and connect initiation never block and deliver results via callbacks. Whether to provide a synchronous adapter for consumers expecting the legacy blocking `secure_messaging_client::start()` (`R2-C17`) is decided by the API design; if provided, it must be external-thread-only and return an error on loop threads.
12. **ABI of injection points.** `clock_source`, `resolver`, `ILogger`, trace hooks, exception handler, seed source, and backend factory in runtime options appear in installed headers. Which belong in public vs. test-only headers is decided by the packaging/ABI design (Test Decision 5). Fake implementations are never installed (`REQ-TST-09`).
13. **Address types.** Public address types support IPv6 (`REQ-IO-21`). Server bind addresses are never ignored (`R2-C110`, `REQ-SEC-03`).
14. **Adopted handles.** The `REQ-API-09`/`REQ-IO-27` entry point accepts initial callbacks together with the handle. Returning success transfers ownership; subsequent failures are reported via the error callback and close notification. On error return, the handle remains with the caller. On Windows, handles already bound to another IOCP return "not supported" (`PV-07`). Ordering is in §5.2 (Rev 4). Adopted connections are subject to the "adoption group" (defaulting to the runtime's default group) total and per-remote-address limits; exceeding them triggers one `connection_limit_exceeded` error callback and one close notification.
15. **Unsupported usage (X-03).** Using a parent's runtime object in a `fork`ed child is unsupported (`REQ-IO-29`, `R5-C115`, `R5-C116`); state this in the public "Unsupported Usage" section. Also document attempts to blocking-stop a runtime on a loop thread (`wait_for_stop` on an inner thread returns immediately; `try_wait_for_stop` returns a context error).
16. **Error value catalog.** Map all runtime error kinds (§9.2) and TLS/protocol layer values (`tls-and-protocols.md` §15 #9) to public error codes. Runtime values: control output limit exceeded, close-wait timeout, not supported (Rev 4), execution environment terminated, connection refused, resolution failure (not found, transient failure), connect timeout, read-idle, write-stall, total-idle, connection reset, connection closed, send queue full, connection limit exceeded (`connection_limit_exceeded`, used only for adopted connections; rejected accepts are invisible to users), cancelled, callback exception, resource exhausted, context error (blocking request on inner thread). "Close-wait timeout" applies to plaintext connections only. Handshake timeout and TLS close-wait expiry are not runtime values—they are supplied by the transform layer (`handshake_timeout` and `shutdown_timeout` in `network.tls`, §9.2, Rev 4). Category names and `error_kind` are described below §9.2.
17. **Execution environment row in blocking table.** ADR-003 §2 includes a row for execution environment destruction; include it in public blocking documentation. Runtime `stop()` blocks only until loop functions return, while thread joining occurs during execution environment destruction. Include the wording from §14.2 #6 regarding execution environment destruction waiting on in-flight name resolutions (`RISK-03` accepted).
18. **Context definitions (Rev 4).** Definitions of inner thread, external thread, and user thread and Judgments (A)–(D) live exclusively in ADR-003 §1. Public documentation and API compatibility documents reference those definitions rather than redefining them.
19. **`abort()` and `abort(reason)` (Rev 4).** User `abort()` invokes the error callback with `operation_cancelled`, and `abort(reason)` invokes it with the supplied value, each followed by one close notification, identically for plaintext and TLS (ADR-043 §1). `stop()` and execution environment destruction emit no notifications (§5.5 table). If a terminal reason is already recorded, nothing is emitted (ADR-003 §6). The runtime does not interpret the reason value; its category is defined by the API design.

## 16. Low-Confidence Decisions

| Decision | Reason |
|----------|--------|
| Default loop-thread provider backed by `thread_system::thread_base` (ADR-009 Rev 1, §2) | That a worker parks on a condition variable after running the loop function once and is joined by `stop()` rests solely on static reading of `R3-C56`, `R3-C57` (`ASM-19`). Because workers cannot be reused (U1), consumers that frequently create and drop runtimes rely on reaping finished workers. D9 requires user confirmation |
| Execution environment lifetime rule and `std::terminate` on violation (ADR-009 §3, ADR-003 §5) | Eliminating `detach` placed a "destroy only on user threads" rule (narrowed from "external threads" in Rev 4) on callers. Treating violations as process termination follows the precedent of `std::thread::~thread`, but whether consumers drop everything inside callbacks has not been surveyed |
| Not using `thread_system` for the cross-thread work channel (ADR-009 §2) | Follows structurally from the loop sleeping in the I/O backend, but the user may view this as narrowing the task premise |
| Stop-only pump (ADR-003 §4-5) | Mechanism designed to satisfy `REQ-RT-09` and `REQ-RT-06` simultaneously in caller-driven mode. Lacks prior implementation evidence and adds complexity; if `PV-03` fails, `REQ-RT-09` for that mode will be revisited |
| Default `N=1` (ADR-002 §1) | Provisional value without empirical basis. Because the legacy implementation gave each component its own thread, consumers sharing a runtime may see higher latency from serialized callbacks across connections |
| Single heap timer + reference timestamps for per-connection deadlines (ADR-007 §8) | Implementation choice without prior benchmark evidence; compared in `PV-11` |
| Disabling IOCP skip-completion-on-success mode (ADR-001 §4) | Chosen to simplify free rules; the cost of waiting for a packet on immediate success is unmeasured |
| Provisional constants (17 KiB receive buffer, 2 resolve workers, 64 KiB iteration budget, 100 ms accept retry) | Unsupported or only indirectly supported; each ADR records how its value will be finalized |
| No close notification on stop and deferred notification path (ADR-003 §4-7, Rev 4) | Decided by API compatibility design (ADR-043 §6) and reversible by `PV-40`. Because the emitting path is unbuilt, reversal requires adding notification dispatch and caller-driven deferral to the core |
| Reap list, reaper thread, and cycle detection (ADR-009 §3-10, Rev 4) | Mechanism with no prior implementation evidence. Completeness of cycle detection relies on lock-ordering reasoning and is verified only in `PV-14`. Whether consumers create callback-capture cycles is checked in `PV-41` |
| Restricting execution environment destruction to user threads (ADR-003 §1 Judgment (B), Rev 4) | Chosen to rule out wait cycles. User code destroying an execution environment inside another environment's offload task will now terminate; whether such usage exists has not been surveyed |

## Revision History

- **Rev 1 (2026-12-06).** Revised ADR-009 and ADR-003 per team-lead request and aligned this document.
  - Changed sections: Header (D9), §0, §1 (Pillar 8), §2.1 diagram, §2.2, §3.1, §3.1.1 (new), §3.9, §4.1, §4.4, §5.5, §5.6, §7, §7.1, §9.2, §9.3, §11.1, §12.2 (`ASM-19`), §13 (`PV-03`, `PV-09`), §14, §15.2 (#4, #7, #8, #17), §16.
  - Original design: `std::thread` for loop threads, `thread_system` only for resolution/offloading, `detach` when dropping runtime on inner thread, no close notification on stop. These three remain recorded as ADR-009 alternative (c), ADR-003 §5 option (c), and ADR-003 §4-7's "no-notification" path.
- **Rev 2 (2026-12-06).** Made destroying an execution environment on an external thread while runtimes remain attached a normal path (ADR-009 §3). Updated §3.1.1 invariants, §9.2 error classification, §13 `PV-03`, §15.2 #7(b), and added "execution environment terminated" to §15.2 #16.
- **Rev 3 (2026-12-06).** Adjudicated and incorporated 10 feedback items from the TLS/protocol design (`tls-and-protocols.md` §15).
  - Changed sections: §3.6, §5.2–5.5, §9.2, §13 (new `PV-13`), §14.3 (new), §15.1 (#3, #4, #6, #13–15), §15.2 #16.
  - Dispositions:
    - Accepted: #1, #2, #5, #6, #7, #8, #10.
    - Accepted with modification: #3 (restricted unchecked enqueues to reserved and control enqueues with explicit cap formulas), #4 (added in-handshake cap `H`), #9 (each layer defines its own values; runtime dispatches verbatim).
- **Rev 3 Addendum (2026-12-06).** Addressed the fact that evidence `R7-C108` for the 256-byte record expansion cap and `2^14 + 256` max encrypted record applies only to TLS 1.3.
  - Documented evidence scope in ADR-006 §1-1 and ADR-005 §4.
  - TLS 1.2 connections use configurable `E12` (provisional 2048) and spill reservation overflow to `K` instead of aborting.
  - Added `ASM-100` to §12.2, verification work to §13 `PV-13`, and registration requests to §14.2 #4 and §14.3 #6.
- **Rev 3 Addendum 2 (2026-12-06).** Specified the scope of reservation-overflow assertions in §13 `PV-13`; remaining updates are in ADR-006 §1-1.
- **Rev 4 (2026-12-06).** Adjudicated and incorporated 11 feedback items from the API compatibility design (`api-compatibility.md` §13 K-01–K-11).
  - Changed sections: §3.1.1, §4.1 (reaper thread row; moved user thread row into table), §4.4, §5.2 (adopted handles), §5.6, §9.2, §12.2 (`ASM-101`), §13 (`PV-03`, `PV-09`, new `PV-14`), §14.1 #3, §14.4 (new), §15.2 (#4, #7(b)/(c)/(e), #8, #14, #15, #16, #18, #19), §16.
  - Dispositions:
    - Accepted: K-02, K-05, K-06, K-07, K-08, K-10, K-11.
    - Accepted with modification: K-01 (reaper thread instead of pool worker, cycle detection F3), K-03 (centralized definitions in ADR-003 §1 and narrowed execution environment destruction to user threads), K-04 (conditioned on `ASM-101`), K-09 (validation and IOCP association on calling thread; returning success transfers ownership).
    - Rejected: none.
- **Rev 4 Addendum (2026-12-06).** Incorporated additional team-lead requests and cross-document feedback into the same revision:
  - Error value structure (TLS Design §19.6, ADR-048 Rev 1): added "runtime arms timer, transform layer supplies value" exceptions to §9.2 deadline-expiry and close-wait rows, documented category names and `error_kind`, removed handshake timeout from runtime values in §15.2 #16, aligned ADR-007 §8 and Consequence 4, and recorded `REQ-TMR-06` confirmation in §14.4 #9.
  - `abort()` error notification (ADR-043 §1): user `abort()` also emits `operation_cancelled` before the close notification. Added execution environment destruction row to §5.5 table to distinguish `stop()` / execution environment destruction (no notifications) from `abort()` (error + close notifications). Updated §9.2 cancellation row, §14.4 #7, and §15.2 #19.
  - Test plan feedback (2 items from `plan/test/test-plan.md` §12 R-17, R-3): added ADR-011 §7 (thread-count query) and §8 (time source). Updated §8 table, §13 (new `PV-15`), and §14.4 #10–11.
  - Connection limit for adopted connections (ADR-047 §1 and Consequence 5, `api-compatibility.md` §9 & §16.1): documented adoption-group counters and placement (atomic counter, short-locked address table) in §5.2, added limit row in §9.2, and added `connection_limit_exceeded` to §15.2 #14 and #16. No new decisions.
  - Added OS random calls to `sys_api` scope (§8 table, ADR-011 §1, Test Plan §12 R-25).
  - Traceability gap cleanup (`plan/execution/roadmap.md` §12 #1, #2, #11): added `REQ-RT-22`~`27` rows to §11.1; aligned target decisions of `PV-01` (ADR-004, 011), `PV-02` (ADR-006), and `PV-09` (ADR-008) in §13 with ADR Pre-Verification sections; added `RISK-03` public wording in §14.2 #6 and referenced it from §15.2 #17; added `REQ-OBS-09` in §15.1 #9.
- **Rev 5 (2026-12-06).** Resolved findings from the second cross-review (`reviews/v2-plan/`); disposition log in `reviews/v2-plan/dispositions/arch-core.md`.
  - §7: documented `thread_system`'s share (J2) and the read-only view for cancellation tokens (V2-A-03).
  - §8: moved randomness source out of the `sys_api` row into a dedicated test translation unit row (J3); added list of checks omitted in Release builds (V2-D-10).
  - §13: added per-outcome branch paths to `PV-01` (V2-E-08) and forced cycle formation / judgment scope to `PV-14` (3) (V2-C-26).
  - §15.2 #14: corrected `REQ-API-9` to `REQ-API-09` (V2-B-25).
  - §11.1 (same day, stricter traceability rule J10): split four multi-requirement rows into single-requirement rows and noted the responsible section per row (`REQ-IO-06`, `07`, `10`~`14`, `16`, `17`). Decisions unchanged.
  - §9.2 (same day, `REQ-SEC-12`): added configuration value validation rules. Among runtime options, only deadlines previously used 0 to mean disabled/unlimited (ADR-007 §8), and none do now.
  - Same day: accepted `api-compatibility.md` K-12 (reap-path drop counter). Added cumulative reap-list drop count to ADR-009 §3-10 instrumentation and ADR-012 §3 snapshot, and added F1 diagnostic wording to ADR-009 §3-6.
  - Same day: added per-check branch paths to the decision-changing outcomes of §13 `PV-06` (per detailed plan feedback), and resolved the `REQ-API-26` tension row in ADR-003's satisfaction table.
  - Same day (narrow re-check `v2-recheck-de.md`): corrected "alternative (c)" to option (e) in §12.2 `ASM-17` and §13 `PV-09` to match ADR-009 Rev 5.
