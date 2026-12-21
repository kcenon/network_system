---
doc_id: "NET-ADR-009"
doc_title: "ADR-007 Timer Data Structure, Clock Injection, and Per-Connection Deadlines"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-007 Timer Data Structure, Clock Injection, and Per-Connection Deadlines

- Status: Proposed (2026-12-06, Revision 5)
- Hard to reverse: Data structure: No. Clock injection mechanism: Yes (exposed in the public API, Test Decision 2). Pre-verification before finalization: `PV-10`, `PV-11`
- Related: `runtime-architecture.md` §3.8. ADR-002, ADR-004, ADR-011

## Context

- Existing code uses Asio `steady_timer` for dead-session cleanup, heartbeats, HTTP/2 SETTINGS waits, and QUIC draining/retransmission (`R1-C112`, `R1-C16`). The QUIC core only exposes `next_timeout()`/`on_timeout()` (`R1-C113`). DTLS has no retransmission timer calls (`R1-C157`).
- `thread_system` delayed execution pins a worker with `sleep_for` (`R3-C47`), token timeouts spawn a thread per token (`R3-C44`), and there is no shared timer (`R3-C45`). `IExecutor` delayed execution cannot be cancelled (`R3-C86`, `R3-C97`).
- Prior-art data structures: binary heap (Asio `R6-C22`, `R5-C94`; libuv `R6-C33`), 4-heap (libev `R6-C70`), hierarchical hashed timing wheel (tokio `R6-C43`, `R5-C95`; Netty `R5-C96`; Linux kernel `R5-C97`), sorted tree (muduo `std::set`, `R6-C58`). The Linux kernel wheel is motivated by the observation that most timeout timers are cancelled before expiring (`R5-C97`).
- `epoll_wait` timeouts have millisecond granularity and round up (`R5-C16`). `CLOCK_MONOTONIC` is non-settable and does not count suspend time (`R5-C19`). On Windows 8+, `GetQueuedCompletionStatusEx` waits do not count low-power sleep time (`R5-C66`). Asio spawns a dedicated timer thread on Windows (`R5-C128`).
- Prior-art mechanisms for filtering stale notifications: Go's `rseq`/`wseq` (`R6-C52`) and tokio's tick (`R6-C42`).
- Requirements: `REQ-TMR-01`–`REQ-TMR-06`, `REQ-RT-18`, `REQ-TST-01` (one time source per instance), `REQ-TST-07` (no global state), `REQ-TLS-41` (timer aligned with DTLS next timeout), `REQ-TLS-14`. Design scale is ~10,000 concurrent connections with ~3 timers per connection (`ASM-11`, provisional).

## Options

### Data Structure
- Binary heap + per-timer heap index: insert and cancel in O(log n). Simple with extensive prior art.
- Hierarchical hashed timing wheel: insert and cancel in O(1). Favorable when most timeouts are cancelled (`R5-C97`). More complex and resolution is tied to slot width.
- Sorted tree: O(log n). Allocates a node per timer.

### Timekeeping
- Compute the loop wait timeout from the earliest expiration (Asio, libuv approach).
- OS timer objects (`timerfd` `R5-C19`, `EVFILT_TIMER` `R5-C56`, dedicated thread on Windows `R5-C128`).

### Clock Injection Mechanism (Test Decision 2)
- (a) Template parameter: zero call overhead, but encodes clock type into the runtime type, splitting it into two types.
- (b) Virtual interface injected per instance: each instance can use a different clock; incurs one indirect call per query.
- (c) Link-time substitution: process-global, conflicting with `REQ-TST-07`. Rejected.

### Alternatives
- libuv timers: rejected along with libuv in ADR-001.
- Adding timers to `thread_system`: modifying downstream repositories is out of scope (scope document §7).

## Decision

