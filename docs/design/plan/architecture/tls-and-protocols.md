---
doc_id: "NET-ARCH-007"
doc_title: "TLS Integration, Security Defaults, and Protocol Layer Architecture"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# TLS Integration, Security Defaults, and Protocol Layer Architecture

> Status: Proposed (2026-12-06, Rev 1: reflects Core Design Rev 3, Rev 2: API Compatibility Design T-01~T-12 rulings, Rev 3: reflects API Compatibility Design Rev 1 and finalization, Rev 4: reflects 2nd cross-review). Not yet approved by the user. Changes are listed in the "Revision History" at the end.
> Conventions: `../../meta/plan-conventions.md`. Scope: `../charter/scope.md` (written on top of recommendations D2, D3, and D6 in Section 6).
> Inputs: `../requirements/tls-protocol-security.md` (Section 4 `DC-01`~`DC-15`), `index.md` Section 3.2 (X-08, X-09) & Section 4, `testability-build.md` (`REQ-TST-03`, `06`, `12`), `runtime-architecture.md` (especially Section 15.1), ADR-002, 003, 004, 005, 006, 007.
> Decisions are in `adr/ADR-020`~`ADR-027`. ADR-028~ADR-039 are reserved (for decision-point outcomes). Public API compatibility and packaging are specified in ADR-040 and later. This document records the constraints placed on that design in Section 16.

## 0. How to Read This Document

- "Judgment" denotes content that does not follow directly from an investigation claim. The rationale is included alongside it.
- `PV-20`~`PV-36` are pre-verifications to be completed before finalization (Section 12). Their numbering does not overlap with `PV-01`~`PV-15` of the core design.
- `J-1`~`J-4` are protocol-scope decision points (ADR-025).
- Names (`tls_call`, `secret_bytes`, `CONTROL_POINT`, etc.) are illustrative examples. They do not fix exact shapes.
- This document does not claim "following this design guarantees standards conformance." The protocol requirements are attack-surface-focused MUSTs selected by R8 and are not exhaustive (`ASM-52`, `REQ-PRT-01`). The basis for conformance is the exhaustive MUST checklist created per protocol before implementation and its corresponding tests (Section 10.3).

## 1. Pillars of the Design

1. **TLS is a connection transform layer that moves ciphertext via a BIO pair.** It does not touch sockets. Every engine call goes through a single wrapper function (ADR-020).
2. **TLS policy is compiled into OpenSSL configuration in one place.** Transports receive only an immutable context. The same policy value produces the same configuration across all transports (ADR-022).
3. **Names implying security are bound to TLS via types and tables.** Plaintext is used only when chosen explicitly by name (ADR-022 item 8).
4. **Protocols are split into an I/O-free core and an adapter.** Limit checks live at five categories of enforcement points in the core, and errors are returned by value to the adapter (ADR-024).
5. **Controls, configuration fields, enforcement points, and tests are bound by the same identifier.** Mutation builds demonstrate that controls actually operate (ADR-023).
6. **Only protocols used by consumers are built now.** HTTP/2, gRPC, QUIC, and DTLS are decided at decision points (ADR-025).
7. **Secrets live in a dedicated type, cryptographic randomness goes through one function, and key logging is blocked in three layers in release builds** (ADR-027).

## 2. Layers and Scope

### 2.1 Layer Diagram

![TLS and Protocol Layer Architecture](../assets/diagrams/tls-protocol-layers.svg)

### 2.2 Protocol Scope for This Phase (ADR-025)

| Build Now | Decision Points | Excluded |
|-----------|-----------------|----------|
| TLS over TCP, UDP (plaintext), HTTP/1.1 parser and client, WebSocket client & server, HTTPS, WSS | J-1: HTTP/1.1 server, HTTP compression, permessage-deflate, LZ4. J-2: HTTP/2, gRPC. J-3: QUIC. J-4: DTLS | h2c, reliable UDP (experimental) |

Rationale and per-protocol fact tables are in ADR-025. Sections 3–11 of this document design the "Build Now" column. Components behind decision points have only their slots and constraints documented (Section 10.4).

## 3. Structure of the TLS Transform Layer (ADR-020)

### 3.1 Components

| Component | Responsibility | Ownership | Thread |
|-----------|----------------|-----------|--------|
| `tls_client_context`, `tls_server_context` | One `SSL_CTX`, policy copy, summary of applied settings. Immutable | Shared ownership (connections using the context and users) | Construction on any thread; read-only afterward |
| `stream_tls_transform` | One connection's `SSL`, BIO pair, plaintext queue, in-flight write chunk, plaintext read buffer, stashed input buffer, shutdown state | "TLS engine owner" in the connection internal state (ADR-004 item 4) | That connection's loop thread only |
| `tls_call` | Wraps a single SSL I/O call with error-queue clearing, return value, `SSL_get_error`, reason, and output delta | Function | Loop thread |
| `pump` | On each event, runs in the same order: feed input → handshake or write/read → drain output | Function | Loop thread |
| `ossl_compat` | OpenSSL calls that differ by version | Single file | - |

### 3.2 Byte Pipeline

![TLS Transform Layer Byte Pipeline](../assets/diagrams/tls-byte-pipeline.svg)

- The transform layer never invokes socket write syscalls (ADR-005 consequence 3, `REQ-BUF-01`).
- Output draining always runs after `tls_call`. Thus, even on a successful return, any generated output goes to the send queue (`REQ-TLS-02`).
- Reading loops until `WANT_READ`. On a receive-resume event, it also runs without new ciphertext (`REQ-TLS-05`).

### 3.3 Per-Connection Memory Upper Bounds

| Location | Upper Bound | Basis |
|----------|-------------|-------|
| Runtime receive buffer | 17 KiB (provisional) | ADR-005 item 4 |
| BIO pair input & output | 17K each | `R7-C16` |
| Stashed input buffer | One receive buffer | ADR-020 consequence 1 |
| Plaintext read buffer | 16 KiB | Max record plaintext 2^14 (`R7-C108`, TLS 1.3 statement) |
| In-flight write chunk | 16 KiB | Same |
| Plaintext queue + data bytes in send queue | `B ≤ C` (`REQ-SEC-04` row 21) | ADR-006 item 1-1 (a) |
| Control bytes in send queue | `K ≤ K_max` | ADR-006 item 1-1 (b), Section 3.5 |
| OpenSSL internal buffers | Documented ~34k (not measured) | `R7-C109` |

The receive side is bounded by the sum of the fixed sizes above. The send side is bounded by `B + K ≤ C + K_max` (Rev 1; originally stated "may exceed the send limit by TLS's own output and record headers/tags"). At 10,000 concurrent connections (`ASM-11`), resident memory for TLS connections adds roughly 100 KiB per connection on top of the core design's 170 MiB of receive buffers (estimated; measured in `PV-22`).

**Do the sizes above hold on TLS 1.2 connections? (Rev 1).** The size basis `R7-C108` (max plaintext 2^14, expansion 256) is a TLS 1.3 statement. The `standard` profile also allows TLS 1.2 (ADR-022 item 3). TLS 1.2 values are not in the investigation (core design `ASM-100`). Each location is evaluated below.

| Location | Is the size a correctness condition in TLS 1.2? | Ruling |
|----------|-------------------------------------------------|--------|
| BIO pair output 17K | No (judgment). If a record from a 16 KiB write exceeds 17K, `SSL_write_ex` returns `WANT_WRITE`, and per item 4 the same write is retried after draining output. Progress completes within the same pump | Verify in `PV-22` |
| BIO pair input 17K, stashed input (one receive buffer) | No (judgment). If OpenSSL moves incoming bytes from the input BIO into its own read buffer, receive progresses even if a single record exceeds 17K. This behavior is not in the investigation (Assumption Candidate E, Section 14 item 9) | Verify in `PV-22`. If it does not progress, align the stash bound with the TLS 1.2 max record size alongside core design ADR-005 item 4's lower bound |
| Plaintext read buffer 16 KiB | No. Plaintext larger than the buffer remains inside SSL and is drained by the read loop in 3-b | Size affects performance only |
| Plaintext write chunk 16 KiB = one record | Send-byte accounting classification (Section 3.5) relies on this assumption. If one write in TLS 1.2 produces two or more records, the extra expansion goes into control accounting (Section 3.5 rule 3). The upper bound is not violated; only control headroom shrinks | Measure records per write in `PV-22` |
| Reserved expansion `E` | 256 for TLS 1.3 (`R7-C108`). Configurable `E12` for TLS 1.2 (provisional 2048, core design ADR-006 item 1-1 supplement) | `PV-13`, `PV-22` |

### 3.4 OpenSSL Versions (ADR-021)

- Minimum 3.5. Version-dependent calls live in a single file `ossl_compat` (expected hostname, error queue, DTLS listener). A runtime MAJOR mismatch produces a context-creation error. The CI matrix covers the supported version list (currently 3.5, 4.0, 4.1).

### 3.5 Send Output Classification: Reserved Enqueue and Control Enqueue (Rev 1)

Core design ADR-006 item 1-1 restricts un-checked enqueues to two paths. The transform layer must identify which path applies to every byte placed in the send queue (ADR-005 item 3). The rules are:

1. **Entries in the plaintext queue carry a tag.** Plaintext derived from a user message (including framing) carries that message's reservation tag. Plaintext for automatic protocol replies carries a "control" tag.
2. **A single write chunk contains only one kind.** When `pump` gathers up to 16 KiB, it breaks the chunk whenever the tag kind (reserved vs. control) changes. Multiple reserved messages may be coalesced into one chunk.
3. **Partition the output delta `g` after `SSL_write_ex`.** Let `k` be the chunk's plaintext byte count and `E` the expansion value for the negotiated version.
   - Reserved chunk: enqueue `min(g, k + E)` as data. Deduct each message's plaintext bytes from that message's reservation, and deduct the expansion portion from the message owning the first plaintext byte of the record. Any remainder `g − (k + E)` is enqueued as control and increments the "write output excess" counter.
   - Control chunk: enqueue all `g` bytes as control.
4. **Output deltas from all other calls are control enqueues.** This covers deltas after `SSL_do_handshake`, `SSL_read_ex`, and `SSL_shutdown` (handshake flights, alerts, KeyUpdate responses, tickets, close_notify).
5. **Why deductions never exceed the reservation.** Among the records touched by a message's bytes, at most `⌈n / 2^14⌉` records have their first plaintext byte in that message, because the entire message enters the plaintext queue at once and chunks are contiguous 16 KiB slices (judgment). The reserved expansion is `E × (⌈n / 2^14⌉ + 1)` (ADR-006 item 1-1). Therefore, rule 3's deduction cannot exceed the reservation.
6. **What the remainder bytes in rule 3 are.** In TLS 1.3, a single data record cannot exceed `k + 256` (`R7-C108`). Thus any remainder is a control record emitted in the same call (e.g., a deferred KeyUpdate response). Data is never miscounted as control (judgment). In TLS 1.2, if `E12` is smaller than actual expansion or one write splits into two records, data excess is counted as control—matching the core design's TLS 1.2 handling (spill excess to `K` and increment counter).
7. **Where the reservation-overrun assertion lives.** Because of the rules above, transform-layer enqueues structurally cannot exceed the reservation. The "reservation overrun is a programming error" assertion in ADR-006 item 1-1 (a)-4 catches bugs in the protocol layer's `f(m)` calculation (Section 8.2).
8. **Reporting `E`.** The transform layer reports the `E` to be used by top-level `send`. Before the handshake completes, it is `E12` (ADR-006 item 1-1 supplement). We propose to the core design that when the context's minimum version is TLS 1.3 (`messaging`, `quic` profiles), `256` be used from the start (Section 15 item 11).

### 3.6 Maximum Handshake Flight Bytes `F` (Rev 1)

In the core design's `K_max ≥ F + R × (t + 2)` (ADR-006 item 1-1), `F` and `t` are determined by the TLS context. At creation time, the context computes and exposes `F`, `t`, and `R`. The runtime uses these values to derive the default `K_max` for connections using that context.

- `t`: `2` if session tickets are enabled on a server context (`R7-C41`), `0` if disabled (default, ADR-022 item 5). `0` for clients.
- `R`: `2^14 + 256` if only TLS 1.3 is allowed; `R12 = 2^14 + E12` if TLS 1.2 is allowed. Judgment: because this is fixed before negotiation, the larger value is used.
- `F` has no calculation basis in the investigation; it depends on certificate chain length. Therefore, the following formula is used **provisionally**:
  - `F = Σ(DER length of each certificate in the chain to send) + Σ(DER length of CA names to send when requesting client auth) + F0`
  - Chain items are the server chain for servers, or the client chain for mutual-auth clients. Because the chain is loaded at context creation, its length is known.
  - `F0` is a constant covering non-certificate messages (ClientHello or ServerHello, extensions, key exchange, signatures, Finished, HelloRetryRequest, TLS 1.2 ServerKeyExchange, etc.) and record headers. Provisional value: 16 KiB (no empirical basis). Judgment: the largest non-certificate messages are key shares and signatures, and this value is expected to provide ample margin.
  - Chain sending is restricted to the chain explicitly supplied by the user. Whether OpenSSL auto-builds and appends chain certificates from the trust store—and the setting to disable it—is not in the investigation (needs verification, `PV-34`). If OpenSSL appends certificates, the formula's chain length would be too small.
- Assumption Candidate D (Section 14 item 9): `F` from the formula above is at least the maximum consecutive handshake bytes our side sends on a connection without waiting for a peer reply.
- Verification is performed by `PV-34`. If a formula cannot bound `F`, then per core design `PV-13`'s rule, `F` becomes a measured-limit configuration field located in `tls_limits` (ADR-023 item 2).
- Plaintext connections have `F = 0`, `t = 0`. Their default `K_max` is defined in ADR-023 item 2.

## 4. TLS State Machine

### 4.1 Inputs (Events)

| Event | Source |
|-------|--------|
| E1 Transport established (client connect complete, server accept complete) | Runtime (connect/accept path in Section 5.2) |
| E2 Ciphertext arrived (borrowed view) | Runtime receive completion |
| E3 Plaintext enqueued | User `send` (any thread) → posted to loop |
| E4 Transport EOF (peer FIN) | Runtime; distinct event from error |
| E5 Close requested (full shutdown / fast close) | User `close()` → posted to loop |
| E6 Cleanup (abort, error, stop, destruction) | Runtime cleanup function (ADR-004 item 4) |
| E7 Deadline expired (handshake, close wait) | Runtime connection deadlines (ADR-007 item 8) |
| E8 Receive resumed | User resume, or upper layer ready to receive again |

### 4.2 States and Transitions

![TLS Transform Layer State Machine](../assets/diagrams/tls-state-machine.svg)

| State | Event | Action | Next |
|-------|-------|--------|------|
| idle | E1 | Client: `SSL_set_connect_state`, expected host/IP (ADR-021 branch), SNI if hostname. Server: `SSL_set_accept_state`. Handshake deadline was already armed by runtime on transport establishment. `pump` | handshaking |
| handshaking | E2 | `pump` (`SSL_do_handshake`) | Post-handshake check if complete |
| handshaking | Complete | Post-handshake check: client checks peer certificate presence (`R7-C57`, `R7-C134`); server checks `client_auth` policy (ADR-022 item 1). On pass, disarm handshake deadline and dispatch connect callback | open |
| handshaking | E3 | Queue in plaintext queue only | handshaking |
| handshaking | E4, E7, fatal error, post-check failure | Record error reason (verify failure, hostname mismatch, timeout, peer closed) | failed |
| open | E2, E8 | `pump` (read/write); deliver plaintext upward | open |
| open | E3 | `pump` (write) | open |
| open | `SSL_read` → ZERO_RETURN | Deliver all received plaintext, notify upper layer of "peer closed", finish writing plaintext queue, then reply with `SSL_shutdown` (`R7-C34`) | closing_remote |
| open | E4 | Drain remaining input via `SSL_read_ex`. If `SSL_RECEIVED_SHUTDOWN` is set, follow the row above. Otherwise notify "truncated" (`REQ-TLS-12`), call `SSL_shutdown` once to emit close_notify (judgment, see below), and close via runtime | failed |
| open | E5 (full) | Runtime rejects new `send`. Finish plaintext queue and in-flight write, then `SSL_shutdown` (Section 4.3) | closing_local |
| open | E5 (fast) | Same as above, without waiting for peer close_notify | closed |
| open | Fatal error | ADR-020 item 6: no further SSL calls; enqueue only generated alert bytes to send queue | failed |
| closing_local | E2 | Loop `SSL_read_ex`; deliver plaintext arriving before close_notify (`R7-C33`). On ZERO_RETURN, call `SSL_shutdown` again (expect 1). Signal "shutdown complete" to runtime (termination condition of core design ADR-003 item 6) | closed |
| closing_local | E4 (no close_notify received) | Reason: "shutdown incomplete" | closed (error flagged) |
| closing_local | E7 (close wait) | Reason: "shutdown timeout" (`REQ-SEC-04` row 17) | closed (error flagged) |
| closing_remote | After enqueuing reply close_notify | Invoke runtime graceful-close operation and immediately signal "shutdown complete". Both close_notifies are done, so runtime drains send queue, shuts down write half, and closes (Rev 1; originally waited for peer EOF or close-wait deadline) | closed |
| failed, closed | Runtime close complete | - | released |
| Any state | E6 | Cleanup function clears TLS engine owner: `SSL_free` (including BIOs). Does not send close_notify | released |

