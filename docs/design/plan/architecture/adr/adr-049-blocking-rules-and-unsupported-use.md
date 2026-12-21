---
doc_id: "NET-ADR-033"
doc_title: "ADR-049 Public Blocking Rules, `wait_for_stop` Return Type, and Unsupported Usage"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-049 Public Blocking Rules, `wait_for_stop` Return Type, and Unsupported Usage

- Status: Proposed (2026-12-06, Revision 5)
- Hard to reverse: Yes for Section 2 (`wait_for_stop` return type and new function — public interface; requires pre-verification `PV-50` before finalization). Medium for Sections 1 and 3 (public documentation contract)
- Related: `../api-compatibility.md` Sections 15 and 17; ADR-003 Sections 1, 2, 5, and 7; ADR-009 Section 3; ADR-041 Section 3; `runtime-architecture.md` Section 15.2 items 1, 15, and 17; requirements X-02, X-03

## Context

- Blocking descriptions in existing headers are only partial: `stop` says "Safe to call from any thread including callbacks" while the server side says "blocks until shutdown is complete"; `send` says "May block if send queue is full". Rules for in-callback calls and re-entrancy are missing (`R1-C104` items 3 and 6, `R2-C115`).
- Because of these gaps, consumers introduce dedicated close threads and fixed sleeps (`R4-C63`, `R4-C106`). `database_server` and `file_trans_system` call `stop()` in destructors, and clients call `wait_for_stop()` after `stop_client()` (`R4-C77`).
- In the existing implementation, stopping inside a callback appears to wait on its own `run()` thread (`R1-C155`(b), suspected).
- The authoritative source is the core design's blocking table (ADR-003 Section 2) and inner/outer thread definitions (ADR-003 Section 1); the execution-environment row comes from ADR-009 Section 3 (Revision 2).
- `i_network_component::wait_for_stop()` returns `void` (`R2-C05`). Consumer `pacs_system` implements `i_protocol_server` directly (`R4-C51`), and that implementation must override pure virtual functions of the base interface (judgment; whether it is pure virtual is checked in `PV-50`).
- Requirements:
  - `REQ-API-35` (Mandatory): A table stating whether each public call blocks on outer and inner threads.
  - `REQ-API-33` (Mandatory): Calling `wait_for_stop()` on an inner thread does not block and returns a "cannot wait in this context" error.
  - `REQ-API-36` (Recommended): Document inner-thread execution environment destruction and its outcome (diagnostic then terminate) in an "Unsupported Usage" section.
  - `REQ-IO-29`: Document using a parent's runtime objects in a `fork` child in the same section.
  - `REQ-API-26`, `REQ-API-27`, `REQ-IO-24`.

## Options

### How `wait_for_stop` Reports an Error on an Inner Thread

