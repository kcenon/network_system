---
doc_id: "NET-ADR-021"
doc_title: "ADR-026 Protocol Detail Policies: Oversized HTTP/2 Field Blocks and Prohibited Characters"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-026 Protocol Detail Policies: Oversized HTTP/2 Field Blocks and Prohibited Characters

- Status: Proposed (2026-12-06)
- Difficult to reverse: No. However, the outbound handling of prohibited characters (Item 2-3) is part of the send API error contract
- Related: `tls-and-protocols.md` §8. ADR-024, ADR-025
- Inputs: `DC-13`, `DC-14`

## Context

### HTTP/2 Field Blocks (`DC-13`)
- A received field block must be processed even if it will be discarded, unless the connection is closed (`R8-C184`). Failing to decompress it is a `COMPRESSION_ERROR` connection error (`R8-C185`). The standard sets no upper bound on the number of CONTINUATION frames (`R8-C33`). CONTINUATION floods caused CVEs across multiple implementations (`R8-C45a`~`R8-C45j`). Go and nghttp2 patched this (`R8-C191`).
- Requirement: `REQ-PRT-11` (decompress to completion or close, with an upper bound on additional processing after exceeding the limit). `REQ-SEC-04` row 12 sets the additional decoding limit equal to row 4 (header section 64 KiB, provisional value).
- HTTP/2 was deferred to decision point J-2 in ADR-025. This decision applies only if HTTP/2 is implemented in-house. If an external library is used, we verify that its behavior passes the `REQ-PRT-11` test (`REQ-PRT-22`).

### Prohibited Characters (`DC-14`)
- Inbound: whitespace between a field name and the colon requires 400 (`R8-C176`, MUST). A blank line between the start-line and the first header must be either rejected or ignored (`R8-C177`); CR, LF, or NUL inside a field value, obs-fold, and bare CR must each be either rejected or replaced (`R8-C180`, `R8-C16`, `R8-C17`) (separated blank-line handling in Revision 4). Accepting bare LF as a line terminator is MAY (`R8-C17`). `REQ-PRT-05` already chose rejection.
- Discrepancies in line and field delimitation have produced request smuggling CVEs: non-strict CRLF handling (`R8-C154`), fields not terminated by CRLF (`R8-C157`), splitting fields on CR alone (`R8-C158`), and accepting `\r\n\rX` as the end of headers (`R8-C159`).
- Outbound: reading that syntactically invalid fields must not be generated (`R8-C243`, not cross-verified, `ASM-58`) and response splitting (`R8-C20`, CWE-113 `R8-C134`). `REQ-PRT-08` requires not emitting CR, LF, or NUL on send and leaves the choice between rejection and replacement to this decision.
- HTTP/2: field names or values violating RFC 9113 §8.2.1 are malformed and constitute a stream error (`R8-C183`, `R8-C221`, `REQ-PRT-10`).
- The WebSocket handshake is an HTTP/1.1 request/response exchange and is therefore governed by the same rules.

## Options

### `DC-13`
- (a) Once the limit is exceeded, continue decoding the field block up to the additional cap to keep HPACK state synchronized, then reject that stream. If the additional cap is exceeded, close the connection (Go approach, `R8-C191`).
  - Pros: a single request with oversized headers does not terminate other streams on the same connection.
  - Cons: decoding cost is still incurred after exceeding the limit (up to the cap). The decoder must support a "discard while updating state" path.
- (b) Immediately close the connection with `COMPRESSION_ERROR` or `PROTOCOL_ERROR` as soon as the limit is exceeded.
  - Pros: simpler, with no post-limit decoding cost.
  - Cons: a single large request from a legitimate client tears down all streams on the connection.

### `DC-14` Inbound
- (a) Reject (400, close connection). (b) Replace with SP and continue. Bare LF: (c) reject, (d) accept as line terminator.

### `DC-14` Outbound
- (a) The send API returns an error and transmits nothing on the wire. (b) Replace or strip prohibited characters before sending.

## Decision

