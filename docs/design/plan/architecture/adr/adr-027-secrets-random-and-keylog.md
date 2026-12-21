---
doc_id: "NET-ADR-022"
doc_title: "ADR-027 Secrets and Cryptographic Randomness: Key Material Lifetime, Log Prohibition, Randomness Source, and Key Logging"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-027 Secrets and Cryptographic Randomness: Key Material Lifetime, Log Prohibition, Randomness Source, and Key Logging

- Status: Proposed (2026-12-06)
- Difficult to reverse: No. However, Item 5 (behavior in key-logging environments) alters operational behavior and is therefore listed in the behavioral-change catalog
- Related: `tls-and-protocols.md` §11. ADR-012, ADR-020, ADR-021, ADR-022
- Inputs: `index.md` §3.2 X-08, `REQ-SEC-09`, `REQ-SEC-10`, `REQ-SEC-11`, `REQ-TLS-32`, `REQ-TLS-33`, `REQ-PRT-23`

## Context

- Secret material: `OPENSSL_cleanse` is not eliminated by dead-store optimization (`R7-C117`). OpenSSL only zeroes its own internal buffers; application buffers passed to `SSL_read` and `SSL_write` are the application's responsibility (`R7-C118`). `SSL_OP_CLEANSE_PLAINTEXT` zeroes OpenSSL's internal copy of received plaintext after handing it to the application (`R7-C110`), but does not zero application buffers (`R7-C118`, corrected in Revision 4). There is a warning against keeping ticket keys in files for long periods (`R7-C76`, `R7-C122`).
- Logging: access to a file containing key material compromises the confidentiality of the entire connection (`R7-C120`). Recorded GOAWAY debug data must be protected against unauthorized access (`R8-C222`). The runtime logs only through an injected `ILogger` and never logs payloads (ADR-012). The rule prohibiting secrets and authentication headers in logs is enforced by the TLS and protocol layers in their own logging (`runtime-architecture.md` §15.1 item 9).
- Randomness: the runtime supplies only a non-cryptographic PRNG seed (`runtime-architecture.md` §15.1 item 10, `REQ-TST-03`). No requirement specifies the source of cryptographic randomness (X-08). WebSocket masking keys must be freshly drawn per frame from a strong source of entropy (`R8-C206`, `R8-C58`). The application is responsible for DTLS cookie integrity (`R7-C93`). Hash seeds must be secret per process (`REQ-SEC-11`). Judgment: `R8-C93` only documents a case where hash collisions caused CPU load; the countermeasure is our design judgment—if the seed is unknown in hash tables keyed by remote input, collisions cannot be precomputed (marked as judgment in Revision 4). Research documents contain no claims detailing the properties of cryptographic RNG APIs (OpenSSL `RAND_bytes`, OS calls).
- Key logging: the keylog callback is a debugging feature and logs nothing when no callback is registered (`R7-C119`). RFC 9850 states that this mechanism must not be used in production systems and recommends conditional compilation as the best approach (`R7-C120`). Starting with OpenSSL 3.5, a `libssl` built with `enable-sslkeylog` writes secrets via the `SSLKEYLOGFILE` environment variable even without a callback; this option is off by default (`R7-C123`). The claim that a `libssl` built without this option lacks that path comes from a single source file and has not been cross-verified (`R7-C119`, `ASM-48`). Thus, even when our code registers no callback, secrets can still be written via the environment variable depending on how the linked `libssl` was built.

## Options

### Storing Secret Values
- (A) Dedicated secret type: non-copyable, move-only, invokes `OPENSSL_cleanse` on destruction, cannot be streamed or formatted.
- (B) Store in ordinary `std::string`/`std::vector` and zero at each call site. Hard to verify statically that no call site is missed.

### Log Prohibition
- (A) Document rules per layer and enforce via code review.
- (B) Restrict log field types to an allowlist so raw remote input bytes and header values cannot be passed as log fields, and verify with canary tests (`REQ-SEC-09`).

