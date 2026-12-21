---
doc_id: "NET-ADR-020"
doc_title: "ADR-025 Protocol Scope and Implementation Strategy: In-House, External Library, or Excluded"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-025 Protocol Scope and Implementation Strategy: In-House, External Library, or Excluded

- Status: Proposed (2026-12-06, Rev 4)
- Hard to reverse: No (decided at phased decision points). However, "exclude" is coupled with the consumer migration plan (D2, D5), so each decision outcome must be reflected in the migration guide.
- Related: `tls-and-protocols.md` Sections 2 and 10. ADR-020, ADR-021, ADR-024, ADR-026
- Inputs: `DC-11`, `DC-12`, `DC-15`, scope document D2

## Context

- Scope document D2 recommendation: build what consumers actually use first, and decide QUIC, HTTP/2, and gRPC at later decision points among "in-house, external library, or exclude". Some components marked `production` in existing docs are stubs that do not receive (`R2-C40`, `R2-C42`). Compatibility is measured against the public contract and actual consumer usage, not existing implementation quirks (Charter Section 3).
- Protocol requirements do not cover every MUST in each RFC (`ASM-52`). In-house implementations require an exhaustive MUST inventory beforehand (`REQ-PRT-01`, ADR-024 Section 6).
- Any external library must still integrate in a way that preserves loop-thread pinning, a single send queue, and no blocking calls. Libraries with their own threads or socket I/O conflict with the core design (`runtime-architecture.md` Section 15.1 item 12, ADR-024 Section 7).
- Consumer usage and legacy status are cited in the evidence cells of the table below. Requirement counts count "Mandatory" requirements in `tls-protocol-security.md` Section 2 and are a **lower bound** (`ASM-52`).

## Per-Protocol Fact Table

"Mandatory reqs" includes conditional mandatory requirements. "External candidate & fit" evaluates the four rules above (no own threads, no socket I/O, no blocking, loop-timer driven); where the survey lacks facts, it is marked "Needs verification".

