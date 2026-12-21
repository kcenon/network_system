---
doc_id: "NET-ADR-017"
doc_title: "ADR-022 TLS Policy and Secure Defaults: Minimum Version, Verification, Session Resumption, Revocation Checking, and Plaintext Handling"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-022 TLS Policy and Secure Defaults: Minimum Version, Verification, Session Resumption, Revocation Checking, and Plaintext Handling

- Status: Proposed (2026-12-06, Revision 4)
- Hard to reverse: Policy structure and defaults: No. **Item 8 (plaintext handling): Yes (public API).** Finalize jointly with the API compatibility design (`DC-08`); pre-verification: `PV-23`, `PV-24`, `PV-26`
- Related: `tls-and-protocols.md` §6. ADR-020, ADR-021, ADR-023, ADR-027
- Inputs: `DC-03`, `DC-05`, `DC-06`, `DC-08`

## Context

- Existing TLS policies differ by transport: TLS 1.3-only, TLS 1.2-only, and unset minimum version are mixed (`R2-C75`, static inference), and the same `verify_peer=true` requires a client certificate on TCP but only requests one on DTLS (`R2-C111`, medium confidence). `min_version`, `cipher_list`, and `handshake_timeout_ms` on the TLS config struct are read only in tests (`R2-C77`). The QUIC client does not verify certificates (`R2-C80`). Hostname verification is absent and SNI is set on only some paths (`R2-C79`). `wss://` silently connects in plaintext and `secure_ws_*` are aliases of plaintext classes (`R2-C81`, `R2-C109`). Plaintext is the default (`R2-C82`).
- OpenSSL's client default is `SSL_VERIFY_NONE`, continuing the handshake regardless of verification outcome (`R7-C55`). When no certificate is presented, the verification result is `X509_V_OK` (`R7-C57`, `R7-C134`). If the expected host is empty, hostname verification is skipped (`R7-C59`). Research attributes these failures to confusing API design (`R7-C114`).
- Versions: RFC 9325 forbids negotiating SSL 2.0/3.0, TLS 1.0/1.1, and DTLS 1.0, requires supporting TLS 1.2 (MUST), and requires preferring TLS 1.3 when implemented (MUST) (`R7-C69`, `R7-C128`). RFC 9852 states that new protocols using TLS must default to TLS 1.3, with 1.2 allowed only as a non-default option (`R7-C70`). Existing `secure_messaging_*` allows only TLS 1.3 (`R2-C35`). One consumer passes `tls_version = "TLSv1.3"` (`R4-C71`).
- Cipher suites: RFC 10015 forbids static RSA, non-ephemeral FFDH, and FFDHE in TLS 1.2 (MUST NOT) (`R7-C70`). Mozilla Intermediate permits only ECDHE + AEAD suites (`R7-C79`). Security level 2 blocks RSA/DH keys under 2048 bits and compression (`R7-C77`).
- Session resumption: OpenSSL servers issue 2 stateless tickets by default (`R7-C41`, `R7-C131`). The default ticket-key lifetime and rotation without a callback are undocumented (`R7-C131`, `ASM-44`). RFC 9325 requires periodic rotation, destruction, and bounded lifetime for ticket keys (MUST) (`R7-C76`). Clients must not reuse tickets older than 7 days (`REQ-TLS-35`). 0-RTT should be avoided unless specified by the application protocol (`R7-C74`, `R8-C88`). OpenSSL servers reject early data by default (`R7-C136`).
- Revocation checking: RFC 9325 requires implementing a strategy to distrust revoked certificates (MUST). OCSP stapling is ineffective against active attackers (`R7-C67`), and stapling callbacks are not invoked on resumed handshakes (`R7-C65`). CRL checking fails when a matching CRL is unavailable (`R7-C66`).
- Trust anchors: Linux and similar platforms use default paths and environment variables (`R7-C62`), Windows has `org.openssl.winstore` since 3.2 (`R7-C63`), and macOS is unverified (`ASM-47`). Loading succeeds even if the default path does not exist (`R7-C132`).
- Mutating an `SSL_CTX` after creating `SSL` objects from it is unsafe (`R7-C47`).
- Requirements: `REQ-TLS-08`, `REQ-TLS-15`–`REQ-TLS-29`, `REQ-TLS-34`–`REQ-TLS-36`, `REQ-SEC-01`, `REQ-SEC-02`, `REQ-SEC-06`, `REQ-API-14`.