### Cryptographic Randomness Source
- (a) OpenSSL `RAND_bytes`. Already a required dependency. If a FIPS provider is used, it automatically routes through the same path (prepared for X-09, judgment).
- (b) Direct OS calls (Linux `getrandom`, macOS `arc4random_buf`, Windows `BCryptGenRandom`). Does not depend on OpenSSL initialization, but introduces platform branching.
- (c) `std::random_device`. Quality is implementation-defined (judgment, no research claim). Rejected.
- Common question: should the source be injectable? Injection enables deterministic testing, but creates a path for a weak source to reach production builds.

### Key Logging
- (1) Callback code: exclude from release builds via conditional compilation vs. disable via runtime configuration only.
- (2) Environment-variable path: black-box test distributed `libssl` only vs. detect and block the build option at configure time vs. reject TLS at runtime when the environment variable is set.

## Decision

### 1. Dedicated Secret Type (A)
- `secret_bytes` (illustrative name): copy construction and copy assignment deleted, move-only, invokes `OPENSSL_cleanse` on destruction and when clearing moved-from state (`R7-C117`). Stream insertion operators and formatting specializations are explicitly deleted. Only `size()` and byte access are exposed.
- Values stored in this type: private key passphrases, in-memory private key PEMs, ticket encryption keys, DTLS cookie secrets, hash seeds, and (post-decision) QUIC address validation token keys and stateless reset keys.
- Private key passphrases and in-memory PEMs are cleared immediately after loading into `SSL_CTX` during policy compilation (ADR-022 Item 7); thereafter OpenSSL owns the key.
- Ticket keys (only when session resumption is enabled, ADR-022 Item 5): retain only the current key and one previous key. Erase the oldest key upon rotation (`R7-C76`). Never write ticket keys to files. Externally supplied keys (key sharing across multiple servers) are out of scope for now.
- Plaintext buffers: expose a `cleanse_plaintext` option in TLS policy (`REQ-SEC-10`). When enabled, set `SSL_OP_CLEANSE_PLAINTEXT` (`R7-C110`) and cleanse plaintext buffers owned by the transform layer (read buffers, write-retry slices, plaintext queue slices) after use (`R7-C118`). Borrowed views passed to user callbacks are cleansed after the callback returns. Disabled by default. Judgment: per-connection copy/cleanse overhead is incurred and the requirement level is Recommended.
- Plaintext TCP send queues and receive buffers in the runtime are not subject to this rule; plaintext transport makes no confidentiality guarantee.

### 2. Log Prohibition (B)
- Log calls in the TLS and protocol layers accept only a fixed set of field types: connection ID, remote address, event kind, error value and reason code, limit kind, numeric metrics (length, count), protocol name, and state enum. Raw remote input bytes, header values, URL queries, and message bodies cannot be log fields (enforced by the type system: log calls do not accept `span` or arbitrary string values).
- Header names are logged only from a fixed allowlist. `Authorization`, `Proxy-Authorization`, `Cookie`, `Set-Cookie`, and (post-decision) gRPC authentication metadata log only the header name, never the value (`REQ-SEC-09`).
- GOAWAY debug data and WebSocket Close reason strings are never logged; only their length is logged (`R8-C222`).
- For OpenSSL error reasons, log only the error code and library reason string. Certificate fields (subject, SAN) are needed to diagnose verification failures and are logged at debug level only. Judgment: certificates are not secrets, but may contain personally identifiable information.
- (Revision 4 addition, `TH-59`) Logging of remote-chosen strings is consolidated under the single rule in Core Architecture ADR-012 Item 6. This item does not repeat the rule; it only specifies which values pass through it.
  - Remote addresses use the numeric formatting produced from binary values per ADR-012 Item 6.
  - Peer strings logged at debug level only enter the logger exclusively via the "text field" type of ADR-012 Item 6: certificate subject and SAN, server-received SNI, and peer-offered ALPN list. The first-line rule above ("log calls do not accept raw strings") remains intact; these three are exceptions solely through the text-field type. Negotiated ALPN comes from this module's allowlist and is logged as a "protocol name" enum.
  - HTTP header values, WebSocket Close reasons, and GOAWAY debug data are never logged even at debug level (a stricter rule from above), so the text-field type is not used for them. Judgment: header values may carry credentials, and length plus reason code provide sufficient diagnostic value.
  - Verification: extend the ADR-012 Item 6 log tests (newlines, control characters, oversized values) with cases carrying certificate subject/SAN, SNI, and ALPN (handed off to Test Plan).
