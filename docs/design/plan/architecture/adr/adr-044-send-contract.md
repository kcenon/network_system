---
doc_id: "NET-ADR-028"
doc_title: "ADR-044 Public Send Contract: Saturation Errors, Preventing Silent Data Loss, and Send Behavior on Close and Stop"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-044 Public Send Contract: Saturation Errors, Preventing Silent Data Loss, and Send Behavior on Close and Stop

- Status: Proposed (2026-12-06, Revision 3)
- Reversibility: Section 2 (default saturation behavior on the compatibility path) is Medium. Section 3 (placement of `[[nodiscard]]`) is Low. Pre-verification before finalization: `PV-44`
- Related: `../api-compatibility.md` §8. `runtime-architecture.md` §5.5, §15.2 items 2, 3, and 10. ADR-005, ADR-006 items 1, 1-1, and 2, ADR-003 item 6. Requirements API decisions 4.5, 4.9

## Context

- Existing contract and behavior:
  - Headers state that client `send` is "serialized internally" (`R1-C104`). Consumers expect the network layer to serialize writes. `pacs_system` encountered a defect where overlapping writes corrupted PDUs and applied a patch to its local copy (`R4-C78`).
  - Send backpressure in the existing implementation is defined but does not operate on the public send path. `max_pending_bytes=0` means unlimited (`R2-C88`). TCP client `send` initiates an asynchronous send and returns success immediately (`R2-C18`; this claim does not speak to `send` on other paths).
  - The header comment "May block if send queue is full" (`R2-C115`) is not followed by the new design (Appendix B-1).
  - `pacs_system` caps its own asio TLS server send queue at 64 MiB and reports "TLS send queue is full" (`R4-C73`).
  - `pacs_system` delays session closure by at least 500ms to allow the last write to flush (`R4-C63`).
- Decisions established by the core design:
  - `send` never blocks. Saturation is an immediate error with a distinct value from "connection closed". A single `send` is never partially accepted. The connection remains open (ADR-006 item 1).
  - The upper limit and high-water mark values are specified by `REQ-SEC-04` row 21 (high-water mark 1 MiB, upper limit provisional). "No upper limit" must only be chosen explicitly.
  - Watermark notifications (writability changes) are provided (ADR-006 item 2).
  - Success means "accepted into the send queue". No send-completion notification is provided (ADR-005, `REQ-API-17`).
  - Component stop discards queued sends and closes with an immediate abort. `close()` flushes queued sends before closing (ADR-003 item 6, `runtime-architecture.md` §15.2 item 10).
- Whether consumers inspect the return value of `send` is unverified (`ASM-23`). A consumer that discards the return value will miss saturation errors and silently lose data. Dropping bytes mid-frame corrupts framing on the peer side.
- Requirements: `REQ-API-15`~`REQ-API-20`, `REQ-API-10`, `REQ-API-12`, `REQ-API-13`, `REQ-API-28`, `REQ-BUF-06`.

## Options

Comparing mechanisms to prevent silent data loss when callers discard the return value. These options are not mutually exclusive.

### (a) `[[nodiscard]]` on `send`
- Pros: Call sites that discard the return value surface as compiler warnings.
- Cons: Placing it on compatibility interfaces (`i_protocol_client::send`, `i_session::send`) triggers warnings on every existing consumer `send` call that ignores the return value. Consumers building with `-Werror` fail to compile, violating `REQ-API-01` ("compile without changing a single character"). The investigation did not establish which consumers use `-Werror`. Even when placed on a virtual function, it has no effect when called through a derived class that omits it.

### (b) Saturation notification callback (writability change)
- Pros: Callers can observe backpressure via events without checking return values. High-water mark notifications allow throttling before saturation occurs (`REQ-BUF-06`).
- Cons: Ineffective for existing code that does not register the callback. Code that ignores return values is unlikely to register a callback (judgment).

### (c) Metrics and warning logs
- Pros: Visible to operators without code changes. Saturation rejection counts are tracked per connection and per runtime.
- Cons: Does not prevent data loss itself. Requires rate limiting to avoid log flooding.

