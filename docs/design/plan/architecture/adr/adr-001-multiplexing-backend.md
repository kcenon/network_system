---
doc_id: "NET-ADR-003"
doc_title: "ADR-001 Multiplexing Backends and Their Abstraction"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-001 Multiplexing Backends and Their Abstraction

- Status: Proposed (2026-12-06, Revision 1)
- Hard to reverse: Yes (Charter §6 item 4). Pre-verification required before confirmation: `PV-01`, `PV-07`, `PV-08`
- Related: `runtime-architecture.md` §§2, 6. ADR-004, ADR-005, ADR-011

## Context

- The I/O multiplexing previously provided by asio must be built in-house. asio uses edge-triggered epoll on Linux (`R6-C08`), kqueue with `EV_CLEAR` on macOS (`R6-C16`), and IOCP on Windows (`R6-C17`). `thread_system` contains no I/O multiplexing code (`R3-C98`).
- Requirements: receive notifications for many sockets in a single wait across all three platforms (`REQ-IO-01`); never lose notification of remaining data after a readiness event (`REQ-IO-02`); do not treat spurious readiness notifications or `EAGAIN` as errors (`REQ-IO-03`); keep buffers and OS structures of in-flight operations alive until completion (`REQ-RT-12`).
- Readiness-based and completion-based models differ in when buffers are handed over. A readiness model calls `read`/`write` after an event and supplies the buffer then, whereas a completion model passes the buffer when submitting the operation (`R5-C92`, `R5-C71`, `R5-C36`).
- On Windows, the officially documented mechanism for high-scale notification is IOCP (`R5-C62`, `R5-C66`). Obtaining a readiness model on Windows relies on AFD polling (mio `R5-C86`, libuv `uv_poll_t` `R5-C84`, wepoll `R5-C83`). R5 contains no claim confirming AFD via official documentation. `WSAPoll` has behavioral discrepancies that are only partially documented (`R5-C82`).
- `io_uring` unprivileged creation can be disabled via sysctl (`R5-C42`), is blocked by Docker's default seccomp profile (`R5-C43`), and Google has stated it disables it on production servers (`R5-C45`). In asio it is also opt-in (`R6-C18`). Adopting it makes an epoll fallback mandatory (`REQ-IO-15`).
- Scope document D4 recommends Tier-1 support for Windows.

## Options

### A. Readiness model as the common abstraction (epoll, kqueue, AFD polling on Windows)
- Pros: Buffer ownership is identical across all three platforms. A single in-memory simulation implementation suffices.
- Cons: Windows relies on an undocumented interface. AFD poll operations cannot be modified or synchronously canceled, and only one active operation is allowed per `(socket, port)` pair, making registration updates costly (mio comments in `R5-C86`). Adding `io_uring` later requires changing the abstraction (`R6-C80`).

### B. Completion model as the common abstraction (Windows IOCP; Linux epoll and macOS kqueue emulate completion over readiness)
- Pros: Windows uses documented IOCP directly. Adding `io_uring` later does not change the abstraction. asio follows the same structure (`R6-C08`, `R6-C17`).
- Cons: Readiness backends require an in-house emulation layer ("readiness → execute operation → completion notification"). On Windows, pre-posting receive buffers per connection increases memory usage at high connection counts (`R6-C80`).

### C. Use libuv as the backend
- Pros: Provides three-platform backends, timers (`R6-C33`), and name resolution (`R5-C100`) out of the box. MIT-licensed (`R6-C34`).
- Cons: Adds a dependency and supply-chain item. libuv's thread pool is process-global and sized via an environment variable (`R6-C28`), conflicting with `REQ-TST-07` (no mutable global state). A syscall replacement seam (`REQ-RT-19`) cannot be placed inside libuv. Moves away from the project goal of building "on top of `thread_system`."

### D. Use libevent as the backend
- Pros: BSD-licensed (`R6-C69`). Mature prior implementation.
- Cons: Same seam issue as Option C. Properties of the Windows backend have not been investigated.

### E. Keep Windows at "build-only" tier and defer its backend
- Pros: Reduces initial-phase work.
- Cons: Conflicts with the D4 recommendation in the scope document. Fails to satisfy `REQ-IO-01` on Windows.