- "Fatal error" means `SSL_ERROR_SSL`, `SSL_ERROR_SYSCALL`, and any `SSL_get_error` value for features not enabled by this design (ADR-020 item 6). No subsequent SSL calls—including `SSL_shutdown`—are made (`REQ-TLS-09`, `R7-C30`).
- Calling `SSL_shutdown` once after truncation (open + E4): judgment. Because OpenSSL is not in an error state, this does not violate `R7-C30`, and it satisfies the MUST to send close_notify before closing our write side (`R7-C38`, `REQ-TLS-11`). Its return value is interpreted per Section 4.3 without waiting for a peer reply.
- States are exposed as an enum for testing (same rule as `REQ-TST-12`).

### 4.3 Shutdown Procedure and `SSL_shutdown` Return Values

![TLS Shutdown Procedure and SSL_shutdown Return Handling](../assets/diagrams/tls-shutdown-flow.svg)

- Return-value rules follow `REQ-TLS-10` and `R7-C32` (c)(d)(e)(f). Because documentation conflicts on actual return behavior, this is `ASM-40` and verified by `PV-20`.
- Full shutdown is the default (`REQ-TLS-13`, `R7-C33`). Fast shutdown is used only when explicitly selected by the caller (`R7-C35`).
- Step 4 ("continue passing received data to the transform layer after shutting down the write direction") became the definition of the runtime graceful-close operation in Core Design Rev 3 (ADR-003 item 6; Section 15 item 1 resolved). For plaintext connections the sink is "discard", so plaintext behavior is unchanged.
- The termination condition is whichever occurs first: peer EOF, error/RST, close-wait deadline, or "shutdown complete" from the transform layer. The transform layer signals "shutdown complete" only after receiving peer close_notify and enqueuing its own close_notify.
- The close-wait deadline uses a single "close wait" entry in the runtime deadline set shared by plaintext and TLS (ADR-007 item 8 Rev 3; Section 15 item 5 resolved). Its default is `REQ-SEC-04` row 17 (provisional). Merging the two rows in the requirements table is fed back to requirements (Section 14 item 6).
- close_notify and alerts are control enqueues (Section 3.5). If the peer does not read and `K_max` is exceeded, the runtime immediately closes the connection with "control output limit exceeded" (core design Section 9.2). No separate TLS reason is attached (judgment: the runtime reason suffices).

### 4.4 Relationship with `stop()`

- Component `stop()` discards queued send bytes and closes with linger 0 (ADR-003 items 4-3, 4-6). TLS receives E6 and is released without close_notify. **`stop()` does not guarantee close_notify** (`runtime-architecture.md` Section 15.1 item 6).
- To send close_notify before terminating, the user calls `close()`, waits for the close notification, and then calls `stop()`. This rule is documented publicly (Section 16 item 9).
- `abort()`, errors, and deadline expirations are also E6 and do not send close_notify. `REQ-TLS-11` ("close_notify before closing the write direction") holds only for graceful close (fed back to requirements, Section 14 item 3).

### 4.5 Cleanup After Handshake Timeout (`REQ-TLS-14`)

![Cleanup After Handshake Timeout and Late Ciphertext Defense](../assets/diagrams/tls-handshake-timeout.svg)

- There are no blocking handshake waits, `promise`/`future` pairs, or stack objects (`runtime-architecture.md` Section 15.1 item 7). The structural cause of the legacy suspected defect (`R2-C116`, static inference: writing to a destroyed promise after timeout) cannot arise.
- Every entry point in the transform layer first checks whether the TLS engine owner is still present. Because generation checks already filter stale callbacks, this is a defensive rule (judgment).
- If the API ever adds a synchronous connect adapter, its wait state must be a heap object held by shared ownership by the callback (Section 16 item 11).
- Testing: `REQ-TLS-14` runs deterministically on the simulation backend with a fake clock, and under ASan on the real backend.
- **In-flight handshake cap `H` (Rev 1).** On the server side, handshaking connections count toward both total connections and the in-flight handshake cap `H` (core design ADR-006 item 4 Rev 3). When handshake and post-checks pass, the transform layer notifies the runtime of "handshake complete." On that signal, the runtime releases the `H` slot, disarms the handshake deadline, and dispatches the connect callback. On failure or deadline expiration, the cleanup function releases the slot. The configuration field for `H` is in ADR-023 item 2.

### 4.6 TLS Error Values (Rev 1)

> Rev 4 (2nd cross-review V2-B-01, V2-B-05, V2-B-19, rulings J4 & J5): Every value in category `network.tls` is delivered via asynchronous error notifications and has an `error_kind` mapping (Section 19.5). Rows marked "(sync, `details` name)" below are not category values; they are names placed in `Result`'s `details`. `crypto_random_failed` is not in `network.tls`. ADR-048 owns the value taxonomy.
> Rev 2 (superseded by Rev 4 above): Category `network.tls` and the values below are final (aligned with ADR-048 Rev 1). The earlier wording said "sync-only values (`no_trust_anchors`, `library_version_mismatch`, `keylog_environment`, `crypto_random_failed`, `invalid_policy`) are returned as `Result` codes." Now sync names are `details` names rather than category values, and `crypto_random_failed` is not in `network.tls`. `handshake_timeout` arrives as this single value rather than alongside a runtime deadline kind (Section 19.5).

Core Design Rev 3 has each layer define its own `std::error_category` for TLS/protocol error values, which the runtime forwards uninterpreted to the error callback (`runtime-architecture.md` Section 9.2). The TLS layer defines one `std::error_category` (example name: `network.tls`) with the values below. `message()` is non-empty (`REQ-API-12`). Mapping to public `Result` error codes is defined by the API design (Section 16 item 16).

| Value | When |
|-------|------|
| `certificate_verify_failed` | Chain verification failed (OpenSSL verify result code attached as auxiliary info) |
| `hostname_mismatch` | Expected hostname/IP mismatch |
| `peer_certificate_missing` | No peer certificate in post-handshake check |
| `protocol_version_mismatch` | Version negotiation failed |
| `handshake_failed` | Fatal handshake error other than the three above |
| `handshake_timeout` | Handshake deadline expired; arrives as this single value (Rev 2, Section 19.5 item 3; Rev 1 said "alongside runtime deadline kind") |
| `no_trust_anchors` | (sync, `details` name) Zero trust anchors (context creation). Cannot be counted on Windows default store (ADR-022 item 4, Rev 4) |
| `truncated` | Truncation (transport EOF without close_notify) |
| `shutdown_incomplete` | Incomplete shutdown |
| `shutdown_timeout` | Shutdown timed out |
| `fatal_alert_received` | Fatal alert from peer (alert code as auxiliary info) |
| `library_version_mismatch` | (sync, `details` name) Runtime OpenSSL MAJOR mismatch (ADR-021) |
| `keylog_environment` | (sync, `details` name) Key-logging environment detected in release build (ADR-027) |
| (removed) `crypto_random_failed` | Removed from `network.tls` in Rev 4 (ruling J4). TLS-layer randomness is handled by OpenSSL. Core `crypto_random` failure is `internal_error` with this `details` name synchronously, or a `network.websocket` value asynchronously. OpenSSL's own RNG initialization failure is `secure_transport_unavailable` (Section 19.5 item 4) |
| `invalid_policy` | (sync, `details` name) Policy compilation error (`cipher_list`, unknown version, contradictory settings). A valid value unsupported by a given transport is `operation_not_supported`, not this name (ADR-048, ruling J5, Rev 4) |

## 5. Interface with the Core Runtime

Alignment with the constraints in `runtime-architecture.md` Section 15.1:

| Section 15.1 | This Design | Status |
|--------------|-------------|--------|
| 1. Threading | Transform layer, core calls, and adapters run only on the connection's loop thread; lock-free. Only contexts are shared immutable | Compliant |
| 2. Placement | BIO pair; borrowed view copied into BIO inside callback; ciphertext enqueued to send queue | Compliant |
| 3. Write retries & enqueue paths | Because output drain always succeeds, `WANT_WRITE` resolves within the same pump. `DC-07` is ADR-020 item 4. Two enqueue paths: reserved and control (Section 3.5). `f(m)` from protocol layer (Section 8.2), `F` from context (Section 3.6) | Compliant (Rev 1). `F` formula is Assumption Candidate D, `PV-34` |
| 4. Byte accounting & receive pause | Plaintext queue, in-flight chunk, and send-queue data count toward `B`; control counts toward `K`. Receive side uses fixed bounds (Section 3.3). Sets/clears its own "transform layer" pause flag. Processes stashed input first on resume | Compliant (Rev 1) |
| 5. Deadlines & timers | Handshake deadline in runtime deadline set; expiry → cleanup function → release on same thread (Section 4.5). DTLS/QUIC timers use loop timers after decision points | Compliant |
| 6. Closing | Enqueue close_notify as control, then invoke runtime graceful-close operation. Termination condition includes "shutdown complete" signal. Truncation judged by TLS (Section 4.2). `stop()` sends no close_notify | Compliant (Rev 1) |
| 7. No blocking | No blocking handshake wait; start notifies result via callback | Compliant |
| 8. Parsers | Cores in separate target, pure entry points, 1:1 fuzz targets (ADR-024) | Compliant |
| 9. Observability | Adds TLS/protocol counters to runtime snapshot; log field restrictions (ADR-027 item 2) | Compliant; metrics listed in Section 15 item 8 |
| 10. Randomness | Cryptographic randomness via `crypto_random` (Rev 3: OS source, `kcenon::network`); non-cryptographic via runtime seeded source | Compliant |
| 11. UDP & DTLS | DTLS after J-4, using datagram BIO | Post-decision |
| 12. External libraries | Four rules of ADR-024 item 7; per-library PV | Post-decision |
| 13. Connect callback & connection count | Runtime invokes connect callback after "handshake complete" signal. Config slots for `H` and `K_max` are in ADR-023 item 2 | Compliant (Rev 1) |
| 14. Errors & metrics | TLS error category (Section 4.6), protocol error categories (Section 8.5). Metrics registered via ADR-012 item 3 (list in Section 15 item 8) | Compliant (Rev 1) |
| 15. Testing | Simulation backend injects fragmentation, EOF, RST, delay, and "peer not reading". `PV-22` and core `PV-13` share the same harness | Compliant (Rev 1) |

Connection establishment order: even after the transport connects, a TLS connection invokes the connect callback and starts receive callbacks only after handshake and post-checks succeed. Core Design Rev 3 updated the client and accept paths in Section 5.2 accordingly (Section 15 item 4 resolved).

## 6. Single-Point TLS Policy Compilation (ADR-022)

### 6.1 Policy → Context

![TLS Policy to Context Compilation Pipeline](../assets/diagrams/tls-policy-to-context.svg)

### 6.2 Mechanisms Ensuring Identical Semantics Across All Transports

1. The mapping table has no per-transport rows. Transport code cannot call `SSL_CTX` configuration functions (check: call sites restricted to the compiler file).
2. Contexts expose an applied-settings summary. Across the matrix of policy combinations (verification off, server verification, mutual auth required, mutual auth optional) × role × transport, the summary is checked against the expected table (inspection part).
3. Over the same matrix, live peer inputs (self-signed, different CA, hostname mismatch, missing cert) verify identical accept/reject outcomes (test part of `REQ-TLS-19`). This phase's columns are TCP TLS, HTTPS, and WSS; DTLS, QUIC, and HTTP/2 columns are added when their decision points admit them.
4. No role-dependent `bool` such as `verify_peer` exists. Client server-verification and server client-authentication are separate fields (eliminating the cause of `R2-C111`).

### 6.3 "Names Implying Security Never Fall Back to Plaintext" (`REQ-SEC-01`)

![Four-Layer Defense Against Security Names Falling Back to Plaintext](../assets/diagrams/tls-secure-name-guard.svg)

- Test: for every row in the scheme table, unknown schemes, and every `secure_*` entry point, verify that either the first wire byte is a TLS record or creation fails with an error (`REQ-SEC-01` verification). The entry-point list is extracted from public headers.
- Plaintext is selected only via the named value `plaintext()` (new API). Compatibility facade `use_ssl=false` remains plaintext per legacy contract (ADR-022 item 8, Section 16 item 1).

### 6.4 Summary of Defaults

| Item | Default | Basis / Decision |
|------|---------|------------------|
| Client server verification | On: chain + hostname/IP + certificate present. Refuses to connect without expected name | `REQ-TLS-15`~`18`, ADR-022 item 4 |
| SNI | Sent when target is a hostname | `REQ-TLS-17` |
| Server client authentication | none | ADR-022 item 1 |
| Minimum version | Per profile: messaging 1.3, standard 1.2 (1.3 preferred), datagram DTLS 1.2, quic 1.3 | ADR-022 item 3 |
| Cipher suites | TLS 1.2 ECDHE+AEAD, three TLS 1.3 suites. No user cipher strings | `R7-C79`, `REQ-TLS-25` |
| Session resumption | Server tickets off, client does not store. If enabled: 7-day key rotation (provisional) and 7-day ticket rule | ADR-022 item 5 |
| 0-RTT | Off (no option to enable) | `REQ-TLS-36` |
| Revocation checking | Off. Hard-fail CRL and soft/hard-fail OCSP stapling available via config | ADR-022 item 6 (low confidence) |
| Trust anchors | Platform table. Error if 0 anchors | ADR-022 item 4, `PV-26` |
| Plaintext cleansing | Off; opt-in via config | ADR-027 item 1 |
| Plaintext transport | Required argument in new API; plaintext in compatibility facade when `use_ssl=false` | ADR-022 item 8 |

## 7. Preventing "Defined but Inactive Controls" (ADR-023)

![Structure Ensuring Security Control SC-nn Effectiveness](../assets/diagrams/tls-control-enforcement.svg)

- Legacy defect classes (config defined but unread `R2-C77`, mechanism implemented but unwired `R2-C90`, documented only `R2-C79`) each surface as empty cells in the cross-check job.
- Mutation builds are test-only and are never included in installed packages.

## 8. Structure of the Protocol Layer (ADR-024, ADR-026)

### 8.1 Core and Adapter

![Protocol Core and Adapter Boundary](../assets/diagrams/protocol-core-adapter.svg)

### 8.2 Limit Enforcement Points

| Point | Behavior | Target Limits in This Phase (`REQ-SEC-04` row) |
|-------|----------|------------------------------------------------|
| L1 Length/count fields | Overflow-safe decode, reject before allocation | Content-Length, chunk-size, WebSocket 64-bit length (rows 7, 8, `REQ-PRT-02`). chunk-size rule (Rev 4, V2-C-09): before appending each hex digit `d`, check `v > (max − d) / 16` and return `malformed` on overflow. Leading zeros are accepted, provided the entire chunk line fits within the client chunk-line limit (no provisional value; ADR-026 item 5 table, Rev 4 addition). The decoded value is used as a buffer size only after comparing against the body limit (ADR-024 item 3 L1) |
| L2 Accumulation | Before appending to buffer | Request line (3), header section (4), body (6), WebSocket message reassembly (7), chunk extension (28) |
| L3 Count | Before creating entry | Header field count (5) |
| L4 Rate | Event count within time window (timestamp passed as argument) | WebSocket incoming Ping (27) |
| L5 Decompression output | Per output chunk in decompression loop | Decompression (15, after J-1) |
| Runtime (outside core) | ADR-006, 007 | Connection count (1, 2), send queue (21), header receive time (18), idle (19), connect attempt (20), handshake (16), close wait (17, shared by plaintext & TLS, Rev 1), concurrent handshakes `H`, control output `K_max` (Rev 1) |