### (d) Treat saturation on the compatibility path as "reject + disconnect"
Return the saturation error while immediately closing the connection and invoking the error callback ("send queue full") followed by the disconnection notification.
- Pros: Even in code that discards return values, data loss surfaces as a connection termination. The peer never receives a stream with missing mid-frame bytes. Error callbacks and disconnection notifications are code paths existing consumers already handle.
- Cons: Consumers that check the return value and intend to retry lose the connection. Transient saturation causes disconnection. Connections that previously stayed open (under an unbounded queue) will now close.

### (e) Do nothing extra (reject only)
- Pros: Matches the core design directly. Most flexible for consumers that retry.
- Cons: Consumers that discard return values silently lose data (`ASM-23`).

## Decision

### 1. Common Contract

Documented in public header comments and public documentation.

1. `send` does not block regardless of the calling thread (ADR-003 item 2). It may be called from inside callbacks.
2. Success means "accepted into the send queue". It does not mean the peer has received the data (`REQ-API-17`).
3. Bytes from one `send` call on a connection are never interleaved with bytes from another `send` call. Sequential `send` calls from a single thread are transmitted in call order (`REQ-API-15`, `REQ-API-16`). Ordering between concurrent `send` calls from different threads is unspecified.
4. A single `send` call is either accepted in full or rejected in full; partial acceptance never occurs (ADR-006 item 1).
5. Failure results (`VoidResult` errors, ADR-048):
   - Send queue full: exceeds the upper limit. Connection state follows Section 2.
   - Connection closed: the connection is closed or closing, or the component has stopped (`REQ-API-28`).
   - Runtime shut down: ADR-048 item 3.
6. If data accepted into the queue later fails to transmit, the connection invokes the error callback once, followed by the disconnection notification once (`REQ-API-18`). It does not report which byte offset was last transmitted.
7. The send upper limit applies to the reserved size `r(m)` including framing and TLS expansion, not raw user bytes (ADR-006 item 1-1, TLS design §16 item 13). This is stated explicitly in public documentation.
8. In protocol sends, fields containing prohibited characters return `invalid_argument` (with `invalid_field` in `details`) without closing the connection (ADR-026). The "reject + disconnect" behavior in Section 2 applies only to saturation.
9. If the peer stops reading while triggering control output (TLS-generated output, Pong, etc.), the connection may be closed for "control output limit exceeded" (ADR-006 item 1-1). This closure is independent of the saturation policy field.
10. Send-completion notifications are not provided (`REQ-API-20` is conditional on "if provided"). Delivery of the final send before closure is ensured via `close()` in Section 5.

### 2. Connection Handling on Saturation: Path-Specific Defaults

| Path | Default Behavior on Saturation | How to Override |
|------|--------------------------------|-----------------|
| Compatibility path (legacy facades, `send`/`send_packet` on `i_protocol_client`, `i_session`, `messaging_session`) | (d) Reject + disconnect: return the error, immediately close the connection, and invoke the error callback ("send queue full") followed by the disconnection notification | Set the send saturation policy field in configuration to "reject only" |
| New API | (e) Reject only: return the error and keep the connection open (per ADR-006 item 1) | Set the same field to "reject + disconnect" |

- The send saturation policy field is appended at the end of compatibility configuration structs. Existing field order and default values are unchanged (`REQ-API-02`). Judgment: appending at the end preserves existing positional aggregate initialization and designated initialization.
- Rationale (why the compatibility path defaults to (d)):
  - Existing consumers were written assuming `send` always succeeds, at least for TCP clients (`R2-C18`). Therefore, even where return-value handling exists, it has never been exercised in practice (judgment).
  - With reject-only, a consumer that discards return values sends a stream with missing mid-frame bytes to the peer, causing opaque parse failures on the peer side. Adding disconnect surfaces the same event locally via the error callback.
  - Consumer workloads include medical imaging (DICOM, `pacs_system`). A dropped connection is safer than a silently corrupted stream (judgment).
