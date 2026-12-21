---
doc_id: "NET-ADR-032"
doc_title: "ADR-048 Error Value System: `std::error_code` in Callbacks and Error Codes in `Result`"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-048 Error Value System: `std::error_code` in Callbacks and Error Codes in `Result`

- Status: Proposed (2026-12-06, Revision 5)
- Hard to reverse: Yes (public error categories and values are used by consumers for comparisons). Requires pre-verification `PV-49` and constant assignment by the `common_system` maintainer before finalization
- Related: `../api-compatibility.md` Section 16; `runtime-architecture.md` Section 9.2, Section 15.2 items 2, 7(b), and 16; ADR-022 Section 8 (TLS error values); ADR-041, ADR-044, ADR-049

## Context

- The public contract has two error paths:
  - Synchronous calls (`create_*`, `start`, `stop`, `send`, setters) return `error_info` inside `Result`/`VoidResult`. `error_info` has four fields: `int code`, `message`, `module`, and `details` (`R3-C80`; a claim outside the first-pass audit sample, confirmed in second-pass audit `V2-A-11` against the `common_system` source to have those exact four fields).
  - Asynchronous events (connection failure, read/write error, deadline expiration) arrive as `std::error_code` in the error callback (`R2-C06`, `R2-C07`).
- Requirements:
  - `REQ-API-12`: The callback error type is `std::error_code`, and `message()` is never an empty string.
  - `REQ-API-13`: `Result` error codes use only named constants from the `common_system` error code table, and are never used for situations whose meaning differs from the table.
  - `REQ-API-19`: Send saturation errors are distinguished from "connection closed".
  - `REQ-API-31`: "Callback exception" is distinguished from other errors. `REQ-API-33`: "Cannot wait in this context" is also distinguished.
  - `REQ-RT-25`: Results after execution environment destruction (creation and `start` return "execution environment shut down", session `send` returns "connection closed", stop-family calls succeed).
- `common_system` error codes (`R3-C84`, `R3-C85`):
  - Range: `-600` to `-699` is allocated to `network_system`.
  - Network constants (`namespace network_system`): `connection_failed` -600, `connection_refused` -601, `connection_timeout` -602, `connection_closed` -603, `session_not_found` -620, `session_expired` -621, `invalid_session` -622, `send_failed` -640, `receive_failed` -641, `message_too_large` -642, `server_not_started` -660, `server_already_running` -661, `bind_failed` -662.
  - Common constants: `invalid_argument` -1, `not_found` -2, `permission_denied` -3, `timeout` -4, `cancelled` -5, `not_initialized` -6, `already_exists` -7, `out_of_memory` -8, `io_error` -9, `network_error` -10, `internal_error` -99.
  - `common_system` also provides category objects `error_category` and `typed_error_code` (`R3-C85`).
- The table lacks constants for send queue full, context error, execution environment shut down, and operation not supported (`runtime-architecture.md` Section 15.2 item 2).
- The existing implementation rejects `use_ssl` in the TCP facade with `-6` (`R2-C21`, `R4-C72`). In the common table, `-6` is `not_initialized` — an example of using a code contrary to its documented meaning.
- Consumer error usage: consumers call `ec.message()` in error callbacks (`R4-C46`). It is an assumption (`ASM-22`) that consumers do not compare against specific values or categories (such as asio constants).
- Runtime error kinds (`runtime-architecture.md` Section 15.2 item 16; the authoritative list lives in `api-compatibility.md` Section 16.1, and the following is a summary as of Revision 4): execution environment shut down, connection refused, resolution failure (name not found, temporary failure), connection timeout, read idle, write stall, total idle, close-wait timeout (plaintext connections only), connection reset, connection closed, send queue full, cancelled, callback exception, resource exhaustion, adopted connection count limit exceeded, not supported, control output limit exceeded. Handshake timeout is a TLS-layer value (Section 4). Context error exists only on synchronous return (Section 1-1). Values added by the TLS design (ADR-022 Section 8): no trust anchors, no expected name, verification failed, hostname mismatch, no peer certificate, version negotiation failed, TLS library version mismatch.

## Options

### `std::error_code` in Callbacks

- (A) Pass platform errors directly (`std::system_category`). Gains: the original OS value is visible. Loses: the same event produces different values and messages per platform, and library-specific events (callback exception, saturation, deadline kinds) cannot be represented.
- (B) Provide a library-owned category with platform-independent values, and map equivalents to standard `std::errc` via `default_error_condition`. Gains: platform-independent comparison, representation of library-specific events, and compatibility with code comparing against standard conditions. Loses: the original OS value is not visible in the callback.
- (C) Use `common_system`'s `typed_error_code` in callbacks as well. Incompatible with `REQ-API-12` (`std::error_code`). Rejected.