- (A) Change the return type to `VoidResult`.
  - Gains: Satisfies `REQ-API-33` literally. Callers writing `x->wait_for_stop();` still compile.
  - Loses: Consumer classes overriding this function (`pacs_system`'s `tls_server`, `R4-C51`) fail to compile due to mismatched return type, violating the intent of `REQ-API-01` and `REQ-API-03`.
- (B) Keep `void`. On an inner thread, return immediately without waiting and emit a warning log. Add a new virtual function with a default implementation, `try_wait_for_stop() -> VoidResult`, for callers that need the error.
  - Gains: Both existing calls and existing overrides continue to compile. Callers that need the error use the new function.
  - Loses: The `void` overload cannot return an error to the caller, diverging from the wording of `REQ-API-33` (pushed back to requirements).
- (C) Keep `void` and throw an exception on an inner thread. Violates `REQ-API-10` (no exceptions across the boundary). Rejected.
- (D) Keep `void` and abort with an assertion in debug builds.
  - Loses: Any existing code that calls `wait_for_stop` inside a callback (if it exists) would abort in debug builds. The survey does not establish whether such code exists (`R4-C77` does not record the calling thread).

## Decision

### 1. Public Blocking Table (`REQ-API-35`)

Include the following table in the "Blocking Rules" section of the public documentation. The source is ADR-003 Section 2, with compatibility-layer rows added here. An inner thread is any runtime's loop thread, inside any callback, or inside `run_once` / `run_until_idle` (ADR-003 Section 1). All other threads are outer threads.

| Call | Outer Thread | Inner Thread |
|------|--------------|--------------|
| Component `stop()` | Blocks until stop completes | Initiates stop and returns immediately. Returns success (meaning: stop accepted, not completed; Section 4) |
| Last release of component handle (runtime form) | Same as `stop()` | Initiates stop and returns immediately |
| Last release of component handle (legacy form, dedicated execution environment) | Blocks until stop completes and all threads of the dedicated execution environment are joined | Thread of another execution environment: initiates stop, hands off destruction, and returns immediately. Thread of its own execution environment: forbidden; diagnostic then terminate (ADR-041 Section 3) |
| `wait_for_stop()` | Blocks until stop completes | Returns immediately without waiting; warning log (Section 2) |
| `try_wait_for_stop()` (new) | Blocks until stop completes; succeeds | Does not block; returns `wait_in_callback_context` error |
| Runtime `stop()` and last release | Blocks until all components stop and all loop functions return | Initiates stop and returns immediately |
| Execution environment destruction | Stops attached runtimes, then blocks until all threads are joined | Forbidden; diagnostic then terminate |
| Session `close()`, `abort()`, client `close()` (new) | Does not block | Same |
| `send()`, `send_packet()` | Does not block; returns error if limit exceeded (ADR-044) | Same |
| `start()`, facade `create_*` (including auto-start), adoption | Does not block | Same |
| Callback setters, `set_observer` | Does not block | Same |
| `is_running()`, `is_connected()`, `id()`, `connection_count()`, address queries | Does not block | Same |

- State the exact meaning of "does not block" from ADR-003 Section 2 in the public documentation: does not wait for network responses, progress of other threads, or passage of time.
- Update header comments: remove "May block if send queue is full" on `send` (`R2-C115`), and qualify "blocks until shutdown is complete" on `stop` with "when called from an outer thread" (Appendix B-23).
- Migration guidance: consumers that capture `this` in callbacks must call `stop()` from an outer thread before destruction. Once outer-thread `stop()` returns, no new callbacks for that component will start and all in-flight callbacks have finished (`REQ-API-26`). `pacs_system`'s 50ms sleep (`R4-C75`) can be replaced by this rule.

### 2. `wait_for_stop` Uses Option (B): Keep `void` + Add `try_wait_for_stop`

- The declaration `void wait_for_stop()` remains unchanged. When called from an inner thread, it returns immediately without waiting, emits a warning log once per component, and increments a counter.
- Add `VoidResult try_wait_for_stop()` to `i_network_component` as a virtual function with a default implementation:
  - Library implementations: on an outer thread, wait until stop completes and return success; on an inner thread, immediately return `wait_in_callback_context` (ADR-048).
  - Default implementation (for consumer-implemented components): call `wait_for_stop()` and return success.
- Do not halt with an assertion even in debug builds. Rationale: it is unknown whether existing code calls `wait_for_stop` inside a callback. In the legacy implementation, that path was suspected of deadlocking (`R1-C155`(b)); returning immediately is the least harmful behavior for such code in the new implementation.
- Push-back to requirements: split `REQ-API-33` so that "must return an error" applies to `try_wait_for_stop`, while `void wait_for_stop` "returns immediately without blocking and emits a diagnostic log" (`api-compatibility.md` Section 12).

### 3. Unsupported Usage (`REQ-API-36`, X-03)

Include the following in the "Unsupported Usage" section of the public documentation, stating detection status and outcome for each item:

| Usage | Detection | Outcome | Basis |
|-------|-----------|---------|-------|
| Destroying an execution environment from a non-user thread (any runtime's loop thread, inside `run_once`, inside a callback, or inside any execution environment's loop worker, pool worker, reaper thread, or offloaded task) | Detected | Diagnostic then `std::terminate` (F1); debug builds assert first | ADR-009 Section 3-6, ADR-003 Section 1 decision (B) (Core Design Revision 4), `REQ-RT-23` |
| Releasing the last handle of a legacy-form component on a thread of that component's own execution environment (e.g., its own callback), including breaking a reference cycle where a callback holds its own component, or releasing on the driving thread of a caller-driven runtime | Detected | Diagnostic then `std::terminate` (F1) | ADR-041 Section 3, ADR-003 Section 1 decision (C) |
| Two legacy-form components hold each other's handles in callbacks and break the cycle inside their respective callbacks, causing two reaper threads to destroy each other's execution environments | Detected | Diagnostic then `std::terminate` (F3) | ADR-041 Section 3, ADR-009 Section 3-10, ADR-003 Section 1 decision (D) |
| Placing an execution environment or runtime in static storage duration (global or function-local `static`) | Not detected | Undefined (deadlock or use-after-free depending on static destruction order) | ADR-009 Section 3-8 (F2), `REQ-TST-07` |
| Using a parent process's runtime, component, or session objects in a `fork` child after the parent used the runtime | Not detected | Undefined | `REQ-IO-29`, `runtime-architecture.md` Section 15.2 item 15 |
| Using a `span` or view passed to a callback after the callback returns | Not detected | Undefined (freed buffer) | ADR-005 Section 4 |
| Including headers of both legacy `network_system` and the new module in the same translation unit | Detected (compile error) | Build failure | ADR-045 Section 1 |

- Supported but discouraged usage (separate subsection): long blocking operations inside callbacks (synchronous waits, file I/O, waiting for responses from another connection). Other connections on the same loop stall during that time. A synchronous wrapper that waits for connection completion inside a callback (the `R4-C67` pattern) may never complete on that loop because the same loop must process the connection completion. This case is not detected.

### 4. Return Value of `stop()` Called from an Inner Thread (`REQ-API-27`, Handed Off from ADR-003 Section 2)

- Decision: Return success (`ok`), meaning "this call accepted the stop request", not "stop has completed". Completion is confirmed from an outer thread via `try_wait_for_stop()` (or `wait_for_stop()`). The return type `VoidResult` is unchanged (`R2-C06`, `R2-C07`). No warning log or counter is emitted. Rationale: this is a valid call required by `REQ-API-27` and permitted by the headers (`R1-C104` item 3); unlike inner-thread `wait_for_stop` in Section 2, it is not misuse.
- Options:
  - (A) Return success. Gains: stop is actually initiated, so the value reflects reality; callers checking the result do not assume stop failed and retry or take an error path. Loses: code that reads "returned means finished" (relying literally on the server header's "blocks until shutdown is complete", `R1-C104` item 3) is misled.
  - (B) Initiate stop and return context error `wait_in_callback_context`. Gains: "did not wait" is surfaced in the value. Loses: reports a stop that actually happened as an error, classifies a permitted call as `error_kind::local_misuse`, and causes `if (!stop())` error handlers to treat stop as failed.
  - (C) Do not initiate stop and return only a context error. Violates `REQ-API-27`'s verification condition that no new callbacks fire after return. Eliminated.
- Rationale: Option (A). Comparing the damage of both misunderstandings: Option (B)'s misunderstanding ("stop did not happen") triggers retries or error handling. Option (A)'s misunderstanding ("it waited") occurs only in code that destroys resources immediately after calling `stop()` inside a callback assuming shutdown is complete — a path already suspected of deadlocking in the legacy implementation (`R1-C155`(b)), so there is no evidence such code works today.
- Consumer patterns:
  - `pacs_system` does not close sessions inside callbacks; it closes them on a dedicated thread (`R4-C63`) and waits an additional 50ms after server `stop()` (`R4-C106`).
  - `messaging_system` reconnects after disconnect notification on another thread (an executor or detached `std::thread`) by calling `start` again on the same client after a delay without calling `stop` (`R4-C66`, `R4-C108`); it does not call `stop()` inside the disconnect callback. That `stop()` is called only in user-initiated `disconnect()` was read from the reference codebase by the design owner and lies outside the scope of `R4-C108`.
  - Within the surveyed scope, no consumer has been confirmed to call `stop()` inside a callback. Any remaining cases are checked in `PV-50`.
- Difference from legacy implementation: legacy in-callback `stop()` appears to wait for its own `run()` thread to exit (suspected deadlock, `R1-C155`(b)). The new implementation returns success without waiting. Tracked as behavioral change `C-36` (`api-compatibility.md` Section 11.2).
- Header comment: document on `stop()` that "when called from an inner thread, initiates stop and returns success without waiting; success means the stop request was accepted; confirm completion via `try_wait_for_stop()` from an outer thread" — alongside the "when called from an outer thread" note from Section 1.

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-API-35` | Satisfied (table in Section 1; rows match source ADR-003 Section 2) |
| `REQ-API-37` | Satisfied (Section 2: `void wait_for_stop()` on an inner thread returns immediately and emits a diagnostic log) |
| `REQ-API-33` | Tension: satisfied for `try_wait_for_stop`; `wait_for_stop` cannot return an error and diverges from the wording (pushed back to requirements) |
| `REQ-API-36`, `REQ-IO-29` | Satisfied (Section 3) |
| `REQ-API-26` | Satisfied via ADR-003 |
| `REQ-API-27` | Satisfied (ADR-003 Section 2 "returns immediately" and Section 4 return value: success, meaning "stop accepted") |
| `REQ-API-01`, `REQ-API-03` | Satisfied (return type preserved; new function is a virtual function with a default implementation) |
| `REQ-API-10` | Satisfied (no exceptions) |

## Consequences (Obligations and Constraints)

1. A check comparing the public documentation's blocking table against ADR-003 Section 2 (verification of `REQ-API-35`).
2. Tests: verify across three inner-thread contexts (inside a receive callback, inside a task posted to the loop, and inside a callback of another runtime) that `wait_for_stop()` returns within 100ms (provisional value from `REQ-API-33`) and `try_wait_for_stop()` returns the context error.
3. A death test or compile-failure test for every "Detected" row in the Section 3 table.
4. Tests (Section 4): verify that server and client `stop()` called inside connect, receive, error, and disconnect callbacks returns success, and that a subsequent outer-thread `try_wait_for_stop()` returns success after stop completes. Adding the return-value check to the `REQ-API-27` test is handed off to the test plan.

## Cost of Reversal

- Section 2 is high: `try_wait_for_stop` is a new member on a public interface; removing it after the initial release breaks consumer code.
- Sections 1 and 3 are medium: they are public documentation contracts that track changes in their sources (ADR-003, ADR-009).

## Pre-Verification

- `PV-50` Overrides and calling contexts of `wait_for_stop`.
  - What to look for: whether `i_network_component::wait_for_stop` in `784f226` is pure virtual; classes across the 7 consumers that override `wait_for_stop`, and call sites invoking `wait_for_stop` inside callbacks or functions called by callbacks; call sites invoking `stop()` in those same contexts and whether subsequent code assumes stop has completed (resource release, object destruction) (Section 4, Revision 6).
  - Findings that would change the decision:
    - If no consumer overrides `wait_for_stop`, revisit Option (A) (changing the return type to `VoidResult`), which satisfies `REQ-API-33` literally and eliminates the need for `try_wait_for_stop`.
    - If call sites exist inside callbacks, their behavior changes from "suspected deadlock" to "immediate return"; record them per repository in the impact column of behavioral change `B-23`.
    - If code after an in-callback `stop()` assumes shutdown is complete, record it per repository in the impact column of `C-36` and add a migration guide entry. If multiple such sites exist, re-evaluate Options (A) and (B) in Section 4.

## Conditions for Re-Evaluation

- `PV-50` produces any of the findings above.
- Core design changes the inner/outer thread definition (ADR-003 Section 1).
- `thread_system` defines self-thread destruction (ADR-009 `U2`), at which point rows 1 and 2 of Unsupported Usage are revisited.

## Revision History

- Revision 3 (2026-12-06): Aligned with Core Design Revision 4 by expanding the forbidden scope of execution environment destruction in Section 3 to decision (B) and adding F3 (reaper cycle between legacy-form components).
- Revision 4 (2026-12-06): Added the `REQ-API-37` row to the requirements table (decision unchanged from Section 2).
- Revision 5 (2026-12-06): Incorporated second-pass audit `V2-A-08`. Updated the quoted header text verbatim to "blocks until shutdown is complete" (two places, `R1-C155`(b)); meaning unchanged.
- Revision 6 (2026-12-06): Accepted the hand-off from Core Design ADR-003 Section 2 (Revision 5) and added Section 4 (return value of inner-thread `stop()`: success, meaning "stop accepted"). Updated the `stop()` row in Section 1, split `REQ-API-27` from `REQ-API-26` in the requirements table, added Consequence 4, and updated `PV-50` scope and decision-changing findings. Assigned `C-36` (`api-compatibility.md` Section 11.2) for the difference from legacy behavior. Flagged by team lead.
- Revision 7 (2026-12-06): Replaced the `messaging_system` consumer-pattern description in Section 4 with a citation to survey claim `R4-C108`, noting that calling `stop()` only in `disconnect()` is the design owner's reading.