- High-water mark notification callbacks are provided on both paths (`set_writability_callback` from ADR-043 item 3; clients receive a new virtual function of the same name). The default is unregistered.

### 3. Placement of `[[nodiscard]]`

- Applied only to `send` in the new API.
- Not applied to `send` or `send_packet` on compatibility interfaces. Reason: breaking `-Werror` consumer builds violates `REQ-API-01`, and the investigation does not identify which consumers use `-Werror` (`PV-44`).
- On compatibility interfaces, Section 2 disconnection and Section 4 metrics serve in its place.

### 4. Metrics and Warning Logs

- The runtime tracks per-connection and per-runtime counters for: saturation rejections, saturation disconnects, and current/peak queued send bytes (observation points per ADR-011 item 6).
- On saturation rejection, a warning log is emitted. Rate limiting follows security plan `SC-70` (at most 1 per second per connection for the same kind, with suppressed counts reported on the next log entry; provisional). The initial draft's "once on first occurrence, then once every 10 seconds" is withdrawn. Log entries include connection ID, upper limit, and current queued bytes. Counters feed into `SC-74` limit-activation counts.
- If no logger is configured (ADR-041 item 1), only counters are incremented.

### 5. Send Behavior on Close and Stop

| Call | Queued Sends | Disconnection Notification | Basis |
|------|--------------|----------------------------|-------|
| Session `close()`, client `close()` (new) | Flushed before closing. If the close-wait deadline (`REQ-TMR-06`, `connection_limits`, ADR-023 item 2) expires, closes immediately and reports a "close wait timeout" error (`close_timeout` in `network.runtime` for plaintext; `shutdown_timeout` in `network.tls` for TLS, ADR-048 item 4) | Once | ADR-003 item 6 |
| Session `abort()` (new) | Discarded. For TLS, `close_notify` is not sent | Once, immediately preceded by one `operation_cancelled` error notification in `network.runtime` (both plaintext and TLS, Revision 2). New API `on_disconnect` receives the same value | ADR-003 item 6, `REQ-TLS-44` |
| Component `stop()`, runtime destruction | Discarded (linger 0) | None (ADR-043 item 6) | `runtime-architecture.md` §5.5, §15.2 item 10 |

- Error notification on `abort()` (Revision 2): The TLS design initially proposed adding this only for TLS connections (TLS design §19.4). This ADR applies the same behavior to plaintext as well, and the team lead finalized this decision. Judgment: (1) `abort()` is a new member with no legacy plaintext behavior to preserve. (2) It keeps the ADR-043 item 1.8 rule ("any non-graceful close is immediately preceded by an error notification carrying the reason") uniform across transports. (3) Applications do not need separate close-handling branches per connection type. The TLS design requirement (`REQ-TLS-44`) remains satisfied.
- Compatibility-path saturation disconnect (Section 2) is an immediate abort. Even on TLS, `close_notify` is not sent, and a `send_queue_full` error notification precedes disconnection (TLS design §19.4).
- `close()` is added to `i_protocol_client` as a virtual function with a default implementation. The default implementation (for consumer-implemented clients) calls `stop()` and returns its result. Reason: clients previously lacked a "flush queued sends then close" operation. Because `stop()` now discards queued sends (Appendix B-20), a way to guarantee delivery of the final send is required.
- Migration guide note: `pacs_system`'s 500ms close delay (`R4-C63`) can be replaced with `close()`. `close()` does not block even when called from inside a callback (ADR-049), removing the need for a dedicated close thread as well. Removing those two mechanisms remains the consumer's choice.

### 6. Receive Side