### Error Codes in `Result`

- (A) Use only existing constants and map to the closest one. Mapping saturation to `send_failed` (-640) distinguishes it from "connection closed", but the name diverges from the meaning. There is no matching constant at all for context errors. Conflicts with `REQ-API-13`.
- (B) Request new constants in the `-600` range from `common_system`. The initial release depends on that release of `common_system`.
- (C) Put distinguishing details in `error_info.details` or `module` while leaving `code` generic. Consumers that branch on `code` cannot distinguish them.

## Decision

### 1. Callback Errors Use Option (B): One Dedicated Category per Layer (Revision 1: aligned with Core Design Revision 3)

- Core Design Revision 3 specifies that the runtime passes TLS and protocol error values to the error callback without interpreting them (`runtime-architecture.md` Section 9.2). The earlier draft's "put TLS values in the same category" is withdrawn.
- Categories and the targets where they are defined (Revision 2, ADR-046 Section 2):

| Category Name (Provisional) | Enum | Defining Target | Values |
|-----------------------------|------|-----------------|--------|
| `network.runtime` | `kcenon::network::errc` | `kcenon::network` | Runtime values (`api-compatibility.md` Section 16.1) |
| `network.tls` | `kcenon::network::tls_errc` | `kcenon::network_tls` | TLS design Section 4.6 |
| `network.http1` | `kcenon::network::http1_errc` | `kcenon::network_http` | TLS design Section 8.5 |
| `network.websocket` | `kcenon::network::websocket_errc` | `kcenon::network_ws` | TLS design Section 8.5 |

- The category names were fixed by the team lead (provisional; frozen in the initial release). Post-decision protocols will add `network.<protocol>`. Value names match TLS design Sections 4.6 and 8.5 (no prefix).
- Rationale: Having one category per layer is required because (1) the runtime does not interpret TLS/protocol values (Core Design Revision 3), and (2) placing TLS value definitions in the core target would couple `kcenon::network` (which does not depend on OpenSSL) to the TLS layer's value list. The TLS design adopted this structure (Section 19.5). No consumer code comparing categories has been observed (`ASM-22`); consumers use `message()` (`R4-C46`).
- Runtime category: `kcenon::network::network_category()`, enum `kcenon::network::errc` (provisional names). Other categories expose functions of the same shape (`tls_category()`, etc.). Specializing `std::is_error_code_enum` allows direct construction of `std::error_code`.
- Values are non-zero positive integers and platform-independent. The value list is in `api-compatibility.md` Section 16. Numeric values are frozen in the initial release and are thereafter append-only (never changed). Other categories follow the same rule.
- `default_error_condition`: returns the equivalent `std::errc` when one exists — e.g., connection refused -> `std::errc::connection_refused`, connection timeout -> `std::errc::timed_out`, connection reset -> `std::errc::connection_reset`, cancelled -> `std::errc::operation_canceled`. Otherwise, returns a condition in its own category.
- For cross-layer comparison, define a public condition enum `kcenon::network::error_kind` (provisional names: `timeout`, `peer_closed_abnormally`, `security_failure`, `protocol_violation`, `resource_limit`, `local_misuse`, plus `connect_failed`, `cancelled`, `internal_error` added in Revision 4). Each category's `equivalent` maps its values to this condition. Layer-category mappings are in TLS design Section 19.5 item 2, and runtime-category mappings are in `api-compatibility.md` Section 16.1. Every value in every category has exactly one `error_kind` mapping (Revision 4, Section 1-1 item 2). Synchronous-only names are not category values and therefore have no mapping.
- Three added conditions (Revision 4). Rationale: several runtime-category values did not fit the original six. `connect_failed` covers inability to establish a connection (connection refused and both resolution failures). `cancelled` covers operations terminated by the application or execution environment (`operation_cancelled` from `abort()`, execution environment shut down), allowing consumers to filter these out of failure alerts. `internal_error` covers violations of platform assumptions the library relies on (`crypto_random` failure). Second-pass audit decision `J4` assigned `internal_error` as the `error_kind` for `crypto_random` failure. Rationale: because a single error callback receives values from plaintext, TLS, and protocol connections, consumers must be able to ask "was this a timeout?" without knowing every per-category enum value.
- `message()` returns a fixed English string per value and is never empty (`REQ-API-12`). The original OS error number and message are recorded in logs (ADR-041 Section 1 logger), not in the callback.
- Rationale: consumers use `message()` (`R4-C46`), and no comparison code has been confirmed (`ASM-22`). Switching to a dedicated category means any code comparing against the asio category (if it exists) would silently take a different branch. This is checked by `PV-49` and tracked as behavioral change `C-06`.

