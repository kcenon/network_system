---
doc_id: "NET-SECU-007"
doc_title: "V2-D Security Plan Verification"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "SECU"
---

# V2-D Security Plan Verification

> Auditor: Independent verification (V2-D). Read by a reviewer who did not author the plan documents. No plan documents were modified.
> As of: 2026-12-06. Judgment standard is conservative: anything doubtful is recorded as a finding, and anything unverified is marked "Unverified".

## 0. Scope

### 0.1 What Was Verified

| Task | Materials Read | Method |
|------|----------------|--------|
| 1. TH↔SC mapping, SC enforcement points and tests, missing threats | All of `threat-model.md` (`TH-01`~`54`, UT, AR), `security-plan.md` §2.0a~2.7, §3.2, §3.4, §4.6, §5.2, §9, §10 | Cross-checked the SC column of TH rows against the TH column of SC rows via script. Checked whether test IDs in SC tables exist in `plan/test/test-items.md`. Searched the threat model, requirements, and ADRs for async-runtime-specific threat candidates |
| 2. Legacy defects → new mitigations | `r02-existing-api-tests-security.md` §2.6~2.9 (`C75`~`C117`) plus `C18`, `C20`, `C47`, `C49`, `C53`, `C60`, `C67`~`C72`; `r02-corrections.md`; `r01-existing-asio-coupling.md` `C114`~`C117`, `C125`, `C151`~`C157`, `C161`; `summary.md` §5; `tls-protocol-security.md` appendix | Searched the entire plan for each defect claim to locate requirements, ADRs, SCs, and tests (§5 table) |
| 3. Secure defaults and compatibility (D10) | `scope.md` D10·D11 and §6 preface, ADR-022, ADR-023, ADR-020 item 9, ADR-047, `REQ-SEC-04` table | Searched for exceptions to "'unlimited' only by name" (PR-2) |
| 4. TH-53 and PV-41 | `threat-model.md` TH-53, `security-plan.md` SC-58·§3.4, `migration.md` §9, `wbs.md` (`WBS-0.8`, `0.54`, `6.13`), `risks.md` (`RISK-02`, `11`) | |
| 5. TLS consistency and TLS-disabled builds | `tls-and-protocols.md` §4, §6, §19; ADR-020 item 9, ADR-022, ADR-027, ADR-011 | Searched for plaintext fallback paths |
| 6. HTTP/1.1 client and WebSocket | R8 §3.2 HTTP/1.1 and WebSocket defense lists, `REQ-PRT-08`, `REQ-PRT-23`~`31`, `REQ-PRT-48`~`54`, ADR-026 | Checked each R8 defense row for a matching requirement |
| 7. Development process (R10) | `wbs.md` `WBS-0.11`, `0.12`, `0.22`, `0.23`, `0.67`, `0.76`, `0.79`, `3.10`, `4.5`, `4.7`, `5.1`~`5.12`; `security-plan.md` §5~§6 | Looked up WBS work items for each of fuzzing, sanitizers, static analysis, dependency management, vulnerability intake/disclosure, signing, and hardening flags |
| 8. Evaluability of UT·AR and implicit acceptances | `threat-model.md` §5, `security-plan.md` §9~§10 | |
| 9. Banned wording and overstatement | `plan/security/*.md`, `tls-protocol-security.md` | Searched for "sufficient", "appropriate", "compliant", "as needed", "exhaustively", "blocks all", "guarantees", etc. |

### 0.2 What Was Not Verified (Unverified)

- Did not read the entire core state-transition table in ADR-024 or the full body of ADR-021 (OpenSSL version policy). Alignment between ADR-021 and `REQ-TLS-30`·`31` is Unverified.
- From `runtime.md` and `api-migration.md`, read only the requirements cited in this report. Security impact of other requirements is Unverified.
- Did not cross-check R8 defenses for HTTP/2, QUIC, DTLS, or gRPC (excluded from Task 6 as they sit behind decision points J-1~J-4).
- Whether HTTP/1.1 client redirect handling (https→http downgrade, forwarding credentials to another host) is in scope is Unverified. If redirects are followed, a threat is missing.
- Did not verify research claims against original RFCs; took research claims as given for cross-checking.
- Checked only that test IDs exist; whether test contents actually adjudicate the control was sampled only for SC-01, SC-02, SC-16, SC-49, SC-58, SC-61, and SC-63.
- Nothing was verified by execution; there is no implementation code.

## 1. Summary

| Severity | Count |
|----------|------:|
| Blocking | 0 |
| Major | 14 |
| Minor | 5 |
| Total | 19 |

Why there are no Blocking findings: All findings discovered here are cases where a control is missing, conditionally bypassed, or a threat is unregistered. Found no statement that directly creates a security vulnerability if implemented as written (such as a default that disables verification). V2-D-03 (key-logging config check bypass) and V2-D-07 (randomness seam) could become Blocking depending on how they are implemented and are flagged accordingly.

Banned-word search results: Zero hits in `plan/security/*.md` and `tls-protocol-security.md` for "sufficient", "appropriate", or "as needed". "Compliant/compliance" appears in three places (`security-plan.md:5`, `security-plan.md:510`, `threat-model.md:12`), all negative statements ("does not claim compliance"). "Exhaustively/without omission" appears once (`security-plan.md:257`, pass condition of the SC-64 cross-check job), which is a verifiable condition rather than an overstatement. No regulatory-compliance claims were found.

## 2. Top Five Findings

