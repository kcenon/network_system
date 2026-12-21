---
doc_id: "NET-ADR-027"
doc_title: "ADR-043 Public Callback Contract: Threading and Ordering, Setters, Per-Session Callbacks and Session Types, Exceptions, and Disconnection Notifications on Stop"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-043 Public Callback Contract: Threading and Ordering, Setters, Per-Session Callbacks and Session Types, Exceptions, and Disconnection Notifications on Stop

- Status: Proposed (2026-12-06, Revision 6)
- Hard to reverse: Section 3 (session types and `i_session` members) is Yes (public type shape); pre-verification: `PV-48`. Section 6 (disconnection notifications on stop) is Medium; pre-verification: `PV-40`.
- Related: `../api-compatibility.md` Section 7; `runtime-architecture.md` Sections 3.3 and 15.2 items 4–6; ADR-002; ADR-003 items 4-7 and 7; ADR-009 item 5; ADR-010; Requirements API Decision 4.4

## Context

- Existing header callback contracts (`R1-C104`):
  - Callbacks may be invoked on I/O threads; server receive callbacks for different sessions may run concurrently (item 4).
  - `callback_adapter` states "Setting callbacks should be done before starting the client" (item 4).
  - There is no documented contract for per-session serialization, ordering across callbacks, calling `send` inside callbacks, or reentrancy (item 6).
  - `i_client.h` states that `stop` "triggers disconnected callback". `i_protocol_client.h` and `i_protocol_server.h` do not mention disconnection notifications for `stop` (item 3). `i_client` is a layer unused by consumers (Requirements API Section 2.0, `R4-C32`).
