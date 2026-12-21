---
doc_id: "NET-SECU-003"
doc_title: "Requirements: TLS, Protocols, and Security"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "SECU"
---

# Requirements: TLS, Protocols, and Security

> Areas: `TLS`, `PRT`, `SEC`. Assumption range: `ASM-40`–`ASM-59`, second range: `ASM-80`–`ASM-99`. Created: 2026-12-06. Revision history at the end of the document.
> Conventions: `meta/plan-conventions.md`. This document states only "what is required". Design ("how") is owned by `plan/architecture/`, and threat modeling and control operations are owned by `plan/security/`.

## 0. Scope and Basis

### 0.1 Scope

- TLS: Requirements for attaching OpenSSL to non-blocking transports without asio's TLS wrapper, peer verification, protocol versions and cipher suites, OpenSSL version support, key logging, session resumption, 0-RTT, DTLS, and TLS for QUIC.
- PRT: HTTP/1.1, HTTP/2, WebSocket, QUIC, UDP and DTLS, gRPC, and compression. Per scope document D2, protocol requirements carry the condition "if that protocol is implemented". The exception is the HTTP/1.1 client (Section 2.10a): downstream consumers use it (R4-C32, R4-C97) and the architecture includes it in the current phase scope (ADR-025), so it is unconditional. Which protocols to implement and how to implement them are deferred to the decision candidates in Section 4.
- SEC: Secure defaults, resource limits and timeout policies, requirements preventing defined-but-inactive controls, and secret handling.
- Out of scope: The limit-enforcement mechanisms themselves (`runtime.md`), public API shape (`api-migration.md`), build hardening, supply chain, and fuzzing infrastructure (`testability-build.md`). Interface points are listed in Section 5.

### 0.2 Documents Read

`meta/plan-conventions.md`, `plan/charter/scope.md`, `reviews/v1-research/summary.md`, `research/r07-tls-integration.md`, `r08-protocol-attack-surface.md`, `r02-existing-api-tests-security.md` (Sections 2.2, 2.6, 2.9 and cited claims C18, C47, C49, C60), `v1-r07.md`, `v1-r08.md` (Sections 1, 2, 6), `v1-r02.md` (Section 6), `r07-corrections.md`, `r08-corrections.md`, `r02-corrections.md`.

Additional documents read in Revision 1: `plan/architecture/tls-and-protocols.md` (Sections 2–6, 10–14), `adr/ADR-003`, `ADR-007` (item 8), `ADR-022`, `ADR-025`, `plan/charter/scope.md` (D10), `r04-downstream-consumers.md` (C32, C74, C97). For HTTP/1.1 client requirement basis statements, only the subject and conditional clause were verified against local RFC copies (`rfc9110.txt`, `rfc9112.txt`), noted as "subject verified" in the basis field.

### 0.3 Unused Claims and Rationale

| Target | Rationale |
|--------|-----------|
| R7 Section 3 (I-1–I-13, default table, S-1–S-4), R8 Section 3, R2 Section 3 | Implications sections. Read only as guidance and not cited. In particular, R7 I-8 (shutdown return values) remained unresolved on re-verification; shutdown rules are derived directly from factual statements in R7-C32 and C30. |
| R7 Section 4 unverified items (U-xx) | Not used as basis. Items needed for planning are promoted to assumptions in Section 3. |
| First sentence of R8-C213 (example sentence in RFC 7692 §5) | Non-normative. Advertising window size in permessage-deflate is MAY (second part of C213). |
| "Post-handshake" portion of R8-C227 | MAY. MUST applies only when the buffer overflows during the handshake. Requirements reflect this distinction. |
| R8-C110 (CISA amplification factor table) | Reference values for risk scale. Not used as numeric basis for requirements. |
| R8-C174 (CVE category taxonomy) | Author-defined classification. Individual CVE claims are cited instead. |
| R2-C24, C96, C98, C101, C102, C106 | Reviewer inspected only sampled lines. Not needed here, so unused. |

Conditionally used claims (not cross-verified or based on static inference):

- R8 claims not cross-verified: `R8-C243`, `R8-C244`, and claims revised after re-verification: `R8-C213`, `C217`, `C227`, `C240` (V1_summary Section 4, item 3). Mandatory requirements relying solely on these are marked "Verification needed" and grouped under `ASM-58`.
- The "only in libssl built with the build option enabled" claim in R7-C119 is backed by a single source file (S-106) and was not cross-verified. Handled under `ASM-48`.
- "Static inference" defects in R2 (version mismatch conclusion in C75, unbounded accumulation in C88, and C111, C112, C114, C116, C117) were not reproduced at runtime. This document calls them "suspected defects" and uses them only as regression test candidates.

### 0.4 What This Document Does Not Claim

The protocol requirements in Section 2 come from the attack-surface-related MUST statements selected by R8. R8 Section 3.2 lists for each protocol which sections had only selected sentences quoted and which sections were not read; that list is not the full set of MUST statements in each RFC. Therefore, **satisfying these requirements does not establish full standards conformance.** Collecting the remaining MUST statements is tracked by `REQ-PRT-01` and `ASM-52`.

## 1. Gaps

"Existing State" is measured against `network_system` `main` @ `784f226` (R2). Findings from static inference are marked "suspected".

### 1.1 TLS

| ID | Gap | Basis | Existing State |
|----|-----|-------|----------------|
| GAP-TLS-01 | No layer exists to drive TLS without asio | R2-C35, R7-C01, R7-C02, R7-C03, R7-C07 | `asio::ssl` handles BIO pairs, `WANT_*` handling, and truncation detection |
| GAP-TLS-02 | TLS clients lack hostname verification and send SNI only on some paths | R2-C79, R2-C113 | Only the certificate chain is verified. TCP TLS, unified, and DTLS clients do not send SNI |
| GAP-TLS-03 | QUIC client does not verify server certificates | R2-C80 | `verify_server=true` is never read; runs with OpenSSL's default `SSL_VERIFY_NONE` |
| GAP-TLS-04 | TLS policy varies across transports (minimum version, meaning of `verify_peer`, server client-auth) | R2-C75, R2-C78, R2-C111 | Mixes TLS 1.3-only, TLS 1.2-only, and unset minimum version (DTLS). The same `verify_peer` maps to different flags in TCP vs. DTLS (suspected, medium confidence) |
| GAP-TLS-05 | TLS configuration struct fields are unread | R2-C77, R2-C76 | `min_version`, `cipher_list`, and `handshake_timeout_ms` are referenced only in tests |
| GAP-TLS-06 | DTLS lacks cookie exchange and minimum DTLS version enforcement | R2-C37, R2-C94, R2-C75 | Zero cookie-related calls. Only `SSL_OP_NO_SSLv2/3` is set |
| GAP-TLS-07 | No cleanup after TLS handshake timeout | R2-C116 | A late completion after timeout may write to a destroyed stack variable (suspected, high confidence) |
| GAP-TLS-08 | OpenSSL version in use is outside the supported window | R2-C80, R7-C83 | Uses override 3.4.1. Supported versions are 4.1, 4.0, and 3.5 only |

### 1.2 Protocols

| ID | Gap | Basis | Existing State |
|----|-----|-------|----------------|
| GAP-PRT-01 | HTTP/1.1 parser lacks standards-mandated receive validation | R2-C39, R2-C83, R2-C84 | Missing header character validation, duplicate header handling, request-line limit, and chunked request parsing. No header count limit |
| GAP-PRT-02 | HTTP/1.1 limit-exceeded path reads a cleared buffer | R2-C112 | Suspected (static inference, high confidence). The 413 branch is unreachable and 431 is always returned |
| GAP-PRT-03 | WebSocket receive defenses are insufficient | R2-C85 | Size limits, masking, RSV checks, and Origin verification are not enforced. Connections stay open on oversized control frames and UTF-8 errors |
| GAP-PRT-04 | WebSocket frame length calculation can overflow | R2-C114 | Suspected (static inference, high confidence). Does not check the most significant bit of 64-bit lengths |
| GAP-PRT-05 | HTTP/2 server does not enforce advertised limits | R2-C86, R2-C117 | Does not enforce frame size, concurrent streams, or header list size. Accumulates request body without bound (suspected) |
| GAP-PRT-06 | QUIC lacks address validation, amplification limit, and path validation responses | R2-C93 | Ignores Retry, has no 3x amplification limit code, and does not respond to `PATH_CHALLENGE` |
| GAP-PRT-07 | Custom gRPC server is a non-receiving stub and client TLS settings are unread | R2-C40, R2-C42, R2-C113 | Docs claim `production`. Official wrapper listens with `InsecureServerCredentials` |
| GAP-PRT-08 | gzip/deflate decompression has no output size cap | R2-C87 | Currently latent because there is no call path |
| GAP-PRT-09 | HTTP/1.1 client response body-length rules lacking R8 basis claims: HEAD and 1xx/204/304 responses have no body (RFC 9112 §6.3 item 1), ignoring Content-Length and Transfer-Encoding on 2xx CONNECT responses (item 2), reading until connection close when chunked is not the final coding or when no length is declared (items 4, 8), and user agent closing the connection and discarding a response with invalid Content-Length (second part of item 5). Client-side MUSTs will be filled from the exhaustive `PV-32` list | R8 Section 3.2 HTTP/1.1 scope description (RFC 9110 was not scanned per MUST), `tls-and-protocols.md` Section 14 item 1 | Existing client response handling is outside the research scope read for this document. `REQ-PRT-48`–`REQ-PRT-53` cover only the parts backed by R8 |
| GAP-PRT-10 | HTTP/1.1 client response header handling and connection management rules lacking R8 basis claims: response obs-fold handling, whitespace between field name and colon in responses (R8-C176 covers server requests only), request/response matching (whether pipelining is used), and prohibiting connection reuse after a response with `Connection: close`. Client-side MUSTs will be filled from the exhaustive `PV-32` list | Same as above | Same as above |

### 1.3 Security

| ID | Gap | Basis | Existing State |
|----|-----|-------|----------------|
| GAP-SEC-01 | Plaintext is the default, and security-implying names operate in plaintext | R2-C81, R2-C82, R2-C109, R2-C40 | `wss://` and `secure_ws_*` run in plaintext. No `no_tls` warning exists in code. HTTP/2 server has a plaintext h2c start path |
| GAP-SEC-02 | Multiple controls are defined but inactive | R2-C77, R2-C80, R2-C85, R2-C88, R2-C90, R2-C91, R2-C49, R2-C113 | TLS config, QUIC verification, WS size limit, send backpressure, rate limiter, idle cleanup, session count backpressure, gRPC TLS config |
| GAP-SEC-03 | TCP server and HTTP/1.1 server have no connection count limit | R2-C89, R2-C49 | Limiter class exists but is unused |
| GAP-SEC-04 | Plaintext TCP family lacks connect, read, write, and idle timeouts | R2-C91, R2-C47 | `request_timeout_` and `idle_timeout` are unread |
| GAP-SEC-05 | Send queue has no byte limit enforced | R2-C88, R2-C18 | `max_pending_bytes` defaults to 0 (unlimited); public paths do not reach the mechanism (unbounded accumulation suspected) |
| GAP-SEC-06 | Rate limiter is not wired into servers | R2-C90 | Exists only as a standalone library |
| GAP-SEC-07 | Listeners ignore the bind address | R2-C110, R2-C92 | Even when given `127.0.0.1`, listens on all IPv4 interfaces |
| GAP-SEC-08 | Documentation claims security features that do not exist | R2-C79, R2-C81, R2-C84, R2-C85, R2-C93, R2-C42 | Pinning, hostname verification API, header validation, `validate_origin`, Retry, gRPC `production` |
| GAP-SEC-09 | Security policy lacks a threat model and hardening guide | R2-C95 | `SECURITY.md` contains only disclosure procedures. No requirement is placed here; handed off to the security plan (Section 5) |
| GAP-SEC-10 | HTTP/1.1, WebSocket, QUIC packets, and TLS/DTLS handshakes are not fuzz targets | R2-C60 | Only 5 fuzz targets exist. Requirements are split between `REQ-SEC-07` and the testability/build document |

## 2. Requirements

Notation: "Condition" states the role and circumstance under which a requirement applies. "Judgment" states the part not directly derived from a research claim and its rationale. "New work" marks controls absent from the existing implementation.

### 2.1 TLS Engine

**REQ-TLS-01** The TLS layer must not depend on asio or `asio::ssl`.
- Basis: Scope document Section 4 A4 (removal targets are asio and the `asio::ssl` wrapper), R2-C35.
- Level: Mandatory
- Verification: Inspection. Passes if TLS module headers and link dependencies contain no references to asio.
- Related: GAP-TLS-01, DC-01

**REQ-TLS-02** Condition: When using an integration model where the application moves ciphertext (BIO pair, memory BIO), the TLS layer must determine the next action from three signals: the return value of each OpenSSL I/O call, the `SSL_get_error` result, and any increase in pending ciphertext on the output side before vs. after the call.
- Basis: R7-C03 (asio checks for output growth before `WANT_READ`), R7-C11, R7-C14. Judgment: Because C03 shows a branch returning `want_output` even on a successful call when output grows, inspecting only the return value and `SSL_get_error` can leave unsent ciphertext stalled while waiting to read.
- Level: Mandatory
- Verification: Test. Run a handshake over an in-memory transport where each peer responds only after receiving the other's ciphertext. An implementation that waits to read without flushing output fails to complete the handshake within the timeout (provisional 5 s).
- Related: GAP-TLS-01, DC-01

**REQ-TLS-03** Every TLS operation — handshake, read, write, and shutdown — must handle both `SSL_ERROR_WANT_READ` and `SSL_ERROR_WANT_WRITE`.
- Basis: R7-C12 (reads can require writes and writes can require reads), R7-C28, R7-C40, R7-C42 (upon receiving a KeyUpdate with `update_requested`, the endpoint MUST send its own KeyUpdate before its next application data), R7-C43.
- Level: Mandatory
- Verification: Test. (1) On a read-only connection, the peer sends a `update_requested` KeyUpdate and data exchange continues; passes if the response KeyUpdate is sent and subsequent data flows. (2) Run only in configurations with session resumption enabled (resumption is off by default, DC-05, ADR-022 item 5): passes if a write-only client performs a clean shutdown, receives a session ticket, and succeeds in resuming (R7-C40).
- Related: GAP-TLS-01

**REQ-TLS-04** When `SSL_write` returns `WANT_READ` or `WANT_WRITE`, it must be retried with the same data and length, and no other plaintext may be passed to `SSL_write` until that write completes.
- Basis: R7-C20 ("must be repeated with the same arguments"), R7-C21 (`SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER` is required if the buffer address changes), R7-C22. The observation that writes can overlap in the existing implementation (R2-C88, suspected) points to the same defect.
- Level: Mandatory
- Verification: Test. Constrain output buffer capacity to force `WANT_WRITE` and issue multiple concurrent send requests. Passes if received plaintext matches sent order byte-for-byte, including cases where the buffer address changes between retries.
- Related: GAP-TLS-01, DC-07, `runtime.md` (write queue)

**REQ-TLS-05** Determining whether "data is available to read" must account for unprocessed data remaining in the SSL object and input BIO, not only socket-readable events.
- Basis: R7-C24 (OpenSSL processes records as units and buffers remaining data in the SSL layer), R7-C25 (`SSL_pending` can under-report when read-ahead is enabled), R7-C133, R7-C23. Judgment: Waiting solely on socket events stalls already-received records until the next network read.
- Level: Mandatory
- Verification: Test. Send two TLS records in a single transport write and use an application read buffer smaller than one record. Passes if plaintext from both records is delivered without any further socket read.
- Related: GAP-TLS-01

**REQ-TLS-06** When linking against OpenSSL 3.x, clear the calling thread's error queue before each TLS I/O call, and execute the call, `SSL_get_error`, and error-reason extraction on the same thread with no intervening OpenSSL calls.
- Basis: R7-C50 (3.5 rule), R7-C51 (asio does this), R7-C124 (starting in 4.0, `SSL_get_error` does not rely on the error queue, though reading error reasons still uses the per-thread queue).
- Level: Mandatory
- Verification: Test. Leave an entry on the thread's error queue from a prior failure, then perform a normal I/O call on the same thread; passes if normal I/O is not reported as an error. Analysis: Inspect coroutine or work-stealing paths to confirm there is no suspension/resumption point between the call and error interpretation.
- Related: `runtime.md` (thread migration of execution flows)

**REQ-TLS-07** At most one execution flow at a time may access a given `SSL` object and its attached BIOs.
- Basis: R7-C46, R7-C48, R7-C127 (4.1: an SSL object may be used by only one thread at a time), R7-C16 (the two ends of a BIO pair have no internal locking).
- Level: Mandatory
- Verification: Test. Under a TSan build, have multiple threads concurrently request sends and receives on a single connection. Passes with zero data-race reports.
- Related: `runtime.md` (per-connection serialization)

**REQ-TLS-08** An `SSL_CTX` must not be mutated after `SSL` objects have been created from it; certificate or trust-anchor rotation must apply to new connections via a new `SSL_CTX`.
- Basis: R7-C47.
- Level: Mandatory
- Verification: Inspection (rotation API does not invoke mutating functions on an existing `SSL_CTX`). Test: Under a TSan build, concurrently repeat certificate rotation and accepting new connections; passes with zero race reports.
- Related: DC-05

**REQ-TLS-09** Upon `SSL_ERROR_SSL` or `SSL_ERROR_SYSCALL`, the connection must be terminated as failed even if no error reason is present, and neither `SSL_shutdown` nor any further TLS I/O may be called on that connection afterward.
- Basis: R7-C30 ("SSL_shutdown() must not be called"), R7-C36 (since 3.0, unexpected EOF yields `SSL_ERROR_SSL`), R8-C173 (asio CVE-2019-25219: `SSL_ERROR_SYSCALL` with no reason lacked a fallback error code).
- Level: Mandatory
- Verification: Test. When the peer sends a malformed record during the handshake or abruptly drops the transport, verify that the API returns a failure and that instrumentation records zero `SSL_shutdown` calls on that connection.
- Related: GAP-TLS-01

**REQ-TLS-10** Interpret `SSL_shutdown` return value 1 as shutdown complete, 0 as in progress without calling `SSL_get_error`, and only for negative return values call `SSL_get_error` to retry on `WANT_READ`/`WANT_WRITE` or fail otherwise.
- Basis: R7-C32 (c) "returning 0 does not indicate an error. SSL_get_error(3) should not be called", (d) call `SSL_get_error` when `< 0`, (e) `NONE` occurs only when `ret > 0`, (f) official non-blocking guide example handling only `ret < 0`; R7-C30.
- Judgment: C32 itself notes a contradiction with Lifecycle sentence (b) claiming `WANT_*` on 0, and states that the rule above synthesizes the three sentences. Actual return behavior is not settled by documentation alone.
- Level: Mandatory. **Verification needed** (`ASM-40`)
- Verification: Test. Over a non-blocking in-memory transport, run three cases on OpenSSL 3.5, 4.0, and 4.1: (1) peer replies immediately with `close_notify`, (2) peer replies after a delay, (3) outbound `close_notify` send blocks. Passes if all three end in "complete". An implementation that calls `SSL_get_error` on 0 and reports failure fails in (1) or (2).
- Related: ASM-40

**REQ-TLS-11** On a graceful close, send `close_notify` before closing the local write direction (except when an error alert has already been sent).
- Basis: R7-C38 (RFC 9846 §6.1: "Each party MUST send a close_notify alert before closing its write side of the connection, unless it has already sent some error alert."), R7-C34 (if the peer closes first, respond with `SSL_shutdown`). Judgment: Immediate abort, component stop, connection error, and deadline expiry close the transport without `close_notify` (ADR-003 item 6, `tls-and-protocols.md` Section 4.4). Those cases are outside this requirement; ensuring they are not reported as graceful close is covered by `REQ-TLS-44`.
- Level: Mandatory
- Verification: Test. For both locally initiated and peer-initiated graceful close, passes if the peer's OpenSSL observes `SSL_ERROR_ZERO_RETURN`.
- Related: GAP-TLS-01, REQ-TLS-44. Cases ending without `close_notify`: abort, stop, error, deadline expiry. Sending `close_notify` on TLS connections is owned by this requirement; waiting for the peer's `close_notify` is owned by `REQ-TLS-13`. Runtime's `REQ-IO-17` covers plaintext graceful close only (closing the send half after draining outbound data).