1. **V2-D-02** TH-53 (remote peer can trigger process termination) is accepted with residual risk "High" without an AR ID, and its cited basis D11 is not user-confirmed.
2. **V2-D-01** Resolver worker exhaustion: in-flight `getaddrinfo` cannot be canceled, yet TH-12's residual states "bounded by the connection-attempt deadline". A single slow DNS server can stall every name-based connection on the runtime, and this risk is unregistered.
3. **V2-D-03** SC-61 key-logging block is a build-type denylist. It is bypassed by an empty `CMAKE_BUILD_TYPE`, custom build types, and multi-config generators.
4. **V2-D-04** Deadline value 0 acts as a numeric "off"—an exception to PR-2 ("'unlimited' only by name") with neither a warning nor an AR entry.
5. **V2-D-08** `threat-model.md` §4 states it covers "all items" of legacy defects, yet transfers only `summary.md` §5. Thirteen items including `R2-C85`, `C78`, `C108`, `R1-C153`, `C155`(b), and `C157` are absent from the threat→control chain.

## 3. Findings

### V2-D-01 Resolver worker exhaustion is unregistered and TH-12 residual is wrong
- Severity: Major
- Location: `plan/security/threat-model.md:143` (TH-12), `plan/architecture/adr/adr-008-name-resolution.md:20`, `:38`
- Source text: TH-12 residual: "Requests exceeding the queue cap fail immediately. Time tied up on a slow DNS server within the cap is bounded by the connection-attempt deadline (row 20)." ADR-008: "In-flight calls cannot be canceled; only their results can be discarded. The worker remains blocked for the resolution duration", "In-flight `getaddrinfo` continues running and discards the result."
- Why this is a defect: The connection-attempt deadline frees the caller, not the worker. There are 2 resolver workers by default, and 1 in the legacy-style path (ADR-008 decision). If an attacker causes the consumer to resolve a hostname under an authoritative DNS server (or path) that delays responses, both workers remain blocked up to the OS resolver timeout and the 1,024-slot queue fills up, causing every other name-based connection on the same runtime to fail with "resource exhausted". TH-12's residual statement misleads reviewers into believing this risk is bounded, and it appears in neither UT nor AR. Because runtime destruction joins the workers, waiting for in-flight `getaddrinfo` also causes shutdown delays (ADR-008:38).
- Recommendation: Fix TH-12's residual to state "The connection-attempt deadline frees only the caller; workers remain blocked up to the OS resolver timeout." Either promote worker exhaustion to an AR (specifying the accepting owner) or add controls: per-worker in-flight duration monitoring and counters, a per-hostname concurrent resolution cap, and guidance in §3.4 item 4 of operational guidelines stating "consumers resolving names from remote input should inject an asynchronous resolver" (ADR-008 item 4).

### V2-D-02 TH-53 was accepted without an AR ID
- Severity: Major
- Location: `plan/security/threat-model.md:157` (TH-53), `plan/security/security-plan.md:241` (SC-58), `plan/charter/scope.md:67-69`, `:83` (D11), `plan/execution/migration.md:449-456` (§9.4), `plan/execution/wbs.md:94` (`WBS-0.54`)
- Source text: TH-53: "P-1 can terminate the process at will (availability)"; residual: "High. Termination was chosen over silent memory corruption, so no control blocks it. Mitigated only by operational guidance (`security_plan` §3.4 item 10), public-doc diagnostics (ADR-041 item 5), `PV-41` consumer audit, and assumption registration (`security_plan` §10 R-16)." SC-58's control is "diagnose then `std::terminate`".
- Why this is a defect:
  1. A threat with "High" residual risk is missing from the §5.2 AR table (`AR-01`~`09`); who accepted it is unrecorded. The cited basis D11 is a recommended option under `scope.md` §6 ("Items requiring user decision"), not a user confirmation (`scope.md:67-69`). This is an implicit acceptance.
  2. SC-58 is not a control preventing the threat—it is the behavior that creates the threat. Having only SC-58 in TH-53's Controls column causes the SC-64 cross-check job to report "mitigated by a control".
  3. `PV-41` (`WBS-0.54`) is a static audit of 7 known consumers; it does not cover unknown consumers or code written after migration. There is no runtime mitigation.
  4. Alternatives where the library detects F1 and defers destruction to the next loop iteration or refuses release were not evaluated as security options. D11 Option 4 ("forbid all releases inside callbacks") widens the termination condition instead.
  5. §9.4 defines positive-finding handling (F1: migrate consumer; F3: escalate to user), but does not record how the risk is tracked if the user decides under F3 to keep the current recommendation.
- Recommendation: Create `AR-10` with accepting owner "User (pending D11 confirmation)". Explicitly state "remote peer can trigger process termination" in D11's user decision prompt. Remove SC-58 from TH-53's Controls column and mark it as no control (or diagnostic/documentation control). Evaluate the deferred-destruction alternative as an option in ADR-041. Add an F1-entry counter or diagnostic log to the legacy-style path so operators can spot the pattern early.

### V2-D-03 Key-logging build block uses a denylist
- Severity: Major (Blocking if implemented literally as written)
- Location: `plan/security/security-plan.md:249` (SC-61), `plan/architecture/adr/adr-027-secrets-random-and-keylog.md:64`
- Source text: SC-61: "Configure fails if enabled in Release, RelWithDebInfo, or MinSizeRel." ADR-027: "This option cannot be enabled when CMake build type is Release, RelWithDebInfo, or MinSizeRel (configure-step failure)."
- Why this is a defect: When `CMAKE_BUILD_TYPE` is empty (the default on single-config generators), set to a custom type (e.g., `Production`), or built with a multi-config generator (Visual Studio, Xcode, Ninja Multi-Config), the build type is either unknown at configure time or absent from the list. Key-logging code can thus enter optimized distribution artifacts. No check enforces the statement "installed packages contain only builds with this option disabled". `REQ-TLS-32` ("must not be included in release builds") is not enforced on these paths.
- Recommendation: Switch to an allowlist (allow only `Debug`; on multi-config generators either reject the option outright or compile solely under `$<CONFIG:Debug>` generator expressions). Add a G-9 gate check verifying 0 symbol references to `SSL_CTX_set_keylog_callback` across every installed/packaged artifact.

