---
doc_id: "NET-ADR-006"
doc_title: "ADR-004 Handle Lifetime and Stale-Event Defense for Closed fds"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-004 Handle Lifetime and Stale-Event Defense for Closed fds

- Status: Proposed (2026-12-06)
- Hard to reverse: No (internal implementation), though it relies on ADR-002's connection pinning
- Related: `runtime-architecture.md` §§3.5, 5. ADR-001, ADR-002, ADR-003, ADR-005

## Context

- The key in epoll's interest list is the `(fd number, open file description)` pair. If another fd referring to the same file description remains open, closing one fd does not remove the registration and events continue to arrive; preventing this requires `EPOLL_CTL_DEL` (`R5-C13`, `R6-C92`).
- Event-cache pitfall: while processing a single wait batch, an earlier event handler may close a later fd, leaving subsequent cached events pointing to a closed (or reused with the same number) fd (`R5-C14`, `R6-C92`).
- kqueue removes kevents for an fd upon the last close of that fd (`R5-C48`).
- IOCP does not update the status block while a handle is associated with a port until the packet is dequeued (`R5-C68`). Returning from `closesocket` does not mean pending operations have finished (`R5-C79`). The `OVERLAPPED` structure of a canceled operation must not be freed or reused until completion (`R5-C76`).
- Prior implementations defend in three ways (`R6-C93`): (a) filtering by generation or sequence number—libev (`R6-C70`), libuv invalidation (`R6-C32`), Go `fdseq` (`R6-C52`), brpc `SocketId` (`R6-C63`); (b) deferring deallocation of per-fd state until the loop can no longer see its events—Go type-stable (`R6-C106`), tokio next-turn deallocation (`R6-C107`); (c) tolerating misdirected events and retrying—.NET (`R6-C108`). Race reports exist for asio's approach (`R6-C94`, reporter claim).
- Legacy defect `R2-C116`: the TLS handshake timeout branch only sets the state flag to "stopped," and `stop` and the destructor skip cleanup when `is_running()` is false, leaving the socket and `io_context` alive so late completions write to already-destroyed stack variables (static inference, high confidence).
- Requirements: `REQ-IO-04` (stale events never reach a new connection), `REQ-IO-05` (single wrapper for `close` error handling), `REQ-RT-12` (nothing referenced by a pending operation is freed before completion), `REQ-IO-14`, `REQ-TLS-14`.

## Options

### A. Filter by generation number only
- Pros: One integer comparison per event.
- Cons: If the state object is freed immediately, reading the generation from that object is itself a use-after-free. Generations must live outside the object (in a reused table).

### B. Defer state-object deallocation to the iteration boundary only
- Pros: No use-after-free.
- Cons: If an fd number is reused within the same iteration, the new connection's object can still receive stale events. Deferring deallocation alone does not prevent misdelivery.

### C. Tolerate misdirected events and retry
- Pros: Minimal machinery.
- Cons: Safe only under the readiness assumption that notifications may be spurious (`R5-C89`). Cannot apply to IOCP completion packets, which carry completed byte counts.

### D. Combine A and B: slot table + generation + iteration-boundary reclamation
- Pros: Prevents both misdelivery and use-after-free. Because connections are pinned to a loop (ADR-002), only the loop thread accesses the slot table; no locks are needed.
- Cons: Adds per-loop slot-table management code.

## Decision

Adopt Option D, and establish "cleanup is driven by resource presence" as a lifetime-design principle.

### 1. Slot Table and Tokens
- Each loop owns a slot table. Each slot points to the internal state of one connection (or listener or UDP socket) and holds a generation counter.
- User data passed to the backend (epoll `data.u64`, kqueue `udata`, IOCP completion key) is neither an fd nor a pointer, but a **token = `(slot index, generation)`**.
- Upon receiving an event, compare the token's generation with the slot's current generation; discard the event if they differ.