| Protocol | Actual consumer usage | Legacy status | Mandatory reqs (lower bound) | In-house risk | External candidate & fit |
|----------|-----------------------|---------------|------------------------------|---------------|--------------------------|
| TLS over TCP | Yes. `common_game_server` and `pacs_system` clients pass `use_ssl` (`R4-C71`). Legacy `tcp_facade` rejects it (`R4-C72`). `pacs_bridge` uses `secure_messaging_client` (`R4-C74`). `pacs_system` uses its own Asio TLS server (`R4-C73`) | Works (`asio::ssl`, TLS 1.3 only, `R2-C35`). Verification defects: no hostname check (`R2-C79`), policy inconsistencies (`R2-C75`, `R2-C111`), suspected lifetime issue after timeout (`R2-C116`) | 30 of `REQ-TLS-01`–`36` | Engine is OpenSSL. In-house work is the integration layer (ADR-020) and policy (ADR-022). Risks are `WANT_*` and shutdown pitfalls (`R7-C115` pitfall list) | OpenSSL (mandatory dependency). Satisfies all four rules via BIO pair (ADR-020) |
| UDP (plaintext) | Yes. `common_game_server` `udp_facade` (`R4-C32`). `monitoring_system`'s legacy `udp_client` is OFF by default (`R4-C41`, `ASM-30`) | Works (in-house, `R2-C36`) | 0 (`REQ-PRT-42` is Recommended). Runtime `REQ-IO-26` | Low. Thin layer over runtime `datagram_sock` | N/A |
| HTTP/1.1 client | Yes. `messaging_system` `http_facade` (`R4-C32`), `file_trans_system` `http_client` (`R4-C97`), `monitoring_system` legacy name (`R4-C41`, OFF by default) | Works (part of 2,342-line in-house code). `https` rejected (`R2-C39`, `R2-C81`) | 0. **No client-side requirements exist** (fed back to requirements) | Medium. Response-parsing smuggling class (`R8-C153`–`C159` are request-parser cases) | Candidate parser library `llhttp`. Same CVE class recurred (`R8-C153`–`C159`). Whether it is a sans-I/O callback parser is not in the survey (Needs verification) |
| HTTP/1.1 server | Unconfirmed. No HTTP server usage row in survey table (R4 Section 3.1) | Works, with defects (`R2-C39`, `R2-C83`, `R2-C84`, suspected `R2-C112`) | 7 (`REQ-PRT-03`–`09`) | Medium–high. Parser-discrepancy CVE class (`R8-C153`–`C159`) | Same as above |
| WebSocket | Yes. `messaging_system` (client), `common_game_server` (`websocket_facade`, `R4-C32`) | Works, with defects: size limit, masking, and RSV unenforced (`R2-C85`); suspected length overflow (`R2-C114`); `wss://` runs plaintext (`R2-C81`) | 7 (`REQ-PRT-23`–`29`), +1 if `permessage-deflate` (`REQ-PRT-31`) | Medium. Small scope and concrete requirements | No candidate identified in survey |
| HTTPS, WSS | Yes. `messaging_system` HTTP `.use_ssl` (`R4-C71`) | Non-functional (`R2-C81`) | TLS reqs + `REQ-PRT-29`, `REQ-SEC-01` | Low. Layered over the TLS transform layer | N/A |
| HTTP/2 | None. No HTTP/2 usage in consumer table (R4 Section 3.1) | 4,013 lines in-house. Advertised limits unenforced (`R2-C86`), suspected unbounded body buffering (`R2-C117`), `h2c` plaintext path (`R2-C40`) | 13 (`REQ-PRT-10`–`22`) + most of RFC 9113 §3, §7, §9 and RFC 7541 unsurveyed (`REQ-PRT-01`) | High. 8 DoS CVEs in 2019 (`R8-C47a`–`C47h`), Rapid Reset (`R8-C40`–`C43`), and CONTINUATION flood (`R8-C45a`–`C45j`) are all implementation-defect classes | `nghttp2`. Fixed minimum versions exist (`R8-C45b`, `R8-C150`, `R8-C151`). Fit with the four rules not in survey (Needs verification, `PV-30`) |
| gRPC | None. `common_game_server` disables the official gRPC build (`R4-C25`) | In-house server is a non-receiving stub (`R2-C40`, `R2-C42`). Official wrapper listens with `InsecureServerCredentials` (`R2-C40`) | 2 (`REQ-PRT-43`, `44`) + all of HTTP/2 | High (layered on HTTP/2) | Official `grpc++`. Must override unlimited defaults (`R8-C116`). Fit with the four rules not in survey (Needs verification). Judgment: a library with its own server runtime would have to run outside the core design |
| QUIC | `file_trans_system` only, OFF by default (`R4-C74`, `ASM-30`) | Two connection implementations coexist (8,642 lines, `R2-C41`). No certificate verification (`R2-C80`), no address validation or amplification limit (`R2-C93`) | 11 (`REQ-TLS-43`, `REQ-PRT-32`–`41`) + RFC 9000 §15–§20 and RFC 9002 unsurveyed | Very high. Implementation CVE classes recurred across multiple implementations (`R8-C90`–`C95`) | OpenSSL QUIC (client 3.2+, server 3.5+, `R7-C89`). Without thread-assisted mode, app must call `SSL_handle_events` periodically (`R7-C91`); next-timeout query exists (`R7-C94`). Whether it runs over a datagram BIO without sockets is not in survey (Needs verification, `PV-29`). OpenSSL QUIC security fixes recurred across 4.0.x–4.1.1 (`R7-C88`). Other implementations (`quiche`, `LSQUIC`, etc.) were surveyed only for CVEs (`R8-C93`–`C95`) |
| DTLS | None. No secure UDP usage in consumer table | Experimental. No cookie exchange (`R2-C37`, `R2-C94`) | 6 (`REQ-TLS-37`–`42`) + assumption that OpenSSL satisfies record-layer MUSTs (`ASM-50`) | Medium. Engine is OpenSSL; cookie integrity is app responsibility (`R7-C93`) | OpenSSL. 1.2 via `DTLSv1_listen` (`R7-C92`), 1.3 via 4.1+ `SSL_new_listener` (`R7-C126`). Known listener issue in 4.1.0 (`R7-C87`, `ASM-51`) |
| h2c | None | Plaintext start path in HTTP/2 server (`R2-C40`) | `REQ-SEC-02` | - | - |
| Compression (gzip/deflate, LZ4) | Unconfirmed. Legacy gzip/deflate is used for response compression; no decompression call path exists (`R2-C87`, `R2-C39`) | Decompression has no output cap (`R2-C87`) | 2 (`REQ-PRT-46`, `47`) | Compression algorithms are never implemented in-house | `zlib`, `LZ4` libraries. Buffer-to-buffer API not recorded in survey (Needs verification). For LZ4, `LZ4_decompress_fast` is forbidden (`R8-C141`) |
| Reliable UDP (experimental) | None | Experimental (`R2-C36`) | 0 | - | - |