### 1. `DC-13`: (a) Decode up to the cap then reject the stream; close the connection if the cap is exceeded
- The moment the header list size limit (`h2_limits`, `REQ-SEC-04` row 4) is exceeded, switch to "discard mode," in which fields from that field block are not delivered to the application. HPACK dynamic table updates still occur in discard mode (`R8-C184`).
- If the additional bytes decoded in discard mode exceed the cap (`REQ-SEC-04` row 12, defaulting to the same value as row 4, provisional), close the connection. The error code carried in GOAWAY (`ENHANCE_YOUR_CALM` or `PROTOCOL_ERROR`) will be finalized when compiling the exhaustive MUST checklist. If the block ends without exceeding the cap, reject that stream (headers too large).
- This cap is measured in bytes rather than CONTINUATION frame count. Empty CONTINUATION floods are caught separately by the rate limit in `REQ-PRT-18` (point L4).
- Rationale: the requirements table already includes an additional decoding cap (row 12), presupposing (a). Keeping HPACK state synchronized preserves other streams on a legitimate connection (second sentence of the `REQ-PRT-11` test), while CPU cost remains bounded by the cap.

### 2. `DC-14`
1. **Reject on receive.** All five cases in `REQ-PRT-05` result in 400 and connection close (`send_then_close` from ADR-024 Item 4). No character replacement is performed.
2. **Reject bare LF as well.** Only CRLF is accepted as a line terminator. Judgment: while accepting bare LF is MAY (`R8-C17`), differing line-delimitation rules between front-end proxies and backends enable smuggling (`R8-C154`, `R8-C157`~`C159`). The stricter choice incurs an interoperability cost (failure with peers that send bare LF), which also applies when the HTTP/1.1 client receives responses.
3. **Return an error on send.** If an application-supplied field name or value contains CR, LF, or NUL, the send API returns an "invalid field" error and writes nothing to the wire (`REQ-PRT-08`). Field names accept token characters only. Judgment: silent replacement alters semantics behind the application's back and hides the fact that response splitting (`R8-C20`) is being prevented. Returning an error forces the application to fix the bug.
   - (Revision 4, V2-D-12) Apply the same rule to outbound start-lines. Methods accept token characters only. If the request-target contains CR, LF, NUL, SP, or other control characters, return the "invalid field" error and write nothing to the wire. This also applies to the request-target of the WebSocket client handshake. Judgment: although a request-line is not a header field, constructing a path from remote input causes request splitting (the same line-based structure as `R8-C20`). Since `REQ-PRT-08` only covers fields, we escalate to requirements to broaden its scope. (Requirements Revision 10 accepted this as `REQ-PRT-57`; this sentence is the decision for it, closing the handoff.)
4. **Apply the same rules to response parsing (client).** The HTTP/1.1 client treats prohibited characters, obs-fold, bare CR, and bare LF in responses as format errors and closes the connection. Judgment: response-side MUST rules were missing from requirements (fed back to requirements). Because the same parser core is shared, rules are not split.
5. **WebSocket handshake** uses the HTTP/1.1 core and inherits all rules above verbatim.
6. **HTTP/2** (if implemented in-house) treats RFC 9113 §8.2.1 violations as stream errors (`REQ-PRT-10`). Outbound handling matches Item 2-3.

### 5. HTTP/1.1 Client Response Length/Limits and Request Sending (Revision 1)

The gap noted in Item 2-4 ("response-side MUST rules were missing from requirements") has been resolved by adding `REQ-PRT-48`~`54` to requirements. The response parser uses the same core rules as the request parser (Item 2-4). All inbound violations (`REQ-PRT-48`~`53`) fail that response with an error and close the connection; the connection is not reused. Outbound errors (`REQ-PRT-54`) keep the connection open, because nothing was written to the wire so peer framing remains intact, matching the prohibited-character outbound error rule in Item 2-3 (C-21).