### 1-1. Separation of Synchronous Return and Asynchronous Error Notification (Revision 4)

| Path | When | Shape | Value | `error_kind` |
|------|------|-------|-------|--------------|
| Synchronous return | Outcome is determined before the call returns: `create_*`, pre-start checks in `start`, `stop`, `send`, setters, `try_wait_for_stop`, TLS context creation, TCP pool `acquire` | `error_info` in `Result`/`VoidResult`. `code` is a `common_system` constant, `module` is the category name, `details` is the layer value name or field name | Table in Section 2 | None (the constant defines the meaning) |
| Asynchronous error notification | Event occurring after the call returns | One `std::error_code` to the error callback. If the connection terminates, followed by one disconnect notification (ADR-043 Section 1) | Category value from Section 1 | One per value |

1. A single event is reported on only one path. A call that reports failure via synchronous return does not report the same failure again through the error callback.
2. A category's enum contains only values that can arrive via error notification. Synchronous-only names are strings in `details`, not category values. Consequently, every value in a category has an `error_kind` mapping. Synchronous-only names: `invalid_policy`, `invalid_field`, `no_trust_anchors`, `keylog_environment`, `library_version_mismatch`, OpenSSL internal RNG initialization failure (name defined by the TLS design), synchronous-path `crypto_random_failed`, and runtime context error. Rationale: the runtime category already followed this rule (excluding context error from the category table, `api-compatibility.md` Section 16.1). Applying the same rule to layer categories ensures no category holds values it never emits.
3. Names that appear on both paths: `send_queue_full` (synchronous: `Result` constant from `send`; asynchronous: runtime value for compatibility-path disconnect reason), `operation_not_supported` (synchronous: constant from Section 2; asynchronous: runtime value), and `crypto_random_failed` (item 4 below).
4. Failure of core `crypto_random` (single OS source, `kcenon::network`). The new constant `secure_transport_unavailable` is not used (Section 2).

| Path | Examples | Notification | Value |
|------|----------|--------------|-------|
| Synchronous | Values drawn before connection start (before `start` returns), hash seed drawn inside `create_*` when constructing a server or client (Revision 6), `send` calls (including masking keys for plaintext `ws://` data frames) | `Result` | `internal_error` -99, with `crypto_random_failed` in `details` |
| Asynchronous | Masking keys for control frames generated autonomously by the adapter (Pong, Close reply, Ping), where no caller exists to receive a return value | One error notification followed by one disconnect notification; connection is closed immediately (ADR-024 Section 2-1) | `crypto_random_failed` in `network.websocket`, with `error_kind` = `internal_error` |
| Asynchronous, no notification (Revision 5) | TLS server generating a new session ticket key during handshake (when resumption is enabled, TLS design ADR-022 Section 5-1) | No error notification and no disconnect notification. The connection continues and simply omits issuing a ticket for this handshake (full handshake). One warning log and one counter | None. Never continues using a stale key (`R7-C76`). The callback return value signaling "no ticket" is verified by `PV-35` |

   - `network.tls` does not define a value with this name; randomness in the TLS layer is handled by OpenSSL.
   - (Revision 5) This table aims to cover all uses of `crypto_random` in the initial release (ADR-027 Section 3: WebSocket masking keys, ticket keys, hash seeds). Rationale: the no-notification row is justified because failure disables only an optional feature (resumption) while leaving connection security intact. If a value required for connection security or operation fails, it must use either the synchronous row or the asynchronous notification row.
   - (Revision 6) The hash seed (`REQ-SEC-11`) is drawn once inside the `create_*` call that constructs the server or client, not lazily on first use inside the loop (ADR-027 Section 3-1 decision; `internal_error` entry in `tls-and-protocols.md`). If it fails, construction fails via the synchronous row. This table therefore covers all three initial-release uses (masking keys, ticket keys, hash seeds). The Revision 5 remark that "no document fixes the timing" predated ADR-027's decision and has been removed.
   - DTLS cookie secrets and QUIC keys are post-decision uses (ADR-025). If the decision is to include them, rows will be added to this table.