## Options

Four options per protocol:
- (a) In-house implementation: built with ADR-024 sans-I/O core and adapter. Exhaustive MUST inventory required beforehand (`REQ-PRT-01`).
- (b) External library: pre-verified against ADR-024 Section 7's four rules, with configuration requirements like `REQ-PRT-22` and `REQ-PRT-44`, plus ongoing security advisory tracking.
- (c) Exclude from scope: not provided by the new module. Consumers needing it stay on legacy `network_system` during parallel operation or migrate to another library (migration plan).
- (d) Defer: undecided until the decision point.

### Parser alternatives comparison for this phase (Rev 3, Charter Section 6.2)

| Target | (a) In-house | (b) External parser | Evidence and open items |
|--------|--------------|---------------------|-------------------------|
| HTTP/1.1 request/response parser | Sans-I/O core (ADR-024). Builds rejection rules (ADR-026) in from the start. Requires MUST inventory (`PV-32`) and fuzz targets | `llhttp`. Seven CVEs caused smuggling via parser discrepancies (TE handling, CRLF delimiters, multi-line TE, chunk extensions, CR-only header delimiter, `\r\n\rX` termination; `R8-C153`–`C159`). All have fixed versions | `llhttp`'s I/O model (callback parser, internal buffers/threads), fit with ADR-024 Section 7's four rules, and strict-mode options are not in the survey. Verification task is `WBS-0.84`. Judgment: CVE history also means an in-house parser can hit the same bug classes, so CVE count alone does not decide it. Option (a) is chosen now for the reason in Section 1's table: the scope of aligning rejection rules against a lenient external parser's options. Revisit if `WBS-0.84` shows strict mode achieves the same rules and satisfies the four rules |
| WebSocket frame codec | Sans-I/O core (ADR-024 Section 2-1) | No candidate in survey | Neither external candidate survey nor verification task exists. Judgment: frame-header validation consists of a handful of `REQ-PRT-24` rules, and legacy defects were missing inbound checks (including suspected issues, static inference, `R2-C85`, `R2-C114`). Add a task to the detailed plan if external-alternative research is needed |
| `http-parser` | - | CVEs under this name were not verified (R8 limitation note) | Excluded from comparison |

## Decision

### 1. Decided now

| Protocol | Decision | Rationale |
|----------|----------|-----------|
| TLS over TCP | (b)+(a): OpenSSL engine, in-house integration layer and policy (ADR-020, ADR-022) | Used by consumers (`R4-C71`, `R4-C74`). Implementing a TLS engine in-house is not an option |
| UDP (plaintext) | (a) Thin layer over runtime | Used by consumers. No mandatory protocol requirements |
| HTTP/1.1 parser (request & response) | (a) Sans-I/O core | Shared by WebSocket handshake and HTTP client. Judgment: writing a strict core in-house is narrower in scope than reconciling rejection-oriented requirements (`REQ-PRT-03`, `REQ-PRT-05`, ADR-026) with a lenient external parser's options. Because `llhttp`'s I/O model was not surveyed, the comparison is incomplete and will be revisited with `PV-32`'s MUST inventory |
| HTTP/1.1 client | (a) | Used by consumers (`R4-C32`, `R4-C97`). HTTPS runs over the TLS transform layer |
| WebSocket client & server | (a) Rewrite (legacy code kept only as regression-test candidate) | Used by two consumers. Legacy defects span inbound defenses broadly (`R2-C85`, `R2-C114`; static inference, `R2-C114` suspected) |
| WSS, HTTPS | (a) TLS transform layer + cores above | `REQ-SEC-01`, `REQ-PRT-29` |
| h2c | (c) Exclude | No consumers. `REQ-SEC-02`. Even if HTTP/2 is added later, h2c is not (`DC-15`) |
| Reliable UDP | (c) Exclude | No consumers; experimental |
| `permessage-deflate` | (d) At J-1 | Consumer usage unsurveyed. If included, triggers `REQ-PRT-31` and `REQ-PRT-46` |