### V2-D-04 Deadline value 0 acts as a numeric "off"
- Severity: Major
- Location: `plan/architecture/adr/adr-023-bind-defaults-and-limits-surface.md:59`, `plan/security/security-plan.md:19` (PR-2), `:169` (SC-16 row; same column on SC-17~20, SC-31, SC-83), `plan/security/threat-model.md:199` (TH-41)
- Source text: ADR-023: "A deadline value of 0 means 'off'." PR-2: "'Unlimited' can be selected only via a named value and logs a warning when selected." SC-16: "0 = off (deadline rule, ADR-023 item 2)". TH-41: "Mistaking 0 for 'off' or …"
- Why this is a defect: This is an exception to PR-2. Deadlines are disabled by the bare number 0, have no named value, and emit no warning statement. While TH-41 lists "mistaking 0 for off" as a threat, its control (SC-65) specifies a warning only when `unlimited` is chosen by name; it is unspecified whether a 0 deadline emits a warning. AR-06 accepts only `unlimited`. Setting handshake deadline, header-receive timeout, idle deadline, or write-stall deadline to 0 reopens TH-02 (slow-rate attacks). This repeats the defect family of `connection_options` defaulting timeouts to 0 (`R2-C47`).
- Recommendation: Require a named value such as `deadline::off` to disable deadlines and reject 0 as a creation error. If compatibility prevents that, apply SC-65's warning and counter to 0 deadlines as well and add "deadline 0" to AR-06.

### V2-D-05 Per-remote-address cap is inactive by default and bypassed on IPv6
- Severity: Major
- Location: `plan/architecture/adr/adr-023-bind-defaults-and-limits-surface.md:77`, `plan/security/security-plan.md:53`, `:155` (SC-02), `plan/requirements/tls-protocol-security.md` `REQ-SEC-04` row 2
- Source text: ADR-023: "Concurrent connections per remote address … default is provisionally equal to the server-wide limit. Thus a single remote address can consume up to the server-wide limit, though it is not unlimited."
- Why this is a defect: When the default equals the server-wide limit, SC-02 changes no verdict in the default configuration, yet TH-01 and TH-54 list SC-02 as a mitigation. Moreover, if "remote address" means a single IP address, an IPv6 attacker easily bypasses the cap by rotating addresses within a single `/64`. No address-aggregation unit (IPv6 prefix length) is defined anywhere. Because SC-64's config-effect job tests only modified values, it fails to catch a control that does nothing at the default.
- Recommendation: Either document in TH-01's residual that "SC-02 does not trigger under default configuration" and promote it to an AR, or set the pre-`ASM-54` provisional default lower than the server-wide limit. Add an IPv6 prefix-length (e.g., `/64`) aggregation setting and define its default.

### V2-D-06 `H` is undefined when `N` is `unlimited`
- Severity: Major
- Location: `plan/architecture/adr/adr-023-bind-defaults-and-limits-surface.md:67`, `plan/requirements/tls-protocol-security.md` `REQ-SEC-04` row 36, `plan/security/security-plan.md:154` (SC-01 allows `unlimited`)
- Source text: ADR-023: "Must be >= 1 and <= `N`; out-of-range values fail at creation. `unlimited` is rejected." `REQ-SEC-04` row 36 default: `⌈N/4⌉`.
- Why this is a defect: SC-01 allows `unlimited` to be selected by name (AR-06). In that case, both `⌈N/4⌉` and the "`<= N`" bound are undefined. If an implementation sets `H = N` (which ADR-023 notes is equivalent to having no limit) or `SIZE_MAX`, in-flight handshakes become unbounded and TH-03 reopens. AR-06 accepted unlimited connection count, not unlimited `H`.
- Recommendation: Define a finite default and validation rule for `H` when `N = unlimited` in ADR-023, and add "also configure `H` explicitly" to the warning text. Add a test for this case.

### V2-D-07 OS RNG calls are placed in a swappable function table with no check confirming no swap in production builds
- Severity: Major (Blocking if the table is a mutable global in production builds)
- Location: `plan/architecture/adr/adr-011-test-seams.md:33-38`, `plan/security/security-plan.md:251` (SC-63), `:227` (SC-49), `plan/architecture/adr/adr-027-secrets-random-and-keylog.md:132`, `plan/requirements/testability-build.md:185-191` (`REQ-TST-09`)
- Source text: ADR-011: "Gather OS RNG calls `getrandom`/`arc4random_buf`/`BCryptGenRandom` into a single function table", "A decorator substituting bytes (fixed bytes) is also used only in tests; the production table passes straight through to the OS call." SC-63: "no non-cryptographic fallback, no injection". SC-49: "OS RNG calls … reside only in the single `crypto_random` implementation file". `REQ-TST-09`: "Level: Recommended".
- Why this is a defect:
  1. SC-63's "no injection" conflicts textually with ADR-011's injection point. A decorator injecting fixed bytes makes WebSocket masking keys and ticket keys predictable.
  2. The absence of the decorator in production builds rests solely on a sentence in ADR-011 item 5. `REQ-TST-09`, which forbids test hooks in production, is only "Recommended" and lacks a TH and SC. The legacy defect family `R2-C108` (exposing test-injection macros as `PUBLIC` definitions) can recur.
  3. SC-49 requires OS RNG calls to appear only in the single `crypto_random` file, whereas ADR-011 places those calls in the `sys_api` table implementation. One of the two will fail the audit job.
  4. How the table is swapped (link-time, constructor parameter, global pointer) is unspecified. If it is a global pointer, other code in the production process could overwrite it.
- Recommendation: Promote `REQ-TST-09` to Mandatory and register the threat of test hooks entering production builds as a TH (control: inspect installed artifacts for test symbols and `INTERFACE_COMPILE_DEFINITIONS`). Revise SC-63 to "no injection in production builds", and mandate a compile-time/link-time fixed mechanism for RNG in production builds. Align SC-49's file rule with ADR-011's placement.