## Options

### Where Policy Is Translated
- (A) A single "policy compiler" translates policy values into OpenSSL configuration, and transports receive only the compiled artifact (an immutable TLS context).
- (B) Each transport configures its own `SSL_CTX` (existing pattern). Forces proving `REQ-TLS-19` separately per transport and caused the existing defect (`R2-C111`). Rejected.
- (C) Delegate to an external policy library or system policy (`openssl.cnf`). System configuration can alter supported versions (`R7-C78`, `ASM-49`), causing library default guarantees to vary by deployment environment. Rejected (precedence against system config is verified in `PV-24`).

### Default Minimum Version (`DC-03`)
- (a) Default 1.2 across all transports, preferring 1.3.
- (b) Default 1.3 across all transports, with 1.2 as a non-default opt-in.
- (c) Defined per transport group (profile): 1.3 for this library's native messaging framing; 1.2+ preferring 1.3 for standard application protocols (HTTPS, WSS); 1.2+ for DTLS; 1.3 for QUIC.

### Session Resumption (`DC-05`)
- (a) Disable ticket issuance (0 tickets and `SSL_OP_NO_TICKET`, `R7-C41`, `R7-C131`).
- (b) Stateless tickets with library-managed key rotation via a key callback.
- (c) Server-side session cache.

### Revocation Checking (`DC-06`)
- (a) Default off, opt-in via configuration. (b) Soft-fail OCSP stapling. (c) Hard-fail OCSP stapling. (d) CRL.

### Plaintext Handling (`DC-08`)
- (a) Keep plaintext as default. (b) Require transport security as a mandatory parameter. (c) Default to TLS, with named opt-in for plaintext.

## Decision

### 1. Single Policy Compiler (Option (A))

![ADR-022 Single Policy Compiler Architecture](../../assets/diagrams/adr-022-policy-compiler.svg)

- Only the policy compiler calls `SSL_CTX_set_verify`, `SSL_CTX_set_min_proto_version`, `SSL_CTX_set_options`, cipher/security-level setters, and trust-anchor loaders (audit check). Transport code receives a context, creates an `SSL` object, and sets only per-connection values (expected hostname, SNI).
- Contexts are immutable after creation. Rotating certificates or trust anchors creates a new context for new connections (`REQ-TLS-08`, `R7-C47`); in-flight connections hold the old context via shared ownership.
- Contexts expose an "applied-settings summary" (verify mode bits, min/max version, option bits, security level, cipher string, trust-anchor count) for testing. Tests verify this summary against an expected table across the policy-value × role × transport matrix (inspection component of `REQ-TLS-19`).
- The mapping between policy value names and OpenSSL settings is the single table below, with no transport-specific overrides. If a transport does not support a given value (e.g., TLS 1.2 on QUIC), the compiler returns an error rather than silently substituting another value.

| Policy Value | Role | OpenSSL Configuration | Evidence |
|--------------|------|-----------------------|----------|
| `server_auth = verify` (default) | Client | `SSL_VERIFY_PEER`, load trust anchors, set expected host/IP per connection, verify peer certificate presence post-handshake | `R7-C55`, `R7-C56`, `R7-C59`, `R7-C134` |
| `server_auth = insecure_no_verification` | Client | `SSL_VERIFY_NONE`; constructible only via a dedicated explicitly named factory function | `REQ-TLS-20` |
| `client_auth = none` (default) | Server | `SSL_VERIFY_NONE` | `R7-C56` |
| `client_auth = optional` | Server | `SSL_VERIFY_PEER \| SSL_VERIFY_CLIENT_ONCE`; result API reports "no peer certificate" | `R7-C56`, `REQ-TLS-18` |
| `client_auth = required` | Server | Above + `SSL_VERIFY_FAIL_IF_NO_PEER_CERT` | `R7-C56` |
| `min_version = tls1_2 / tls1_3` | Both | `SSL_CTX_set_min_proto_version` (mapped to `dtls1_2 / dtls1_3` for DTLS) | `R7-C78` |

