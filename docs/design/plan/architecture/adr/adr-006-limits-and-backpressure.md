---
doc_id: "NET-ADR-008"
doc_title: "ADR-006 Limits, Backpressure Mechanisms, and Limit-Reached Behavior"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-006 Limits, Backpressure Mechanisms, and Limit-Reached Behavior

- Status: Proposed (2026-12-06, Revision 4)
- Hard to reverse: No (per requirements document marking). However, Item 1 (non-blocking on send saturation) is a public contract
- Related: `runtime-architecture.md` §3.7. ADR-002, ADR-005, ADR-008, ADR-012. `REQ-SEC-04` table in `tls-protocol-security.md`

## Context

- Existing send backpressure is defined only on plaintext `tcp_socket`, the public send path never reaches it, and the default limit is unlimited (`R2-C88`, `R1-C161`). The contract simultaneously states "May block if send queue is full" and "Returns error if send buffer is full" (`R2-C115`).
- Unbounded buffering leads to memory exhaustion (`R6-C98`). Netty and libuv provide watermarks or pending-write-byte queries (`R6-C99`).
- Server session receive caps are counted by message count (`1000 * 2`, `R2-C18`).
- TCP servers and HTTP/1.1 servers have no connection count cap (`R2-C89`, `R2-C49`).
- After an accept failure, if queued connections remain, level-triggered notifications fire again immediately (`R5-C02`, `R5-C23`). The process fd limit is `EMFILE` and the system limit is `ENFILE` (`R5-C23`, `R5-C111`). Linux advises retrying several network errors like `EAGAIN` (`R5-C22`). On Windows, peer reset before accept yields `WSAECONNRESET` (`R5-C73`).
- The default `thread_system` pool queue is unbounded (`R3-C101`). Its `block` policy has no success path (`R3-C30`), and `drop_newest` returns success even when dropping (`R3-C31`). Queued tasks are not drained on stop (`R3-C16`). Restarting replaces an injected queue with the default queue (`R3-C102`). All of these are from static reading (`ASM-02`).
- Default limit values and breach behaviors are specified by the `REQ-SEC-04` table. Row 1 (server-wide concurrent connections): "close the new connection immediately upon accept." Row 21 (per-connection pending send bytes): "send API returns an error."
- Requirements: `REQ-BUF-05`–`REQ-BUF-09`, `REQ-IO-08`, `REQ-IO-09`, `REQ-IO-24`, `REQ-API-19`, `REQ-SEC-04`, `REQ-SEC-05`, `REQ-OBS-05`.

## Options

### When the Send Queue Limit Is Reached
- (a) Reject immediately with an error. Pros: never blocks. Cons: caller decides whether to retry or drop.
- (b) Block the caller up to a timeout. Cons: conflicts with `REQ-IO-24`. If `send` blocks inside a callback, it blocks the loop, and because draining also runs on that same loop, it deadlocks (ADR-002).
- (c) Drop oldest data. Cons: silently loses data on a stream, violating `REQ-BUF-02`.

### When the Receive Queue Limit Is Reached
- (a) Stop reading on that connection and rely on TCP flow control.
- (b) Close the connection (legacy behavior, `R2-C18`).

### When the Connection Count Limit Is Reached
- (a) Defer accept and leave connections in the backlog. Cons: edge-triggered backends will not re-notify, so another trigger is needed. Once the backlog fills, the kernel handles it.
- (b) Close immediately upon accept (`REQ-SEC-04` row 1).

### Executor Backpressure
- (a) Enforce a runtime-maintained cap.
- (b) Rely on `thread_system` pool queue limits and policies. Forbidden by `REQ-BUF-09`.

## Decision