1. **Per-loop binary heap.** Each timer node stores its heap index so cancel and reset are O(log n) (Asio approach, `R5-C94`). Judgment: at ~30,000 active timers per process (`ASM-11`, provisional), heap height is ~15, satisfying `REQ-TMR-05` ("slower than linear"). A timing wheel remains an alternative if scale grows.
2. **No OS timer objects.** The loop passes the duration until the earliest expiration as the backend wait timeout (ADR-002 Consequence 3). Resolution is 1 ms (`R5-C16`). No dedicated timer thread is spawned on Windows either.
3. **Timers belong to a loop.** Creating, cancelling, and resetting timers occur exclusively on that loop's thread (checked in debug builds). Callers are runtime internals, connection deadlines, and TLS/DTLS/QUIC layers, all of which run on the connection's loop thread (ADR-002). Timers are not exposed in the public API (if public timers are needed, API design builds them on top of loop posting).
4. **Deterministic cancel result.** `cancel(token)` returns either "cancelled" or "absent (already expired or already cancelled)." Because it runs only on the loop thread, it does not race with expiration processing. A timer for which `cancel` returned "cancelled" invokes its handler once with a cancelled result on the next dispatch (`REQ-TMR-01`, `REQ-TMR-02`); the handler is never invoked inline inside `cancel`.
5. **Reset.** `reset(token, new_expiry)` increments the timer node's generation and repairs its heap position. Expirations from stale generations are never delivered (`REQ-TMR-03`, same idea as `R6-C52`).
6. **Clock injection via (b) virtual interface.** Runtime construction accepts an optional `clock_source` (returning a single monotonic timestamp); if omitted, it defaults to `std::chrono::steady_clock`. Each loop reads the clock once per iteration, caches it as the "loop time," and uses it for all deadline checks in that iteration. Judgment: the indirect call happens once per loop iteration, not per operation. The runtime never reads the wall clock; this monotonic clock is the sole time source and no wall-clock seam is provided (ADR-011 Item 8, Revision 4).
7. **Fake clock and waiting.** On an instance given a fake clock, the loop wait timeout is computed from the fake clock. Tests advance the fake clock and call `run_once(0)` to process expirations (`REQ-RT-18`, `REQ-TST-01`).
8. **Per-connection deadlines.** Each connection maintains five deadlines (connect, read idle, write stall, total idle, close wait) plus a handshake deadline used by upper layers (`REQ-TMR-06`). Only one heap timer is armed per connection, set to the earliest deadline. When it fires, the connection checks each deadline's actual reference timestamp (last read, last write progress, etc.): if any deadline has elapsed, it closes the connection with the designated error; otherwise, it re-arms the timer for the next earliest deadline. Judgment: avoids heap updates on every read/write, reducing the common case to a single timestamp assignment. This is an implementation choice without a cited prior-art claim in the research corpus.
   - Write stall: send queue is non-empty and zero bytes are written for the configured duration.
   - **Close wait (Revision 3).** Duration from half-closing the send direction in graceful close until the termination condition (ADR-003 Item 6) is met. On plaintext connections this waits for peer EOF; on TLS connections it waits for peer `close_notify`. Both share this single deadline. The default value is `REQ-SEC-04` row 17 (consolidation tracked in `runtime-architecture.md` §14). On expiration, abortive-close the connection, invoke the error callback once, and then invoke the close notification. The error value is the runtime's "close wait timeout" for plaintext connections, or the transform layer's value when a transform layer is present (`shutdown_timeout` in `network.tls` for TLS) (Revision 4, ADR-003 Item 6).
   - Handshake: armed when transport establishment completes, and disarmed when the transform layer reports completion of the handshake and post-handshake checks.
   - **Owner of arming vs. owner of error values (Revision 4).** The runtime arms and evaluates expiration for all deadlines. Error values are determined as follows: when the handshake deadline or a transform-layered connection's close-wait deadline expires, the runtime notifies the transform layer of "deadline expired (kind)" and closes the connection with the error value returned by the transform layer (for TLS, `handshake_timeout` and `shutdown_timeout` in the `network.tls` category); the runtime does not interpret that value. All other deadlines (connect, read idle, write stall, total idle, plaintext close wait) use values from the runtime category `network.runtime`.
   - The write-stall deadline continues running while closing.
   - **Representation of "off" and configuration paths (Revision 5, `REQ-SEC-12`).** The initial draft stated "deadline value 0 means off." These are now separated:
     - Across all user-reachable configuration paths (public limit structs, `runtime_options`, per-connection settings, and compatibility-layer translation of legacy settings), 0 and negative deadline values are creation errors (`invalid_argument`), not off (ADR-023 Item 2).
     - Off is selected exclusively via a named value (`deadline::off` in ADR-023, illustrative name). A single configuration validation function converts the named value into the runtime's internal representation. Regardless of how off is represented internally (implementation freedom), no path lets a raw user-supplied integer enter that representation directly.
     - Selecting off emits a warning log and increments a counter at creation time (ADR-023 Item 2, ADR-012).
     - When the compatibility layer translates a legacy 0 (meaning unlimited), it also passes through this validation function; API design decides whether legacy 0 maps to off or to the default value.
   - Default values follow `REQ-SEC-04` rows 16, 18, 19, and 20.
   - On expiration, close the connection via the ADR-004 cleanup function and invoke the error callback once with the deadline-specific error.