5. Policy values unsupported by a transport (second-pass audit decision `J5`): if the value itself is valid but unsupported by this transport, return `operation_not_supported`. If the value itself is invalid (unknown `tls_version`, non-empty `cipher_list`, contradictory settings), return `invalid_argument`. Both are synchronous returns.

### 2. `Result` Error Codes Use Option (B): Request New Constants and Do Not Ship the Initial Release Before Then

- Only errors returned by synchronous calls require `Result` codes. Asynchronous events such as resolution failure, deadline expiration, and reset arrive only via callback `std::error_code`. Therefore, new constants are limited to the five actually encountered by synchronous calls (expanded from four to five in Revision 2).

| Meaning | Synchronous Calls | Constant | Status |
|---------|-------------------|----------|--------|
| Send queue full | `send` | `send_queue_full` | Newly requested from `common_system` |
| Cannot wait in this context | `try_wait_for_stop` (ADR-049), TCP pool `acquire` called inside a callback (`api-compatibility.md` Section 4.2, Revision 4) | `wait_in_callback_context` | Newly requested |
| Execution environment shut down | `create_*` (with runtime argument), `start`, runtime creation | `execution_environment_shut_down` | Newly requested |
| Configuration is valid, but a TLS context cannot be created due to the runtime environment: key-logging environment (ADR-027), OpenSSL version mismatch (ADR-021), OpenSSL internal RNG initialization failure (Revision 3). Layer value name in `details` | TLS context creation, compatibility `create_*` with `use_ssl=true` | `secure_transport_unavailable` | Newly requested (Revision 2) |
| Unsupported operation or configuration value | Default-implementation setters, adoption failure, unsupported configuration (`REQ-API-14`) | `operation_not_supported` | Newly requested |

- Numeric values for the new constants are assigned by the `common_system` maintainer from free slots in the `-600` range; this document does not assign numbers.
- Initial-release constraint: the initial release of the new module is not shipped until a `common_system` release containing these five constants is available (`REQ-API-13`). The migration plan follows this dependency (`api-compatibility.md` Section 19).
- Use of existing constants (only where the meaning matches):

| Situation | Constant |
|-----------|----------|
| `send` on a closed or stopped connection; session `send` after execution environment destruction (`REQ-RT-25`) | `connection_closed` -603 |
| `start` on an already running server | `server_already_running` -661 |
| Bind failure (address in use, permission) | `bind_failed` -662 |
| Message exceeds protocol limit (UDP datagram, WebSocket message) | `message_too_large` -642 |
| Configuration value out of range or mutually contradictory (ADR-023 Section 2) | `invalid_argument` -1 |
| Thread or memory allocation failure | `out_of_memory` -8 |
| `start` with a different target on an already started client (ADR-042 Section 2) | `already_exists` -7 |
| Library internal invariant violation | `internal_error` -99 |
| Synchronous-path failure of core `crypto_random` (single OS source, `kcenon::network`): values drawn before connection start, hash seed in `create_*`, masking keys in `send` calls (including plaintext `ws://`), with `crypto_random_failed` in `details`. Asynchronous paths (control-frame masking keys, `crypto_random_failed` in `network.websocket`) and server ticket keys (no notification) are excluded from this table (Section 1-1 item 4) | `internal_error` -99 (Revision 3; narrowed to synchronous path in Revision 6) |
| TLS configuration errors: `invalid_policy` (non-empty `cipher_list`, unknown `tls_version`, contradictory settings), missing or malformed certificate/key file, key mismatch, zero trust anchors (`no_trust_anchors`). Layer value name in `details` | `invalid_argument` -1 |
| `use_ssl=true` in a package built without TLS (returns before name resolution and socket creation, ADR-046 Section 2). Valid policy value unsupported by this transport (Section 1-1 item 5, Revision 4) | `operation_not_supported` |
| WebSocket message exceeds limit | `message_too_large` -642 |
| Sending a field containing forbidden characters (ADR-026 Section 2-3). Connection is not closed | `invalid_argument` -1 |