- (Revision 4, V2-D-14) Server client authentication is controlled solely by `client_auth`. Existing defects `R2-C78` (DTLS server always `VERIFY_NONE`) and `R2-C111` are prevented by this field. A client without a certificate connecting to a server with `client_auth = required` must fail the handshake; this case is covered by a test (handed off to Security Plan SC-41 tests). DTLS follows J-4 (ADR-025).
- The new policy has no single `bool` like `verify_peer` overloaded for both client verification and server client authentication. Judgment: defect `R2-C111` arose from one name carrying different meanings by role.

### 2. Fixed Settings Applied to Every Context
Set explicitly rather than relying on defaults (ADR-021 Item 4):
- Block SSL 2.0/3.0, TLS 1.0/1.1, and DTLS 1.0 via minimum version (`REQ-TLS-23`, `R7-C69`, `R7-C128`). Policy values cannot express versions below 1.2.
- TLS 1.2 cipher suites are restricted to ECDHE + AEAD only (Mozilla Intermediate list, `R7-C79`), excluding static RSA, FFDH, and FFDHE (`REQ-TLS-25`, `R7-C70`). TLS 1.3 uses its three standard suites (`R7-C79`). Users cannot supply raw cipher strings. Judgment: raw strings could re-enable ciphers forbidden by `REQ-TLS-25`. The compatibility path accepting the legacy `cipher_list` field returns a construction error for any non-empty value (`REQ-API-14`).
- Security level 2 (`REQ-TLS-29`, `R7-C77`), `SSL_OP_NO_COMPRESSION` (`REQ-TLS-28`, `R7-C72`), and `SSL_OP_NO_RENEGOTIATION` (`REQ-TLS-27`, `R7-C44`).
- Clients permitting TLS 1.2 clear `SSL_OP_LEGACY_SERVER_CONNECT` (`REQ-TLS-26`, `R7-C129`, `ASM-45`). `renegotiation_info` and `extended_master_secret` are assumed supported by OpenSSL and verified by `REQ-TLS-26` tests.
- Key-exchange groups use version defaults (ADR-021 Item 6).

### 3. Default Minimum Version: Single Profile Table (Option (c))

| Profile | Used By | Default Minimum | How to Allow 1.2 | Evidence |
|---------|---------|-----------------|------------------|----------|
| `messaging` | Native TCP TLS framing (both ends use this library) | TLS 1.3 | Explicit policy value only | `R7-C70` (judgment: treated as a new protocol), `R2-C35` (existing is 1.3-only), `R4-C71` |
| `standard` | HTTPS, WSS, HTTP/2 (after decision point) | TLS 1.2, preferring 1.3 | Default | `R7-C69`; existing standard protocols talking to arbitrary servers |
| `datagram` | DTLS (after decision point) | DTLS 1.2 (1.3 only on OpenSSL 4.1+ listener path) | Default | `R7-C128`, `R7-C126`, ADR-021 |
| `quic` | QUIC (after decision point) | TLS 1.3 fixed | Not allowed | `R7-C69`, `R7-C90` |

- Profiles serve only as the source of defaults. Every context holds an explicit version value, and identical values produce identical configuration (table in Item 1), so there is no conflict with `REQ-TLS-19`.
- When both 1.3 and 1.2 are available, 1.3 is negotiated (`REQ-TLS-24`), satisfied by not capping OpenSSL's maximum version (verified by tests).

