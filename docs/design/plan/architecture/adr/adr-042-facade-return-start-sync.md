---
doc_id: "NET-ADR-026"
doc_title: "ADR-042 Facade Return Types, Start Rules, and Synchronous Adapter"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-042 Facade Return Types, Start Rules, and Synchronous Adapter

- Status: Proposed (2026-12-06, Revision 2)
- Hard to reverse: Section 1 (return type) is Yes (public API); pre-verification before finalization: `PV-42`. Sections 2 (start rules) and 3 are Medium.
- Related: `../api-compatibility.md` Sections 4 and 6; ADR-040; ADR-041; ADR-049; `runtime-architecture.md` Section 15.2 item 11; Requirements API Decisions 4.2 and 4.3

## Context

- Across the five facades at 784f226, `create_client(const client_config&) const` and `create_server(const server_config&) const` return `Result<shared_ptr<i_protocol_client / i_protocol_server>>` (`R2-C19`, `R4-C38`). `common_system`'s `Result` has no implicit conversion to `T` and no `operator->` (`R4-C38`).
- Three consumers (`database_server`, `common_game_server`, `messaging_system`) use the return value directly as a `shared_ptr`, and are inferred not to compile against 784f226 (`R4-C39`, not built). `dicom_viewer` pinned an older SHA because of this return-type change (`R4-C31`). `pacs_system` uses a `factory_result` shim accepting both forms (`R4-C40`).
- Start timing:
  - At 784f226, the three factories that call `start` inside `create_*` are `tcp_facade::create_client`, `udp_facade::create_client`, and `udp_facade::create_server`. `tcp_facade::create_server` and the WebSocket, HTTP, and QUIC facades do not (`R4-C102`, `R2-C21`).
  - `common_game_server` relies on auto-start for the TCP client and UDP server and omits `start`. Because the connected notification can arrive before an observer is attached, it compensates with `is_connected()` (`R4-C65`).
  - `pacs_system` and `pacs_bridge` call `start` separately after creation (`R4-C65`). The result of calling `start` again on an already-started TCP client has not been verified (`ASM-24`).
- Blocking start: `secure_messaging_client::start()` performs synchronous resolution and connection and then waits up to 10 seconds for the handshake, with no timeout on the preceding synchronous calls (`R2-C17`). By contrast, the plaintext TCP client's `start()` initiates asynchronous connection and returns immediately (same claim).
- Consumers handle waiting for connection completion themselves: `pacs_system`, `pacs_bridge`, `file_trans_system`, and `messaging_system` wrap callback-based async connect into a synchronous `connect()` using `promise/future` or condition variables (`R4-C67`).
- Core design: `start` and connection initiation are non-blocking and report results via callbacks (`REQ-IO-24`, ADR-003 item 2). Any synchronous adapter must be external-thread-only and return an error if called from a loop thread (`runtime-architecture.md` Section 15.2 item 11). Public APIs must not expose asynchronous operations returning blocking futures (ADR-010 Consequences item 2).
- Requirements: `REQ-API-02`, `REQ-API-10`, `REQ-API-11`, `REQ-API-25`, `REQ-API-30`, `REQ-MIG-06`, `REQ-IO-24`.

## Options

### Return Type (Decision 4.2)

#### Option A: Keep `Result<shared_ptr<i_protocol_*>>`
- Gained: Matches 784f226 (baseline, ADR-040). Failure reasons arrive in `error_info` (`REQ-API-10` "report failures via `Result`").
- Lost: The three consumers using `shared_ptr` directly must update their call sites (they already do not match 784f226).

#### Option B: Revert to returning `shared_ptr` with `nullptr` on failure
- Gained: Those three consumers require no changes.
- Lost: Breaks 784f226-based code outside `pacs_system`'s shim (`R4-C40`). Loses failure reasons. Callers omitting `nullptr` checks fail with runtime null dereferences.

#### Option C: Provide both under different names
- Gained: Supports both consumer styles.
- Lost: Only one style can keep the existing `create_client` name, so the other side must rename its calls anyway. Doubles the public surface.

#### Option D: A return type convertible to both forms
Return a type deriving from `common::Result<shared_ptr<T>>` with an implicit conversion to `shared_ptr<T>`.
- Gained: Both call forms compile.
- Lost: Implicitly converting failure to `nullptr` hides errors. Lines like `server_ = create_server(...)` followed by `server_->set_connection_callback` (`R4-C39`) dereference null on creation failure. While it nominally aligns with `REQ-API-11` ("`Result` is the same type as `common::Result`"), its impact on template deduction in shims (`R4-C40`) has not been investigated.

### Start Rules (Decision 4.3)