- Verification: inject canary strings into key passphrases, ticket keys, `Authorization`, `Cookie`, and (post-decision) gRPC metadata, run the full test suite with all log levels enabled, and verify that zero canaries appear in logs (`REQ-SEC-09`). Canaries placed in raw remote input bytes are covered by the same test.

### 3. Cryptographic Randomness: (a) OpenSSL `RAND_bytes`, Non-Injectable

> Revision 3: Changed to (b) OS calls. The text below in this section is retained as the original decision; the revised decision is in §3-1.
- Provide a single function `crypto_random(span<byte>) -> Result` in the TLS/security module, implemented with `RAND_bytes`. On failure, return an error and never fall back to a non-cryptographic PRNG. Callers fail the operation (e.g., WebSocket frame send error, context creation error).
- Call sites: WebSocket masking keys (per frame, `REQ-PRT-23`), DTLS cookie secrets (post-decision, `REQ-TLS-38`), ticket keys, hash seeds (`REQ-SEC-11`), and (post-decision) QUIC connection IDs, address validation token keys, and stateless reset keys.
- Non-cryptographic randomness (retry jitter, simulation ordering) comes from the runtime seed source (ADR-011, `REQ-TST-03`) and is never used for the purposes above. Check: none of the code for the purposes above references the seed source; outside the seed-source file there are 0 calls to `std::random_device` or `rand` (same check as `REQ-TST-03`; the crypto-random file calls `RAND_bytes` only).
- Non-injectable. Judgment: an injection hook creates a risk of a weak source reaching production builds. Tests verify semantics (unmasked payload, accept/reject) rather than raw wire bytes. Deterministic simulation (ADR-011) guarantees event-order determinism and does not depend on masking key values.
- (Original decision) Rationale for choosing (a): OpenSSL is already a required dependency and TLS itself uses the same source, with no platform branching. If FIPS is required (X-09), it follows the provider without changing the source (judgment). However, properties of `RAND_bytes` (reseeding, post-fork behavior) lack research claims; raised as **assumption candidate `ASM-59`** to be verified in `PV-31`.

### 4. Key Logging

#### 4-1. Callback: Conditional Compilation
- Code calling `SSL_CTX_set_keylog_callback` is compiled only when the build option `NETWORK_TLS_KEYLOG` (illustrative name) is enabled. (Revision 4, V2-D-03) Enforced via an allowlist: on single-config generators it may be enabled only when `CMAKE_BUILD_TYPE` is strictly `Debug`, and configuration fails for anything else (empty, custom build types, Release variants). On multi-config generators (Visual Studio, Xcode, Ninja Multi-Config), that code is compiled only under the `$<CONFIG:Debug>` generator expression. Installed packages contain only builds with this option disabled (`REQ-TLS-32`, `R7-C120`). The original wording used a denylist ("cannot be enabled for Release, RelWithDebInfo, MinSizeRel"), which missed empty and custom build types.
- Check: all install/package artifacts (static/shared libraries and installed header declarations) contain 0 references to `SSL_CTX_set_keylog_callback` (`REQ-TLS-32` verification). Checked on artifacts rather than build-type names (Revision 4).
- Even when enabled in Debug builds, the callback invokes only the writer function explicitly supplied by the application in TLS policy; the library never writes files directly.