| Requirement | Decision | Error Value (`network.http1`) |
|-------------|----------|-------------------------------|
| `REQ-PRT-48` Response with both TE and CL | Response error. Do not take the option of processing via Transfer-Encoding. Judgment: choose the same rejection as the request side (`REQ-PRT-03`) to keep a single core rule | `malformed` |
| `REQ-PRT-49` Invalid CL without TE | Unrecoverable error. A valid comma-separated list whose values are all identical is accepted as that value | `malformed` |
| `REQ-PRT-50` EOF before completing CL body | Incomplete if the peer closes; timeout if the body receive stall limit (`REQ-SEC-04` row 33) is exceeded | `connection_closed_mid_message`, `timeout` |
| `REQ-PRT-51` Header syntax error | Reject (same as Item 2-4) | `malformed` |
| `REQ-PRT-52` HTTP/1.0 response containing TE | Response error due to framing violation; close the connection | `malformed` |
| `REQ-PRT-53` Response limits (`REQ-SEC-04` rows 29~34) | Enforced at core limit points (ADR-024 Item 3, `LIMIT_FAIL`) using the response-side members of `http1_limits` (ADR-023 Item 2) | `limit_exceeded`; header receive timeout is `timeout` |
| `REQ-PRT-54` Request specifying both TE and CL | Outbound error; nothing written to the wire. For the same reason as 2-3 (outbound error), do not silently strip CL | Synchronous `invalid_argument` (`invalid_field` in `details`). Connection kept open |
| `REQ-PRT-02`, `REQ-PRT-53` chunk-size (shared request/response, Revision 5, Test Plan R-27) | Overflow if `v > (max_value - d) / 16` before accumulating the next hex digit. Format error if no hex digits are present or a non-hex character appears. Both fail the message and close the connection (`tls-and-protocols.md` §8.2 L1). Leading zeros are accepted, provided the entire chunk line fits within the client chunk-line limit (fixed in Revision 6: originally bound to `REQ-SEC-04` row 28, but that row is the post-J-1 server chunk extension length and has no value). The client chunk-line limit (size digits + extensions + CRLF combined) has no row in `REQ-SEC-04`; the extension portion is row 34, which points to the valueless row 28. Therefore, no provisional default is set yet: it will be determined after measuring chunk-line lengths in responses from consumer servers (`WBS-0.18`). Adding a dedicated row to the requirements table is handed off to requirements. The test (`TST-UNIT-11`) does not rely on defaults: it explicitly configures a limit L and verifies that a line of length L (including leading zeros) is accepted, length L+1 yields `limit_exceeded`, and overflow/format errors yield `malformed` regardless of L. If the parsed value exceeds the body limit, fail with limit exceeded before writing to buffers | Overflow and format error: `malformed`. Chunk-line limit and body limit exceeded: `limit_exceeded`. Handshake requests carry no body, so the server side returns 400 on the mere presence of a body (`tls-and-protocols.md` §14 item 15) |
| `REQ-PRT-57` Request-line with CR, LF, NUL, or SP in method or request-target (Revision 4) | Outbound error; nothing written to the wire (start-line rule in 2-3). Applies to both HTTP/1.1 client and WebSocket client handshake | Synchronous `invalid_argument` (`invalid_field` in `details`). Connection kept open |

### 6. WebSocket Server Origin Allowlist (Revision 6, `REQ-PRT-30`, SC-89)

Defines the judgment rules for a server configured with an Origin allowlist (`ws_handshake`; no allowlist by default). Disallowed requests receive 403 followed by connection close (`R8-C56`).