### 1. Send Queue Limit: Immediate Error, Never Block
- Each connection tracks "bytes held by the send path," which is the sum of chunks in the send queue and bytes held by the transform layer (TLS) (ADR-005 Item 3).
- Before enqueueing, `send` checks whether (current bytes + new bytes) exceeds the cap. If so, it enqueues nothing and returns a "send queue full" error, distinct from the "connection closed" error (`REQ-API-19`). A single `send` is never partially accepted (partial acceptance would break peer framing).
- UDP sockets follow the same rule: apply the same byte cap to the datagram queue and return an error when exceeded rather than dropping (answers the open question "if UDP send is blocked, drop or queue?"). Judgment: silent dropping matches the legacy defect class "return success while dropping" (`R3-C31`).
- Cap and high-watermark values are defined by `REQ-SEC-04` row 21; the runtime only consumes the configured values. "Unlimited" can never be the default and may only be selected explicitly ("finite defaults" in `REQ-SEC-04`).

### 1-1. Send Accounting for Layered Connections: Reserved Enqueue and Control Enqueue (Revision 3)

TLS/protocol design requested "check once at the top-level `send`, and let lower layers account without re-checking" (`tls-and-protocols.md` §15 item 3, ADR-024 Item 3). Allowing unchecked enqueueing unconditionally could breach the cap. It is therefore accepted in modified form: unchecked enqueueing is permitted only through the two paths below, both of which have explicit closed-form bounds.

Notation:
- `C`: send cap (`REQ-SEC-04` row 21).
- `B`: data counter. Sum of data bytes in the send queue, data bytes held by the transform layer (plaintext queue, in-progress write chunk), and unconsumed reservations.
- `K`: control counter. Control bytes currently in the send queue (item (b) below).
- `R` = 2^14 + 256 bytes: maximum size of one encrypted record. A plaintext fragment does not exceed 2^14 bytes, and an encrypted record is at most 256 bytes larger than plaintext (`R7-C108`). **The basis for this value is TLS 1.3 only** (`R7-C108`, RFC 9846). The value for TLS 1.2 connections is not in the research corpus, so TLS 1.2 connections follow "Values for TLS 1.2 Connections" below (`ASM-100`).

**(a) Reserved Enqueue: User Data and Its Framing.**
1. Top-level public `send` (for message `m`) computes reservation `r(m)`:
   - `r(m) = f(m) + e(f(m))`
   - `f(m)`: byte count including framing, computed by the protocol layer as an upper bound not smaller than the actual framed byte count. Without a protocol layer, `f(m) = |m|`.
   - `e(n) = E × (⌈n / 2^14⌉ + 1)`. Added only when TLS is present; 0 otherwise. For TLS 1.3 connections, `E = 256` (TLS 1.3 basis only, `R7-C108`). For TLS 1.2 connections, `E` follows the section below.
   - Reason for `+1` (judgment): Because the pump gathers 16 KiB at a time from the plaintext queue, a single message may straddle one extra record boundary at the start and end. When multiple messages share a record, each message reserves the record expansion separately; this over-reservation errs on the safe side.
2. There is a single check: `B + r(m) ≤ C`. If exceeded, enqueue nothing and return "send queue full" (same as Item 1). If passed, `B += r(m)`.
3. Lower layers (framing output, TLS plaintext enqueue, ciphertext enqueue) enqueue without re-checking and deduct the actual bytes from that message's reservation. When the message's final byte enters the send queue, release any remaining reservation.
4. Enqueueing beyond the reservation is a programming error: debug builds catch it with an assertion; other builds immediately close the connection and increment a counter. This rule covers two targets: protocol-layer `f(m)` calculation, and enqueueing on connections without a transform layer (Revision 3 addendum 2). The transform layer (TLS) splits any write output exceeding `k + E` into control enqueue (`tls-and-protocols.md` §3.5 rule 3), so transform-layer enqueueing structurally cannot exceed its reservation; instead, the `tls.write_output_excess` counter tracks that portion. This rule applies to both TLS 1.3 and TLS 1.2.
5. Result: `B ≤ C` always holds on the data path. Unchecked enqueueing cannot exceed the cap.