### F. Wrap and hide asio
- Rejected. Violates the core premise of the project (removing asio, `REQ-RT-01`).

## Decision

Adopt Option B. Specifically:

1. **The internal abstraction is a completion model.** The runtime core interacts only with a backend interface (`io_backend`, `runtime-architecture.md` §3.4) whose contract is "submit an operation with attached buffer(s) and receive completion exactly once."
2. **Linux: edge-triggered epoll.** Register each socket once with `EPOLLIN | EPOLLOUT | EPOLLRDHUP | EPOLLET` and do not call `EPOLL_CTL_MOD` per operation. The backend maintains per-fd "read-ready" and "write-ready" flags and executes pending operations until `EAGAIN`. If a readiness notification arrives with no pending operation, it only sets the flag; when the next operation is submitted, the backend attempts it immediately (`R5-C05`, `R5-C89`, `R6-C36`).
3. **macOS: kqueue with `EV_CLEAR`.** Follows the same rules as item 2. Because it does not rely on registration behavior without `EV_CLEAR`, `ASM-03` is not needed (`R5-C51`, `R6-C16`).
4. **Windows: IOCP.** Receive uses `WSARecv`/`WSARecvFrom`, send uses `WSASend`/`WSASendTo`, accept uses `AcceptEx`, and connect uses `ConnectEx` (`R5-C67`, `R5-C72`, `R5-C74`). `FILE_SKIP_COMPLETION_PORT_ON_SUCCESS` is NOT enabled. This reduces the no-completion-packet case to a single path: "the initiating call failed with an error other than `WSA_IO_PENDING`" (`R5-C70`, `R5-C78`). Synchronous operations are never issued on handles associated with IOCP, so the "canceling a synchronous operation" case in `R5-C77` does not arise. Operation-object deallocation rules are in ADR-004 and ADR-005. `REQ-IO-13` applies here.
5. **`io_uring` is omitted (deferred).** Because item 1 uses a completion abstraction, it can be added later as another backend. When added, `REQ-IO-15` (epoll fallback) is already satisfied by item 2.
6. **Loop wakeup**: Linux registers `eventfd(EFD_NONBLOCK | EFD_CLOEXEC)` in the loop (`R5-C110`). Windows uses `PostQueuedCompletionStatus` (`R5-C65`). No macOS mechanism was covered in the survey; we assume `EVFILT_USER` is usable (`ASM-15` proposed), falling back to a registered pipe if not. In the pipe fallback, `close-on-exec` is set via `fcntl` after creation, leaving the `R5-C109` race (`REQ-IO-07` is Recommended, and the macOS exception is documented).
7. **Wait timeout**: The loop passes the duration until the earliest timer expiration as the wait-call timeout. OS timer objects (`timerfd`, `EVFILT_TIMER`) are not used (ADR-007).

Rationale:
- Satisfies Tier-1 Windows support (D4) using documented IOCP. Option A relies on undocumented AFD, and its cost profile (`R5-C86`) is also unfavorable.
- Options C and D conflict with `REQ-RT-19`, `REQ-TST-02`, and `REQ-TST-07`; those three requirements are the reason for choosing an in-house implementation (Charter §6 item 2).
- Edge-triggered one-shot registration is used by asio, mio, and brpc (`R6-C08`, `R6-C36`, `R6-C62`), avoiding `epoll_ctl` per operation. Judgment: modifying interest sets per operation under level-triggered mode increases syscalls, and handling always-ready sockets still requires the same drain rule.
- Disabling skip-on-success is a deliberate trade-off: reducing the number of no-packet cases makes the "free exactly once" guarantee of `REQ-IO-14` easier to uphold. The cost is dequeuing one extra completion packet on immediate success; this is measured in `PV-01`.

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|---|---|
| `REQ-IO-01`, `REQ-RT-01` | Satisfied (three backends) |
| `REQ-IO-02`, `REQ-IO-03` | Satisfied (drain rule and readiness flags; `EAGAIN` clears the flag and waits for the next notification) |
| `REQ-IO-13` | Satisfied. Handled by the platform socket layer (`runtime-architecture.md` §6.3, `AcceptEx`/`ConnectEx` row). Context update timing is verified in `PV-07` |
| `REQ-IO-14` | Satisfied. However, the requirement's verification method specifies "both skip-mode enabled and disabled configurations." Because this decision does not build an enabled configuration, that half has no target; returned to `runtime-architecture.md` §14 |
| `REQ-IO-15` | N/A (`io_uring` not adopted) |
| `REQ-RT-12`, `REQ-BUF-04` | Satisfied (delegated as a backend interface obligation to ADR-005) |
| `REQ-RT-21` | Tension. Edge-triggered draining can starve other fds (`R5-C06`, `R6-C97`). Mitigated by per-connection iteration budgets and ready-list rotation (ADR-002) |
| `REQ-IO-07` | Tension on macOS wakeup pipe (item 6). Disappears if `ASM-15` holds |