1. **Requests without an Origin header are accepted.** Basis: `R8-C55` ("A connection attempt lacking this header field SHOULD NOT be interpreted as coming from a browser client"). The allowlist exists to prevent cross-site connections initiated through browsers, and browsers always send Origin (MUST in §4.1 of the same claim). Non-browser clients can forge Origin arbitrarily (`R8-C57`), so rejecting requests lacking the header adds no real defense (judgment). Accordingly, public documentation will state that Origin is not an authentication mechanism. No "also reject missing Origin" toggle is provided (judgment: do not create configuration options with no protective effect, `REQ-API-14`).
2. **Comparison uses the (scheme, host, port) tuple.** Both the Origin header value and allowlist entries are parsed into this tuple before comparison. Scheme and host are compared ASCII case-insensitively; port is compared numerically, filling omitted ports with the scheme's default port (`http` 80, `https` 443). Judgment: RFC 6454 serialization and comparison rules have no claim in research (R8). The above is a design judgment made prior to verification and will be verified by including the RFC 6454 origin comparison section in the scope of `PV-32` (exhaustive RFC MUST checklist). If the verification differs, this item will be updated.
3. **Unparseable values are treated as outside the allowlist.** Malformed Origin values, values containing a path, multiple Origin headers, and the value `null` all return 403. Judgment: `null` originates from an opaque/unknown origin context and cannot match any allowlisted entry. If an allowlist entry itself cannot be parsed, server creation fails with `invalid_argument`.
4. **Expected outcomes for `TST-UNIT-26`.** Missing header -> accept. Differs from allowlist entry only in scheme/host ASCII case -> accept. Explicit default port vs. omitted default port -> equal (accept). Different port or different scheme (`http` vs. `https`) -> 403. Malformed syntax, path included, two Origin headers, or `null` -> 403.

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-PRT-05` | Satisfied (2-1, 2-2) |
| `REQ-PRT-08` | Satisfied (2-3). Basis `R8-C243` has not been cross-verified (`ASM-58`) |
| `REQ-PRT-30` | Satisfied (Item 6, Revision 6). Comparison rules are a design judgment to be checked against RFC 6454 in `PV-32` |
| `REQ-PRT-57` | Satisfied (start-line rule in 2-3, table in Item 5, Revision 4). Even if the "needs verification" (`ASM-58`) check overturns the basis, this is retained as request-splitting defense (judgment) |
| `REQ-PRT-10` | Deferred (J-2). Satisfied by Item 2-6 if implemented in-house |
| `REQ-PRT-11` | Deferred (J-2). Satisfied by Item 1 if implemented in-house |
| `REQ-PRT-48`, `REQ-PRT-49`, `REQ-PRT-50`, `REQ-PRT-51`, `REQ-PRT-52`, `REQ-PRT-53`, `REQ-PRT-54` | Satisfied (Item 5, Revision 1) |
| Interoperability | Tension. Connections with legacy peers that send bare LF fail; failures surface as format errors so the root cause is diagnosable |

## Consequences (Obligations and Constraints)

1. The HTTP/1.1 core (request and response) accepts CRLF only as a line terminator. This rule is included in fuzz targets and test corpora (bare CR, bare LF, `\r\n\rX`, and obs-fold inputs).
2. The send API defines an "invalid field" error value (handed off to API design). This error does not close the connection.
3. The HTTP/2 decoder implements discard mode (when implemented in-house). If an external library is chosen, the same tests are run against that configuration.

## Cost of Reversal

Low. These are internal parser-core rules. Switching to accept bare LF is a single branch. Changing outbound errors to silent replacement is a public contract change and therefore medium cost.

## Pre-Verification

None. Checking the source wording for `ASM-58` is handled by plan verification. For HTTP/2, the GOAWAY error code will be finalized in the exhaustive MUST checklist (HTTP/2 edition of `PV-32`) when J-2 opens.

## Conditions for Re-evaluation

- When a consumer or peer system is confirmed to send bare LF.
- When the `ASM-58` check shows that the reading of `R8-C243` was incorrect (even then, Item 2-3 can be retained as response-splitting defense).
- When HTTP/2 is decided to use an external library (Item 1 is replaced by that library's behavior).

## Revision History

- **Revision 1 (2026-12-06).** Added Item 5 to close a traceability gap (detailed plan `roadmap.md` §12 item 1), covering HTTP/1.1 client requirements `REQ-PRT-48`~`54` added by requirements. Items 1~4 unchanged.
  - Clarified in the Item 5 lead paragraph that inbound violations close the connection while outbound errors (`REQ-PRT-54`) keep the connection open (aligned with Test Plan).
- **Revision 4 (2026-12-06).** Incorporated 2nd cross-verification (`reviews/v2-plan/`, resolution log `arch-sec.md`). V2-A-09: separated blank-line options in Context. V2-D-12: extended Item 2-3 to start-lines. In the same revision, accepted `REQ-PRT-57` from Requirements Revision 10 and added rows to the Item 5 table and the satisfaction table.
- **Revision 5 (2026-12-06).** Test Plan R-27: added the chunk-size overflow, format error, and limit row to the Item 5 table (error values `malformed` and `limit_exceeded` from TLS design §8.2 L1). The `REQ-PRT-57` row was already present from Revision 4 (start-line rule in 2-3, Item 5 table).
- **Revision 6 (2026-12-06).** Added Item 6 (Origin allowlist) in response to expected-value requests for Test Plan `TST-UNIT-26` (SC-89). Requests without Origin are accepted (`R8-C55`, `R8-C57`), and comparison uses the (scheme, host, port) tuple with case-insensitive scheme/host (judgment, verified in `PV-32`). Numbered sequentially as the next item under Decision.
- **Revision 7 (2026-12-06).** Re-verification (`v2-recheck-abc.md`): updated `REQ-PRT-10` and `11` in the satisfaction table to "Deferred (J-2)". Updated the chunk-size row limit in Item 5 from row 28 to "client chunk-line limit, no provisional value" and documented the pass criteria for `TST-UNIT-11`.