### V2-D-08 Legacy-defect mapping table claims "all items" yet omits 13 defects
- Severity: Major
- Location: `plan/security/threat-model.md:232-234`
- Source text: "Covers all items in `summary.md` §5."
- Why this is a defect: Although that sentence narrows scope to V1 summary §5, this table is the only place in the threat model addressing legacy defects. Security-relevant defects in R2 and R1 that were omitted from V1 summary §5 never entered the threat→control chain (`TH→SC→test`). Even where reflected in requirements (§5 table), those lacking an SC are excluded from SC-64 cross-checks and mutation jobs. In particular, the following have no SC:
  - `R2-C78`: server does not require client certificates; DTLS server is always `VERIFY_NONE`.
  - `R2-C108`: `PUBLIC` definition of test-injection macros (same gap as V2-D-07).
  - `R1-C153`: HTTP/2 server blocking write stalls the I/O thread (availability).
  - `R1-C155`(b): deadlock on stop inside callback.
  - `R1-C157`: no TLS shutdown, no DTLS timer/cookie, unused `ping_interval`.
  - `R2-C112` (second half): unlocking before appending allows concurrent access to the same session.
  - `R2-C83`: `stoull` failure becomes `Content-Length: 0` (request-smuggling family).
- Recommendation: Expand §4 to "all security-relevant defects in R1 and R2" and import the rows from §5 below. For rows without an SC, either assign an SC or mark "Addressed by requirement only (outside control-linkage CI)".

### V2-D-09 Five threats specific to asynchronous runtimes are missing from the threat model
- Severity: Major
- Location: `plan/security/threat-model.md` §3 (entire TH table). Related requirements: `plan/requirements/runtime.md:328` (`REQ-IO-10`), `:446` (`REQ-IO-29`), `REQ-IO-06`·`07`, `api-migration.md` `REQ-API-27`·`33` (`R1-C155`)
- Source text: Searching the threat model and security plan for `SIGPIPE`, `CLOEXEC`, `fork`, "log injection", and `CWE-117` returned 0 hits (aside from one line in `ASM-59` on post-fork RNG behavior).
- Why this is a defect:
  1. **SIGPIPE.** Writing to a peer-closed socket kills the process—an abort triggerable by a remote peer. `REQ-IO-10` (Mandatory) and `TST-INT-09` exist, but without a TH or SC they are excluded from SC-64 mutation jobs. macOS relies on `ASM-05` (`SO_NOSIGPIPE`).
  2. **fd leakage (`CLOEXEC`).** If the application spawns child processes, listener and TLS socket fds leak to children. `REQ-IO-06`·`07` exist, but there is no threat entry.
  3. **`fork`.** `REQ-IO-29` states only "document it" and is Recommended. If a child uses parent TLS or RNG state after `fork`, key/nonce reuse can occur, with no detection mechanism.
  4. **Log injection.** Strings chosen by a remote peer (SNI, `Host`, request target, certificate subject, error details) entering logs can forge log entries via newlines and control characters (`CWE-117`). `REQ-SEC-09` covers only secret values.
  5. **Stop inside callback / reentrancy.** TB-4 mentions "reentrancy", yet there is no TH row; `R1-C155`(b) deadlock is a legacy defect.
- Recommendation: Register all five as TH entries and link existing requirements and tests as controls. For log injection, add an SC requiring control-character escaping on remote-derived strings written to logs. For `fork`, either detect PID changes and fail or promote to an AR.

### V2-D-10 No threat covers debug-only checks disappearing in release builds
- Severity: Major
- Location: `plan/architecture/adr/adr-011-test-seams.md:61` (loop-thread affinity assert), ADR-007 item 3
- Source text: Statements indicating loop-thread affinity checks are enabled only in debug builds.
- Why this is a defect: Misuse that touches connection state from the wrong thread leads to data races and lifetime errors (UAF), yet goes undetected in release builds. No threat addresses debug-vs-release behavioral differences, and no inventory lists which checks are stripped in release. A gap analogous to AR-07 (Windows race-detection gap) exists in release builds across all platforms.
- Recommendation: Add a "Checks Disabled in Release" inventory to the security plan, and either keep thread-affinity checks enabled on state-mutating public entry points in release builds (after measuring cost) or promote to an AR.

### V2-D-11 WebSocket fragmentation ordering rules (`R8-C207`) are missing from requirements
- Severity: Major
- Location: `research/r08-protocol-attack-surface.md` §3.2 WebSocket "Fragmentation" row, `plan/requirements/tls-protocol-security.md:586` (`REQ-PRT-24`)~`:628` (`REQ-PRT-31`)
- Source text: R8: "MUST: control frames must not be fragmented, fragments must arrive in order, fragments from different messages must not be interleaved." `REQ-PRT-24` mentions only "control frames > 125 bytes or fragmented".
- Why this is a defect: There is no requirement specifying how to handle continuation frames without an initial frame or new data frames arriving mid-fragmented message. Reassembly state confusion is a classic parser defect. Because R8 read this section, UT-07 (unread sections) does not cover it. Likewise, `REQ-PRT-27` does not require inbound validation for R8's Close rule "if payload is present, first 2 bytes are the status code" (1-byte Close payload, invalid incoming status codes).
- Recommendation: Add fragmentation ordering rules and inbound Close-payload validation to `REQ-PRT-24`, and seed them into the fuzz corpus without waiting for `PV-32` (`WBS-0.48`).

### V2-D-12 No forbidden-character rule for request targets and methods sent by the HTTP client
- Severity: Major
- Location: `plan/requirements/tls-protocol-security.md:438` (`REQ-PRT-08`), `plan/architecture/adr/adr-026-protocol-detail-policies.md:49` (item 2-3)
- Source text: `REQ-PRT-08`: "Outbound HTTP field names and values must not contain CR, LF, or NUL." ADR-026 2-3: "If an application passes CR, LF, or NUL in a field name or value … error."
- Why this is a defect: The request line (method, request-target) is not a header field. If an application builds a path or query from remote input, CR, LF, or SP in the request-target enables request splitting. R8's "prohibit generating malformed protocol elements" (`R8-C243`) applies to request-targets as well. The same applies to the WebSocket client handshake request-target and `Sec-WebSocket-Protocol` value.
- Recommendation: Extend `REQ-PRT-08` to "outbound start lines (token characters for method, RFC 3986 characters for request-target) and fields", and expand ADR-026 2-3's error rules and tests accordingly.