**(b) Control Enqueue: Output Not Originating from User `send`.**
1. Two categories are covered:
   - TLS internal output: handshake flights, alerts, `close_notify`, `KeyUpdate` responses, session tickets.
   - Protocol-layer automatic responses: WebSocket Pong and Close responses, HTTP error responses (`send_then_close`).
2. Control enqueue is not checked against `C`. Instead, each connection tracks `K` separately and enforces `K ≤ K_max`. If an enqueue would exceed `K_max`, immediately close the connection with a "control output limit exceeded" error and increment the counter.
3. Condition that `K_max` must satisfy: `K_max ≥ F + R × (t + 2)`
   - `F`: maximum bytes of one local handshake flight, determined by TLS context configuration (certificate chain, etc.). Computed and reported by the TLS layer when creating the context (method in TLS design, `PV-22`).
   - `t`: number of session tickets sent by the server. Default is 0 (ADR-022); 2 when enabled (`R7-C41`).
   - `2`: one alert and one `close_notify`. No SSL calls are made after a fatal error, so there is at most one alert (ADR-020 Item 6).
   - For TLS 1.2 connections, use `R12` instead of `R` (see "Values for TLS 1.2 Connections").
   - When this condition holds, a connection with a well-behaved peer will not hit `K_max`. It is hit only when a peer repeatedly sends `KeyUpdate` requests or Pings without reading our output.
4. Default value: `K_max = F + R × (t + 2) + 64 KiB`. For plaintext connections without a transform layer, `F = 0`, `t = 0`, and there is no TLS term, so default `K_max = 64 KiB` (Revision 3 addendum 2), covering plaintext WebSocket Pong/Close responses and HTTP error responses. `F`, `t`, and `R` are computed and exposed by the TLS context (`tls-and-protocols.md` §3.6). The 64 KiB headroom for Pong and `KeyUpdate` responses is provisional (no evidence). Finalization method: attack patterns in `PV-13` and normal interoperability measurements in `PV-22`.
5. `K` is not counted in `B`, so control output does not block user `send` checks. Conversely, user data does not block control output (satisfying the requirement that TLS internal output enqueueing not be blocked by the data cap).

**Values for TLS 1.2 Connections (Revision 3 addendum).**
- Basis: The TLS 1.2 record size upper bound is not in the research corpus, so it is tracked as `ASM-100`: "Under the TLS 1.2 suites permitted by ADR-022 (ECDHE+AEAD), per-record expansion does not exceed 256 bytes."
- Values used prior to verification:
  - On TLS 1.2 connections, `E` is configurable parameter `E12`, and `R` is `R12 = 2^14 + E12`.
  - Default `E12` is provisionally 2048 (8× the TLS 1.3 value, no evidence). Judgment: chosen generously so reservations do not run short even if expansion exceeds 256; the only cost of over-reservation is reaching the send cap slightly earlier.
  - Final value is determined by `PV-13` measurements.
  - `E` applies to `send` calls after the handshake completes and the negotiated version is known. `send` calls arriving during the handshake reserve using `E12`. Judgment: the larger value is safer while the version is unknown. However, if the context's minimum version is TLS 1.3, TLS 1.2 cannot be negotiated, so `E = 256` from the start; the transform layer reports this from the context (Revision 3 addendum 2).
- Handling reservation excess prior to verification:
  - If reserved enqueue exceeds its reservation, follow rule (a)-4 except do not abort on TLS 1.2 connections; transfer the excess bytes to control counter `K` and increment the "reservation excess (TLS 1.2)" counter.
  - Thus `B ≤ C`, `K ≤ K_max`, and `B + K ≤ C + K_max` still hold. The connection is closed only if `K` (including the excess) exceeds `K_max` (control output limit exceeded).
  - Judgment: If `ASM-100` turns out false, it must not manifest as an abort on a user connection; instead it must surface through counters and `PV-13`.
  - The "abort as programming error" in (a)-4 applies only to protocol-layer `f(m)` and enqueueing on connections without a transform layer (see (a)-4 above).
