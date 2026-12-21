---
doc_id: "NET-ADR-015"
doc_title: "ADR-020 TLS Coupling Model, Backend Abstraction, and Operations Permitted During `WANT_WRITE`"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-020 TLS Coupling Model, Backend Abstraction, and Operations Permitted During `WANT_WRITE`

- Status: Proposed (2026-12-06, Revision 2)
- Hard to reverse: No (internal structure). However, "the TLS transform layer moves ciphertext via BIO on the loop thread" is coupled to the runtime seam (`runtime-architecture.md` §15.1). Pre-verification before finalization: `PV-20`, `PV-21`, `PV-22`
- Related: `tls-and-protocols.md` §3–§5. ADR-002, ADR-004, ADR-005, ADR-006, ADR-007, ADR-021, ADR-022
- Inputs: `DC-01`, `DC-04`, `DC-07`

## Context

- Existing TLS is handled by `asio::ssl` (`R2-C35`). Asio does not use `SSL_set_fd`; instead it creates a BIO pair and feeds/drains ciphertext through the application-side end (`R7-C01`, `R7-C02`). All OpenSSL I/O passes through a single helper that checks pending output before and after the call, calls `ERR_clear_error`, executes the operation, and checks `SSL_get_error` and `ERR_get_error` in order (`R7-C03`). Whether output grew is checked before `WANT_READ` (same claim).
- Removing Asio is a goal (`REQ-TLS-01`). The core design places TLS as a connection transform layer and forbids direct socket reads or writes (`runtime-architecture.md` §15.1 Item 2, ADR-005 Item 3). Therefore `SSL_set_fd` (`R7-C13`) cannot be used.
- Facts about candidate coupling models:
  - BIO pair: has no internal locking, so both ends must be used on the same thread. Default buffer size is 17K, which holds one maximum-size TLS record (`R7-C16`). Closing one end with `BIO_shutdown_wr` causes reads on the opposite end to return EOF after draining remaining data (`R7-C130`).
  - Memory BIO: writes always succeed as long as memory is available and the buffer can grow without bound. Writing after a partial read shifts remaining data via an internal copy. Read behavior on an empty BIO is controlled by `BIO_set_mem_eof_return`, and its default is unverified (`R7-C17`, `ASM-42`).
  - Datagram memory BIO: `BIO_s_dgram_mem` preserves datagram boundaries and was added in 3.2 (`R7-C18`).
- With buffering BIOs, the application must explicitly feed and drain BIO data to make progress (`R7-C14`). Any TLS I/O call can produce either `WANT_READ` or `WANT_WRITE` (`R7-C12`). Increases in pending output must also be observed (`REQ-TLS-02`).
- When `SSL_write` finishes with `WANT_*`, it must be retried with the same arguments (`R7-C20`). The documentation contains, in the same paragraph, one sentence advising against any I/O operation other than repeating that write during `WANT_WRITE`, and another sentence stating that calling `SSL_read` is safe if more data is available (`R7-C15`). The relationship between these two sentences is not closed by documentation (`DC-07`).
- `SSL_read` processes records individually and buffers leftover data inside the SSL layer (`R7-C24`). `SSL_pending` can under-report (`R7-C25`). Even when unprocessed data exists, `SSL_read` may return `WANT_READ` (`R7-C133`).
- The error queue is thread-local, and OpenSSL 3.5 instructs callers to clear it before calls (`R7-C50`). Starting in 4.0, `SSL_get_error` no longer relies on the error queue (`R7-C124`).
- For backend abstraction, curl's function table is a precedent. Two OpenSSL forks cannot be linked into the same build (`R7-C107`). BoringSSL does not guarantee API stability (`R7-C100`), and LibreSSL does not support OpenSSL 3 APIs (`R7-C101`).
- Requirements: `REQ-TLS-01`–`REQ-TLS-14`, `REQ-TLS-42`, `REQ-BUF-01`, `REQ-RT-02`, `REQ-IO-24`.