- Receive callbacks deliver unframed byte chunks in the order received. No length prefix is added or stripped (`REQ-API-21`). This is documented in public header comments.
- For legacy callback types taking `vector`, the API layer copies the bytes before invoking the callback. Observer `on_receive` and the new `set_receive_view_callback` taking `span` perform no copy (ADR-005 Consequence 2, ADR-043 item 3).
- Chunk size is not part of the contract (Appendix B-11). The existing implementation's 4096-byte maximum per read (`R2-C34`) is not preserved. Whether any consumer relies on this chunk size is checked via `ASM-25`. If any consumer does, it is addressed as a migration guide item for that consumer; the library will not match chunk sizes. Judgment: code that depends on chunk boundaries over TCP is already broken, and matching buffer sizes still cannot guarantee message boundaries.

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-API-15`, `REQ-API-16` | Satisfied (one queue per connection, ADR-005) |
| `REQ-API-17` | Satisfied |
| `REQ-API-18` | Satisfied (Section 1 item 6) |
| `REQ-API-19` | Satisfied. The saturation error value is distinct from "connection closed" (ADR-048). On the compatibility path the connection closes after rejection, but that `send` call still returns "queue full" |
| `REQ-API-20` | N/A (not provided) |
| `REQ-API-21` | Satisfied (Section 6) |
| `REQ-API-01` | Satisfied. `[[nodiscard]]` is not placed on compatibility interfaces |
| `ASM-23` | Tension. In consumers that discard return values, saturation surfaces as connection termination. Previously the connection did not close (behavior change C-02) |

## Consequences (Obligations and Constraints)

1. Append the send saturation policy field to the end of compatibility configuration structs with the defaults from the Section 2 table.
2. Tests:
   - `send` results immediately below and above the upper limit; error callback and disconnection notification counts (1 each) after rejection on the compatibility path; connection remaining open after rejection on the new API.
   - 16 threads calling `send` concurrently on the same connection without interleaving messages (`REQ-API-15`).
   - Peer receiving all queued data after `close()`, and 0 disconnection notifications after `stop()`.
3. Document Sections 2 and 5 in public documentation and the behavior change list.

## Cost of Reversal

- Section 2: Medium. Changing the default to "reject only" is a silent behavior change that consumers cannot detect at compile time, so it is decided via `PV-44` before the initial release.
- Section 3: Low. Removing `[[nodiscard]]` from the new API after the initial release does not break any consumer.

## Pre-Verification

- `PV-44` Consumer `send` return-value handling and warning flags (extends the verification work for `ASM-23`).
  - What to check: In the pinned commits of the 7 consumers, count for every `send` and `send_packet` call whether the return value is discarded, checked and retried, or checked and followed by disconnect. Inspect consumer build configurations for `-Werror`, `/WX`, and `COMPILE_WARNING_AS_ERROR`.
  - Outcomes that change the decision:
    - If a consumer has more check-and-retry call sites than discarded call sites, option (d) harms that consumer. Switch the compatibility-path default to "reject only" and instruct consumers that discard return values to enable the policy field via the migration guide.
    - If no consumer uses `-Werror`, revisit adding `[[nodiscard]]` to `send` on compatibility interfaces.

## Revisit Conditions

- When `PV-44` produces the outcomes listed above.
- When the upper limit value in `REQ-SEC-04` row 21 is finalized. If a low limit causes frequent saturation under normal load, disconnection under (d) could cause operational outages.
- When a consumer requires send-completion notifications (`REQ-API-20`).

## Revision History

- Revision 1 (2026-12-06): Aligned warning rate limiting with security plan `SC-70`. Added the TLS design §16 item 13 send-limit wording, prohibited-character send errors, and control-output disconnects to Section 1.
- Revision 2 (2026-12-06): Adopted TLS design §19.6 item 3 with modification: `abort()` emits one `operation_cancelled` error notification before the disconnection notification. While the TLS design scoped this to TLS connections, this ADR applies it equally to plaintext (Section 5 rationale). Documented `close_notify` handling on saturation disconnect.
- Revision 2 addendum (2026-12-06): Team lead finalized `abort()` error notification for both plaintext and TLS. Section 5 content unchanged.
- Revision 3 (2026-12-06): Incorporated second-pass review `V2-A-11`. Because `R2-C18` covers only the TCP client path, narrowed the Context subject to "TCP client `send`". The decision does not depend on that sentence.