### 2. Decided at decision points
For each decision point, list what is evaluated and the default conclusion ("default conclusion" = outcome if no new evidence emerges).

#### J-1: HTTP/1.1 server and compression (triggered in Stage 1 and Stage 2 below)
- (Rev 4 addendum) Revised heading. The original heading ("End of first phase (after runtime, TLS, HTTP/1.1 client, and WebSocket pass tests)") could be misread as when J-1 opens (V2-B-06). J-1 opens at Stage 1. "First phase" below refers to the state where runtime, TLS, HTTP/1.1 client, and WebSocket have passed tests, and applies only to Stage 2 evaluation—do not conflate it with "Phase 1" of the roadmap or WBS phase numbers.
- (Rev 4, decision J7, V2-B-06, V2-E-21) Split the trigger into two stages. This is the authoritative criterion followed by the roadmap and WBS:
  - Stage 1 (always opens): opens as soon as consumer usage corpus results (`PV-42`) arrive. If no usage is found, close immediately with the default conclusion (c) exclude without waiting for the first phase to finish.
  - Stage 2 (only if usage exists): decide after the "first phase" (runtime, TLS, HTTP/1.1 client, and WebSocket passing tests; not a detailed-plan phase number) completes and `PV-32`'s server-side MUST count is available. Rationale: allows benchmarking in-house implementation cost against the actual cost of the client core.
- Targets: HTTP/1.1 server component, HTTP compression (gzip/deflate), `permessage-deflate`, LZ4.
- Evaluated: (1) whether any consumer in the usage corpus compilation (`REQ-API-01`) calls HTTP server or compression APIs; (2) confirmation from consumer owners; (3) count of additional server-side MUSTs in `PV-32`'s RFC 9110/9112 inventory.
- Default conclusion: if unused, (c) exclude. If used, (a) for HTTP server and (b) `zlib`/`LZ4` for compression with output caps (`REQ-PRT-46`) and without `LZ4_decompress_fast` (`REQ-PRT-47`).

#### J-2: HTTP/2 and gRPC
- Trigger: confirmed consumer requirement for HTTP/2 or gRPC. Does not open without a trigger.
- Evaluated: (1) requesting consumer and role (client vs. server); (2) `PV-30`: whether `nghttp2` satisfies the four rules and passes `REQ-PRT-11`, `15`, `18`, and `19` tests via limit settings (`REQ-PRT-22`); (3) size of RFC 9113 and 7541 exhaustive MUST inventories; (4) recent security advisories for the library.
- Default conclusion: if no consumer demand, (c) exclude. If demanded, evaluate (b) `nghttp2` first and consider (a) only if `PV-30` fails. Rationale: known HTTP/2 attacks are all implementation-defect classes (`R8-C40`–`C47h`) and a fixed external implementation exists (`R8-C45b`). gRPC is decided the same way after HTTP/2; the legacy in-house gRPC server stub is not ported.