### V2-D-13 Accepting owners of AR-02 and AR-04 are unconfirmed recommendations
- Severity: Major
- Location: `plan/security/threat-model.md:284`, `:286`, `plan/charter/scope.md:67-69`, `:82`
- Source text: AR-02 accepting owner: "Scope document D10". AR-04: "Preserve legacy behavior (D10). Low confidence | Scope document D10". `scope.md` §6: "The plan adopted a recommended option for each item below and was authored on that basis."
- Why this is a defect: D10 is a recommended option awaiting user decision. While AR-01 distinguishes itself as "Scope document (user confirmed)", AR-02 and AR-04 lack that qualifier, making it read as if "compat facade plaintext default" and "bind all interfaces" are already accepted without user confirmation. D10 confirmation is also missing from the `U` list in `security-plan.md` §9.
- Recommendation: Change AR-02 and AR-04's owner to "Pending user decision (D10)" and add D10 confirmation to the `U` list or `WBS-0.2`. State plainly in the decision prompt that "consumers using the compat facade are exposed on all interfaces without TLS".

### V2-D-14 Legacy defect `R2-C78` (server client authentication) does not trace to a new control
- Severity: Major
- Location: `plan/requirements/tls-protocol-security.md:54` (`GAP-TLS-04`), `plan/security/security-plan.md` SC-41
- Source text: `GAP-TLS-04`: "TLS policy varies across transports (minimum version, meaning of `verify_peer`, server client authentication)", citing `R2-C75, R2-C78, R2-C111`.
- Why this is a defect: The §4 table links only `R2-C111` to TH-25·SC-41. The security plan does not verify whether `R2-C78`'s "DTLS server always `VERIFY_NONE`" is prevented by the `client_auth` field in the new design or whether a test verifies handshake failure when `client_auth=require` and the client presents no certificate. `REQ-TLS-15` covers client-side verification only.
- Recommendation: Add an `R2-C78` row to the §4 table and explicitly list a test row under SC-41 verifying "when server sets `client_auth=require`, a client without a certificate fails handshake", noting DTLS is after J-4.

### V2-D-15 TH↔SC cross-references are out of sync
- Severity: Minor
- Location: `plan/security/threat-model.md` TH table (lines 132–215), `plan/security/security-plan.md` §2.1~2.7 SC tables
- Source mismatches (from script cross-check):
  - Referenced by TH row, missing from SC row: TH-04→SC-29, TH-06→SC-83, TH-32→SC-81~84, TH-43→SC-74, TH-54→SC-16·SC-29·SC-36·SC-37.
  - Referenced by SC row, missing from TH row: SC-07·08→TH-13, SC-11→TH-05, SC-20→TH-12, SC-26→TH-05·08, SC-34→TH-04, SC-46→TH-24·25, SC-49→TH-17·26·44, SC-54→TH-30, SC-68→TH-14·30~33, SC-72→TH-19, SC-73→TH-21·40, SC-82→TH-07, SC-83→TH-02.
  - SCs appearing in zero TH rows: SC-26, SC-46, SC-73.
- Why this is a defect: Since the SC-64 cross-check job gates on "all document statements match without omissions", it will fail on its first run as written, and readers looking up controls from a TH row will miss some controls.
- Recommendation: Reconcile both columns and specify TH↔SC bidirectional cross-checking in the SC-64 cross-check job.

### V2-D-16 Default-off Origin check is undocumented
- Severity: Minor
- Location: `plan/requirements/tls-protocol-security.md:622` (`REQ-PRT-30`)
- Source text: "The server must allow configuring an allowed Origin list and respond with 403 to any other Origin when configured."
- Why this is a defect: With no list configured, every Origin is accepted. For a WebSocket server serving browser clients, this leaves Cross-Site WebSocket Hijacking (CSWSH) open. Because R8 marks this SHOULD (conditional), it is not a requirement violation, yet the default-off behavior appears in neither UT, AR, nor operational guidelines (§3.4).
- Recommendation: Add "Servers accepting browser clients must configure an Origin allowlist" to §3.4 operational guidelines, or promote to an AR.

### V2-D-17 AR-03 is listed in the Accepted Risks table before user decision
- Severity: Minor
- Location: `plan/security/threat-model.md:285`
- Source text: AR-03: "Revocation check off by default (TH-29) … Low confidence | User decision required (`security_plan` §9 U-2)".
- Why this is a defect: Listed in the "Accepted Risks" table while its owner is "decision required", yet the design (ADR-022 item 6) already defaults revocation checking to off before U-2 is resolved, blurring the table's meaning. Confirmed that U-2 (§9) provides the user with the necessary context (disabling revocation checks fails to block MITM attackers using stolen certificates).
- Recommendation: Add a "Status: Pending decision" column to the AR table, or keep it in UT until U-2 is confirmed.