- Send-limit enforcement happens once at top-level public `send` using reservation `r(m) = f(m) + e(f(m))` (core design ADR-006 item 1-1, Rev 3). Originally lower layers were "accounting only"; now lower-layer enqueues are strictly reserved enqueue or control enqueue.
- **Computing `f(m)` (Rev 1).** The protocol layer produces `f(m)` ≥ actual framed bytes via "serialize first, reserve with that length." The serializer produces all output bytes for one message and returns its length as `f(m)`. If the reservation succeeds, those exact bytes are enqueued; thus `f(m)` equals actual bytes. Judgment: simpler than an estimation formula, and messages in this phase (one WebSocket message, one HTTP request) have known size before sending. Streaming body sends are not in this phase; if added later, each chunk reserves individually.
  - WebSocket: frame header (including masking key) plus payload. If fragmented across multiple frames, sum all frame headers.
  - HTTP/1.1 client: request line, headers, and body framing (Content-Length or chunked).
  - Test: debug assertions and property tests verify actual enqueued bytes ≤ `f(m)` on every send. Any violation is a programming error per ADR-006 item 1-1 (a)-4.
- **Protocol control outputs (Rev 1).** Protocol outputs not originating from user `send` are control enqueues: WebSocket Pong, Close reply, locally initiated Close (from `close()`), and `send_then_close` error responses. Each has a fixed size bound: control frames carry ≤ 125 payload bytes (`REQ-PRT-24`); HTTP error responses have fixed format bounded provisionally at ≤ 1 KiB (judgment). Incoming Ping rate is bounded by L4 (`REQ-SEC-04` row 27). If a peer stops reading while repeatedly sending Pings, `K_max` closes the connection (core design Section 9.2).
- Exceeding a limit on one connection closes only that connection (`REQ-SEC-05`). Each connection has its own core instance.

### 8.3 Path from Error to Connection Closure

![Path from Protocol Core Rejection to Connection Closure](../assets/diagrams/protocol-error-to-close.svg)

- After a failure, the core returns `close_now` for all subsequent inputs.
- Forbidden characters: rejected on receive (400 and close), line endings strictly CRLF, send returns error (nothing hits the wire), and response parsing enforces the same rules (ADR-026).

### 8.4 Exhaustive MUST Checklist Precedes Implementation

Before implementing any hand-written core (this phase: HTTP/1.1, WebSocket), it must have (1) an exhaustive RFC MUST/MUST NOT checklist (`REQ-PRT-01`, RFC 9110, 9112, 6455), (2) a state-transition table, and (3) limit points and control rows (ADR-024 item 6, `PV-32`). The execution plan makes these prerequisites for implementation tasks.

### 8.5 Protocol Error Values (Rev 1)

> Rev 2: Categories `network.http1` and `network.websocket` and the values below are final (aligned with ADR-048 Rev 1). `error_kind` mappings are in Section 19.5.

Each protocol defines one `std::error_category` (example names: `network.http1`, `network.websocket`). The runtime forwards values uninterpreted to the error callback (core design Section 9.2). `message()` is non-empty and never contains raw remote input bytes (ADR-027 item 2).

| Category | Values |
|----------|--------|
| Common pattern | `malformed` (reason code as auxiliary info), `limit_exceeded` (limit kind as auxiliary info, corresponding to `REQ-SEC-04` row number), `invalid_field` (send, ADR-026 item 2-3; sync `Result` `details` name, not a category value, Rev 4), `timeout` (header receive time, etc.) |
| `network.http1` | Above four + `unexpected_status` (response form unexpected by client), `connection_closed_mid_message` |
| `network.websocket` | (Rev 3) `crypto_random_failed` (adapter failed to generate masking key for a control frame, ADR-024 item 2-1; Rev 4: `error_kind` is `internal_error`, ruling J4) + above four + `handshake_rejected` (response validation failed, `REQ-PRT-28`), `invalid_utf8` (1007), `protocol_violation` (1002), `closed_by_peer` (Close code as auxiliary info) |

Protocols admitted after decision points (HTTP/2, QUIC, etc.) add categories following the same pattern.

## 9. Summary of Byte Accounting and Backpressure

Rev 1 aligned the send rows with Core Design ADR-006 item 1-1 (Rev 3). Originally all lower layers were "accounting only."

| Direction | Layer | Bytes Held | Bounding Mechanism |
|-----------|-------|------------|--------------------|
| Send | Public `send` | Message | Reservation `r(m)` check `B + r(m) ≤ C`; returns "send queue full" if exceeded |
| Send | WebSocket / HTTP serializer output | Framed bytes `f(m)` | Reserved enqueue (Section 8.2) |
| Send | TLS plaintext queue, in-flight chunk | Plaintext (reserved tag) | Reserved enqueue (`B`) |
| Send | TLS output data records | Ciphertext | Reserved enqueue; classified per Section 3.5 |
| Send | TLS internal output | Handshake flights, alerts, KeyUpdate replies, tickets, close_notify | Control enqueue (`K ≤ K_max`) |
| Send | Protocol automatic replies | Pong, Close, error responses | Control enqueue (if TLS: control-tagged plaintext → control chunk) |
| Send | Runtime send queue | Ciphertext or plaintext | `B + K ≤ C + K_max`, drained |
| Receive | Runtime receive buffer | 17 KiB | Fixed |
| Receive | TLS input stash, BIO, plaintext buffer | Section 3.3 | Fixed; internal receive pause when upper layer pauses |
| Receive | Protocol core | Headers, body, reassembled message | L2 limits |

- Watermark notifications (ADR-006 item 2) apply to `B + K`. Receive pause is a set of per-reason flags (user, transform layer, protocol adapter). Each layer sets and clears only its own flag. When the set becomes empty, the runtime notifies the transform layer of "receive resumed" first, and the transform layer processes stashed input first (ADR-006 item 3 Rev 3; Section 15 item 2 resolved).
- When a protocol adapter sets its pause flag: while the upper layer (user) is not consuming messages. In this phase, user receive-pause already serves that role, so the adapter flag is unused (judgment); the slot is simply reserved.

## 10. Per-Protocol Components and Core Runtime Interfaces

### 10.1 HTTP/1.1 (This Phase: Parser and Client)

| Component | Kind | Responsibility | Runtime Interface |
|-----------|------|----------------|-------------------|
| `http1_request_parser` | Core | Request line, headers, Host rules, body length determination (TE/CL), chunked decoding, forbidden-character rejection | None |
| `http1_response_parser` | Core | Status line, headers, body length determination, chunked, forbidden-character rejection | None |
| `http1_serializer` | Core | Request/response serialization, field validation (ADR-026 item 2-3) | None |
| `http1_client_conn` | Adapter | Request ordering and response matching, keep-alive, `Connection: close`, response body limit, header receive time | Connect start (resolver, connect deadline), send enqueue, receive view, graceful close, deadlines |
| (J-1) `http1_server_conn` | Adapter | Pipeline ordering, body consumption or close (`REQ-PRT-09`), error responses | Listener, connection limit, header receive & idle deadlines |
| HTTPS | Composition | `standard` profile TLS transform layer + above | Scheme table (Section 6.3) |

- The request parser is built in this phase because the WebSocket server handshake uses it. The HTTP server component itself is J-1.
- (Rev 3, Test Plan R-14) **Request parser rules apply to every path that uses the parser.** In this phase, that path is solely the WebSocket server handshake. On violation, the core returns `send_then_close` (ADR-024 item 4), and the adapter sends that status response and performs a graceful close. Application on the handshake path:

| Requirement | Handshake Path | Response |
|-------------|----------------|----------|
| `REQ-PRT-03` Undeterminable body length | Applied | 400 then close |
| `REQ-PRT-04` Closed before full body | N/A; body rule below rejects bodies | - |
| `REQ-PRT-05` Header syntax error | Applied | 400 then close |
| `REQ-PRT-06` Host | Applied; for absolute-form, match `path` (Section 19.3) against the request-target path | 400 then close |
| `REQ-PRT-07` Limits | Header field/section (431 or other 4xx) and request target (414) applied; body (413) N/A | Corresponding code then close |

  - Body rule: if a handshake request has a non-zero `Content-Length` or `Transfer-Encoding`, respond 400 and close. Judgment: bytes after upgrade are WebSocket frames; allowing a body creates ambiguity over where frames begin. RFC 6455 handshakes are bodyless GET requests (confirmed in `PV-32` MUST list).
  - WebSocket-specific checks (Upgrade, key, version, `REQ-PRT-28`, etc.) run after the request parser succeeds. A non-matching target path returns 404 then close (Section 19.3).
  - Feedback to requirements: Section 14 item 15.
- Client response requirements were absent from the requirements spec (Section 14 item 1). Until added, the response parser uses the same strict rules as the request parser (ADR-026) and `http1_limits`.

### 10.2 WebSocket (This Phase: Client and Server)

| Component | Kind | Responsibility | Runtime Interface |
|-----------|------|----------------|-------------------|
| `ws_handshake` | Core | Client request generation and response validation (Accept, Upgrade, Connection, extensions/subprotocols, `REQ-PRT-28`), server request validation and error responses, Origin list (`REQ-PRT-30`) | None (uses HTTP/1.1 core) |
| `ws_frame_codec` | Core | Frame header validation (MSB, minimal encoding, RSV, opcode, control frame size/fragmentation, `REQ-PRT-24`), masking enforcement (`REQ-PRT-23`), length L1. Rev 4 (V2-D-11): fragmentation sequence (continuation without initial frame, or new data frame mid-fragmented message → Close 1002; control frames may interleave between fragments, `R8-C207`), Close payload (1-byte payload → 1002, `R8-C208`; status codes 1005/1006/1015 → 1002, `R8-C210`; other ranges in `PV-32`; invalid UTF-8 reason → 1007). Decision in ADR-024 item 4-2 (`REQ-PRT-55`, `56`; Rev 4 narrowed "unacceptable status codes, judgment") | None |
| `ws_message_assembler` | Core | Reassembly, message limit L2 (`REQ-PRT-26`), incremental UTF-8 validation (including multi-byte characters across boundaries, `REQ-PRT-25`) | None |
| `ws_close_machine` | Core | Close exchange rules (`REQ-PRT-27`), forbids sending 1005/1006/1015 | None |
| `ws_conn` | Adapter | Ping→Pong, incoming Ping rate L4, masking key via `crypto_random` (client, per frame), server closes TCP immediately after Close | Send enqueue, graceful close, abort, close-wait deadline, handshake deadline |
| WSS | Composition | `standard` profile TLS transform layer + above (`REQ-PRT-29`) | Section 6.3 |

- permessage-deflate is J-1. It is never offered in negotiation; if a peer includes it in a response, it is rejected as an "unrequested extension" (`REQ-PRT-28`).

### 10.3 Relationship with the Exhaustive MUST Checklists
The responsibilities in the two tables above come from `tls-protocol-security.md` Sections 2.10 and 2.12, which cover a subset of each RFC's MUSTs (`ASM-52`). Once `PV-32` produces the exhaustive lists, additional rows will be added.

### 10.4 Components Behind Decision Points (Slots Only)

| Protocol | Slot | Mandatory Constraints |
|----------|------|-----------------------|
| HTTP/2 (J-2) | External library in the core slot (nghttp2 evaluated first) or custom core. TLS `standard` + ALPN | Four rules of ADR-024 item 7 (`PV-30`). Minimum version per `REQ-PRT-22`. Field-block policy ADR-026 item 1. No h2c |
| gRPC (J-2) | Over HTTP/2; do not port legacy custom stubs | `REQ-PRT-43`, `44`. If using official library, override unlimited defaults with `REQ-SEC-04` values |
| QUIC (J-3) | `quic_tls_adapter` over `datagram_sock`. OpenSSL QUIC evaluated first | Driven via datagram BIO without sockets, event processing via loop timers (`R7-C91`, `R7-C94`, `PV-29`). `quic` profile (TLS 1.3 only). `REQ-PRT-32`~`41` |
| DTLS (J-4) | `dgram_tls_transform` over `datagram_sock`, datagram BIO | DTLS 1.2 uses `DTLSv1_listen` + app cookie (`REQ-TLS-38`); 1.3 uses 4.1+ listener. Retransmit timer on loop timer (`REQ-TLS-41`). `datagram` profile |

## 11. Handling of Secret Values (ADR-027)

| Target | Rule |
|--------|------|
| Private-key passphrases, in-memory PEM | `secret_bytes` (non-copyable, `OPENSSL_cleanse` on destruction, non-formattable). Cleared immediately after loading in policy compiler |
| Ticket keys (only when resumption is enabled) | Current + previous one; cleansed on rotation; never written to disk |
| DTLS cookie secret, hash seed, (post-J-3) QUIC token/reset key | `secret_bytes`, generated via `crypto_random` |
| Plaintext buffers | When `cleanse_plaintext` is enabled: `SSL_OP_CLEANSE_PLAINTEXT` + cleanse transform-layer buffers |
| Logs | Allowlisted fields only (connection ID, address, event, error value, numeric metrics, state). Remote input bytes, header values, bodies, GOAWAY debug data, and Close reason strings can never be log fields. Auth headers log name only. Debug-level certificate subject/SAN, SNI, and peer ALPN list may use only the text field type of core ADR-012 item 6 (Rev 4 addition, ADR-027 item 2, `TH-59`) |
| Cryptographic RNG | `crypto_random` = OS entropy source (Rev 3; originally `RAND_bytes`). Error on failure, no non-crypto fallback. Production builds have neither value injection nor failure injection; failure injection is exclusively via a test-build-only translation unit (Rev 4, ruling J3, ADR-027 item 3-1; mechanism in core ADR-011 item 1) |
| Key-logging callback | Only in `NETWORK_TLS_KEYLOG` builds. Allowlist: enabled only in `Debug` for single-config generators; compiled only under `$<CONFIG:Debug>` for multi-config generators. Install/package artifact check verifies 0 references to callback symbols (Rev 4, ADR-027 item 4-1, `REQ-TLS-32`) |
| libssl's `SSLKEYLOGFILE` path | (1) Black-box test on distributed libssl; (2) build fails release configuration if `enable-sslkeylog` is detected; (3) in release runtime, env var present + detection "present/unknown" returns context-creation error (`REQ-TLS-33`, `PV-27`) |

Key logging can happen through two paths: the application callback (installed by our code) and the path where a linked libssl built with `enable-sslkeylog` writes keys solely via the environment variable (`R7-C123`). The first path is closed by conditional compilation. Because the second path is outside our code, it is blocked at three stages: build, distribution, and runtime. Because evidence that a non-option libssl lacks that path rests on a single source file (`ASM-48`), the black-box test is the final arbiter.

## 12. Pre-Verification List

These items move into `WBS` tasks in the execution plan. Items marked "hard to reverse" (ADR-022 item 8, ADR-023 items 1–2) are not promoted to "Accepted" until finalized alongside the API design.