#### J-3: QUIC
- Trigger: verification of `ASM-30`—whether any `file_trans_system` deployment enables QUIC.
- (Rev 4, decision J7, V2-B-07, V2-E-02) **If confirmed that no QUIC deployment exists, J-3 closes as excluded without running the `PV-29` prototype.** `ASM-30` verification always runs. If no deployment exists, close immediately with default conclusion (c) exclude and skip `PV-29` (OpenSSL QUIC prototype). `PV-29` is a conditional pre-verification run only when a deployment exists. Consequently, if no deployment exists, J-3 does not block archiving the legacy repository (`REQ-MIG-17`).
- Evaluated: (1) whether a deployment exists and why it relies on QUIC; (2) `PV-29`: whether OpenSSL QUIC runs over a datagram BIO without sockets, whether `SSL_handle_events` can be driven by loop timers without its own threads (`R7-C91`, `R7-C94`), and whether server-side address validation and amplification limits (`REQ-PRT-32`–`34`) can be enabled via configuration; (3) OpenSSL QUIC security fix history (`R7-C88`).
- Default conclusion: if no deployment, (c) exclude and document in the migration guide (`file_trans_system` uses the TCP path). If a deployment exists, (b) OpenSSL QUIC if `PV-29` passes; if it fails, (d) defer and keep that consumer on the legacy module during parallel operation. Option (a) in-house is not a default conclusion. Rationale: the lower bound alone is 11 mandatory requirements, several RFC 9000 sections are unsurveyed, and the legacy in-house implementation reached 8,642 lines while missing core defenses (certificate verification, address validation) (`R2-C41`, `R2-C80`, `R2-C93`). Choosing (a) anyway requires first verifying the third-party QUIC TLS API assumption (`ASM-56`).

#### J-4: DTLS
- Trigger: confirmed consumer requirement for DTLS.
- Evaluated: (1) requesting consumer; (2) `PV-28`: `ASM-50` (whether OpenSSL satisfies record-layer MUSTs) and cookie generation/verification (`REQ-TLS-38`); (3) if DTLS 1.3 is needed, OpenSSL 4.1 floor and `ASM-51`.
- Default conclusion: if no demand, (c) exclude. If demanded, (b) implement DTLS 1.2 on OpenSSL with `DTLSv1_listen` + application cookies (server secret key + client address, `REQ-TLS-38`), and enable DTLS 1.3 separately on OpenSSL 4.1+ via `SSL_new_listener` (`REQ-TLS-40`).

### 3. Handling out-of-scope protocols
- Excluded protocols have no public API in the new module. No "defined but non-functional" entry points are left behind (`REQ-SEC-08`, `REQ-API-14`).
- The exclusion list and rationales are documented in the migration guide and in the "Unsupported features" section of public documentation (`REQ-MIG-07` candidate).
- Decision-point outcomes are recorded as new ADRs (ADR-028 onward) rather than editing this ADR. Even closing with the default conclusion is recorded in a short new ADR (Rev 4, V2-E-20). Task completion requires "a new ADR exists".
- **(Rev 2: API compatibility design T-11) Accepted with modification.**
  - Facades and classes for QUIC, HTTP/2, gRPC, and DTLS are S3 (not defined) and documented as "no equivalent" in the guide. `file_trans_system`'s QUIC path is OFF by default (`ASM-30`).
  - (Revised in Rev 3) `http_facade::create_server`, HTTP/WebSocket compression, and QUIC classes/facades are at ADR-040's "pre-decision" tier: undefined in the first release (compile error if used), and added additively in a minor release if decided "include". Same effect as the first sentence above.
  - Initial Rev 2 left `create_server` as S1 returning `operation_not_supported` until J-1; withdrawn when ADR-040 Rev 1 introduced the "pre-decision" tier.
  - Consumers using pre-decision elements remain on the legacy module until the decision (`api-compatibility.md` Section 4.5). Thus J-1 and J-3 decisions are prerequisites for archiving the legacy repository (`REQ-MIG-17`).
  - Added to J-1 trigger: confirmation in the corpus (`PV-42`) that a consumer calls `http_facade::create_server` or compression APIs.
  - Added to J-3 trigger: confirmation of a `file_trans_system` deployment with QUIC enabled (`ASM-30`).