## Options

### Coupling Model (`DC-01`)

#### (a) BIO pair: move ciphertext through the application-side end
- Benefits: Matches Asio's proven approach (`R7-C01`). Fixed buffer sizes mean a full output side triggers `WANT_WRITE` and a full input side causes `BIO_write` to accept only a partial write, establishing a structural memory bound. EOF propagation (`BIO_shutdown_wr`) is documented (`R7-C130`).
- Trade-offs: Both ends must be accessed on the same thread (`R7-C16`). Because ADR-002 already pins each connection to a single loop thread, this adds no cost. Writes larger than the output buffer go through multiple `WANT_WRITE` cycles.

#### (b) Two memory BIOs
- Benefits: Simpler BIO setup; writes never fail due to buffer fullness.
- Trade-offs: Can grow without bound (`R7-C17`), requiring separate bounding logic. Must explicitly call `BIO_set_mem_eof_return(b, -1)` to avoid relying on an unverified default (`ASM-42`). Writing after a partial read incurs an internal copy (`R7-C17`). Propagating EOF requires a separate step to flip the EOF return value.

#### (c) `SSL_set_fd`
- Trade-offs: OpenSSL reads and writes the socket directly (`R7-C13`), bypassing the runtime's single send queue (`REQ-BUF-01`), connection pinning (ADR-002), and test seams (ADR-011). Potential kTLS support (`ASM-43`) is not required in this scope. Rejected.

#### (d) Custom BIO method
- Benefits: Could read and write directly against runtime buffers, reducing copies.
- Trade-offs: No research evidence. Retry-flag semantics of custom BIO methods would have to be implemented and verified manually. Deferred.

### TLS Backend Abstraction (`DC-04`)
- (A) OpenSSL only, keeping only the seam between the transform layer and the runtime narrow.
- (B) A curl-style backend function table leaving room to add Schannel and Network.framework (`R7-C107`).
- (C) Use an existing library that wraps non-blocking I/O on top of a TLS engine. Asio is being removed, and research found no alternative outside Asio. Rejected.

### Operations Permitted While `SSL_write` Is In Progress (`DC-07`)
- (A) Repeat only the same write. Moving ciphertext at the application-side BIO end (`BIO_read`, `BIO_write`) is not an SSL I/O call and is allowed.
- (B) Also interleave `SSL_read` when readable data is available.

## Decision

Select coupling model (a), backend option (A), and the write-in-progress rules in Item 4 below.

### 1. Stream TLS Uses a BIO Pair
- Each connection owns one `SSL` object and one BIO pair. The internal end is attached with `SSL_set_bio`, and the transform layer touches only the external end (`R7-C01`).
- Buffer sizes are 17K input and 17K output (`R7-C16`, sufficient for one maximum encrypted record of `2^14 + 256`, `R7-C108`).
  - (Revision 1) The evidence `R7-C108` for "holds `2^14 + 256`" is specific to TLS 1.3. Whether a TLS 1.2 record can exceed 17K is not in the research baseline (core design `ASM-100`). Judgment: on the output side, `WANT_WRITE` triggers output draining and retry (Item 4), so buffer size is not a correctness condition. On the input side, correctness relies on the assumption that OpenSSL consumes partial bytes from the BIO as they arrive (Candidate E). Both are verified across TLS 1.2 cipher suites in `PV-22`.
- Datagram TLS (DTLS) is used only if implemented at the ADR-025 decision point. Its BIO must be of the `BIO_s_dgram_mem` family to preserve datagram semantics (`R7-C18`, `REQ-TLS-42`). Never use a stream BIO pair for datagrams.
- QUIC does not use BIOs. If implemented directly, it uses OpenSSL's third-party QUIC TLS callback API (`R7-C90`, ADR-025).

### 2. All Engine Calls Pass Through a Single Wrapper Function
The transform layer defines a single helper `tls_call` (illustrative name). Every `SSL_do_handshake`, `SSL_read_ex`, `SSL_write_ex`, and `SSL_shutdown` call passes through it, following Asio's exact sequence (`R7-C03`):