### V2-D-18 Three R10 development-process items remain without gates
- Severity: Minor
- Location: `plan/execution/wbs.md:115` (`WBS-0.67`), `:247` (`WBS-5.12`), `:241` (`WBS-5.6`, G-8), `:131` (`WBS-0.76`), `plan/security/security-plan.md:143` (SC-71 MSVC)
- Source text: `WBS-5.12`: "A 'judgment' item from Security Plan §5.4." `WBS-5.6`: "Manual review record exists for allocation-failure paths." SC-71: "How to inspect MSVC artifacts (`/guard:cf`, etc.) is not in research (R-14)."
- Why this is a defect: Reproducible builds lack a requirement and are not gated (reducing the verification value of G-9 signing and provenance). G-8 is manual and cannot catch regressions. MSVC hardening flags have no check. Windows ASan is an experimental job (`WBS-0.12`). All are disclosed in the plan (not implicit acceptances), yet none appear in AR.
- Verified (non-defects): Fuzzing (`WBS-3.10`, `5.3`, ClusterFuzzLite), sanitizers and static analysis (`WBS-5.2`), dependency pinning and SCA (`WBS-0.10`, `5.5`), Scorecard and action SHA pinning (`WBS-5.11`), SBOM, signing, and SLSA provenance (`WBS-5.7`), `SECURITY.md` with private reporting and embargo (`WBS-5.10`), threat-model revisions (`WBS-5.9`), and private reporting of suspected legacy-module defects (`WBS-0.87`) are all tracked as WBS tasks. The relationship between D6 (regulations undecided) and SOUP artifacts is noted as "not regulatory compliance" at `security-plan.md:510`.
- Recommendation: Promote the three items to ARs or assign decision points and deadlines. For G-8, specify the conditions under which `TST-FLT-12` becomes an automatic gate.

### V2-D-19 TH-54's Controls column counts SCs that do not apply to adopted connections
- Severity: Minor
- Location: `plan/security/threat-model.md:144` (TH-54)
- Source text: Controls: "SC-01, SC-02 (adoption group), SC-16, SC-29, SC-37 (mandatory `transport_security`), SC-36 (mandatory expected name for client role)".
- Why this is a defect: The crux of TH-54 is that `H` (SC-30 family) does not apply to adopted connections and the residual rests with the application (§3.4 item 9). Listing six SCs in the Controls column makes the risk look covered. Moreover, SC-16, 29, 36, and 37 do not reference TH-54 (V2-D-15). Because adoption-group limit defaults match `connection_limits`, the SC-02 gap (V2-D-05) carries over directly.
- Recommendation: Write "`H` not applied" in the Controls column and promote the residual to an AR (owner: applications using socket adoption).

## 4. Per-Task Verdicts

### 4.1 Task 1: 54 THs and 84 SCs
- All 54 TH entries cite a control or a UT/AR reference—except TH-53, where SC-58 is not a mitigating control and no AR exists (V2-D-02).
- All 84 SC entries in §2.0a list an enforcement point (or "None (CI)" / "None (build option)") and test IDs. Test types are 61 Behavioral, 8 Demonstration, 2 Check-only, and 13 Deferred. Every test ID exists in `test-items.md` (verified by script).
- Cross-reference mismatches are covered in V2-D-15.
- Missing threats: V2-D-01 (resolver workers), V2-D-07 (test hooks), V2-D-09 (SIGPIPE, CLOEXEC, `fork`, log injection, stop inside callback), V2-D-10 (debug/release differences). Existing threats cover lifetime/UAF (TH-15, SC-56), timers (SC-16~20, one heap timer per connection), reaper (TH-53), adopted sockets (TH-54), pool exhaustion (TH-12), key logging (TH-36), and supply chain (TH-49~52). Timer-wheel abuse needs no separate threat given the one-timer-per-connection design (judgment).

### 4.2 Task 3: Secure Defaults and D10
- New API: `transport_security` and bind address are mandatory parameters with no defaults (D10, SC-37, SC-51). Verification is enabled by default (SC-35), minimum version TLS 1.2, compression and renegotiation disabled, session resumption disabled, and no 0-RTT API. These are secure defaults.
- PR-2 exceptions: deadline 0 (V2-D-04), `H` with `unlimited` (V2-D-06), per-address cap default (V2-D-05), Origin (V2-D-16).
- Residual risk records: AR-02 and AR-04 exist, though their owners are unconfirmed (V2-D-13). D10's three exceptions (deprecation warning when verification is disabled, logging actual bind address, removing `use_ssl=true` plaintext fallback) appear in ADR-022, ADR-023, SC-37, and SC-51.

### 4.3 Task 4: TH-53 and PV-41
See V2-D-02. Positive-finding handling is in `migration.md` §9.4, and `PV-41` is scheduled before API freeze (`WBS-0.8`). Both are present in the plan; what is missing are AR registration, security wording in the user decision prompt, and runtime-alternative evaluation.

### 4.4 Task 5: TLS Consistency and TLS-Disabled Builds
- Fixed settings, profiles, BIO pair, and shutdown handling (truncation detection via `SSL_RECEIVED_SHUTDOWN`) in `tls-and-protocols.md` §4 and §6 align with ADR-020~027 within the audited scope.
- TLS-disabled builds (§19.2): secure names (`wss://`, `secure_*`, `transport_security::tls`) fail at creation (`TST-INT-35`, `TST-BLD-16`, `TST-BLD-17`, `WBS-2.8`), with no plaintext fallback path found. `use_ssl=true` on the compat facade also fails (`api_compat` B-8). `crypto_random` resides in the core regardless of TLS, so `ws://` masking keys still use OS entropy without OpenSSL.
- Discrepancies: SC-63 "no injection" vs. ADR-011 RNG seam (V2-D-07), SC-61 denylist (V2-D-03).
- Unverified: full body of ADR-021.