Rationale:
- Only protocols with survey-confirmed consumer usage are decided now. HTTP/2, gRPC, and DTLS have no consumer usage, and QUIC has only one default-OFF path. Keeping large protocols out of scope without evidence follows D2's recommendation and Charter Section 6's conservative posture.
- Setting decision-point default conclusions to "exclude" or "external library" reflects that in-house MUST scopes are unsurveyed (`ASM-52`) and the same implementation-defect classes recurred across multiple implementations (`R8-C40`–`C47h`, `R8-C90`–`C95`).

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-PRT-01` | Satisfied (pre-implementation inventory required for in-house implementations HTTP/1.1 and WebSocket per ADR-024 Section 6, `PV-32`) |
| Conditional requirements in Sections 2.10–2.15 | Decision Point (only protocols enabled in Section 1—HTTP/1.1 and WebSocket—are required in this phase; the rest are enabled at decision points) |
| `REQ-PRT-22`, `REQ-PRT-44` | Deferred (J-2; applies if an external library is chosen) |
| `REQ-SEC-02` (h2c) | Satisfied (excluded) |
| `REQ-SEC-08` | Satisfied (no entry points provided for excluded protocols) |
| `REQ-TLS-19` matrix | Decision Point (transports in this phase are TCP TLS, HTTPS, and WSS only; the DTLS, QUIC, and HTTP/2 columns follow their decision points) |
| HTTP/1.1 client | Tension (used by consumers, but no client-side requirements exist; fed back to requirements) |
| Consumer compatibility | Tension (migration targets for `file_trans_system`'s QUIC and `monitoring_system`'s legacy `http_client`/`udp_client` depend on the answer to `ASM-30`) |

## Consequences (Obligations and Constraints)

1. Detailed-plan phasing: the first phase covers TLS over TCP, UDP, HTTP/1.1 parser and client, WebSocket, and HTTPS/WSS. J-1–J-4 are decision-point work items.
2. In-house cores (HTTP/1.1, WebSocket) must have the three ADR-024 Section 6 documents before implementation starts.
3. Whenever an external library is chosen, pin its minimum version in build configuration (`REQ-PRT-22`) and add security-advisory tracking to the security plan.
4. Public API design does not create facades for excluded protocols (HTTP/2, gRPC, QUIC, DTLS) in the new module; they are added only if admitted at a decision point.

## Cost of Reversal

Low–medium. Decision-point choices are revisited per phase. Changing "exclude" to "include" costs the implementation effort of that protocol itself. By not exposing APIs for excluded protocols up front, no published API ever needs to be withdrawn.

## Pre-Verification

- `PV-28` DTLS (only if J-4 opens), `PV-29` QUIC library fit (only if J-3 opens), `PV-30` HTTP/2 library fit (only if J-2 opens), `PV-32` exhaustive MUST inventory (first phase). Details in `tls-and-protocols.md` Section 12.

## Conditions for Revisit

- When `ASM-30` is answered (J-3).
- If consumers newly require HTTP/2, gRPC, or DTLS.
- If `PV-32` reveals so many missing MUSTs in HTTP/1.1 or WebSocket that the in-house decision is called into question.
- If a security advisory for an external library warrants reconsidering its selection.

## Revision History

- **Rev 2 (2026-12-06).** Decided API compatibility design T-11 (`api-compatibility.md` Section 14) and appended a block to Section 3. Decisions in Sections 1 and 2 unchanged. Compatibility entry point for the pre-decision HTTP server returned `operation_not_supported`.
- **Rev 3 (2026-12-06).** Aligned Section 3's handling of `http_facade::create_server` with ADR-040 Rev 1's "pre-decision" tier ("absent in first release") and added triggers for J-1 and J-3.
- **Rev 3 addendum (2026-12-06).** Added the Charter Section 6.2 alternatives comparison at the end of the Options section. Documented `llhttp` using surveyed CVE facts and delegated its I/O model and four-rule fit to `WBS-0.84`. No survey or task exists for external WebSocket codec alternatives.
- **Rev 4 (2026-12-06).** Incorporated 2nd cross-review (`reviews/v2-plan/`, disposition log `arch-sec.md`). Decision J7: split J-1 trigger into two stages and allowed J-3 to close without a prototype if no deployment exists (V2-B-06, V2-B-07, V2-E-02, V2-E-21). V2-E-20: header revision number and outcome-recording rule. V2-A-06: "suspected" qualifiers. V2-C-03: marked conditional row in satisfaction table as Deferred. Rev 4 addendum: changed J-1 heading to "HTTP/1.1 server and compression" so it is not misread as an opening trigger, and clarified "first phase". Bolded "If confirmed that no QUIC deployment exists, J-3 closes as excluded without running the `PV-29` prototype" at the top of J-3 (migration plan R-21, decision J7). Handed off to the detailed plan the discrepancy with roadmap Section 2.8 table entries ("after Phase 1 tests pass" for J-1, "deployment with QUIC enabled exists" for J-3).