#### 4-2. Linked `libssl` Environment-Variable Path: Three Layers
1. **Distribution check (test).** On each supported platform, run a handshake against the distributed `libssl` with `SSLKEYLOGFILE` pointed to a writable path and verify that the file remains empty (`REQ-TLS-33` verification). This tests the observable outcome regardless of mechanism.
2. **Build-time detection.** At configure time, check whether the linked OpenSSL was built with `enable-sslkeylog`. The detection method is not yet in research (`PV-27`). If detected, release configuration fails. Any override option must expose the risk in its name (e.g., `..._ALLOW_SSLKEYLOG_LIBSSL`).
3. **Runtime defense.** In release builds, when creating a TLS context, if `SSLKEYLOGFILE` is non-empty and the linked `libssl` may have that path (detection result "present" or "unknown"), context creation returns a "key logging environment" error. If the detection result is "absent", the environment variable is ignored.
- Judgment: layer 1 alone does not protect against `libssl` being replaced after deployment (shared library updates); layers 2 and 3 cover that case. Layer 3 halts TLS in this library in production environments where `SSLKEYLOGFILE` is set globally for another program. This is a behavioral change whose failure surfaces explicitly as an error value. Once detection is available (`PV-27`), layer 3 rejects only the combination "option-enabled `libssl` + environment variable."
- Whether installing our own callback disables the environment-variable path is not established in research (`R7-C119`, U-19), so we do not rely on it.
- Confidence in this decision is low (`tls-and-protocols.md` §18).