9. **Monotonicity and system sleep.** The default clock is `steady_clock`. Which OS clock it maps to on each platform and whether it counts suspend time is not in the research corpus (`ASM-14`). `PV-10` verifies this; if platforms differ, select the default `clock_source` per platform.

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-TMR-01` | Satisfied (does not occupy a thread, cancellable) |
| `REQ-TMR-02` | Satisfied (Item 4, loop thread only) |
| `REQ-TMR-03` | Satisfied (Item 5) |
| `REQ-TMR-04` | Satisfied (default clock is monotonic; whether sleep/suspend time is included is tracked by `ASM-14`) |
| `REQ-TMR-05` | Satisfied (O(log n); measured by `PV-11`) |
| `REQ-TMR-06` | Satisfied (Item 8). The requirement verification phrase "when deadline is set to 0 (off)" conflicts with `REQ-SEC-12` and is returned to the requirements document (to read "when the named off value is chosen") |
| `REQ-SEC-12` (deadlines) | Satisfied (Item 8: 0 and negative values in public configuration paths are creation errors; off is a named value converted to the internal representation in a single validation function) |
| `REQ-RT-18`, `REQ-TST-01` | Satisfied (Items 6 and 7). Upholds the `REQ-TST-01` check of "0 calls to `steady_clock::now` outside the clock source" |
| `REQ-TST-07` | Satisfied (per-instance injection, no global state) |
| `REQ-TLS-41` | Satisfied (provides the mechanism: loop timer and reset) |

## Consequences (Obligations and Constraints)

1. `clock_source` is the sole place inside the runtime that reads the current time; all other code uses the cached loop time.
2. TLS, DTLS, and QUIC layers use loop timers and Item 5 reset; they never touch timers from other threads.
3. The public API provides a slot for `clock_source` in runtime creation options. Because this interface resides in installed headers, it is part of the ABI. API and packaging design decide whether to mark it test-only, but per-instance injection must be supported.
4. Deadline errors must be distinct per deadline kind. Runtime-category values are connect timeout, read idle, write stall, total idle, and close-wait timeout (plaintext). Handshake timeout and transform-layered close-wait expiration use values supplied by the transform layer (Item 8, Revision 4).

## Cost of Reversal

Low for the data structure and deadline implementation. Medium for the shape of `clock_source`, as it is exposed in the public API.

## Pre-Verification

- `PV-10` Clock: Verify across all three platforms which OS clock `steady_clock` maps to and whether it counts suspend time, and record the findings as claims in the research document (`ASM-14`). Choose platform-specific default `clock_source` implementations if needed.
- `PV-11` Timer scale: Measure average single-operation time for insert, cancel, and reset at 1,000 and 100,000 active timers (same as `REQ-TMR-05` verification). With 10,000 connections receiving a read every second, compare loop time between the Item 8 approach and "reset heap on every read."
  - Result that would change the decision: If the ratio at 100,000 timers exceeds `REQ-TMR-05`'s provisional threshold (10×), switch to a hierarchical timing wheel.

## Conditions for Re-Evaluation

- When design scale (`ASM-11`, D7) grows significantly.
- When user-facing timers become necessary in the public API (Item 3).
- When `ASM-14` verification reveals platform differences in suspend handling that preclude a single default clock.

## Revision History
- **Revision 3 (2026-12-06).** Incorporated items returned by TLS/protocol design (`tls-and-protocols.md` §15 item 5). Added close wait to the Item 8 deadline list and specified when the handshake deadline is armed and disarmed.
- **Revision 4 (2026-12-06).** Specified the expiration outcome of the Item 8 close-wait deadline (previously only "close the connection"): now abortive close, one error callback ("close wait timeout"), then close notification (`api-compatibility.md` §13 K-10, ADR-044 Item 5).
  - In the same revision, per team-lead request (TLS design §19.6, ADR-048 Revision 1), added "Owner of arming vs. owner of error values" to Item 8 and moved handshake timeout from runtime values to transform-layer values in Consequence 4.
  - In the same revision, noted in Item 6 that "the runtime never reads the wall clock" (test plan §12 R-3, ADR-011 Item 8).
- **Revision 5 (2026-12-06).** Aligned with new requirement `REQ-SEC-12` and ADR-023 Revision 4 (public deadline 0 as creation error) following the second cross-review. Disposition record in `reviews/v2-plan/dispositions/arch-core.md`. Split Item 8's "deadline value 0 means off" into internal representation vs. public configuration paths, and added the `REQ-SEC-12` row to the satisfaction table.