- Name of the fifth new constant (Revision 2): `secure_transport_unavailable`. Targets (Revision 3, aligned with TLS Design Revision 3 moving the RNG source): key-logging environment, OpenSSL version mismatch, OpenSSL internal RNG initialization failure. Rationale: covering these three with `invalid_argument` or `operation_not_supported` would violate `REQ-API-13`, while giving each its own constant would multiply constants that consumers have no reason to branch on separately. Zero trust anchors is remediated via configuration (`ca_cert_path`, trust anchor argument), so it belongs in `invalid_argument`. Failure of core `crypto_random` (OS source) occurs even in plaintext WebSocket regardless of TLS, so it maps to `internal_error` rather than this constant (TLS design ADR-027 Section 3-1, Section 19.5 item 4).
- `error_info.module` is set to the category name (`"network.runtime"`, `"network.tls"`, `"network.http1"`, `"network.websocket"`). `message` is a human-readable string, and `details` carries diagnostic information such as the configuration field name, layer value name, or OS error number.
- The legacy `-6` (`not_initialized`) rejection for `use_ssl` is not carried forward. Packages without TLS return `operation_not_supported`; packages with TLS that cannot create a context due to the environment return `secure_transport_unavailable`.
- Rationale: Option (A) violates `REQ-API-13`'s rule against using constants contrary to their table meaning, as illustrated by the legacy `-6` case. Option (C) gives no distinction to consumers branching on `code`.

### 3. Legacy API Results After Execution Environment Shutdown (Section 15.2 item 7(b))

Legacy-form components own their execution environment via the handle (ADR-041 Section 2) and therefore never enter this state. Components created with a caller-supplied runtime exhibit the following results after the user's execution environment is destroyed (`REQ-RT-25`, ADR-009 Section 3-4):

| Call | Result |
|------|--------|
| `i_protocol_client::start`, `i_protocol_server::start` | `execution_environment_shut_down` |
| Facade `create_*` (using that runtime) | `execution_environment_shut_down` |
| `stop()` | Success |
| `wait_for_stop()` | Returns immediately. `try_wait_for_stop()` succeeds |
| `send` | `connection_closed` |
| `is_running()`, `is_connected()` | `false` |
| `connection_count()` | 0 |
| Setters | Success. Callbacks are not invoked |

### 4. Callback Error Value Mapping (Summary)

The full list is in `api-compatibility.md` Section 16; only the principles are stated here.