**REQ-TLS-12** When transport EOF arrives without a prior `close_notify`, return a "truncation" outcome to the application distinct from graceful close.
- Basis: R7-C38 ("the receiver cannot know that all the data that was sent has been received"), R7-C35 (truncation attack), R7-C36, R7-C07 (asio surfaces this as `stream_truncated`), R7-C130 (with BIO pairs, OpenSSL does not know about transport EOF unless the application informs it). `SSL_OP_IGNORE_UNEXPECTED_EOF` is enabled only when the application protocol detects truncation itself (R7-C37).
- Level: Mandatory
- Verification: Test. Passes if a peer sending TCP FIN without `close_notify` after application data produces "truncation", whereas `close_notify` followed by FIN produces "graceful close".
- Related: ASM-41, DC-01

**REQ-TLS-13** The default shutdown mode should be bidirectional (waiting for the peer's `close_notify`); fast shutdown without waiting should be used only when explicitly selected by the caller.
- Basis: R7-C33 (recommended wait behavior), R7-C35 (fast shutdown only when the peer is known to send no more data; otherwise truncation risk), R7-C40.
- Level: Recommended
- Verification: Test. Verify that shutdown with default settings completes only after receiving the peer's `close_notify`, and that the fast-shutdown option does not wait. The wait deadline is row 17 of the `REQ-SEC-04` table.
- Related: REQ-SEC-04, REQ-TLS-11. Waiting for the peer's `close_notify` on TLS connections is owned by this requirement; runtime's `REQ-IO-17` covers plaintext graceful close only.

**REQ-TLS-14** When a TLS handshake exceeds its time limit, the connection's TLS state and transport must be cleaned up, and any late-arriving handshake completion must not touch freed state.
- Basis: R2-C116 (suspected defect: post-timeout write to a destroyed promise). Judgment: Timeout is a security control (`REQ-SEC-04` row 16); if a control introduces a lifetime defect, it is remotely triggerable.
- Level: Mandatory
- Verification: Test. Under an ASan build, connect to a mock peer that responds slower than the limit. Passes if the error callback fires exactly once with the transform-layer error (`handshake_timeout` in `network.tls`), the connect callback does not fire, the open socket count returns to its pre-test value, and no sanitizer error or completion callback occurs after the late response.
- Related: GAP-TLS-07, `runtime.md` (cancellation and lifetime)

**REQ-TLS-44** A TLS connection that terminates without sending `close_notify` (due to abort, component stop, connection error, or deadline expiry) must not report "graceful close" to the application.
- Basis: R7-C38 (without `close_notify`, the receiver cannot know whether all sent data was received), R7-C35 (risk of fast shutdown and truncation). Judgment: `REQ-TLS-12` covers only the case where the peer closes without `close_notify`. If local termination without `close_notify` were also reported as "graceful", the same outcome value would mean both "`close_notify` exchange completed" and "did not complete", preventing tests for `REQ-TLS-11` and `REQ-TLS-13` from distinguishing pass from fail by outcome value.
- Level: Mandatory
- Verification: Test. Terminate an active sending TLS connection via abort, component stop, peer malformed record (error), and idle deadline expiry (`REQ-SEC-04` row 19). Passes if abort, error, and idle deadline expiry produce an outcome distinct from "graceful close", and component stop emits zero "graceful close" notifications (ADR-003 items 4–7). Close-wait deadline expiry (row 17) occurs after sending `close_notify`, so it is governed by the "shutdown timeout" report (row 17) rather than this requirement. Control case: graceful close exchanging `close_notify` must report "graceful close".
- Related: REQ-TLS-11, REQ-TLS-12, `api-migration.md` (distinction of close outcomes)

### 2.2 Peer Verification

**REQ-TLS-15** TLS clients on all implemented transports must verify the server certificate chain by default and terminate the handshake if verification fails.
- Basis: R7-C55 (OpenSSL client default is `SSL_VERIFY_NONE` and proceeds regardless of result), R7-C56, R7-C114, R2-C80 (QUIC has no verification code).
- Level: Mandatory
- Scope: Current-phase transports are TCP TLS, HTTPS, and WSS. When additional transports (DTLS, QUIC, HTTP/2, gRPC) are added at decision gates, this requirement applies to them as well.
- Verification: Test. For each implemented transport, connect with default settings to servers presenting a self-signed certificate and a certificate signed by an untrusted CA. Passes if all handshakes fail. Add a column for each transport introduced at a decision gate.
- Related: GAP-TLS-03, REQ-SEC-06

**REQ-TLS-16** TLS clients must verify the target hostname or IP address against the server certificate by default, and must refuse to start the connection if the expected identity is empty.
- Basis: R7-C59 (if the expected value is NULL or empty, hostname checking is skipped), R7-C68 (RFC 9325 §7.1: hostname verification is security-critical), R7-C116, R2-C79.
- Level: Mandatory
- Verification: Test. Passes if connecting as `b.example` to a server presenting a trusted-CA certificate for `a.example` fails, connecting by IP when the IP SAN differs fails, and creating a connection with an empty expected value returns an error. Repeat for each implemented transport, adding columns as transports are added at decision gates.
- Related: GAP-TLS-02, REQ-TLS-31

**REQ-TLS-17** TLS clients must send SNI by default when connecting by hostname.
- Basis: R7-C60 (RFC 9325 §3.7: SNI support is MUST; usage is local policy), R7-C59 (OpenSSL recommends setting SNI), R2-C79 (existing code sends SNI only for QUIC and HTTP/2). Judgment: Sending by default is the simplest way to satisfy the support MUST.
- Level: Mandatory
- Verification: Test. Passes if the hostname received in the server's ClientHello callback matches the target hostname. Must not be sent when connecting to an IP literal.
- Related: GAP-TLS-02

**REQ-TLS-18** Verification success must include confirming that the peer actually presented a credential (certificate), and a server configured for mandatory client authentication must reject clients that present no certificate.
- Basis: R7-C57 (`SSL_get_verify_result` returns `X509_V_OK` when no certificate was presented), R7-C134 (4.1: also verify that the expected credential is present), R7-C56 (`SSL_VERIFY_FAIL_IF_NO_PEER_CERT`). Existing defect: `secure_messaging_server` does not require client certificates and the DTLS server always uses `SSL_VERIFY_NONE` (R2-C78). The DTLS server side applies after J-4.
- Level: Mandatory
- Verification: Test. Passes if a client without a certificate fails against a mandatory-mTLS server, and succeeds against an optional-mTLS server while the API reports "no peer certificate". Run on each implemented server transport (current phase: TCP TLS, WSS).
- Related: GAP-TLS-04, REQ-TLS-19. Control is security plan SC-41 (handed off: R2-C78 row and this test row).

**REQ-TLS-19** TLS policy values of the same name (verification enabled/disabled, mandatory vs. optional mTLS, minimum version) must map to the same OpenSSL settings across all transports.
- Basis: R2-C111 (the same `verify_peer=true` means mandatory client cert on TCP but request-only on DTLS; static inference, medium confidence), R2-C78, R2-C75. Judgment: If policy meanings diverge across transports, the default guarantees of `REQ-TLS-15`, `-16`, and `-18` hold on only one transport.
- Level: Mandatory
- Verification: Test. Across the matrix of policy combinations (verify off, server verify, mandatory mTLS, optional mTLS) × all implemented transports (current phase: TCP TLS, HTTPS, WSS), passes if identical peer inputs yield identical accept/reject outcomes. Add columns for transports added at decision gates (DTLS, QUIC, HTTP/2).
- Related: GAP-TLS-04, REQ-SEC-06

**REQ-TLS-20** Disabling certificate verification or hostname verification should not be selectable via default arguments or a `bool` parameter, and should be selectable only through a dedicated API whose name makes the insecurity explicit.
- Basis: R2-C82 (paths disabling verification can be chosen silently via the public API), R2-C78 (`bool verify_cert`), R7-C114 (research attributing failures to confusing TLS API design).
- Level: Recommended
- Verification: Inspection. Audit all paths in public headers that disable verification for naming compliance. API shape is defined in `api-migration.md`.
- Related: GAP-SEC-01, DC-08

**REQ-TLS-21** If loading trust anchors yields zero anchors, report an error.
- Basis: R7-C132 ("A missing default location is still treated as a success."), R7-C62, R7-C63. Judgment: A return value alone cannot reveal an empty store, hindering operator diagnosis. Because verification fails closed anyway, this is operational quality rather than security.
- Level: Recommended
- Applicability: Applies to enumerable stores (CA file, CA directory). Because the Windows system store (`org.openssl.winstore`) states "It is not possible to enumerate all available certificates in the store" (R7-C63), this requirement cannot be evaluated against it. Non-enumerable stores (Windows system store) are recorded as an exception without a substitute check and documented publicly. The architecture (ADR-022 item 4) sets the same scope: that store supports only lookup by name, and checking against a fixed list of root names produces false errors and goes stale (R7-C63).
- Verification: Test. Passes if creating a client in an environment with no default store (`SSL_CERT_FILE` and `SSL_CERT_DIR` pointing to empty paths) returns a distinct error. The Windows system store path is not tested; inspect public documentation to confirm the exception is stated.
- Related: ASM-47. OpenSSL not checking Windows store EKU overrides, name constraints, or expiration overrides (R7-C63) is tracked in Section 5.6 item 10.

**REQ-TLS-22** Clients must provide at least one configurable certificate revocation checking mechanism (CRL checking or OCSP stapling verification).
- Scope: This requirement mandates providing the mechanism; it does not mandate whether it is enabled or disabled by default.
- Basis: R7-C67 (RFC 9325 §7.5: "TLS implementations MUST implement a strategy to distrust revoked certificates." The MUST applies to implementing a strategy), R7-C65, R7-C66.
- Level: Mandatory. New work (existing implementation has no revocation checking; no related claims in R2 Section 2.6)
- Verification: Test. Passes if connecting to a server presenting a revoked certificate fails with CRL checking enabled and succeeds with it disabled.
- Related: DC-06. The default (off) is an architectural decision (ADR-022 item 6). Policy for regulated deployments is defined by the security plan (Section 5.1, Section 5.6 item 8).

### 2.3 Versions, Cipher Suites, and Options

**REQ-TLS-23** Must not negotiate SSL 2.0, SSL 3.0, TLS 1.0, TLS 1.1, or DTLS 1.0.
- Basis: R7-C69 (RFC 9325 MUST NOT), R7-C71 (RFC 8996), R7-C128.
- Level: Mandatory
- Verification: Test. Passes if handshakes with peers offering only TLS 1.1 or lower fail for both server and client. Same for DTLS 1.0.
- Related: GAP-TLS-04, GAP-TLS-06, DC-03, ASM-49

**REQ-TLS-24** Must support TLS 1.3 and negotiate TLS 1.3 when both 1.2 and 1.3 are mutually supported.
- Basis: R7-C69 ("SHOULD support TLS 1.3 ... and, if implemented, MUST prefer to negotiate TLS 1.3").
- Level: Mandatory
- Verification: Test. Passes if connecting to a peer allowing both 1.2 and 1.3 negotiates TLS 1.3.
- Related: DC-03

**REQ-TLS-25** In TLS 1.2 and DTLS 1.2, clients must not offer and servers must not select static RSA key exchange, non-ephemeral FFDH, or ephemeral FFDHE cipher suites.
- Basis: R7-C70 (RFC 10015: all three MUST NOT), R7-C135 (OpenSSL 4.0.0 newly supports TLS 1.2 FFDHE negotiation). Non-ephemeral ECDH is SHOULD NOT (R7-C70), so it is excluded here and governed by the DC-03 suite list.
- Level: Mandatory
- Verification: Test. Passes if the server rejects clients offering only those suites and the client's ClientHello omits them. Repeat on OpenSSL 3.5, 4.0, and 4.1.
- Related: DC-03

**REQ-TLS-26** When TLS 1.2 is permitted, support `renegotiation_info` and `extended_master_secret`, and clients must terminate connections to servers that do not confirm `renegotiation_info`.
- Basis: R7-C73 (RFC 9325 §3.5 MUST), R7-C129 (client MUST; OpenSSL directs clearing `SSL_OP_LEGACY_SERVER_CONNECT`).
- Level: Mandatory
- Verification: Test. Passes if connecting to a TLS 1.2 test server that omits `renegotiation_info` fails. Explicitly clear the option regardless of its default value (ASM-45).
- Related: ASM-45

**REQ-TLS-27** Renegotiation in TLS 1.2 and below should be disabled by default.
- Basis: R7-C44 (`SSL_OP_NO_RENEGOTIATION`), R7-C45 (RFC 9325 §3.6: post-handshake authentication in multiplexed protocols shares renegotiation issues). Judgment: Standards do not forbid renegotiation, but an unverified feature should not be enabled by default.
- Level: Recommended
- Verification: Test. Passes if a peer's renegotiation request on a TLS 1.2 connection is not accepted.
- Related: None

**REQ-TLS-28** TLS-level compression should not be used.
- Basis: R7-C72 (RFC 9325 §3.3 SHOULD NOT; OpenSSL also disables it by default). Under HTTP/2 it is MUST NOT (`REQ-PRT-21`).
- Level: Recommended
- Verification: Inspection. Passes if no code clears `SSL_OP_NO_COMPRESSION`.
- Related: REQ-PRT-21

**REQ-TLS-29** OpenSSL security level should be at least 2.
- Basis: R7-C77, R7-C72 (default 2 since 3.2). Judgment: Set explicitly rather than relying on defaults. Precedence with system configuration is tracked in ASM-49.
- Level: Recommended
- Verification: Test. Passes if connecting to a server presenting a 1024-bit RSA certificate fails.
- Related: ASM-49

### 2.4 OpenSSL Versions

**REQ-TLS-30** The build must accept only OpenSSL versions within their support window and fail at configure time if the version is below the chosen minimum.
- Basis: R7-C83 (supported versions are 4.1, 4.0, and 3.5 LTS only; 3.0 and 1.1.1 are EOL), R7-C85, R2-C80 (existing uses 3.4.1). Minimum version is governed by scope document D3 (recommended 3.5) and DC-02.
- Level: Mandatory
- Verification: Test. Passes if CMake configuration fails when given an OpenSSL version below the minimum.
- Related: GAP-TLS-08, DC-02, ASM-55, `testability-build.md`

**REQ-TLS-31** The TLS layer must build without deprecation warnings and exhibit identical security behavior across all supported OpenSSL versions.
- Basis: R7-C125 (`SSL_set1_host` and `SSL_add1_host` deprecated in 4.0.0 with four replacement functions), R7-C86 (fixed-version methods, engines, and SSLv3 removed in 4.0), R7-C52, R7-C124 (`SSL_get_error` semantics changed in 4.0).
- Level: Mandatory
- Verification: Test. In CI, build with deprecation warnings treated as errors against OpenSSL 3.5, 4.0, and 4.1 respectively, and run the tests for `REQ-TLS-15`–`-18` and `-23`–`-25` on each version; passes if all succeed.
- Related: DC-02, ASM-46

### 2.5 Key Logging

**REQ-TLS-32** Release builds must not contain code that installs a keylog callback.
- Basis: R7-C120 (RFC 9850: "this mechanism MUST NOT be used in a production system"; conditional compilation is preferred), R7-C119.
- Level: Mandatory. New work
- Verification: Inspection. Passes if all install/package-stage artifacts (regardless of build-type name, including empty, custom, or multi-config generators) contain zero symbol references to `SSL_CTX_set_keylog_callback`. Judgment: Identifying "release builds" by a list of build-type names misses unlisted types, so verification targets distribution artifacts. Restricting key logging to an allowlisted build type (`Debug`) is owned by the architecture (ADR-027) and security plan (SC-61).
- Related: `testability-build.md`

**REQ-TLS-33** In release configurations, setting the `SSLKEYLOGFILE` environment variable must not write TLS secrets.
- Basis: R7-C123 (since 3.5.0, libssl built with `enable-sslkeylog` writes secrets via the environment variable without a callback; off by default), R7-C119 (claim that libssl without the option has no such path rests on a single source file).
- Level: Mandatory. **Verification needed** (`ASM-48`)
- Verification: Test. On every supported platform, run a handshake with the distribution-linked libssl while `SSLKEYLOGFILE` points to a writable path; passes if the file is not created or remains empty (verifying the outcome regardless of mechanism). Control demonstrating test sensitivity: run the same test against a libssl built with `enable-sslkeylog` and confirm it passes (library defense active), and in a test configuration with the defense disabled confirm the same libssl creates the file. Testing only against a libssl without the option does not satisfy this requirement.
- Related: ASM-48, ASM-82, `testability-build.md` (verify distribution OpenSSL build options)

### 2.6 Session Resumption and 0-RTT

**REQ-TLS-34** Condition: If the server issues stateless session tickets, rotate ticket encryption keys on a defined schedule, destroy expired keys, and keep ticket lifetime shorter than key lifetime.
- Basis: R7-C76 (RFC 9325 §3.4: keys "MUST be changed regularly, e.g., once every week", old keys "MUST be destroyed", validity "MUST be limited", example is half the key period), R7-C131 (OpenSSL defaults to stateless tickets). Rotation interval: provisional 7 days (RFC example). Behavior of default keys without a callback is unknown (ASM-44).
- Level: Mandatory
- Verification: Test. Configure a short key rotation interval and ticket lifetime (e.g., a few seconds); passes if presenting a ticket created under the old key after expiry triggers a full handshake instead of resumption. Time advancement uses an injected clock if the architecture connects OpenSSL ticket time to the runtime clock, or wall-clock time otherwise (decided by TLS/protocol design). Inspection: default rotation interval is at most 7 days (provisional).
- Related: DC-05, ASM-44

**REQ-TLS-35** Condition: If the client performs session resumption, it must not use a ticket more than 7 days after issuance.
- Basis: R7-C58 (RFC 9846: "Clients MUST NOT use tickets for longer than 7 days after issuance").
- Level: Mandatory
- Verification: Test. Configure a short maximum client ticket age (e.g., a few seconds); passes if connecting after that period performs a full handshake without attempting resumption with the expired ticket. Time advancement uses an injected clock if supported by the design, or wall-clock time otherwise. Inspection: default maximum age is at most 7 days and configuration cannot exceed 7 days.
- Related: DC-05

**REQ-TLS-36** 0-RTT (early data) must be disabled by default, and enabling it must be allowed only when the application protocol explicitly defines replay-safe usage.
- Basis: R7-C74 (RFC 9325 §3.10: "applications MUST avoid this feature unless an explicit specification exists"), R7-C75, R7-C136 (OpenSSL server rejects early data by default), R8-C88.
- Level: Mandatory
- Verification: Test. Passes if connecting with a client sending early data (`openssl s_client -early_data`) results in the server not passing early data to the application, and if the client's default configuration sends no early data.
- Related: DC-05

### 2.7 DTLS (Condition: if DTLS is implemented)

**REQ-TLS-37** DTLS servers must enable cookie exchange by default.
- Basis: R8-C100, R8-C102, R8-C105 (both RFC 6347 and RFC 9147 specify SHOULD, with an exception when there is reason to believe amplification is not a threat), R8-C101 (amplification attack), R2-C94 (absent in existing code).
- Judgment: Although the standard says SHOULD, a library does not know its deployment environment and cannot assume the "amplification is not a threat" exception by default. Disabling it is an explicit configuration choice.
- Level: Mandatory. New work
- Verification: Test. Passes if a cookie-less ClientHello from a spoofed source elicits neither ServerHello nor certificates and response bytes do not exceed request bytes.
- Related: GAP-TLS-06, DC-12

**REQ-TLS-38** Condition: If using the `DTLSv1_listen` path, cookies must be generated and verified by binding the client address with an integrity value derived from a server secret key.
- Basis: R7-C93 (DTLS cookies: "The integrity of the cookie is not verified by OpenSSL. This is an application responsibility."), R7-C92.
- Level: Mandatory
- Verification: Test. Passes if ClientHellos carrying a cookie obtained from a different address, a bit-flipped cookie, or a pre-rotation cookie are all rejected.
- Related: DC-12

**REQ-TLS-39** Must support DTLS 1.2, and if DTLS 1.3 is also enabled, must prefer negotiating DTLS 1.3.
- Basis: R7-C128 (RFC 9325: "MUST support DTLS 1.2", "if implemented, MUST prefer to negotiate DTLS version 1.3"), R7-C98 (OpenSSL supports DTLS 1.3 starting in 4.1.0).
- Level: Mandatory
- Verification: Test. Passes if a DTLS 1.2-only peer connects successfully and a DTLS 1.3 peer negotiates DTLS 1.3.
- Related: DC-12, ASM-51

**REQ-TLS-40** A DTLS server configured to allow DTLS 1.3 must not use `DTLSv1_listen`.
- Basis: R7-C126 (`DTLSv1_listen` silently downgrades max-1.3 objects to 1.2 and fails for 1.3-only; DTLS 1.3 servers must use `SSL_new_listener`).
- Level: Mandatory
- Verification: Inspection and test. Passes if a DTLS 1.3 client connects to a 1.3-enabled server configuration and negotiates DTLS 1.3.
- Related: DC-12, ASM-51

**REQ-TLS-41** For each DTLS connection, schedule a timer for the next timeout reported by OpenSSL and invoke OpenSSL's event-handling function upon expiry.
- Basis: R7-C94 (`SSL_get_event_timeout` and `SSL_handle_events` replace `DTLSv1_get_timeout` and `DTLSv1_handle_timeout`), R7-C95 (starts at 1 s by default and doubles up to 1 min).
- Level: Mandatory
- Verification: Test. Passes if a handshake completes via retransmission over a mock transport that drops each datagram of the first flight once.
- Related: `runtime.md` (TMR)

**REQ-TLS-42** DTLS ciphertext delivery must preserve datagram boundaries.
- Basis: R7-C18 (`BIO_s_dgram_mem` preserves datagram semantics, 3.2+), R8-C241 (RFC 9147: "Each DTLS record MUST fit within a single datagram").
- Level: Mandatory
- Verification: Test. Passes if handshake and data transfer succeed over a mock transport that reorders and drops packets, while a control that coalesces datagram boundaries fails.
- Related: DC-01, DC-12

### 2.8 TLS for QUIC (Condition: if QUIC is implemented in-house)

**REQ-TLS-43** An in-house QUIC stack must use only TLS 1.3 via OpenSSL 3.5+ third-party QUIC TLS APIs and call an `SSL_read` variant whenever a post-handshake CRYPTO frame is received.
- Basis: R7-C90 ("the QUIC stack must arrange to call one of the SSL_read() variants whenever a post-handshake CRYPTO frame is received"; this API sets the minimum version to 1.3), R7-C69 (new transports integrating the TLS handshake MUST use TLS 1.3 only). Peer verification (`REQ-TLS-15`, `-16`) applies as usual.
- Level: Mandatory
- Verification: Test. Passes if a post-handshake `NewSessionTicket` from the server is processed and resumption succeeds. Certificate verification is covered by the QUIC row of `REQ-TLS-15`.
- Related: GAP-TLS-03, DC-11, ASM-56

### 2.9 Protocol Common

**REQ-PRT-01** Once a decision is made to implement a protocol, before implementation begins, an exhaustive inventory of all MUST and MUST NOT statements in the relevant RFCs (including sections not read by R8) must be produced and added as requirements in this document.
- Basis: Judgment. Each list in R8 Section 3.2 states it is "not all MUSTs of that protocol" and lists unread sections (R8 Section 4), e.g., RFC 9000 §15–§20, RFC 9002, RFC 9113 §3/§7/§9, most of RFC 7541, RFC 9147 §6 onward, and most of RFC 9110.
- Level: Mandatory
- Verification: Inspection. Passes if each protocol has a MUST statement inventory (section number, statement, role, mapped requirement ID or "N/A with rationale") whose row count matches the mechanically counted MUSTs in the RFC copy.
- Related: ASM-52, DC-11

**REQ-PRT-02** Every protocol parser must parse length and count fields without integer overflow and reject values exceeding limits before allocating memory.
- Basis: R8-C01 (RFC 9110 §17.5), R8-C14 and R8-C181 (integer overflow prevention for `chunk-size` and `Content-Length`, MUST), R8-C189 (HPACK integers, MUST), R8-C51 (WebSocket length MSB 0, MUST), R8-C127, R8-C128, R8-C129, R2-C114 (suspected defect).
- Level: Mandatory
- Verification: Test. For each protocol, feed the parser directly with length fields set to max value, max minus header length, 2^63, and 2^64-1. Passes if the defined error is returned without allocation (under UBSan). All length fields are covered explicitly in hand-crafted tests: HTTP/1.1 `Content-Length` (request and response), `chunk-size` (hex: `FFFFFFFFFFFFFFFF`, `10000000000000000`, many leading zeros, limit+1; response side in current phase, request side after J-1), and WebSocket 16-bit and 64-bit lengths. Fuzzing is supplementary and does not substitute for this check (`testability-build.md`).
- Related: GAP-PRT-04, REQ-SEC-07

### 2.10 HTTP/1.1 Request Handling (Condition: paths using the request parser)

Applicability (Revision 6): The requirements in this section apply to all paths using the HTTP/1.1 request parser. In the current phase, this is the WebSocket server handshake (`tls-and-protocols.md` Sections 10.1 and 10.2: `ws_handshake` uses the HTTP/1.1 core request parser); if an HTTP/1.1 server is built at decision gate J-1, they apply to that server as well. Whether the design actually shares the same parser is verified by the TLS/protocol design. Applicability by requirement:

| Requirement | Current Phase (WebSocket Server Handshake) | Post-J-1 (HTTP/1.1 Server) |
|-------------|--------------------------------------------|----------------------------|
| REQ-PRT-03 | Applies (400 and close on handshake requests with indeterminate body length) | Applies |
| REQ-PRT-04 | Post-J-1. Handshake requests do not process bodies, so not applicable | Applies |
| REQ-PRT-05 | Applies | Applies |
| REQ-PRT-06 | Applies | Applies |
| REQ-PRT-07 | Header and request-target limits (4xx, 414) only. Body limit (413) is post-J-1 | Applies |
| REQ-PRT-08 | Applies (sending handshake and error responses). Client request sending is in Section 2.10a | Applies |
| REQ-PRT-09 | Post-J-1. Body draining, pipelining, and `Connection: close` are server request-handling rules | Applies |

Rejecting a handshake request that carries a body (non-zero `Content-Length` or presence of `Transfer-Encoding`) with 400 is an architectural decision rather than a requirement (ADR-024, `tls-and-protocols.md` Section 8.1, Section 14 item 15), and its test comes from the architecture. Reason for not elevating to a requirement: research contains no claims about upgrade boundaries or handshake request bodies; R8-C20 and R8-C133 describe smuggling in general and do not state rules for this path (Revision 8). Because of this decision, `REQ-PRT-04` and the 413 portion of `REQ-PRT-07` do not apply on this path.

**REQ-PRT-03** Requests whose body length cannot be determined (both `Transfer-Encoding` and `Content-Length` present, `chunked` not the final transfer coding, invalid `Content-Length`, or HTTP/1.0 message with `Transfer-Encoding`) must receive 400 and have the connection closed.
- Basis: R8-C10 (if both TE and CL are present, reject or process by TE and close after responding, MUST), R8-C11, R8-C12, R8-C178, R8-C13. Judgment: Between the two options (MAY) for simultaneous TE and CL, rejection is chosen. R8-C153–C160 (llhttp-class smuggling CVEs).
- Level: Mandatory
- Verification: Test. Passes if all four inputs and their variants (mixed-case `Transfer-Encoding: Chunked`, trailing space `chunked `, coding lists `gzip, chunked` and `chunked, gzip`, comma-separated `Content-Length: 10, 20`) produce 400 and connection close. Permitted case: identical comma-separated `Content-Length: 10, 10` must be accepted as length 10 (exception in R8-C11); an implementation that rejects the permitted case fails.
- Related: GAP-PRT-01

**REQ-PRT-04** If the peer closes or the receive timeout expires before a `Content-Length`-delimited body is completely received, report the message as incomplete and close the connection.
- Basis: R8-C179 (MUST).
- Level: Mandatory
- Verification: Test. Passes if sending fewer bytes than declared and stalling or closing prevents a complete request from reaching the application and closes the connection.
- Related: REQ-SEC-04

**REQ-PRT-05** Requests with malformed header syntax (whitespace between field name and colon, whitespace-prefixed line between start-line and first header, CR/LF/NUL inside field values, obs-fold, or bare CR) must be rejected with 400.
- Basis: R8-C176 (whitespace between name and colon is 400, MUST), R8-C177, R8-C180, R8-C16, R8-C17 (each requires either rejection or replacement, MUST). Judgment: Rejection is chosen over replacement based on line-delimitation mismatch CVEs R8-C153–C160.
- Level: Mandatory
- Verification: Test. Passes if all five inputs yield 400. Only CRLF line endings are accepted (bare LF is MAY, R8-C17; choosing rejection is DC-14).
- Related: GAP-PRT-01, DC-14

**REQ-PRT-06** HTTP/1.1 requests with a missing, duplicate, or invalid `Host` header must be rejected with 400, and for absolute-form request targets the host from the request target must be used instead of the received `Host` header.
- Basis: R8-C19 (MUST), R8-C239 (§3.2.2 MUST), R2-C84 (existing code keeps only the last value of duplicate headers).
- Level: Mandatory
- Verification: Test. Passes if missing `Host`, two `Host` lines, and invalid `Host` values yield 400, and for absolute-form requests the target host delivered to the application comes from the request target.
- Related: GAP-PRT-01

**REQ-PRT-07** Respond with 4xx for header fields or header sections exceeding processing limits, 414 for request targets exceeding limits, and 413 for bodies exceeding limits; never ignore overflowing headers and continue processing.
- Basis: R8-C02 (4xx MUST; ignoring risks smuggling), R8-C18 (414 MUST; supporting at least 8000 octets for request line is RECOMMENDED), R8-C21. Limit values are in the `REQ-SEC-04` table.
- Level: Mandatory
- Verification: Test. Passes if for each limit, "at limit" is processed and "limit + 1" returns the designated status code and closes the connection (ASan build, `REQ-SEC-07`).
- Related: GAP-PRT-01, GAP-PRT-02, REQ-SEC-04

**REQ-PRT-08** Outbound HTTP field names and values must not contain CR, LF, or NUL.
- Basis: R8-C243 (reading RFC 9110 §2.2 prohibiting generation of non-conforming grammar elements together with §5.5; not cross-verified), R8-C20 (response splitting), R8-C134 (CWE-113). Whether to reject or sanitize is DC-14.
- Level: Mandatory. **Verification needed** (`ASM-58`)
- Verification: Test. Passes if passing a header value containing CR, LF, or NUL causes the send API to return an error and emit no such bytes on the wire.
- Related: DC-14, ASM-58. Applies to both server response sending and client request sending (Section 2.10a) (Revision 1).

**REQ-PRT-09** The server must either consume the entire request body or close the connection after responding, respond to pipelined requests in the order received, and upon receiving the `close` connection option, close the connection after responding to that request without processing subsequent requests.
- Basis: R8-C239 (§9.3, §9.3.2, §9.6 MUST).
- Level: Mandatory
- Verification: Test. Passes if unread body bytes after a handler are never interpreted as the next request, pipelined responses preserve order, and requests after `Connection: close` are not processed.
- Related: GAP-PRT-01

### 2.10a HTTP/1.1 Client (Unconditional; Added in Revision 1)

Downstream consumers use the HTTP/1.1 client (`http_facade` in R4-C32, `http_client` in R4-C97) and the architecture includes it in the current phase scope (ADR-025). The requirements below derive exclusively from R8 factual claims whose subject is a general recipient or client. Where the claim text alone left ambiguous whether the subject was server or recipient, only the subject and conditional clause were verified against local RFC copies and marked "subject verified". Response-side rules without R8 basis are collected in GAP-PRT-09 and GAP-PRT-10 to be filled from the exhaustive `PV-32` list. This section does not imply R8 extracted all response-side MUSTs (Section 0.4, ASM-52).

Requirements from other sections that also apply to the client: length-field integer overflow prevention (`REQ-PRT-02`; R8-C14 and C181 have subject "recipient"), CR/LF/NUL prohibition on outbound fields (`REQ-PRT-08`), output size cap on response decompression (`REQ-PRT-46`; HTTP compression itself is at decision gate J-1, Section 5.6 item 7), and prohibition on logging secrets (`REQ-SEC-09`).

**REQ-PRT-48** The client must not determine the body length of a response containing both `Transfer-Encoding` and `Content-Length` using `Content-Length`.
- Basis: R8-C10 ("the Transfer-Encoding overrides the Content-Length"; such a message may indicate smuggling or "response splitting"). Subject verified: RFC 9112 §6.3 item 3 says "If a message is received with both ...", applying to both requests and responses. Judgment: Both processing via `Transfer-Encoding` and failing the response satisfy this requirement; which one is used is governed by the architecture's strictness rule (ADR-026).
- Level: Mandatory
- Verification: Test. Send a response carrying both `Transfer-Encoding: chunked` and a `Content-Length` differing from the actual length, followed immediately by bytes of a second response. Passes if the application receives either the chunked-decoded body or a response error, never a body truncated to `Content-Length`, and the trailing bytes are never interpreted as a subsequent response.
- Related: GAP-PRT-09, DC-14

**REQ-PRT-49** The client must treat a response without `Transfer-Encoding` that has an invalid `Content-Length` as an unrecoverable error.
- Basis: R8-C11 ("the recipient MUST treat it as an unrecoverable error", except for a comma-separated list of identical valid values). Subject verified: RFC 9112 §6.3 item 5 has subject "the recipient" and condition "received without Transfer-Encoding and with an invalid Content-Length", applying to both requests and responses. The user-agent sentence in the same item (closing the connection and discarding the response) is absent from R8 claims and placed in GAP-PRT-09.
- Level: Mandatory
- Verification: Test. Passes if responses with `Content-Length` of `abc`, `-1`, `10, 20`, or 2^64 report an error without delivering a success response to the application, while `10, 10` is accepted as length 10.
- Related: GAP-PRT-09, REQ-PRT-02

**REQ-PRT-50** If the server closes the connection or the receive timeout expires before a `Content-Length`-delimited response body is completely received, the client must report the response as incomplete and close the connection.
- Basis: R8-C179 ("the recipient MUST consider the message to be incomplete and close the connection"). Subject verified: RFC 9112 §6.3 item 6 has subject "the recipient" and condition "If the sender closes the connection or the recipient times out", applying to both requests and responses.
- Level: Mandatory
- Verification: Test. Passes if, against a server that sends fewer bytes than declared and closes, and against a server that stalls mid-body (exceeding `REQ-SEC-04` row 33), no complete response is delivered, an "incomplete" error is reported, and the connection is closed.
- Related: REQ-SEC-04

**REQ-PRT-51** The client must reject responses with malformed header syntax (whitespace-prefixed line between start-line and first header, CR/LF/NUL in field values, or bare CR).
- Basis: R8-C177 (subject "A recipient", reject or ignore line MUST), R8-C180 (subject "a recipient", reject or replace with SP MUST), R8-C17 (subject "A recipient", treat as invalid or replace with SP MUST). Subject verified: RFC 9112 §2.2, RFC 9110 §5.5. Judgment: Rejection is chosen over replacement for the same reason as `REQ-PRT-05` (line-delimitation mismatch CVEs R8-C153–C160), and R8-C20 identifies response splitting as the same line-based attack class. Bare LF is MAY (R8-C17) and decided in DC-14.
- Level: Mandatory
- Verification: Test. Passes if all three malformed responses report a "format error" without delivering a response to the application.
- Related: GAP-PRT-10, DC-14

**REQ-PRT-52** The client must treat an HTTP/1.0 response containing `Transfer-Encoding` as a message with invalid framing and close the connection after handling it.
- Basis: R8-C178 (subject "A server or client that receives an HTTP/1.0 message containing a Transfer-Encoding header field", MUST). The subject is explicit in the claim, so no RFC check was performed.
- Level: Mandatory
- Verification: Test. Passes if after a response with an `HTTP/1.0` status line and `Transfer-Encoding: chunked`, no subsequent request is sent on the connection and the connection is closed (same when `Content-Length` is also present).
- Related: GAP-PRT-09

**REQ-PRT-53** The client must enforce the `REQ-SEC-04` limits (rows 29–34 and 41) on response status-line length, header section size, header field count, body size, chunk extension length, chunk line length, and response header receive time, failing the response and closing the connection when exceeded.
- Basis: The mandatory basis is not an RFC sentence but the security limit requirement `REQ-SEC-04` (all table limits are finite) and R8-C131 (CWE-770, CWE-400: unbounded resource allocation). Judgment: Because the library cannot trust servers the client connects to, response reception is also subject to `REQ-SEC-04`. Note: R8-C01 (RFC 9110 §17.5, subject "Recipients") lists response reason phrase, field names, numeric values, and chunk lengths as limit targets, but uses "ought to" rather than a normative keyword, so it is not used as the mandatory basis. Closing the connection on overflow is also a judgment (the boundary of any next response is unknown after a partially read response).
- Level: Mandatory. New work
- Verification: Test. Passes if for each row, "at limit" is processed and "limit + 1" produces a response error and connection close while client memory usage stays near the limit (ASan build, `REQ-SEC-07`).
- Related: REQ-SEC-04, REQ-SEC-06, ASM-54

**REQ-PRT-54** The client must not send a `Content-Length` header in a request that contains `Transfer-Encoding`.
- Basis: R8-C239 (RFC 9112 §6.2: "A sender MUST NOT send a Content-Length header field in any message that contains a Transfer-Encoding header field."). Subject is stated as general sender in the claim.
- Level: Mandatory
- Verification: Test. Passes if an application request specifying both headers causes the send API to return an "invalid field" error or omit `Content-Length`, ensuring both headers never appear together on the wire.
- Related: REQ-PRT-08, DC-14

**REQ-PRT-57** The client must not send a request line containing CR, LF, NUL, or SP in the method or request target (Revision 10).
- Basis: R8-C243 (RFC 9110 §2.2: "A sender MUST NOT generate protocol elements that do not match the grammar defined by the corresponding ABNF rules"; request-line elements are also subject to this rule; not cross-verified), R8-C20 (splitting attacks exploiting line-based framing), R8-C134 (CWE-113). Judgment: If an application constructs a path or query from remote input, CR/LF in the request target splits the request; SP is the request-line delimiter and is prohibited for the same reason (request-line ABNF is not in R8 claims). Header fields are covered by `REQ-PRT-08`.
- Level: Mandatory. **Verification needed** (`ASM-58`). New work
- Verification: Test. Passes if building a request with CR, LF, NUL, or SP in the method or request target (for both HTTP/1.1 client and WebSocket client handshake) causes the send API to return an "invalid field" error and emit zero bytes on the wire.
- Related: REQ-PRT-08, DC-14, ASM-58

### 2.11 HTTP/2 (Condition: if HTTP/2 is implemented in-house; if using an external library, see REQ-PRT-22)

**REQ-PRT-10** If a field name or value violates RFC 9113 §8.2.1 forbidden character rules or a message is malformed (connection-specific headers, pseudo-header order/duplication/undefined/missing required, excluding CONNECT), terminate that stream with a `PROTOCOL_ERROR` stream error.
- Basis: R8-C183 (minimum validation MUST; violation is malformed), R8-C221 (malformed is a stream error MUST), R8-C244 (missing required pseudo-header is malformed; not cross-verified).
- Level: Mandatory
- Verification: Test. Passes if each violating request elicits `RST_STREAM(PROTOCOL_ERROR)` and does not invoke the application handler.
- Related: GAP-PRT-05

**REQ-PRT-11** Received field blocks must be decompressed to completion even if they will be discarded, or else the connection must be closed; impose an upper bound on additional bytes processed after exceeding the header limit and close the connection if that bound is exceeded.
- Basis: R8-C184 ("The field block MUST be processed ... unless the connection is closed"), R8-C185 (failing to decompress yields `COMPRESSION_ERROR` connection error), R8-C33 (the standard sets no CONTINUATION count limit), R8-C191 (Go and nghttp2 fixes), R8-C45a–C45j (CONTINUATION flood). The overflow cap value is a design choice (`REQ-SEC-04` row 12).
- Level: Mandatory
- Verification: Test. Passes if continuously sending empty `CONTINUATION` frames without `END_HEADERS` closes the connection within the limit while memory stays bounded, and if a field block slightly over the limit leaves HPACK state consistent so the next stream succeeds.
- Related: GAP-PRT-05, DC-13

**REQ-PRT-12** The HPACK decoder must limit integer and string-literal lengths and treat overlong integer encodings, dynamic table size updates exceeding the protocol limit, and out-of-range indices as decoding errors.
- Basis: R8-C189 (MUST), R8-C190 (must set a limit, prose), R8-C36 (MUST), R8-C35.
- Level: Mandatory
- Verification: Test. Passes if all three inputs terminate with a `COMPRESSION_ERROR` connection error.
- Related: GAP-PRT-05

**REQ-PRT-13** If a frame length exceeds the advertised `SETTINGS_MAX_FRAME_SIZE` or frame-type limit, or is too short for required data, treat it as `FRAME_SIZE_ERROR`; treat `SETTINGS`/`PING` length and stream-identifier violations as connection errors.
- Basis: R8-C188, R8-C215 (size errors on frames carrying field blocks are connection errors), R8-C218, R8-C219, R8-C244 (`SETTINGS` and `PING` stream identifiers; not cross-verified), R2-C86 (existing code does not compare against advertised values).
- Level: Mandatory. Stream-identifier portion **Verification needed** (`ASM-58`)
- Verification: Test. Passes if a `DATA` frame of advertised+1 bytes, a 7-byte `PING`, a `SETTINGS` frame whose length is not a multiple of 6, and a `SETTINGS` frame on stream 1 each produce the specified error.
- Related: GAP-PRT-05

**REQ-PRT-14** Treat another frame or a frame for another stream interleaved within a field block, unexpected stream identifiers, or `RST_STREAM` on an idle stream as `PROTOCOL_ERROR` connection errors, and never send `RST_STREAM` in response to `RST_STREAM`.
- Basis: R8-C216, R8-C217 (new stream IDs must increase and unexpected IDs are connection errors; the "minimally process and discard" MUST applies only to frames received after sending `RST_STREAM` on an open or half-closed(local) stream; revised after re-verification), R8-C219.
- Level: Mandatory. C217 portion **Verification needed** (`ASM-58`)
- Verification: Test. Passes if each violating input elicits `GOAWAY(PROTOCOL_ERROR)` and receiving `RST_STREAM` never sends `RST_STREAM` on the wire.
- Related: GAP-PRT-05

**REQ-PRT-15** Upon receiving `HEADERS` that would exceed the advertised concurrent-stream limit, treat it as a `PROTOCOL_ERROR` or `REFUSED_STREAM` stream error.
- Basis: R8-C187 (MUST), R8-C31, R2-C86 (existing code does not check).
- Level: Mandatory
- Verification: Test. Passes if the (limit + 1)-th stream is rejected and the application handler is not invoked.
- Related: GAP-PRT-05, REQ-PRT-19

**REQ-PRT-16** Terminate the stream or connection if `WINDOW_UPDATE` or `SETTINGS_INITIAL_WINDOW_SIZE` would cause a flow-control window to exceed 2^31-1; treat a zero-increment `WINDOW_UPDATE` as a stream error (for a stream window) or connection error (for the connection window); and account for all flow-controlled frames against the connection window.
- Basis: R8-C186, R8-C32, R8-C220, R8-C222 (`DATA` received after `GOAWAY` still counts against the connection window).
- Level: Mandatory
- Verification: Test. Passes if overflow, zero increment (stream and connection), and `DATA` exceeding the window each yield the specified error.
- Related: GAP-PRT-05

**REQ-PRT-17** The server must send `WINDOW_UPDATE` only for bytes consumed by the application so that buffered receive body data per stream does not exceed its limit.
- Basis: R2-C117 (suspected defect: immediately echoes `WINDOW_UPDATE` of equal size upon receipt and buffers body without bound), R8-C47a (Data Dribble), R8-C80 (purpose of flow control is limiting memory consumption, QUIC context). Judgment: Opening the window regardless of consumption defeats flow control's memory bound.
- Level: Mandatory
- Verification: Test. Passes if sending a large request to a handler that does not read the body causes the server's stream buffer to stop at the limit and the client's send window to reach 0.
- Related: GAP-PRT-05, REQ-SEC-04

**REQ-PRT-18** Track per-connection consumption of response-cost-inducing frames (`SETTINGS`, `PING`, small frames, empty frames, `PRIORITY` changes) and terminate the connection with `ENHANCE_YOUR_CALM` when a configured limit is exceeded.
- Basis: R8-C26 (tracking and limiting SHOULD; `ENHANCE_YOUR_CALM` is MAY), R8-C25, R8-C47a–C47h (eight 2019 HTTP/2 DoS CVEs), R8-C218 and C219 (ACK response to `SETTINGS` and `PING` MUST). Judgment: Standard says SHOULD, but this defends against real-world exploits, so it is Mandatory.
- Level: Mandatory. New work
- Verification: Test. Passes if for each client reproducing the eight 2019 attacks, server CPU and memory remain within defined bounds and the connection closes, while normal client load tests pass with zero false positives.
- Related: REQ-SEC-04

**REQ-PRT-19** Keep streams reset by either client or server in the concurrent-stream accounting until application processing finishes, and limit the count and rate of server-sent `RST_STREAM` frames.
- Basis: R8-C40 (Rapid Reset), R8-C41, R8-C42 (MadeYouReset: server-reset streams are closed at the protocol level while processing continues), R8-C43, R8-C192 (CERT/CC advisory: limit count and rate of server-initiated `RST_STREAM`, non-standard). Judgment: Accounting policy is not in the standard and is the root cause of known attacks.
- Level: Mandatory. New work
- Verification: Test. Passes if under both a client that opens and immediately resets requests and a client that sends malformed frames to induce server resets, the number of concurrently executing application handlers never exceeds the concurrent-stream limit.
- Related: REQ-PRT-15

**REQ-PRT-20** Close the TCP connection after sending `GOAWAY` due to an error, continue minimal processing of `HEADERS`-family frames after `GOAWAY` to keep compression state synchronized, and on the server treat client-sent `PUSH_PROMISE` as a `PROTOCOL_ERROR` connection error.
- Basis: R8-C222, R8-C224.
- Level: Mandatory
- Verification: Test. Passes if connection state and error codes match in each case.
- Related: GAP-PRT-05

**REQ-PRT-21** HTTP/2 over TLS must not compress secrets and attacker-controlled data in the same compression dictionary and must not use TLS compression.
- Basis: R8-C223 (three MUST NOTs for implementations communicating over a secure channel), R8-C146.
- Level: Mandatory
- Verification: Inspection. Passes if response body compression on the HTTP/2 path cannot be enabled without origin-separation configuration and `REQ-TLS-28` is satisfied.
- Related: REQ-TLS-28

**REQ-PRT-22** Condition: If HTTP/2 is implemented via an external library (e.g., nghttp2), use a version at or above the releases containing known DoS fixes and pass the tests for `REQ-PRT-11`, `-15`, `-18`, and `-19` using that library's limit settings.
- Basis: R8-C45b (nghttp2 pre-1.61.0 CONTINUATION), R8-C150 (pre-1.41.0 SETTINGS), R8-C151 (1.10.0–1.31.0 ALTSVC).
- Level: Mandatory
- Verification: Inspection (minimum version pinned). Test: Run and pass the tests of the listed requirements in the external-library configuration.
- Related: DC-11

### 2.12 WebSocket (Condition: if WebSocket is implemented)

**REQ-PRT-23** The server must close the connection upon receiving an unmasked client frame; the client must close the connection upon receiving a masked server frame; the server must not mask frames; and the client must draw a fresh masking key for each frame from a strong entropy source.
- Basis: R8-C50, R8-C204, R8-C206, R8-C58, R2-C85 (existing server does not enforce masking).
- Level: Mandatory
- Verification: Test. Passes if unmasked client frames and masked server frames close the connection. Primary check for the masking key source is inspection: passes if key generation comes exclusively from the design-specified cryptographic RNG (`crypto_random` in ADR-027 item 3-1, OS calls; also present in TLS-disabled builds) (source inspection, including TLS-disabled builds). Properties of the source itself (unpredictability, post-fork behavior, failure reporting) are governed by `ASM-59`, not this check. A supplementary test catches broken implementations such as counters or fixed values (it does not assess randomness quality): collect N = 1000 32-bit client masking keys on one connection; passes if (a) at least N − 1 keys are distinct, and (b) consecutive differences (mod 2^32) are not all equal and at least N/2 distinct difference values appear. Judgment: The probability of two or more collisions among 1000 random 32-bit keys is negligible, whereas counters (constant difference) and fixed values (all equal) deterministically fail (a) or (b).
- Related: GAP-PRT-03, ASM-59

**REQ-PRT-24** Fail the connection when a frame header violates protocol rules (most significant bit of 64-bit length is 1, non-minimal length encoding, unnegotiated RSV bits, unknown opcode, or control frame exceeding 125 bytes or fragmented).
- Basis: R8-C51, R8-C205 (RSV and opcode are Fail, MUST), R8-C52, R8-C53, R8-C207, R8-C211 ("Incoming data MUST always be validated"), R2-C85 (existing code silently drops oversized control frames and keeps the connection open), R2-C114. Judgment: Receiver behavior for length and control-frame violations is not explicitly stated in the cited claims; connection failure is chosen following the validation MUST (C211) and the meaning of Fail (C210).
- Level: Mandatory
- Verification: Test. Passes if each violation closes the connection and delivers no message to the application.
- Related: GAP-PRT-03, GAP-PRT-04

**REQ-PRT-25** Fail the connection if a text message or Close reason is not valid UTF-8.
- Basis: R8-C54 (MUST Fail, 1007), R2-C85 (existing code drops only the message and keeps the connection open).
- Level: Mandatory
- Verification: Test. Passes if invalid UTF-8 (including invalid sequences split across fragment boundaries) closes the connection.
- Related: GAP-PRT-03

**REQ-PRT-26** Enforce limits on frame size and reassembled message size, discarding data and failing the connection before the limit is exceeded.
- Basis: R8-C59 (implementations with limits MUST protect against exceeding them; setting limits is SHOULD), R2-C85 (`max_message_size` is unread), R8-C171.
- Level: Mandatory
- Verification: Test. Passes if a single frame or fragmented message of size limit + 1 keeps memory usage near the limit and closes the connection. Limit values are in `REQ-SEC-04`.
- Related: GAP-PRT-03, REQ-SEC-04, REQ-SEC-06

**REQ-PRT-27** Handle Close frames per RFC 6455 §5.5.1 (reply with Close, send no data frames afterward, never send status codes 1005/1006/1015, and have the server close TCP immediately), and reply with Pong to any Ping received before Close.
- Basis: R8-C208, R8-C210, R8-C209. Ping rate limiting is a non-standard design choice (`REQ-SEC-04`).
- Level: Mandatory
- Verification: Test. Passes if Close exchange scenarios and Ping responses follow the rules.
- Related: REQ-SEC-04

**REQ-PRT-28** The client must verify `Sec-WebSocket-Accept`, `Upgrade`, and `Connection` in the handshake response and fail the connection if the response indicates an unrequested extension or subprotocol; the server must respond with an HTTP error and abort the handshake on malformed requests or unsupported versions.
- Basis: R8-C240 (revised after re-verification, not cross-verified: 426 is an example; MUST applies to aborting, returning an error status, and the version header).
- Level: Mandatory. **Verification needed** (`ASM-58`)
- Verification: Test. Passes if every violating response and request yields failure or an HTTP error response.
- Related: GAP-PRT-03

**REQ-PRT-29** `wss://` and secure WebSocket configurations must connect over TLS or fail.
- Basis: R8-C211 ("WebSocket implementations MUST support TLS"), R2-C81, R2-C109.
- Level: Mandatory. New work
- Verification: Test. Passes if the first bytes of a `wss://` connection are a TLS ClientHello, and configurations where TLS is unavailable return an error.
- Related: GAP-SEC-01, REQ-SEC-01

**REQ-PRT-30** The server should allow configuring an allowed `Origin` list and respond with 403 to any other `Origin` when the list is configured.
- Basis: R8-C56 (servers accepting only specific sites SHOULD verify Origin and SHOULD return 403), R8-C55, R8-C57 (Origin can be spoofed by non-browser clients and is not an authentication mechanism).
- Level: Recommended
- Verification: Test. Passes if an `Origin` outside the configured list receives 403.
- Related: GAP-PRT-03. Default is no list (all Origins allowed). Operational guidance instructing servers exposed to browser clients to configure an allowlist is handed off to security plan Section 3.4 (Cross-Site WebSocket Hijacking).

**REQ-PRT-31** Condition: If `permessage-deflate` is supported, enforce negotiation rejection/failure conditions, compression bit rules, and window-size rules per RFC 7692 §6–§7.
- Basis: R8-C212, R8-C213 (three normative sentences, revised after re-verification), R8-C214, R8-C62, R8-C64.
- Level: Mandatory
- Verification: Test. Passes if undefined parameters, duplicate parameters, and control frames with the compression bit set each trigger the specified rejection or failure.
- Related: REQ-PRT-46, ASM-58

**REQ-PRT-55** Fail the connection upon receiving a message-fragment ordering violation (a continuation frame with no fragmented message in progress, or a new text/binary frame before an ongoing fragmented message completes) (Revision 10).
- Basis: R8-C207 ("Message fragments MUST be delivered to the recipient in the order sent by the sender", "The fragments of one message MUST NOT be interleaved between the fragments of another message unless an extension has been negotiated", "An endpoint MUST be capable of handling control frames in the middle of a fragmented message"), R8-C211 ("Incoming data MUST always be validated"), R8-C210 (meaning of Fail). Judgment: The cited MUSTs are sender ordering rules; receiver behavior (connection failure) is set for the same reason as `REQ-PRT-24`. Because no extension permitting interleaving is negotiated, interleaving is always a violation.
- Level: Mandatory. New work
- Verification: Test. Passes if (1) continuation without a starting frame, (2) a new text frame after a `FIN=0` text frame, and (3) a new text frame after a `FIN=0` binary frame each fail the connection and deliver no message. Control case: a Ping interleaved between fragments must elicit a Pong and deliver the reassembled message intact (control frames may be interleaved).
- Related: GAP-PRT-03, REQ-PRT-24, REQ-PRT-26

**REQ-PRT-56** Fail the connection upon receiving a Close frame with a 1-byte payload or with a forbidden status code (1005, 1006, 1015) (Revision 10).
- Basis: R8-C208 ("If there is a body, the first two bytes of the body MUST be a 2-byte unsigned integer ... representing a status code"), R8-C210 (1005, 1006, 1015 "MUST NOT be set as a status code in a Close control frame by an endpoint"), R8-C211, R8-C54 (UTF-8 validation of Close reason is in `REQ-PRT-25`). Judgment: Cited MUSTs are sender rules; receiver behavior is set to connection failure for the same reason as `REQ-PRT-24`. Other status-code range rules are absent from R8 claims and will be filled from the exhaustive `PV-32` list.
- Level: Mandatory. New work
- Verification: Test. Passes if a 1-byte Close body and Close frames with status codes 1005, 1006, or 1015 each fail the connection. Control case: an empty Close and a 1000 Close must complete normal Close exchange (`REQ-PRT-27`).
- Related: GAP-PRT-03, REQ-PRT-25, REQ-PRT-27

### 2.13 QUIC (Condition: if QUIC is implemented in-house)

**REQ-PRT-32** Send no more than 3 times the bytes received from an unvalidated peer address (including new addresses during connection migration and the closing state).
- Basis: R8-C194, R8-C70, R8-C196, R8-C231, R8-C73, R2-C93 (absent in existing code).
- Level: Mandatory. New work
- Verification: Test. Passes if total UDP payload sent by the server in response to a single spoofed-source Initial does not exceed 3x the bytes received.
- Related: GAP-PRT-06

**REQ-PRT-33** Clients must pad datagrams carrying Initial packets to at least 1200 bytes; servers must discard Initial packets in smaller datagrams, pad datagrams carrying ack-eliciting Initial packets to at least 1200 bytes, and not close the connection solely because a datagram fails the size check.
- Basis: R8-C71, R8-C234.
- Level: Mandatory
- Verification: Test. Passes if a 1199-byte Initial is discarded without closing the connection and outbound datagram sizes follow the rules.
- Related: GAP-PRT-06

**REQ-PRT-34** Address-validation tokens must be unpredictable and integrity-protected; the server must validate tokens, prevent or limit reuse, and generate `NEW_TOKEN` values uniquely per client.
- Basis: R8-C193, R8-C228, R8-C74 (limiting token use and lifetime SHOULD), R8-C72.
- Level: Mandatory
- Verification: Test. Passes if tampered tokens, tokens used from a different address, and replayed tokens fail validation.
- Related: GAP-PRT-06

**REQ-PRT-35** Respond to each `PATH_CHALLENGE` with one `PATH_RESPONSE`, perform path validation when the peer address changes, and fall back to the last validated address or discard state if validation fails.
- Basis: R8-C195, R8-C229, R8-C230, R2-C93 (existing code does not respond), R8-C91 (CVE from unbounded `PATH_RESPONSE` queuing).
- Level: Mandatory
- Verification: Test. Passes if sending 10,000 `PATH_CHALLENGE` frames yields one response each without pending responses exceeding the bound, and in a NAT-rebinding scenario data is sent to the new address only after validation.
- Related: GAP-PRT-06, REQ-PRT-41

**REQ-PRT-36** Send Stateless Reset smaller than the triggering packet (absent loop-prevention state) and without amplifying by 3x or more; compare tokens without leaking their values; and never reuse the same token across multiple connection IDs.
- Basis: R8-C75, R8-C76, R8-C232, R8-C235.
- Level: Mandatory
- Verification: Test and inspection. Test outbound size rules; inspect token comparison to confirm constant-time comparison.
- Related: None

**REQ-PRT-37** Enforce connection ID count limits, Version Negotiation response count (one per datagram), and transport parameter validation (`TRANSPORT_PARAMETER_ERROR` on invalid values, no duplicates, ignore unknown parameters) per RFC 9000.
- Basis: R8-C77, R8-C78, R8-C226, R8-C90 (CVE exhausting memory via `NEW_CONNECTION_ID`).
- Level: Mandatory
- Verification: Test. Passes if `NEW_CONNECTION_ID` exceeding the limit yields `CONNECTION_ID_LIMIT_ERROR` and invalid transport parameters yield `TRANSPORT_PARAMETER_ERROR`.
- Related: REQ-PRT-41

**REQ-PRT-38** Close the connection with `STREAM_LIMIT_ERROR` or `FLOW_CONTROL_ERROR` when a peer exceeds stream or flow-control limits; buffer at least 4096 bytes of out-of-order CRYPTO data, and close with `CRYPTO_BUFFER_EXCEEDED` if the buffer overflows during the handshake and is not expanded.
- Basis: R8-C79, R8-C225, R8-C227 (post-handshake discard or close is MAY; revised after re-verification), R8-C84 (stream commitment, prose).
- Level: Mandatory. CRYPTO portion **Verification needed** (`ASM-58`)
- Verification: Test. Passes if limit + 1 streams, data exceeding flow-control limits, and large CRYPTO gaps during the handshake each yield the specified error.
- Related: REQ-SEC-04

**REQ-PRT-39** Count encrypted packets per key to initiate key update before the confidentiality limit, and immediately close with `AEAD_LIMIT_REACHED` if total authentication-failed packets across the connection exceed the integrity limit.
- Basis: R8-C198 (three MUSTs and one RECOMMENDED; values: AES-GCM confidentiality 2^23, integrity 2^52; ChaCha20-Poly1305 integrity 2^36), R8-C86, R8-C87.
- Level: Mandatory
- Verification: Test. Passes if key update and connection close occur at the expected points in a test build with small injected limits.
- Related: None

**REQ-PRT-40** Do not acknowledge a packet before decryption and frame processing complete, do not send an ACK in response to an ACK-only packet, and terminate the connection with an error upon receiving an ACK for an unsent packet number.
- Basis: R8-C233 (first two, MUST), R8-C95 (quiche CVE: ACK for unsent packet number overflowed congestion window), R8-C82. Judgment: The third rule has no RFC sentence in the cited claims and comes from CVE history (RFC 9000 §19.3 was not read by R8, ASM-52).
- Level: Mandatory
- Verification: Test. Passes if an ACK referencing an unsent packet number closes the connection without growing the congestion window.
- Related: ASM-52

**REQ-PRT-41** Enforce per-connection bounds on reassembly buffers, connection ID tracking, pending path-validation responses, and queued outbound frames, and drop packets or close the connection when packets consuming processing cost without progress exceed a limit.
- Basis: R8-C83 (stream fragmentation mitigation SHOULD), R8-C197 (processing-cost tracking SHOULD), R8-C90, R8-C91, R7-C88 (OpenSSL QUIC fix for "unbounded out-of-order fragment reassembly"). Judgment: Although the standard says SHOULD, the same CVE class has recurred across multiple implementations.
- Level: Mandatory. New work
- Verification: Test. Passes if per-connection memory stays within bounds across gapped `STREAM` frames, `NEW_CONNECTION_ID` floods, `PATH_CHALLENGE` floods, and ACK-delay scenarios stalling the congestion window.
- Related: REQ-SEC-04

### 2.14 UDP and DTLS Records (Condition: if UDP messaging server or DTLS is implemented)

**REQ-PRT-42** A UDP messaging server should not automatically send a response larger than the received datagram to an unauthenticated peer.
- Basis: R8-C106 (services where short unauthenticated requests trigger long responses SHOULD take measures to reduce abuse; source address is not authentication), R8-C108. Judgment: Applies to library-generated responses (error notices, retransmission requests). Application-generated responses are the application's responsibility and must be documented.
- Level: Recommended
- Verification: Test. Passes if bytes sent by the library in response to a spoofed-source datagram do not exceed bytes received.
- Related: REQ-TLS-37

DTLS record-layer MUSTs (replay detection window, AEAD limits, invalid record discard, DTLS 1.3 cookie and `legacy_cookie` handling; R8-C103, C200–C203, C236–C238, C241, C242) are assumed to be delegated to OpenSSL (ASM-50). If implemented in-house, they become subject to the exhaustive inventory in `REQ-PRT-01`.

### 2.15 gRPC (Condition: if gRPC is implemented)

**REQ-PRT-43** Inbound message size limits must apply to the decompressed size, and if the 4-byte length prefix exceeds the limit, terminate the stream before receiving the body.
- Basis: R8-C115 (default inbound 4 MB), R8-C118 (length-prefixed framing), R8-C121 (gRPC docs do not address post-decompression enforcement), R8-C132, R8-C66. Judgment: Checking only compressed size does not stop decompression bombs (same class as CVE-2016-10544).
- Level: Mandatory
- Verification: Test. Passes if a message of 1 KiB compressed and 10x the limit decompressed aborts at the limit during decompression and terminates with a stream error.
- Related: REQ-PRT-46, GAP-PRT-07

**REQ-PRT-44** Condition: If using the official gRPC library, override unbounded defaults (concurrent streams -1, idle connection `INT_MAX`, connection age `INT_MAX`, send size -1) with values from `REQ-SEC-04`, and do not use plaintext credentials (`InsecureServerCredentials`) by default.
- Basis: R8-C116, R8-C115, R2-C40 (existing wrapper listens on `0.0.0.0` with `InsecureServerCredentials`), R8-C44 (gRPC listed among MadeYouReset-affected vendors).
- Level: Mandatory
- Verification: Inspection (channel/server argument configuration code). Test: Passes if a plaintext client cannot connect to a default-configured server.
- Related: GAP-PRT-07, DC-11

**REQ-PRT-45** A gRPC server should enforce a minimum interval and strike limit for data-free pings, closing the connection with `GOAWAY` when exceeded.
- Basis: R8-C119 (server defaults: min interval 300000 ms, strikes 2), R8-C120 (`too_many_pings` GOAWAY is gRPC implementation behavior).
- Level: Recommended
- Verification: Test. Passes if a client pinging faster than the interval receives `GOAWAY` after the strike limit.
- Related: REQ-PRT-18

### 2.16 Compression

**REQ-PRT-46** Every decompression path handling remote input (gzip, deflate, `permessage-deflate`, LZ4, gRPC message compression) must enforce an output size cap during decompression.
- Basis: R8-C132 (CWE-409), R8-C66 (CVE-2016-10544), R8-C182 (zlib project docs: theoretical deflate limit 1032:1, observed > 1000:1), R8-C143 (LZ4 ~250:1), R2-C87 (existing gzip/deflate doubles the buffer without bound). The cap is the protocol's message limit (`REQ-SEC-04` row 15).
- Level: Mandatory
- Verification: Test. Passes if for each compression format, an input expanding to 100x the cap halts allocation near the cap and returns an error.
- Related: GAP-PRT-08, REQ-SEC-04

**REQ-PRT-47** LZ4 decompression must use only safe functions that accept an output capacity and must not call `LZ4_decompress_fast`.
- Basis: R8-C140, R8-C141 ("not protected vs malformed or malicious inputs", deprecated).
- Level: Mandatory
- Verification: Inspection. Passes if neither source nor binaries reference `LZ4_decompress_fast`.
- Related: REQ-PRT-46

### 2.17 Secure Defaults

**REQ-SEC-01** Whenever a name or setting implies a secure transport (`wss://`, `https://`, `secure_*` types, `use_tls=true`), TLS must actually be applied or the connection must fail; it must never proceed in plaintext.
- Basis: R2-C81 (`wss://` connects in plaintext), R2-C109 (`secure_ws_*` is a plaintext class), R2-C113 (gRPC `use_tls` is unread), R2-C82.
- Level: Mandatory. New work
- Verification: Test. Passes if across all security-named and security-configured entry points, the first wire bytes are a TLS record or an error is returned. The entry-point list is extracted from the public API documentation.
- Related: GAP-SEC-01, REQ-PRT-29

**REQ-SEC-02** Plaintext transport should be used only when explicitly selected by name by the caller.
- Basis: R2-C82 (plaintext is default with no warning code), R2-C40 (HTTP/2 server h2c start path). Judgment: No standard dictates this library's default transport. Because this conflicts with source compatibility (scope document D5), it is decided in DC-08.
- Level: Recommended
- Verification: Inspection. Verify default values of public API constructors that do not specify a transport type, and inspect h2c entry points.
- Related: GAP-SEC-01, DC-08, DC-15, ASM-53. If the compatibility layer retains plaintext defaults, this requirement is satisfied only in the new API. Basis is the recommendation in scope document Section 6 D10, pending user confirmation; until confirmed, this constraint is not accepted.

**REQ-SEC-03** Listeners must bind only to the bind address provided by the caller and report the actually bound address and port.
- Basis: R2-C110 (adapter discards the address and passes only the port; `local_endpoint()` echoes the requested value), R2-C92. Default when no bind address is given is DC-09.
- Level: Mandatory
- Verification: Test. Passes if connecting via a non-loopback interface address to a listener started on `127.0.0.1` fails, and connecting to the port reported by a listener started on port 0 succeeds. If a runner has no non-loopback address, use a substitute check: pass if `getsockname` on the listener socket returns `127.0.0.1` and matches the library-reported address, and flag the test result as having used the substitute check. Because the substitute check does not directly prove "unreachable from other interfaces", the original check must run at least once per release in an environment with a non-loopback address. Run across all implemented listeners (current phase: TCP, TLS, UDP, WebSocket, WSS), adding columns as listeners are added at decision gates (HTTP/1.1 server, HTTP/2, QUIC, DTLS).
- Related: GAP-SEC-07, DC-09. If the compatibility layer retains the all-interfaces bind default, the bind-default decision (DC-09) is satisfied only in the new API. Basis is the recommendation in scope document Section 6 D10, pending user confirmation; until confirmed, this constraint is not accepted.

### 2.18 Resource Limits and Timeouts

**REQ-SEC-04** All limits and timeouts in the table below must have finite values, all rows except those marked "design-fixed" must be configurable, and exceeding any limit must trigger the action specified in the table.
- Basis: R8-C131 (CWE-770, CWE-400), R8-C01, R8-C03, R8-C05, R2-C88 (send queue unlimited by default), R2-C89, R2-C91, R2-C47, and per-row bases.
- Level: Mandatory. Mostly new work
- Verification: Inspection: No row's default is "unlimited" or 0 (disabled). Test: For each row, "at limit" is processed and "limit + 1" produces the table's specified action. "Design-fixed" rows are not omitted from the control list (`REQ-SEC-06`) or tests. The enforcement mechanisms are owned by `runtime.md`.
- Related: GAP-SEC-03, GAP-SEC-04, GAP-SEC-05, DC-10, ASM-54. Controls: security plan SC-01–SC-34, SC-79–SC-84 (PR-2). Row mapping: rows 1–28 map to SC-01–SC-28; rows 29–34 map to SC-79–SC-84; rows added in revisions map as row 35 -> SC-34, row 36 -> SC-30, row 37 -> SC-29, row 38 -> SC-31, row 39 -> SC-32, row 40 -> SC-33. Row 41 has no mapped control yet (handed off to security plan). Values for "no provisional value" rows are set by `WBS-0.17` (row 38) and `WBS-0.18` (the rest), and finalization measurements for all provisional values are performed by `WBS-0.19`.

| # | Limit | Target | Default | Numeric Basis | On Exceed |
|---|-------|--------|---------|---------------|-----------|
| 1 | Server-wide concurrent connections | TCP, TLS, WebSocket, HTTP/1.1, HTTP/2 servers | 1000 (provisional) | Existing WebSocket server and session manager default (R2-C89) | Close new connection immediately upon accept |
| 2 | Concurrent connections per remote address. Aggregation unit: IPv4 per address, IPv6 configurable prefix length (ASM-85) | Same servers | No provisional value: determined by measuring how many concurrent connections a single remote address (including clients behind NAT) opens in normal consumer server operation. Assigned to `WBS-0.18`. Constraint (judgment): default must be strictly less than row 1; if equal, this limit never changes any decision in default config. Default IPv6 prefix length also has no provisional value (same task) | No basis. Mitigation example in RFC 9000 §21.6 (R8-C05, QUIC context) and RFC 9112 §9.4 prose (R8-C03) | Close new connection immediately upon accept |
| 3 | HTTP request-line length | HTTP/1.1 server | 8192 bytes | Supporting at least 8000 octets RECOMMENDED (R8-C18) | 414 or 400 and close |
| 4 | Header section size (HTTP/2: post-decode field list) | HTTP/1.1, HTTP/2, WebSocket handshake | 64 KiB (provisional) | Existing HTTP/1.1 server value (R2-C83). gRPC suggests 8 KiB request headers (R8-C118) | HTTP/1.1: 4xx and close (R8-C02). HTTP/2: REQ-PRT-11 |
| 5 | Header field count | HTTP/1.1, HTTP/2 | 100 (provisional) | Existing unused constant (R2-C84) | 4xx and close / stream error |
| 6 | Request body size | HTTP/1.1, HTTP/2 stream buffer | 10 MiB (provisional) | Existing HTTP/1.1 server value (R2-C83) | 413 and close / stop opening window (REQ-PRT-17) |
| 7 | WebSocket message (post-reassembly) | WebSocket | 10 MiB (provisional) | Existing declared-only value (R2-C85) | Fail connection |
| 8 | WebSocket single frame | WebSocket | Same as row 7 (provisional) | No basis | Fail connection |
| 9 | HTTP/2 advertised concurrent streams | HTTP/2 server | 100 | "no smaller than 100" recommended (R8-C30) | `REFUSED_STREAM` (REQ-PRT-15) |
| 10 | HTTP/2 `SETTINGS_MAX_FRAME_SIZE` | HTTP/2 | 16384 | Initial value (R8-C215) | `FRAME_SIZE_ERROR` |
| 11 | HTTP/2 response-cost frame rate | HTTP/2 | Provisional | No standard figure (R8-C26). Prior implementations: CONTINUATION/min setting (R8-C45g), workaround blocking >32 SETTINGS entries (R8-C150) | `ENHANCE_YOUR_CALM` |
| 12 | Additional field-block bytes decoded after exceeding header limit | HTTP/2 | Same as row 4 (provisional) | Go fix approach (R8-C191) | Close connection |
| 13 | gRPC inbound message (post-decompression) | gRPC | 4 MiB | gRPC default (R8-C115) | Stream error |
| 14 | gRPC metadata | gRPC | Soft 8 KiB, hard 16 KiB | gRPC default (R8-C117) | Stream error |
| 15 | Decompression output | All decompression paths | Protocol's message limit (rows 6, 7, 13, 32) | Judgment (REQ-PRT-46) | Abort decompression, error |
| 16 | TLS handshake time | TLS, DTLS, QUIC | 10 s (provisional) | Existing client wait and config default (R2-C91, R2-C77) | Close connection, report `handshake_timeout` in `network.tls` once (REQ-TLS-14) |
| 17 | Graceful close wait (TLS: peer `close_notify`, plaintext: peer EOF) | All connections. Same mechanism and single value as runtime's close-wait deadline (ADR-003 item 6, ADR-007 item 8) | No provisional value: determined by measuring the response-time distribution for normal peers to send `close_notify` (or EOF for plaintext) in interoperability tests (paragraph below table). Assigned to `WBS-0.18` | No basis. Finalization moved to runtime close-wait deadline (paragraph below table, Section 5.3) | Close transport. If TLS, report "shutdown timeout" (`shutdown_timeout` in `network.tls`; runtime only runs the timer) |
| 18 | HTTP request header receive time | HTTP/1.1, WebSocket handshake | 30 s (provisional) | Existing stored-only value (R2-C91). Slowloris (R8-C04) | Close connection |
| 19 | Idle connection | All connection-oriented servers | 5 min (provisional) | Existing unread value (R2-C91) | Close connection |
| 20 | Connection attempt time | All clients | No provisional value: determined by measuring normal connection establishment time (including name resolution) to consumer targets. Assigned to `WBS-0.18` | Existing is 0 (none) (R2-C47) | Return error |
| 21 | Per-connection send cap `C`: applies only to user data and its reservation (framing, TLS record expansion). Total per-connection send memory cap is `C` plus row 37 `K_max` (ADR-006 item 1-1) | All connections | High-water mark 1 MiB (R2-C88). Cap has no provisional value: determined by measuring the maximum burst/message size a consumer sends on one connection. Cap must be >= high-water mark (judgment). Assigned to `WBS-0.18` | Existing high-water mark (R2-C88). Error on cap overflow is existing interface contract (R2-C115) | Send API returns an error (enqueues nothing) |
| 22 | QUIC out-of-order CRYPTO buffer | QUIC | 4096 bytes (provisional) | Lower bound is MUST (R8-C227). Provisional uses lower bound directly (judgment: no basis for larger). Finalized at J-3 by measuring out-of-order CRYPTO in normal handshakes | REQ-PRT-38 |
| 23 | QUIC `active_connection_id_limit` | QUIC | 2 (provisional) | Lower bound is MUST (R8-C77). Provisional uses lower bound directly (judgment: no basis for larger). Finalized at J-3 by measuring migration usage | `CONNECTION_ID_LIMIT_ERROR` |
| 24 | QUIC server connection count | QUIC server | 10000 (provisional) | Existing enforced value (R2-C89) | Reject new connection |
| 25 | DTLS pending connections and wait time | DTLS 1.3 listener | 256, 30000 ms | OpenSSL listener default (R7-C98) | Reject new handshake |
| 26 | gRPC data-free ping min interval, strikes | gRPC server | 300000 ms, 2 | gRPC default (R8-C119) | `GOAWAY` |
| 27 | WebSocket inbound Ping rate | WebSocket | No provisional value: determined by measuring Ping intervals sent by normal consumer WebSocket peers. Assigned to `WBS-0.18` | Not in standard (R8-C209) | Fail connection |
| 28 | HTTP/1.1 chunk extension total length | HTTP/1.1 server | No provisional value: if server is built at J-1, determined by measuring chunk extension lengths sent by consumer clients. Assigned to `WBS-0.18` (unused prior to J-1) | "ought to" prose (R8-C15) | 4xx and close |
| 29 | HTTP response status-line length | HTTP/1.1 client | 8192 bytes (provisional) | No basis. Uses same value as row 3 (R8-C18's 8000 octets is recommended for request-line) | Response error, close connection (REQ-PRT-53) |
| 30 | Response header section size | HTTP/1.1 client, WebSocket client handshake | Same as row 4 (provisional) | No basis. R8-C01 recommends a limit without a figure | Response error, close connection |
| 31 | Response header field count | HTTP/1.1 client | Same as row 5 (provisional) | No basis | Response error, close connection |
| 32 | Response body size (buffered before delivery to app, post-decompression) | HTTP/1.1 client | No provisional value: determined by measuring maximum consumer response size (e.g., cloud downloads, R4-C97) (ASM-54). Assigned to `WBS-0.18` | No basis | Response error, close connection |
| 33 | Response header receive time (from end of request send to end of response headers) and body receive stall | HTTP/1.1 client | 30 s (provisional) | No basis. Uses same value as row 18 | Response error ("incomplete" for body, REQ-PRT-50), close connection |
| 34 | Response chunk extension total length | HTTP/1.1 client | No provisional value: extensions are part of the chunk line, so finalized together with row 41 measurement. Defaults to row 41 value if not set separately. Assigned to `WBS-0.18` (does not point to row 28, which is a post-J-1 server row) | R8-C01 (lists "chunk lengths" as limit target, "ought to") | Response error, close connection |
| 35 | TLS input staging (sum of BIO input, input holding buffer, and plaintext read buffer) | Per TLS connection | Design-fixed. No configurable value | BIO pair 17K (R7-C16), max record plaintext 2^14 (R7-C108), input holding is one runtime receive buffer (provisional 17 KiB, `runtime.md`). Sum in `tls-and-protocols.md` Section 3.3 | Stop receiving further data and pause runtime receive on that connection; resume when upper layer consumes |
| 36 | Concurrent connections in handshake `H` | Listeners with a transform layer (TLS, WSS; post-gate HTTPS server, DTLS) | `⌈N/4⌉`, where `N` is row 1 (provisional). Even when row 1 is `unlimited` (named unlimited), `H` must be finite; omitting `H` in that case is a creation error (judgment: prevents unbounded handshakes without inventing a number) | No basis (ADR-006 item 4). Finalization method in paragraph below table | Close immediately upon accept (abort), increment counter |
| 37 | Per-connection control output `K_max` (TLS internal output: handshake flights, alerts, `close_notify`, KeyUpdate responses, session tickets; protocol auto-responses: WebSocket Pong/Close replies, HTTP error responses) | All connections with a transform or protocol layer | `F + R × (t + 2) + 64 KiB`. Margin 64 KiB is provisional | Formula from ADR-006 item 1-1. `R` = 2^14 + 256 (max record, R7-C108, TLS 1.3 only; TLS 1.2 uses `R12`, `runtime.md` ASM-100), `t` = server session tickets (default 0; 2 when enabled, R7-C41), `F` = max handshake flight bytes (reported by TLS context). Verified in `PV-13` | Disconnect and report "control output limit exceeded" |
| 38 | Write-stall deadline (elapsed time with non-empty send queue and zero bytes written; also runs during close) | All connections. Mechanism in runtime (`REQ-TMR-06`, ADR-007 item 8) | No provisional value: determined by measuring the longest stall of a normal slow peer in interoperability tests and consumer environments (paragraph below table). Assigned to `WBS-0.17`. Implementation (`WBS-1.7`) must not start until that task delivers a value | No basis | Close connection and report "write stall" error |
| 39 | Name-resolution pending queue limit | All clients connecting by hostname (per runtime instance) | 1024 (provisional) | No basis (ADR-006 item 6). Same single value as `runtime.md` `REQ-BUF-09` pending list cap | Immediately complete excess resolution requests with "resource exhausted" without queuing |
| 40 | Accept pause/retry backoff on `EMFILE`/`ENFILE` (and `ENOBUFS`, `ENOMEM`) | All listeners | 100 ms (provisional) | No basis (ADR-006 item 5). Mechanism and behavior requirement in `runtime.md` `REQ-IO-09` | Pause accept on that listener and retry after the interval; increment accept-failure counter |
| 41 | Response chunk-line length (single line including `chunk-size` digits, chunk extension, and CRLF; leading zeros counted) | HTTP/1.1 client | No provisional value: determined by measuring chunk-line lengths in consumer server responses. Assigned to `WBS-0.18` | No basis. R8-C01 lists chunk lengths as a limit target without a figure ("ought to"). Limit placement in ADR-026 item 5, TLS design Section 8.2 L1 | Response error (`limit_exceeded`), close connection (REQ-PRT-53) |

Method for finalizing provisional values: Measure actual downstream consumer message sizes, concurrent connection counts, and latencies (ASM-54), and measure limit-hit frequency and memory ceilings in load tests. Finalization tasks receive WBS IDs in Phase 07.

Because row 17 refers to the single runtime close-wait deadline, its value is finalized together with that deadline. Method: Measure the distribution of response times for normal peers to send `close_notify` (or EOF for plaintext) in interoperability tests and add headroom to the upper percentile. This task moves into the WBS alongside the runtime deadline item (Section 5.3).

Row 35 is a "design-fixed" limit with no configurable value. Even if a peer sends continuously while the upper layer does not read, per-connection TLS input memory must never exceed the specified sum. Test: While the application does not consume reads, have the peer send at least 1 MiB; passes if TLS input-side allocation stays at or below the sum and runtime receive pauses. If the runtime receive buffer size changes, the sum changes accordingly (`PV-22`).

Finalization method for row 36 (`H`): Measure the distribution of concurrent handshakes under normal load (consumer measurements, ASM-54) in load tests and set `H` above the observed maximum. Verdict: Passes if zero connections are closed due to `H` under normal load, and while an attacker fills all `H` handshake slots, established connections can still use at least `N − H` slots. Each slot is vacated within the handshake deadline (row 16).

Finalization method for row 37 (`K_max`): In `PV-13`, measure maximum `K` under a pattern where the peer repeatedly sends KeyUpdate requests or Pings without reading, and verify normal interoperability in `PV-22` never reaches `K_max`. Verdict: If a normal peer hits `K_max`, adjust the margin; under the attack pattern, the connection must disconnect and `K` must not exceed `K_max`. Combined per-connection send memory `C + K_max` (rows 21 and 37) is verified in tests by measuring peak outbound bytes held across the send queue and transform layer.

Finalization method for row 38 (write-stall deadline): Measure the longest normal pause where a healthy peer stops reading (slow receiver, transient stall) in interoperability tests and consumer environments, and add headroom. Before implementation starts, a provisional figure must be chosen so the default is never 0 (disabled) (WBS in Phase 07). Test: With a mock clock, stall outbound progress on a connection whose peer does not read; passes if the connection stays open at the deadline, and at deadline + 1 tick closes and reports "write stall" once. The same must hold during graceful close (row 17 wait).

Finalization method for row 39 (resolution queue): Set by measuring consumers' concurrent connection-initiation counts (same value as `REQ-BUF-09`). Test: With a mock resolver whose workers are blocked, enqueue 1024 resolution requests then submit a 1025th; passes if the first 1024 wait, the 1025th completes immediately with "resource exhausted", and unexecuted pool tasks do not exceed the resolver worker count.

Finalization method for row 40 (accept retry interval): Set by measuring loop-thread CPU usage and accept-resumption delay after fd release in the `REQ-IO-09` test. Test: In a process with lowered `RLIMIT_NOFILE` (or `EMFILE` injection in the simulation backend), while attempting connections beyond the limit, passes if accept retry intervals are at least the configured value and accept resumes within the interval plus allowed tolerance once fds are freed.

**REQ-SEC-05** When one connection hits a limit or fails, processing of other connections on the same server must continue.
- Basis: Judgment. Attacks in R8-C05 and R8-C47a–C47h exhaust server-wide resources via a single connection; the purpose of limits is to contain impact to that connection.
- Level: Mandatory
- Verification: Primary verdict is a deterministic test on the simulation backend. Run twice with identical inputs and mock clock: (1) one normal connection alone, (2) one normal connection plus one attacking connection triggering a `REQ-SEC-04` limit. Passes if bytes processed (or requests completed) by the normal connection within a fixed loop iteration count in (2) is at least a specified ratio (provisional 1/2) of (1). Repeat for each limit. Supplementary verdict is a real-socket measurement: within the same run, alternate without-attack and with-attack 5 times each (provisional), passing if the median latency ratio of the normal connection is within a specified multiple (provisional 2x). Because the supplementary verdict is subject to runner noise (`ASM-72`), it does not independently determine failure.
- Related: REQ-SEC-04, `runtime.md`

**REQ-SEC-12** Limits and deadlines in the `REQ-SEC-04` table must not be disabled via numeric values (0 or negative); disabling or setting them unlimited must be selectable only via named values (Revision 10).
- Basis: R2-C47 (existing connect timeout default 0 means "none"), R2-C88 (`max_pending_bytes` default 0 means unlimited), R8-C131 (CWE-770, CWE-400). Judgment: If 0 means "off", a misconfiguration or legacy config file silently removes limits and disables defenses against slowloris and resource exhaustion — the same class as existing defects. Size limits already forbid 0 as "off" (ADR-023 item 2); this requirement extends the same rule to deadlines. Architecture treating deadline 0 as "off" (ADR-023) must align with this requirement.
- Level: Mandatory. New work
- Verification: Test. Passes if setting 0 or a negative value on any row produces a creation error, and selecting the named disabled/unlimited value emits one warning log and increments a counter. Legacy field conversion of 0 in the compatibility layer is defined by `api-migration.md`, but accepting 0 as disabled must emit the same warning and counter.
- Related: REQ-SEC-04, REQ-SEC-06, GAP-SEC-04, `api-migration.md`

### 2.19 Preventing Inactive Controls

**REQ-SEC-06** Each entry in the security control list (including security-related configuration fields) must have at least one test that fails in a build where that control is disabled or its enforcement code is removed.
- Basis: R2-C77, R2-C80, R2-C85, R2-C88, R2-C90, R2-C91, R2-C49, R2-C113 (all defined but either lack a call path or are never read). Judgment: "Defined" and "enforced" are different facts, and existing tests missed this gap (R2-C77: config fields used only by tests).
- Level: Mandatory. New work
- Verification: Inspection: Every row of the control list has a test ID. Demonstration: For each control, the corresponding test fails in a mutated build with the enforcement point neutralized (mutation testing). Each row of the control list must specify its "disable method" (one of: decision-point mutation, known-bad implementation switch, or artifact-alteration demonstration); any row without a disable method counts as failing this requirement. Structural controls that are not branch predicates are disabled via a known-bad implementation switch. The control list aligns with `SC-nn` in the security plan.
- Related: GAP-SEC-02, `plan/security/`, `plan/test/`. Every row of the `REQ-SEC-04` table is in scope for the control list, including design-fixed (row 35), in-handshake cap `H` (row 36), control output `K_max` (row 37), write-stall deadline (row 38), resolution queue (row 39), and accept retry interval (row 40) (security plan SC-29–SC-34). Each must fail its paragraph-below-table test in a mutated build with the cap check removed.

**REQ-SEC-07** Every limit-exceeded path and format-error path must have a test exercising that path via remote input under ASan and UBSan builds.
- Basis: R2-C112 (use-after-clear on limit-exceeded path, suspected), R2-C114 (length overflow, suspected), R2-C116, R2-C60 (HTTP/1.1, WebSocket, QUIC packets, and TLS/DTLS handshakes are not fuzz targets).
- Level: Mandatory
- Verification: Inspection: Every parser error-return point is covered by a test (confirmed via coverage report). Test: Zero sanitizer reports.
- Related: GAP-PRT-02, GAP-PRT-04, GAP-SEC-10, `testability-build.md`

**REQ-SEC-08** Every feature described as a security feature in documentation should appear in the control list and have a test ID.
- Basis: R2-C79 (documented hostname verification API and pinning do not exist in code), R2-C81, R2-C84, R2-C85, R2-C93, R2-C42. Judgment: Users rely on documented controls, so doc-to-code divergence is a security gap.
- Level: Recommended
- Verification: Inspection. Before release, cross-check the list of security-related statements in documentation against the control list; passes with zero missing rows.
- Related: GAP-SEC-08

### 2.20 Secrets

**REQ-SEC-09** The library must not log private keys, key passphrases, session ticket keys, TLS secrets, or authentication tokens (`Authorization` header, `Cookie`, gRPC auth metadata) at any log level.
- Basis: R7-C120 (access to a file containing key material compromises confidentiality of all affected connections), R8-C222 (logged GOAWAY debug data MUST have unauthorized-access protection). Tokens are a judgment: debug paths that log full headers leak tokens alongside them.
- Level: Mandatory. New work
- Verification: Test. Inject known canary strings across every implemented path (current phase: key passphrase, ticket key, `Authorization` and `Cookie` in HTTP/1.1 and WebSocket handshakes; post-gate: gRPC metadata, etc.) and run the entire test suite with all log levels enabled. Passes if zero canaries appear in log output. Add paths as they are introduced at decision gates.
- Related: REQ-TLS-32, REQ-TLS-33, `testability-build.md` (OBS)

**REQ-SEC-10** Secrets copied and held by the library (key passphrases, ticket keys) should be overwritten before deallocation in a way the compiler cannot optimize away, and the plaintext cleansing option (`SSL_OP_CLEANSE_PLAINTEXT`) should be configurable.
- Basis: R7-C117 (`OPENSSL_cleanse` is not eliminated by dead-store elimination), R7-C118 (OpenSSL cleanses only internal buffers; application buffers are the app's responsibility), R7-C110, R7-C76 (do not keep ticket keys in files long-term).
- Level: Recommended
- Verification: Inspection. Passes if destructors of secret-holding types call `OPENSSL_cleanse` or an equivalent function.
- Related: REQ-TLS-34

**REQ-SEC-11** Hash tables whose keys are attacker-chosen (QUIC connection ID table, header name table) should use a hash function with a per-process secret seed.
- Basis: R8-C93 (LSQUIC: colliding SCIDs causing server CPU exhaustion, hash-collision DoS case). Judgment: The mitigation (per-process secret seed) does not follow strictly from the incident alone; because precomputing colliding keys requires knowing the hash function and seed, keeping the seed secret is the simplest defense, and applying it to other attacker-keyed tables is likewise a judgment.
- Level: Recommended
- Verification: Test. Passes if inserting 10,000 keys crafted to collide under a fixed hash yields lookup times within a defined multiple of random keys.
- Related: REQ-PRT-41

## 3. Assumptions

WBS IDs for verification tasks are assigned in `plan/execution/wbs.md`. `PV-nn` entries are pre-verification items from design documents carried into the WBS by the execution plan.

| ID | Assumption | Impact if False | Verification Task |
|----|------------|-----------------|-------------------|
| ASM-40 | On non-blocking BIOs, `SSL_shutdown` returns 0 while in progress and negative with `WANT_*` when transport I/O is needed (R7 U-25; docs conflict, R7-C32) | `REQ-TLS-10` handling is wrong, stalling shutdown or reporting clean close as failure | Experiment: Run the three `REQ-TLS-10` cases over a memory BIO pair on OpenSSL 3.5, 4.0, and 4.1 and record return values and `SSL_get_error` |
| ASM-41 | With BIO pairs, the application must detect transport EOF directly and cannot rely on closing the input BIO to trigger `UNEXPECTED_EOF` (R7 U-28) | Truncation detection mechanism (DC-01) must change; `REQ-TLS-12` remains | Experiment: Record `SSL_read` results after `BIO_shutdown_wr` across versions |
| ASM-42 | When using memory BIOs, explicitly calling `BIO_set_mem_eof_return(b, -1)` avoids relying on defaults (R7 U-06) | Reading an empty BIO is interpreted as EOF and prematurely closes the connection | Experiment: Check defaults per version; mandate explicit setting in design |
| ASM-43 | kTLS is not mandatory in this scope (R7 U-22: unknown whether compatible with BIO pairs) | If performance targets require kTLS, integration model (DC-01) must be revisited | Source inspection or experiment; revisit after performance measurement |
| ASM-44 | Without a ticket-key callback, default server ticket-key lifetime and rotation are unknown, so issuing tickets requires a custom key callback (R7 U-26) | Falsely assuming `REQ-TLS-34` is met without a callback | Source inspection and experiment: run a callback-less server long enough to observe whether ticket keys rotate |
| ASM-45 | Explicitly clearing `SSL_OP_LEGACY_SERVER_CONNECT` satisfies `REQ-TLS-26` regardless of its 3.5 default (R7 U-27) | If clearing has other side effects, behavior against unpatched servers changes | Experiment: Run `REQ-TLS-26` test across versions |
| ASM-46 | The `SSL_set1_dnsname` family was introduced in 4.0 and does not exist in 3.5 (R7 U-29) | Version-branching condition for `REQ-TLS-31` is wrong | Add 4.0 `CHANGES` check as a claim in R7 and verify |
| ASM-47 | A way to feed macOS system trust anchors to OpenSSL can be found during design (R7 U-10) | Default `REQ-TLS-15` verification rejects all servers on macOS, or a bundled CA store is needed | Additional research (claim in R7) or experiment |
| ASM-48 | libssl built without `enable-sslkeylog` does not read `SSLKEYLOGFILE` (R7-C119; backed by one source file, not cross-verified) | Distribution OpenSSL may log keys, breaking `REQ-TLS-33` | Run the black-box `REQ-TLS-33` test on every supported platform's distribution libssl |
| ASM-49 | Minimum version and security level set in code take precedence over system config (`openssl.cnf`) (R7-C78: supported versions can be affected by system config) | System config downgrades break `REQ-TLS-23` and `-29` | Experiment: Run `REQ-TLS-23` test with an `openssl.cnf` that lowers the minimum version |
| ASM-50 | Delegating DTLS to OpenSSL satisfies RFC 6347 and 9147 receiver MUSTs (replay detection, AEAD limits, invalid records, DTLS 1.3 cookie rules) | MUSTs at end of Section 2.14 must be implemented or tested directly | Test: Send attack inputs for each MUST to an OpenSSL DTLS server and record results |
| ASM-51 | OpenSSL 4.1 DTLS 1.3 listener is usable for server roles; resolution of 4.1.0 known issues 33277 and 33278 is not in NEWS (R7-C87) | Must defer DTLS 1.3 server and support only DTLS 1.2 (`DTLSv1_listen`) | Track 4.1.x release notes and experiment |
| ASM-52 | Section 2 protocol requirements cover attack-surface MUSTs from sections read by R8; MUSTs in unread sections are still unknown | Missing MUSTs become standards violations or vulnerabilities | Exhaustive inventory per `REQ-PRT-01` for each protocol chosen for implementation |
| ASM-53 | Downstream consumers do not rely on plaintext defaults, disabled verification paths, or TLS 1.2-only clients | Secure defaults (`REQ-TLS-15`, `-16`, `REQ-SEC-01`, `-02`) break consumers. Two counterexample candidates: (1) `pacs_bridge` passes a `bool` to `secure_messaging_client(id, verify_cert)` (R4-C74) whose runtime value is not in research; if `false`, it relies on disabling verification. (2) `file_trans_system` QUIC (off by default) may run with self-signed certs (`api-migration.md` B-7), which would fail default verification (`REQ-TLS-15`) | Check per-consumer TLS usage from R4 together with `api-migration.md`. Specifically verify the actual value passed to `verify_cert` in `pacs_bridge` (including config paths) and whether `file_trans_system` QUIC uses self-signed certs and how its trust anchors are configured |
| ASM-54 | Provisional limits in `REQ-SEC-04` do not block normal downstream consumer usage | Legitimate consumer requests (e.g., large imaging transfers) get rejected | Measure per-consumer message sizes and concurrent connection counts |
| ASM-55 | User confirms OpenSSL minimum version 3.5 in scope document D3 | Below 3.5 invalidates assumptions for third-party QUIC API (R7-C90), `enable-sslkeylog` handling (R7-C123), and hybrid PQ defaults (R7-C82) | User decision (D3) |
| ASM-56 | OpenSSL 3.5's third-party QUIC TLS API can satisfy RFC 9001 TLS requirements (key update, 0-RTT rejection) in an in-house QUIC stack (R7-C90) | `REQ-TLS-43` becomes infeasible and QUIC strategy (DC-11) must change | Prototype: test handshake, key update, and resumption |
| ASM-57 | Retrying `SSL_read` does not require identical arguments (R7 U-07; rule is documented only for write) | Changing the read buffer between retries corrupts data | Experiment; until verified, design retries reads with the same buffer as well |
| ASM-58 | Un-cross-verified R8 claims (revised sentences in C213, C217, C227, C240, plus C243, C244) match the original RFC text | Corresponding parts of `REQ-PRT-08`, `-13`, `-14`, `-28`, `-31`, `-38`, `-57` are wrong | Re-verify against source RFCs during plan review (Phase 08) (V1_summary Section 4 item 3) |
| ASM-59 | OS calls used by the design's cryptographic RNG (`crypto_random`, ADR-027 item 3-1, Revision 3) — Linux `getrandom`, macOS `arc4random_buf`, Windows `BCryptGenRandom` — have cryptographic RNG properties (block or report failure before initialization, unpredictable after fork, report failure via return value) and do not fail on minimum supported OS versions. Research documents have no claims on these calls' properties. TLS's own RNG is OpenSSL's internal source and outside this assumption | Weak output or silent failure makes WebSocket masking keys (`REQ-PRT-23`), DTLS cookie secrets (`REQ-TLS-38`), hash seeds (`REQ-SEC-11`), and QUIC/reset tokens (`REQ-PRT-34`, `-36`) predictable, requiring replacing that platform's call. Also, because the source is outside OpenSSL, if a FIPS-validated module is required (`index.md` Section 3.2 X-09), this source must be revisited, and switching to a provider only in TLS builds creates two RNG sources (Section 5.6 item 9) | `PV-31`: Confirm pre-init behavior, post-fork behavior, and failure conditions of all three calls from official docs per supported platform, add as claims in research docs, and verify. Replace any platform call that emits weak output or fails silently on the minimum supported OS |

Second range (`ASM-80`–`ASM-99`, `meta/plan-conventions.md` Section 2). Registers assumptions proposed by architecture (`tls-and-protocols.md` Section 14 item 9).

| ID | Assumption | Impact if False | Verification Task |
|----|------------|-----------------|-------------------|
| ASM-80 | OpenSSL QUIC can run over a socket-less datagram BIO with application-driven event handling and no internal threads (needed only if decision gate J-3 opens) | Running QUIC via an external library (OpenSSL QUIC) on the event loop (DC-11 (b)) is infeasible; revisit J-3 default conclusion (in-house or exclude). Changes how `REQ-PRT-32`–`-41` are met | `PV-29`: Run OpenSSL QUIC server/client on the event loop to verify socket-less datagram BIO, no internal threads, loop-timer driving of `SSL_handle_events`, and address-validation/amplification settings. Only if J-3 opens |
| ASM-81 | nghttp2 exchanges bytes without internal threads or socket I/O (needed only if decision gate J-2 opens) | Attaching HTTP/2 via an external library (DC-11 (b)) is infeasible; evaluate in-house implementation (`REQ-PRT-01` inventory and all of Section 2.11) or exclusion | `PV-30`: Verify the four architectural rules with an nghttp2 adapter and run `REQ-PRT-11`, `-15`, `-18`, `-19` tests using its limit settings. Only if J-2 opens |
| ASM-82 | Whether the linked libssl was built with `enable-sslkeylog` can be detected at build time or runtime | If undetectable, the runtime defense for `REQ-TLS-33` must reject whenever `SSLKEYLOGFILE` is set, and users must be warned that TLS fails in environments setting that variable globally | `PV-27`: Test environment-variable behavior and build/runtime detection methods on libssl built with and without `enable-sslkeylog` and on distribution libssl (alongside `ASM-48` black-box test) |
| ASM-83 | The architectural `F` formula (sum of cert-chain DER + client-auth CA name list + fixed 16 KiB margin `F0`, `tls-and-protocols.md` Section 3.6) is at least the maximum consecutive handshake bytes sent without peer reply on one connection | Normal connections may disconnect mid-handshake with "control output limit exceeded" (`REQ-SEC-04` row 37; the 64 KiB `K_max` margin absorbs first). If OpenSSL appends extra chain certs from the trust store, the formula underestimates | `PV-34`: Compare peak consecutive outbound handshake bytes against the formula across combinations of chain length (1–4), key type (RSA 2048/4096, ECDSA P-256/P-384), CA list size, three profiles, TLS 1.2/1.3, forced HelloRetryRequest, and default group lists; also check chain auto-appending and how to disable it. If measured > formula, raise `F0` or add terms; if not formula-expressible, change `F` to a measured ceiling config value |
| ASM-84 | OpenSSL moves bytes from the BIO pair input into its internal read buffer even before a full record has arrived, allowing records larger than BIO input + staging to make progress (TLS-side counterpart to `runtime.md` ASM-100 (2)) | Reception stalls on large TLS 1.2 records; must enlarge `REQ-SEC-04` row 35 (TLS input staging, design-fixed) to fit max TLS 1.2 record size (alongside runtime receive buffer floor) | `PV-22`: Verify reception progresses when a single record exceeds 17K across allowed TLS 1.2 suites and TLS 1.3, testing both normal max records and peer-sent oversized records (oversized must end in a fatal alert, not stall) |
| ASM-85 | IPv6 peers can rotate source addresses within a prefix (e.g., /64), bypassing per-address limits (`REQ-SEC-04` row 2). Research documents have no claim on IPv6 allocation prefix sizes | Per-address counting makes row 2 ineffective on IPv6; conversely, too short a prefix blocks unrelated legitimate users sharing a prefix | Research supplement: Add a claim to research docs on IPv6 allocation prefix units; finalize default prefix length in `WBS-0.18` |

## 4. Decisions Handed Off to Architecture

IDs `DC-nn` label decision candidates within this document. ADR numbers are assigned in `plan/architecture/adr/`.

| ID | Decision | Options | Constraining Requirements and Assumptions |
|----|----------|---------|-------------------------------------------|
| DC-01 | TLS integration model | (a) BIO pair (asio style, R7-C01) (b) two memory BIOs (R7-C17) (c) direct socket via `SSL_set_fd` (R7-C13), possible kTLS | REQ-TLS-02, -05, -07, -12, -42, ASM-41, -42, -43. (c) prevents the event loop from controlling ciphertext movement and does not fit custom transports. DTLS requires a datagram BIO |
| DC-02 | Minimum OpenSSL version and version-branching strategy | (a) 3.5 floor, compile-time branching for 4.x differences (b) 4.0 floor (c) 3.5 API only without branching layer | REQ-TLS-30, -31, ASM-46, -55. 3.5 is supported until 2030-04-08; 4.0 until 2027-05-14 (R7-C83) |
| DC-03 | Default minimum TLS version and default cipher suite / group lists | (a) default 1.2, 1.3-only opt-in (b) default 1.3, 1.2 non-default opt-in | REQ-TLS-23–-25. If the library's custom messaging framing counts as a "new protocol using TLS" per RFC 9852, default 1.3 is MUST (R7-C70, judgment). Existing mixes 1.3-only and 1.2-only (R2-C75). Suite candidate basis: R7-C79, R7-C82 |
| DC-04 | TLS backend abstraction | (a) OpenSSL only (b) backend vtable (curl vtls precedent, R7-C107) leaving room for Schannel, etc. | REQ-TLS-01, -19, -31. Two forks cannot coexist in one build (R7-C107). BoringSSL offers no API stability guarantee (R7-C100) |
| DC-05 | Session resumption default | (a) disable ticket issuance (0 tickets or `SSL_OP_NO_TICKET`, R7-C41, C131) (b) stateless tickets with custom key callback (c) server session cache | REQ-TLS-08, -34, -35, -36, ASM-44 |
| DC-06 | Default revocation checking policy | (a) off (b) OCSP stapling soft-fail (c) hard-fail (d) CRL | REQ-TLS-22. Stapling can be defeated by active attackers and callbacks are not invoked on resumed handshakes (R7-C65, C67). Missing CRL yields error (R7-C66) |
| DC-07 | Operations permitted while `SSL_write` is pending `WANT_WRITE` | (a) retry identical write only (b) allow reads when readable data is present | REQ-TLS-04, -03. Documentation is ambiguous across two sentences (R7-C15) |
| DC-08 | Plaintext default vs. source compatibility | (a) keep plaintext default (compatibility) (b) make transport type a required argument (c) TLS default, named opt-in for plaintext | REQ-SEC-02, REQ-TLS-20, ASM-53. Hard-to-reverse decision (public API) |
| DC-09 | Default when no bind address is provided | (a) loopback (b) all interfaces (c) required argument | REQ-SEC-03. Coupled with public API decisions |
| DC-10 | Limit configuration surface and finalization method | (a) per-server config structs (b) shared limits object (c) per-protocol policies | REQ-SEC-04, -05, ASM-54. Enforcement mechanisms in `runtime.md` |
| DC-11 | Implementation strategy for QUIC, HTTP/2, and gRPC | Per protocol: (a) in-house (b) external library (QUIC: OpenSSL QUIC, client 3.2+, server 3.5+, R7-C89, R7-C91; HTTP/2: nghttp2, etc.; gRPC: official grpc++) (c) out of scope | Under (a), `REQ-PRT-01` inventory and all of Sections 2.11, 2.13, 2.15 are implementation requirements (existing in-house QUIC is 8642 lines with two coexisting connection implementations, R2-C41). Under (b), `REQ-PRT-22` and `-44` become config requirements and external CVE histories must be tracked (R8-C45b, C150, C151, R7-C88). (c) is decided at scope document D2 gates using consumer usage (R4). Custom gRPC server is currently a stub (R2-C40) |
| DC-12 | DTLS implementation strategy | (a) OpenSSL `DTLSv1_listen` (DTLS 1.2 only, R7-C126) (b) `SSL_new_listener` (4.1+, DTLS 1.3, R7-C98) (c) exclude DTLS | REQ-TLS-37–-42, ASM-50, -51. Existing implementation is experimental (R2-C37) |
| DC-13 | Handling HTTP/2 field blocks exceeding header limit | (a) decode up to overflow cap then close (b) close connection immediately | REQ-PRT-11. Both conform to standard (R8-C184) |
| DC-14 | Forbidden character handling in HTTP receive/send | Receive: reject (chosen by `REQ-PRT-05`, `-51`) or replace with SP; whether to accept bare LF; whether to process TE+CL response by TE or fail. Send: return error or sanitize | REQ-PRT-05, -08, -48, -51, -54 |
| DC-15 | Whether to support h2c (plaintext HTTP/2) | (a) unsupported (b) explicit opt-in only | REQ-SEC-02. RFC 9113 §3 was not read by R8 (ASM-52) |

## 5. Handoffs to Other Documents and Open Questions

### 5.1 Security Plan (`plan/security/`)

- Threat model: Existing `SECURITY.md` lacks a threat model and trust boundaries (GAP-SEC-09, R2-C95).
- Control list `SC-nn`: Defines the "control list" referenced by `REQ-SEC-06`. Most mandatory requirements in Section 2 are control candidates.
- Operational controls: Ticket-key rotation schedule and destruction procedure (`REQ-TLS-34`), certificate rotation procedure (`REQ-TLS-08`), revocation checking policy (DC-06), monitoring distribution OpenSSL versions and build options (`REQ-TLS-30`, `-33`), and tracking security advisories for OpenSSL and external protocol libraries (R7-C88, DC-11).
- Obligations driven by scope document D6 (regulated deployment status).
- Log injection (newlines/control characters in remotely sourced strings, V2-D-09): Not elevated to a requirement because research lacks a basis claim; the threat model registers it as a threat and places controls by judgment. `REQ-SEC-09` covers secrets only.
- Operational guidance for WebSocket servers without an `Origin` allowlist (`REQ-PRT-30`, V2-D-16).

### 5.2 Test Plan (`plan/test/`)

- Translate each requirement's "Verification" in Section 2 into `TST-nn` items. Many interoperability tests use `openssl s_client`/`s_server` as peers.
- Mutation testing (`REQ-SEC-06`), error-path testing under sanitizers (`REQ-SEC-07`), and OpenSSL version matrix (`REQ-TLS-31`).
- Assumption verification experiments: ASM-40, -41, -42, -44, -45, -48, -49, -50, -57.
- Regression test candidates for each suspected defect in the Appendix.

### 5.3 `runtime.md`

- Per-connection serialization (`REQ-TLS-07`), thread-pinning of OpenSSL calls and error interpretation (`REQ-TLS-06`), write queue and single in-flight write (`REQ-TLS-04`).
- Driving DTLS retransmission timers (`REQ-TLS-41`).
- Cancellation and lifetime management after handshake timeout (`REQ-TLS-14`).
- Mechanisms enforcing `REQ-SEC-04` table limits (connection counting, timeouts, send-queue byte cap and backpressure) and fault isolation across connections (`REQ-SEC-05`).
- Per-connection TLS buffer sizing: BIO pair default 17K, max record 2^14 + 256 (R7-C16, R7-C108). The design-fixed TLS input staging cap (`REQ-SEC-04` row 35) scales with the runtime receive buffer size.
- Close-wait deadline: Mechanism is in `REQ-TMR-06`'s deadline list (ADR-007 item 8). `REQ-SEC-04` row 17 is the value of this single deadline, and its finalization (measuring `close_notify`/EOF response-time distributions in interop tests) is placed alongside that deadline item.
- Path for reporting outcomes of closes without `close_notify` (abort, stop, error, deadline expiry) distinctly from "graceful close" (`REQ-TLS-44`).

### 5.4 `api-migration.md`

- Naming of APIs that disable verification (`REQ-TLS-20`), semantics of policy values (`REQ-TLS-19`), plaintext default vs. compatibility (DC-08, ASM-53), bind-address default and reporting (DC-09, `REQ-SEC-03`).
- Inventory of `wss://`, `https://`, and `secure_*` entry points (`REQ-SEC-01`) and migration of legacy aliases whose names contradict their behavior (R2-C109).
- Ensuring no unread config fields exist in the new API (`REQ-SEC-06`).
- Contract that the send API returns an error at the queue cap (`REQ-SEC-04` row 21, R2-C115).

### 5.5 `testability-build.md`

- Requirement that parsers be callable on byte arrays without I/O; `REQ-PRT-02` and `REQ-SEC-07` are tested on top of this.
- Expanding fuzz targets: HTTP/1.1, WebSocket, QUIC packets and transport parameters, and TLS/DTLS handshakes (GAP-SEC-10, R2-C60).
- OpenSSL minimum-version check (`REQ-TLS-30`), excluding keylog callbacks from release builds (`REQ-TLS-32`), and verifying distribution libssl `enable-sslkeylog` options (`REQ-TLS-33`).
- Aligning log canary checks (`REQ-SEC-09`) with OBS requirements.
- Whether a FIPS provider is required (R7-C121; kTLS may bypass the FIPS provider, R7-C111).

### 5.5a Research Supplements Handed Off to Execution Plan (`plan/execution/`)

- Research task to supplement R7 with claims on TLS 1.2 maximum record size and per-AEAD-suite record expansion (`tls-and-protocols.md` Section 14 item 14). This is a task rather than a requirement; ASM-84, `runtime.md` ASM-100, and figures in `REQ-SEC-04` rows 35 and 37 depend on it.

### 5.6 Open Questions

1. Must an HTTP/2 client verify that ALPN selected `h2`? R7 has no basis claim (corrections_R7 Section 4); add a claim to R7 if needed.
2. TLS requirements of RFC 9113 §9.2 (versions and cipher suites for HTTP/2 over TLS) were not researched; include in the `ASM-52` exhaustive inventory.
3. Is server-side OCSP stapling generation (R7 U-11) needed?
4. Are private-key loading and protection features (passphrase callbacks, `OSSL_STORE`, HSM; R7 U-21) in scope?
5. Will HTTP Range requests (R8-C22) be implemented? If so, an overlapping-range limit requirement is needed.
6. The list of protocols actually used by downstream consumers (input to D2 gates) comes from R4 and `api-migration.md`; its outcome turns the conditions on Sections 2.10–2.15 on or off.
7. Do downstream consumers use HTTP compression (gzip/deflate), `permessage-deflate`, LZ4, or the HTTP/1.1 server? This is input to decision gate J-1 (ADR-025). Per design doc Section 14 item 10, R4 Section 3.1's table has no rows for these; if used, applicability of `REQ-PRT-03`–`-09`, `-31`, `-46`, and `-47` expands.
8. Is disabling revocation checking by default (ADR-022 item 6) acceptable in regulated deployments? Answered by the security plan together with scope document D6 (`REQ-TLS-22`, DC-06).
9. If a FIPS-validated module is required (X-09), must the library's cryptographic RNG (OS calls, ADR-027 item 3-1) also route through the FIPS module? If so, decide whether to switch to the provider only in TLS-enabled builds and accept having two RNG sources (`ASM-59`).
10. Should the Windows system store (`org.openssl.winstore`) be the default trust anchor store? OpenSSL does not check EKU overrides, name constraints, or expiration overrides attached to certificates in that store (R7-C63), causing the library to trust OS-restricted roots more broadly than the OS does. Answered by architecture (ADR-022) and the security plan (as a risk or assumption).

## Appendix. Mapping of Existing Security Gaps and Suspected Defects

Maps each item from `summary.md` Section 5 to the requirements preventing recurrence. Items whose "Verification Method" is static inference are suspected defects.

| Section 5 Item | Claim | Verification Method | Preventing Requirements | Notes |
|----------------|-------|---------------------|-------------------------|-------|
| QUIC client does not verify certificates | R2-C80 | Search, code inspection | REQ-TLS-15, -19, -43, REQ-SEC-06 | |
| TLS clients lack hostname verification and SNI | R2-C79 | Search | REQ-TLS-16, -17 | |
| `wss://` is plaintext; `secure_ws_*` is a plaintext class | R2-C81, R2-C109 | Code inspection | REQ-SEC-01, REQ-PRT-29 | |
| Plaintext is default; TLS config struct is unread | R2-C82, R2-C77 | Code inspection | REQ-SEC-02, REQ-SEC-06 | Default decided in DC-08 |
| Minimum TLS version differs across components | R2-C75 | Static inference (suspected) | REQ-TLS-19, -23, -24 | |
| Same `verify_peer` has different meanings per transport | R2-C111 | Code inspection (conclusion static inference, medium confidence) | REQ-TLS-19, -18 | |
| Custom gRPC client TLS settings are unread | R2-C113 | Code inspection | REQ-SEC-01, REQ-SEC-06 | |
| HTTP/2 server h2c path; official gRPC wrapper Insecure listen | R2-C40 | Code inspection | REQ-SEC-02, REQ-PRT-44 | h2c decided in DC-15 |
| HTTP/1.1 limit-exceeded path reads a cleared buffer | R2-C112 | Static inference (suspected) | REQ-PRT-07, REQ-SEC-07 | |
| WebSocket frame-length integer overflow | R2-C114 | Static inference (suspected) | REQ-PRT-02, REQ-PRT-24, REQ-SEC-07 | |
| Post-timeout write to destroyed stack variable on TLS handshake | R2-C116 | Static inference (suspected, high confidence) | REQ-TLS-14, REQ-SEC-07 | Lifetime handling shared with `runtime.md` |
| Writes can overlap on a single connection | R2-C88, R4-C103, R1-C161 | Code inspection; interleaving unexecuted | REQ-TLS-04 | This doc covers the TLS path only; plaintext write serialization is owned by `runtime.md` write-queue requirements |
| Send backpressure is not enforced | R1-C161, R2-C88 | Code inspection | REQ-SEC-04 (row 21), REQ-SEC-06 | Mechanism in `runtime.md` (BUF) |
| Idle session cleanup is never called; plaintext TCP has no timeouts | R2-C91 | Search | REQ-SEC-04 (rows 16–20), REQ-SEC-06 | |
| Rate limiter is unused | R2-C90 | Search | REQ-SEC-04 (rows 2, 11, 26, 27), REQ-SEC-06 | Does not mandate a generic rate limiter itself; threat model (Section 5.1) determines need |
| TCP server and HTTP/1.1 server have no connection count cap | R2-C89, R2-C49 | Search | REQ-SEC-04 (rows 1, 2) | |
| HTTP/2 server does not enforce frame size or concurrent streams and buffers body unboundedly | R2-C86, R2-C117 | C86 code inspection; C117 static inference (suspected) | REQ-PRT-13, -15, -17, -11 | |
| HTTP parser lacks header char checks, duplicate header handling, and request-line cap | R2-C83, R2-C84 | Code inspection | REQ-PRT-03, -05, -06, -07 | |
| gzip/deflate decompression has no output cap | R2-C87 | Code inspection | REQ-PRT-46 | Latent previously due to no call path |
| QUIC lacks address validation and amplification limit; DTLS lacks cookie exchange | R2-C93, R2-C94 | Search | REQ-PRT-32, -34, -35, REQ-TLS-37, -38 | |
| Listeners ignore bind address | R2-C110 | Code inspection | REQ-SEC-03 | |
| Sanitizer, static analysis, and coverage gates do not block CI | R2-C68, R2-C69, R2-C70 | Workflow inspection | Not in this document | CI gates owned by `testability-build.md`; `REQ-SEC-07` requires tests to exist, not a gate |
| Tests do not run on Windows | R2-C67 | Workflow inspection | Not in this document | Owned by scope document D4 and test plan; this doc assumes tests run on all supported platforms |
| Custom gRPC server documented as `production` is a stub | R2-C40, R2-C42 | Code inspection | REQ-SEC-08, DC-11 | Whether to implement is DC-11 |

## Revision History

### Revision 1 (2026-12-06)

Incorporated 12 feedback items from `plan/architecture/tls-and-protocols.md` Section 14. Numbers in the "Reason" column refer to Section 14 item numbers. Existing IDs and table row numbers were preserved.

| Target | Before | After | Reason |
|--------|--------|-------|--------|
| Section 0.1, Section 2.10a (new) | All protocol requirements conditional; HTTP/1.1 had server condition only | Made HTTP/1.1 client unconditional. Added response-receive requirements `REQ-PRT-48`–`-53` and request-send requirement `REQ-PRT-54`, backed only by R8 factual claims whose subject is general recipient or client (C10, C11, C17, C177, C178, C179, C180, C01, C239), verifying ambiguous subjects against RFC copies ("subject verified") | 1 |
| Section 1.2 | GAP-PRT-01–08 | Added response-side rules without R8 basis as `GAP-PRT-09` (body-length rules) and `GAP-PRT-10` (header handling and connection management), noting client MUSTs come from `PV-32` | 1 |
| REQ-PRT-08 Related | Read as server-only send requirement | Noted it applies to client request sending as well (requirement text unchanged) | 1 |
| REQ-SEC-04 table | Rows 1–28; row 15 referenced rows 6, 7, 13 | Added rows 29–34 (client response limits, provisional values and finalization methods); added row 32 to row 15 | 1 |
| DC-14 | REQ-PRT-05, -08 | Added response TE+CL handling option and `REQ-PRT-48`, `-51`, `-54` | 1 |
| REQ-PRT-23 Verification | "Inspect that key generation calls OS CSPRNG" | "Inspect that key generation calls cryptographic RNG (`crypto_random`)"; source properties in `ASM-59` | 2 |
| REQ-TLS-11 | "Send `close_notify` before closing write direction" | Scoped to "On a graceful close"; documented cases ending without `close_notify` (abort, stop, error, deadline expiry) in Judgment and Related | 3 |
| REQ-TLS-44 (new) | None; `REQ-TLS-12` covered only peer closing without `close_notify` | Connections ending without `close_notify` must not report "graceful close" | 3 |
| REQ-TLS-19 Verification | Matrix of TCP TLS, DTLS, QUIC, HTTP/2, WSS | "All implemented transports" (current phase: TCP TLS, HTTPS, WSS), adding columns at decision gates | 4 |
| REQ-SEC-03 Verification | Each of TCP, UDP, WebSocket, QUIC, DTLS listeners | "All implemented listeners" (current phase: TCP, TLS, UDP, WebSocket, WSS), adding columns at decision gates | 4 |
| REQ-TLS-03 Verification (2) | Unconditional | Only in configurations with session resumption enabled | 5 |
| REQ-SEC-04 row 17 | "TLS shutdown wait (peer `close_notify`)", TLS, no basis | Unified with runtime close-wait deadline (ADR-003 item 6, ADR-007 item 8), targeting all connections; moved finalization method to that deadline (paragraph below table, Section 5.3); kept row number | 6 |
| ASM-53 | No counterexample candidates | Added `pacs_bridge` `verify_cert` argument (R4-C74) and `file_trans_system` QUIC self-signed cert environment (B-7) to impact and verification | 7 |
| REQ-TLS-22 | "At least one configurable"; default policy DC-06 | Clarified requirement mandates providing the mechanism without fixing default; added Related note pointing to ADR-022 item 6 and security plan | 8 |
| Section 5.6 item 8 (new) | None | "Is disabling revocation checking by default acceptable in regulated deployments?" | 8 |
| ASM-59 | (Reserved) | Unpredictability and failure reporting of `RAND_bytes`; verified in `PV-31` | 9 |
| ASM-80, -81, -82 (new, second range) | None | Candidates A (OpenSSL QUIC loop driving, `PV-29`), B (nghttp2 no I/O, `PV-30`), C (`enable-sslkeylog` detectability, `PV-27`) | 9 |
| Section 5.6 item 7 (new) | None | Do consumers use HTTP compression, `permessage-deflate`, LZ4, or HTTP server (J-1 input)? | 10 |
| REQ-SEC-02 Related | GAP-SEC-01, DC-08, DC-15, ASM-53 | Added note: if compatibility layer keeps plaintext defaults, satisfied only in new API; user decision D10 (scope doc Section 6) | 11 |
| REQ-SEC-03 Related | GAP-SEC-07, DC-09 | Added same note for bind defaults | 11 |
| REQ-SEC-04 text and row 35 (new) | "All have finite defaults and are configurable" | "All except design-fixed rows are configurable"; added row 35 "TLS input staging" as design-fixed and added test below table | 12 |
| Section 5.3 | - | Handed off close-wait deadline (not yet in `REQ-TMR-06`), row 35 relation to receive buffer, and `REQ-TLS-44` path | 3, 6, 12 |

Appendix table unchanged (no Section 5 item in `summary.md` is covered by the new client requirements; Section 5's HTTP parser item is the server parser).

Counts after revision: 109 requirements (TLS 44: 38 Mandatory, 6 Recommended; PRT 54: 51 Mandatory, 3 Recommended; SEC 11: 7 Mandatory, 4 Recommended). 28 gaps (TLS 8, PRT 10, SEC 10). 23 assumptions (ASM-40–59, ASM-80–82). `REQ-SEC-04` table: 35 rows.

### Revision 2 (2026-12-06)

Incorporated feedback from core runtime architecture Revision 3 (`plan/architecture/runtime-architecture.md` Section 14.3). Numbers in "Reason" refer to Section 14.3 items. Existing row numbers preserved.

| Target | Before | After | Reason |
|--------|--------|-------|--------|
| REQ-SEC-04 row 36 (new) | None | Concurrent connections in handshake `H`, default `⌈N/4⌉` (unbacked provisional, ADR-006 item 4), close immediately on accept; finalization and verdict added below table | 1 |
| REQ-SEC-04 row 37 (new) | None | Per-connection control output `K_max = F + R × (t + 2) + 64 KiB` (margin provisional, ADR-006 item 1-1), disconnect on exceed; verified in `PV-13` (with `PV-22`) | 2 |
| REQ-SEC-04 row 21 | "Per-connection queued send bytes" | Clarified send cap `C` covers user data + reservation only, and total per-connection send memory cap is `C + K_max`; default and basis unchanged | 3 |
| REQ-SEC-04 row 17 | Unified with close-wait deadline in Revision 1 | Unchanged (same request as Revision 1 Section 14 item 6) | 4 |
| REQ-TLS-11, -13 Related | Boundary with `REQ-IO-17` unstated | Requirement text unchanged; Related notes `close_notify` send is TLS-11, receive wait is TLS-13, and runtime `REQ-IO-17` is plaintext graceful close only | 5 |
| REQ-SEC-06 Related | Control-list scope not stated per table row | Noted all `REQ-SEC-04` rows (including 35, 36, 37) are mutation-test targets | 1, 2 |

Section 14.3 item 6 (`ASM-100` registration) belongs to `runtime.md`, so it was not registered here; row 37 references `runtime.md`'s ASM-100.

Counts after revision: Requirements, gaps, and assumptions unchanged from Revision 1 (109 requirements, 28 gaps, 23 assumptions). `REQ-SEC-04` table: 37 rows.

### Revision 3 (2026-12-06)

Incorporated team-lead's response to the Revision 1 report.

| Target | Before | After | Reason |
|--------|--------|-------|--------|
| REQ-TLS-15 | "TLS clients (all TCP, DTLS, QUIC, HTTP/2, WebSocket paths)", Verification "per transport" | "TLS clients on all implemented transports"; added Scope line listing current-phase transports (TCP TLS, HTTPS, WSS) and gate expansion; updated Verification accordingly | Align with design Section 14 item 4 (team-lead response) |
| REQ-TLS-16 Verification | "Repeat per transport" | "Repeat for each implemented transport, adding columns as transports are added at decision gates" | Same list alignment |
| REQ-PRT-53 Basis | Placed R8-C01 first and promoted "ought to" to Mandatory by judgment | Cited `REQ-SEC-04` (all limits finite) and R8-C131 as Mandatory basis; kept R8-C01 as informational note since "ought to" is non-normative; level (Mandatory) unchanged | team-lead response |

Checked transport lists in other requirements: `REQ-TLS-19` and `REQ-SEC-03` were already updated in Revision 1, and "QUIC row of `REQ-TLS-15`" in `REQ-TLS-43` sits inside a QUIC-conditional requirement so was kept as-is. Counts unchanged.

### Revision 4 (2026-12-06)

Registered assumption candidates D and E raised by architecture (`tls-and-protocols.md` Section 14 item 9, Sections 3.3, 3.6, 12) when incorporating core design Revision 3.

| Target | Before | After | Reason |
|--------|--------|-------|--------|
| ASM-83 (new) | None | Candidate D: `F` formula >= actual handshake flight bytes; verified in `PV-34` | Section 14 item 9 Candidate D |
| ASM-84 (new) | None | Candidate E: OpenSSL drains BIO pair input before a full record arrives so records larger than BIO buffer progress; verified in `PV-22`; paired with `runtime.md` ASM-100 | Section 14 item 9 Candidate E |
| Section 5.5a (new) | None | Handed off research supplement task on TLS 1.2 record size and AEAD expansion for R7 to execution plan | Section 14 item 14 |

Counts after revision: 109 requirements, 28 gaps, 25 assumptions (ASM-40–59, ASM-80–84). `REQ-SEC-04` table: 37 rows.

### Revision 5 (2026-12-06)

Incorporated feedback from security plan (`plan/security/security-plan.md` Section 10 R-1, controls SC-31–SC-33) for limits enforced by architecture that lacked table rows. Existing row numbers preserved.

| Target | Before | After | Reason |
|--------|--------|-------|--------|
| REQ-SEC-04 row 38 (new) | None | Write-stall deadline (`REQ-TMR-06`, ADR-007 item 8); default "provisional undecided" (absent in design); finalization (interop test) and test added below table | R-1, SC-31 |
| REQ-SEC-04 row 39 (new) | None | Name-resolution pending queue cap 1024 (provisional, ADR-006 item 6), same as `REQ-BUF-09`; immediately fail excess with "resource exhausted" | R-1, SC-32 |
| REQ-SEC-04 row 40 (new) | None | Accept retry interval on `EMFILE`/`ENFILE` 100 ms (provisional, ADR-006 item 5, `REQ-IO-09`) | R-1, SC-33 |
| REQ-SEC-06 Related | Listed through row 37 | Added rows 38–40 as mutation-test targets | R-1 |

Counts after revision: 109 requirements, 28 gaps, 25 assumptions. `REQ-SEC-04` table: 40 rows.

### Revision 6 (2026-12-06)

Incorporated verification-wording feedback from test plan (`plan/test/test-plan.md` Section 12) per team-lead rulings. All addressed "cannot distinguish pass from fail". Requirement text and IDs unchanged.

| Target | Before | After | Reason |
|--------|--------|-------|--------|
| Section 5.3 close-wait deadline | "Not yet in `REQ-TMR-06` deadline list" | "Mechanism is in `REQ-TMR-06`'s deadline list" | R-1 (stale wording) |
| REQ-SEC-03 Verification | Connecting from another interface address fails | Added substitute check (`getsockname` == `127.0.0.1` matching reported address) flagged in results when runner lacks non-loopback address, requiring the original check at least once per release in a multi-interface environment | R-2 |
| REQ-TLS-34, -35 Verification | "Inject a clock" | Configure short rotation/validity (max age for client) and verify after expiry using injected clock if supported by design or wall-clock time otherwise; inspect default <= 7 days | R-4 |
| REQ-SEC-05 Verification | Other connection's latency within 2x baseline | Primary: deterministic simulation-backend throughput ratio (provisional 1/2) over fixed loop iterations with vs. without attack. Supplementary: alternating real-socket runs (5 each), median latency ratio within 2x (provisional), non-blocking alone | R-6 |
| REQ-PRT-23 Verification | "10,000 frame keys with no duplicates or sequential patterns" | Primary: source inspection (`crypto_random`). Supplementary test catching counters/constants: N = 1000, >= N − 1 distinct keys, consecutive mod-2^32 differences not all equal and >= N/2 distinct | R-7. Also noted old "no duplicates in 10,000" had ~1% false-failure rate for random 32-bit keys, so updated N and criteria |
| REQ-SEC-09 Verification | Key passphrase, ticket key, Authorization, Cookie, gRPC metadata | "Every implemented path" (current-phase list explicit; gRPC metadata post-gate), adding paths at gates | R-12 |
| Section 2.10 heading | "Condition: if HTTP/1.1 server is implemented" | "Condition: paths using the request parser". Current phase: WebSocket server handshake; post-J-1: HTTP/1.1 server. Added per-requirement applicability table (`REQ-PRT-04`, `-09`, and 413 of `-07` are post-J-1; rest apply now). Shared parser verified by TLS/protocol design | R-14 |

Counts after revision: 109 requirements, 28 gaps, 25 assumptions. `REQ-SEC-04` table: 40 rows.

### Revision 7 (2026-12-06)

Incorporated 2 items from architecture (ADR-027 item 3-1 Revision 3, `runtime-architecture.md` Section 14.4 item 9).

| Target | Before | After | Reason |
|--------|--------|-------|--------|
| ASM-59 | Unpredictability and failure reporting of OpenSSL `RAND_bytes`; verify OpenSSL docs in R7 | OS calls (`getrandom`, `arc4random_buf`, `BCryptGenRandom`) have cryptographic RNG properties and do not fail on minimum supported OS; noted absence of research claims; added FIPS (X-09) impact; aligned `PV-31` to OS calls; excluded TLS's internal RNG | ADR-027 item 3-1 (switched source to OS calls because TLS-disabled builds also need masking keys) |
| Section 5.6 item 9 (new) | None | Must library RNG also route through FIPS module if FIPS is required? | Same |
| REQ-PRT-23 Verification | "Cryptographic RNG (design's `crypto_random`)" | "Design-specified cryptographic RNG (ADR-027 item 3-1, OS calls)"; same inspection in TLS-disabled builds; Basis had no OpenSSL assumption so unchanged | Same |
| REQ-TLS-14 Verification | "Timeout error returned" | Error callback fires once with `handshake_timeout` in `network.tls` and no connect callback | `runtime-architecture.md` Section 14.4 item 9 (prior wording did not check error value or count) |
| REQ-SEC-04 rows 16, 17 "On Exceed" | "Close connection (REQ-TLS-14)", "Shutdown timeout" | Added error values `handshake_timeout` and `shutdown_timeout` (`network.tls`) | Same |

Counts after revision: 109 requirements, 28 gaps, 25 assumptions. `REQ-SEC-04` table: 40 rows.

### Revision 8 (2026-12-06)

| Target | Before | After | Reason |
|--------|--------|-------|--------|
| Section 2.10 after applicability table | None | Noted that 400 rejection of handshake requests with a body is an architectural decision (ADR-024, design Section 8.1) with test from design; no requirement created | Design Section 14 item 15. R8 has no claims on upgrade boundaries or handshake bodies (C20, C133 are general smuggling). Per team-lead ruling, not elevated to a requirement since basis is design judgment only |

Counts after revision: 109 requirements, 28 gaps, 25 assumptions. `REQ-SEC-04` table: 40 rows.

### Revision 9 (2026-12-06)

Incorporated 2 items from execution plan (`plan/execution/roadmap.md` Section 12 items 3, 4). No unbacked numbers introduced.

| Target | Before | After | Reason |
|--------|--------|-------|--------|
| REQ-SEC-04 rows 2, 17, 20, 21 (cap), 27, 28, 32 | "Provisional" or blank | "No provisional value: what to measure to determine it" and "Assigned to `WBS-0.18`" | Section 12 item 4 (no backed figures) |
| Row 38 | "Provisional undecided" | Same format; assigned to `WBS-0.17`, blocking start of `WBS-1.7` | Section 12 item 4 |
| Rows 22, 23 | ">= 4096 bytes", ">= 2" | Provisional 4096 bytes, 2 (judgment using MUST lower bounds R8-C227, R8-C77 directly; finalized at J-3) | Section 12 item 4 |
| REQ-SEC-04 Related | No control mapping | Added SC-01–SC-34, revision rows (35–40) SC mapping, and provisional tasks (`WBS-0.17`–`0.19`); SC-32 maps to row 39 (1024) verified by row-39 paragraph | Section 12 item 3 (no new requirement created) |

Counts after revision: 109 requirements, 28 gaps, 25 assumptions. `REQ-SEC-04` table: 40 rows.

### Revision 10 (2026-12-06)

Addressed findings affecting this document from the second cross-review (`reviews/v2-plan/v2-*.md`, rulings `rulings.md`). Full disposition record in `reviews/v2-plan/dispositions/req-sec.md`.

| Target | Before | After | Reason |
|--------|--------|-------|--------|
| REQ-PRT-55 (new) | None | Fail connection on WebSocket fragment-ordering violation (unstarted continuation, new data frame mid-fragment) | V2-D-11, R8-C207 |
| REQ-PRT-56 (new) | None | Fail connection on 1-byte Close body or forbidden status codes 1005/1006/1015 | V2-D-11, R8-C208, R8-C210 |
| REQ-PRT-57 (new) | None | Client must not send request line with CR, LF, NUL, or SP in method/target (Verification needed, ASM-58) | V2-D-12, R8-C243 |
| REQ-SEC-12 (new) | None | Limits and deadlines cannot be disabled via 0 or negative values; disabled/unlimited only via named values | V2-D-04, R2-C47, R2-C88 |
| ASM-85 (new) | None | Rotating IPv6 addresses within a prefix bypasses per-address limits (absent from research) | V2-D-05 |
| REQ-SEC-04 row 2 | Per-address, no provisional value | Aggregate IPv6 by configurable prefix; default must be < row 1 (judgment) | V2-D-05 |
| REQ-SEC-04 row 36 | `⌈N/4⌉` | `H` remains finite even if row 1 is `unlimited`; omitting `H` then is a creation error | V2-D-06 |
| REQ-SEC-04 Related | SC-01–SC-34 | Added SC-79–SC-84 and row mapping | V2-B-21 |
| REQ-TLS-21 | No applicability scope | Applies to enumerable stores; Windows system store is non-enumerable (R7-C63), so design substitute check or exception; added Section 5.6 item 10 (unchecked Windows constraints) | V2-A-02 |
| REQ-TLS-18 Basis/Verification | Omitted R2-C78 | Added R2-C78 (server client-auth defect), test per implemented server transport, DTLS post-J-4 | V2-D-14 |
| REQ-TLS-32 Verification | Release-config binaries | All install/package artifacts regardless of build-type name | V2-D-03 |
| REQ-TLS-33 Verification | Distribution libssl only | Added `enable-sslkeylog` libssl and defense-disabled control config | V2-C-11 |
| REQ-TLS-44 Verification | All four cases "distinct value" | Component stop verified by zero "graceful close" notifications | V2-C-15 |
| REQ-PRT-02 Verification | Length fields per protocol | Explicitly listed length fields in hand-crafted tests (including `chunk-size` values); fuzzing supplementary | V2-C-09 |
| REQ-PRT-03 Verification | Variant names only | Added explicit variant examples and permitted case (`10, 10`) | V2-C-10 |
| REQ-PRT-30 Related | None | Added default no-list note and operational guidance handoff | V2-D-16 |
| REQ-SEC-06 Verification | Mutation build | Required each row to state its "disable method" (missing = unsatisfied); structural controls use known-bad switch | V2-C-20, V2-C-18 |
| REQ-SEC-11 Basis | Only "applies to other tables" marked judgment | Clarified the mitigation itself is a judgment | V2-A-10 |
| REQ-SEC-02, -03 Related | "User decision D10" | "Recommendation in D10, pending user confirmation" | V2-D-13, Ruling J1 |
| Section 5.1 | - | Added log injection (no research basis, handed to threat model) and Origin operational guidance | V2-D-09, V2-D-16 |

Counts after revision: 113 requirements (TLS 44: 38 Mandatory, 6 Recommended; PRT 57: 54 Mandatory, 3 Recommended; SEC 12: 8 Mandatory, 4 Recommended). 28 gaps. 26 assumptions (ASM-40–59, ASM-80–85). `REQ-SEC-04` table: 40 rows.

### Revision 11 (2026-12-06)

Incorporated finding from narrow re-review. IDs and counts unchanged.

| Target | Before | After | Reason |
|--------|--------|-------|--------|
| REQ-TLS-21 Applicability/Verification | Architecture decides substitute check for Windows system store, or exception "if unable"; verify by substitute check or exception | Non-enumerable stores (Windows system store) are recorded as an exception without a substitute check and documented publicly; verify by inspecting documentation | Architecture (ADR-022 item 4) decided with basis not to add a substitute check (name lookup only; fixed root list causes false errors and staleness, R7-C63); conditional wording left ambiguity |

Counts after revision: 113 requirements, 28 gaps, 26 assumptions. `REQ-SEC-04` table: 40 rows.

### Revision 12 (2026-12-06)

Added a table row matching the TLS design fix where the client chunk-line limit had been mistakenly pointed to row 28 (ADR-026 item 5, TLS design Section 8.2 L1). Existing row numbers preserved.

| Target | Before | After | Reason |
|--------|--------|-------|--------|
| REQ-SEC-04 row 41 (new) | No client chunk-line length row | Response chunk-line length (size digits, extension, CRLF); no provisional value, measured from consumer server responses (`WBS-0.18`) | ADR-026 item 5 handed off adding the table row |
| REQ-SEC-04 row 34 | "Same as row 28 (provisional)" | No provisional value; finalized with row 41 measurement and defaults to row 41 if unset | Row 28 is a post-J-1 server row with no value, so row 34 pointed to an empty row |
| REQ-SEC-04 Related | SC mapping through row 40 | Noted row 41 has no control mapping yet (handed off to security plan) | New row |
| REQ-PRT-53 | Rows 29–34 | Added chunk-line length and row 41 | Bound new row to client response limits |

Counts after revision: 113 requirements, 28 gaps, 26 assumptions. `REQ-SEC-04` table: 41 rows.