- Option A: No facade `create_*` auto-starts. Gained: no events before callback registration. Lost: `common_game_server` silently stops connecting (surfaces only at runtime).
- Option B: Keep per-facade behavior as in 784f226 and freeze it in a table. Gained: all current consumer assumptions hold as-is. Lost: auto-starting clients can miss a connected notification before callbacks are attached (same as today, `R4-C65`).
- Option C: Clients auto-start on creation; servers start on `start`. Lost: `common_game_server`, which relies on UDP server auto-start (`R4-C65`), stops receiving.
- Option D: Option B plus "replay of missed connected notifications". If a connection completes while no callback or observer is attached, buffer the notification and deliver it once a callback is attached. Gained: eliminates the race. Lost: can overlap with `common_game_server`'s `is_connected()` workaround (`R4-C65`) and run connection handling twice; whether consumer code tolerates duplicate handling is not in the investigation.

### Synchronous Adapter (Section 15.2 item 11)

- Option A: Do not provide one. Consumers wait on callbacks themselves as they do today (`R4-C67`).
- Option B: Provide an external-thread-only `connect_and_wait(timeout)` that returns a "context error" on internal threads. Lost: adds another blocking public call (X-02 list), while existing consumer wait wrappers remain unchanged, so no consumer code is saved.

## Decision

### 1. Return Type: Option A

- `create_client`/`create_server` return `Result<std::shared_ptr<interfaces::i_protocol_client / i_protocol_server>>`. `Result` is always `kcenon::common::Result` (`REQ-API-11`, ADR-048).
- Overloads accepting a runtime (ADR-041 Section 1) use the same return type.
- Creation functions do not throw exceptions (`REQ-API-10`). Configuration validation failures, unsupported values (`REQ-API-14`), thread creation failures, and startup failures in auto-starting facades are returned as `Result` errors. Connection failures are asynchronous and delivered via callbacks (Section 2).
- Rationale: The baseline (ADR-040) is Option A. Option B loses failure reasons and breaks 784f226-based code. Option D hides errors. Regardless of choice, some consumers must update once (Requirements API Section 4.2). Because the three consumers that need changes are already incompatible with 784f226, following the baseline minimizes additional churn (judgment).
- Migration guide: Include both an example updating `x_ = facade.create_*(cfg);` to `auto r = facade.create_*(cfg); if (r.is_err()) { ... } x_ = r.value();` and `pacs_system`'s shim pattern (`R4-C40`). Exact `Result` accessor names follow the `common_system` version.

### 2. Start Rules: Option B — Freeze Per-Facade 784f226 Behavior in a Table

| Facade | `create_client` | `create_server` |
|--------|-----------------|-----------------|
| `tcp_facade` | Starts inside creation (posts connection initiation) | Does not start; requires `start(port)` |
| `udp_facade` | Starts inside creation | Starts inside creation (starts receiving) |
| `websocket_facade` | Does not start | Does not start |
| `http_facade` | Does not start | Does not start |

- Basis: `R4-C102`, `R2-C21`. Publish this table in public documentation and lock it with tests per facade (`REQ-API-30`).
- Auto-start is non-blocking. The creation function posts connection initiation to the loop and returns; the connection outcome arrives via callback (`REQ-IO-24`). Consequently, a callback attached immediately after creation may miss the connected notification. This race already existed in 784f226 (`R4-C65`). Document it publicly and advise checking `is_connected()`.
- Client states (Revision 1, 2nd Review Judgment J8):
  - Active: connecting or connected, and the connection has not been marked to end.
  - Ended: `stop()` was called, or the connection has been marked to end (`close()`, `abort()`, peer disconnect, error, deadline expiry, or callback exception). A client that was created but never started is also in this state.
  - The state transitions to "Ended" the moment the connection is marked to end, before error and disconnection notifications are dispatched. Therefore, `start` called inside a disconnection notification or from another thread after receiving a disconnection notification both observe "Ended".
- Repeated `start`:
  - Calling `start` again on an Active client with the same host and port is a no-op returning success. With a different target, it returns an "already started" error (ADR-048). Because the in-flight connection is guaranteed to emit either a connected notification or error + disconnection notifications, this is not a "silently do nothing and succeed" path.
  - Calling `start` on an Ended client initiates a new connection regardless of whether `stop()` was called, for either the same or a different target. There is no path where calling `start` on an Ended client silently succeeds without acting.
  - The first notification of the new connection arrives strictly after the previous connection's disconnection notification returns. The client places the new connection on the same loop as the previous connection. Judgment: consumers assume client callbacks arrive one at a time when locking (`R4-C61`, `R4-C64`), and restart must not break that assumption.
  - Basis: `messaging_system`'s reconnection calls `start` again on the same client after a disconnection notification without calling `stop` (`R4-C66`, `R4-C108`). When `auto_reconnect` is enabled and retries remain, observer `on_disconnected` calls `schedule_reconnect()`, which after a delay on an executor task or detached `std::thread` calls `client_->start(config_.host, config_.port)` without `stop` (`R4-C108`). The repeated `start` occurs on another thread rather than inside the disconnection callback (`R4-C108`). That `stop()` is only called from user-initiated `disconnect()` was read directly from the reference source by this design owner and is outside the scope of `R4-C108`. Treating an ended client as "Active" would cause this reconnection to receive success and stall silently waiting for a connected notification.
  - The rule for repeated `start` while Active is provisional: if `ASM-24` verification (`PV-43`) shows 784f226 or pinned SHAs behave differently, align with that behavior. The rule for Ended clients is retained regardless of `PV-43`.