- Impact if `ASM-100` is false:
  - (1) If `E12` is smaller than actual expansion, reservations fall short. The overflow goes to `K`, so `B > C` never occurs, but `K` headroom shrinks and a normal connection could close with "control output limit exceeded."
  - (2) The receive buffer lower bound in ADR-005 Item 4 could be smaller than a single TLS 1.2 record (see ADR-005).
- Verification task: `PV-13` (together with `PV-22`).

**Per-Connection Send Memory Upper Bound.** Total send bytes held by the send queue and transform layer never exceed `B + K ≤ C + K_max`.

**Watermarks.** Watermark notifications in Item 2 are evaluated against `B + K`.

### 2. Watermark Signals
- Provide high and low watermarks. Emit a "writability changed" notification once when bytes cross above the high watermark and once when they drop below the low watermark (`REQ-BUF-06`). Notifications are invoked as user callbacks on the connection's loop thread (serialized with other callbacks).
- Crossing above is determined during enqueue (any thread); dropping below is determined during drain (loop thread). The enqueue side records only the "crossed" state under the send lock and posts the notification to the loop.
- Default watermark values use `REQ-SEC-04` row 21 (high watermark 1 MiB) and the legacy low watermark (256 KiB, `R2-C88`). If SEC design specifies a different default low watermark, follow SEC.

### 3. Receive Queue Limit: Pause Reading
- Because ADR-002 invokes callbacks directly on the loop, received bytes buffered inside the runtime awaiting callback delivery never exceed one receive buffer per connection (`REQ-BUF-07`). If the callback is slow, the loop does not issue the next read and TCP flow control throttles the peer.
- The runtime provides per-connection "pause receive" and "resume receive" operations so users can pause reading while processing data elsewhere. This is new functionality without a corresponding requirement (returned to `runtime-architecture.md` §14).
- **Set of pause reasons (Revision 3).**
  - Receive pause is a set of per-reason flags with three reasons: user, transform layer (when the TLS input stash is full), and protocol adapter (when the upper layer cannot accept data).
  - A receive operation is issued only when the set is empty. Each actor sets and clears only its own flag; user resume does not clear a transform-layer pause.
  - When clearing a flag empties the set, the loop first delivers a "receive resumed" event to the transform layer so it processes stashed input first (`REQ-TLS-05`), and only then issues the next receive operation.
- Bytes buffered by upper layers (TLS input, WebSocket message reassembly, HTTP body) are capped by each layer's own limits (`REQ-SEC-04` rows 4–8, 13, 15), separate from runtime limits.

### 4. Connection Count Limit: Close Immediately upon Accept
- Each listener counts "open connections." Closing connections remain counted until their cleanup function (ADR-004 Item 4) finishes.
- A connection accepted while at the cap is not delivered to the user; it is closed immediately via abortive close (`REQ-SEC-04` row 1, `REQ-BUF-08`), and the limit counter is incremented.
- To support per-remote-address caps (`REQ-SEC-04` row 2), listeners may maintain a per-remote-address count table. Values and enablement are decided by SEC design.
- **Connections in handshake (Revision 3).**
  - The open connection count is incremented upon accept completion. Connections undergoing transform-layer handshake are counted, as are per-remote-address counts. Although the connection callback fires after handshake and post-handshake checks complete (`runtime-architecture.md` §5.2), connection counting starts earlier.
  - Maintain a separate cap `H` for connections currently in handshake (applies only to listeners with a transform layer). When `H` connections are in handshake, immediately abortive-close newly accepted connections and increment the counter.
  - Each slot is cleared within the handshake deadline `T_hs` (`REQ-SEC-04` row 16, `REQ-TLS-14`).
  - Therefore, with total cap `N`, at least `N − H` slots always remain available for post-handshake connections. A peer that only opens handshakes can occupy at most `H` slots, each for at most `T_hs`.
  - Default `H` is provisionally `⌈N / 4⌉` (no evidence). Finalize by measuring normal concurrent handshakes under load testing. Values and configuration surface are decided by ADR-023 (TLS design) and SEC; the runtime provides the mechanism only.
  - Option comparison:
    - (i) Separate cap `H`: chosen.
    - (ii) Evict the oldest handshaking connection when the total cap is reached: rejected; an attacker could evict legitimate clients' in-progress handshakes (judgment).
    - (iii) No separate cap: rejected; a peer opening handshakes only could fill `N` and block all new connections for `T_hs`.
  - Remaining tension: An attacker continuously filling `H` slots can still reject new TLS connections; per-remote-address caps mitigate this. Return a request to add a row to `REQ-SEC-04`.