## Consequences (Obligations and Constraints)

1. The backend interface accepts buffers and an operation object on submission and delivers completion exactly once on the loop thread. Readiness backends uphold this same contract.
2. Readiness backends maintain per-fd readiness flags; while a pending operation exists, they execute until `EAGAIN` or until the iteration budget is exhausted, placing the fd on the "still-ready" list if budget runs out. Whenever that list is non-empty, the next wait call uses a timeout of 0.
3. In the IOCP backend, an operation object (containing `OVERLAPPED`) has exactly two deallocation sites: immediately when the initiating call fails with an error other than `WSA_IO_PENDING`, or after dequeuing its completion packet. Even on immediate success, the backend waits for the packet.
4. Each socket is associated with the IOCP of a single loop. Connections are never migrated between loops (ADR-002).
5. All backend syscalls go through the syscall seam (`sys_api`) (ADR-011).
6. Whether a socket accepted via `AcceptEx` on Windows can be associated with a different loop's IOCP than the accepting loop was not covered in the survey (`ASM-16` proposed). If not, the target loop is chosen when pre-creating the accept socket. `PV-07` decides this.

## Reversal Cost

High. The shape of the backend interface (completion model) permeates buffer ownership (ADR-005), test seams (ADR-011), and TLS coupling. Switching to a readiness model requires revising all three documents. Adding `io_uring` later is low cost (one additional backend).

## Pre-Verification

- `PV-01` Backend prototype. Build a loopback echo over `io_backend` on all three platforms. Run tests for `REQ-IO-02` (single send of 2× receive buffer size followed by pause), `REQ-IO-04` (ADR-004), and `REQ-IO-14` (the applicable subset of the five cases with skip mode disabled). Measure: per-platform process memory at 10,000 idle connections (`ASM-11` provisional value), and syscalls per echo round trip.
  - Decision-reversing outcome: If the completion emulation layer in readiness backends requires two or more copies per receive, revisit Option A. If IOCP fails the `REQ-IO-14` test, escalate Option E to the user. If IOCP idle-connection memory exceeds 4× epoll (provisional value; finalized by this measurement), open an investigation into not pre-posting receive buffers (not used now because it is not in the survey).
- `PV-07` Windows specifics: IOCP association timing for `AcceptEx` sockets (`ASM-16`), `ConnectEx` pre-bind and `SO_UPDATE_CONNECT_CONTEXT` (`R5-C74`, `R5-C126`), socket inheritance prevention (`ASM-12`).
- `PV-08` macOS specifics: `EVFILT_USER` availability (`ASM-15`), whether a socket partially read during an `EV_CLEAR` drain is reported again when new data arrives.

## Re-evaluation Triggers

- Consumers or performance measurements demand `io_uring`, and CI runners are confirmed to support it (`ASM-63`).
- Windows support tier (D4) is changed to "build-only."
- Microsoft officially documents AFD polling, or IOCP receive-buffer memory exceeds the `PV-01` threshold.

## Revision History
- **Revision 1 (2026-12-06).** Aligned with the stricter traceability rules (J10) after the second cross-verification by changing the `REQ-IO-13` judgment in the table from "applies" to "Satisfied." The decision itself did not change. Disposition record: `reviews/v2-plan/dispositions/arch-core.md`.