### 4.5 Task 6: HTTP/1.1 Client and WebSocket
| R8 Defense Row | Requirement | Verdict |
|----------------|-------------|---------|
| Simultaneous TE and CL (response) | `REQ-PRT-48` | Present |
| HTTP/1.0 + TE | `REQ-PRT-52` | Present |
| Malformed CL | `REQ-PRT-49` | Present |
| Incomplete CL body | `REQ-PRT-50` | Present |
| Blank lines, CR·LF·NUL, bare CR, obs-fold | `REQ-PRT-51`, ADR-026 2-4 | Present |
| Integer overflow | `REQ-PRT-02` | Present |
| Limits and timeouts | `REQ-PRT-53`, `REQ-SEC-04` rows 29~34 | Present; row 32 body size lacks a provisional value (`WBS-0.18`) |
| Outbound simultaneous TE and CL | `REQ-PRT-54` | Present |
| Outbound CRLF injection | `REQ-PRT-08` | Fields only; missing request-target and method (V2-D-12) |
| Response decompression cap | `REQ-PRT-46`, `REQ-SEC-04` row 15 | Present (HTTP compression is after J-1) |
| WS masking (bidirectional) and key entropy | `REQ-PRT-23`, SC-63 | Present |
| WS length encoding, RSV, opcode, control frames | `REQ-PRT-24` | Present |
| WS UTF-8 | `REQ-PRT-25` | Present |
| WS size limits | `REQ-PRT-26`, `REQ-SEC-04` rows 7·8 | Present |
| WS fragmentation order and interleaving | None | V2-D-11 |
| WS Close handling | `REQ-PRT-27` | Outbound present; inbound payload validation missing (V2-D-11) |
| WS Ping flood | `REQ-SEC-04` row 27, `K_max` (row 37) | Present; row 27 lacks a provisional value |
| WS handshake validation | `REQ-PRT-28` | Present |
| WS Origin | `REQ-PRT-30` | Default-off unrecorded (V2-D-16) |
| WS TLS | `REQ-PRT-29` | Present |
| `permessage-deflate` | `REQ-PRT-31`, `REQ-PRT-46` | Present (conditional) |
| Client CONNECTING serialization | None | A client MUST per R8. Low security impact, so not raised as a finding (judgment); picked up by `PV-32` (`WBS-0.48`) |

### 4.6 Task 7: Development Process
See "Verified (non-defects)" under V2-D-18. All R10 items have WBS tasks; only the three non-gated items (reproducible builds, allocation-failure review, MSVC hardening check) remain.

### 4.7 Task 8: Evaluability of UT and AR
UT-01~07 state reasons and revisit conditions so the user can evaluate them. Among ARs, AR-02·04 (V2-D-13) and AR-03 (V2-D-17) have unclear owners. Implicit acceptances: TH-53 (V2-D-02), resolver worker exhaustion (V2-D-01), deadline 0 (V2-D-04), per-address cap default (V2-D-05), unlimited `H` (V2-D-06), TH-54 residual (V2-D-19), default-off Origin (V2-D-16), and checks stripped in release (V2-D-10).

### 4.8 Task 9: Banned Wording and Overstatement
See final paragraph of §1. No findings.

## 5. (Task 2) Legacy Defects → New Mitigations Table

Baseline: R2 and R1 claims (after applying corrections `r02-corrections.md` and `r01-corrections.md`). "§4" indicates presence in `threat-model.md` §4 table. "None" means this audit searched the entire plan and did not find it.