```
tls_call(op):
  before = BIO_ctrl_pending(external_end) # pending output bytes
  ERR_clear_error()                       # harmless on 4.x, so run unconditionally
  ret = op()
  err = (ret <= 0 and op is not SSL_shutdown) ? SSL_get_error(ssl, ret) : NONE
  reason = ERR_get_error()                # same thread, no intervening OpenSSL calls
  grew = BIO_ctrl_pending(external_end) > before
  return {ret, err, reason, grew}
```

- Return-value interpretation for `SSL_shutdown` is specified in Item 5 of this ADR, not ADR-022.
- Zero SSL I/O calls exist outside this function (audit check), structurally satisfying `REQ-TLS-06`.
- This function runs only on the loop thread, invokes no user callbacks, and contains no coroutine suspension points (ADR-002, ADR-010).

### 3. Pump: Drive the Engine in a Fixed Order on Every Event
Whenever the transform layer receives an event from the runtime—ciphertext arrival, plaintext enqueue, transport EOF, close request, read resume, or deadline expiration—it runs `pump()` once:

```
pump():
  (1) Feed input: write buffered ciphertext via BIO_write(external_end)
  (2) If handshaking: tls_call(SSL_do_handshake)
  (3) If open:
        a. If a write is in progress: repeat tls_call(SSL_write_ex) with identical arguments;
           otherwise gather up to 16 KiB from the plaintext queue for a new SSL_write_ex
        b. If receive is not paused: loop tls_call(SSL_read_ex) until WANT_READ, ZERO_RETURN,
           error, or budget exhaustion; deliver plaintext to upper layer
  (4) Drain output: if BIO_ctrl_pending(external_end) > 0, BIO_read and enqueue to send queue
  (5) If unconsumed ciphertext remains from (1) and the input BIO drained in (3), loop back to (1)
```

- Output draining (4) runs after every `tls_call`, so even on a successful return, any newly generated ciphertext is immediately enqueued to the send queue (`REQ-TLS-02`, `R7-C03`).
- Reading (3-b) loops until `WANT_READ` without waiting for another socket event, and also runs on receive-resume events without new ciphertext. Thus buffered SSL records are never stranded until the next arrival (`REQ-TLS-05`, `R7-C24`, `R7-C133`).
- `SSL_MODE_AUTO_RETRY` has been on by default since 1.1.1 (`R7-C23`). Enable it explicitly regardless of version. Judgment: even if disabled, the loop in (3-b) would retry after a non-application record returns `WANT_READ`, but we do not rely on defaults.
- Plaintext write chunks are at most 16 KiB. `SSL_MODE_ENABLE_PARTIAL_WRITE` is left disabled (default off, `R7-C22`). Judgment: since a chunk does not exceed one record, progress granularity is already small without partial-write mode. (Revision 1) "One record" relies on TLS 1.3's `2^14` plaintext limit (`R7-C108`). Whether a single write splits into two records in TLS 1.2 is measured in `PV-22`; even if it does, Item 8 routes any excess expansion to control accounting, preserving send limits. Gathering multiple small `send` calls incurs one copy (separate from the copy in ADR-005).
- An in-flight plaintext chunk being retried stays in a buffer owned by the transform layer and is neither moved nor mutated until completion. `SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER` is not enabled (`R7-C21`). Judgment: enabling it would let OpenSSL accept a moved buffer, hiding violations of the identical-argument rule (`R7-C20`) during testing.
- Read retries also reuse the same plaintext buffer (16 KiB, one record)—a conservative rule until `ASM-57` is verified.

