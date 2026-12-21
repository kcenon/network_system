---
doc_id: "NET-GUID-055"
doc_title: "Requirements: Runtime, Sockets and OS Multiplexing, Timers, Buffers and Backpressure"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Requirements: Runtime, Sockets and OS Multiplexing, Timers, Buffers and Backpressure

> Status: Draft (2026-12-06). Areas: `RT`, `IO`, `TMR`, `BUF`. Assumption range: `ASM-01`–`ASM-19`, second range: `ASM-100`–`ASM-119` (Conventions §2).
> Conventions: `meta/plan-conventions.md`. Scope: `plan/charter/scope.md`.
> This document states only *what* is required. *How* is handed off to the design phase in Section 4.

## 0. Scope, Source Documents, and Excluded Claims

### 0.1 Scope

| Area | Coverage |
|------|----------|
| `RT` | Event loop, threading model, callback execution rules, stop and cancellation, lifetime of pending operations, thread_system integration, test seams (pool-less execution, clock, syscall layer) |
| `IO` | OS multiplexing backends, socket creation/accept/connect/close, platform pitfalls, name resolution, removal of synchronous blocking operations, socket options |
| `TMR` | Timers and deadline mechanisms |
| `BUF` | Write path, buffer ownership, three backpressure mechanisms (pending send bytes, receive queue, connection count) |

Out of scope: TLS stream layer and DTLS (`TLS`), protocol parsers and limit values (`PRT`, `SEC`), public API shape and compatibility (`API`, `MIG`), and the test plan itself (`TST`). Handoff points are documented in Section 5.

### 0.2 Source Documents

- `meta/plan-conventions.md`, `plan/charter/scope.md`
- Research: `r01-existing-asio-coupling.md`, `r03-thread-system-common-system.md`, `r05-os-io-apis.md`, `r06-prior-art.md`
- Verification: `v1-r01.md`, `v1-r03-r04.md`, `v1-r05.md`, `v1-r06.md`, `r01-corrections.md`, `r03-corrections.md`, `r05-corrections.md`, `r06-corrections.md`
- Boundary references only: `r04-downstream-consumers.md`, `r02-existing-api-tests-security.md` (verification status confirmed via `v1-r02.md`, `v1-r03-r04.md`)

### 0.3 Excluded Claims and Rationale

| Claim | Rationale |
|-------|-----------|
| Last appended sentence of `R1-C151` (distinguishing three mechanisms under the name "backpressure") | The correction log notes it "did not undergo cross-verification" (`r01-corrections.md` §10). The same facts are cited from verified claims `R2-C18` (receive queue) and `R2-C89` / `R2-C49` (connection count). |
| Fourth line of R5 Implications 3.1-10 (when an IOCP packet arrives) | It is in an implications section and remains unresolved in re-verification (`v1-r05.md` 6.2 1c). Factual claims `R5-C68`, `C70`, `C77`, `C78`, `C79` are cited directly instead. |
| `R3-C33`, `R3-C34` (lock-free queue, `adaptive_job_queue`) | Files are actively changing (`R3-C02`, `v1-r03-r04.md` 5.3). The plan does not rely on these queues. |
| "A limit can be applied to the default queue via `set_max_size()`" in `R3-C101` | Sentence was edited after re-verification and is based on static reading. Only "the default queue is unbounded" is used (`v1-r03-r04.md` 6.2). |
| 11 R3 claims not cross-checked by the verifier (`C32`, `C38`, `C39`, `C50`, `C51`, `C67`, `C68`, `C71`, `C80`, `C90`, `C92`) | Not needed for the requirements in this document, so they are not cited. |
| "kqueue defaults to reporting current state" in `R5-C51` | The claim itself labels this as an interpretation. Where needed, it is tracked as `ASM-03`. |
| `R5-C99` | Correspondence between documentation and code was not confirmed. |
| `R6-C101` | Retracted. |
| `R6-C45`, `R6-C82`, `R6-C83`, `R6-C84` | Marked `[secondary]`. Not used as sole evidence. `R6-C84` is used only in Section 4 as a supplement to `R6-C85` with a `[secondary]` marker. |
| `R6-C102`–`R6-C104` (Corosio migration reports) | Trial porting reports by stakeholders. Not used as requirement evidence. |
| Retry portions for `file_trans_system` and `pacs_system` in `R4-C66` | Marked `[unverified]`. |
| Unverified items in R5 §4 (macOS `close` EINTR, `MSG_NOSIGNAL` availability timeline, `accept4` in shipped libc) | Not used as evidence; promoted to assumptions (`ASM-04`–`ASM-06`). |
| "Design Implications" sections in all research documents | Per Conventions §1.2; read as guidance only. |
| `R4-C107`, `R6-C111` (source S-50), and the installation condition sentence of `R1-C161` | Added after re-verification without cross-verification (`summary.md` §6.3). `R4-C107` and `R6-C111` are cited only as supplementary evidence alongside other verified claims (GAP-BUF-02, REQ-BUF-05, REQ-RT-02, REQ-RT-13); no requirement relies solely on them. Only the body (a)–(c) of `R1-C161` is cited. |

Expressions in R1 that rely on Asio semantics ("write all", "read exactly N bytes") have unverified Asio-side semantics (`v1-r01.md` 6.6-5). This document treats only the fact that "existing code calls the `asio::async_write` and `asio::async_read` free functions" (`R1-C26`, `R1-C27`).

## 1. Gaps

"Type" uses three codes: **A** — previously provided by Asio and must be built directly; **T** — missing from `thread_system` (or `common_system`); **E** — missing or non-functional in the existing implementation.

### 1.1 RT

| ID | Gap | Type | Evidence | Existing State |
|----|-----|------|----------|----------------|
| GAP-RT-01 | I/O event loop, completion handler dispatch, work posting (`post`), and a keep-alive mechanism when idle | A, T | `R1-C09`, `R1-C11`, `R1-C14`, `R1-C91`, `R3-C98`, `R3-C52`, `R3-C53`, `R3-C54` | Each component creates an `io_context` whose `run()` dispatches completions. `thread_system` has neither I/O multiplexing nor a completion callback model. |
| GAP-RT-02 | Mechanism to wake a waiting loop from another thread | A, T | `R3-C57`, `R3-C100` | Handled internally by Asio. `thread_base` has no wakeup hook. `common_system`'s eventfd/kqueue wakeup is dedicated to file watching. |
| GAP-RT-03 | Architecture where thread count does not scale with component count | E | `R1-C89`, `R1-C92`, `R1-C93` | Each component occupies one pool thread long-term with `run()` (based on grep of `run()` call sites; startup code was not read line by line per component, `R1-C92`). Pool size is forced to at least 32 to avoid starvation. |
| GAP-RT-04 | Per-connection serialization of read, write, and close (strand equivalent) | A, T | `R1-C100`, `R1-C102`, `R1-C152`, `R3-C49` | Only plaintext `tcp_socket` posts to the socket executor. TLS, UDP, DTLS, and QUIC sockets start operations directly on the calling thread. `thread_system` has no same-key serial execution. |
| GAP-RT-05 | Contract for per-connection callback serialization, ordering, and re-entrancy rules | E | `R1-C104`(6), `R1-C92` | No contract wording exists. Serialization occurs only as a side effect of one `run()` thread per component. |
| GAP-RT-06 | Behavior of `stop` called from inside a callback | E | `R1-C104`(3), `R1-C155`(b) | Contract states "safe from callbacks, blocks until shutdown". Implementation appears to wait for the `run()` thread currently executing the callback to exit (not verified at runtime). |
| GAP-RT-07 | Clean shutdown and destruction ordering without workarounds | E | `R1-C98`, `R1-C107`, `R1-C108`, `R1-C109`, `R1-C110` | Intentionally leaks `io_context` and managers via no-op deleters. Uses `stop()` followed by `restart()`+`poll()` to destroy remaining handlers. Clients wait up to 100 ms for cleanup. |
| GAP-RT-08 | Guarantee of "no callbacks after `stop` returns" | E | `R4-C106`, `R4-C75`, `R4-C76` | Absent from provider docs. Consumer (`pacs_system`) relies on this assumption while still sleeping an extra 50 ms after `stop()` and clearing callbacks to `nullptr`. |
| GAP-RT-09 | Handling of exceptions thrown by pool jobs | T | `R3-C21`, `R3-C22`, `R3-C60` | `thread_system` worker loop catches only `std::exception` derivatives; on catch it sleeps with exponential backoff and exits the thread after 10 consecutive failures. Non-`std::exception` exceptions are uncaught. |
| GAP-RT-10 | Stop and restart semantics | T | `R3-C14`, `R3-C16`, `R3-C17`, `R3-C18` | `stop(false)` does not guarantee draining queued jobs. On restart, worker cancellation tokens remain cancelled (static reading). |
| GAP-RT-11 | Pool-less single-threaded execution, clock injection, and syscall layer injection | E | Judgment: existing tests manipulate Asio objects directly (`R1-C88`). `run()` executes only on a pool or `std::async` (`R1-C91`). | Tests are tightly coupled to wall-clock time and real sockets. |

### 1.2 IO