| ID | Target Decision | Assumption | Artifact to Build | What to Observe | Result That Changes the Decision |
|----|-----------------|------------|-------------------|-----------------|----------------------------------|
| `PV-20` | ADR-020 item 5, §4.3 | `ASM-40` | In-memory BIO pair two-ended test harness | Record `SSL_shutdown` return values and `SSL_get_error` across 3.5, 4.0, 4.1 for three cases: peer sends close_notify (1) immediately, (2) delayed, (3) our close_notify send is blocked | If a case requires `SSL_get_error` returning meaningful `WANT_*` after returning 0 to make progress, revise the `r==0` handling in Section 4.3 step 3 |
| `PV-21` | ADR-020 item 5 | `ASM-41` | Same harness | After `BIO_shutdown_wr` on transport EOF, check `SSL_read` result and whether `SSL_RECEIVED_SHUTDOWN` distinguishes truncation from clean close | If `RECEIVED_SHUTDOWN` alone cannot distinguish them, switch to a rule that also checks OpenSSL's EOF path |
| `PV-22` | ADR-020 items 2–4 & 8, §3.3, §3.5 | `ASM-57`, `ASM-100` (core design), Assumption Candidate E | Transform-layer prototype on simulation backend (same harness as core `PV-13`) | Run `REQ-TLS-02`~`05`, `09`, `12`, `14` tests across three versions. Check residual `WANT_WRITE` after drain, read after `WANT_READ` write, effect of swapping read buffer, per-connection memory, `SSL_MODE_RELEASE_BUFFERS` effect. **Added in Rev 1:** for every TLS 1.2 suite allowed by `standard`, measure (1) max record expansion, (2) records produced by one 16 KiB `SSL_write_ex`, (3) whether receive progresses with input BIO + stashed input (one receive buffer) when a single record exceeds 17K (both valid max record and peer-sent oversized record, which must end in fatal alert without stalling), (4) "write output excess" counter from Section 3.5 classification. Measure the same for TLS 1.3 | Residual `WANT_WRITE` → evaluate `DC-07` (b). Same read buffer unnecessary → drop rule. Memory exceeds D7 scale → enable `RELEASE_BUFFERS`. TLS 1.2 expansion > `E12` → adjust `E12` (with core `PV-13`). Large record stalls receive → align stash bound with TLS 1.2 max record (with core ADR-005 item 4). Single write produces ≥2 records → reduce chunk size to that suite's record plaintext cap. Frequent TLS 1.3 "write output excess" with normal peers → revisit Section 3.5 rule 6 judgment |
| `PV-34` | §3.6, ADR-020 item 8, ADR-023 item 2 | Assumption Candidate D | Configurations varying chain length (1–4), key types (RSA 2048/4096, ECDSA P-256/P-384), client-auth CA name list size, three profiles, TLS 1.2 & 1.3, forced HelloRetryRequest, default group list | Compare max consecutive outbound handshake bytes without peer reply against `F` from Section 3.6. Check whether OpenSSL appends chain certs from trust store and how to disable it | Measured > formula → increase `F0` or add terms. Cannot disable chain appending → incorporate appended chain into formula, or if impossible, make `F` a measured-limit config field (core `PV-13` rule; slot in ADR-023 item 2) |
| `PV-23` | ADR-022 item 5 | `ASM-44` | Server with tickets off; server with ticket key callback | Verify 0 tickets issued when off; test key rotation (`REQ-TLS-34`) | If tickets are still emitted when disabled, change configuration method |
| `PV-24` | ADR-022 item 2 | `ASM-45`, `ASM-49` | Fixed-settings context; downgraded `openssl.cnf` | Reject server lacking `renegotiation_info`; check whether system config can lower min version or security level | If system config wins, raise isolation method to investigation and revisit ADR-022 |
| `PV-25` | ADR-021 | `ASM-46` | Build `ossl_compat` across all three versions | Zero deprecated warnings, absence of `SSL_set1_dnsname` in 3.5, whether 4.0 FFDHE is blocked by cipher list | If FFDHE remains open, pin explicit group list |
| `PV-26` | ADR-022 item 4 | `ASM-47` | Trust-anchor loading on all three platforms | macOS method, anchor-counting method on file-based platforms, empty-store error (`REQ-TLS-21`). Windows is already known not to support enumeration (`R7-C63`); check whether another emptiness check exists (e.g., lookup of a known root name). (Rev 4) Because Windows system store is now an explicit `REQ-TLS-21` exception (ADR-022 item 4), this question is informational only and does not change the decision | No macOS method → change default to "app must supply CA bundle". No emptiness check on Windows → feed back as `REQ-TLS-21` Windows exception (Rev 4) |
| `PV-27` | ADR-027 item 4-2 | `ASM-48` | Builds with/without `enable-sslkeylog`, distributed libssl | Env var behavior, build/runtime option-detection methods, black-box test | Undetectable → set runtime defense to "reject on env var alone" and surface operational cost to user. Non-option libssl still logs → apply defense to all libssls |
| `PV-28` | ADR-025 J-4 | `ASM-50`, `ASM-51` | OpenSSL DTLS 1.2 server (`DTLSv1_listen`, cookie), 4.1 listener | Record-layer MUST attack-input outcomes, cookie test (`REQ-TLS-37`, `38`), datagram boundaries (`REQ-TLS-42`) | `ASM-50` fails → promote affected MUSTs to direct test/implementation targets. Only if J-4 opens |
| `PV-29` | ADR-025 J-3 | `ASM-56`, Assumption Candidate A | OpenSSL QUIC server & client on our loop | Socketless datagram BIO operation, no internal threads, `SSL_handle_events` via loop timer, address validation & amplification limits, `REQ-TLS-15` (QUIC row) | Fails any of the four rules → (b) infeasible → J-3 default remains deferred. Only if J-3 opens |
| `PV-30` | ADR-025 J-2 | Assumption Candidate B | nghttp2 adapter | Four rules; test `REQ-PRT-11`, `15`, `18`, `19` via limit settings | Fails → evaluate custom implementation or exclusion. Only if J-2 opens |
| `PV-31` | ADR-027 item 3 | Assumption Candidate `ASM-59` | Document OS call behavior on supported platforms as investigation claims (Rev 4) | (Rev 3) Pre-initialization behavior, post-fork behavior, and failure conditions of OS calls (`getrandom`, `arc4random_buf`, `BCryptGenRandom`) | If a minimum-supported OS returns weak bytes without blocking before init or fails silently → change the call for that platform |
| `PV-32` | ADR-024 item 6, ADR-025, ADR-026 (HTTP/2 at J-2) | `ASM-52` | Exhaustive RFC 9110, 9112, 6455 MUST checklists (9113, 7541, 9000, 9001, 9002 at J-2/J-3). Rev 4 addition: RFC 6454 origin serialization/comparison section (ADR-026 item 6) | Count of MUSTs not in requirements, MUSTs that affect architecture, whether Origin comparison matches ADR-026 item 6 point 2 | Any MUST requiring the core to read wall-clock time directly → revise ADR-024 item 2. Missing MUST count vastly exceeds requirements → revisit custom implementation decision |
| `PV-35` | ADR-022 item 5-1 | - | Test harness for server ticket-key callback and client new-session callback across 3.5, 4.0, 4.1 (resumption enabled) | Callback names and return-value semantics (does "unknown key" fall back to full handshake; Rev 4: does returning "no ticket" during encryption avoid failing the connection?), when client new-session callback fires for post-handshake TLS 1.3 tickets, whether advancing an injected clock controls decisions solely via our checks | If callbacks cannot enforce decisions → decouple clock and test `REQ-TLS-34`, `35` with short real-time intervals |
| `PV-36` | §19.10, `REQ-TST-11` | - | TLS client MUST list scoped to MUSTs in RFC sections cited by `REQ-TLS-nn` that depend on "how this library uses OpenSSL" (Section 19.10) | Per row: owner (this library / OpenSSL), mapped requirement, test ID. Count of "this library" MUSTs missing from requirements | Any missing "this library" MUST → feed back to requirements. Any MUST requiring structural change (e.g., OpenSSL behavior not controllable by config) → revisit ADR-020/022 |
| `PV-33` | ADR-023 item 3 | - | Annotations, registry, and mutation build applied to three limits and one policy | Each mutation fails its tagged test; cross-check job catches empty cells | Many controls cannot be wrapped in a single macro → add rule consolidating each check into one function |

## 13. Requirements Traceability

| Requirement | Level | Decision | Location in Architecture |
|-------------|-------|----------|--------------------------|
| `REQ-TLS-01`~`07` | Mandatory | ADR-020, ADR-002 | §3, `tls_call`, `pump` |
| `REQ-TLS-08` | Mandatory | ADR-022 | Immutable context |
| `REQ-TLS-09` | Mandatory | ADR-020 item 6 | §4.2 fatal-error transition (row split in Rev 4 addition) |
| `REQ-TLS-10` | Mandatory | ADR-020 item 5 | §4.3 `SSL_shutdown` return values; actual behavior is `ASM-40` (`PV-20`) |
| `REQ-TLS-11` | Mandatory | ADR-020 item 5, item 9 point 7 | §4.3 close_notify enqueue on full shutdown |
| `REQ-TLS-12` | Mandatory | ADR-020 item 5 | §4.3 truncation judgment (`PV-21`) |
| `REQ-TLS-13` | Recommended | ADR-020, §4.3 | Full shutdown by default |
| `REQ-TLS-14` | Mandatory | ADR-004, ADR-007, §4.5 | Cleanup function, generation check |
| `REQ-TLS-15`~`19` | Mandatory | ADR-022 | §6 |
| `REQ-TLS-20`, `21` | Recommended | ADR-022 | Dedicated factory function, anchor-count check. `21` applies to enumerable stores; Windows system store recorded as exception (Rev 4, ADR-022 item 4, Requirements Rev 10) |
| `REQ-TLS-22` | Mandatory | ADR-022 item 6 | Policy `revocation` (default off) |
| `REQ-TLS-23`~`26` | Mandatory | ADR-022 items 2–3 | Fixed settings, profiles |
| `REQ-TLS-27`~`29` | Recommended | ADR-022 item 2 | Fixed settings |
| `REQ-TLS-30`, `31` | Mandatory | ADR-021 | `ossl_compat`, CI matrix |
| `REQ-TLS-32` | Mandatory | ADR-027 item 4-1 | §11 allowlist and artifact check (row split in Rev 4 addition) |
| `REQ-TLS-33` | Mandatory | ADR-027 item 4-2 | §11 three layers; detection method in `PV-27` (`ASM-48`) |
| `REQ-TLS-34`~`36` | Mandatory | ADR-022 item 5 | Default off; rotation when enabled |
| `REQ-TLS-37`~`42` | Mandatory (conditional) | ADR-025 J-4, ADR-020 item 1 | §10.4; N/A until J-4 |
| `REQ-TLS-43` | Mandatory (conditional) | Deferred: ADR-025 J-3 | §10.4; custom implementation removed from default conclusion |
| `REQ-TLS-44` | Mandatory | ADR-020 item 9 | §19.4 close-outcome table; every connection ending without close_notify emits an error notification first (Rev 3) |
| `REQ-PRT-01` | Mandatory | ADR-024 item 6 | §8.4, `PV-32` |
| `REQ-PRT-02` | Mandatory | ADR-024 item 3 | L1 |
| `REQ-PRT-03` | Mandatory | ADR-024 item 4 | §10.1 request parser, 400 then close; path is WebSocket server handshake (row split in Rev 4) |
| `REQ-PRT-04` | Mandatory | ADR-024 item 3 | §10.1; N/A for bodyless handshake request (§10.1 table); response side is `REQ-PRT-50` |
| `REQ-PRT-05` | Mandatory | ADR-026 item 2 | §10.1 request parser, 400 then close |
| `REQ-PRT-06` | Mandatory | ADR-024 item 4 | §10.1 request parser Host rules |
| `REQ-PRT-07` | Mandatory | ADR-024 item 3, ADR-023 item 2 | §10.1 limit points (431 or other 4xx, 414) |
| `REQ-PRT-08` | Mandatory | ADR-026 item 2-3 | §10.1 `http1_serializer` |
| `REQ-PRT-09` | Mandatory (conditional) | Deferred: ADR-025 J-1 | HTTP/1.1 server behavior; server pending decision |
| `REQ-PRT-10`~`22` | Mandatory (conditional) | Deferred: ADR-025 J-2 | §10.4; ADR-026 item 1 specifies only oversized field-block handling among these |
| `REQ-PRT-23` | Mandatory | ADR-024 item 2-1, ADR-027 item 3-1 | §10.2 `ws_frame_codec` masking enforcement, adapter key generation (row split in Rev 4 addition) |
| `REQ-PRT-24` | Mandatory | ADR-024 item 4 | §10.2 `ws_frame_codec` frame header validation |
| `REQ-PRT-25` | Mandatory | ADR-024 item 4 | §10.2 `ws_message_assembler` incremental UTF-8 validation |
| `REQ-PRT-26` | Mandatory | ADR-024 item 3, ADR-023 item 2 | §10.2 `ws_frame_codec` L1, `ws_message_assembler` L2 |
| `REQ-PRT-27` | Mandatory | ADR-024 item 4 | §10.2 `ws_close_machine` |
| `REQ-PRT-28` | Mandatory | ADR-024 item 4 | §10.2 `ws_handshake` |
| `REQ-PRT-29` | Mandatory | ADR-022 item 3, ADR-020 | §10.2 WSS composition |
| `REQ-PRT-30` | Recommended | ADR-026 item 6 | `ws_handshake` Origin list (Rev 4 addition) |
| `REQ-PRT-31` | Mandatory (conditional) | Deferred: ADR-025 J-1 | permessage-deflate not offered |
| `REQ-PRT-32`~`41` | Mandatory (conditional) | Deferred: ADR-025 J-3 | §10.4 |
| `REQ-PRT-42` | Recommended | ADR-025 | UDP layer: library sends no automatic replies |
| `REQ-PRT-43`~`45` | Mandatory / Recommended (conditional) | Deferred: ADR-025 J-2 | §10.4 |
| `REQ-PRT-46`, `47` | Mandatory | ADR-024 L5, ADR-025 J-1 | Decompression-cap wrapper |
| `REQ-PRT-48`~`54` | Mandatory | ADR-026 item 5, ADR-024 item 3 | §10.1 `http1_response_parser`, `http1_serializer`, `http1_client_conn` (Rev 3) |
| `REQ-PRT-55`, `56` | Mandatory | ADR-024 item 4-2 | §10.1 `ws_frame_codec` (Rev 4) |
| `REQ-PRT-57` | Mandatory | ADR-026 item 2-3, item 5 | §10.1 `http1_serializer`, `ws_handshake` (Rev 4) |
| `REQ-SEC-01` | Mandatory | ADR-022 item 8 | §6.3 |
| `REQ-SEC-02` | Recommended | ADR-022 item 8 | Required argument in new API; tension in compatibility facade |
| `REQ-SEC-03` | Mandatory | ADR-023 item 1 | Listener |
| `REQ-SEC-04` | Mandatory | ADR-023 item 2, ADR-024 item 3, ADR-006, ADR-007 | §8.2 |
| `REQ-SEC-05` | Mandatory | ADR-024 item 4, ADR-006 item 8 | Per-connection core |
| `REQ-SEC-06` | Mandatory | ADR-023 item 3 | §7 |
| `REQ-SEC-07` | Mandatory | ADR-024 | Core error points + sanitizer tests |
| `REQ-SEC-08` | Recommended | ADR-023 item 3 | Doc cross-check job |
| `REQ-SEC-09`, `10` | Mandatory, Recommended | ADR-027 items 1–2 | §11 |
| `REQ-SEC-11` | Recommended | ADR-027 item 3, 3-1 | Seed = `crypto_random`, drawn once in `create_*` |
| `REQ-SEC-12` | Mandatory | ADR-023 item 2 | Limit-struct construction check; legacy field 0 handled in API design (Rev 4) |
| `REQ-TST-06`, `12` | Mandatory, Recommended | ADR-024 item 2 | Core target |
| `REQ-TST-11` | Mandatory | ADR-024 item 6 | MUST lists: HTTP/1.1 & WebSocket in `PV-32`, TLS client in `PV-36` (§19.10) (Rev 3) |
| X-08 | - | ADR-027 item 3 | `crypto_random` |
| X-09 | User decision | ADR-021, ADR-027 | Judgment only; no decision |

## 14. Feedback to Requirements

Recorded here without directly modifying the requirements documents:

1. **No HTTP/1.1 client requirements.** Consumers use the client (`R4-C32`, `R4-C97`), while Section 2.10 says "if implementing a server." Response-side requirements are needed: response body-length determination (TE/CL ambiguity), response header/body limits, forbidden characters and bare LF handling, response decompression cap, and request–response matching (or stating pipelining is unsupported). Check first whether R8 has response-side MUST claims (supplement investigation if not).
2. **Verification wording of `REQ-PRT-23`.** (Rev 3: ADR-027 item 3 switched to the OS source, so the original wording now aligns; leaving the note below is harmless.) "Verify key generation calls OS CSPRNG" differed from ADR-027 item 3 (`RAND_bytes`); requested changing to "calls cryptographic randomness source (`crypto_random`)." Source properties are promoted to investigation by `PV-31`.
3. **Scope of `REQ-TLS-11`.** `abort`, `stop`, errors, and deadline expirations close without close_notify (Section 4.4, ADR-003). Narrow the requirement to "on graceful close" or list the exceptions.
4. **Test matrix of `REQ-TLS-19`.** Transports in this phase are TCP TLS, HTTPS, and WSS. Note that DTLS, QUIC, and HTTP/2 columns are added when admitted at decision points. Same for the listener list (QUIC, DTLS) in `REQ-SEC-03`.
5. **`REQ-TLS-03` test (2).** The resumption test for a write-only client is meaningful only when session resumption is enabled (ADR-022 item 5, default off).
6. **`REQ-SEC-04` row 17 (TLS shutdown wait).** Provisional value without basis. Because it shares the runtime's close-wait deadline (ADR-003 item 6), merge into one row. Confirmation method: distribution of peer close_notify reply times in interoperability tests. (Rev 1: Core Design Rev 3 merged the two deadlines; the same request appears in `runtime-architecture.md` Section 14.3 item 4.)
7. **Counterexample candidates for `ASM-53`.** `pacs_bridge` passes a `bool` to `secure_messaging_client(id, verify_cert)` (`R4-C74`); the actual value is not in the investigation. `file_trans_system`'s QUIC may have run with self-signed certificates (B-7). Add verifying both actual values to the checklist.
8. **`REQ-TLS-22` and default-off.** RFC 9325's MUST is "implement a strategy" (`R7-C67`). This design provides the mechanism and defaults it to off (ADR-022 item 6). Confirm that the requirement wording does not mandate default-on; per-deployment defaults are set by the security plan.
9. **Assumption registration.** Register `ASM-59` (reserved): "Supported platforms' OS RNG calls (`getrandom`, `arc4random_buf`, `BCryptGenRandom`) block or signal failure prior to initialization, produce unpredictable output after `fork`, and report failure via return value" (verified by `PV-31`). Updated in Rev 3 (originally about OpenSSL `RAND_bytes`). This fills the `ASM-40`~`59` range; a new range is needed for the candidates below:
   - Candidate A: OpenSSL QUIC operates over a socketless datagram BIO without internal threads, driven by app-invoked event processing (`PV-29`, J-3 only).
   - Candidate B: nghttp2 exchanges bytes without internal threads or socket I/O (`PV-30`, J-2 only).
   - Candidate C: Whether linked libssl was built with `enable-sslkeylog` can be detected at build time or runtime (`PV-27`).
   - Candidate D (Rev 1): `F` from Section 3.6 (sum of chain DER + CA name list + `F0` 16 KiB) ≥ max consecutive handshake bytes our side sends without peer reply (`PV-34`). If false, normal connections may fail during handshake with "control output limit exceeded" (`K_max`'s 64 KiB margin absorbs first).
   - Candidate E (Rev 1): OpenSSL transfers incoming bytes from the BIO pair input into its internal read buffer before a full record accumulates, so records larger than BIO input + stash still progress (`PV-22`). TLS-side counterpart to core design `ASM-100` (2).
10. **Add open question.** Do consumers use HTTP compression (gzip/deflate), permessage-deflate, LZ4, or HTTP server (input to J-1)? No row exists in the investigation table (R4 Section 3.1).
11. **`REQ-SEC-02` and compatibility facade.** Compatibility facade's `use_ssl=false` plaintext default is in tension with `REQ-SEC-02` (Recommended). Record that it is satisfied only in the new API.
12. **Inbound TLS memory.** The `REQ-SEC-04` table has no row for TLS input stashing. This design fixes it to a constant bound (Section 3.3) with no tunable field. Decide whether to add a "fixed by design" row.
13. **(Rev 1) `H` and `K_max` rows.** Same request as core design Section 14.3 items 1–2. This document places their configuration fields in ADR-023 item 2 (`H`: `tls_limits`, `K_max`: `connection_limits`). Values are set by the requirements table.
14. **(Rev 1) TLS 1.2 record-size investigation.** R7 lacks claims on TLS 1.2 record size limits and per-AEAD-suite expansion. Core design `ASM-100`, Section 3.3's judgments, and `PV-22` rely on this. Supplemental investigation requested.
15. **(Rev 3) Body requirements on the handshake path.** `REQ-PRT-04` and `REQ-PRT-07`'s 413 are N/A on the WebSocket handshake path. This design rejects handshake requests with a body using 400 (Section 10.1). Either note this exception under "this phase is WebSocket server handshake" or promote body rejection to a requirement.

## 15. Feedback to Core Design

Recorded here without directly modifying `runtime-architecture.md` or ADR-001~012:

1. **TLS "shutdown write half" with continued receive.** ADR-003 item 6's `close()` discards received bytes after closing the write direction. TLS full shutdown (Section 4.3) must continue reading the peer's close_notify. Connections with a transform layer need an operation that drains the send queue, shuts down the write direction, and keeps delivering receive views to the transform layer. Please define the operation in Section 15.1 item 6 with these semantics.
2. **Internal receive pause.** The transform layer must pause runtime receives when the upper layer pauses (ADR-020 consequence 1). This must be tracked separately from user receive pause (ADR-006 item 3), resuming only when both are cleared.
3. **Where send limits are checked and un-checked enqueues.** ADR-006 item 1 checks the limit before enqueueing in `send`. When layers stack (WebSocket over TLS), the check must occur once at top-level public `send` for the whole message, while lower layers (framing, TLS plaintext, ciphertext) enqueue without re-checking, accounting only. TLS internal output (alerts, KeyUpdate replies, tickets, close_notify) must also enqueue without limit checks, meaning the limit may be exceeded by record headers/tags (Section 9). Please split these two enqueue paths in the runtime API.
4. **Timing of connect callback.** `runtime-architecture.md` Section 5.2's accept path says "dispatch connect callback then issue receive." With a transform layer, receive must be issued first and the connect callback invoked only after handshake and post-checks pass. The client path (Section 5.2 (5)) already reads this way; add the same sentence to the accept path, and note that connection count limits (ADR-006 item 4) include handshaking connections.
5. **Close-wait deadline.** ADR-003 item 6 mentions a "close-wait deadline," but it is missing from ADR-007 item 8's deadline list (connect, read idle, write stall, overall idle, handshake). Add it to the deadline set with a configurable value (merged with `REQ-SEC-04` row 17).
6. **Delivery of transport EOF.** Per Section 15.1 item 6, the runtime delivers EOF to the transform layer separately from errors. Guarantee that all bytes received prior to EOF are delivered to the transform layer before EOF arrives (same ordering rule as `REQ-IO-16`).
7. **Receive buffer size and BIO size.** Changing ADR-005 item 4's receive buffer (provisional 17 KiB) changes the TLS input stash bound (Section 3.3). Review `PV-04` and `PV-22` measurements together.
8. **Metrics.** Reserve slots in the runtime snapshot for TLS and protocol metrics: handshake failures (by reason: verify, hostname, version, timeout), truncations, incomplete shutdowns, shutdown timeouts, keylog-environment rejections, protocol malformed errors (by protocol), and per-limit rejections (extending ADR-006 item 7).
9. **Additions to error-value list (Section 15.2 item 16).** TLS: certificate verify failed, hostname mismatch, peer cert missing, version mismatch, no trust anchors, truncated, shutdown incomplete, shutdown timeout, TLS library version mismatch, keylog environment. Protocol: malformed (per-protocol reason), limit exceeded (per limit), invalid field (send).
10. **Simulation backend capabilities.** TLS tests run real OpenSSL over the simulation backend, which must support injecting arbitrary fragmentation boundaries, transport EOF, RST, and delays (ADR-011).

### 15.1 Resolution Status (Rev 1: Core Design Rev 3)

Items 1–10 above are preserved as originally sent. The core design's dispositions and where they are reflected here:

| Item | Status | Core Design Outcome | Reflected Here and in ADRs |
|------|--------|---------------------|----------------------------|
| 1 | Resolved (accepted) | ADR-003 item 6: graceful close shuts down write half and passes receives to sink until termination condition, which includes transform layer's "shutdown complete" | §4.2 table, §4.3 |
| 2 | Resolved (accepted) | ADR-006 item 3: receive pause is a per-reason flag set (user, transform layer, protocol adapter); when empty, "receive resumed" goes to transform layer first | §5 table row 4, §9, ADR-020 consequence 1 |
| 3 | Resolved (accepted with revision) | ADR-006 item 1-1: reserved enqueue (`B ≤ C`) and control enqueue (`K ≤ K_max`). Reservation overrun is a programming error (TLS 1.2 spills to `K`). New obligations: `f(m)` bound, reporting `F` | §3.2, §3.5, §3.6, §8.2, §9, ADR-020 item 8, ADR-024 item 3, `PV-34` |
| 4 | Resolved (accepted with revision) | §5.2: connect callback after handshake. ADR-006 item 4: handshaking connections counted, plus in-flight handshake cap `H` | §4.5, §5 table row 13, ADR-023 item 2 |
| 5 | Resolved (accepted) | ADR-007 item 8: close-wait added to deadline list; shared by plaintext and TLS | §4.3, ADR-023 item 2 (removed shutdown-wait from `tls_limits`) |
| 6 | Resolved (accepted) | ADR-003 item 6: all pre-EOF bytes delivered to sink before EOF; EOF also deferred while paused | §4.2 unchanged (precondition holds) |
| 7 | Resolved (accepted) | ADR-005 item 4: receive buffer and input stash move together; lower bound `2^14+256` is TLS 1.3 only (`ASM-100`) | §3.3 (TLS 1.2 table), `PV-22` |
| 8 | Resolved (accepted) | ADR-012 item 3: registration slot for layer metrics | Metric list below |
| 9 | Resolved (accepted with revision) | §9.2: each layer defines its own category and runtime forwards uninterpreted | §4.6, §8.5, §16 item 16 |
| 10 | Resolved (accepted) | ADR-011 item 1: injects fragmentation, EOF, RST, delay, "peer not reading" | §5 table row 15, `PV-22` |

Metrics for item 8 (registered by this layer via ADR-012 item 3; names illustrative):
- TLS: `tls.handshake_failed{reason}` (verify, hostname, no_cert, version, other), `tls.handshake_timeout`, `tls.truncated`, `tls.shutdown_incomplete`, `tls.shutdown_timeout`, `tls.keylog_environment_rejected`, `tls.write_output_excess` (Section 3.5 rule 3), `tls.handshaking` (current gauge).
- Protocol: `http1.malformed{reason}`, `websocket.malformed{reason}`, `{protocol}.limit_exceeded{limit}`, `websocket.control_replies`.

### 15.2 New Feedback Added in Rev 1

11. **Pre-handshake `E`.** Core design ADR-006 item 1-1 supplement reserves `E12` for sends during handshake. When a context's minimum version is TLS 1.3 (`messaging`, `quic` profiles), TLS 1.2 cannot be negotiated; allow such connections to use `E = 256` from the start. The transform layer reports this from the context (Section 3.5 rule 8). Judgment: over-reserving is safe, so rejecting this causes no correctness issue.
12. **Default `K_max` for plaintext connections.** ADR-006 item 1-1's formula has only TLS terms. Plaintext WebSocket connections also control-enqueue Pong and Close replies (Section 8.2). Document in item 1-1 that plaintext connections default `K_max` to the formula's headroom (64 KiB, provisional). ADR-023 item 2 assumes this.
13. **Target of the reservation-overrun assertion.** Under Section 3.5 rules, transform-layer enqueues structurally cannot exceed the reservation. That assertion catches bugs in protocol-layer `f(m)` and plaintext-connection enqueues. Interpret `PV-13`'s "0 reservation-overrun assertions" accordingly; the transform layer instead exposes `tls.write_output_excess`.

## 16. Constraints for the API Compatibility Design (ADR-040 and Later)

> Rev 2: The API compatibility design responded to this section in `api-compatibility.md` Section 14 (T-01~T-12). Final per-item rulings are in Section 19. The items below are preserved as originally sent.

1. **Handling of plaintext (`DC-08`).** New API connection/listener factory functions require `transport_security` as a mandatory parameter (`plaintext()`, TLS client context, TLS server context) with no default argument. Compatibility facade `use_ssl=false` stays plaintext, while `use_ssl=true` either enforces real TLS or returns a creation error—no fallback path to plaintext (ADR-022 item 8).
2. **Security-implying names.** `wss://`, `https://`, and `secure_*` follow Section 6.3's scheme table and type constraints. Do not alias `secure_*` to plaintext types (`R2-C109`).
3. **Disabling verification.** Disabling verification is possible only via a dedicated factory function whose name makes it explicit—never via a `bool verify_cert` parameter. Compatibility `secure_messaging_client(id, verify_cert)` (`R4-C74`) maps `false` to that factory with deprecation and warning (ADR-022 consequence 4).
   - Rev 3 (T-13): "maps" means the migration guide migrates it. The `secure_messaging_client` class is not kept in the new module (S3, Section 19.8). Deprecation warnings are runtime logs and counters on compatibility field `verify_certificate=false`.
4. **TLS configuration fields.** Every field is read by the policy compiler. Non-empty legacy `cipher_list` is a creation error; `tls_version` strings accept only known values and reject others (`REQ-API-14`). Role-dependent fields like `verify_peer` are split into client server-verification and server client-authentication.
5. **Context immutability.** TLS contexts are immutable after creation. Certificate rotation is exposed via creating a new context for subsequent connections (`REQ-TLS-08`).
6. **Bind address.** New listener factory functions require a bind address. In compatibility facades, an empty address means all interfaces and is documented in reference and migration docs. Expose querying the actual bound address/port (ADR-023 item 1).
7. **Limit configuration.** Component configs contain per-layer limit structs (`connection_limits`, `tls_limits`, `http1_limits`, `websocket_limits`). "Unlimited" is only a named value; 0 on a size limit does not mean "off" (ADR-023 item 2). Previously unread fields (`max_message_size`, `idle_timeout`, `handshake_timeout_ms`) move into these structs and are actually read. (Rev 1) Place in-flight handshake cap `H` (`tls_limits`) and control-output cap `K_max` (`connection_limits`, default "auto") in these structs. `K_max` rejects `unlimited` and returns a creation error if below the formula lower bound (ADR-023 item 2).
8. **Connect callback semantics.** On TLS connections, the connect callback fires once after handshake and verification succeed. Handshake failure emits no connect callback—only one error callback and one close notification. Document in public header comments.
9. **`stop()` and close_notify.** `stop()` does not guarantee close_notify. To send close_notify, call `close()`, await close notification, then call `stop()`. Document publicly and list in behavioral changes (Section 4.4).
10. **Distinguishing close outcomes.** Close notifications or error callbacks must distinguish clean shutdown, truncation, incomplete shutdown, and shutdown timeout (`REQ-TLS-12`). Fast shutdown is explicit opt-in only (argument or separate function, `REQ-TLS-13`).
11. **Synchronous adapter.** If providing a synchronous adapter emulating legacy `secure_messaging_client::start()` blocking (`R2-C17`), it must be external-thread-only with a heap wait state held by shared ownership by the callback, preventing late callbacks after timeout from touching stack objects (`R2-C116`).
12. **Session resumption and 0-RTT.** Default off. Enabling server tickets requires supplying key-rotation configuration. Provide no API to enable 0-RTT (ADR-022 item 5).
13. **Send errors.** Sending fields containing forbidden characters returns "invalid field" without closing the connection (ADR-026). Send-limit enforcement occurs once at top-level `send` on reservation `r(m)` (core design ADR-006 item 1-1); public docs must note that the send limit includes framing and TLS expansion, and that a peer who stops reading while triggering control replies may be closed for "control output limit exceeded" (Rev 1).
14. **Excluded protocols.** Do not include h2c, reliable UDP, or pre-decision HTTP/2, gRPC, QUIC, and DTLS facades in the new module. Document them in an "Unsupported" section (ADR-025 item 3).
15. **Key logging.** Public API must not expose keylog-callback settings in release builds (debug-only header or conditional declaration). Document the "keylog environment" error when `SSLKEYLOGFILE` is set in release builds (ADR-027).
16. **Error values.** Map TLS and protocol error values from Section 15 item 9 to public error codes; API design defines constants outside `common_system`'s -600 range. (Rev 1) Values and categories are defined in Section 4.6 (`network.tls`) and Section 8.5 (`network.http1`, `network.websocket`); the runtime forwards them uninterpreted, and the API design maintains per-category mapping tables.
17. **Behavioral-change list candidates (`REQ-MIG-07`).** Client verification & hostname checking default-on (B-6, B-7), `use_ssl=true` real TLS (B-5, B-8), session resumption default-off, no close_notify on `stop()`, bare LF rejection, forbidden-character send error, release keylog-environment rejection, `cipher_list` rejection.

## 17. Assumptions

### 17.1 Existing Assumptions Relied Upon
`ASM-40` (`SSL_shutdown` return, `PV-20`), `ASM-41` (BIO pair EOF, `PV-21`), `ASM-42` (unaffected because memory BIO was not chosen), `ASM-43` (kTLS out of scope), `ASM-44` (default ticket key, avoided by default-off, `PV-23`), `ASM-45`, `ASM-49` (`PV-24`), `ASM-46` (`PV-25`), `ASM-47` (`PV-26`), `ASM-48` (`PV-27`), `ASM-50`, `ASM-51` (J-4, `PV-28`), `ASM-52` (`PV-32`), `ASM-53` (Section 14 item 7), `ASM-54` (limit measurement), `ASM-55` (D3), `ASM-56` (J-3), `ASM-57` (`PV-22`), `ASM-58` (plan verification), `ASM-11` (connection scale), `ASM-30` (J-3 input). (Rev 1) Core design's `ASM-100` (TLS 1.2 record expansion, Section 3.3, `PV-22`).

### 17.2 Newly Proposed Assumptions
`ASM-59` and Candidates A–E (Section 14 item 9). Number registration is owned by Requirements.

## 18. Low-Confidence Decisions

| Decision | Reason |
|----------|--------|
| Reject keylog environment at runtime (ADR-027 item 4-2 point 3) | Breaks TLS in operational environments where `SSLKEYLOGFILE` is set globally for other programs. Unknown whether libssl option detection works (`PV-27`); if not, the user must weigh operational cost vs. security benefit |
| Revocation checking default-off (ADR-022 item 6) | Interpreted RFC 9325 MUST as "implement." Regulated (D6) deployments may require default-on |
| Split minimum-version profiles (ADR-022 item 3) | Treating custom framing as an RFC 9852 "new protocol" is a judgment. Not investigated whether existing deployments have TLS 1.2-only peers |
| Custom HTTP/1.1 and WebSocket implementation (ADR-025 item 1) | External parsers (llhttp, etc.) were not investigated for I/O model and strict mode, so alternative comparison is incomplete. MUST count from `PV-32` may change the judgment |
| OS entropy source for cryptographic RNG (ADR-027 item 3, Rev 3) | Investigation has no claims on OS RNG API properties (`ASM-59`). Requires three platform branches. Revisit if FIPS is required (X-09) |
| Strict rules during `WANT_WRITE` (ADR-020 item 4) | Relies on judgment that "output drain always succeeds, so `WANT_WRITE` resolves within the same pump." Unconfirmed before `PV-22` |
| Single `SSL_shutdown` after truncation (Section 4.2) | Judgment to satisfy `REQ-TLS-11`. Untested whether sending close_notify after peer already closed write half causes interop issues |
| HTTP/2 field-block option (a) (ADR-026 item 1) | HTTP/2 is pre-decision and may not be built; moot if an external library is chosen |
| Compatibility facade default bind "all interfaces" (ADR-023 item 1) | Preserves legacy behavior, opposite of security default (loopback); unknown whether consumers pass explicit addresses |
| Estimated ~100 KiB TLS memory per connection (Section 3.3) | OpenSSL internal buffer figure is from docs, not measured (`R7-C109`) |
| `F` formula and `F0` = 16 KiB (Section 3.6, Rev 1) | No investigation claims on handshake message sizes; key-share sizes (default groups) and auto chain-building behavior are unknown (`PV-34`) |
| Send output classification rules (Section 3.5, Rev 1) | Relies on judgment that one `SSL_write_ex` produces one record and excess bytes are co-emitted control records. Backed by `R7-C108` for TLS 1.3, but co-emission of control records is not in investigation (`PV-22`) |
| Receive progress on large TLS 1.2 records (Section 3.3, Rev 1) | Relies on OpenSSL BIO consumption behavior (Candidate E); unverified |
| Facade target layout (Section 19.2, Rev 2) | Changes API design's ADR-046 table; escalates to user decision if not accepted (Section 19.7) |
| Error notification on `abort()` (Section 19.4, Rev 2; extended to plaintext in Rev 3) | Could trigger false alarms if apps treat post-`abort()` error callbacks as failures, though `operation_cancelled` can be filtered via `error_kind` |
| Compatibility TCP facade TLS profile `standard` (Section 19.3, Rev 2) | Allows TLS 1.2 because peer TLS 1.3 support is unknown; differs from new API's `messaging` (1.3) default |
| `ca_cert_path` replaces platform anchors (Section 19.3, Rev 2) | Legacy behavior uninvestigated (field was unused, `R2-C21`); judgment tailored to consumers using private CAs |
| TLS fields not rejected when `use_ssl=false` (Section 19.3, Rev 2) | Interprets `REQ-API-14` as "conditionally read"; strict interpretation would require an error |
| Transform layer supplies handshake/TLS close-wait timeout error values (Section 19.5 item 3, Rev 3) | Introduces a "use transform layer value if present" branch in runtime deadline handling. If core design declines (Section 19.6 item 8), both runtime and TLS values remain |

## 19. Decisions Aligned with the API Compatibility Design (Rev 2, Rev 3)

Inputs: `api-compatibility.md` Section 14 (Rev 1: T-01~T-17, 14.1, 14.2) and ADR-040, ADR-042, ADR-043, ADR-044, ADR-045, ADR-046, ADR-047, ADR-048 (Rev 1), ADR-050. This section closes the round-trip between the two designs. The API design documents are not modified directly; items to reflect there are listed in Section 19.6.

### 19.1 Summary of Rulings

| ID | Ruling | One-Line Summary | Reflected In |
|----|--------|------------------|--------------|
| T-01 | Accepted | Compatibility facade `use_ssl=false` is plaintext; new API requires `transport_security`. Written on top of user decision D10's recommendation | ADR-022 item 8 (unchanged) |
| T-02 | Accepted | Factory name is `insecure_no_verification`. Legacy field `verify_certificate=false` maps to it with a warning log and counter per creation; no compiler warning (matches Section 14.2 cross-check) | ADR-022 item 9 |
| T-03 | Accepted with revision | Facades with `use_ssl` sit on targets above the TLS target. In builds without TLS, `use_ssl=true` returns `operation_not_supported` without opening a socket (Section 19.2) | ADR-022 item 9, ADR-046 change in §19.6 |
| T-04 | Accepted | When compatibility TCP server has `use_ssl=true`, session dynamic type is `secure_session` (S2), a sibling of `messaging_session` (not derived from it) | ADR-022 item 9 |
| T-05 | Accepted (4 rulings) | Accepts per-layer categories (ADR-048 Rev 1); runtime category named `network.runtime`. Handshake timeout arrives as a single TLS value. Requests one new constant for three sync failures (ADR-048 chooses the name; this design maintains the failure list). Section 19.5 | §4.6, §8.5, §19.5 |
| T-06 | Accepted with revision | Allows TLS over an adopted socket, with `transport_security` as a mandatory parameter (not optional) and expected hostname mandatory for client role | ADR-020 item 9 |
| T-07 | Accepted | `close()` sends close_notify (full shutdown); `stop()` and `abort()` do not. Public name for fast close is `abort()`. `abort()` emits one `operation_cancelled` error notification before the close notification for both plaintext and TLS (Rev 3, `REQ-TLS-44`) | ADR-020 item 9, §19.4 |
| T-08 | Accepted | Only new API requires bind address. Compatibility paths (both config-only and `runtime&` overloads) treat empty address as all interfaces and log actual bound address at info level | ADR-023 item 1 (unchanged), item 4 |
| T-09 | Accepted | Four-column mapping table: legacy field → new member → control (SC) → handling when unmappable. No public field becomes unread in the new implementation | ADR-023 item 4, §19.3 |
| T-10 | Accepted | Saturation disconnect triggers only on top-level `send` rejection. Disconnect is a public-API-layer immediate close without close_notify, preceded by `send_queue_full` error notification. `K_max` overrun is distinct as `control_output_limit` | ADR-020 item 9, §19.4 |
| T-11 | Accepted | Pre-decision protocols (HTTP/1.1 server, compression, QUIC) and excluded protocols are omitted from the first release (ADR-040 "pre-decision" tier, compile error). Consumer usage confirmation triggers J-1/J-3, and legacy repo archival (`REQ-MIG-17`) is gated on those decisions | ADR-025 items 2–3 |
| T-12 | Accepted | Security aliases like `secure_ws_client` are not defined (S3). Reverse `static_assert` and "0 `secure_*` headers in non-TLS packages" check added | ADR-022 item 9 |
| T-13 | Accepted API position | `secure_messaging_client(id, verify_cert)` is omitted from the new module (S3). Section 16 item 3 was not meant to retain the constructor; corrected. Section 19.8 | §16 item 3, ADR-022 item 9 |
| T-14 | Unified | Control annotations use ADR-050 item 1's single format. ADR-023 item 3's annotations and cross-check job are the same mechanism; ADR-023 adopts ADR-050's format and applies it to TLS policy struct fields as well. Section 19.8 | ADR-023 item 3 |
| T-15 | Accepted | No synchronous adapter. If added later, it must obey Section 16 item 11 | - |
| T-16 | N/A | Request is for the security plan; this design provides Section 19.3's "Control" column as `struct.field` evidence | - |
| T-17 | Accepted | No 0-RTT API. Keylog callback absent from release public headers. Keylog environment also fails legacy `use_ssl=true` creation with the new constant from Section 19.5 item 4 | §19.5 |

### 19.2 Why `REQ-SEC-01` Holds Structurally Without the TLS Target (T-03)

**Target layout (decision).**

```
kcenon::network          runtime, TCP/UDP, public interfaces, udp_facade, transport_security (plaintext | security_context ptr),
                         crypto_random (OS entropy source, Rev 3)
                         Knows nothing of OpenSSL; sees security contexts only via abstract base security_context
kcenon::network_tls      tls_client_context, tls_server_context (derived from security_context), transform layer,
                         secure_session, TLS client/server factories                  deps: network, OpenSSL
kcenon::network_facade   tcp_facade                                                   deps: network (+ network_tls*)
kcenon::network_ws, kcenon::network_http   WebSocket, HTTP/1.1 and their facades      deps: network (+ network_tls*)
* Linked only when the package is built with TLS enabled (CMake option / vcpkg feature, default ON)
```

- TLS support is chosen once at package build time, not at consumer link time; two copies of the same facade are never installed. Judgment: to let facades invoke TLS without global registration (`REQ-TST-07` forbids it) or consumer-side macros (ADR-046 item 3 forbids it), facades must sit above the TLS target.
- (Rev 3) Cryptographic RNG `crypto_random` lives in `kcenon::network` and uses OS entropy sources (ADR-027 item 3 Rev 3). Thus non-TLS packages still ship the WebSocket client, and masking keys come from the exact same implementation regardless of TLS feature state.
  - Judgment—why the other three paths were rejected:
    - "Omit WebSocket client in non-TLS packages": creates a feature gap for plaintext `ws://` consumers.
    - "WebSocket target always depends on OpenSSL": breaks the 0-OpenSSL-symbol check on non-TLS builds (test 5 below) and muddies the TLS feature option.
    - "Second OS-source implementation": causes two builds to run different RNG code, so non-TLS CI would not test the production RNG.
  - Standardizing on the OS source gives one implementation across both builds—the reversible path already noted in ADR-027 ("cost to reverse: one function's implementation")—and matches `REQ-PRT-23`'s original OS CSPRNG wording.
- Move `tcp_facade` from `kcenon::network` to `kcenon::network_facade`. Reason: if `kcenon::network` depended on OpenSSL in TLS builds, ADR-046 item 2's split rationale would vanish. This modifies ADR-046 item 2's table (Section 19.6).

**Structural guarantee.** There are four security-implying entry points; below is why none can fall back to plaintext:

| Entry Point | Without TLS Target | Why Plaintext Fallback Is Impossible |
|-------------|--------------------|--------------------------------------|
| Compatibility facade `use_ssl=true` (`tcp_facade`, `http_facade` client) | `operation_not_supported` creation error | Facade first converts config via a single `select_security(config) → Result<transport_security>`. Internal socket-creating functions require `transport_security`. In non-TLS builds, the `use_ssl=true` branch of `select_security` only returns an error, so no code path reaches socket creation—checked before DNS resolution or socket open |
| New API TLS selection | Does not compile | TLS context types exist only in `kcenon::network_tls`; the only `transport_security` constructible is `plaintext()` |
| URL schemes `https`, `wss` | `invalid_argument` creation error | Scheme table (Section 6.3) lives in `kcenon::network`; passing `plaintext()` to a TLS-required scheme returns an error, and no security context can be built without TLS |
| `secure_*` types (`secure_session`, etc.) | Undefined (compile error) | Headers exist only in the `kcenon::network_tls` install tree |

**Non-TLS build tests.** CI includes a "TLS feature OFF" build running the following on the real backend with `sys_api` counting decorators (ADR-011):
1. `tcp_facade::create_client`/`create_server` with `use_ssl=true` → `operation_not_supported`; call counts for `socket`, `bind`, `connect`, `listen`, and resolve are all 0; server port can immediately be bound by another socket.
2. `http_facade` client with `use_ssl=true` → same result and zero counts.
3. New API with `https://`, `wss://` URLs and `plaintext()` → `invalid_argument`, zero counts.
4. Translation units using `secure_session` or `tls_client_context` fail to compile (compile-fail test); install tree contains 0 `secure_*` headers.
5. Installed library binaries contain 0 OpenSSL symbol references (symbol check).
6. Control: in the TLS-enabled build, items 1–3 emit wire bytes starting with a TLS record or fail with a verification error (matching `REQ-SEC-01` verification).
7. (Rev 3) All frames sent by a WebSocket client over `ws://` are masked. Masking keys pass `REQ-PRT-23`'s auxiliary test: over N = 1000 keys on one connection, (a) ≥ N − 1 distinct keys, and (b) consecutive differences (mod 2^32) are not constant and have ≥ N/2 distinct values. Primary check is source inspection confirming keys come exclusively from `crypto_random`. Because test 5 verifies 0 OpenSSL symbols in this build, keys come from the OS source. Failure injection uses a test-build-only seam: a test-only translation unit replaces the `crypto_random` implementation at link time, and artifact checks verify that symbol is absent from product and installed artifacts (mechanism: core design ADR-011 item 1 and `runtime-architecture.md` Section 8 Rev 5; ruling J3, ADR-027 item 3-1; originally a `sys_api` RNG slot). When failure is injected, `send` fails with `internal_error` and no frame is transmitted.

### 19.3 Compatibility Configuration Field Mapping Table (T-09)

Field list is from `R2-C20`. "Handling" specifies behavior on unmappable values (`REQ-API-14`, C-17). Error codes are from ADR-048 item 2.

| Facade & Field (Default) | New Member | Control | Handling |
|--------------------------|------------|---------|----------|
| TCP client `host`, `port`, `client_id` | Target endpoint; when TLS, `host` is expected name (hostname or IP) | SC-36 | Empty `host` with `use_ssl=true` → `invalid_argument` |
| TCP client `timeout` (30s) | `connection_limits` connect deadline | SC-20 | ≤ 0 → `invalid_argument` (as today). Enforced for the first time (behavioral change) |
| TCP client `use_ssl` (false) | `transport_security` selection | SC-37 | `true` in non-TLS package → `operation_not_supported` |
| TCP client `ca_cert_path` (empty) | `tls_client_policy` trust anchors; if set, replaces platform anchors (judgment) | SC-35, SC-45 | Unreadable or malformed → `invalid_argument`. 0 anchors → `invalid_argument` (`details`: `no_trust_anchors`) |
| TCP client `verify_certificate` (true) | `server_auth`; `false` maps to `insecure_no_verification` | SC-35, SC-74 | No error; `false` logs warning and increments counter per creation; marked deprecated in docs |
| TCP server `port`, `server_id` | Listener (empty address = all interfaces) | SC-51 | Unchanged |
| TCP server `use_ssl` (false) | `transport_security` selection | SC-37 | Same as above |
| TCP server `cert_path`, `key_path` | `tls_server_policy` credentials | SC-60 | Missing, unreadable, or mismatched key/cert when `use_ssl=true` → `invalid_argument` |
| TCP server `tls_version` (empty) | Minimum version; accepts only `"TLSv1.2"`, `"TLSv1.3"` | SC-39, SC-40 | Any other string → `invalid_argument` |
| TCP pool `pool_size`, `acquire_timeout` | Connection pool (owned by API design) | SC-74 | Follows ADR-050 item 4 (Rev 4). `pool_size` ≤ 0 → `invalid_argument`. `acquire_timeout` == 0 → mapped to named infinite wait (`pool_wait::forever`, provisional name) with one warning log and one SC-74 counter per pool creation. Negative → `invalid_argument` |
| UDP `host`/`port`/`client_id`, `port`/`server_id` | Datagram socket | - | Unchanged |
| WebSocket client `client_id`, `ping_interval` (30s) | `websocket_options.ping_interval`: sends Ping at this interval (control enqueue) | SC-27 (inbound), SC-29, SC-74 | (Rev 4 addition, ADR-050 item 4, `REQ-SEC-12`) In new API `websocket_options.ping_interval`, ≤ 0 is creation error `invalid_argument`; disabling requires a named value (`ping_interval::off`, illustrative, matching `deadline::off`), emitting one warning log and one SC-65 counter. Only compatibility field `0` maps to that named off value (legacy never sent Pings regardless of value, `R2-C47`), with one warning log and one SC-74 counter per creation. Negative compatibility field → `invalid_argument`. Positive values now actually send Pings (behavioral change, `R2-C47`, `R4-C66`). Originally stated "0 = off" |
| WebSocket server `port`, `path` ("/"), `server_id` | Listener, handshake request-target matching | SC-54 | Upgrade request to another target → 404 then close |
| HTTP client `client_id`, `timeout` (30s), `path` ("/") | Connect deadline and response-header receive time (both use `timeout`), default request target | SC-20, SC-83 | ≤ 0 → `invalid_argument` |
| HTTP client `use_ssl` (false) | `https` scheme and `standard` profile | SC-37 | `true` in non-TLS package → `operation_not_supported` |
| HTTP server `port`, `server_id` | None (pre-J-1) | SC-73 | `http_facade::create_server` omitted from first release (pre-decision, compile error, T-11) |
| (new, appended at end) send-saturation policy | ADR-044 item 2 | SC-21 | Not present currently |
| QUIC client/server fields | Structs not defined (S3) | SC-73 | Compile error |

- No public field in the table above becomes unread in the new implementation. When `use_ssl=false`, TLS fields (`ca_cert_path`, `verify_certificate`, `cert_path`, `key_path`, `tls_version`) are unused; they are not treated as errors, and non-default values emit an info log. Judgment: consumers may populate these fields from config files (`R4-C71`), and they have no security effect in plaintext mode; they are treated as conditionally read under `use_ssl=true` in `REQ-API-14`'s read-path table.
- Dead configs outside public headers (`tls_config`, `R2-C77`; WebSocket `auto_reconnect`, `R2-C46`) lived in `src/internal` and are S3 with no consumer usage evidence.
- The compatibility TCP facade uses the `standard` TLS profile (1.2+, 1.3 preferred); if `tls_version` is given, it sets the lower bound. Judgment: it is unknown whether legacy peers (e.g., `pacs_system`'s own TLS server, `R4-C73`) support TLS 1.3. The new API's TCP TLS default is `messaging` (1.3) (ADR-022 item 3).
- The SC numbers above link directly to rows in `plan/security/security-plan.md` Section 2. Field annotations `/// control: SC-nn` (ADR-050 item 1 format, ADR-023 item 3) follow this table (Section 19.8 T-14).

### 19.4 Close Outcomes and close_notify (T-07, T-10, `REQ-TLS-44`)

| Termination Path | Sends close_notify | Error Notification (Immediately Before Close) | Close Notification |
|------------------|--------------------|-----------------------------------------------|--------------------|
| `close()`, bidirectional close_notify exchange | Yes | None (clean) | Once |
| `close()`, peer EOF without close_notify | Yes | `shutdown_incomplete` (`network.tls`) | Once |
| `close()`, close-wait deadline | Yes (delivery unknown) | `shutdown_timeout` (`network.tls`, §19.5 item 3) | Once |
| Peer sends close_notify first, we reply | Yes | None (clean) | Once |
| Peer EOF without close_notify (truncation) | Once (§4.2) | `truncated` (`network.tls`) | Once |
| `abort()` | No | `operation_cancelled` (`network.runtime`, both plaintext and TLS, Rev 3) | Once |
| Compatibility send-saturation disconnect | No | `send_queue_full` | Once |
| Control output limit exceeded | No | `control_output_limit` | Once |
| Connection error, deadline expiry, fatal TLS error | No (alert only on fatal TLS error) | Corresponding cause value | Once |
| Component `stop()`, runtime destruction | No | None | None (ADR-043 item 6) |

- `REQ-TLS-44`: every TLS connection ending without close_notify emits an error notification first. `stop()` emits no notification at all, so it never reports a clean close.
- `abort()` emits the error notification for both plaintext and TLS (Rev 3, final value fixed by team-lead). One transport-independent rule applies: any non-clean close carries its reason in an error notification. Because `abort()` is a new member, there is no legacy plaintext behavior to preserve, and compatibility close callbacks lack a reason parameter (ADR-043 item 1 point 8), making this ordering the only way to distinguish it.
  - Rev 2's initial draft was "TLS only; plaintext emits only close notification per ADR-044 item 5."
- Why saturation disconnect does not send close_notify: it is an immediate close (ADR-044 item 2). A full send queue means the peer is not reading, so an enqueued close_notify would not go out, and waiting on close-wait would violate ADR-044's "immediate."
- Saturation checks apply to reservation `r(m)` (including framing and TLS expansion). Compatibility consumers counting only plaintext bytes may hit saturation earlier than the raw cap; document publicly (Section 16 item 13).
- `K_max` overrun disconnects on both paths regardless of send-saturation policy, distinguished from `send_queue_full` via `control_output_limit`.

### 19.5 Error Values (T-05, T-17)

Per-layer categories are accepted (ADR-048 Rev 1). The categories and values in Sections 4.6 and 8.5 are final. This section answers the remaining four questions:

1. **Runtime category is `network.runtime`.** Layer categories are `network.tls`, `network.http1`, `network.websocket`. Post-decision protocols add `network.<protocol>`. Numeric values are frozen in the first release and append-only thereafter (ADR-048 item 1 applied to all categories).
2. **`error_kind` mapping.** Each category's `equivalent` maps as follows:

| `error_kind` | `network.tls` | `network.http1` | `network.websocket` |
|--------------|---------------|-----------------|---------------------|
| `timeout` | `handshake_timeout`, `shutdown_timeout` | `timeout` | `timeout` |
| `peer_closed_abnormally` | `truncated`, `shutdown_incomplete`, `fatal_alert_received` | `connection_closed_mid_message` | `closed_by_peer` |
| `security_failure` | `certificate_verify_failed`, `hostname_mismatch`, `peer_certificate_missing`, `protocol_version_mismatch`, `handshake_failed` | - | `handshake_rejected` |
| `protocol_violation` | - | `malformed`, `unexpected_status` | `malformed`, `protocol_violation`, `invalid_utf8` |
| `resource_limit` | - | `limit_exceeded` | `limit_exceeded` |
| `local_misuse` | - | - | - |
| `internal_error` | - | - | `crypto_random_failed` |
| `connect_failed` | - | - | - |
| `cancelled` | - | - | - |

   - (Rev 4) Sync failure names (`no_trust_anchors`, `library_version_mismatch`, `keylog_environment`, `invalid_policy`, `invalid_field`) are not category values; they appear only in `Result`'s `details`. Thus every category value arrives via async error notification and maps to an `error_kind` (ruling J4). Originally `invalid_policy` and `invalid_field` were mapped to `local_misuse` (V2-B-19).
   - (Rev 4, cross-checked with ADR-048 Rev 4) ADR-048 added `connect_failed`, `cancelled`, and `internal_error` to `error_kind`. Removed the "ADR-048 adds condition" note from `internal_error`. No layer-category value maps to `connect_failed` or `cancelled`. Judgment: connection refused and DNS failures are runtime values, and `abort()` cancellation is runtime `operation_cancelled` (Section 19.4). TLS handshake failures repeat identically unless config or peer changes, so they stay under `security_failure`. `handshake_rejected` (upgrade response validation failure, `REQ-PRT-28`) is also `security_failure`; because transient rejections like 503 also arrive here, consumers deciding whether to retry inspect the auxiliary status code (document publicly).
3. **Handshake timeout arrives as a single TLS value (matching API recommendation).**
   - The runtime handshake deadline is armed only when a transform layer is present (ADR-007 item 8). On expiry, the runtime does not synthesize its own value; it notifies the transform layer and uses the returned `network.tls` `handshake_timeout` as the cleanup error.
   - By the same rule, TLS close-wait expiry is `network.tls` `shutdown_timeout`, while plaintext close-wait expiry is `network.runtime` `close_timeout`.
   - Consumers thus see only one handshake-timeout value on TLS connections; `handshake_timeout` is removed from the runtime category (Section 19.6 item 2).
   - WebSocket upgrade-response wait expiry uses the HTTP header-receive deadline and reports `network.websocket` `timeout`.
4. **Synchronous `Result` codes. One new constant is requested; ADR-048 chooses its name (current proposal: `secure_transport_unavailable`), and this design maintains only the list of failures mapped to it:**
   - `invalid_argument` (-1): `invalid_policy` (non-empty `cipher_list`, unknown `tls_version`, contradictory config), missing/malformed cert or key file, key mismatch, `no_trust_anchors`, forbidden character in outbound field (`invalid_field`). Sync-only name recorded in `details` (ADR-048 item 2, item 1-1 point 2; Rev 4 changed "layer value name").
   - `operation_not_supported`: non-TLS package, valid policy value unsupported by the transport.
   - Failures mapped to the new constant: `keylog_environment`, `library_version_mismatch`, OpenSSL's own RNG initialization failure (TLS context creation). Configuration is valid, but the runtime environment prevents creating a secure transport. Judgment: folding these three into `invalid_argument` or `operation_not_supported` violates `REQ-API-13` ("never reuse a code for a meaning not in the table"), while three separate constants add codes consumers have no reason to branch on separately.
   - Placing `no_trust_anchors` under `invalid_argument` follows the API proposal. Judgment: the fix is configuration (`ca_cert_path` or trust-anchor parameter), so it can be treated as a configuration error.
   - `internal_error` (-99): synchronous failure of `crypto_random` (OS source)—values drawn before connection start and data-frame masking keys in `send` (including plaintext `ws://`), with `details` = `crypto_random_failed`. (Rev 3; narrowed in Rev 4 to match ADR-048 item 1-1 point 4; originally said "same on any path including hash seeds and ticket keys.") Async path (adapter generating masking key for a control frame) emits `network.websocket` `crypto_random_failed` (Section 8.5). Server ticket-key generation failure skips emitting a ticket and logs + increments a counter (ADR-022 item 5-1, handed off to ADR-048). Hash seeds are drawn once inside `create_*`, so failure is a synchronous creation failure (ADR-027 item 3-1).
     - Judgment: returning the new TLS constant ("secure transport unavailable") would attach a misleading meaning to plaintext `ws://` sends (`REQ-API-13`), and the RNG lives in core rather than TLS.
     - Why `internal_error`: on minimum-supported OSes this call is assumed not to fail (`ASM-59`)—macOS `arc4random_buf` cannot fail, Linux `getrandom` blocks before init and retries `EINTR`. Failure thus indicates a broken platform precondition, akin to an internal invariant violation.
     - Initial Rev 3 report had `crypto_random_failed` on `send` under the new constant.
   - Initial Rev 2 report had "single category + new constant `tls_initialization_failed` (four failures)"; updated after reading ADR-048 Rev 1 (see Revision History).

### 19.6 Items to Reflect in Other Designs (Outcome of This Round-Trip)

To API Compatibility Design:
1. Update ADR-046 item 2 table:
   - Move `tcp_facade` to `kcenon::network_facade` (new target).
   - Facade targets, `network_ws`, and `network_http` link `kcenon::network_tls` only in TLS-enabled builds.
   - TLS feature is a package build option, default ON. `kcenon::network` never depends on OpenSSL in any build.
2. Remove runtime value `handshake_timeout` from `api-compatibility.md` Section 16.1 (Section 19.5 item 3). TLS close-wait expiry is `network.tls` `shutdown_timeout`. Populate TLS rows with the names from Sections 4.6 and 8.5.
3. ADR-044 item 5 table and ADR-043: `abort()` emits one `operation_cancelled` (`network.runtime`) error notification before the close notification on both plaintext and TLS (Section 19.4); new API `on_disconnect` receives the same value.
4. ADR-047 item 1: add `transport_security` as a mandatory parameter to `adopt_stream_socket` (ADR-020 item 9).
5. ADR-048 item 2 and R-07: add one new constant to the request list (ADR-048 chooses the name; failure list in Section 19.5 item 4).
6. `api-compatibility.md` Section 4.3: `secure_session` is S2 (dynamic type of TLS server session, `kcenon::network_tls`); security aliases like `secure_ws_client` are S3.
7. Add to behavioral-change list:
   - `abort()` emits an error notification before close notification (plaintext and TLS).
   - TCP client `timeout` and WebSocket `ping_interval` are actually enforced.
   - Saturation checks include framing and TLS expansion bytes.
   - C-22's code in a keylog environment is the new constant.

To Core Design:
8. Handshake deadline and TLS close-wait expiry error values are supplied by the transform layer (Section 19.5 item 3). Note this exception in `runtime-architecture.md` Section 9.2's "deadline expired" row.

To Security Plan:
9. SC-29's `R = 2^14+256` is `R12` in contexts allowing TLS 1.2 (Section 3.6).
10. Add Section 19.2's "TLS feature OFF" tests to the verification cells of SC-35, SC-37, and SC-73.
11. "Deprecation warning" in Section 3.2 and AR-05 means runtime warning log and counter (Section 19.8). Update AR-05's basis wording from "`secure_messaging_client`'s `verify_cert`" to "compatibility field `verify_certificate` and `insecure_no_verification` migrated by the guide" (T-13).

### 19.7 Items Requiring User Decision

- No new items created. This entire section sits on user decision D10's recommendation, which preserves legacy plaintext and bind defaults and awaits user confirmation (ruling J1). If D10 is decided differently, revisit T-01, T-08, and the `use_ssl` row in Section 19.3 (`api-compatibility.md` Section 14.1 table).
- Section 19.6 items 1 (target layout) and 3 (`abort()` error notification) change API design decisions. Item 3 was accepted and extended to plaintext by the API design (Rev 3). If the API design declines item 1, escalate both positions to the user:
  - Without item 1, only two paths remain: "non-TLS packages only" breaks two compatibility `use_ssl=true` consumers; "`kcenon::network` depends on OpenSSL" eliminates ADR-046's split rationale.

### 19.8 Rulings on T-13, Section 14.2, T-14, and ADR-040 "Pre-Decision" Tier

**T-13 `secure_messaging_client(id, verify_cert)`: omitted from the new module (S3).**
- The sole consumer usage is `pacs_bridge` passing a `bool` (`R4-C74`, value uninvestigated). The class lived under `src/internal/` in the baseline (`R4-C37`), so it is not a public contract.
- Retaining the constructor causes two problems:
  - An object named `secure_` becomes unverified via a single `bool`, conflicting with "security names never degrade to plaintext or unverified" (intent of `REQ-SEC-01`) and "disable verification only via named API" (`REQ-TLS-20`).
  - Reintroduces concrete-class exposure like `messaging_session` (ADR-043 item 4) for TLS clients.
- Migration guide mapping:
  - `verify_cert=true` → default `tls_client_context` with new API TLS client factory (or `tcp_facade` `use_ssl=true`).
  - `verify_cert=false` → `tls_client_context::insecure_no_verification(…)`.
  - `pacs_bridge` is alerted via compile error.
- Section 16 item 3's phrasing ("maps `false` to that factory") meant the migration guide migrates it; clarified with a note so it is not read as retaining the constructor.
- Accepted risk AR-05 still holds: the only two ways to disable verification are the named factory and compatibility field `verify_certificate=false`, both emitting warning logs and counters; only its basis wording is updated (Section 19.6 item 11).

**Section 14.2: Deprecation warnings are runtime logs and counters, not compiler warnings.**
- Accepts ADR-050 item 2. Placing `[[deprecated]]` on the field would warn even on lines explicitly passing the default `true` and break `-Werror` consumers.
- Instead, three mechanisms are used:
  - Doc comment `/// deprecated: tls_client_context::insecure_no_verification`.
  - Warning log and SC-74 counter per creation when `false`.
  - Deprecation notice in public release notes (`REQ-MIG-11`).
- Security plan Section 3.2's "deprecation warning" is interpreted this way (Section 19.6 item 11).

**T-14: Control annotations are a single mechanism.**
- ADR-023 item 3 and ADR-050 item 1 describe the same mechanism: field annotation `control: SC-nn`, enforcement point `CONTROL_POINT`, test tags, and cross-check job.
- Three differences are all unified toward ADR-050:
  - ADR-050 requires an annotation on every field (`none` allowed); ADR-023 checked only annotated fields.
  - ADR-050 uses `FIELD("struct.field")` test tags to mechanically detect unread fields.
  - ADR-050 includes `/// deprecated:` lines.
- TLS policy structs (`tls_client_policy`, `tls_server_policy`) also carry these annotations. Each row in the policy compiler mapping table calls OpenSSL inside `CONTROL_POINT(SC-nn, …)` so ADR-050 cross-check job check #4 finds the mapping row. One format for the cross-check job.
- The mutation job (ADR-023 item 3's "mutation test") stays as is; it is not in ADR-050 and satisfies SC-64 (2).

**ADR-040 "pre-decision" tier and ADR-025: aligned (T-11 updated to match).**
- Facades and classes for protocols deferred to decision points are absent from the first release: `http_facade::create_server`, HTTP compression, and QUIC classes/facades produce compile errors. Consumers using them remain on the legacy module until the decision is made.
- Matches ADR-025 item 3 ("do not leave defined but non-functional entry points").
- Initial Rev 2 report had "keep `create_server` returning `operation_not_supported`"; updated after reading ADR-040 Rev 1.
- Added triggers to ADR-025 decision points:
  - J-1: corpus (`PV-42`) confirms a consumer calling `http_facade::create_server` or compression APIs.
  - J-3: deployment with QUIC enabled is confirmed.
  - Both decisions are prerequisites for legacy repository archival (`REQ-MIG-17`).

### 19.9 TLS Interoperability Criteria Between Legacy and New Modules (Rev 3, Test Plan R-24, `TST-IOP-02` TLS Row)

Legacy versions are suspected only (`R2-C75`, static inference, unverified at runtime): legacy `secure_tcp_client` appears TLS 1.2-only and legacy server appears TLS 1.3-only. Evaluation therefore has two stages:

1. **Record first.** Record the versions and cipher suites actually accepted by each legacy (784f226) TLS endpoint:
   - Legacy server: connect with peers pinned to one version at a time.
   - Legacy client: capture `supported_versions` and cipher suite list from ClientHello.
   - Save in the test log as input to evaluation, not as pass/fail criteria.
2. **Apply the rules below to the recorded data.** New profiles are `standard` (1.2+, 1.3 preferred) for compatibility TCP facade and `messaging` (1.3 only) for new API TCP TLS default (ADR-022 item 3, Section 19.3).
   - If the legacy and new version sets overlap and cipher suites overlap, **they must interoperate.** Three pass conditions: negotiate the highest common version, succeed verification with the test CA, and exchange byte streams intact per `REQ-API-21`.
   - If they do not overlap, **they need not interoperate**, but must fail explicitly: the new side emits `protocol_version_mismatch` (or `handshake_failed` if cipher mismatch) followed by close notification, with zero plaintext fallback. If a consumer uses such a combination, add it to the behavioral-change list.

Expected verdicts if the suspicion holds:

| Legacy Side | New Side | Overlapping Version | Verdict |
|-------------|----------|---------------------|---------|
| Client (1.2 only) | Compatibility facade server (`standard`) | 1.2 | Must interoperate |
| Server (1.3 only) | Compatibility facade client (`standard`) | 1.3 | Must interoperate |
| Server (1.3 only) | New API client (`messaging`) | 1.3 | Must interoperate |
| Client (1.2 only) | New API server (`messaging`) | None | Need not interoperate; explicit failure. Servers needing legacy 1.2 clients use compatibility facade or `standard` profile (guide) |
| Legacy client | Legacy server | None | Out of scope for this test (legacy-to-legacy issue; record only) |

- Judgment: row 1 is the exact reason compatibility facade defaults to `standard` (Section 19.3). If row 1 fails during recording (e.g., cipher mismatch), revisit Section 19.3's profile judgment.
- Whether legacy 1.2 client's cipher suites overlap `standard`'s 1.2 suites (AEAD, ECDHE) is not in the investigation; observed in the recording stage.

### 19.10 Scope of the TLS Client MUST Checklist (Rev 3, Test Plan R-21, `PV-36`)

For `TST-CNF-07` (custom TLS client harness) to verify "0 untested MUSTs in the checklist," the checklist must exist; `PV-36` produces it.

- **In scope:** MUST, MUST NOT, and REQUIRED clauses in RFC sections cited by `REQ-TLS-nn` that depend on "how this library uses OpenSSL." Examples:
  - Certificate verification and expected name: enabling verification, hostname/IP matching.
  - SNI: never sending an IP literal.
  - ALPN: handling no overlapping protocol.
  - Shutdown: close_notify, truncation judgment.
  - Resumption and tickets: 7-day limit.
  - Never sending 0-RTT.
  - Minimum version and renegotiation.
- **Out of scope:** record layer, handshake message format/ordering, cryptographic computations, and other MUSTs implemented inside OpenSSL that this library cannot alter via configuration.
- **Rationale for narrowing (judgment):**
  - This library does not implement the TLS state machine (ADR-020). Out-of-scope MUST violations cannot be introduced or fixed by our code; including them would turn our tests into OpenSSL tests with failures we cannot fix.
  - In-scope MUSTs, conversely, are violated by missing config or wrong call order—precisely the legacy defect class (mismatched verify settings and version policies, `R2-C75`, `R2-C111`).
  - OpenSSL's conformance to out-of-scope MUSTs is addressed by OpenSSL version selection (ADR-021) and public CVE/defect tracking, not this document's test suite.
- **Ruling rule:** every row records an owner. "This library" requires a test ID; "OpenSSL" requires a one-line rationale. If the rationale says "configurable," the owner must be "This library."
- Format matches `PV-32` (HTTP/1.1 and WebSocket MUST checklists).

## Revision History

- **Rev 1 (2026-12-06).** Aligned with Core Design Rev 3 (`runtime-architecture.md` Section 15.1 items 3, 4, 6, 13–15, ADR-003 item 6, ADR-005 item 4, ADR-006 items 1-1, 3, 4, ADR-007 item 8, ADR-011 item 1, ADR-012 item 3). Original wording retained alongside "Rev 1" notes where changed.
  - §3.2: split send path into reserved enqueue and control enqueue (originally "TLS internal output accounted without limit check").
  - §3.3: changed send memory bound to `B + K ≤ C + K_max`; added TLS 1.2 size-validity table (`R7-C108` is TLS 1.3 only).
  - §3.5 (new): transform-layer output classification rules and why deductions never exceed reservations.
  - §3.6 (new): reporting `F`, `t`, `R` and provisional `F` formula; Assumption Candidate D, `PV-34`.
  - §4.2, §4.3: graceful-close operation and "shutdown complete" signal; `closing_remote` signals shutdown complete immediately after enqueuing reply close_notify (originally waited for peer EOF or deadline).
  - §4.5: in-flight handshake cap `H` and "handshake complete" signal. §4.6 (new): TLS error category.
  - §5: updated interface table to Rev 3 Section 15.1 and added rows 13–15.
  - §8.2: send check via reservation `r(m)`, `f(m)` via "serialize first, reserve with length," protocol control output list and sizes. §8.5 (new): protocol error categories.
  - §9: send rows and receive-pause reason set.
  - §12: added TLS 1.2 suite measurements to `PV-22`; added `PV-34`.
  - §14: added resolution note to item 6, Candidates D & E to item 9, and items 13–14.
  - §15: preserved original items 1–10; added §15.1 (resolution status) and §15.2 (new feedback 11–13).
  - §16: updated items 7, 13, 16. §17: added `ASM-100`, Candidates D & E. §18: added three low-confidence decisions.
- **Rev 2 (2026-12-06).** Ruled on API Compatibility Design's `api-compatibility.md` Section 14 (T-01~T-12), closing the round-trip between the two designs.
  - Added §19:
    - §19.1: summary of rulings.
    - §19.2: structural guarantee and tests for non-TLS builds.
    - §19.3: compatibility field mapping table.
    - §19.4: close outcomes and close_notify.
    - §19.5: error values.
    - §19.6: items to reflect in other designs.
    - §19.7: items requiring user decision.
  - §4.6 and §8.5: (initial Rev 2) withdrew per-layer categories in favor of single `kcenon.network` (reverted in Rev 3).
  - §16: added pointer to §19. §18: added five low-confidence decisions.
  - Reflected in ADR-020 item 9, ADR-022 item 9, ADR-023 item 4, ADR-025 item 3.
- **Rev 3 (2026-12-06).** Re-ruled on API Compatibility Design Rev 1 (`api-compatibility.md` Section 14 T-01~T-17, 14.2, ADR-040 & ADR-048 Rev 1, ADR-050).
  - Error category structure follows team-lead's decision: ADR-048 owns the value taxonomy, with per-layer categories. ADR-048 chooses the new constant's name; this design maintains only the failure list.
  - Closes the round-trip with the API Compatibility Design.
  - (Final value fixed, team-lead) Extended `abort()` error notification to both plaintext and TLS: §19.1 T-07, §19.4 table and text, §19.6 items 3 & 7, §19.7, §18.
  - (Check 1) Moved `crypto_random` to `kcenon::network` using OS entropy sources (ADR-027 item 3). Updated §2 diagram, §5 row 10, §10, §12 `PV-31`, §14 item 9 (`ASM-59` text), §18, §19.2 (target table, rationale, test 7).
  - (Check 2) Mapped `crypto_random` failure to `internal_error` on every path; narrowed the new constant's third failure to "OpenSSL's own RNG initialization failure (TLS context creation)" (§4.6 table, §19.5 item 4).
  - (Test Plan R-19) Client adapter generates masking key via `crypto_random` immediately before serialization and passes it to the core. Added ADR-024 item 2-1, ADR-027 item 3-1, and `crypto_random_failed` (control frame) to §8.5 `network.websocket`.
  - (Test Plan R-11) Added 1:1 rule between core error-return tags and reason values in ADR-024 item 4-1 for mechanical `REQ-SEC-07` verification.
  - (Test Plan R-4) Connected ticket timestamps to injected clock when resumption is enabled in ADR-022 item 5-1; added `PV-35`.
  - (Test Plan R-14) Added request-parser applicability and handshake-path table in §10.1; added §14 item 15.
  - (Test Plan R-22) Aligned masking-key auxiliary test with `REQ-PRT-23` values (N = 1000, checks (a)(b)) in §19.2 test 7 and ADR-027 consequence 4 & item 3-1 (originally "no duplicates or sequential pattern in 10,000").
  - (Test Plan R-25) Pointed OS RNG failure injection to core design `sys_api`'s RNG slot (requested) in §19.2 test 7, ADR-027 item 3-1, ADR-024 item 2-1.
  - (Test Plan R-24) Added §19.9: record legacy versions first; interoperate if versions & suites overlap, fail explicitly otherwise.
  - (Test Plan R-21) Added §19.10 and `PV-36`, narrowing TLS client MUST list to "how this library uses OpenSSL."
  - (Traceability gaps, Execution Plan §12 items 1, 2, 8) Added `REQ-TLS-44`, `REQ-PRT-48`~`54`, `REQ-TST-11` to §13. Added ADR-026 item 5 (HTTP/1.1 client response length/limits and request send). Added ADR-026 to §12 `PV-32` targets, `PV-35`/`PV-34` to ADR-022/023 pre-verification sections, and parser alternative comparison to ADR-025.
  - Corrected R-14's erroneous "§8.1" reference to "§10.1."
  - §19.1: added T-13~T-17 and updated T-05, T-11. Added §19.8 (rulings on T-13, §14.2, T-14, ADR-040 "pre-decision").
  - §4.6, §8.5, §19.5: reverted single category (`kcenon.network`) back to per-layer categories (initial Rev 2 had "single category + `tls_initialization_failed`") because ADR-048 Rev 1 adopted per-layer categories + common `error_kind`.
  - §19.5: handshake timeout and TLS close-wait expiry arrive as single `network.tls` values (originally runtime `handshake_timeout`, `close_timeout`). Three sync failures use the new constant (named by ADR-048); `no_trust_anchors` is `invalid_argument`.
  - §19.1 T-11, §19.3: changed `http_facade::create_server` from "keep returning `operation_not_supported`" to "omitted from first release" (ADR-040 "pre-decision" tier).
  - §19.4: updated error names to layer-category names. §19.6: rewrote list.
  - §16 item 3: added note for T-13.
  - Reflected in ADR-022 item 9, ADR-023 item 3, ADR-025 item 3.
- **Rev 4 (2026-12-06).** Reflected 2nd cross-review; disposition log is in `reviews/v2-plan/dispositions/arch-sec.md`.
  - §4.6, §8.5, §19.5 (rulings J4 & J5, V2-B-01/05/19): made sync failure names `details` names rather than category values; removed `crypto_random_failed` from `network.tls`; mapped `network.websocket` `crypto_random_failed` to `error_kind` `internal_error`; moved "value unsupported by transport" from `invalid_policy` to `operation_not_supported`.
  - §10 security defaults table and §19.2 test 7 (ruling J3, V2-B-03, V2-D-07): no RNG injection in production builds; failure injection via test-build-only translation unit.
  - §10 key-logging row (V2-D-03): allowlist and artifact check.
  - §8.2 L1 (V2-C-09): chunk-size overflow rule. §10.2 `ws_frame_codec` (V2-D-11): fragmentation ordering and Close payload rules.
  - §12 `PV-26` (V2-A-02), `PV-31` (V2-B-11). §0 PV range (V2-B-10).
  - §13 (V2-C-03): split range rows and marked decision-point rows as "Deferred"; noted Windows `REQ-TLS-21` status.
  - §4.3 `R2-C116` suspected-defect marking (V2-A-06). §19.7 D10 wording (ruling J1).
  - (Same rev, ADR-048 Rev 4 cross-check) §19.5 `error_kind` table: removed condition note on `internal_error` and added `connect_failed`, `cancelled` rows (no layer-category values map there). §19.5 item 4: narrowed `internal_error` to sync paths; `details` holds sync-only names.
  - (Same rev, Requirements Rev 10) Added `REQ-PRT-55`, `56` (ADR-024 item 4-2), `REQ-PRT-57` (ADR-026), `REQ-SEC-12` (ADR-023 item 2) to §13. Established Windows system store as `REQ-TLS-21` exception. Narrowed §10.1 `ws_frame_codec` "unacceptable status codes, judgment" to 1005/1006/1015 (`R8-C210`).
  - (Same rev) Added ticket-key creation failure return-value check to §12 `PV-35` (ADR-022 item 5-1); `PV-26`'s Windows check became informational.
  - (Same rev, strict traceability count) Split §13 range rows `REQ-TLS-09`~`12`, `32`–`33`, `REQ-PRT-03`~`08`, `23`~`29` into single-requirement rows with item-level decision citations; no decisions changed.
  - (Same rev, ADR-050 Rev 4 item 4) Corrected §19.3 `ping_interval` row from "0 = off": new API 0 is creation error, off is a named value, only legacy field 0 maps to named off with warning and SC-74 counter; pool row cites ADR-050 item 4.
  - (Same rev, `TH-59`) §10 log row: debug-level peer strings use only ADR-012 item 6's text field type (ADR-027 item 2).
  - (Same rev, SC-89) Moved §13 `REQ-PRT-30` to ADR-026 item 6 (Origin allowlist) and added RFC 6454 origin comparison section to §12 `PV-32`.
  - (Same rev, re-check `v2-recheck-abc.md`) Aligned §4.6 Rev 2 note with Rev 4 ruling; pointed §8.2 L1 chunk-line limit to ADR-026 item 5 (no provisional value).
  - (Same rev, Core Rev 5) Pointed RNG test translation unit in §10 table and §19.2 test 7 to core ADR-011 item 1 and `runtime-architecture.md` §8.