### 4. Verification Defaults
- By default, clients perform chain verification, hostname or IP matching, and peer certificate presence checks (`REQ-TLS-15`, `REQ-TLS-16`, `REQ-TLS-18`). If the expected name is empty, the connection is rejected with an error before starting (`R7-C59`).
- Send SNI when connecting by hostname; do not send SNI for IP literals (`REQ-TLS-17`, `R7-C60`).
- Expected-name setter functions vary by OpenSSL version (ADR-021 Item 2).
- Default trust anchors are defined in a single platform table: OpenSSL default paths on Linux and other file-based platforms (`R7-C62`), `org.openssl.winstore` on Windows (`R7-C63`), and macOS determined by `PV-26` (`ASM-47`). If 0 anchors are loaded, context creation returns a "no trust anchors" error (`REQ-TLS-21`). How to count loaded anchors on file-based platforms is not in the research baseline and is established by `PV-26`.
  - (Revision 4, V2-A-02) The Windows default store `org.openssl.winstore` cannot be enumerated (`R7-C63`: "It is not possible to enumerate all available certificates in the store"), so there is currently no way to check anchor count on the Windows default path. (The initial Revision 4 sentence stating "`REQ-TLS-21` is undecided on the Windows default path... fed back to requirements as a Windows exception" was superseded by the decision immediately below: the Windows system store is an exception to `REQ-TLS-21`.)
  - (Revision 4, `REQ-TLS-21` Requirement Revision 10) The requirement narrowed its scope to "stores whose anchors can be counted". Decision: record the Windows system store (`org.openssl.winstore`) as an exception to `REQ-TLS-21` with no surrogate heuristic. Judgment: this store supports only lookup by name (`R7-C63`: "OSSL_STORE_SEARCH_by_name(3) ... this must be used"). Probing a few well-known root names would force this module to hardcode a root list that goes stale as roots rotate, and the absence of those names does not mean the store is empty. False errors blocking healthy Windows clients are costly, while an empty store fails closed during verification (requirement rationale). Public documentation states: "Zero trust anchors are not detected at creation time for the Windows system store." If the application supplies a CA file or directory, that store is countable and is checked. The earlier feedback to requirements was closed by Requirement Revision 10.
  - (Revision 4, V2-A-02) According to the same claim, this `OSSL_STORE` implementation does not enforce EKU overrides, name constraints, or expiration overrides attached to certificates in the Windows store ("Such constraints are not checked by this OSSL_STORE implementation"), so roots restricted by the OS are trusted more broadly by this library. Judgment: keep `winstore` as the Windows default anyway. The alternative ("applications must always supply a CA bundle") imposes a configuration burden on most consumers, and app-supplied bundles lack those OS constraint annotations as well. Raise this condition as a risk (handed off to the security plan) and document it publicly; revisit triggers are added under "Conditions to Revisit" below.
- Disabling verification is possible only via a dedicated explicitly named factory function (`REQ-TLS-20`). Every connection created with that context emits one warning log and increments an observability counter (subject to ADR-012 rate limiting).

### 5. Session Resumption and 0-RTT: Default Off (Option (a))
- Servers issue no tickets by default: set ticket count to 0 and enable `SSL_OP_NO_TICKET` (`R7-C41`, `R7-C131`). Judgment: because default key rotation without a callback is unverified (`ASM-44`), default behavior cannot be claimed to satisfy `REQ-TLS-34`.
- To enable server tickets, the policy must include a "ticket key rotation" configuration. The library installs a ticket-key callback and enforces the rotation period using the injected clock (ADR-007). Provisional default rotation period is 7 days (RFC example, `R7-C76`) with ticket lifetime set to half that period (same claim). Retired keys are wiped with `OPENSSL_cleanse` (ADR-027), and key material is generated via `crypto_random` (ADR-027).
- Clients do not cache sessions by default. When enabled by the application, tickets older than 7 days since issuance are discarded (`REQ-TLS-35`), measured with the injected clock.
- 0-RTT is disabled: servers do not set `max_early_data` (default reject, `R7-C136`), and clients do not send early data (`REQ-TLS-36`). No enablement option is provided at this stage. Judgment: this library defines no replay-safe application protocol (`R7-C74`).

### 5-1. Wiring Ticket Timestamps to the Injected Clock When Resumption Is Enabled (Revision 3, Test Plan R-4)

This specifies "using the injected clock" from Item 5. Because resumption is off by default, the mechanism is limited to two hooks active only when enabled:

- **Server (`REQ-TLS-34`): the library manages keys via the ticket-key callback.**
  - Each context keeps a key ring of `(key_name, key_material [secret_bytes], created_at)`, where `created_at` comes from the injected clock (ADR-007).
  - On encrypt: if the active key's age is at least the rotation period, generate a new key with `crypto_random` and use it.
  - (Revision 4, aligned with ADR-048 Item 1-1) If `crypto_random` fails, omit issuing a ticket for this handshake; do not fail the connection, and complete a full handshake instead. Emit no error notification—record one warning log and one counter increment. Never keep reusing a stale key. Judgment: resumption is optional, so omitting a ticket preserves connection security, whereas reusing a stale key violates the rotation MUST in `R7-C76`. The callback return value signaling "no ticket" is absent from research claims and is verified in `PV-35`. Because this is a third path ("no notification, log and counter only") not in ADR-048 Item 1-1.4's table (synchronous vs. async WebSocket), hand it off to ADR-048.
  - On decrypt: if the key name is unknown or its age is at least `rotation_period + ticket_lifetime`, return "unknown key", triggering a full handshake. Keys past that age are wiped (`OPENSSL_cleanse`) both here and on a loop timer.
  - Ticket lifetime is half the rotation period; the same value is passed to OpenSSL's session timeout.