| ID | Gap | Type | Evidence | Existing State |
|----|-----|------|----------|----------------|
| GAP-IO-01 | Platform-specific multiplexing backends (epoll, kqueue, IOCP, etc.) | A, T | `R3-C98`, `R5-C01`, `R5-C48`, `R5-C62`, `R6-C08`, `R6-C16`, `R6-C17` | Asio uses Linux epoll (ET), kqueue (`EV_CLEAR`), and Windows IOCP (based on Asio 1.39.0; whether pinned 1.30.2 matches was not verified, `R1-C147`). As an exception, two QUIC adapters directly poll with `poll`/`WSAPoll` on a 10 ms period (`R1-C99`). |
| GAP-IO-02 | Socket, acceptor, endpoint, and address types | A | `R1-C17`–`R1-C25`, `R1-C82`, `R1-C85`, `R1-C156` | Asio types leak into public headers. Constructors open, bind, and listen in one step. Server bind and UDP are hardcoded to IPv4. |
| GAP-IO-03 | Platform handling of asynchronous connect and accept | A | `R1-C29`, `R1-C30`, `R5-C20`, `R5-C21`, `R5-C26`, `R5-C59`, `R5-C72`–`R5-C74`, `R5-C125`, `R5-C126` | Handled by Asio `async_connect` and `async_accept`. Accepted socket flag inheritance is opposite across platforms, and macOS lacks `accept4`. |
| GAP-IO-04 | fd/handle lifetime: late events for closed fds, `close` errors, and pending operations on close | A | `R5-C13`, `R5-C14`, `R5-C68`, `R5-C70`, `R5-C77`–`R5-C79`, `R5-C124`, `R6-C14`, `R6-C94`, `R6-C105` | Handled by Asio `descriptor_state`, though even that approach has race reports (`R6-C94`, reporter's claim). |
| GAP-IO-05 | Process-level pitfalls: SIGPIPE, EINTR, close-on-exec, fork | A | `R5-C24`, `R5-C58`, `R5-C108`–`R5-C116`, `R5-C129` | How Asio handled these was outside R1 scope (`R1` §4.1). The new runtime must define them directly. |
| GAP-IO-06 | Name resolution | A | `R1-C117`, `R1-C118`, `R1-C119`, `R5-C100`–`R5-C103` | Asio resolver: 3 async sites, 8 sync sites. UDP resolves IPv4 only. |
| GAP-IO-07 | Synchronous blocking I/O inside the library | E | `R1-C154`, `R1-C103`, `R2-C17` | Contains sync name resolution, sync `connect`, sync `asio::write`, sync TLS handshake, calling-thread `restart()`+`run()`, and `result.get()` waits. `secure_messaging_client::start()` can block without an upper bound. |
| GAP-IO-08 | Applying socket options | E | `R1-C59`, `R1-C116`, `R2-C47` | `no_delay` and `keep_alive` exist as config fields only, with no code applying them. |
| GAP-IO-09 | Graceful close that flushes pending writes before closing | E | `R1-C107`, `R4-C63` | TCP socket close runs `cancel`, `shutdown`, `close`. Consumer (`pacs_system`) delays close by at least 500 ms so the last write can drain. |
| GAP-IO-10 | Entry point to adopt an already-open socket | E | `R4-C48`, `R4-C60` | `pacs_bridge` passes an Asio socket into a session constructor. Removing Asio eliminates this path. |

### 1.3 TMR

| ID | Gap | Type | Evidence | Existing State |
|----|-----|------|----------|----------------|
| GAP-TMR-01 | Cancellable timers that do not occupy worker threads | A, T | `R1-C16`, `R1-C112`, `R3-C44`, `R3-C45`, `R3-C47`, `R3-C86`, `R3-C97` | Asio `steady_timer` is used for dead-session cleanup, heartbeats, HTTP/2 SETTINGS waits, and QUIC draining/retransmission. `thread_system` delayed execution holds a worker in `sleep_for`; token timeouts spawn a thread per token; `IExecutor` delayed execution cannot be cancelled. |
| GAP-TMR-02 | Per-connection deadlines (connect, read, write, idle) | E | `R1-C59`, `R1-C115`, `R2-C21`, `R2-C91` | Timeout fields are stored only. TCP connections have no timer deadlines. Idle-session cleanup has no caller. |
| GAP-TMR-03 | Blocking waits used instead of timers | E | `R1-C114` | Handshake `wait_for(10s)` / `wait_for(30s)` and reconnect `sleep_for(backoff)` block the calling thread. |
| GAP-TMR-04 | Rearmable timer supply (QUIC, DTLS) | A, E | `R1-C113`, `R1-C157`, `R1-C99` | QUIC core exposes only `next_timeout()`/`on_timeout()`. The Asio path uses `steady_timer`; the custom path checks via a 10 ms `poll` loop. DTLS has no retransmission timer calls. |

### 1.4 BUF

| ID | Gap | Type | Evidence | Existing State |
|----|-----|------|----------|----------------|
| GAP-BUF-01 | Single write path and write queue per connection | E | `R1-C103`, `R1-C152`, `R1-C153`, `R4-C04`, `R4-C05`, `R4-C78`, `R4-C103` | Five different write mechanisms exist (executor `post`, direct `async_write`, direct `async_send_to`, queue+`post`, sync `write`). Even plaintext TCP lacks a write queue. `pacs_system` patches the provider copy because overlapping writes corrupt PDUs. |
| GAP-BUF-02 | Limit on pending send bytes | E | `R1-C151`, `R1-C161`, `R2-C88`, `R4-C107` | Defined only on plaintext `tcp_socket`, not enforced on the normal send path, and defaults to unlimited. Used by none of the 11 downstream repositories. Not a compatibility target; this is new work. |
| GAP-BUF-03 | Byte-based limit on the receive queue | E | `R2-C18` | Server sessions stop when queued message count reaches `1000 * 2`. Because it is count-based, memory bounds vary with message size. |
| GAP-BUF-04 | Upper bound on connection count | E | `R2-C89`, `R2-C49` | TCP `messaging_server` and HTTP/1.1 server have no cap. Session manager thresholds are used for statistics only. |
| GAP-BUF-05 | Backpressure independent of pool queues | T | `R3-C30`, `R3-C31`, `R3-C101`, `R3-C102` | Default pool queue is unbounded. `block` policy has no success path; `drop_newest` returns success even when dropping. On stop-then-restart, an injected queue reverts to the unbounded default queue (static reading). |
| GAP-BUF-06 | Byte buffer ownership and partial-write handling | A | `R1-C26`, `R1-C27`, `R1-C38`, `R5-C36`, `R5-C71`, `R5-C92` | Delegated to `asio::buffer` and `async_write`/`async_read` free functions. On completion-notification backends, the buffer is passed at submission and owned by the system until completion. |

## 2. Requirements

Format: requirement statement, rationale/evidence, level, verification, and related items. "New work" means introducing functionality that did not previously exist (Conventions §6.1). "Hard to reverse" marks decisions per Conventions §6.4. "Provisional" next to a numeric value indicates no empirical evidence yet, paired with the method to finalize it.

### 2.1 RT: Runtime and Threading Model

**REQ-RT-01** The runtime must provide an event loop that receives OS I/O notifications and executes registered completion handlers without Asio.
- Rationale: `R1-C09`, `R1-C14`, `R1-C91`, `R3-C98`, `R3-C52`–`R3-C54`. Problem definition in Scope §1.
- Level: Mandatory (without this, no other mandatory requirement can be tested).
- Verification: Analysis — zero `asio` or `boost/asio` includes or links in install artifacts and build graph. Test — loopback echo (connect, send, receive, close) passes on all three platforms.
- Related: GAP-RT-01, §4.1, §4.2, §4.11.

**REQ-RT-02** No more than one user callback or internal completion handler belonging to the same connection may execute concurrently.
- Rationale: Judgment. The contract has no wording on this (`R1-C104`(6)). Existing code is effectively serialized only because of a single `run()` thread (`R1-C92`). Consumers reassemble framing by concatenating received chunks (`R4-C68`, `R4-C69`); overlapping callbacks on the same connection break reassembly. Asio documents that concurrent use of a single I/O object is unsafe (`R6-C06`), and crash reports exist from multiple threads writing or closing the same socket (`R6-C90`, `R6-C111`). Existing code also notes a SEGV from starting an operation on another thread (`R1-C102`).
- Level: Mandatory. Hard to reverse (threading model).
- Verification: Test — with 4 or more workers and 100 connections under bidirectional load, increment a per-connection atomic counter on callback entry and decrement on exit. Fail if the counter ever reaches 2 or more. Zero TSan reports.
- Related: GAP-RT-04, GAP-RT-05, §4.2, §4.3.

**REQ-RT-03** Receive callbacks on the same connection must be invoked in the exact order in which bytes were read from the socket.
- Rationale: `R4-C68`, `R4-C69`, `R4-C101` (provider sessions deliver read chunks in queue order). Judgment: serialization alone (REQ-RT-02) does not guarantee ordering if chunks traverse multiple queues.
- Level: Mandatory (behavior consumers actively rely on).
- Verification: Test — sender transmits a 64 MiB sequence-numbered byte stream; concatenating payloads in receive-callback order must match the source byte-for-byte in both 1-worker and 4-worker configurations.
- Related: GAP-RT-05, §4.3.

**REQ-RT-04** The runtime must provide a configuration in which callbacks for different connections can execute concurrently across multiple threads.
- Rationale: The contract permits "Multiple callbacks may execute concurrently for different sessions" (`R1-C104`(4)), and consumers lock shared state themselves inside callbacks (`R4-C64`). Judgment: permitting concurrency without providing a multi-threaded configuration lets one slow callback block other connections.
- Level: Recommended (operational quality).
- Verification: Test — in a 2-worker configuration, receive callbacks of two connections wait for each other at a shared barrier. Both must pass the barrier within 2 seconds (provisional; finalize via CI measurement).
- Related: §4.2, `ASM-09`.

**REQ-RT-05** All public methods must operate without data races when invoked concurrently from any thread.
- Rationale: `R1-C104`(1), `R1-C104`(2), `R2-C115`. Previously, posting operation starts to the socket executor existed only for plaintext TCP; TLS and UDP families started directly on the calling thread (`R1-C152`). Even plaintext TCP lacked a write queue serializing writes one at a time (`R1-C103`, `R4-C05`).
- Level: Mandatory (public API contract).
- Verification: Test — 8 threads invoke `send`, callback setters, `close`, and `stop` on the same connection/object randomly 10,000 times. Zero TSan reports and zero ASan reports, for plaintext, TLS, and UDP connections respectively.
- Related: GAP-RT-04, REQ-BUF-01.

**REQ-RT-06** Public methods must never invoke a user callback synchronously on the calling thread.
- Rationale: Judgment. If calling a public method on a connection from inside a callback re-enters a callback recursively, it violates REQ-RT-02 or deadlocks on user locks. Prior art defines this explicitly in the API (`R6-C95`: muduo deferred execution, folly `runInEventBaseThreadAlwaysEnqueue`). The existing contract lacks re-entrancy wording (`R1-C104`(6)).
- Level: Mandatory.
- Verification: Test — call `send`, `close`, callback setters, and `stop` from inside a receive callback; fail if a thread-local callback nesting depth counter ever reaches 2. Tested in both single-threaded execution (REQ-RT-17) and multi-threaded configurations.
- Related: GAP-RT-05, §4.3.

**REQ-RT-07** Calling callback setter methods while a connection is active must be thread-safe, and events processed after the setter returns must be delivered to the new callback.
- Rationale: `pacs_system` replaces session receive and error callbacks inside the connect callback (`R4-C62`, `R4-C96`). Conflict: existing `callback_adapter` docs state "Setting callbacks should be done before starting the client" (`R1-C104`(4)). Actual consumer usage takes precedence.
- Level: Mandatory (behavior consumers actively use).
- Verification: Test — with a peer sending data immediately upon connection, replace the receive callback inside the connect callback. Across 10,000 iterations, the old callback must never fire and all bytes must arrive at the new callback.
- Related: REQ-RT-05.

**REQ-RT-08** Calling `stop` from inside a user callback of that object must not deadlock.
- Rationale: `R1-C104`(3) ("Safe to call from any thread including callbacks"), `R1-C155`(b) (existing implementation appears to wait for its own thread to exit). `thread_system`'s `thread_base::stop()` returns an error when called from the same thread (`R3-C58`). Consumers maintain a dedicated closer thread to avoid closing inside callbacks (`R4-C63`).
- Level: Mandatory (public API contract).
- Verification: Test — call `stop` from connect, receive, error, and disconnect callbacks on both client and server. Across 1,000 iterations, each must return within 5 seconds (provisional; finalize via CI measurement). Same in single-threaded execution.
- Related: GAP-RT-06, §4.4.

**REQ-RT-09** When `stop` is called from an external thread (a thread neither driving any runtime loop nor inside any runtime callback, `ADR-003` §1), it must return only after all in-progress user callbacks have finished and cleanup of all pending operations is complete.
- Rationale: Server contract "The method blocks until shutdown is complete" (`R1-C104`(3)). Consumers rely on dropping socket and session pointers immediately after `stop()` (`R4-C75`).
- Level: Mandatory (public API contract).
- Verification: Test (thread-driven runtime, real loop thread) — while a receive callback is paused waiting on a test-controlled latch, an external thread calls `stop`. After confirming via runtime instrumentation that `stop` has entered the stopping state, the test waits 200 ms (provisional) and releases the latch. Fail if `stop` returns before the latch is released, or if active callback count or pending operation count (runtime instrumentation) is non-zero immediately after `stop` returns. Because a callback must be running on another thread when `stop` is called, caller-driven single-threaded tests cannot substitute for this verification.
- Related: GAP-RT-06, GAP-RT-07, §4.4, `ADR-003`. `stop` called from a loop thread outside a callback (posted task, another runtime's callback) is outside this requirement (it does not block, REQ-IO-24).

**REQ-RT-10** After `stop` returns (or, when called from a callback, after that callback returns), no user callback registered on that object or its sessions may be invoked again.
- Rationale: `R4-C106` (`pacs_system` captures `this` in callbacks and relies on this guarantee), `R4-C75`, `R4-C76`. Existing provider did not document this.
- Level: Mandatory (behavior consumers actively rely on).
- Verification: Test — `stop` a server with 50 connections continuously receiving data, and immediately destroy the object captured by callbacks upon return. Across 1,000 iterations, zero ASan reports and zero post-destruction callback invocations.
- Related: GAP-RT-08, §4.4, `ADR-003`. Wording may be updated once the API decision on shutdown notifications is finalized (see Revision History).

**REQ-RT-11** Completion of every asynchronous operation (connect, accept, read, write, name resolution) must be handled exactly once as success, error, or cancellation.
- Rationale: A late cancellation request can race with normal completion (`R5-C77`, `R6-C23`). Prior art delivers cancelled operations as a single completion (`R6-C30`, `R6-C91`). Existing code relies on per-object `cancel`/`close` plus `restart()`+`poll()` to drain handlers (`R1-C107`). Because `thread_system::stop(false)` does not drain queued jobs, delegating completion handling to the pool queue risks dropping completions (`R3-C16`).
- Level: Mandatory.
- Verification: Test — using the syscall seam (REQ-RT-19), inject cancel, close, and `stop` at random points for every operation kind. Each operation must observe a completion count of exactly 1 across 100,000 iterations, with zero LSan leaks.
- Related: GAP-RT-07, GAP-RT-10, REQ-IO-14.

**REQ-RT-12** Buffers, connection state, and OS structures (`OVERLAPPED`, data referenced by SQEs) referenced by a pending operation must not be freed until that operation's completion has been processed.
- Rationale: `R5-C69`, `R5-C71`, `R5-C76`, `R5-C79`, `R5-C36`, `R5-C127`. Lifetime rules in prior art (`R6-C24`, `R6-C30`, `R6-C89`). Suspected defect of the same class in existing code: a late completion writes to a promise destroyed after handshake wait timeout (`R2-C116`, static inference, not reproduced at runtime).
- Level: Mandatory (defense against a known defect class).
- Verification: Test (real OS backends) — close 1,000 connections with pending reads and writes in random order and destroy their owning objects. Zero ASan reports on Linux and macOS. On Windows, must include calling `closesocket` with pending `WSARecv`/`WSASend` and destroying the owning object; pass criteria use the memory-error detectors in the Windows test gate (debug heap checks, `OVERLAPPED`/buffer allocation counters) with zero reports. Windows ASan is used for gating only when it becomes a gate tool.
- Related: GAP-IO-04, REQ-IO-14, §4.8.

**REQ-RT-13** Calling `stop` or `close` multiple times or concurrently from multiple threads must execute the stop/close procedure exactly once.
- Rationale: `R1-C104`(1), `R1-C108` (existing code uses CAS to guard duplicate stop), `R6-C111` (report of concurrent `close` from two threads causing a crash).
- Level: Mandatory (public API contract).
- Verification: Test — 16 threads call `stop` simultaneously on the same object, repeated 10,000 times. Close syscall count (via seam) is exactly 1 per socket, with zero ASan/TSan reports.
- Related: REQ-IO-05.

**REQ-RT-14** Runtime shutdown and destruction must release all owned resources without intentional leaks (no-op deleters).
- Rationale: `R1-C98`, `R1-C110`. Judgment: masking static destruction order bugs with intentional leaks defeats leak detection.
- Level: Recommended. New work.
- Verification: Test — create client/server, open 100 connections, and stop, repeated 100 times, then exit the process. Zero LSan leaks and zero crashes during static destruction.
- Related: GAP-RT-07.

**REQ-RT-15** Every call site invoking user code inside the runtime and every job submitted by the runtime to the `thread_system` pool (name resolution and user-offloaded jobs) must catch both `std::exception` derivatives and all other exceptions (`...`), so that no exception ever reaches the `thread_system` worker loop or the runtime loop.
- Scope of user code: includes not only user callbacks, but any user function that can execute on a runtime thread (loop thread, pool worker), including functions registered via objects handed to the user by the runtime (e.g., callbacks registered on a connection cancellation token passed to an offloaded job). There must be no path where such a function runs on a runtime thread without exception protection. How to prevent it (wrapped execution, execution off runtime threads, or disallowing registration) is a design choice.
- Rationale: The worker loop catches only `std::exception`, sleeps with exponential backoff (up to 10 s) on catch, and exits the thread after 10 consecutive catches; other exceptions are uncaught (`R3-C21`), and `current_job_` remains set on the exception path (`R3-C22`), both from static reading (`ASM-02`). Callbacks registered on `thread_system`'s `cancellation_token` execute on the thread that calls `cancel()` (`R3-C43`); thus if the runtime calls `cancel()` on the loop thread when closing a connection, user-registered callbacks would run on the loop thread outside the dispatcher's guard (2nd review V2-A-03; source verification that `cancel()` lacks exception protection is the reviewer's finding and not in an R3 claim).
- Level: Mandatory.
- Verification: Test (simulation or real backend) — receive callback alternately throws `int` and `std::runtime_error` 1,000 times; process stays alive and echo latency on another connection stays within 100 ms (provisional). Test (real execution environment: `thread_system` pool) — user-offloaded jobs and name-resolution jobs (injected resolver) each alternately throw `int` and `std::runtime_error` 1,000 times; process stays alive, pool worker count (internal thread counter, `ADR-011` §7) does not decrease, and echo on other connections continues. Simulation backends cannot substitute (no pool worker loop). Test (real execution environment) — an offloaded job attempts to register or registers a throwing callback on the cancellation handle passed to it, then the connection closes; pass if registration is rejected or if the process and loop survive and other connections continue echoing. Handling policy is decided in §4.10.
- Related: GAP-RT-09, §4.10, §4.9, `ADR-009` (cancellation token row and §5), REQ-IO-24.

**REQ-RT-16** The runtime must not restart a `thread_system` pool after stopping it; if it needs to run again, it must create a new pool.
- Rationale: Restarting reverts an injected queue to the unbounded default queue (`R3-C102`), leaves worker cancellation tokens cancelled so `future_job` tasks can fail as cancelled (`R3-C18`), and restart tests do not assert outcomes (`R3-C17`). Consumers reconnect by calling `start` again on a client (`R4-C66`).
- Level: Mandatory.
- Verification: Analysis — inspect runtime code to confirm `thread_system` pool `start()` is called only once immediately after pool construction. Test — repeat client `start`/`stop` 100 times, then verify send/receive succeeds and pending pool job count returns to 0.
- Related: GAP-RT-10, GAP-BUF-05, `ASM-01`, `ASM-02`.

**REQ-RT-17** The runtime must provide a mode that drives the event loop on the calling thread—one step at a time or until no work remains—without a `thread_system` pool.
- Rationale: Judgment. Deterministic reproduction of ordering and races requires single-threaded execution (test seam). Prior art provides the same mechanism: tokio current-thread scheduler (`R6-C37`), single-thread-bound libuv loop (`R6-C26`), Asio `concurrency_hint` 1 (`R6-C03`). This also decouples runtime tests from `thread_system` exception/stop semantics (`R3-C16`, `R3-C21`).
- Level: Mandatory (without this, REQ-RT-02, 03, 06, 11 and REQ-IO-04 cannot be tested deterministically).
- Verification: Demonstration — a test binary that does not link `thread_system` completes a loopback echo using only single-step drive calls. Two runs with identical input produce identical callback invocation traces.
- Related: GAP-RT-11, §4.2, §4.11, §5.4.

**REQ-RT-18** Runtime timers and deadlines must read the current time from an injectable monotonic clock.
- Rationale: Judgment. Deterministic testing of timer cancel/expiry races (REQ-TMR-02, 03) and deadlines (REQ-TMR-06) without wall-clock delays requires a swappable clock.
- Level: Mandatory (without this, REQ-TMR-02, 03, 06 cannot be tested deterministically).
- Verification: Demonstration — a test expires a 30-second idle deadline within 1 second of real elapsed time using a fake clock.
- Related: GAP-RT-11, REQ-TMR-04, §4.6.

**REQ-RT-19** The runtime must have a replaceable layer (syscall seam) for socket and multiplexing system calls.
- Rationale: Judgment. `EINTR` (`R5-C112`), short writes, spurious readiness (`R5-C89`), late events for closed fds (`R5-C14`), and IOCP no-packet cases (`R5-C70`, `R5-C77`, `R5-C78`) are difficult to trigger reliably with real sockets.
- Level: Mandatory (without this, REQ-IO-02–05, 11, 14 and REQ-BUF-03 cannot be tested).
- Verification: Demonstration — tests using the seam to inject `EINTR`, 1-byte writes, `EAGAIN`, and `ECONNRESET` on targeted calls are used to verify the respective requirements.
- Related: GAP-RT-11, §5.4.

**REQ-RT-20** The number of threads used by the runtime must not grow proportionally with the number of open client, server, or connection objects.
- Rationale: `R1-C92`, `R1-C93` (occupying one thread per component forced the pool to at least 32 threads).
- Level: Recommended (operational quality).
- Verification: Test — configure 4 workers and open 200 clients and 1 server. Fail if process thread count (test-support target thread-count query, `ADR-011` §7) exceeds "configured value + fixed constant", where configured value is loop count and fixed constant is pool worker count + 1 reaper thread (`runtime-architecture.md` §4.4). The test records the pool worker count used and uses that sum as the threshold.
- Related: GAP-RT-03, §4.2.

**REQ-RT-21** The amount of work an event loop iteration spends on a single connection must be bounded, so that other connections' events are still processed even when one connection is continuously ready.
- Rationale: Risk of starving other fds while draining in edge-triggered mode (`R5-C06`), and starvation cases/mitigations in prior art (`R6-C97`, `R6-C38`, `R6-C108`).
- Level: Recommended (operational quality).
- Verification: Test — in single-threaded execution, while continuously pumping data into one connection, echo round-trip latency on another connection must not exceed 100 ms (provisional; finalize by measurement).
- Related: §4.2.

**REQ-RT-22** The runtime and execution environment (the object owning the loop thread provider and resolution/offloading pool, `runtime-architecture.md` §3.1.1) must never detach any thread, and after the execution environment destructor returns, zero threads created by that execution environment may remain.
- Rationale: `REQ-TST-07` (no lingering threads). Existing code hides static destruction issues behind intentional leaks (`R1-C98`, `R1-C110`). Judgment: detaching threads on the path where a runtime is dropped inside a callback (`ADR-003` §5) breaks sanitizers, leak checks, and library unloading.
- Level: Mandatory (needed to test mandatory requirement `REQ-TST-07`). New work.
- Verification: Test — both thread-count tests of `REQ-TST-07` (stopping/releasing the runtime on a user thread then destroying the execution environment; dropping the last runtime reference inside a callback then destroying the execution environment on a user thread). When the execution environment destructor returns, its internal thread count (`ADR-011` §7 (a)) must be 0 and the process thread count (test-support target thread-count query, `ADR-011` §7 (b)) must equal the warmed-up baseline. Test — reaper path: inside a callback of execution environment Y, drop the last handle of a legacy-style component owning a different execution environment X so X is queued onto Y's reaper list (`ADR-009` §3-10); destroy Y on a user thread; verify internal thread counts of both X and Y (including Y's reaper thread and all threads created by X) are 0 and process thread count equals baseline (`ADR-009` §3-10 invariant I4), across 1,000 iterations (provisional, design `PV-14` (1)). Inspection — zero `detach` calls in runtime and execution environment code.
- Related: GAP-RT-07, REQ-RT-14, REQ-RT-27, `ADR-003` §5, `ADR-009` §3 (including §3-10), `ADR-011` §7.

**REQ-RT-23** If an execution environment is destroyed on a non-user thread (any runtime's loop thread, inside `run_once`, inside a user callback, or any execution environment's loop worker, pool worker, reaper thread, or offloaded job), the runtime must detect this and emit a diagnostic.
- Terminology: internal thread, external thread, execution environment thread, and user thread follow `ADR-003` §1. A user thread is an external thread that is not a thread of any execution environment.
- Rationale: A thread cannot join itself, leaving no normal progress path (`ADR-003` §5 F1, `ADR-009` §3-6). If another execution environment's thread performs destruction, wait cycles can form across execution environments and the library cannot prevent them; user threads never block on internal library waits and thus cannot participate in cycles (`ADR-003` §1 Decision (B)). Destruction on a user thread is outside this requirement (REQ-RT-24). Judgment: without detection, violations surface silently as deadlocks or use-after-free. Post-detection handling (diagnostic followed by process termination) is a design decision per `ADR-003` §5.
- Level: Mandatory (mechanism to surface violations of REQ-RT-22).
- Verification: Test (death test) — drop the last owner of an execution environment in each of: (1) a receive callback of that execution environment's runtime; (2) a pool worker (offloaded job) of another execution environment; (3) the reaper thread of another execution environment. Each case must emit a diagnostic stating that execution environment destruction occurred on a non-user thread and terminate the process as specified in `ADR-003`. Deadlock (10 s, provisional) or silent continuation fails.
- Related: REQ-RT-22, REQ-IO-24, `ADR-003`, `ADR-009`.

**REQ-RT-24** An execution environment must be destructible on a user thread (`ADR-003` §1), and if attached runtimes still exist at that point, it must stop all of them, join every thread it created, and then return.
- Rationale: Design establishes this as a normal path rather than a violation (`ADR-009` §3 (rev 2) items 1–3, `ADR-003` §2 table and §5, `runtime-architecture.md` §3.1.1). Judgment: making destruction order a usage rule forces compatibility layers and users to coordinate ordering, with violations causing termination. `REQ-TST-07` (no lingering threads) and REQ-RT-22 must hold on this path as well.
- Level: Mandatory.
- Verification: Test — with an attached runtime actively exchanging data over 50 connections (test value), destroy the execution environment on a user thread without first stopping or releasing the runtime or components. Before the destructor returns, the runtime must be stopped (zero user callbacks thereafter, same check as REQ-RT-10), internal thread count (`ADR-011` §7 (a)) must be 0, and process thread count (test-support target thread-count query, `ADR-011` §7 (b)) must equal the warmed-up baseline. Zero ASan/TSan reports. Tested for both thread-driven and caller-driven (no driver) runtimes.
- Related: REQ-RT-22, REQ-RT-23, REQ-RT-25, REQ-RT-26, `ADR-003`, `ADR-009`.

**REQ-RT-25** After an execution environment is destroyed, method calls and releases on any remaining runtime, component, or session handles must not access freed memory and must return defined results per method (creation and `start` return "execution environment shut down" error; session send returns "connection closed" error; stop-family operations such as `stop` and `wait_for_stop` succeed).
- Rationale: Existing code has a lifetime defect of this class: a late completion writes to a destroyed promise after handshake timeout (`R2-C116`, static inference, not reproduced at runtime). This extends the lifetime requirement for pending operation resources (REQ-RT-11, REQ-RT-12) to the boundary between execution environment and handles (judgment). Result table is in `ADR-009` §3-4, `ADR-003` §7, and `runtime-architecture.md` §9.2 ("execution environment shut down" category).
- Level: Mandatory (defense against a known use-after-free class).
- Verification: Test — after the destruction in REQ-RT-24, call every public method on remaining runtime, component, and session handles once and then release them. Fail if any method's actual result differs from the expected-result table. Zero ASan/TSan reports.
- Related: REQ-RT-11, REQ-RT-12, REQ-RT-24, `ADR-009`, `ADR-003`.

**REQ-RT-26** Creating a runtime from an execution environment during or after its destruction must fail with an "execution environment shut down" error and must not spawn any threads.
- Rationale: `ADR-009` §3-5, `runtime-architecture.md` §9.2. Judgment: if destruction races with attachment and produces a runtime that is attached yet absent from the stop list, threads will linger after REQ-RT-24's join.
- Level: Mandatory.
- Verification: Test — while a user thread destroys an execution environment, 8 other threads (provisional, design `PV-03`) concurrently create runtimes using the same execution environment handle, repeated 1,000 times (provisional, same source). Every creation must result in either "succeeded then stopped" or "execution environment shut down" error. After each destruction returns, internal thread count (`ADR-011` §7 (a)) must be 0, process thread count (test-support target thread-count query, `ADR-011` §7 (b)) must equal the warmed-up baseline, and ASan/TSan reports must be 0.
- Related: REQ-RT-22, REQ-RT-24, `ADR-009`.

**REQ-RT-27** If a cycle forms in which reaper threads attempt to destroy each other's execution environments (e.g., two legacy-style components each hold the last handle to the other in callbacks and drop them inside their respective callbacks), the runtime must detect the cycle and emit a diagnostic.
- Rationale: `ADR-009` §3-10 (reaper list, reaper thread, cycle detection F3), `ADR-003` §1 Decision (D). Judgment: without detection, two reaper threads wait forever to join each other, leaving lingering threads (violating REQ-RT-22 and `REQ-TST-07`) unnoticed until process exit. Post-detection handling (diagnostic followed by process termination) is a design decision per `ADR-009` §3-10.
- Level: Mandatory (same criterion as REQ-RT-23: mechanism to surface violations of REQ-RT-22; conditional, see Related).
- Verification: Test (death test) — construct 2-node and 3-node reaper cycles, 1,000 runs each (provisional, design `PV-14` (3)). Include in the verdict only runs where instrumentation confirms a cycle actually formed (each execution environment's "currently reaping" slot and reaper list state), and record the count of non-forming runs separately. Also run on the simulation backend to force deterministic formation. Every confirmed cycle must terminate with a cycle diagnostic (identifying involved component kinds and alternatives). Any run exceeding the time limit (10 s, provisional, same source) fails. An acyclic chain (depth 3) must complete without diagnostic (zero false positives).
- Related: REQ-RT-22, REQ-RT-23, `ADR-009` §3-10, `ADR-003` §1. Depends on user decision D11 (legacy component behavior; main-session recommendation awaiting user confirmation, judgment J1) and pre-verification `PV-14`. If D11 is finalized differently, revisit this requirement. If `PV-14` fails and the reaper mechanism (`ADR-009` §3-10) is withdrawn, withdraw this requirement (keep the ID and mark "Withdrawn" with reason). A "missed cycle" triggering withdrawal counts only runs where cycle formation was confirmed without diagnostic (2nd review V2-C-26).

### 2.2 IO: Sockets and OS Multiplexing

**REQ-IO-01** The runtime must provide a multiplexing backend on each of Linux, macOS, and Windows that receives readiness or completion notifications for many sockets in a single wait call.
- Rationale: `R5-C01`, `R5-C48`, `R5-C62`, `R3-C98`. Target platforms are defined in Scope §4 A2.
- Level: Mandatory.
- Verification: Test — echo over 10,000 concurrent connections (provisional, `ASM-11`) passes on each platform. Analysis — design review confirms no per-socket threads or periodic polling in the backend.
- Related: GAP-IO-01, §4.1.

**REQ-IO-02** Readiness-notification backends must not lose subsequent notifications when readable or writable data remains after handling a notification.
- Rationale: In edge-triggered mode, partial reads followed by waiting can stall (`R5-C03`, `R5-C04`, `R5-C05`). mio has the same contract (`R5-C89`, `R6-C36`).
- Level: Mandatory.
- Verification: Test — peer sends 2× the receive buffer size in one burst and then sends nothing further. All bytes must arrive at the receive callback without additional sends. Same when the seam limits each read to 1 byte.
- Related: §4.1.

**REQ-IO-03** When an operation attempted after a readiness notification fails with `EAGAIN`/`EWOULDBLOCK`, the runtime must not treat it as an error and must wait for the next notification.
- Rationale: Spurious readiness notifications (`R5-C89`), "ready until EAGAIN" (`R5-C05`).
- Level: Mandatory.
- Verification: Test — configure the seam so the first `read`/`write`/`accept` after a readiness notification returns `EAGAIN`. Fail if the connection closes or the error callback fires.
- Related: REQ-RT-19.

**REQ-IO-04** A late event for a closed fd (handle) must not be delivered to a different connection newly opened with the same descriptor number.
- Rationale: epoll key and event-cache pitfalls (`R5-C13`, `R5-C14`, `R6-C92`), three defenses in prior art (`R6-C93`, `R6-C106`, `R6-C107`, `R6-C108`), and race report on Asio's approach (`R6-C94`, reporter's claim).
- Level: Mandatory (memory safety and misdelivery prevention).
- Verification: Test — using the seam, place an event for fd A in a wait batch; before processing it, close A and open B with the same fd number. Fail if B's callback fires for A's event. Zero ASan reports.
- Related: GAP-IO-04, §4.5.

**REQ-IO-05** On Linux, `close` must never be retried on the same fd after any error including `EINTR`; on other POSIX platforms, `close` error handling must be defined per platform and centralized in a single wrapper.
- Rationale: Linux releases the fd early in `close`, so retrying after `EINTR` can close another thread's newly allocated fd. Post-`EINTR` fd state varies by OS, and POSIX.1-2024 standardized the HP-UX behavior (`R5-C124`). macOS and FreeBSD behavior is unverified (`ASM-04`).
- Level: Mandatory (defense against a known defect).
- Verification: Inspection — only one platform wrapper calls `close`/`closesocket` directly in runtime code. Test — when the seam makes Linux `close` return `EINTR`, the wrapper invokes `close` exactly once.
- Related: GAP-IO-04, `ASM-04`.

**REQ-IO-06** On POSIX platforms, every socket created or accepted by the runtime must be non-blocking and close-on-exec before use.
- Rationale: On Linux, accepted sockets do not inherit `O_NONBLOCK` from the listening socket, whereas FreeBSD and macOS do (`R5-C21`, `R5-C125`). Without close-on-exec, fds leak to child processes (`R5-C109`).
- Level: Mandatory.
- Verification: Test — on POSIX targets (Linux, macOS, and FreeBSD where available), every accepted and connected socket must have `O_NONBLOCK` in `fcntl(F_GETFL)` and `FD_CLOEXEC` in `fcntl(F_GETFD)`. Windows inheritance prevention is tracked in `ASM-12`.
- Related: GAP-IO-03, GAP-IO-05.

**REQ-IO-07** On platforms whose creation syscalls accept flags, non-blocking and close-on-exec flags for sockets, eventfd, timerfd, etc. must be passed atomically at creation time.
- Rationale: Setting flags via `fcntl` after creation races with `fork`+`execve` on another thread (`R5-C109`). Mechanisms are in `R5-C110`. macOS lacks `accept4`, so this requirement does not apply to accepted sockets on macOS (`R5-C59`, `ASM-06`).
- Level: Recommended (man page recommendation).
- Verification: Inspection — Linux code paths pass `*_CLOEXEC` and `*_NONBLOCK` to `socket`, `accept4`, `eventfd`, and `timerfd_create`. The macOS exception is documented.
- Related: REQ-IO-06, `ASM-06`.

**REQ-IO-08** A listener must not close when `accept` returns transient errors (`EAGAIN`, `ECONNABORTED`, and network errors that the Linux man page directs callers to retry), and must continue waiting for subsequent connections.
- Rationale: `R5-C22`, `R5-C23`. On Windows, a peer disconnecting before accept produces `WSAECONNRESET` (`R5-C73`).
- Level: Mandatory (defense against remotely triggerable denial of service).
- Verification: Test — via the seam, have `accept` return `ECONNABORTED`, `EPROTO`, and `ENETDOWN` in sequence, followed by a normal connection. Pass if the listener remains alive and accepts the normal connection.
- Related: GAP-IO-03.

**REQ-IO-09** When the process fd limit (`EMFILE`) or system limit (`ENFILE`) is reached, the listener must not spin in a busy loop retrying `accept` without waiting.
- Rationale: Judgment. When a queued connection remains after `accept` fails, level-triggered readiness fires again immediately (`R5-C02`, `R5-C23`). Mitigation techniques were not verified from primary sources (R5 §4).
- Level: Recommended.
- Verification: Test — in a process with a lowered `RLIMIT_NOFILE`, while connections exceeding the limit are attempted, loop thread CPU usage must not exceed 100 ms per second (provisional), and accepting must resume within 1 second after fds are freed.
- Related: REQ-BUF-08.

**REQ-IO-10** The runtime must prevent `SIGPIPE` from being delivered to the process when writing to a peer-closed socket, without modifying process-global signal disposition.
- Rationale: Default `SIGPIPE` action terminates the process (`R5-C108`). Per-call `MSG_NOSIGNAL` (Linux, FreeBSD, `R5-C24`, `R5-C60`) and per-socket `SO_NOSIGPIPE` (macOS documented mechanism, `R5-C129`, `R5-C58`) exist. Global ignoring affects all threads (`R5-C24`).
- Level: Mandatory (defense against remotely triggerable process termination).
- Verification: Test — on each POSIX platform, after peer resets with RST, send 1,000 times. Process must stay alive, the connection error must be reported once with a disconnect-class value (via send return value or error notification, as defined by API design), and `sigaction(SIGPIPE)` before and after the test must be identical.
- Related: GAP-IO-05, `ASM-05`. Candidate threat for the security plan (2nd review V2-D-09).

**REQ-IO-11** When a multiplexing wait call or socket syscall fails with `EINTR`, the runtime must not treat it as an error and must retry (`close` follows REQ-IO-05).
- Rationale: `epoll_wait`, `poll`, etc. return `EINTR` regardless of `SA_RESTART`, and on Linux stop/continue signals alone can trigger `EINTR` (`R5-C112`, `R5-C16`).
- Level: Mandatory.
- Verification: Test — injecting `EINTR` into wait calls and `read`/`write`/`accept`/`connect` via the seam keeps connections intact. On Linux, sending `SIGSTOP`/`SIGCONT` 100 times to an idle process still allows echo to pass.
- Related: GAP-IO-05.

**REQ-IO-12** Asynchronous connect on POSIX platforms must determine success or failure via `SO_ERROR` after writable readiness.
- Rationale: `R5-C26`.
- Level: Mandatory.
- Verification: Test — connect to an open port, a closed port (`ECONNREFUSED`), and an unresponsive address (deadline expiry, REQ-TMR-06); each must report success, connection refused, and timeout exactly once respectively.
- Related: GAP-IO-03.

**REQ-IO-13** (When using `AcceptEx`/`ConnectEx` on Windows) Connections created this way must set `SO_UPDATE_ACCEPT_CONTEXT` / `SO_UPDATE_CONNECT_CONTEXT` before address queries, `shutdown`, or socket options are used.
- Rationale: `R5-C73`, `R5-C126`. `ConnectEx` also requires a pre-bound socket (`R5-C74`).
- Level: Mandatory (conditional: when §4.1 selects IOCP `AcceptEx`/`ConnectEx`).
- Verification: Test — on Windows, `getpeername` and `getsockname` on accepted/connected sockets return actual addresses, and `getsockopt` reflects `TCP_NODELAY` after setting it.
- Related: GAP-IO-03, §4.1.

**REQ-IO-14** (For a Windows completion-notification backend) Each operation's `OVERLAPPED` and buffer must be freed exactly once: after dequeuing the completion packet when a packet will arrive, or at the point it is determined that no packet will arrive.
- Rationale: No-packet cases: start call fails with an error other than `WSA_IO_PENDING` (`R5-C70`), immediate success on a handle with skip-completion-on-success enabled (`R5-C78`), or synchronous operation successfully cancelled (`R5-C77`). Packet-arrives cases: pending operation completes normally or is cancelled (`R5-C70`, `R5-C77`, `R5-C79`), or immediate success without skip mode (`R5-C78`, "when it would ordinarily do so"). The status block is not updated until the packet is dequeued (`R5-C68`).
- Level: Mandatory (conditional: when §4.1 selects the IOCP completion model; defense against a known use-after-free defect).
- Verification: Test — tests triggering each of the five cases (real sockets or seam) must show an `OVERLAPPED` free count (allocation counter) of 1 and zero reports from the Windows gate memory-error detector (debug heap checks). Tests cover all cases reachable under the runtime's active configuration (current design `ADR-001` does not enable skip mode); if a skip-mode configuration is added later, the same tests apply to it.
- Related: GAP-IO-04, REQ-RT-11, REQ-RT-12, §4.1, §4.8.

**REQ-IO-15** (When using `io_uring` on Linux) In environments where `io_uring` cannot be created (`EPERM`, `ENOSYS`, etc.), the runtime must provide the same functionality via `epoll`.
- Rationale: Unprivileged creation can be disabled via sysctl (`R5-C42`), Docker's default seccomp blocks `io_uring` syscalls (`R5-C43`, `R5-C44`), and Google judged it safe only for trusted components (`R5-C45`, as of 2023-06).
- Level: Mandatory (conditional: when §4.1 selects `io_uring`).
- Verification: Test — the full IO test suite passes under a seccomp profile blocking `io_uring_setup`.
- Related: §4.1.

**REQ-IO-16** Even after receiving notification that the peer closed its write direction (`EPOLLRDHUP`/`EPOLLHUP`, `EV_EOF`), the runtime must deliver all remaining data in the receive buffer to the user before signaling EOF.
- Rationale: Unread data can remain alongside an EOF notification (`R5-C10`, `R5-C53`).
- Level: Mandatory (data loss prevention).
- Verification: Test — peer sends 1 MiB and immediately calls `shutdown(SHUT_WR)`. All 1 MiB must arrive at the receive callback before the disconnect callback fires once.
- Related: GAP-IO-04.

**REQ-IO-17** A graceful close request must hand off all already-accepted outbound data on that connection to the kernel before closing the send direction.
- Rationale: Consumer delays close by at least 500 ms so "close delay is never shorter than the time needed for the last queued PDU write to go out" (`R4-C63`). Existing TCP close calls `cancel`, `shutdown`, `close`, cancelling pending writes (`R1-C107`). Linux sends RST if unread receive data remains (`R5-C120`).
- Level: Mandatory (defect consumers actively work around). New work.
- Verification: Test — call graceful close immediately after `send`ing 10 MiB. Peer must receive all 10 MiB followed by EOF. If the peer stops reading and stalls writes, the upper bound is enforced by the write deadline in REQ-TMR-06.
- Related: GAP-IO-09, REQ-BUF-05, §4.4.

**REQ-IO-18** The runtime must provide an immediate abort close (`abort()`, plus internal `abort(reason)`) that discards queued outbound data and tears down the connection immediately, emitting one error notification before the close notification.
- Error notification value (`ADR-003` §6, `ADR-043` §1): user-invoked `abort()` reports `operation_cancelled` for both plaintext and TLS; internal abort with a reason reports that reason. If the connection is already terminating or terminated for another reason, `abort` emits no additional notification. At most one error notification per connection.
- Rationale: Judgment. Waiting like graceful close (REQ-IO-17) for limit-violating or abusive connections holds resources longer. On Linux, zero linger terminates with RST (`R5-C121`).
- Level: Recommended.
- Verification: Test — queue 4 MiB on a connection whose peer is not reading, then call immediate abort. Within 100 ms (provisional), one `operation_cancelled` error notification followed by one close notification must arrive, and the peer must observe connection reset (Linux), for both plaintext and TLS. Test — internal abort with a reason (e.g., limit exceeded) reports that exact reason. Test — calling `abort()` on a connection already terminating from a deadline emits no extra error notification (1 error notification total per connection).
- Related: §5.1 (SEC), `ADR-003` §6, `ADR-043`, `PV-14` (10).

**REQ-IO-19** The runtime must provide half-close (closing only the send direction while continuing to receive).
- Rationale: TCP permits half-closed states (`R5-C118`, `R5-C117`).
- Level: Optional (no consumer usage evidence).
- Verification: Test — after half-close, data sent by the peer continues to arrive at the receive callback.
- Related: None.

**REQ-IO-20** Name resolution must be an asynchronous operation that blocks neither the event loop thread nor the thread calling a public method.
- Rationale: Existing code has 8 synchronous resolution sites (`R1-C117`, `R1-C154`). Prior art runs resolution on worker threads (`R5-C100`, `R5-C101`, `R5-C102`). Evidence that `getaddrinfo` is treated as blocking comes from implementations (`R5-C105`).
- Level: Mandatory (blocking the loop stalls every connection on that loop).
- Limitation (design `ADR-008`): an in-flight OS resolver call cannot be cancelled. The connect deadline (REQ-TMR-06) completes that connection's operation, but the resolver worker remains occupied until the OS resolver times out. If all workers are occupied, other resolutions in the same execution environment queue up and fail with "resource exhausted" once the queue is full (REQ-BUF-09). This can be triggered by remote inputs causing hostname lookups (2nd review V2-D-01). Threat registration and controls are defined by the security plan and core design (§5.1).
- Verification: Test — while the resolver seam stalls for 5 seconds, echo latency on another connection in the same loop stays within 100 ms (provisional). `stop` during resolution follows REQ-RT-09, 10, 11. Test — with all resolver workers occupied by the seam, a connection to an already-resolved IP address succeeds and echoes, while a hostname connection terminates once with a timeout error when the connect deadline expires.
- Related: GAP-IO-06, §4.7, REQ-BUF-09, REQ-TMR-06, `ADR-008`. Observing worker exhaustion: in-flight resolution count and max elapsed time instrumentation (`ADR-008` §5, `ADR-012` §2); no requirement currently mandates this metric directly (`REQ-OBS-05` covers limit and rejection counters only).

**REQ-IO-21** The runtime must support binding, connecting, sending, and receiving over IPv6 addresses.
- Rationale: Existing server bind, UDP socket creation, and UDP name resolution are hardcoded to IPv4 with no IPv6 code (`R1-C156`, `R1-C117`).
- Level: Recommended. New work.
- Verification: Test — echo passes over a TCP server and UDP socket bound to `::1`.
- Related: GAP-IO-02, §5.3 (API address type).

**REQ-IO-22** When name resolution returns multiple addresses, connect must try subsequent addresses sequentially if the first fails.
- Rationale: Existing code passes the resolver result range to `async_connect`/`connect` (`R1-C29`, `R1-C37`; whether sequential fallback occurs is Asio behavior and unverified).
- Level: Recommended.
- Verification: Test — when the resolver seam returns `[closed address, open address]`, connect succeeds on the second address.
- Related: GAP-IO-06, REQ-IO-23.

**REQ-IO-23** The runtime must provide RFC 8305 connection attempts (concurrent AAAA and A queries, inter-attempt delay).
- Rationale: `R5-C106`, `R5-C107` (SHOULD level and MUST NOT lower bound of 10 ms).
- Level: Optional (deferring does not block other requirements).
- Verification: Test — when the IPv6 address does not respond, the IPv4 attempt starts after 250 ms (RFC recommended default, `R5-C107`), and no inter-attempt gap is below 10 ms.
- Related: §4.7.

**REQ-IO-24** Except for calls in the "Blocking Allowlist" below when invoked from an external thread, no public method may block waiting for network responses, progress of another thread, or elapsed time.
- Blocking Allowlist (definitions in `ADR-003` §1, table in §2): from an external thread — component `stop()`, `wait_for_stop()`, `try_wait_for_stop()`, last release (destructor) of a component handle, runtime `stop()` and last release; from a user thread — execution environment destruction. An external thread neither drives any runtime loop nor is inside any runtime callback; a user thread is an external thread that is not a thread of any execution environment. On internal threads, even these calls must not block. Execution environment destruction on non-user threads is covered by REQ-RT-23. Last release of legacy-style components follows `ADR-003` §1 Decision (C).
- Not counted as blocking: runtime-internal lock critical sections that contain no waiting syscalls (multiplexing waits, blocking socket calls, name resolution), no user callback invocations, and no condition-variable waits.
- Rationale: Existing sync operation inventory (`R1-C154`), unbounded blocking `start()` (`R2-C17`), `running_in_this_thread()` branches to avoid same-thread calls (`R1-C103`), blocking waits used instead of timers (`R1-C114`). Judgment: calling a blocking method on a loop thread deadlocks when the awaited progress depends on the same loop.
- Level: Mandatory.
- Verification: Inspection — in runtime code, `future::get`/`wait`, `condition_variable::wait*`, `sleep_for`, blocking `getaddrinfo`, and blocking-mode socket calls appear only in the implementation paths of the Blocking Allowlist (stop/release/destruction paths and `wait_for_stop`/`try_wait_for_stop`) and resolver workers. Inspection — no runtime-internal lock critical section contains those waits or user callback invocations. Test — in single-threaded execution, call every public method from inside a callback with an unresponsive peer; every call (including allowlisted ones, since it is an internal thread) must return within 10 ms (provisional). Test — `wait_for_stop()` inside a callback returns immediately without blocking, and `try_wait_for_stop()` returns a context error without blocking.
- Related: GAP-IO-07, GAP-TMR-03, `ADR-003`, §5.3 (consumers wanting sync API, `R4-C67`).

**REQ-IO-25** The runtime must provide a path to configure `TCP_NODELAY` and `SO_KEEPALIVE` (plus platform-supported keepalive timing values) on connected sockets.
- Rationale: Config fields exist with no code applying them (`R1-C59`, `R1-C116`, `R2-C47`).
- Level: Recommended. New work.
- Verification: Test — after configuring options, `getsockopt` returns the configured values on all three platforms.
- Related: GAP-IO-08, REQ-IO-13.

**REQ-IO-26** The runtime must provide asynchronous UDP receive (including sender address) and send to a specified address.
- Rationale: Existing UDP path (`R1-C21`, `R1-C22`, `R1-C31`, `R1-C32`). Consumers use the UDP facade (`R4-C65`). Windows mechanism is `WSARecvFrom` (`R5-C75`).
- Level: Mandatory (functionality consumers actively use).
- Verification: Test — 10 clients each send 1,000 datagrams to a server, which echoes them back to the received sender address; all datagrams arrive at each client (loopback, zero loss expected).
- Related: GAP-IO-02, REQ-BUF-05.

**REQ-IO-27** The runtime must provide an entry point that adopts a caller-opened TCP socket handle together with an initial callback bundle (receive, error, close) and wraps it as a connection object.
- Details (`runtime-architecture.md` §5.2, `ADR-047` §1): the first read is issued only after initial callbacks are installed. A successful return transfers handle ownership. Any failure after a successful return (registration failure, connection limit exceeded) causes the runtime to close the handle and emit one error callback and one close notification. If the entry point returns an error, ownership remains with the caller and the runtime does not close the handle.
- Rationale: `pacs_bridge` passes sockets accepted by its own acceptor into sessions (`R4-C48`). The same consumer has an alternative BSD socket path (`R4-C60`).
- Level: Recommended (alternative path exists, so not Mandatory).
- Verification: Test — echo succeeds on a connection created from a handle obtained via `accept`, and closing the connection closes the handle. Test — bytes sent by the peer before adoption arrive at the first receive callback, with zero dispatches occurring without a callback installed (all three backends). Test — passing a handle that fails validation (e.g., a listening socket) returns an error and leaves the handle open (`fcntl(F_GETFD)` succeeds). Test — adopting at the connection limit returns success, then emits one error callback and one close notification and closes the handle.
- Related: GAP-IO-10, §5.3, REQ-BUF-08, `ADR-047`, `PV-14` (9).

**REQ-IO-28** The runtime must support a configuration with multiple listeners on the same port to distribute accepts across threads.
- Rationale: Linux `SO_REUSEPORT` (`R5-C25`, `R6-C78`). The same-named option on FreeBSD and macOS has different distribution semantics (`R5-C61`).
- Level: Optional.
- Verification: Test — on Linux with 4 listeners, 1,000 connections are distributed such that every listener receives at least one.
- Related: §4.2.

**REQ-IO-29** Runtime documentation must state that using a parent process's runtime objects in a child process created by `fork` is not supported.
- Rationale: epoll instances are shared across `fork` while kqueue is not inherited (`R5-C115`, `R5-C116`, `R5-C130`). A child of a multi-threaded process may only call async-signal-safe functions before `execve` (`R5-C113`). Prior art likewise does not support this (`R6-C100`, `R6-C110`).
- Level: Recommended.
- Verification: Inspection — the statement appears in public documentation.
- Related: GAP-IO-05.

### 2.3 TMR: Timers

**REQ-TMR-01** The runtime must provide cancellable one-shot timers that do not occupy a thread while waiting.
- Rationale: Existing uses (`R1-C112`, `R1-C16`). `thread_system` delayed execution holds a worker in `sleep_for` (`R3-C47`), token timeouts spawn a thread per token (`R3-C44`), and no shared timer exists (`R3-C45`). `IExecutor` delayed execution cannot be cancelled (`R3-C86`, `R3-C97`).
- Level: Mandatory.
- Verification: Test — in a 1-worker configuration, arming 10,000 timers expiring in 1 hour still allows echo to pass without increasing process thread count (test-support target thread-count query, `ADR-011` §7). A cancelled timer's handler is invoked once with a cancelled result.
- Related: GAP-TMR-01, §4.6.

**REQ-TMR-02** The result of cancelling a timer must accurately indicate whether its handler will be invoked as expired or as cancelled.
- Rationale: Cancelling after completion has no effect (`R6-C23`). Prior art filters stale notifications (`R6-C52`, `R6-C91`). Judgment: callers must not clean up state believing cancellation succeeded while a late expiry handler still accesses that state.
- Level: Mandatory.
- Verification: Test — with a fake clock (REQ-RT-18), race cancellation against the exact expiry timestamp 100,000 times. Fail if "cancelled" is returned and the expiry handler runs, or if "already expired" is returned and the expiry handler does not run exactly once.
- Related: GAP-TMR-01.

**REQ-TMR-03** The runtime must support resetting a timer's expiry time, and an expiry from the prior schedule must never be delivered as the new schedule.
- Rationale: QUIC core yields a new `next_timeout()` each step requiring rearming (`R1-C113`). Heartbeats reschedule periodically (`R1-C112`). Go increments a sequence number on deadline change to filter stale notifications (`R6-C52`).
- Level: Mandatory.
- Verification: Test — with a fake clock, push a timer's expiry forward just before it fires, repeated 100,000 times. Fail if the handler fires at the old timestamp.
- Related: GAP-TMR-04.

**REQ-TMR-04** Timers and deadlines must operate on a monotonic clock unaffected by system wall-clock adjustments.
- Rationale: Linux `CLOCK_MONOTONIC` cannot be set (`R5-C19`). Existing code uses `steady_timer` (`R1-C16`). Judgment: if wall-clock jumps cause deadlines to expire en masse or freeze, connection cleanup and security deadlines break.
- Level: Mandatory.
- Verification: Inspection — timer and deadline paths never call wall-clock APIs (`std::chrono::system_clock`, `gettimeofday`, `time`, `GetSystemTime` family) and read only the injected monotonic clock (`ADR-011` `clock_source`); checked automatically via a banned-call list (Test Plan `TST-BLD-07`), failing on any match. Test — advancing only the injected clock by 30 s fires a 30 s timer, while 29.999 s does not (confirming the clock seam is the sole time source). Analysis — verify platform monotonic clock OS mappings and whether sleep/suspend time is included (`PV-10`, `ASM-14`).
- No wall-clock seam is provided, as it would create a place for the runtime to read a clock it must not read.
- Related: REQ-RT-18, `ASM-14`, `ADR-011`.

**REQ-TMR-05** The cost of inserting and cancelling a timer must grow sub-linearly with the number of active timers.
- Rationale: Data structures in prior art (binary heap `R6-C22`, `R5-C94`; hierarchical wheel `R5-C95`, `R6-C43`; Linux wheel `R5-C97`). Concurrent connection scale is `ASM-11`.
- Level: Recommended (operational quality).
- Verification: Test (benchmark) — measure average insert/cancel time with 1,000 and 100,000 active timers. Fail if the ratio exceeds 10× (provisional; finalize on first measurement).
- Related: §4.6, `ASM-11`.

**REQ-TMR-06** The runtime must provide per-connection deadlines for connect establishment, read idle, write stall, overall idle, and close wait, terminating the connection with a defined error upon expiry.
- Rationale: Timeout fields are not applied (`R1-C59`, `R2-C21`), TCP connections lack timer deadlines (`R1-C115`), and idle cleanup has no caller (`R2-C91`). Close wait is the time waiting for peer EOF (plaintext) or `close_notify` (TLS) after closing the send direction in a graceful close, sharing a single deadline (`ADR-007` §8, `ADR-003` §6). Judgment: without this deadline, a peer that never sends a close signal holds closing connections indefinitely. Deadline values and defaults are owned by the security area (§5.1; close wait is `REQ-SEC-04` row 17).
- Level: Mandatory (defense against known resource-exhaustion attacks; values owned by SEC). New work.
- Verification: Test — expire each of the five deadlines using a fake clock; each must close the connection and invoke the error callback once with the defined error code. Selecting the named disable value (`REQ-SEC-12`, design `ADR-007` §8) must not close the connection. Passing 0 or a negative value must fail configuration construction with an error (never interpreted as disabled). Test — close wait: after graceful close, peer keeps the connection open without sending EOF (plaintext) or `close_notify` (TLS); when the deadline expires, the connection closes and reports a "close wait timeout" error once (design `ADR-007` §8; on TLS connections, the transform layer's "shutdown timeout" report). If peer EOF or `close_notify` arrives before expiry, this error must not be reported. Tested for both plaintext and TLS.
- Related: GAP-TMR-02, REQ-IO-17, §5.1, `ADR-007`, `REQ-SEC-04` row 17, `REQ-SEC-12`, `ADR-006` §7-1.

### 2.4 BUF: Buffers and Backpressure

**REQ-BUF-01** All outbound data on a connection (plaintext, TLS, upper-layer protocol frames) must pass through a single send queue for that connection before being written to the socket.
- Rationale: Five separate write paths exist (`R1-C153`), and serialization exists only for plaintext TCP (`R1-C152`). Judgment: multiple paths require enforcing REQ-BUF-02 and REQ-BUF-05 independently in each path, where missing even one breaks the guarantees.
- Level: Mandatory. Hard to reverse (buffer ownership).
- Verification: Inspection — in runtime and protocol layers, socket write syscalls (`send`, `write`, `WSASend`, send SQE submission) are called in only one place: the send-queue drain function.
- Related: GAP-BUF-01, §5.2 (TLS).

**REQ-BUF-02** Data accepted via `send` on a connection must be delivered to the peer in the order accepted, without interleaving bytes from different `send` calls.
- Rationale: Contract "Send operations are serialized internally" (`R1-C104`(2), `R2-C115`). Existing implementation appears inconsistent with this contract (`R1-C155`(a)), and `pacs_system` patches the provider because overlapping writes corrupt PDUs (`R4-C04`, `R4-C05`, `R4-C78`). Existing send paths have no write queue (`R4-C103`, `R1-C103`).
- Level: Mandatory (public API contract and actual consumer need). Counted as new work because existing code does not meet it.
- Verification: Test — 8 threads each `send` 10,000 length-prefixed frames tagged with thread ID and sequence number on one connection. Receiver must reconstruct every frame intact with strictly ascending per-thread sequence numbers, for both plaintext and TLS.
- Related: GAP-BUF-01, REQ-RT-05.

**REQ-BUF-03** The send queue must continue writing after short writes until all accepted bytes have been transmitted.
- Rationale: Existing code delegates to `asio::async_write` (`R1-C27`; Asio semantics unverified). Stream sockets may write fewer bytes than requested (`R5-C05`).
- Level: Mandatory.
- Verification: Test — configure the seam to cap every write at 1–7 bytes. A 1 MiB send must arrive intact at the peer.
- Related: GAP-BUF-06, REQ-RT-19.

**REQ-BUF-04** Modifying or freeing the caller's buffer immediately after `send` returns must not alter the transmitted data.
- Rationale: Completion-notification backends take ownership of submitted buffers until completion (`R5-C71`, `R5-C36`, `R5-C127`). Public signatures include `send(span<const byte>)` and `send(vector&&)` (`R2-C11`). Existing plaintext TCP owns buffers per call via `shared_ptr<vector>` (`R1-C151`).
- Level: Mandatory (public API contract).
- Verification: Test (real OS backends, all three platforms) — have the peer stop reading until the kernel send buffer fills; while an async write is pending, call `send` with a stack buffer and immediately overwrite it (or free a heap buffer), then resume peer reading. Peer must receive the original contents. Memory-error checks use ASan on Linux/macOS and the Windows gate detector on Windows. Simulation backend tests cannot substitute (they do not exercise OS async write submission paths).
- Related: GAP-BUF-06, §4.8.

**REQ-BUF-05** The runtime must support a per-connection (including UDP socket) upper bound on pending send bytes, and any `send` that would exceed the bound must not be enqueued.
- Rationale: Existing mechanism is defined only without enforcement on the normal send path and defaults to unlimited (`R1-C161`, `R2-C88`). Consumers do not use it (`R4-C107`). Contract allows "Returns error if send buffer is full" (`R2-C115`). Unbounded buffering leads to memory exhaustion (`R6-C98`).
- Level: Mandatory (defense against memory exhaustion by slow readers). New work (not compatibility with existing behavior). Defaults and overflow policy are in §4.9 and §5.1.
- Verification: Test — set a 1 MiB limit (test value), stop the peer from reading, and `send` in 64 KiB chunks. Fail if pending send bytes instrumentation ever exceeds 1 MiB. A `send` that would exceed the limit must return the defined error.
- Related: GAP-BUF-02, §4.9, §5.1.

**REQ-BUF-06** The runtime must provide a signal notifying the caller once when pending send bytes cross above a high watermark and once when they drop below a low watermark.
- Rationale: Netty `WriteBufferWaterMark` and libuv `write_queue_size` (`R6-C99`). Existing watermark mechanism has no registered callbacks and thus no external effect (`R1-C161`).
- Level: Recommended. New work.
- Verification: Test — with high watermark 256 KiB and low watermark 64 KiB (test values), pause and resume peer reading. Exactly one "high" signal followed by one "low" signal must fire.
- Related: GAP-BUF-02.

**REQ-BUF-07** Per-connection received data buffered by the runtime and not yet delivered to user callbacks must not exceed a byte-based upper bound.
- Rationale: Existing server session limit is message-count-based (`1000 * 2`) with no byte cap (`R2-C18`). Judgment: a count limit allows unbounded memory growth with large chunks.
- Level: Mandatory (memory exhaustion defense). New work (byte-based). Action on reaching the limit is in §4.9; values in §5.1.
- Verification: Test — while the receive callback sleeps 1 second per call, the peer sends at maximum rate. Fail if per-connection pending receive bytes instrumentation ever exceeds the cap (test value 1 MiB).
- Related: GAP-BUF-03, §4.9.

**REQ-BUF-08** The runtime must support a per-listener upper bound on concurrent connections, and once reached must not deliver new connections to the user.
- Rationale: TCP `messaging_server` and HTTP/1.1 server have no cap, and the limiter implementation is unused in the runtime (`R2-C89`). Session manager thresholds are used for statistics only (`R2-C49`).
- Level: Mandatory (defense against connection flood attacks). New work (TCP). Behavior on reaching the cap is fixed by `REQ-SEC-04` row 1 as "accept and immediately close without delivering to user" (`ADR-006` §4). Values in §5.1.
- Verification: Test — with a cap of 100 (test value), attempt 200 connections. Connect callbacks must not exceed 100, and all excess connections must be observed as closed by the peer.
- Related: GAP-BUF-04, REQ-IO-09, §4.9.

**REQ-BUF-09** The number of unexecuted jobs submitted by the runtime to the `thread_system` pool must remain within a runtime-tracked upper bound, and runtime backpressure/limits must not rely on pool queue limits or queue-full policies.
- Rationale: Default pool queue is unbounded (`R3-C101`), restart reverts an injected queue to default (`R3-C102`), `block` policy has no success path (`R3-C30`), `drop_newest` returns success when dropping (`R3-C31`), and `stop` does not drain queued jobs (`R3-C16`), all from static reading (`ASM-02`).
- Level: Mandatory.
- Scope of bound: the only jobs the runtime itself submits to the pool are name resolutions (`ADR-006` §6, `ADR-009` §1). Concurrent resolution jobs in the pool never exceed the resolver worker count; excess requests wait in a runtime-owned queue (provisional cap 1024; finalize by measuring concurrent consumer connection starts), and when full, resolution completes immediately with "resource exhausted" (`ADR-006` §6).
- Outside the bound: jobs submitted by users via the offloading executor enter the same pool but are not counted by the runtime; their count and limits are the user's responsibility, and the runtime does not use them for its own backpressure decisions.
- Verification: Analysis — code review confirms the runtime does not use pool `queue_full` errors or pressure levels for backpressure. Test (real execution environment: `thread_system` pool, unbounded default queue) — with no user-offloaded jobs, while the resolver seam delays responses by 5 seconds, submit 2,000 resolution requests (test value). Fail if runtime-instrumented queued+running resolution jobs in the pool ever exceed the resolver worker count. Requests exceeding the wait-queue cap must each complete once with "resource exhausted".
- Related: GAP-BUF-05, REQ-RT-16, §4.11, `ADR-006`, `ADR-009`.

**REQ-BUF-10** The runtime must provide a per-connection mechanism to pause and resume receiving, and must not invoke the connection's receive callback while paused.
- Rationale: `ADR-006` §3 (backpressure for consumers processing received data asynchronously outside the callback). Judgment: if a callback hands data to another thread and returns immediately, REQ-BUF-07's receive buffer cap alone cannot prevent consumer-side backlog; pausing reads lets TCP flow control throttle the peer. No research claim directly cites a consumer or prior art for this feature.
- Level: Recommended. New work.
- Verification: Test — while the peer sends continuously, pause receiving and wait 2 seconds (test value). Receive callback invocations after pause returns must be 0. After resume, all bytes sent before and after pause must arrive in order with no gaps (sequence-number check per REQ-RT-03). Same when pause is called from inside a callback.
- Related: REQ-BUF-07, REQ-RT-03, `ADR-006`.

### 2.5 Count by Level

| Area | Mandatory | Recommended | Optional | Total |
|------|----------:|------------:|---------:|------:|
| RT | 23 | 4 | 0 | 27 |
| IO | 18 | 8 | 3 | 29 |
| TMR | 5 | 1 | 0 | 6 |
| BUF | 8 | 2 | 0 | 10 |
| Total | 54 | 15 | 3 | 72 |

Among Mandatory requirements, REQ-IO-13, 14, and 15 are conditional (depending on §4.1 choices). REQ-RT-27 is also conditional (withdrawn if `PV-14` does not pass).

## 3. Assumptions

| ID | Assumption | Impact if False | Verification Action |
|----|------------|-----------------|---------------------|
| ASM-01 | The `thread_system` research baseline `b06b66df` sits on a fix branch not yet merged to `develop` (Scope §2). Behaviors the plan relies on (`thread_pool` `start`/`stop`/restart, `thread_base`, worker exception handling, default queue) remain the same after merge. | Rationale for REQ-RT-15, 16, REQ-BUF-09 and §4.11 choices change. | WBS candidate: before implementation starts, re-read `R3-C14`, `C16`, `C17`, `C18`, `C21`, `C57`, `C101`, `C102` against `main`/`develop` of `thread_system` and record any changes as research claims. |
| ASM-02 | R3 behavioral claims based solely on static reading (`R3-C16` queued jobs on stop, `C21` non-`std::exception` terminates, `C22`, `C30`, `C102`) behave the same at runtime. | If false, requirements may be overly conservative (harmless) or other defects may hide. Impact is small because requirements avoid relying on them. | WBS candidate: run five small tests on `thread_system` (throwing non-`std` exception, queued job count after `stop(false)`, queue type and `future_job` result after restart). |
| ASM-03 | If the design uses macOS kqueue in level-triggered fashion, registering without `EV_CLEAR` reports current state (`R5-C51` marked this as interpretation only). | Using kqueue as level-triggered in §4.1 could lose notifications (violating REQ-IO-02). | WBS candidate: experiment on macOS to verify whether a partially read socket is reported again on the next `kevent`, and record as a research claim. Alternatively, if design selects `EV_CLEAR` + drain-to-`EAGAIN`, this assumption is unneeded. |
| ASM-04 | Whether `close` returning `EINTR` closes the fd on macOS and FreeBSD is unverified (R5 §4). The plan defines this per platform in a wrapper. | Choosing wrongly causes either fd leaks (not retrying) or closing another thread's fd (retrying). | WBS candidate: read the `close` `EINTR` path in xnu and FreeBSD kernel sources and record as a research claim. |
| ASM-05 | `SO_NOSIGPIPE` is available on all supported macOS versions (checked only in xnu `main` source and man sources, `R5-C58`, `R5-C129`). | REQ-IO-10 cannot be met on macOS without global signal handling. | WBS candidate: verify `SO_NOSIGPIPE` in the minimum supported macOS SDK headers (once BLD fixes minimum versions). |
| ASM-06 | macOS does not have `accept4` (based on xnu `main` syscall table; shipped libc unverified, `R5-C59`). | If it exists, REQ-IO-07 can also cover macOS accepted sockets (pure upside). | WBS candidate: check minimum supported macOS SDK for `accept4` declaration. |
| ASM-07 | Minimum Windows version is **confirmed by the user as Windows 10/11 or later (D8, 2026-12-07)**. This satisfies the technical API floor of async `GetAddrInfoExW` (Windows 8+, `R5-C88`) and raises the existing build's `_WIN32_WINNT=0x0601` (Windows 7, `R1-C148`). | Environments below Windows 10 are excluded from support. | Confirmed (D8). Apply CMake `_WIN32_WINNT=0x0A00` and verify CI Windows 10/11 runners. |
| ASM-08 | Supported Linux kernels all provide `accept4` (2.6.28), `*_CLOEXEC` on `eventfd`/`timerfd` (2.6.27), and `EPOLLRDHUP` (2.6.17) (`R5-C10`, `R5-C18`, `R5-C20`). | Supporting older kernels makes atomic flags in REQ-IO-07 impossible. | WBS candidate: record minimum kernel version in BLD's minimum platform table. |
| ASM-09 | Consumers do not rely on the current behavior where callbacks of different sessions execute serially (`R1-C92`). The contract permits concurrency (`R1-C104`(4)) and consumers lock shared state themselves (`R4-C64`). | Enabling parallel execution via REQ-RT-04 will expose hidden races in consumers. | WBS candidate: audit R4 consumer callbacks for unlocked shared state; run consumer integration tests with 4 workers under TSan. |
| ASM-10 | Consumers do not require per-`send` completion notifications such as "handed to kernel". Existing TCP client `send` results mean acceptance only (`R2-C18`, verified for the TCP client path only). Waiting for the final write is met by graceful close (REQ-IO-17). | If per-send completion is required, §4.8 buffer ownership and API change. | WBS candidate: search R4 consumers for code waiting on send completion (sleeps, polling); align with the API area document. |
| ASM-11 | Design scale is 10,000 concurrent connections per process and ~3 active timers per connection. Provisional, not evidence-based (whether `common_system` default `max_connections=10000` is actually read is unverified, `R3-C94`). | Test scale for REQ-IO-01 and REQ-TMR-05 and data structure choice in §4.6 change. | WBS candidate: measure real connection counts of existing `network_system` and consumers (baseline measurement in Scope §7) and confirm targets with the user. |
| ASM-12 | Runtime-created sockets on Windows can be prevented from being inherited by child processes. Not yet researched. | No Windows equivalent for REQ-IO-06, risking handle leaks to children. | WBS candidate: research Windows socket inheritance prevention mechanisms and record as a research claim. |
| ASM-13 | The two conflicts in `R1-C155` (deadlock of `stop` inside callback; ordering of overlapping `send`s) have not been reproduced at runtime. The plan assumes existing code violates these contracts and treats them as new requirements. | If existing code actually satisfies them, REQ-RT-08 and REQ-BUF-02 reclassify from "new work" to "compatibility preservation" (requirements themselves unchanged). | WBS candidate: run existing `network_system` to reproduce both cases: (1) does `stop` inside a callback deadlock, (2) do concurrent `send`s from multiple threads interleave bytes. Both must be runtime experiments and cannot be substituted by consumer corpus inspection or code reading (2nd review V2-E-17). Reproductions become regression test candidates (Scope §5.4). |
| ASM-14 | Deadlines and timers use a monotonic clock that excludes system suspend time, matching Linux `CLOCK_MONOTONIC` (`R5-C19`) and Windows `GetQueuedCompletionStatusEx` (Windows 8+, `R5-C66`). | If a use case needs suspend time counted (e.g., immediate reconnect after wake), clock types must be selected per platform. | WBS candidate: confirm with the user during §4.6 decision and record macOS's corresponding clock as a research claim. |
| ASM-15 | On macOS kqueue, `EVFILT_USER` can wake the loop from another thread. | Must fall back to a pipe, whose post-creation close-on-exec leaves the `R5-C109` race. | `PV-08`: verify in minimum supported macOS SDK headers and man sources and record as a research claim. |
| ASM-16 | On Windows, a socket accepted via `AcceptEx` can be associated with an IOCP belonging to a different loop than the one that created the accept socket. | Target loop must be chosen when pre-creating the accept socket, changing round-robin assignment. | `PV-07`. |
| ASM-17 | `thread_system` `thread_context` has a constructor taking logger and monitor explicitly. **Status: confirmed true in source, awaiting research claim.** In baseline commit `b06b66df`, `include/kcenon/thread/interfaces/thread_context.h` lines 51–60 define `explicit thread_context(std::shared_ptr<ILogger> logger, std::shared_ptr<IMonitor> monitoring = nullptr)`. Re-verified by this document owner via `git show b06b66df:<path>` following 2nd review V2-E-04. `R3-C61` documented only the default constructor on lines 45–48. Kept as an assumption until supplemented in R3 and 1st-verified per conventions, though the explicit constructor definitely exists. What remains is default `thread_context()` call sites: default arguments in three `thread_pool` constructors (`thread_pool.h` lines 199, 212, 240), `thread_worker` constructor default argument (`thread_worker.h` line 81), and `thread_pool_builder` resetting `context_ = thread_context();` (`src/impl/thread_pool/thread_pool_builder.cpp` line 190). The pool passes its `context_` when constructing workers (`src/impl/thread_pool/thread_pool.cpp` lines 450, 509, 747). | Because the explicit constructor exists, "cannot avoid the global registry" does not occur. Remaining impact: if the execution environment hits those default-argument or builder paths, global registry lookup occurs and violates `REQ-TST-07` (no global state). Fallback path is owned by `ADR-009` (reconciling V2-E-04's note on alternative (c) vs line 308 is `ADR-009`'s responsibility). | (1) Add a supplementary R3 claim for the explicit `thread_context` constructor, complete 1st verification, and close this assumption (research supplement task). (2) Add to `PV-09` checklist: execution environment passes explicit `thread_context` when creating `thread_pool` and `thread_worker`, avoids the default-arg and builder line 190 paths, and does not hit `thread_base`'s global `thread_logger` usage (V2-A-04). |
| ASM-18 | Runtime core indirection layers (`sys_api`, `io_backend`, `clock_source`) are acceptable under production load. | Seams would have to become compile-time selections (`ADR-011`, high reversal cost). | `PV-06` benchmarks. Because there is no fixed performance target, present benchmark results alongside the baseline (existing `network_system`) to the user. |
| ASM-19 | In a `thread_system` `thread_base`-derived worker, once `do_work()` runs the loop function once and `should_continue_work()` becomes false, the worker parks on a condition wait until stop is requested (no busy wait), and another thread's `stop()` wakes and joins it. Evidence is static reading of `R3-C56`, `R3-C57` only, unverified at runtime. | Switch the default loop thread provider to `std::thread` and request upstream changes U1, U2. | `PV-09`. |

| ASM-100 | Under the TLS 1.2 cipher suites allowed by the design (ECDHE+AEAD, `ADR-022`), per-record expansion does not exceed 256 bytes. Research evidence `R7-C108` for record expansion is from TLS 1.3; the TLS 1.2 value is not in research. | (1) If the pre-verification default `E12` (provisional 2048) is smaller than actual expansion, reservation is insufficient; overflow goes to `K` so `B > C` does not happen, but valid TLS 1.2 connections could be closed with "control output limit exceeded". (2) Receive buffer lower bound (`ADR-005` §4) could be smaller than a TLS 1.2 record. | `PV-13` (with `PV-22`): record the TLS 1.2 spec record size upper bound as a research claim and measure actual max record expansion for each allowed suite. |
| ASM-101 | Starting `thread_system` `thread_pool` and `thread_base`-derived workers only spawns threads and does not block the caller waiting for the new threads to become ready. No research evidence. 2nd review (V2-A evidence cross-check table) statically confirmed no wait calls in `thread_base::start()` and `thread_pool::start()` (not yet measured). | Lazy pool creation and reaper thread creation on a loop thread would become blocking waits on another thread's progress (REQ-IO-24), forcing pool and reaper creation at execution environment construction (user thread) and raising legacy component thread count from 1 to 3. | `PV-09` check (6). |

`ASM-15`–`ASM-19`, `ASM-100`, and `ASM-101` were registered directly from `runtime-architecture.md` §12.2 proposals.

## 4. Decisions Handed Off to Design

Each decision is addressed as an ADR in `plan/architecture/adr/`. "Constraining requirements" lists the requirements the decision must satisfy. For major components to be built in-house, alternatives (existing libraries, exclusion, deferral) are included.

### 4.1 Multiplexing Backend Composition (Hard to Reverse)

- Options: Linux — epoll (level or edge), `io_uring`, or both. macOS — kqueue (`EV_CLEAR` or not). Windows — IOCP completion model (`AcceptEx`/`ConnectEx`/`WSARecv`), readiness model built on AFD polling (wepoll, mio approach, `R5-C83`, `R5-C84`, `R5-C86`), or `WSAPoll` (`R5-C82`).
- Trade-offs: Readiness and completion models differ in when buffers are handed over (`R5-C92`). Choosing the completion model on Windows diverges buffer ownership from other platforms. AFD is an undocumented interface (no claim in R5 verified from official docs).
- Alternatives: (a) Use libuv as the backend — MIT license (`R6-C34`), single-thread-bound loop with network I/O on the loop thread (`R6-C26`, `R6-C28`), adds a supply-chain dependency (SEC). (b) libevent (BSD, `R6-C69`). (c) Keep Windows at "build-only" and defer its backend (conflicts with Scope D4 recommendation). (d) Defer `io_uring` (Asio also keeps it opt-in, `R6-C18`).
- Constraining requirements: REQ-IO-01, 02, 03, 13, 14, 15, REQ-RT-12, REQ-BUF-04.
- Pre-confirmation verification: per-platform echo prototype and REQ-IO-02, 04, 14 tests.

### 4.2 Threading Model (Hard to Reverse)

- Options: (A) One loop per thread, connections pinned to one loop, accepts distributed from one point (`R6-C77`, `R6-C53`, `R6-C58`). (B) Loop receives readiness notifications only; read/write and callbacks run on a pool (.NET `R6-C54`, `R6-C112`; brpc `R6-C62`). (C) Multiple threads wait on one shared completion queue (Asio multi-`run()` `R6-C05`; IOCP `R5-C63`). (D) Current model: one loop per component occupying a pool job (`R1-C92`).
- Sub-choice: invoke user callbacks directly on the loop thread vs dispatch to a pool (`R6-C54`).
- Constraining requirements: REQ-RT-02, 03, 04, 06, 17, 20, 21, REQ-IO-28. Option (D) violates REQ-RT-20.
- Pre-confirmation verification: prototype at least two candidates and run REQ-RT-02, 04, 20, 21 tests plus latency benchmarks.

### 4.3 Per-Connection Serialization Mechanism (Hard to Reverse)

- Options: pin each connection to a single loop thread (§4.2 A); per-connection serial execution queue (Asio strand, `R6-C19`, `R6-C20`); atomic flag on connection state starting at most one execution per event (brpc, `R6-C62`).
- Constraining requirements: REQ-RT-02, 03, 05, 06, REQ-BUF-01, 02.

### 4.4 `stop` Semantics (Public Contract, Hard to Reverse)

- Trade-offs: Server contract states both "safe from callbacks" and "blocks until shutdown" (`R1-C104`(3)), yet a callback cannot wait for its own completion.
- Options: (a) Inside a callback, `stop` only initiates shutdown and returns, with completion signaled separately after the callback returns. (b) Return an error inside a callback (`thread_base` approach, `R3-C58`; breaks contract). (c) Block inside a callback while excluding the current callback from the wait set.
- Relationship between graceful close (REQ-IO-17) and `stop`: whether `stop` drains or drops queued sends.
- Constraining requirements: REQ-RT-08, 09, 10, 13, REQ-IO-17. Decided jointly with the API area document.

### 4.5 Defense Against Late Events on Closed fds

- Options (`R6-C93`): filter by generation counter (libev, Go, brpc); defer freeing per-fd state until the loop can no longer see its events (Go type-stable, tokio); tolerate spurious events and retry (.NET); invalidate queued events and deregister immediately before processing (libuv, `R6-C32`).
- Constraining requirements: REQ-IO-04, REQ-RT-12.

### 4.6 Timer Data Structure and Clock

- Options: binary heap (Asio `R6-C22`, libuv `R6-C33`), 4-heap (libev `R6-C70`), hierarchical hashed wheel (tokio `R6-C43`, Netty `R5-C96`), sorted tree (muduo `std::set` `R6-C58`). Computing loop wait timeout from the earliest expiry vs using OS timers (`timerfd` `R5-C19`, `EVFILT_TIMER` `R5-C56`). On Windows, Asio uses a dedicated timer thread (`R5-C128`).
- Alternatives: use libuv timers (coupled with §4.1 libuv adoption). Adding timers to `thread_system` is out of scope (Scope §7: no downstream/sibling repository modifications).
- Constraining requirements: REQ-TMR-01–05, REQ-RT-18. Low reversal cost (internal implementation).

### 4.7 Name Resolution Strategy

- Options: `getaddrinfo` on worker threads (libuv `R5-C100`, Asio `R5-C102`; cannot cancel, only discard results); glibc `getaddrinfo_a` (GNU-only, `R5-C103`); Windows async `GetAddrInfoExW` (Windows 8+, cancellable, IOCP notification undocumented, `R5-C88`); c-ares (async stub resolver, `R5-C104`; adds a dependency).
- Alternative: runtime accepts addresses only and delegates resolution to callers (excluded; breaks existing hostname-based APIs in the API area).
- Constraining requirements: REQ-IO-20, 22, 23, REQ-RT-11, REQ-BUF-09 (job count cap if resolver workers use the pool), `ASM-07`.

### 4.8 Buffer Ownership and Send/Receive API Shape (Hard to Reverse)

- Send: copy on `send`, move `vector&&`, or reference-counted buffer chain. Zero-copy (`MSG_ZEROCOPY` `R5-C30`–`C32`, `IORING_OP_SEND_ZC` `R5-C40`, `R5-C127`) requires separate buffer-return notifications and changes the API; deferring is an option.
- Receive: borrowed view valid only during the callback vs ownership transfer. Completion models require pre-posted receive buffers, increasing memory footprint at high connection counts (`R6-C80`).
- Constraining requirements: REQ-BUF-01, 03, 04, 05, 07, REQ-RT-12, REQ-IO-14, `ASM-10`.

### 4.9 Policy When Limits Are Reached

- Pending send limit (REQ-BUF-05): reject with error, block caller, or drop oldest. Contract mentions both "May block if send queue is full" and "Returns error if send buffer is full" (`R2-C115`). Blocking conflicts with REQ-IO-24 (`send` inside a callback can deadlock). UDP has the separate option of dropping datagrams.
- Pending receive limit (REQ-BUF-07): pause reads on that connection (relying on TCP flow control) vs close the connection (existing behavior, `R2-C18`).
- Connection count limit (REQ-BUF-08): suspend accepting (leave in backlog) vs accept and close immediately. Decided as "accept and close immediately" in the 2026-12-06 revision (`REQ-SEC-04` row 1, `ADR-006` §4).
- Default values are defined by the security area (§5.1).

### 4.10 Handling User Callback Exceptions

- Options: close that connection with an error, log and continue, forward to a user-configured handler, or terminate the process.
- Constraining requirements: REQ-RT-15, REQ-RT-21.

### 4.11 Scope of `thread_system` Usage

- Options: (a) Build loop threads on `thread_base` (wakeup via own fd, `R3-C57`), and use the pool only for name resolution and user job offloading. (b) Submit loops as long-lived pool jobs (existing approach, `R1-C91`). (c) Do not use `thread_system` on the I/O path; use an externally supplied pool only for user jobs.
- Scope defines the mission as "on top of `thread_system`". Regardless of choice, REQ-RT-17 (pool-less execution) must be satisfied.
- Design outcome (2nd review judgment J2): `thread_system` provides two things — the thread creation/join wrapper (`thread_base`) and the blocking-work pool (name resolution, offloading). The event loop, connection serialization, timers, backpressure, cancellation, stop, reaper mechanism, and cross-thread work channel are built directly in this module. Most RT, IO, TMR, and BUF requirements are fulfilled by this module itself; requirements depending on `thread_system` behavior are only REQ-RT-15, 16, REQ-BUF-09 and those tied to `ASM-01`, `02`, `17`, `19`, `101`.
- Constraining requirements: REQ-RT-15, 16, 17, 20, REQ-BUF-09, `ASM-01`, `ASM-02`.

### 4.12 Shape of Asynchronous Result Delivery

- Options: callbacks (existing), `std::future` (`thread_system` focus, `R3-C51`), C++20 coroutines (no existing usage `R1-C126`; `thread_system` has forward declarations only `R3-C53`), or sender/receiver. `std::execution` is not marked complete in libc++ or GCC 16/17 docs (`R6-C85`), cppreference lists "No" across all four implementations (`R6-C84`, `[secondary]`), and the reference implementation is experimental (`R6-C86`).
- Alternative: provide callbacks only and defer other shapes.
- The internal runtime completion model (§4.2) and public delivery shape can be decided independently; the API area document decides the public shape.

## 5. Handoffs to Other Area Documents and Open Questions

### 5.1 `tls-protocol-security.md` (SEC)

- Limit defaults and policies: pending send bytes (REQ-BUF-05), pending receive bytes (REQ-BUF-07), per-listener connection count (REQ-BUF-08), high/low watermarks (REQ-BUF-06), and §4.9 policy selection.
- Deadline values: connect establishment, read idle, write stall, overall idle, close wait (`REQ-SEC-04` row 17), and handshake (REQ-TMR-06). Existing values were not applied (`R2-C21`, `R2-C91`).
- When to use immediate abort (REQ-IO-18) for abusive connections.
- Operational guidance for hitting the fd limit (REQ-IO-09, `R5-C111`).
- Supply-chain tracking if external libraries (libuv, c-ares) are chosen in §4.1, §4.6, or §4.7.
- Name-resolution worker exhaustion (REQ-IO-20 limitation, REQ-BUF-09): connect deadline releases only the caller while the worker remains blocked until OS resolver timeout. Threat registration, controls, and acceptance (2nd review V2-D-01, judgment J9).
- Registering `SIGPIPE` (REQ-IO-10), fd leaks (REQ-IO-06, 07), and `fork` (REQ-IO-29) as threats and linking these requirements as controls (2nd review V2-D-09). This document has no requirement for post-`fork` usage detection; any new mechanism awaits main-session judgment.

### 5.2 `tls-protocol-security.md` (TLS, PRT)

- The TLS stream layers on top of the runtime's byte send/receive, and encrypted output also flows through the connection's single send queue (REQ-BUF-01). Existing TLS sockets lacked serialization (`R1-C152`).
- DTLS retransmission timers (`R1-C157`) and QUIC timers (`R1-C113`) use REQ-TMR-01 and 03.
- Handshake deadlines use the REQ-TMR-06 mechanism. Existing blocking handshake waits (`R1-C114`) are removed by REQ-IO-24.
- Protocol-layer message/frame limits are separate from REQ-BUF-07 (runtime receive buffering).

### 5.3 `api-migration.md` (API, MIG)

- Removing Asio types from public headers: session constructor socket, UDP callback endpoint, `get_io_context()` (`R1-C82`, `R1-C85`, `R1-C87`). Replacement address types must support IPv6 (REQ-IO-21).
- `stop` semantics (§4.4), thread safety of callback setters (REQ-RT-07) vs existing `callback_adapter` documentation conflict.
- Error code for send limit exceeded: `common_system`'s `-600` range lacks constants for TLS, parsing, and limit exceeded (`R3-C84`).
- Adopting already-open sockets (REQ-IO-27) and `pacs_bridge` migration.
- Consumers expecting blocking APIs (`R4-C67`) and previously unbounded-blocking `start()` (`R2-C17`): since REQ-IO-24 forbids blocking in the library, whether a compatibility adapter is needed.
- External pool injection: existing `network_system::initialize` accepts a pool (`R1-C93`), and consumers implement `thread_pool_interface` (`R1-C95`, R4). Align with §4.11.
- Documenting `fork` non-support (REQ-IO-29).
- §4.12 (result delivery shape).
- Migration guidance: once REQ-RT-10 and REQ-IO-17 hold, whether consumers can remove their workarounds (dedicated closer thread, 500 ms close delay, 50 ms wait after `stop()`, `R4-C63`, `R4-C106`).

### 5.4 `testability-build.md` (TST, BLD, OBS)

- Test seams: pool-less single-threaded execution (REQ-RT-17), clock injection (REQ-RT-18), syscall seam (REQ-RT-19). Most verification methods in this document depend on these three.
- Sanitizers: TSan (REQ-RT-02, 05, 13), ASan (REQ-RT-10, 12, REQ-IO-04, 14), LSan (REQ-RT-11, 14). Feasibility of Windows ASan.
- Windows testing: existing CI only builds on Windows (`R2-C67`). REQ-IO-13 and 14 cannot be verified without Windows test execution (Scope D4).
- Minimum platform versions: `ASM-05`–`ASM-08`.
- If `io_uring` is selected, a CI job running under a seccomp profile blocking `io_uring` (REQ-IO-15).
- Instrumentation: per-connection pending send/receive bytes, pending operation count, and pool queued job count (used to verify REQ-RT-09, REQ-BUF-05, 07, 09).
- Logging: `event_bus::publish` invokes subscribers synchronously on the calling thread (`R3-C91`); publishing from the loop thread stalls the loop (interacts with REQ-RT-21).

### 5.5 Open Questions

1. Does any consumer require per-`send` completion notification (`ASM-10`)? If so, §4.8 changes.
2. When UDP send blocks, should datagrams be dropped or queued (§4.9)? Consumer UDP usage (`R4-C65`) does not reveal expectations.
3. Should the default configuration be single loop thread or multi-threaded (REQ-RT-04, `ASM-09`)? Design sets the default loop count to 1 (`ADR-002`); this is an evidence-free provisional value to be finalized via `PV-06` benchmarks (consumer integration test comparing N=1 vs N=4 is in `PV-02`). Concurrent execution under REQ-RT-04 does not occur in the default configuration, which does not conflict because the requirement is to "provide a configuration".
4. Should the runtime provide automatic reconnection? The one verified consumer (`messaging_system`) implements it itself (`R4-C66`). Not included as a requirement here.
5. Design scale (`ASM-11`) and minimum Windows version (`ASM-07`) require user confirmation.

## Revision History

| Date | Target | Before | After | Reason |
|------|--------|--------|-------|--------|
| 2026-12-06 | REQ-IO-24 | "Public methods other than `stop` do not block"; allowed inspection locations were "stop path and resolver workers". | Aligned Blocking Allowlist with `ADR-003` §2 table (external-thread component `stop`, `wait_for_stop`, last handle release, runtime stop/release, execution environment destruction). Defined non-blocking critical sections as those with no waiting syscalls, user callbacks, or condition-variable waits. Added `wait_for_stop` path to allowed locations, plus critical-section inspection and internal-thread `wait_for_stop` test. | `runtime-architecture.md` §14.1 item 1 |
| 2026-12-06 | REQ-RT-09 | "`stop` called outside a callback" | "`stop` called from an external thread" (`ADR-003` §1 definition) | §14.1 item 2 |
| 2026-12-06 | REQ-RT-10 | Statement unchanged | Added `ADR-003` to Related. Noted wording (e.g., "after return" vs "after shutdown completes") may update once API compatibility design decides whether stop emits close notifications. | §14.1 item 3 |
| 2026-12-06 | REQ-IO-14 | Verification: "both skip-mode enabled and disabled configs" | Verification: "the runtime's active configuration"; same test applies if a skip-mode config is added later. | §14.1 item 5 |
| 2026-12-06 | REQ-BUF-09 | Verification formula: pool queued jobs <= "connections × constant" | Runtime-submitted resolution jobs <= resolver worker count; excess queued in bounded wait list; "resource exhausted" when full (`ADR-006` §6). Clarified user-offloaded jobs are not counted by runtime and limits are user's responsibility. | §14.1 item 7 |
| 2026-12-06 | REQ-BUF-08 | Action at cap: "suspend accept or accept-and-close" | Kept "accept and immediately close" only (`REQ-SEC-04` row 1); recorded decision in §4.9. | §14.1 item 8 |
| 2026-12-06 | REQ-RT-04 | Requirement unchanged | Noted in §5.5 Open Question 3 that default loop count 1 is provisional and finalized by measurement. | §14.1 item 9 |
| 2026-12-06 | REQ-RT-22 (new) | None | No `detach`; zero remaining threads after execution environment destruction. | §14.1 item 4 |
| 2026-12-06 | REQ-RT-23 (new) | None | Detect and diagnose execution environment destruction on an internal thread. | §14.1 item 4 |
| 2026-12-06 | REQ-RT-24 (new) | None | Detect and diagnose execution environment destruction while runtimes remain attached. | §14.1 item 4 |
| 2026-12-06 | REQ-RT-24 (rewritten) | Detect and diagnose destruction while runtimes remain attached (treated as violation). | Destructible on external thread; stops attached runtimes, joins all threads, and returns (normal path). | `ADR-009` rev 2 (design response to requirements confirmation request) |
| 2026-12-06 | REQ-RT-25 (new) | None | Post-destruction method calls and releases on remaining handles do not access freed memory and return defined results. | `ADR-009` rev 2 §3-4 |
| 2026-12-06 | REQ-RT-26 (new) | None | Creating a runtime during/after destruction fails with "execution environment shut down" and spawns no threads. | `ADR-009` rev 2 §3-5 |
| 2026-12-06 | REQ-RT-23 | Rationale cited `ADR-009` §3 | Narrowed rationale to §3-6 and clarified external-thread destruction is outside scope (REQ-RT-24). Post-detection handling still points to ADR. | `ADR-009` rev 2 |
| 2026-12-06 | REQ-BUF-10 (new) | None | Per-connection receive pause and resume (Recommended). | §14.2 item 1 |
| 2026-12-06 | ASM-15–19 | Unassigned | Registered proposals from `runtime-architecture.md` §12.2. | §14.2 item 4 |
| 2026-12-06 | §2.5 | Mandatory 48, Recommended 14, Optional 3, Total 65 | Mandatory 51, Recommended 15, Optional 3, Total 69 | Above new requirements |
| 2026-12-06 | §2.5 | Mandatory 51, Total 69 | Mandatory 53, Recommended 15, Optional 3, Total 71 (RT 26) | Added REQ-RT-25, 26 |
| 2026-12-06 | ASM-100 (new) | None | Registered assumption that allowed TLS 1.2 suites have record expansion <= 256 bytes as the first ID in the second range (`ASM-100`–`ASM-119`); updated header assumption range. | `runtime-architecture.md` §14.2 item 4, §14.3 item 6 (rev 3 supplement) |
| 2026-12-06 | REQ-TMR-06 | Four deadlines (connect, read idle, write stall, overall idle) | Added close-wait deadline for five total (shared by plaintext EOF wait and TLS `close_notify` wait). Added "close wait timeout" verification and normal-close-before-expiry test; linked `ADR-007` and `REQ-SEC-04` row 17; updated §5.1 list. | `ADR-007` rev 3 (§8), `ADR-003` §6 |
| 2026-12-06 | REQ-TMR-04 | Verification: shifting fake wall clock by ±1 hour still expires 30 s timer at 30 s | Inspection (automated banned wall-clock API check `TST-BLD-07`), test (advancing injected monotonic clock only), analysis (`PV-10`, `ASM-14`). Requirement and rationale unchanged; no wall-clock seam. | `test-plan.md` §12 R-3 (fake wall-clock test cannot catch a broken implementation that doesn't read the fake wall clock) |
| 2026-12-06 | REQ-RT-22, REQ-RT-24, REQ-RT-26 | Thread-count measurement mechanism unspecified | Referenced test-support target thread-count query (`ADR-011`). | `test-plan.md` §12 R-17 |
| 2026-12-06 | REQ-RT-23 | Prohibited scope: internal threads (loop thread, user callback, own pool worker) | Expanded to all non-user threads (including other execution environments' pool workers, reaper threads, offloaded jobs). Referenced `ADR-003` §1 terminology; added other-env pool worker and reaper thread death tests. | `runtime-architecture.md` §14.4 item 1 (rev 4, `ADR-003` §1 Decision (B)) |
| 2026-12-06 | REQ-RT-24 | "Destroyed on an external thread" | "Destroyed on a user thread" | §14.4 item 2 |
| 2026-12-06 | REQ-IO-24 | Allowlist: external-thread execution environment destruction, `wait_for_stop()` | Restricted execution environment destruction to user threads; added `try_wait_for_stop()`; updated internal-thread test (`wait_for_stop()` returns immediately, `try_wait_for_stop()` returns context error); referenced Decision (C) for legacy release. | §14.4 item 3 |
| 2026-12-06 | REQ-RT-27 (new) | None | Reaper cycle (F3) detection and diagnostic; Mandatory, withdrawn if `PV-14` fails. | §14.4 item 4 |
| 2026-12-06 | REQ-RT-22 | Verification: process thread count equals pre-creation count | Internal thread count 0 and process thread count equals warmed-up baseline; added reaper-list test checking both X and Y internal counts are 0 after Y destruction (`ADR-009` §3-10 I4). | §14.4 items 5, 10 |
| 2026-12-06 | REQ-RT-24, REQ-RT-26 | Thread verdict: equals pre-creation count / 0 lingering threads | Internal thread count 0 and process thread count equals warmed-up baseline (`ADR-011` §7); changed RT-26 "external thread" to "user thread". | §14.4 items 10, 2 |
| 2026-12-06 | REQ-RT-20, REQ-TMR-01 | Process thread-count measurement mechanism unspecified | Referenced test-support target thread-count query (`ADR-011` §7). | Team lead decision (prior report question) |
| 2026-12-06 | REQ-IO-27 | Mentioned handle-adoption entry point only | Added initial callback bundle parameter, first read after install, ownership transfer on success, error+close notifications on post-return failure, caller retains handle on error return, and three new tests. | §14.4 item 6 (`runtime-architecture.md` §5.2, `ADR-047` §1) |
| 2026-12-06 | REQ-IO-18 | Immediate abort followed by disconnect callback | `abort()`/`abort(reason)`. One error notification before close notification (`operation_cancelled` for user call, reason for internal), none if already terminating, at most one error per connection, plaintext and TLS. | §14.4 item 7 (`ADR-003` §6, `ADR-043` §1) |
| 2026-12-06 | ASM-101 (new) | None | `thread_system` thread start does not wait for new thread readiness. | §14.4 item 8 |
| 2026-12-06 | §2.5 | Mandatory 53, Total 71 | Mandatory 54, Recommended 15, Optional 3, Total 72 (RT 27) | Added REQ-RT-27 |
| 2026-12-06 | REQ-RT-09 | Verification: `stop` while callback sleeps 200 ms | Latch holds callback while external thread calls `stop`, releases latch after confirming stop started; real loop thread; noted single-threaded test cannot substitute. | 2nd review V2-C-05 |
| 2026-12-06 | REQ-RT-12 | Zero ASan reports on all 3 platforms, including Windows `closesocket` | Real OS backends; Windows judged via gate tools (debug heap, allocation counters), must include `closesocket` + owner destruction; marked `R2-C116` as "suspected, static inference". | V2-C-08, V2-A-06 (self-initiated) |
| 2026-12-06 | REQ-IO-14 | Zero Windows ASan reports | Judged via allocation counters and Windows gate tool (debug heap). | V2-C-08 |
| 2026-12-06 | REQ-RT-15 | User callback call sites and pool job exceptions | Broadened to "all user code executable on runtime threads" (including registered callbacks on passed cancellation tokens); added `R3-C43`; added real execution environment tests for offloaded/resolver job exceptions (pool worker count unchanged) and cancellation-handle registration. | V2-A-03, V2-C-06 |
| 2026-12-06 | REQ-BUF-04 | Three platforms, overwrite | Real OS backends, overwrite/free while async write is pending; noted simulation cannot substitute. | V2-C-07 |
| 2026-12-06 | REQ-BUF-09 | "Pass BUF-05, 07, 08 tests with default pool queue" | Removed that sentence; required resolution-flood test on real execution environment (`thread_system` pool, default queue). | V2-C-16 |
| 2026-12-06 | REQ-IO-10 | "Error reported as send error" | "Reported once with a disconnect-class value (send return value or error notification)" | V2-C-16, V2-D-09 |
| 2026-12-06 | REQ-RT-20 | Fixed constant determined by design | Fixed constant = pool worker count + 1 reaper thread (`runtime-architecture.md` §4.4). | V2-C-17 |
| 2026-12-06 | REQ-RT-27 | Cycle diagnostic on every run | Judge only runs where cycle formation is confirmed by instrumentation, record non-forming count, add simulation config; narrowed withdrawal condition to "no diagnostic on confirmed formation"; noted D11 is a recommendation awaiting confirmation. | V2-C-26, judgment J1 |
| 2026-12-06 | REQ-IO-20 | Required async resolution only | Documented worker-exhaustion limitation, added test verifying IP-address connections proceed and hostname connections time out when all workers are blocked, and handed off threat registration to §5.1. | V2-D-01, judgment J9 |
| 2026-12-06 | ASM-17 | Not in research; if false, `std::thread` implementation | Confirmed true in source (`b06b66df` `thread_context.h` lines 51–60), awaiting research claim; noted remaining risk (default-arg and builder paths) and `PV-09` checklist. | V2-E-04 |
| 2026-12-06 | ASM-101 | No research evidence | Added 2nd-review static confirmation (unmeasured). | V2-A evidence cross-check table |
| 2026-12-06 | ASM-13 | Regression test candidates for both reproductions | Specified both must be runtime experiments and cannot be substituted by corpus inspection. | V2-E-17 |
| 2026-12-06 | ASM-10, GAP-RT-03, REQ-RT-05 | Broadly interpreted `R2-C18`, `R1-C92`, `R1-C152` | Narrowed to actual claim scope (TCP client path, grep basis, `post` only). | V2-A-11, V2-A-12, V2-A-07 (same class, self-initiated) |
| 2026-12-06 | §4.11, §5.1 | None | Stated `thread_system`'s actual role (J2) factually; handed off worker exhaustion and SIGPIPE/fd-leak/fork threat registration to SEC. | Judgment J2, V2-E-03, V2-D-01, V2-D-09 |
| 2026-12-06 | REQ-TMR-06 | Verification: "when deadline is set to 0 (disabled)" | "When the named disable value is selected"; 0/negative causes config construction error; linked `REQ-SEC-12` and `ADR-006` §7-1. | `REQ-SEC-12`, `ADR-007` §8 revision |
| 2026-12-06 | REQ-IO-20 | No instrumentation in Related | Linked in-flight resolution count and max elapsed time instrumentation (`ADR-008` §5, `ADR-012` §2) and noted no requirement currently mandates them. | Judgment J9 |