### 5. Resulting Public Behavior
- Error values: "key logging environment" (Item 4-2 layer 3), "randomness source failure" (Item 3). Handed off to API design.
- Behavioral-change catalog (`REQ-MIG-07`) candidate: rejecting TLS in release builds when `SSLKEYLOGFILE` is set in the environment.

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-SEC-09` | Satisfied (Item 2, canary test) |
| `REQ-SEC-10` | Satisfied (Item 1: secret-type cleanse and plaintext cleansing option) |
| `REQ-SEC-11` | Tension (seed source defined in Item 3; hash table implementation belongs to the protocol core) |
| `REQ-PRT-23` | Tension (masking key source defined in Item 3; differs from the requirement's verification wording "OS CSPRNG call" — returned to requirements) |
| `REQ-TLS-32` | Satisfied (Item 4-1) |
| `REQ-TLS-33` | Tension (three layers in Item 4-2; detection method pending `PV-27`, basis `ASM-48`) |
| X-08 | Satisfied (answered in Item 3) |
| X-09 (FIPS) | Tension (judgment that Item 3 source shares the FIPS provider path; FIPS requirement itself is a user decision) |
| Operations | Tension. Item 4-2 layer 3 blocks TLS in environments with a global `SSLKEYLOGFILE` |

## Consequences (Obligations and Constraints)

1. Check: no member holds secret material outside `secret_bytes` (review checklist + naming convention). Passing an argument type outside the allowlist to a log call fails to compile.
2. Check: cryptographic code never references the non-crypto seed source. Exactly one file (`crypto_random`) calls OS randomness APIs (`getrandom`, `arc4random_buf`, `BCryptGenRandom`). Our code has 0 calls to `RAND_bytes` (Revision 3).
3. Build: `NETWORK_TLS_KEYLOG` can be enabled only in `Debug` (allowlist, Item 4-1). Artifact scan. Linked `libssl` sslkeylog detection check (after `PV-27`).
4. Tests: canary log test, key-logging black-box test (per-platform distributed `libssl`), masking-key auxiliary test (`REQ-PRT-23` parameters: N = 1000 keys, at least N - 1 distinct keys, consecutive differences not all equal and at least N/2 distinct differences; Revision 3, originally 10,000).

## Cost of Reversal

Low. The secret type and log-field restrictions are internal. Switching the randomness source to (b) changes one function implementation. Downgrading Item 4-2 layer 3 to a warning is a single-line update to the behavioral-change catalog.

## Pre-Verification

- `PV-27` Key logging. (1) Record `SSLKEYLOGFILE` behavior on OpenSSL 3.5, 4.0, and 4.1 built both with and without `enable-sslkeylog` (`ASM-48`). (2) Identify a build-time and runtime detection method for that option and record it as a claim in R7. (3) Run the black-box test against distributed `libssl` binaries on supported platforms (Linux distro packages, and the builds shipped with macOS and Windows).
  - Result that changes the decision: if no detection method exists, Item 4-2 layer 3 remains "reject whenever the environment variable is set," and we present that operational cost to the user to decide whether to downgrade it to a warning. If a `libssl` without the option still reads the environment variable (`ASM-48` falsified), apply Item 4-2 layer 3 to all `libssl` builds.
- `PV-31` Cryptographic randomness (`ASM-59` candidate). (Revision 3) Verify pre-initialization behavior, post-fork behavior, and failure conditions of the supported-platform OS calls from platform documentation and record them as claims in R7. Originally targeted `RAND_bytes`.
  - Result that changes the decision: if a minimum-supported OS yields weak values before initialization or fails silently, replace the call on that platform (e.g., an alternative call instead of `getrandom` on Linux).

## Conditions for Re-evaluation

- When a FIPS-validated module is required (X-09).
- When the results of `ASM-48` and `PV-27` arrive.
- When hardware keys or `OSSL_STORE` support enters scope (Requirements Open Question 4).
- When multiple servers need to share ticket keys.

## 3-1. Revision of Cryptographic Randomness (Revision 3)

- Problem: a package built with TLS disabled does not link OpenSSL (`tls-and-protocols.md` §19.2), yet its WebSocket client still requires masking keys (`REQ-PRT-23`). Item 3's `RAND_bytes` cannot supply randomness in that build.
- Decision: place `crypto_random(span<byte>) -> Result` in `kcenon::network` (the core target), implemented solely with (b) OS calls: `getrandom` on Linux, `arc4random_buf` on macOS, and `BCryptGenRandom` on Windows. Do not maintain different implementations per build. Non-injectability and no non-cryptographic fallback remain unchanged from Item 3.
- Judgment: there is still a single source; only what that single source is changed. Keeping a second implementation would mean "TLS off" CI tests different code than production. Tying the WebSocket target to OpenSSL would break the "0 OpenSSL symbols" check in "TLS off" builds.
- Failure handling: synchronous paths (before connection start, `send` calls) return `Result` code `internal_error` with `crypto_random_failed` in `details` (`tls-and-protocols.md` §19.5 item 4). Asynchronous paths (masking keys for adapter-generated control frames) emit one `crypto_random_failed` error notification on `network.websocket` and one close notification, with `error_kind` set to `internal_error` (ADR-024 Item 2-1). ADR-048 owns the value taxonomy (§1-1 item 4; Revision 4, Decision J4; originally stated "`Result` on all paths"). Per-use paths: hash seeds (`REQ-SEC-11`) are drawn once inside the `create_*` call that creates a server or client (decision, Revision 4 addition). On failure, creation fails synchronously with `Result` `internal_error` (`crypto_random_failed` in `details`), matching the synchronous row of ADR-048 §1-1 item 4. Seeds are not lazily drawn on first use inside the event loop. Judgment: drawing at creation surfaces failure immediately to the caller without adding async error paths; drawing per component is narrower than "distinct per process" and satisfies the requirement. All connections and hash tables of that component share the seed (not redrawn per table). Server ticket keys are drawn during handshake; on failure, no ticket is issued and only a log entry and counter increment occur (ADR-022 Item 5-1, Revision 4; handed off as a path not in the ADR-048 table). Judgment: the premise is that these OS calls do not fail on minimum-supported OS versions (`ASM-59`); failure means a platform premise is broken. The "secure transport unavailable" constant does not fit plaintext `ws://` sends (`REQ-API-13`).
- TLS itself (handshake nonces, key exchange) continues to use OpenSSL's internal RNG. We only change values drawn directly by our own code (masking keys, hash seeds, ticket keys, and post-decision DTLS cookie secrets and QUIC values). If OpenSSL cannot initialize its own RNG and TLS context creation fails, the new constant `secure_transport_unavailable` is returned.
- What changes:
  - Content of `ASM-59`: properties of supported-platform OS calls rather than OpenSSL `RAND_bytes`.
  - Target of `PV-31`: same as above.
  - FIPS judgment in Item 3 ("Rationale for choosing (a)"): removed. If FIPS is required (X-09), re-evaluate whether our code's randomness must also pass through the FIPS module; if so, TLS-enabled builds could switch to the provider, resulting in two sources.
  - Check wording in Consequences Item 2.