### 4. Rules While `SSL_write` Is Incomplete (`DC-07`)
- At most one write is in flight per connection. No other plaintext is passed to `SSL_write_ex` until it completes (`REQ-TLS-04`).
- If it finishes with `WANT_WRITE`: drain output (`BIO_read` on the external BIO end) and immediately retry the same write. Do not call `SSL_read_ex`, `SSL_do_handshake`, or `SSL_shutdown` in between. This follows the first sentence of `R7-C15`.
- If it finishes with `WANT_READ`: after feeding input, `SSL_read_ex` may be called (second sentence of `R7-C15`), followed by retrying the same write.
- Judgment: draining output moves bytes into the send queue, which only accounts bytes and therefore always succeeds (ADR-005 Item 1). Consequently `WANT_WRITE` resolves within the same pump iteration and this rule does not starve reads. `PV-22` verifies this judgment. (Revision 1) If control enqueueing exceeds `K_max`, the runtime aborts the connection; that terminates the connection rather than leaving `WANT_WRITE` pending, so it does not contradict this judgment.

### 5. Shutdown and EOF
- `SSL_shutdown` return values: `1` means complete; `0` means in progress and `SSL_get_error` is not called. Only on a negative return is `SSL_get_error` called—on `WANT_READ` or `WANT_WRITE`, retry on the next pump event; otherwise fail (`REQ-TLS-10`, `R7-C32`). This rule relies on `ASM-40` (`PV-20`).
- Truncation detection does not rely on OpenSSL's EOF error path. When the runtime signals transport EOF, the transform layer first drains all remaining input via `SSL_read_ex`, then checks `SSL_get_shutdown(ssl) & SSL_RECEIVED_SHUTDOWN` to see whether `close_notify` was received. If not, it reports truncation (`REQ-TLS-12`), matching Asio's check (`R7-C07`). Whether propagating EOF to the BIO pair makes OpenSSL report `UNEXPECTED_EOF` (`R7-C36`) is `ASM-41`, and its result is not used for truncation detection (`PV-21`).
- `SSL_OP_IGNORE_UNEXPECTED_EOF` is not enabled (`R7-C37`).
- The full shutdown procedure (state machine, deadlines, runtime seam) is specified in `tls-and-protocols.md` §4.3.

### 6. Fatal Errors
- Upon `SSL_ERROR_SSL` or `SSL_ERROR_SYSCALL`, transition the connection state to failed and make no further I/O calls or `SSL_shutdown` calls on that `SSL` object (`REQ-TLS-09`, `R7-C30`), even when no error reason is queued (`R8-C173`).
- If the failing call increased pending output (alert bytes), transfer those bytes to the send queue (matching the error branch in `R7-C03`). Judgment: alert delivery is best-effort so the peer can see the reason without holding the connection open indefinitely (bounded by the close deadline, ADR-007).
- `SSL_get_error` values not used by this ADR (`WANT_X509_LOOKUP`, `WANT_ASYNC`, `WANT_CLIENT_HELLO_CB`, etc.) should never occur because those features are disabled; if observed, treat them as fatal errors.

### 7. Single Backend: OpenSSL (`DC-04`)
- Do not introduce a TLS backend function table. Differences across OpenSSL versions are absorbed in the single version-branching module defined in ADR-021.
- Keep the seam between the transform layer and the runtime (`runtime-architecture.md` §15.1 slots, write-retry notifications, byte accounting, deadlines, close) backend-agnostic. Judgment: adding a second backend later will not require runtime changes.

### 8. Send-Output Enqueue Paths and Context-Reported Values (Revision 1)
Core design Revision 3 (ADR-006 Item 1-1) restricted unjudged enqueueing to reserved enqueues and control enqueues. The transform layer adheres to the following (details in `tls-and-protocols.md` §3.5 and §3.6):
1. Plaintext queue entries carry a tag (message-reserved vs. control). A single write chunk contains only one kind.
2. Output draining in `pump()` step (4) chooses the enqueue path based on the immediately preceding `tls_call`:
   - `SSL_write_ex` of a reserved chunk: of growth `g`, route `min(g, k + E)` as a reserved enqueue (plaintext bytes charged to each message; record expansion charged to the message owning the first plaintext byte of the record), and route any remainder as a control enqueue plus counter increment.
   - `SSL_write_ex` of a control chunk, as well as `SSL_do_handshake`, `SSL_read_ex`, and `SSL_shutdown`: route all growth as a control enqueue.