- **Client (`REQ-TLS-35`): the library records issuance timestamps itself.**
  - The client context owns a session store. When the new-session callback fires, record the timestamp from the injected clock alongside the session.
  - Before resuming, check `now - received_at`. If it exceeds `min(7 days, server_lifetime_hint)`, discard the session and perform a full handshake.
- **Testing.** Advance the injected clock:
  - Server: presenting a ticket encrypted with an old key after the rotation period results in a full handshake.
  - Client: after 7 days, resumption is not attempted.
  - In production, the injected clock is the real clock.
- Judgment: OpenSSL also checks session timestamps against its real clock. In tests, negligible real time elapses, so OpenSSL's check does not fire and our check governs. In production, both checks run on the same clock and the stricter one wins.
- Exact callback names, return-value semantics (in particular whether "unknown key" falls back to a full handshake rather than failing), and when the new-session callback fires for post-handshake TLS 1.3 tickets are not in the research baseline and are verified in `PV-35`.
  - Decision-changing outcome: if callbacks cannot enforce these checks, do not wire the injected clock; instead verify `REQ-TLS-34` and `REQ-TLS-35` using short-period real-time tests (the alternative in the requirement's verification clause).

### 6. Revocation Checking: Default Off, Opt-In via Configuration (Option (a))
- Policy includes a `revocation` setting: `none` (default), `crl(list, hard_fail)`, or `ocsp_stapling(soft_fail | hard_fail)`. Providing at least one opt-in mechanism satisfies `REQ-TLS-22`.
- Judgment: hard-fail by default would block all connections in most deployments that lack CRLs or staples (`R7-C66`). Soft-fail stapling by default is ineffective against active attackers (`R7-C67`) and introduces OCSP response parsing as new attack surface on the default path. RFC 9325's MUST is to "implement a strategy" (`R7-C67`); choosing which strategy to enable is a deployment operational policy and is handed off to the security plan.
- Confidence in this decision is low (`tls-and-protocols.md` §18).
- (Revision 4, V2-D-17) Default-off is a recommendation awaiting Security Plan user decision U-2. Accepted risk AR-03 holds only once U-2 is confirmed. If U-2 selects a different default, revise this item.

### 7. Client Certificates and Private Keys
- Server and client credentials are loaded during policy compilation. Key passphrases are wiped immediately after loading (ADR-027). Hardware keys and `OSSL_STORE` are out of scope for now (Requirements Open Question 4, `R7-C122`).

### 8. Plaintext Handling (`DC-08`): Recommendation and Constraints on the API Design
Because this determines the public API shape, it is finalized jointly with the API compatibility design (ADR-040 onward). The TLS design recommends:

- **New API uses (b).** Functions creating connections and listeners take `transport_security` as a mandatory parameter with three values: `plaintext()` (explicitly named choice), `tls_client_context`, and `tls_server_context`, with no default argument. Judgment: standards do not mandate a default transport for this library (`REQ-SEC-02`). Option (c) would prevent creating a server without a certificate, breaking all plaintext servers in consumers. Option (b) makes the choice explicit at compile time.
- **Compatibility facade keeps (a) while aligning names and behavior.** Legacy `use_ssl=false` remains plaintext; consumers pass this value (`R4-C71`), so changing it would break consumers (`ASM-53`). `use_ssl=true` either genuinely applies TLS or returns a construction error. Retaining the current `-6` rejection (`R4-C72`) was initially allowed, but no path may silently proceed in plaintext (`REQ-SEC-01`).
- **Secure names can never be plaintext types.** Entry points named `wss://`, `https://`, or `secure_*` cannot be constructed without a TLS context, enforced by two mechanisms:
  - URL scheme to security-requirement mapping lives in one table (`http` -> plaintext required, `https` -> TLS required, `ws` -> plaintext required, `wss` -> TLS required); unknown schemes return an error. Supplying plaintext or omitting a TLS context for a TLS-required scheme returns a construction error. A test iterates over every scheme in the table.
  - `secure_*` types can never alias plaintext types; their constructors require a TLS context. Add a `static_assert` in the opposite direction of the legacy test `static_assert(is_same_v<secure_ws_client, messaging_ws_client>)` (`R2-C109`).
- `h2c` (cleartext HTTP/2) is not supported (ADR-025 Item 3).

### 9. TLS on the Compatibility Path (Revision 2: API Compatibility Design T-01–T-05, T-12)
The API compatibility design reviewed Item 8 and returned alignment requests (`api-compatibility.md` §14). Full dispositions are in `tls-and-protocols.md` §19; those belonging to this ADR are recorded here:
1. **T-01 accepted.** Unchanged from Item 8: `use_ssl=false` on the compatibility facade (both config-only and `runtime&` overloads) is plaintext; the new API requires `transport_security`. Rests on the recommendation for user decision D10.
2. **T-02 accepted.** The verification-disabling name is `insecure_no_verification`. The compatibility field `verify_certificate=false` (TCP client, `R2-C20`) maps to that context. Because `[[deprecated]]` cannot be attached to a field value, emit a warning log and counter (SC-35, SC-74) on every construction and mark it deprecated in public documentation. This is separate from the "warn per connection" rule in Item 4.
3. **T-03 accepted with modifications.** TLS contexts and this ADR's policy compiler live in `kcenon::network_tls`. Facades exposing `use_ssl` live in higher targets (`kcenon::network_facade`, `network_http`) and link the TLS target only when the package is built with TLS enabled. In a non-TLS package, `use_ssl=true` returns `operation_not_supported` before name resolution or socket creation; `-6` is not used. Item 8's "no path proceeds in plaintext" is structurally guaranteed because `select_security` is the sole producer of the mandatory security argument to socket creation. Tests are in `tls-and-protocols.md` §19.2.
4. **Policy values on the compatibility path.** Compatibility TCP facade TLS uses the `standard` profile. `tls_version` accepts only `"TLSv1.2"` and `"TLSv1.3"` as minimum versions; anything else returns `invalid_argument`. Providing `ca_cert_path` uses that file exclusively instead of platform anchors. The client's expected name is `host` from the config. Judgment and rationale are in §19.3.
5. **T-04 accepted.** When a compatibility TCP server has `use_ssl=true`, the dynamic session type is `secure_session` (S2, `kcenon::network_tls`). It is a sibling deriving from `i_session`, not a subclass of `messaging_session`, while exposing the same members consumers use on `messaging_session` (`R4-C80`). Judgment: subclassing would let `dynamic_pointer_cast<messaging_session>` succeed on TLS sessions, causing consumer code that branches for plaintext sessions to treat TLS sessions identically.
6. **T-12 accepted.** Security aliases such as `secure_ws_client` and `secure_ws_server` are not defined (S3). The inverted `static_assert` from Item 8 is placed in public header tests for `secure_session` vs. `messaging_session`. Verify that 0 `secure_*` names exist in the install tree of a non-TLS package.
7. **T-05 accepted (updated in Revision 3).** Synchronous failures from context creation are:
   - `invalid_argument`: contradictory config, file errors, key mismatch, `cipher_list`, unknown version, 0 trust anchors (`no_trust_anchors`), with a synchronous-only name in `details` (not a category value, ADR-048 Item 1-1.2; corrected from "`network.tls` value name" in Revision 4).
   - `operation_not_supported`: TLS disabled, or value unsupported by the transport.
   - New constant named by ADR-048 (currently proposed as `secure_transport_unavailable`): key-logging environment detected, major version mismatch, or OpenSSL's own RNG initialization failure. Failure of core `crypto_random` uses `internal_error`, not this constant (Revision 4, V2-B-02, disposition J4; original wording said "RNG failure").
   - Callback error values belong to the `network.tls` category (ADR-048 Revision 1). Handshake timeout arrives as the single value `handshake_timeout` in `network.tls` (`tls-and-protocols.md` §19.5).
   - Original Revision 2 text: "single category `kcenon.network` with `tls_` prefix, new constant `tls_initialization_failed` (four cases)". Updated to match ADR-048 Revision 1.
8. **T-13 API position accepted.** `secure_messaging_client(id, verify_cert)` is not included in the new module (S3); in the baseline it lived in `src/internal/` (`R4-C37`). Keeping a `secure_` type that disables verification via a single `bool` violates Item 4 (disabling verification only via an explicitly named API). The migration guide maps `verify_cert=false` to `insecure_no_verification`; consumer `pacs_bridge` (`R4-C74`) discovers the change via a compile error.
9. **Deprecation warning format (`api-compatibility.md` §14.2).** Not a compiler warning: receiving `verify_certificate=false` emits a warning log and increments counter SC-74 on each construction, and the field carries the doc comment `/// deprecated: tls_client_context::insecure_no_verification` (ADR-050 Item 1). `[[deprecated]]` is not applied because it would warn even when explicitly specifying the default value.

Rationale:
- A single policy compiler turns `REQ-TLS-19` ("same name = same configuration") into a property of one function and one table; adding transports does not multiply proof obligations.
- Splitting default minimum versions by profile resolves conflicting evidence: native framing can be treated as a "new protocol" under RFC 9852 where TLS 1.3 default may be MUST (`R7-C70`, judgment), whereas standard HTTP and WebSocket clients talk to arbitrary servers and require 1.2 support (`R7-C69`), and DTLS 1.3 is unavailable at the 3.5 floor (ADR-021).
- Disabling session resumption and 0-RTT avoids enabling features with no confirmed consumer demand. The trade-off is a full handshake on each reconnect.

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-TLS-08` | Satisfied (immutable context; rotation uses a new context) |
| `REQ-TLS-15`, `16`, `17`, `18` | Satisfied (Item 4); macOS trust anchors depend on `ASM-47` |
| `REQ-TLS-19` | Satisfied (single table and single compiler in Item 1) |
| `REQ-TLS-20` | Satisfied (dedicated factory function); compatibility path `bool verify_cert` (`R4-C74`) is migrated by the API design (Consequence 4) |
| `REQ-TLS-21` | Satisfied (Item 4: zero anchors in countable stores fails context creation; counting method in `PV-26`). The Windows system store is outside the requirement's scope and recorded as an exception (Item 4 Revision 4, Requirement Revision 10) |
| `REQ-TLS-22` | Satisfied by providing opt-in controls; default-off remains a tension (Item 6) |
| `REQ-TLS-23`, `24`, `25`, `26`, `27`, `28`, `29` | Satisfied (Items 2 and 3); precedence against system config is `ASM-49` (`PV-24`) |
| `REQ-TLS-34`, `35`, `36` | Satisfied (Item 5: default-off; when enabled, enforces key rotation and 7-day rule) |
| `REQ-SEC-01` | Satisfied (scheme table and type constraints in Item 8) |
| `REQ-SEC-02` | Tension — Satisfied for the new API; plaintext default in the compatibility facade remains a tension (`ASM-53`) |
| `REQ-TLS-03` test (2) (write-only client resumption) | N/A for default configuration — tested only in configurations with session resumption enabled |

## Consequences (Obligations and Constraints)

1. Audit check: all `SSL_CTX` configuration calls exist only in the policy compiler file.
2. Every TLS configuration field is read by the compiler. Unrecognized or invalid values (empty expected name, unsupported version, non-empty `cipher_list`, unknown `tls_version` string) produce a construction error (`REQ-API-14`). Every field has a row in ADR-023's control table.
3. Public error values must include: no trust anchors, missing expected name, certificate verification failure (with reason), hostname mismatch, missing peer certificate, version negotiation failure, and TLS library version mismatch (handed off to API design).
4. On the compatibility path, map `verify_cert=false` (`R4-C74`) to `insecure_no_verification` with a deprecation notice and warning log on that construction path. The API design specifies the mapping, but no path may disable verification via a default argument.
5. Entries for the behavior-change list (`REQ-MIG-07`): client verification and hostname matching enabled by default (B-6, B-7), session resumption disabled by default, and `use_ssl=true` genuinely applying TLS (B-5, B-8).
6. (Revision 2) Public header tests: `static_assert(!std::is_base_of_v<messaging_session, secure_session>)` and a 0-count check for `secure_*` in non-TLS packages, plus a non-TLS package CI build (`tls-and-protocols.md` §19.2).

## Cost of Reversal

- Policy compiler structure: Low (internal).
- Profile defaults, session resumption, and revocation defaults: Low to moderate (changing defaults updates the behavior-change list).
- Item 8: High (mandatory parameter on public functions visible to consumer code).

## Pre-Verification

- `PV-23` Session ticket verification (`ASM-44`). Confirm that a server configured with 0 tickets and `SSL_OP_NO_TICKET` emits zero tickets on OpenSSL 3.5, 4.0, and 4.1, and that key-callback rotation passes `REQ-TLS-34` tests when tickets are enabled.
- `PV-24` Fixed-settings verification (`ASM-45`, `ASM-49`). Confirm that a client clearing `SSL_OP_LEGACY_SERVER_CONNECT` rejects a TLS 1.2 server lacking `renegotiation_info`, and that Item 2's settings override an `openssl.cnf` that lowers minimum version and security level.
  - Decision-changing outcome: if system configuration overrides our settings, investigate avoiding system config during context creation (e.g., isolated library context) and revisit this ADR.
- `PV-35` Ticket timestamps and injected clock (Item 5-1, Revision 3). Verify the names, return-value semantics (Revision 4: including the return value signaling "do not issue a ticket" during encryption), and TLS 1.3 invocation timing of the server ticket-key callback and client new-session callback on 3.5, 4.0, and 4.1.
  - Decision-changing outcome: if callbacks cannot enforce these checks, disconnect the injected clock and test `REQ-TLS-34` and `REQ-TLS-35` with short-period real-time tests.
- `PV-26` Trust anchors (`ASM-47`). Verify default anchor loading and anchor counting methods across all three platforms.
  - Decision-changing outcome: if no method exists to feed macOS system anchors to OpenSSL, change macOS's default to "application must supply a CA bundle" and document that publicly.

## Conditions to Revisit

- (Revision 4) If a way to check Windows store constraints becomes available, or if an incident/advisory arises from unchecked constraints (Item 4).
- If consumers require session resumption or 0-RTT.
- If deployment policy requires hard-fail revocation checking (including D6 regulatory determination).
- If the RFC 9852 "new protocol" interpretation changes, or if native framing peers are confirmed to support only TLS 1.2.
- If the API design adopts a different shape from Item 8's recommendation (the structural guarantees for `REQ-SEC-01`—scheme table and type constraints—must still be preserved).

## Revision History

- **Revision 2 (2026-12-06).** Decided API compatibility design items T-01–T-05 and T-12 (`api-compatibility.md` §14) and added Item 9. Decisions in Items 1–8 unchanged.
  - Item 8's "retaining the current `-6` rejection is also allowed" is superseded by Item 9.3; non-TLS packages return `operation_not_supported` (ADR-048 Item 2).
  - Added Consequence 6.
- **Revision 3 (2026-12-06).** Decided API compatibility design Revision 1 (T-13, T-05 (3)(4), §14.2). Updated Item 9.7 and added Items 9.8 and 9.9.
- **Revision 3 addendum (2026-12-06).** Decided Test Plan R-4 and added Item 5-1, wiring the injected clock via the ticket-key callback and client issuance-time recording. Verified by `PV-35`.
- **Revision 4 (2026-12-06).** Incorporated second cross-validation (`reviews/v2-plan/`, disposition log `arch-sec.md`). V2-A-02: documented Windows `winstore` non-enumerability and unchecked constraints in Item 4, initially marking `REQ-TLS-21` as partial. V2-B-02: corrected the target of the new constant in Item 9.7. V2-D-14: added the `client_auth = required` failure rule below the Item 1 table. V2-D-17: noted in Item 6 that default-off awaits user decision U-2. In the same revision, accepted Requirement Revision 10's narrowed scope for `REQ-TLS-21`, designated the Windows system store as an exception, and updated the judgment to "Satisfied". Re-aligned the RNG failure wording in Item 9.7 with ADR-048 Revision 4 (Item 1-1).