| Legacy Defect | Claim | §4 | Threat | Requirement | Decision | Control | Test | Verdict |
|---------------|-------|----|--------|-------------|----------|---------|------|---------|
| QUIC client cert unverified | R2-C80 | Yes | TH-20 | REQ-TLS-15 | ADR-022, ADR-025 | SC-35 | SC-35 row | Addressed |
| Missing hostname verification and SNI | R2-C79, R1-C125 | R2-C79 only | TH-22 | GAP-TLS-02 reqs | ADR-022 | SC-36 | SC-36 row | Addressed; R1-C125 is the same defect, effectively addressed |
| `wss://` plaintext, `secure_ws_*` plaintext | R2-C81, C109 | Yes | TH-23 | REQ-PRT-29, REQ-SEC-01 | ADR-022, api_compat B-8 | SC-37 | TST-INT-35 etc. | Addressed |
| Plaintext default, TLS config unused | R2-C82, C77 | Yes | TH-21, TH-40 | REQ-SEC-02, REQ-SEC-06 | D10, ADR-022 | SC-37, SC-64 | SC-64 job | Addressed (compat facade in AR-02, V2-D-13) |
| Cipher-list doc/code mismatch | R2-C76 | No | None | GAP-TLS-05 | ADR-022 (fixed settings) | SC-38, SC-40 (indirect) | Indirect | Partial; missing from §4 (V2-D-08) |
| Server omits client cert, DTLS server `VERIFY_NONE` | R2-C78 | No | TH-25 (indirect) | GAP-TLS-04 | ADR-022 | SC-41 (indirect) | Not explicit | Gap (V2-D-14) |
| TLS minimum-version mismatch | R2-C75 | Yes | TH-24 | REQ-TLS version reqs | ADR-022 | SC-38, SC-40 | Yes | Addressed |
| `verify_peer` meaning mismatch | R2-C111 | Yes | TH-25 | REQ-TLS-18, 19 | ADR-022 | SC-41 | Yes | Addressed |
| gRPC channel TLS config unused | R2-C113 | Yes | TH-23, TH-40 | REQ-SEC-01, 06 | ADR-025 (J-2) | SC-37, SC-64 | After J-2 | Addressed (deferred) |
| h2c, Insecure acceptance | R2-C40 | Yes | TH-21 | REQ-SEC-02, REQ-PRT-44 | ADR-025 item 3 | SC-73 | TST-SEC-09 | Addressed |
| HTTP/1.1 reading erased buffer after limit exceeded | R2-C112 (1st half) | Yes | TH-14 | REQ-PRT-07, REQ-SEC-07 | ADR-024 | SC-55, SC-67, SC-68 | Yes | Addressed |
| Unlocking before append allowing concurrent session access | R2-C112 (2nd half) | No | None | Per-connection serialization (`REQ-RT` family) | ADR-005 | SC-57 (indirect) | Indirect | Partial (V2-D-08) |
| `stoull` failure yielding CL 0 | R2-C83 | Partial (header validation only) | TH-06 | REQ-PRT-03, REQ-PRT-49 (response) | ADR-026 | SC-52, SC-53 | Yes | Addressed; defect omitted from §4 wording |
| WS frame length overflow | R2-C114 | Yes | TH-13 | REQ-PRT-02, 24 | ADR-024 | SC-55, SC-07, SC-08 | Yes | Addressed |
| WS keeping connection on control-frame excess / UTF-8 error, unused `max_message_size`, unchecked masking/RSV, no Origin | R2-C85 | No | None (TH-13 indirect) | REQ-PRT-23~26, 30, REQ-SEC-04 rows 7·8 | ADR-024 | SC-54, SC-07, SC-08 | Yes | Reqs and controls present; missing from §4 (V2-D-08) |
| Stack write after TLS handshake timeout | R2-C116 | Yes | TH-15 | REQ-TLS-14, REQ-SEC-07 | ADR-003, ADR-020 | SC-56 | Yes | Addressed |
| Overlapping writes on one connection | R2-C88, R1-C161, R4-C103 | Yes | TH-16 | REQ-TLS-04, REQ-BUF family | ADR-005 | SC-57 | Yes | Addressed |
| Non-serialized TLS socket writes | R1-C151, C152 | No | TH-16 (indirect) | REQ-API-15, REQ-BUF-01, 02, 05 | ADR-005 | SC-57 (indirect) | Indirect | Addressed (outside §4) |
| HTTP/2 server blocking write stalls I/O thread | R1-C153 | No | None | REQ-API-15, REQ-BUF-02, 05 | ADR-005, ADR-049 | None | None (security plan) | Gap (V2-D-08) |
| Synchronous operations | R1-C154 | No | None | ADR-049 blocking rule | ADR-049 | None | Unverified | Partial |
| Deadlock on stop inside callback | R1-C155(b) | No | None | REQ-API-27, 33, 36, 37, REQ-RT-08 | ADR-003, ADR-041, ADR-049 | None | Yes (`TST-LIFE` family, not cross-checked) | Gap (V2-D-08, V2-D-09) |
| No TLS shutdown, no DTLS timer/cookie, unused `ping_interval` | R1-C157 | Cookie only (R2-C94) | TH-10 (cookie) | REQ-TMR-01, REQ-TLS-37 | ADR-007, ADR-020 | None for shutdown | Unverified | Partial (V2-D-08) |
| Unenforced send backpressure | R1-C161, R2-C88 | Yes | TH-04, TH-40 | REQ-SEC-04 row 21 | ADR-006, ADR-044 | SC-21, SC-64 | Yes | Addressed |
| Send contract (error on cap exceeded) | R2-C115 | No | TH-04 (indirect) | REQ-SEC-04 row 21 | ADR-044 | SC-21 (indirect) | Yes | Addressed (outside §4) |
| Receive queue bounded by item count | R2-C18 | No | TH-04 (indirect) | `req_runtime` BUF | ADR-006 | Indirect | Unverified | Partial |
| No idle reaping, no plaintext TCP timeout | R2-C91 | Yes | TH-02 | REQ-SEC-04 rows 16~20 | ADR-007 | SC-16~20, SC-31 | Yes | Addressed (deadline 0 in V2-D-04) |
| Unapplied `connection_options` timeouts, `keep_alive`, `ping` | R2-C47 | No | TH-02 (indirect) | REQ-API-14, REQ-SEC-04 row 20 | ADR-023 | SC-20 (indirect) | Yes | Addressed (outside §4); default-0 family in V2-D-04 |
| Unused rate limiter | R2-C90 | Yes | TH-05 | REQ-SEC-04 | ADR-006 | SC-11, 26, 27 | Yes | Addressed (UT-01) |
| No connection-count cap | R2-C89, C49 | Yes | TH-01 | REQ-SEC-04 rows 1·2 | ADR-023 | SC-01, SC-02 | Yes | Addressed (default in V2-D-05) |
| Unenforced HTTP/2 frame/stream limits, unbounded body | R2-C86, C117 | Yes | TH-08 | REQ-PRT-11, 13, 15, 17 | ADR-025 (J-2) | SC-09~14 | After J-2 | Addressed (deferred) |
| Unbounded HTTP header chars/duplicates/request line | R2-C83, C84 | Yes | TH-06, 30, 31 | REQ-PRT-03, 05, 06, 07 | ADR-026 | SC-03~05, 52, 53 | Yes | Addressed |
| Unbounded decompression output | R2-C87 | Yes | TH-07 | REQ-PRT-46 | ADR-025 | SC-15 | After J-1 | Addressed |
| No QUIC address validation or DTLS cookie | R2-C93, C94 | Yes | TH-09, 10 | REQ-PRT-32, 34, 35, REQ-TLS-37, 38 | ADR-025 | SC-22~25 | After J-3, J-4 | Addressed (deferred) |
| Listener ignores bind address | R2-C110 | Yes | TH-39 | REQ-SEC-03 | ADR-023 | SC-51 | Yes | Addressed (compat in AR-04, V2-D-13) |
| `PUBLIC` definition of test-injection macros | R2-C108 | No | None | REQ-TST-09 (Recommended) | ADR-011, ADR-046 | None | None (audit only Recommended) | Gap (V2-D-07, V2-D-08) |
| History of lifetime defects | R2-C101 | No | TH-15 (indirect) | `req_testability_build` | ADR-003 | SC-56, SC-67 | Yes | Partial |
| Sanitizers, static analysis, coverage non-gating in CI | R2-C68~70 | Yes | TH-52 | REQ-TST-13 | - | SC-66, 67, 72 | WBS-5.2 | Addressed |
| Windows tests not run | R2-C67 | Yes | TH-19, 52 | REQ-BLD-01 | - | SC-72 | TST-BLD-12 | Addressed (AR-07) |
| Stub gRPC server documented as `production` | R2-C40, C42 | Yes | TH-40 | - | ADR-025 | SC-64, SC-73 | Yes | Addressed |

Summary: Across 38 rows, 28 are Addressed (including rows like `R2-C85` that have requirements and controls but are absent from §4), 6 are Partial, and 4 are Gaps (`R2-C78`, `R1-C153`, `R1-C155`(b), `R2-C108`). TLS shutdown in `R1-C157` is a gap within a "Partial" row. Thirteen rows are missing from §4.