- New API creation functions (requiring a runtime) never auto-start. Users attach callbacks and then call `start`. This is the race-free path.
- Reason Option D was not chosen: replaying notifications could overlap with existing consumer workarounds and invoke connection handling twice, with uninvestigated impact (judgment).

### 3. Synchronous Adapter: Option A (Do Not Provide)

- Rationale: The four consumers that need synchronous connection waiting already implement it themselves (`R4-C67`). Adding an adapter would not eliminate that code, would expand ADR-049's blocking-call table, and would introduce a new context-error failure path when called from loop threads.
- The blocking behavior of `secure_messaging_client::start()` (`R2-C17`) is not carried over; that class is S3 (ADR-040 Section 4). The migration guide provides an example of the `R4-C67` wait pattern (connected callback + `promise`/condition variable + timeout) and notes that waiting must occur only on an external thread (waiting inside a callback stalls the loop, ADR-049).

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-API-02` | Satisfied (names and fields preserved; return type follows baseline) |
| `REQ-API-10`, `REQ-API-11` | Satisfied |
| `REQ-API-30` | Satisfied (Section 2 table and tests) |
| `REQ-API-25` | N/A (server session rule, ADR-043). The client auto-start race remains a tension matching 784f226 |
| `REQ-IO-24` | Satisfied (auto-start is non-blocking; no synchronous adapter) |
| `REQ-MIG-06` | Satisfied (migration guidance in Sections 1 and 3) |
| Direct `shared_ptr` usage by three consumers (`R4-C39`) | Tension. Those call sites must be updated |

## Consequences (Obligations and Constraints)

1. Lock per-facade post-creation auto-start behavior and repeated `start` return values with tests (`REQ-API-30`). Revision 1: test calling `start` with the same target without `stop` on a peer-disconnected client (both inside the disconnection notification and from another thread) to verify a new connected notification arrives and that no notification for the new connection arrives before the prior disconnection notification returns.
2. Include return-type handling examples, the auto-start table, and the synchronous connection-wait example in the migration guide.
3. Document in public documentation that "auto-starting facades may deliver the connected notification before callbacks are attached".

## Cost of Reversal

Section 1 is High (public return type). Section 2 is Medium (changing the behavior table introduces runtime-only behavioral changes). Section 3 is Low (can be added additively later).

## Pre-Verification

- `PV-42` Consumer usage corpus and two return-type header drafts. Compile the corpus against both Option A and Option B header drafts and count lines requiring modification. Also inspect the facade return type at each consumer's pinned SHA (`ASM-21`). Result that changes the decision: if four or more of the five pinned SHAs use `shared_ptr` return types and Option B requires half or fewer modified lines than Option A, revisit Section 1.
- `PV-43` Start rules and repeated `start`. Read the repeated-call paths of `startable_base` and `messaging_client::start_client` in 784f226, test them against the existing implementation, and record return values (`ASM-24`). Also check whether `create_client` auto-starts at the pinned SHAs of `pacs_system` and `pacs_bridge`. Revision 1: also test and record the 784f226 behavior for calling `start` without `stop` on a peer-disconnected client (`messaging_system`'s reconnection path). Result that changes the decision: if repeated `start` while Active returns an error or reconnects, update Section 2's Active-state rule to match. Do not change the Ended-state rule (new connection); if 784f226 did nothing on that path, record it in behavioral change C-04. If pinned SHAs do not auto-start, test whether those consumers' attach-callbacks-then-`start` flow misses connected notifications in the new module, and revisit Option D if it does.

## Revisit Conditions

- When `PV-42` or `PV-43` produces any of the results above.
- When two or more consumers request a library-provided synchronous connect helper (Section 3).

## Revision History

- Revision 1 (2026-12-06): Incorporated 2nd Review V2-A-01 and Judgment J8. Defined client states ("Active", "Ended") in Section 2 and specified that `start` on an Ended client (after stop or disconnection notification) initiates a new connection regardless of whether `stop` was called. The initial draft mentioned only "stopped client", leaving `messaging_system`'s reconnect-without-`stop` path after disconnection unspecified. Original consumer source was read directly by this owner. Added this path to Consequences item 1 and `PV-43`.
- Revision 2 (2026-12-06): Replaced the direct source reading in Section 2's basis with citation to investigation claim `R4-C108` (registered by the main session). Retained the observation that `stop()` is only called in `disconnect()` as the design owner's reading since it lies outside `R4-C108`.