3. Thus reserved enqueues from the transform layer structurally cannot exceed the reservation. In TLS 1.3, any remaining bytes are control records emitted during the same call (judgment relying on `R7-C108`).
4. The transform layer reports `E` for top-level `send`: after negotiation, `256` or `E12` depending on version; before negotiation, `E12` (supplementing ADR-006 Item 1-1). Contexts whose minimum version is 1.3 are proposed to use `256` from the start (`tls-and-protocols.md` §15 Item 11).
5. At construction, a TLS context computes and exposes `F` (maximum bytes of our handshake flight), `t` (ticket count), and `R` (maximum record size). `F` uses the provisional formula `sum(chain DER lengths) + CA name list + F0 (16 KiB)`. Because this lacks research evidence, it is tracked as assumption Candidate D and verified by `PV-34`. If a formula is infeasible, `F` becomes a configurable parameter (ADR-023 Item 2).
6. Once the handshake and post-handshake checks complete, the transform layer notifies the runtime of "handshake complete". The runtime cancels the handshake deadline, releases a slot in the in-flight handshake cap `H`, and dispatches the connected callback (core design §5.2, ADR-006 Item 4).
7. During graceful close, once the peer's `close_notify` has been received and our own `close_notify` has been enqueued, the transform layer notifies the runtime of "shutdown complete" (termination condition in core design ADR-003 Item 6).

### 9. Public API Seam: Socket Adoption, Close, and Saturation Disconnect (Revision 2: API Compatibility Design T-06, T-07, T-10)
1. **T-06 accepted with modifications: TLS over adopted sockets.**
   - `adopt_stream_socket` takes `transport_security` as a required parameter, never as a default field in an options struct (ADR-022 Item 8, new API rule).
   - It begins the handshake in accept state for `tls_server_context` and in connect state for `tls_client_context`. For the client role, an expected peer name in the adopt options is mandatory; omitting it returns `invalid_argument` (ADR-022 Item 4: never connect without an expected name).
   - Both the handshake deadline and `K_max` apply. The in-flight handshake cap `H` belongs to listeners and does not apply to adopted connections (judgment).
   - `send` calls before handshake completion buffer in the plaintext queue (§4.2). Receive callbacks start after handshake and post-handshake checks complete. On failure, emit one error notification followed by one close notification. Adopted sessions do not emit a connected notification (ADR-047 Item 1).
   - Bytes already read from the socket by the previous owner (e.g., part of a ClientHello) cannot be unread and will cause handshake failure. Public documentation states: "Only sockets from which nothing has been read prior to starting TLS."
2. **T-07 accepted.**
   - `close()` performs a full shutdown (§4.3) and sends `close_notify`.
   - `stop()` and execution-environment destruction do not send `close_notify`.
   - `abort()` does not send `close_notify` either. For both plaintext and TLS, `abort()` emits one error notification (`operation_cancelled`) before the close notification (`REQ-TLS-44`, Revision 3; Revision 2 originally applied this only to TLS while leaving plaintext unchanged).
   - The full close-outcome table is in `tls-and-protocols.md` §19.4.
3. **T-10 accepted.**
   - Compatibility-path saturation disconnect (ADR-044 Item 2) triggers only when top-level `send` is rejected by the reservation check.
   - The disconnect is immediate and does not enqueue `close_notify`. Rationale: a full queue indicates the peer is not reading, so `close_notify` would not leave, and waiting for close would violate "immediate".
   - The error notification is the runtime's `send_queue_full`; the transform layer adds no separate reason. Consequently, the close outcome is never reported as normal (`REQ-TLS-44`).
   - Disconnects for exceeding `K_max` are independent of saturation policy and report `control_output_limit`, keeping the two distinguishable.

