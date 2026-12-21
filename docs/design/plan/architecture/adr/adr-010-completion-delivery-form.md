---
doc_id: "NET-ADR-012"
doc_title: "ADR-010 Completion Delivery Form (Callbacks, Futures, Coroutines, Senders)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-010 Completion Delivery Form (Callbacks, Futures, Coroutines, Senders)

- Status: Proposed (2026-12-06)
- Hard to reverse: Yes (public API). Pre-verification before confirmation: `PV-05`
- Related: `runtime-architecture.md` §3.3, §9; ADR-002, ADR-003, ADR-005

## Context

- The legacy public API delivers results via callbacks (receive, connect, error, close callbacks, `R1-C104`(4), `R1-C105`). Consumers layer their own synchronization on top of callbacks (`R4-C64`, `R4-C61`).
- No existing code uses C++20 coroutines (`R1-C126`). `thread_system` only forward-declares coroutine types without definitions (`R3-C53`). `thread_system`'s future return is `std::future` from `submit()` (`R3-C07`). `pool_future::then` is declared only, with no definition found (`R3-C52`). There is no sender/receiver code (`R3-C54`).
- `std::execution` is not marked complete in libc++'s C++26 status table, nor does it appear in the changelogs of GCC 16 or in-development GCC 17 (`R6-C85`). The reference implementation `stdexec` is experimental and states its API may change without notice (`R6-C86`).
- Public APIs that block via `std::future::get` or `wait` deadlock if called from a loop thread (basis of `REQ-IO-24`, `R1-C103`, `R1-C114`).
- Static Thread Safety Analysis (TSA) does not support wrapper types such as `std::function` (`R9-C60`). Whether sanitizers and TSA work properly on coroutine code has not been investigated (`ASM-69`).
- The runtime's internal completion model (ADR-001, ADR-002) and its public delivery form can be decided independently (runtime document §4.12), which delegated public form to the API area.

## Options

### A. Provide callbacks only and defer other forms
- Gained: Matches the legacy API (source compatibility for `REQ-API-01`). Smallest implementation. Fits loop-thread pinning (ADR-002) directly.
- Lost: Users wanting sequential control flow must write their own state machines.

### B. Add `std::future` as a public form
- Gained: Matches `thread_system`'s shape (`R3-C07`).
- Lost: `get`/`wait` is blocking and deadlocks if called from a loop thread or callback. Has no continuation (`R3-C52`).

### C. Add C++20 coroutine awaitables as a public form
- Gained: Enables sequential async control flow.
- Lost: No existing usage and no foundation in `thread_system` (`R1-C126`, `R3-C53`). Requires defining new rules for resumption thread, cancellation, and lifetime. Tooling behavior is unverified (`ASM-69`).

### D. Sender/receiver
- Lost: Standard library implementations are incomplete (`R6-C85`) and the reference implementation is experimental (`R6-C86`). Rejected for now.

## Decision

1. **The runtime core's completion form is a single move-only completion handler.** Each operation accepts one handler and invokes it exactly once on that connection's loop thread with the result (success, error, or cancellation) (ADR-003 §8). The handler is a move-only callable that does not require copyability. Because C++20 lacks `std::move_only_function`, the runtime provides an internal type with the same properties, storing small callables without heap allocation.
2. **The public form is A (callbacks).** Preserving the legacy callback API belongs to API design. This ADR guarantees that the runtime can invoke those callbacks on top of the handler in §1.
3. **Futures are not provided.** Do not add blocking-wait forms to the public API that deadlock on loop threads (`REQ-IO-24`).
4. **Defer coroutines without blocking the path.** Given §1's "exactly once on the loop thread" contract, coroutine awaitables can be layered on top without changing the core (resuming on the connection's loop thread, mapping cancellation to operation cancellation). Verified by `PV-05`.
5. **Do not adopt sender/receiver now.**

Rationale:
- Option A preserves the existing contract and consumer usage (`R4-C61`, `R4-C64`).
- The handler form in §1 is the smallest foundation capable of supporting callbacks, coroutines, and senders alike (judgment), preventing core changes if another public form is added later.
- TSA cannot see through `std::function` (`R9-C60`), and the same holds for move-only function objects. Lock checks across callback boundaries are covered by debug-build runtime assertions (ADR-011 §4).

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-RT-11` | Satisfied (exactly once) |
| `REQ-RT-06`, `REQ-API-23` | Satisfied (handler invoked only from loop dispatch) |
| `REQ-IO-24` | Satisfied (future not provided) |
| `REQ-API-01` | Satisfied directionally by retaining callbacks; signature details belong to API design |
| `REQ-TST-05` | Tension. TSA breaks across callback boundaries (`R9-C60`) |

## Consequences (Obligations and Constraints)

1. Every internal async operation in the runtime uses the handler form in §1. Public callbacks wrap this handler and invoke user code through the dispatcher (ADR-003 Consequence 1).
2. No async operation in the public API returns a blocking future. If any legacy API does, API design defines its migration path.
3. When coroutine support is added later, the resumption thread must be that connection's loop thread.

## Cost of Reversal

High (public form). Adding futures or coroutines later is additive and low cost; withdrawing a published form is high cost. Changing the core handler form is medium cost (used throughout internals).

## Pre-Verification

- `PV-05` Coroutine layering prototype. Build `co_await`-able connect, receive, and send awaitables on top of §1's handler. Verify: does resumption happen on that loop thread; do suspended coroutines resume with cancellation on stop (ADR-003); do no coroutine frames leak after stop (LSan); and do TSan, ASan, TSA, and `clang-tidy` work properly on this code (`ASM-69`)?
  - Decision-changing outcomes: If coroutines cannot be resumed on stop without altering the core handler form, revisit §1. If tooling produces false positives or false negatives on coroutine code, keep the public coroutine form deferred.

## Conditions for Re-evaluation

- When two or more consumers request a coroutine API.
- When `std::execution` is marked complete across all three supported compilers (`R6-C85`).