- Who calls it and when: the client adapter calls `crypto_random` immediately before serialization and passes the masking key as an argument to the core (ADR-024 Item 2-1, Test Plan R-19). The core does not know this function.
- Testing: run the WebSocket client masking-key auxiliary test (Consequences Item 4) and the source failure-injection test (`tls-and-protocols.md` §19.2 test 7) in the "TLS off" CI build. (Revision 4, Decision J3) OS randomness calls (`getrandom`, `arc4random_buf`, `BCryptGenRandom`) reside in the single `crypto_random` implementation file only (SC-49). They are neither placed in the production build's `sys_api` function table nor exposed as runtime-swappable function pointers. Failure injection is a test-build-only seam: a test-only translation unit is linked in place of the `crypto_random` implementation. Artifact scans verify that no test symbols exist in production or installed artifacts. The mechanism lives in the test translation unit defined by Core Architecture ADR-011 Item 1 and `runtime-architecture.md` §8 (Revision 5). Because that translation unit can return both errors and short reads, `crypto_random` treats short reads as failures too (`arc4random_buf` has no OS failure return, so only the caller error path is exercised, same reference). Originally specified as "injected via the randomness slot in Core Architecture `sys_api`" (Test Plan R-25).

## Revision History

- **Revision 3 (2026-12-06).** Added §3-1 to resolve the WebSocket masking-key source issue in packages built with TLS disabled. Switched cryptographic randomness from `RAND_bytes` to OS calls and moved the function into the core target. Updated Consequences Item 2, `PV-31`, and `ASM-59`.
- **Revision 3 addition (2026-12-06).** Test Plan R-22, R-25: aligned the key count in Consequences Item 4 with `REQ-PRT-23`, and aligned failure injection with the randomness slot in Core Architecture `sys_api`.
- **Revision 4 (2026-12-06).** Incorporated 2nd cross-verification (`reviews/v2-plan/`, resolution log `arch-sec.md`). Decision J3: confine OS randomness calls to the single `crypto_random` implementation file and perform failure injection via a test-build-only translation unit. Decision J4: split §3-1 failures into synchronous and asynchronous paths. V2-D-03: switched key-logging build blocking to an allowlist and artifact scan. V2-A-10: marked hash-seed rationale as judgment and corrected the `SSL_OP_CLEANSE_PLAINTEXT` statement. Consolidated remote-string logging in Item 2 under ADR-012 Item 6 (text field, `TH-59`). Fixed hash-seed generation timing to component creation (question from ADR-048 Revision 5, Revision 4 addition). In the same revision, cross-checked against ADR-048 Revision 4 (§1-1), documented per-use paths in §3-1 (hash seed as synchronous creation failure, ticket keys via ADR-022 Item 5-1), and pointed the Decision J3 mechanism to Core ADR-011 Item 1 and `runtime-architecture.md` §8 (Core Revision 5).