Rationale:
- (a) is battle-tested by Asio (`R7-C01`), and fixed buffer sizes bound TLS input memory. Because 17K matches the runtime receive buffer (17 KiB, ADR-005 Item 4), a single receive view fits in one write in the common case. (b) would require separate bounding code and explicit `ASM-42` configuration.
- (A) lets `REQ-TLS-19` (uniform meaning of policy values) be satisfied against a single backend. Both DTLS listeners (`R7-C126`) and the third-party QUIC TLS API (`R7-C90`) are OpenSSL-specific. Forks cannot coexist in one build (`R7-C107`), and alternative forks lack API stability or OpenSSL 3 APIs (`R7-C100`, `R7-C101`).
- Item 4 applies the stricter documentation sentence to `WANT_WRITE` and the permissive sentence to `WANT_READ`. Because output draining always succeeds, choosing the stricter rule carries no cost (judgment, `PV-22`).

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-TLS-01` | Satisfied (no Asio) |
| `REQ-TLS-02` | Satisfied (three inputs in Item 2, output draining in Item 3) |
| `REQ-TLS-03` | Satisfied (both `WANT_*` states handled for every operation, Item 3) |
| `REQ-TLS-04` | Satisfied (Item 4) |
| `REQ-TLS-05` | Satisfied (read loop in Item 3) |
| `REQ-TLS-06` | Satisfied (Item 2, pinned to loop thread) |
| `REQ-TLS-07` | Satisfied (connection pinning in ADR-002; both BIO pair ends stay on the same thread) |
| `REQ-TLS-09` | Satisfied (Item 6) |
| `REQ-TLS-10` | Satisfied in rules; actual return behavior depends on `ASM-40` (`PV-20`) |
| `REQ-TLS-12` | Satisfied (Item 5, `RECEIVED_SHUTDOWN` check) |
| `REQ-TLS-44` | Satisfied (Item 9, Revision 3; connections ending without `close_notify` emit an error notification before the close notification for `abort()`, connection errors, and deadline expirations; `stop()` emits no notifications at all; `tls-and-protocols.md` §19.4) |
| `REQ-TLS-42` | Decision Point — structure defined in Item 1; DTLS implementation is decided in ADR-025 |
| `REQ-BUF-01` | Satisfied (ciphertext enters only the send queue) |
| Performance | Tension — per-connection copies for 16 KiB plaintext gathering and BIO pair I/O; measured in `PV-04` (core design) and `PV-22` |
| `ASM-43` (kTLS) | Deferred — Option (c) was rejected; adopting kTLS requires revisiting this decision |

## Consequences (Obligations and Constraints)

1. The transform layer consumes the entire receive view provided by the runtime inside the callback. Any remainder that does not fit in the input BIO is copied into the transform layer's staging buffer (at most one receive buffer in size), and the transform layer requests an internal receive pause from the runtime, tracked separately from user receive pauses (`tls-and-protocols.md` §9, fed back to core design).
   - (Revision 1) Resolved. Core design ADR-006 Item 3 changed receive pause into a per-reason bitset. The transform layer sets and clears only the "transform layer" bit. When the set clears, the first "receive resume" event processes the staged input first.
2. Ciphertext placed into the send queue that did not originate from user plaintext (alerts, KeyUpdate responses, session tickets, `close_notify`) must not be blocked by send limits, while still being counted in byte accounting (fed back to core design).
   - (Revision 1) Resolved with modifications. This output enters via control enqueueing bounded by `K ≤ K_max`. Handshake flights are also control enqueues. Exceeding `K_max` causes the runtime to disconnect with "control output limit exceeded". Ciphertext from user plaintext uses reserved enqueueing. Classification is in Item 8.
3. Audit checks: 0 SSL I/O calls outside `tls_call`; 0 calls to `SSL_set_fd` or `BIO_new_socket`.
4. Explicitly enable `SSL_MODE_AUTO_RETRY`; leave `SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER`, `SSL_MODE_ENABLE_PARTIAL_WRITE`, and `SSL_OP_IGNORE_UNEXPECTED_EOF` disabled.
5. Estimated resident TLS memory per connection: 34K BIO pair + up to 17K input staging + 16K plaintext read buffer + OpenSSL internal buffers. OpenSSL documentation notes ~34K for idle read/write buffers (`R7-C109`, unmeasured). Whether to enable `SSL_MODE_RELEASE_BUFFERS` (same claim) will be decided from `PV-22` measurements. At 10,000 concurrent connections (`ASM-11`), this total adds on top of the core design's 170 MiB of receive buffers and will be presented together during D7 review.

## Cost of Reversal

Low to moderate. Switching from (a) to (b) stays inside the transform layer. Introducing a backend function table later requires splitting the policy compiler (ADR-022) and version branching (ADR-021) per backend, which is moderate. Item 4 is an internal pump rule and low cost.

## Pre-Verification

- `PV-20` `SSL_shutdown` return behavior (`ASM-40`). `tls-and-protocols.md` §12.
- `PV-21` Transport EOF and truncation detection on BIO pairs (`ASM-41`).
- `PV-22` Transform-layer prototype. Run tests for `REQ-TLS-02`–`05`, `09`, and `12` over the simulation backend against OpenSSL 3.5, 4.0, and 4.1. Record whether `WANT_WRITE` ever persists after output draining, whether calling `SSL_read` after a `WANT_READ`-returning `SSL_write` corrupts data, and whether read retries require the same buffer (`ASM-57`).
  - Decision-changing outcomes: if `WANT_WRITE` persists after output draining, revisit switching Item 4 to `DC-07` option (B). If the same-buffer rule is unnecessary for reads, drop the last sentence of Item 3.
  - (Revision 1) Additional measurements: maximum record expansion per TLS 1.2 cipher suite, record count for a single 16 KiB write, receive progress for records larger than 17K (normal max-size vs. oversized records), and the "write output excess" counter from Item 8 classification. Decision-changing criteria are in the `PV-22` row of `tls-and-protocols.md` §12.
- (Revision 1) `PV-34` Verification of the formula for `F` (assumption Candidate D), Item 8.5.

## Conditions to Revisit

- If kTLS or another TLS backend (Schannel, Network.framework) becomes a requirement.
- If OpenSSL changes BIO pair or `WANT_*` semantics (tracked under ADR-021 version tracking).
- If `PV-22` shows copy overhead prevents meeting consumer throughput requirements, at which point option (d) will be evaluated.

## Revision History

- **Revision 1 (2026-12-06).** Aligned with core design Revision 3. Decisions in Items 1–7 unchanged.
  - Items 1 and 3: noted that `R7-C108` for 17K BIO and 16 KiB chunks is TLS 1.3-specific, and added judgment plus `PV-22` verification for whether TLS 1.2 correctness depends on those sizes.
  - Added Item 8: reserved vs. control classification of output, `E` reporting, context reporting of `F`/`t`/`R`, and "handshake complete" / "shutdown complete" notifications. Rationale: ADR-006 Item 1-1 (Revision 3) requires lower layers to declare enqueue paths and report `F`.
  - Consequences 1 and 2: recorded disposition outcomes. Consequence 2's initial request ("unblocked by limits, counted only") was accepted with modification as "control enqueueing, `K ≤ K_max`".
  - Pre-Verification: added TLS 1.2 measurements to `PV-22` and added `PV-34`.
- **Revision 2 (2026-12-06).** Decided API compatibility design items T-06, T-07, and T-10 (`api-compatibility.md` §14) and added Item 9. Items 1–8 unchanged. T-06 requests changing the `adopt_stream_socket` signature in ADR-047 (`tls-and-protocols.md` §19.6 Item 4).
- **Revision 3 (2026-12-06).** Per final values fixed by team-lead, extended the `abort()` error notification in Item 9 to cover plaintext connections as well.