- Existing implementation: Callbacks run from completion handlers on the `io_context::run()` thread (`R1-C105`). Each component has one `run()` thread (`R1-C92`). Server stop calls `stop_session()` on each session (`R1-C108` Step 2). Client connection callbacks check `is_stop_initiated()` and abort (`R1-C109`). Whether `stop_session()` invokes disconnection callbacks is not recorded in the investigation.
- Consumer usage:
  - Consumers assume callbacks run on library-owned threads and perform their own locking (`R4-C61`, `R4-C64`).
  - Consumers replace session receive/error callbacks inside the connection callback, assuming no data reaches the old callback because the first read has not completed (`R4-C61`, `R4-C62`).
  - `pacs_system`, `database_server`, and `common_game_server` use the four server callbacks (`set_connection_callback`, `set_disconnection_callback`, `set_receive_callback`, `set_error_callback`) (`R4-C44`).
  - `pacs_system` downcasts `i_session` via `dynamic_pointer_cast<messaging_session>` to replace session callbacks, silently skipping replacement if the cast fails (`R4-C96`). `dicom_session` is a `std::variant` of `messaging_session`, `secure_session`, and `i_session` (`R4-C80`), and defines a `network_system::session::messaging_session` alias in its own header (`R4-C47`). `pacs_system` also implements `i_protocol_server` and `i_session` itself (`R4-C51`).
  - `file_trans_system` uses `messaging_session`'s `send`, `close`, `set_receive_callback`, and `set_disconnection_callback` (`R4-C97`). `pacs_bridge` uses `set_receive_callback`, `set_disconnection_callback`, `set_error_callback`, etc. (`R4-C98`).
  - `pacs_system` shutdown sequence: stop and delete handlers -> join closing thread -> `server_->stop()` -> 50ms sleep -> set server callbacks to `nullptr` (`R4-C75`). Callbacks capture `this` and assume "no session callbacks run after `stop()`" (`R4-C106`). Rejected or shutdown-time connections perform their own cleanup (`R4-C76`).
  - `messaging_system` maintains its own reconnection loop (`R4-C66`), triggered from disconnection notifications (`R4-C108`, replacing Revision 4's direct source reading in Revision 6). When `auto_reconnect` is enabled and retries remain, observer `on_disconnected` calls `schedule_reconnect()`, which after a delay on an executor task or detached `std::thread` calls `client_->start(config_.host, config_.port)` without `stop` (`R4-C108`). The repeated `start` occurs on another thread rather than inside the disconnection callback (`R4-C108`). That `stop()` is only called from user-initiated `disconnect()` was read directly from the reference source by this design owner and is outside the scope of `R4-C108`. Thus this consumer's reconnection starts from disconnection notifications (ADR-042 Section 2 "Ended" state and restart rules).
- At 784f226, `i_session` has only four members (`id`, `is_connected`, `send`, `close`) and no callback setters (`R2-C08`). Callback types: server `connection_callback_t = function<void(shared_ptr<i_session>)>`, `disconnection_callback_t = function<void(string_view)>`, `receive_callback_t = function<void(string_view, const vector<uint8_t>&)>`, `error_callback_t = function<void(string_view, error_code)>` (`R2-C07`); client `receive_callback_t = function<void(const vector<uint8_t>&)>`, `connected_callback_t`, `disconnected_callback_t = function<void()>`, `error_callback_t = function<void(error_code)>` (`R2-C06`). Observer `on_receive` accepts `span<const uint8_t>` (`R2-C09`). Setters return `void` (`R2-C06`).
- Core design decisions (Section 15.2 items 4–6):
  - Callbacks for a connection are invoked serially on that connection's loop thread. Connected precedes the first receive; disconnected is last. Callbacks of different connections run concurrently when N >= 2.
  - Setters are safe to call at any time and take effect for events dispatched after the setter returns. Receive callbacks installed inside the connection callback receive from the very first byte (`runtime-architecture.md` Section 3.3).
  - Callback exception policy follows ADR-009 item 5.
  - Whether `stop` emits disconnection notifications is decided by the API design; the core previously documented a two-stage gate supporting both options (ADR-003 item 4-7).
- Requirements: `REQ-API-01`, `REQ-API-03`, `REQ-API-06`, `REQ-API-07`, `REQ-API-22`–`REQ-API-29`, `REQ-API-31`, `REQ-API-32`, `REQ-RT-02`, `REQ-RT-06`, `REQ-RT-07`, `REQ-RT-10`, `REQ-RT-15`.

## Options

### Per-Session Callback Mechanism and Session Types (Decision 4.4)

- Option A: Add virtual setters with default implementations to `i_session`.
  - Gained: Registers per-session callbacks purely through the public interface (`REQ-API-07`). Consumer-implemented `i_session` classes still compile (`REQ-API-03`).
  - Lost: On consumer-implemented sessions (`pacs_system`'s `tls_session`), setters hit the default implementation. If the default is a silent no-op, it reproduces the silent missed-replacement hazard of `R4-C96`.
- Option B: Introduce a separate public event interface (e.g., `i_session_events`) obtained via cast.
  - Lost: Still requires a cast, preserving the silent failure pattern of `R4-C96`.
- Option C: Preserve the concrete type `messaging_session` name and castability.
  - Gained: `pacs_system`'s cast, `variant`, and alias compile and work without changes.
  - Lost: Keeps a concrete type in the public contract; every session handed out by a plaintext TCP server must have that dynamic type (`REQ-API-06`).
- Option A and Option C can be combined.

### Disconnection Notifications on Stop

- Option A: Emit them. Component `stop()` invokes the disconnection notification once per session (or for the client's connection) before completing (ADR-003 item 4-7 "emit" branch).
  - Gained: Consumer cleanup that runs only in disconnection callbacks still executes on stop. `REQ-API-24` ("disconnection notification is last") holds without exception.
  - Lost: User code runs during `stop()`. Consumers like `pacs_system` that tear down handlers before calling `stop()` (`R4-C75`) would access torn-down state. Deadlock occurs if the disconnection callback acquires a user lock held by the thread calling `stop()` (ADR-003 item 4-7). Consumers whose disconnection callback starts reconnection would trigger reconnection on `stop()`. For `stop()` from an internal thread, `REQ-RT-10` must be read as "after stop completes". In caller-driven mode, notifications and completion are deferred to the next drive cycle.
- Option B: Do not emit them (ADR-003 item 4-7 "suppress" branch).
  - Gained: No user code runs inside `stop()`. `REQ-RT-10` holds verbatim. No deadlock path.
  - Lost: Consumers relying solely on disconnection callbacks for cleanup must perform that cleanup explicitly on stop. `REQ-API-24` requires an exception clause.
- Option C: Make it configurable via component options (with one of the two as default).
  - Lost: Adds a configuration knob and doubles the test surface while still requiring a default choice.

## Decision

### 1. Callback Threading and Ordering (Public Contract)

Document the following in public header comments and public documentation, filling the gaps noted in `R1-C104` item 6:

1. Callbacks for a single connection (session or client connection) are invoked only on that connection's assigned loop thread and execute one at a time (`REQ-RT-02`, `REQ-API-24`).
2. Per-connection ordering: connected notification -> receive notifications (in read order, `REQ-RT-03`) -> disconnection notification. An error notification arrives at most once immediately before the disconnection notification. No notifications for that connection arrive after the disconnection notification. For connections ended by stop, see Section 6.
3. Callbacks for different connections may run concurrently. In the runtime form (ADR-041) with one loop (default N=1), all connection callbacks on the same runtime are serialized. In the legacy form, each component has its own loop, so callbacks of different components run concurrently.
4. Public methods never invoke a user callback on the calling thread before returning (`REQ-API-23`). Notifications triggered by public methods called inside a callback are delivered after the current callback returns (`REQ-RT-06`).
5. Calling `send`, `close`, setters, or component `stop()` inside callbacks is permitted. Blocking rules follow ADR-049.
6. A `span` passed to a receive callback is valid only until the callback returns (ADR-005 item 4). For legacy callback types taking `vector` (`R2-C06`, `R2-C07`), the public API layer copies the data before invoking them (ADR-005 Consequences item 2).
7. For TLS connections, the connected notification fires once after the handshake and certificate verification succeed. If the handshake or verification fails, no connected notification fires; instead, one error notification (in category `network.tls`, including `handshake_timeout` on timeout) and one disconnection notification fire (TLS Design Sections 16 item 8, 19.5 item 3). WebSocket follows the same rule after upgrade response validation (rejection is `network.websocket` `handshake_rejected`; response wait expiry is `network.websocket` `timeout`). Each layer has a single error category (ADR-048 Section 1).
8. The disconnection notification alone does not convey a disconnect reason (legacy callback types carry no parameter). For non-graceful termination, the immediately preceding error notification carries the reason (ADR-048 Section 4).
9. (Revision 4) Calling `start` on the same client inside a disconnection notification or from another thread after receiving it is permitted. The client is already in the "Ended" state and starts a new connection; the first notification of the new connection arrives only after the current disconnection notification returns (ADR-042 Section 2).

### 2. Setter Semantics

- All callback setters and `set_observer` may be called at any time from any thread (`REQ-API-22`, `REQ-RT-07`).
- The new callback receives events dispatched after the setter returns. Any callback already executing finishes with the previous callable.
- Replacing per-session callbacks (Section 3) inside the server's connection callback guarantees the new callback receives from the session's very first received byte (`REQ-API-25`). Basis: receive notifications for a connection do not begin until the connection callback returns (`runtime-architecture.md` Section 3.3).
- Update `callback_adapter`'s comment ("Setting callbacks should be done before starting the client") to reflect these rules (`runtime-architecture.md` Section 15.2 item 5). Because this relaxes a constraint, existing code is unaffected.
- Passing `nullptr` (empty callable) discards events of that kind. Stored callables are released when the session ends or the component stops (`REQ-API-29`, ADR-003 item 3-4).
- Precedence when both an observer and individual callbacks are registered follows the 784f226 `i_protocol_client` implementation, to be extracted in `PV-48`. Provisional rule until extraction: for each event kind, only the most recently registered handler runs (`set_observer` counts as registering all four kinds).

### 3. Per-Session Callbacks and Session Types: Option A + Option C

**Option A: Add virtual functions with default implementations to `i_session`.**

| Member (provisional name) | Meaning | Default Implementation (consumer-implemented sessions) |
|---------------------------|---------|--------------------------------------------------------|
| `set_receive_callback(f)` | Session receive callback; signature matches 784f226 `messaging_session` (extracted in `PV-48`) | "Unsupported" error (ADR-048) |
| `set_error_callback(f)` | Session error callback; same as above | Same |
| `set_disconnection_callback(f)` | Session disconnection callback; same as above | Same |
| `set_receive_view_callback(f)` | Zero-copy receive callback taking `span<const uint8_t>` (new name) | Same |
| `set_writability_callback(f)` | Send watermark notification (ADR-044) | Same |
| `abort()` | Immediate termination (ADR-003 item 6) | Calls `close()` |
| `pause_receive()`, `resume_receive()` | Pause/resume receiving (ADR-006 item 3) | "Unsupported" error |

- Setters return `VoidResult`. Judgment: if the default implementation silently did nothing, the missed-replacement bug of `R4-C96` would recur. Returning an error lets callers inspecting the result detect it, while existing statements ignoring the return value (`ms->set_receive_callback(f);`) still compile unchanged.
- Each session has a single receive callback slot: whichever of `set_receive_callback` or `set_receive_view_callback` was registered last receives events. Do not overload the same name for both signatures. Judgment: a lambda taking `span` can also be invoked with `vector`, making overloads ambiguous.
- Relationship between per-session callbacks and server callbacks: for any event kind where a per-session callback is installed, only the per-session callback runs for that session; for kinds without one, the server callback runs (with the session ID). Judgment: `pacs_system` replaces session callbacks inside the connection callback to reroute events (`R4-C62`, `R4-C96`); invoking both would duplicate delivery.

**Option C: Retain `kcenon::network::session::messaging_session` (S2, deprecated).**

- Every session passed to a plaintext TCP server's connection callback has dynamic type `messaging_session` (`REQ-API-06`). `messaging_session` inherits from `i_session` and implements the table above.
- Retained members are limited to those used by consumers (`R4-C96`–`R4-C98`): `send`, `send_packet`, `close`, `stop_session`, `is_stopped`, `set_receive_callback`, `set_error_callback`, `set_disconnection_callback`, `id`, `is_connected`. `send_packet` and `stop_session` behave identically to `send` and `close`, respectively. Setters return `VoidResult` (per the judgment above).
- Excluded members: constructors accepting an asio socket (`R2-C04`, `R4-C48`, ADR-047) and `start_session` (external-socket path only, ADR-047). No public constructor is exposed, so users cannot instantiate this type directly.
- Header path matches the baseline (`kcenon/network/detail/session/messaging_session.h`, `R4-C95`), included by `session/session.h`. The header does not include asio (`REQ-API-04`).
- Mark the class `[[deprecated]]` with a message pointing to `i_session` setters. Because `pacs_system` suppresses deprecation warnings (`R4-C45`), also publish a changelog entry (`REQ-MIG-11`).
- Other session types:
  - Server sessions for other protocols (WebSocket, etc.) were already distinct internal types in the baseline (`R2-C12`). No public concrete names are exposed; per-session callbacks use `i_session` setters.
  - Whether `secure_session` is named depends on whether the new module provides a TLS server; handed off for alignment with the TLS design (`api-compatibility.md` Section 14). If provided, it follows `REQ-API-06` (dynamic type of TLS server sessions); otherwise it is not defined.
  - `quic_session` is not defined (ADR-025, S3).

Rationale:
- Option A is the only path satisfying `REQ-API-07` (mandatory: per-session callbacks via public interface alone). Option B keeps casts.
- Option C keeps the cast, `variant`, and alias code of mandatory-dependency consumer `pacs_system` (`R4-C96`, `R4-C80`, `R4-C47`) working without edits. This type resided in the baseline's public include tree (ADR-040 Section 5).
- The alternative (removing the name) also satisfies `REQ-API-06` (surfacing as a compile error), but was not chosen (judgment): `pacs_system` manages this module as SOUP (`R4-C104`), so minimizing consumer code changes reduces its change-control burden. Retaining it costs only a thin 10-member class and one dynamic-type rule.

### 4. Callback Exceptions (Public Contract of ADR-009 item 5)

Document the following in public documentation:
- All exceptions thrown by user callbacks are caught by the library and never escape the thread (`REQ-RT-15`).
- Default policy: if a connection callback (receive, connected, writability) throws, that connection is terminated immediately, followed by one error callback with a "callback exception" error (ADR-048) and one disconnection notification. Exceptions thrown from error or disconnection callbacks trigger no further notifications. If a server's connection callback throws, only that session is closed and the server continues accepting.
- A callback exception handler in runtime options (ADR-041 Section 1, `REQ-API-32`) allows choosing between "keep connection" and "close connection". To terminate the process, the handler calls `std::terminate`.
- The legacy form (dedicated execution environment) has no parameter for a handler and uses the default policy. Consumers needing a custom handler migrate to the runtime form.
- Existing headers specified no exception rules (Requirements API Section 5.1); this is therefore a new contract listed in the behavioral change list.

### 5. Component-Level Callbacks

- The four server callbacks, four client callbacks, and observer types/names remain unchanged (S0, `R2-C06`, `R2-C07`, `R2-C09`).
- The first parameter of the server's disconnection callback (`function<void(string_view)>`) and error callback is the session ID, which is unique within the server for the session's lifetime.

### 6. Disconnection Notifications on Stop: Option B (Do Not Emit)

- Connections ended by component `stop()` (server or client) or execution environment destruction do not receive disconnection notifications (server `disconnection_callback`, per-session disconnection callback, client `disconnected_callback`, or observer `on_disconnected`) or error notifications. In ADR-003 item 4-2, the gate transitions directly to "closed".
- Connections ended by session `close()`, `abort()`, client `close()` (ADR-044 Section 4), peer disconnect, error, deadline expiry, or callback exception receive exactly one disconnection notification (ADR-003 item 6).
- Rationale:
  - Whether the existing implementation emits disconnection notifications on stop has not been verified: only that server stop calls `stop_session()` per session (`R1-C108`) and client connection callbacks abort upon seeing stop initiated (`R1-C109`). The header comment mentioning disconnection notifications appears only in `i_client`, which no consumer uses (`R1-C104` item 3). Thus there is no established baseline behavior to preserve.
  - Consumer evidence favors Option B: `pacs_system` assumes no session callbacks run after stop so callbacks can capture `this` (`R4-C106`), deletes handlers before calling `stop()` (`R4-C75`), and cleans up shutdown-time connections itself (`R4-C76`). Running disconnection callbacks during `stop()` would cause it to look up deleted handlers (judgment).
  - Option B invokes no user code inside `stop()`, avoiding user-lock deadlocks, satisfying `REQ-RT-10` verbatim, and avoiding caller-driven mode deferral (ADR-003 item 4-7).
  - Option C doubles the test surface without solving the default-choice problem. If `PV-40` proves Option A is needed, switch the behavior then. Note that the core only implemented the non-emitting path (Core design Revision 4), so switching would require adding notification dispatch and caller-driven deferral to the core as well as updating the API layer and docs.
- `stop()` does not send a TLS `close_notify` (TLS Design Section 16 item 9); the peer sees an abrupt closure.
- Public documentation: "Connections ended by `stop()` do not receive disconnection notifications. If final sends, `close_notify`, or disconnection notifications are required, call `close()`, wait for the disconnection notification, and then call `stop()`" (`runtime-architecture.md` Section 15.2 item 10).
- Feedback to requirements: add "Connections ended by component stop or execution environment destruction do not receive disconnection notifications" to `REQ-API-24`'s requirement that disconnection notifications arrive last (`runtime-architecture.md` Section 14.1 item 3).

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-API-01` | Satisfied. All added members are virtual functions with default implementations |
| `REQ-API-03` | Satisfied (no pure virtuals). `pacs_system`'s `tls_session` compiles as-is |
| `REQ-API-06` | Satisfied (name retained and dynamic type rule upheld) |
| `REQ-API-07` | Satisfied (`i_session` setters) |
| `REQ-API-22`, `REQ-API-23` | Satisfied (Section 2, Section 1 item 4) |
| `REQ-API-24` | Tension until the Section 6 exception clause is added; Satisfied once updated |
| `REQ-API-25` | Satisfied (Section 2) |
| `REQ-API-26`, `REQ-API-27`, `REQ-API-28` | Satisfied via ADR-003 |
| `REQ-API-29` | Satisfied (Section 2) |
| `REQ-RT-10` | Satisfied (holds verbatim because no notifications are emitted on stop) |
| `REQ-RT-15`, `REQ-API-31` | Satisfied (Section 4) |
| `REQ-API-32` | Tension: runtime form is satisfied, but legacy form has no handler slot; consumers needing a handler migrate to the runtime form |
| Silent failure in `R4-C96` | Tension (mitigated by setters returning an error, but remains when callers discard the return value) |

## Consequences (Obligations and Constraints)

1. Document Sections 1 and 2 in public header comments. Verification: every callback setter in interface headers specifies threading, ordering, and effective-time rules.
2. Add tests for `messaging_session` dynamic type (`REQ-API-06`) and setter replacement (`REQ-API-25`).
3. Add a test verifying that new setters return "unsupported" on a consumer-implemented `i_session` (test derived class matching `REQ-API-03`).
4. Add tests verifying 0 disconnection notifications after `stop()` and exactly 1 disconnection notification after `close()`.
5. Publish the Section 4 exception policy and Section 6 stop rule in public documentation and record them in the behavioral change list (`api-compatibility.md` Section 11).

## Cost of Reversal

- Section 3 is High: added `i_session` members and `messaging_session`'s dynamic type rule form a public contract that consumers rely on.
- Section 6 is Medium to High: the core implemented only the non-emitting stop path (Core design Revision 4). If `PV-40` overturns this, notification dispatch and caller-driven deferral must be added to the core. Because changing this later would be an invisible runtime behavioral break, finalize it via `PV-40` before the first release.
- Sections 1, 2, and 4 are Medium (public documentation contracts).

## Pre-Verification

- `PV-40` Disconnection notifications on stop.
  - What to read: In 784f226, check whether `messaging_session::stop_session`, `messaging_server::do_stop_impl` Step 2 (`R1-C108`), `messaging_client::do_stop_impl` (`R1-C109`), `tcp_server_adapter::stop`, and client adapter `stop` invoke disconnection callbacks or observer `on_disconnected`. Check the same paths in consumers' pinned SHAs.
  - What to run: Against 784f226, establish 3 connections to a server, call `stop()`, and count server and session disconnection callback invocations. Also count client disconnection callback invocations on client `stop()`.
  - What to read (consumers): Inspect disconnection callback bodies in `pacs_system` (`dicom_server_v2.cpp:184-204`), `database_server` (`gateway_server.cpp:71-92`), `common_game_server` (`game_network_manager.cpp`), `messaging_system` (relationship between observer `on_disconnected` and `schedule_reconnect`), `file_trans_system`, and `pacs_bridge`.
  - Result that changes the decision: If the existing implementation emits disconnection callbacks on stop and at least one consumer relies on cleanup performed exclusively in disconnection callbacks (map erasure, resource release) without repeating it after stop, switch Section 6 to Option A and handle the `REQ-RT-10` wording adjustment and caller-driven deferral (ADR-003 item 4-7) together. Conversely, if any consumer starts reconnection from its disconnection callback, confirm Option B.
  - (Revision 5) Second check item — observer `on_disconnected` reason string (ADR-050 Section 5, C-35): read the WebSocket and TCP client adapter paths in 784f226 to see what populates that `optional<string_view>` (peer's WebSocket Close reason phrase, a library string, or empty), and test with a peer sending a Close frame containing a reason phrase to record the actual value. Search all 7 consumers for receivers of this string and how it is used (logging, UI display, parsing, branching). Result that changes the decision: if the legacy implementation passed the peer's Close reason and any consumer uses it beyond logging (UI display, parsing, branching), update ADR-050 Section 5 to pass the Close reason after text-field sanitization (ADR-012 item 6 length cap and `\xHH` escaping). If not passed or unused, close C-35 as "no change" or "no consumer uses it".
- `PV-48` Session types and setter signatures.
  - What to read: Exact signatures and return types of `messaging_session::set_receive_callback`, `set_error_callback`, and `set_disconnection_callback` in 784f226, plus observer vs. individual callback precedence in `i_protocol_client` implementations.
  - What to prototype: Test code porting `pacs_system`'s `route_session_events` (`dicom_server_v2.cpp:609-638`) and `dicom_session` constructor path. Run the `REQ-API-25` test via both the cast path and the `i_session` setter path, and count modified lines for each.
  - Result that changes the decision: If 784f226 setter signatures cannot be matched by changing only the return type (e.g., templates or differing parameters), revise Section 3's "same signature" rule. If the cast path fails `REQ-API-25`, retaining `messaging_session` loses its justification and the name should be removed instead.

## Revisit Conditions

- When `PV-40` or `PV-48` produces any of the results above.
- When the TLS design decides to provide a TLS server facade (`secure_session` naming).
- When `pacs_system` migrates to `i_session` setters and no consumers remain using `messaging_session` (S2 -> S3).

## Revision History

- Revision 1 (2026-12-06): Added Section 1 items 7–8 (TLS connected timing, disconnect reason) and the `stop()` `close_notify` note to align with TLS/Protocol Design Section 16 items 8–9.
- Revision 2 (2026-12-06): Updated Section 1 item 7 error value notation to align with TLS Design Section 19.5 (handshake timeout is in `network.tls`; WebSocket response wait expiry is `network.websocket` `timeout`).
- Revision 3 (2026-12-06): Aligned with Core design Revision 4 by revising the "core supports both" statements in Section 6 and Cost of Reversal; the core implemented only the non-emitting path on stop.
- Revision 4 (2026-12-06): Incorporated 2nd Review V2-A-01 and Judgment J8. Added the consumer source reading (reconnection starts from disconnection notifications and calls `start` without `stop`) after "not in the investigation" in Context, and added Section 1 item 9 (`start` inside or after disconnection notifications). This consumer matches `PV-40`'s "consumer whose disconnection callback starts reconnection"; because it calls `stop()` on user disconnect and suppresses reconnection, it does not conflict with Section 6 Option B. The remainder of `PV-40` (cleanup relying solely on disconnection callbacks on stop) remains.
- Revision 5 (2026-12-06): Added a second check item to `PV-40` (what the legacy implementation puts in observer `on_disconnected`'s reason string and how consumers use it) for ADR-050 Section 5 and C-35, reusing the same reading of 784f226 disconnect paths and `messaging_system`'s `on_disconnected` without adding a new PV.
- Revision 6 (2026-12-06): Replaced the `messaging_system` reconnection description in Context with citation to investigation claim `R4-C108` (registered by the main session) and removed "not in the investigation" / "not yet an investigation claim". Retained the note that `stop()` is only called in `disconnect()` as the design owner's reading since it lies outside `R4-C108`.