- Each error kind emitted by the runtime (Section 15.2 item 16) gets one value. Deadline expirations in the runtime category have distinct values per kind (connect, read idle, write stall, total idle, close wait). Handshake deadlines and TLS close-wait expirations are supplied by the transform layer: `handshake_timeout` and `shutdown_timeout` in `network.tls` (TLS design Section 19.5 item 3, Revision 2). Thus the runtime category has no `handshake_timeout`, and `close_timeout` is emitted only for plaintext connections. WebSocket upgrade response timeout is `timeout` in `network.websocket`. Rationale: consumers can decide whether to reconnect based on deadline kind, while each event arrives as exactly one value.
- Clean shutdown (peer closes cleanly) does not invoke the error callback; it invokes only the disconnect notification. Only error-terminated connections emit one error callback immediately before the disconnect notification (ADR-043 Section 1).
- TLS and protocol values live in their respective layer categories (Section 1). Distinguishing termination outcomes (`REQ-TLS-12`, TLS design Section 19.4): clean close emits only the disconnect notification with no error callback; truncation (`truncated`), incomplete shutdown (`shutdown_incomplete`), close-wait timeout (`shutdown_timeout`, all in `network.tls`), and `abort()` (`operation_cancelled` in `network.runtime`, ADR-044 Section 5) emit one error callback with that value followed by the disconnect notification. Because compatibility callback types (`function<void()>`, `function<void(string_view)>`) do not accept a reason, this ordering is the sole distinguishing mechanism. In the new API, `session_handlers::on_disconnect` receives `std::error_code` (empty for clean close).

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-API-12` | Satisfied (Section 1) |
| `REQ-API-13` | Satisfied once the five new constants are added to `common_system`; the initial release is not shipped before then (Section 2) |
| `REQ-API-19`, `REQ-API-31`, `REQ-API-33` | Satisfied (values are distinct) |
| `REQ-RT-25` | Satisfied (Section 3) |
| `ASM-22` | Tension: if any consumer code compares against the asio category, it silently takes a different branch (`PV-49`) |

## Consequences (Obligations and Constraints)

1. Request the five new constants from `common_system`. Record the request and assigned values in a revision of this ADR.
2. Tests: non-empty `message()` for every value; `default_error_condition` mapping table; every category value has one `error_kind` mapping (Revision 4); synchronous-only names are absent from category enums (Revision 4); both synchronous and asynchronous paths of `crypto_random` failure (Section 1-1 item 4); the post-shutdown table in Section 3.
3. Publish the value list and the conditions producing each value in the public documentation.

## Cost of Reversal

High. Consumers compare against and log category names and numeric values. After the initial release, changes are append-only.

## Pre-Verification

- `PV-49` Consumer error value comparisons (same verification task as `ASM-22`).
  - What to look for: comparisons using `==`, `category()`, `value()`, `asio::error::`, `std::errc::`, or numeric codes (`-6xx`) in error callback bodies and `Result` handling across the 7 consumers.
  - Findings that would change the decision:
    - If any code compares against asio error constants, add a migration guide entry moving those checks to `std::errc` conditions. If such a comparison gates behavior like reconnection, reclassify it as "unobservable" in the behavioral change list.
    - If any code interprets `Result` code `-6` as TLS rejection, document the `operation_not_supported` mapping from Section 2 in the migration guide.

## Conditions for Re-Evaluation

- The `common_system` maintainer rejects the new constants or assigns different names.
- `PV-49` produces either of the findings above.
- The TLS design modifies its error value list.

## Revision History

- Revision 1 (2026-12-06): Aligned with Core Design Revision 3 and TLS design Sections 4.6 and 8.5 by changing Section 1 to one category per layer and adding the common condition `error_kind`. Added `Result` mappings for synchronous TLS failures and termination outcome distinctions.
- Revision 2 (2026-12-06): Aligned with TLS design Section 19 (newly written Sections 19.5 and 19.6). Added the category name table (`network.runtime`, `network.tls`, `network.http1`, `network.websocket`) and defining targets. Pointed to TLS design Section 19.5 item 2 as the basis for `error_kind` mappings. Defined the fifth new constant `secure_transport_unavailable` covering three targets (key-logging environment, version mismatch, RNG failure including WebSocket masking), with zero trust anchors mapped to `invalid_argument`. Section 4: handshake deadline and TLS close-wait timeout arrive as `network.tls` values.
- Revision 2 addendum (2026-12-06): Cross-checked against the team lead's final value table. Category names, the new constant `secure_transport_unavailable` and its targets, `invalid_argument` for zero trust anchors, and `network.tls` values for handshake and TLS close-wait timeouts all match the final table. Category names are provisional and frozen in the initial release.
- Revision 3 (2026-12-06): Aligned with TLS Design Revision 3 (moving the RNG source to core `crypto_random`). Changed "cryptographic RNG failure" under `secure_transport_unavailable` to "OpenSSL internal RNG initialization failure", and mapped core `crypto_random` failure to `internal_error` (`crypto_random_failed` in `details`). Removed WebSocket `send` from the caller list for `secure_transport_unavailable`.
- Revision 4 (2026-12-06): Incorporated second-pass audit decisions `J4`, `J5` and findings `V2-B-01`, `02`, `05`, `18`, `19`, `20`, `V2-A-11`. Added Section 1-1 (separation of synchronous return and asynchronous error notification): one event takes one path, category enums hold only values emitted by error notifications while synchronous-only names are `details` strings, and every category value has an `error_kind` mapping. Mapped `crypto_random` failure to `internal_error` on synchronous paths, `network.websocket::crypto_random_failed` (`error_kind::internal_error`) on asynchronous paths (control-frame masking keys), and no value in `network.tls`. Added `connect_failed`, `cancelled`, and `internal_error` to `error_kind`. Mapped transport-unsupported policy values to `operation_not_supported` and invalid values to `invalid_argument`. Added in-callback TCP pool `acquire` to `wait_in_callback_context`. Aligned the runtime value list in Context and noted `api-compatibility.md` Section 16.1 as its owner. Marked `R3-C80` as out-of-sample.
- Revision 5 (2026-12-06): Incorporated cross-check results from TLS design ADR-022 Section 5-1 (Revision 4). Added the third path to the table in Section 1-1 item 4 (server session ticket key generation failure: no notification, connection continues without issuing a ticket, warning log and counter). Documented the rationale for when no-notification is permitted (disables only an optional feature). Noted that hash seed timing was not yet fixed and handed it off to the TLS design.
- Revision 6 (2026-12-06): Fixed two stale statements found by the narrow recheck (`v2-recheck-abc.md`): (1) narrowed the `crypto_random` row in Section 2's `Result` table from "regardless of path" to the synchronous path and pointed to Section 1-1 item 4 for the asynchronous and ticket-key rows; (2) replaced "timing unfixed" for the hash seed in Section 1-1 item 4 with the ADR-027 Section 3-1 decision (drawn once inside `create_*`) and placed it in the synchronous row.