### 5. Accept Errors
- `EAGAIN`/`EWOULDBLOCK`: wait for the next readiness notification (`REQ-IO-03`).
- Transient errors (`ECONNABORTED`, Linux man page retryable error list, Windows `WSAECONNRESET`): ignore and immediately issue the next accept (`REQ-IO-08`, `R5-C22`, `R5-C73`).
- Resource errors (`EMFILE`, `ENFILE`, `ENOBUFS`, `ENOMEM`): pause accepting on that listener and arm a timer; when the timer expires, retry accept. Judgment: on edge-triggered backends, unaccepted connections may not generate a new notification, so the timer provides the retry trigger. The wait duration is provisionally 100 ms (no evidence; finalize by measuring CPU usage and recovery latency in the `REQ-IO-09` test). This satisfies `REQ-IO-09`. Increment the accept-failure counter and emit a warning log (subject to ADR-012 rate limiting).

### 6. Executor Backpressure: Runtime Counts, Does Not Rely on Pool Queue
- The runtime I/O path never submits tasks to the `thread_system` pool (ADR-002, ADR-009).
- The only task submitted to the pool is name resolution (ADR-008). The runtime counts concurrent resolution tasks submitted to the pool, capped at the number of resolver workers. Excess requests are held in a runtime-owned wait list, which itself has a cap (provisional value 1024; no evidence; finalize by measuring consumer concurrent connect initiation rate). When the wait list is full, immediately complete the resolution operation with a "resource exhausted" error.
- Consequently, queued unexecuted pool tasks never exceed the resolver worker count (stricter than `REQ-BUF-09`'s "connections × constant" bound).
- Silent task drops (`R3-C31` `drop_newest`, `R3-C16` undrained tasks on stop) are prevented as follows: (1) The execution environment (ADR-009) creates the resolver pool directly with the default unbounded queue; user-injected pools, queues, or user `IExecutor` passed for offloading are never used for resolution. (2) The pool is never restarted (`REQ-RT-16`). (3) The runtime tracks every submitted resolution task in its pending operation table and completes pending operations as cancelled on stop regardless of whether the pool executed them (ADR-003 Item 8); if the pool runs the task later, its result is discarded.

### 7. Limit Observability
- Maintain an activation counter per limit: send rejection, control output limit exceeded, reservation excess (programming error), watermark crossings, receive pause (per reason), connection cap rejection, handshake cap rejection, per-remote-address rejection, accept resource error, resolver wait-list rejection, and each deadline expiration (ADR-007). Counter names distinguish each limit type (`REQ-OBS-05`).

### 7-1. Zero and Off in Configuration Values (Revision 4, `REQ-SEC-12`)

Across all user-reachable configuration paths (public limit structs, `runtime_options`, per-connection settings), 0 and negative values never mean off or unlimited. Off and unlimited are selected only via named values, and a single configuration validation function translates them into internal representations (same rule as ADR-007 Item 8). Each value defined by this design behaves as follows:

| Value | Defined In | 0 | Off / Unlimited |
|-------|------------|---|-----------------|
| Five per-connection deadlines and handshake deadline | ADR-007 Item 8, ADR-023 | Creation error | Named value only (`deadline::off`, illustrative) |
| Send cap `C`, watermarks, receive cap, connection cap `N`, per-remote-address cap, `H`, `K_max`, `E12` | ADR-023 (public surface), this ADR Items 1–4 | Never interpreted as off; acceptance governed by ADR-023 Item 2 | `unlimited` only; disallowed values per ADR-023 Item 2 |
| Resolver wait-list cap (Item 6) | This ADR, `runtime_options` | Creation error | None. Judgment: unbounded wait lists allow resolution requests to consume unbounded memory |
| Resolver / offload worker count | ADR-008 Item 2, ADR-009 Item 3-11 | Creation error (≥ 1) | None |
| Loop count | ADR-002 Item 1 | Creation error (≥ 1) | None |
| Iteration budget | ADR-002 Item 5 | Creation error | None. Judgment: disabling removes the guard against one connection monopolizing the loop (`REQ-RT-21`, `REQ-SEC-05`) |
| Accept retry interval (Item 5) | This ADR | Creation error | None. Judgment: 0 would spin-retry accept continuously during resource errors |
| Warning rate limit (ADR-012 Item 2) | ADR-012 | Creation error | None. Judgment: disabling lets remote input dictate log volume (`REQ-OBS-09`) |

- Judgment: For values without an "off" option, 0 is rejected as an error rather than silently clamped to a minimum. Silent clamping causes runtime behavior to diverge from user-specified values, creating confusion analogous to `REQ-API-14` (forbidding unread configuration).
- The ranges of values without an "off" option in the table above are design judgments. Because these values sit outside the `REQ-SEC-04` table, `REQ-SEC-12` does not directly mandate them; applying the same rule eliminates "0 means off" settings across the entire runtime.

### 8. Failure Isolation per Connection
- When a connection hits a limit or deadline, only that connection is closed; processing of other connections continues. The iteration budget (ADR-002 Item 5) prevents one connection's load from monopolizing the loop (`REQ-SEC-05`).

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-BUF-05`, `REQ-API-19` | Satisfied (Item 1) |
| `REQ-BUF-06` | Satisfied (Item 2) |
| `REQ-BUF-07` | Satisfied (Item 3) |
| `REQ-BUF-08` | Satisfied (Item 4, close immediately upon accept) |
| `REQ-BUF-09` | Satisfied (Item 6). The upper bound is "number of resolver workers" |
| `REQ-IO-08`, `REQ-IO-09` | Satisfied (Item 5) |
| `REQ-IO-24` | Satisfied (Item 1, non-blocking) |
| `REQ-SEC-04` rows 1, 2, 21 | Satisfied (provides the mechanism; values are defined by SEC) |
| `REQ-SEC-05` | Satisfied (Item 8) |
| `REQ-SEC-12` (limits) | Satisfied (Item 7-1: in public configuration paths, 0 is not off and off/unlimited are named values only; accepted values on the public surface are defined in ADR-023 Item 2) |
| `REQ-OBS-05` | Satisfied (Item 7) |
| Legacy contract "May block if send queue is full" (`R2-C115`) | Tension (not followed; chose `REQ-IO-24`; candidate for the behavioral change list) |
| `REQ-BUF-08` "defer accept" option | N/A (not chosen; aligned with `REQ-SEC-04` row 1) |

## Consequences (Obligations and Constraints)

1. Public API send saturation behavior (API decision 4.5) can only be "immediate error." "Block then error" is not provided by the runtime due to `REQ-IO-24` and ADR-002.
2. Public error codes must include a "send queue full" value distinct from "connection closed." The `common_system` -600 range lacks this constant (`R3-C84`); API design decides which constant to use.
3. Upper layers (TLS, protocols) report the send bytes they hold to the connection's counter and maintain their own receive limits separately.
4. Limit values are passed via configuration. The configuration surface (per-server structs vs. shared limit object, `DC-10`) is decided by SEC and API design. When omitted, the runtime uses SEC defaults rather than failing creation.
5. Deadlines (read idle) continue ticking while receive is paused; pausing too long may close the connection on read-idle timeout. Whether to pause read-idle deadlines during receive pause will be decided after observing consumer usage in `PV-04` (currently not paused).

## Cost of Reversal

Low to medium. Mechanisms are internal; Item 1 (non-blocking) and Item 2 (notification shape) are public contracts and therefore medium cost.

## Pre-Verification

- Tests for `REQ-BUF-05`–`08` and `REQ-IO-09` serve as confirmation tests. Provisional values (accept retry 100 ms, resolver wait list 1024) are measured during `PV-02`.
- `PV-13` Send accounting upper-bound verification (Item 1-1, Revision 3). Inject "peer stops reading" on the simulation backend and measure peak values of `B`, `K`, and `B + K`. Details and decision-changing outcomes are in `runtime-architecture.md` §13.

## Conditions for Re-Evaluation

- If consumer code is found that relies on blocking during send saturation (`R4-C107` notes that vendored backpressure APIs are unused, though that supplementary sentence was not cross-verified).
- If SEC design changes connection-cap behavior to "defer accept."
- If a configuration dispatching callbacks onto another executor (ADR-002 re-evaluation condition) is added; a receive queue would then exist and Item 3's byte cap must be enforced on that queue.

## Revision History

- **Revision 1 (2026-12-06).** Aligned with ADR-009 Revision 1 by changing the resolver pool owner in Item 6(1) from "runtime" to "execution environment," and added that user `IExecutor` is not used for resolution. Decision unchanged.
- **Revision 3 (2026-12-06).** Incorporated items returned by TLS/protocol design (`tls-and-protocols.md` §15).
  - Added Item 1-1 (§15 item 3): Restricted unchecked enqueueing to "reserved enqueue" and "control enqueue" with bounds `B ≤ C`, `K ≤ K_max`, and total `C + K_max`.
  - Item 3 (§15 item 2): Changed receive pause to a per-reason flag set.
  - Item 4 (§15 item 4): Counted connections in handshake and added separate handshake cap `H`.
  - Item 7: Added counters.
- **Revision 3 Addendum (2026-12-06).** The basis (`R7-C108`) for `e(n)` and `R` in Item 1-1 is TLS 1.3 only, whereas ADR-022's `standard` profile also allows TLS 1.2. Updated as follows:
  - Made TLS 1.2 values (`E12`, `R12`) configurable with a provisional default of 2048.
  - On TLS 1.2 connections, reservation excess does not abort; it is transferred to `K`.
  - Added `ASM-100` and appended verification to `PV-13`.
- **Revision 3 Addendum 2 (2026-12-06).** Incorporated the final 3 items returned by TLS/protocol design (`tls-and-protocols.md` §15 items 11–13).
  - 11: Accepted. Contexts with minimum version TLS 1.3 use `E = 256` even before handshake completion.
  - 12: Accepted. Default `K_max` for plaintext connections is 64 KiB.
  - 13: Accepted. Reservation-excess abort applies only to `f(m)` and enqueueing on connections without a transform layer; transform-layer excess goes to control enqueue.
  - Updated the TLS 1.2 addendum paragraph accordingly to remove "keep abort on TLS 1.3 connections."
- **Pre-Verification Alignment (2026-12-06).** Added `PV-13` to the Pre-Verification section; Item 1-1 already relied on it but it was missing from the section (traceability table §4.1).
- **Revision 4 (2026-12-06).** Aligned with new requirement `REQ-SEC-12` and ADR-023 Revision 4 (public deadline 0 as creation error) following the second cross-review. Disposition record in `reviews/v2-plan/dispositions/arch-core.md`. Added Item 7-1 specifying the meaning of 0 and presence of off/unlimited for each runtime setting, and added the `REQ-SEC-12` row to the satisfaction table.