### 2. Close Sequence (Readiness Backends)
Executed on the loop thread in this exact order:
1. Increment the slot's generation. From this point on, any stale events remaining in the current wait batch are discarded (same effect as the `R5-C14` solution).
2. Remove the backend registration (epoll `EPOLL_CTL_DEL`, preventing events even if a `dup`'d fd remains open, `R5-C13`, `R6-C32`).
3. Complete all pending operations as canceled (CAS per ADR-003 item 8).
4. Close the fd through the close wrapper (item 5).
5. Place the slot on the "pending reclamation" list. At the final phase of the iteration (ADR-002 Consequence 3 step (5)), return it to the free-slot list, ensuring the slot is not reused within the same iteration.

### 3. Operation Objects in IOCP
- `OVERLAPPED` lives inside the **operation object**, not inside the connection state. Operation objects are owned by the loop's pending-operation table. Deallocation happens at only the two sites in ADR-001 Consequence 3 (immediate error on initiation, or after dequeuing the packet).
- Closing a connection never frees pending operation objects. The loop requests cancellation via `CancelIoEx` or `closesocket`; when the packet arrives, the operation object checks its connection token's generation and, if mismatched, frees itself without notifying the user (`R5-C76`, `R5-C79`).
- Connection internal state (send queue, etc.) stays alive while any operation object holds a reference to it (shared ownership per ADR-005), so late packets never touch freed memory.

### 4. Resource-Presence-Driven Cleanup
- Every resource owned by a connection has its own owner object: fd (socket owner), backend registration (registration owner), timers (timer tokens), pending operations (pending-operation table), and TLS state (TLS engine object).
- `close`, `abort`, `stop`, destructor, deadline expiration, and start failure all invoke the **same single cleanup function**. This function never skips cleanup based on a state flag; it checks each owner for presence and releases only what is held. Already-released resources have empty owners and are never double-freed.
- State flags are used solely for "start cleanup only once" (`REQ-RT-13`) and "what has been notified to the user."
- Rationale: `R2-C116` occurred because the start-failure path flipped only a flag and the cleanup path skipped resource release based on that flag. Driving cleanup by resource ownership eliminates this class of defect structurally (judgment).
- Handshake timeout is handled as expiration of a connection deadline (ADR-007), whose handler calls the same cleanup function. TLS state is cleaned up on the same loop thread, and late handshake bytes are dropped by the item 1 generation check (`REQ-TLS-14`).

### 5. Close Wrapper
- On each platform, the close wrapper in the platform socket layer is the sole call site for `close`/`closesocket` (`REQ-IO-05`).
- Linux: never retry on any error (`R5-C124`).
- macOS: fd state after `EINTR` is unconfirmed (`ASM-04`). Do not retry. Judgment: retrying risks closing an fd already reused by another thread (same hazard as Linux in `R5-C124`), whereas not retrying leaks at most one fd; a leak is the lesser hazard. `PV-08` checks the xnu source.
- Windows: record `closesocket` errors and do not retry.
- The wrapper increments an instrumentation counter on errors (ADR-012).

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|---|---|
| `REQ-IO-04` | Satisfied (items 1, 2) |
| `REQ-IO-05` | Satisfied (item 5). macOS relies on `ASM-04` |
| `REQ-RT-12`, `REQ-IO-14` | Satisfied (item 3, item 2-5) |
| `REQ-RT-11` | Satisfied together with ADR-003 item 8 |
| `REQ-TLS-14` | Satisfied (item 4) |

Remaining tension: generation wrap-around returning to an earlier value. With a 32-bit generation, a slot would have to be reused `2^32` times before repeating; since stale events cannot survive across that interval (they exist only within the same iteration), we judge there is no practical risk.

## Consequences (Obligations and Constraints)

1. The backend interface accepts only tokens as user data, never raw pointers.
2. Only the loop thread accesses the slot table and pending-operation table. Other threads request close exclusively by posting.
3. Each connection has a single cleanup function called by all termination paths. The test plan includes combinations of start failure, handshake-deadline expiration, stop, and destruction overlapping on this function (`R2-C116` regression candidate).
4. The external socket adoption entry point (`REQ-IO-27`) uses the same socket owner; once adopted, the runtime closes it.

## Reversal Cost

Low. This is an internal loop implementation detail. However, if ADR-002 changes to multiple threads waiting on one backend (Option C), the slot table will require locks or atomic generations (medium).

## Pre-Verification

No separate PV item. The `REQ-IO-04` test in `PV-01` (closing fd A and opening fd B with the same number within one wait batch via the seam) and the IOCP packet-case tests in `PV-07` verify this decision. macOS `close` `EINTR` behavior is checked in `PV-08`.

## Re-evaluation Triggers

- ADR-002 changes to a model where multiple threads wait on one completion queue.
- Verification of `ASM-04` reveals that macOS does not close the fd on `EINTR` (revises the macOS rule in item 5).
