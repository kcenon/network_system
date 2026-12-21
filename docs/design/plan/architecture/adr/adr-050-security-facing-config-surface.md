---
doc_id: "NET-ADR-034"
doc_title: "ADR-050 Security-Facing Public Surface: Control Markers on Config Fields, Verification-Disable Entry Point, and Actual Bound Address Query"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-050 Security-Facing Public Surface: Control Markers on Config Fields, Verification-Disable Entry Point, and Actual Bound Address Query

- Status: Proposed (2026-12-06, Revision 7)
- Hard to reverse: Medium for Sections 2 and 3 (public function names and signatures); Low for Section 1 (comment format and CI)
- Related: `../api-compatibility.md` Sections 10.4 and 14; ADR-022; ADR-023 Sections 1 and 3; ADR-040; ADR-046; `plan/security/security-plan.md` Section 2 (SC table), Section 3.2, Section 10.1 `R-11`; `tls-and-protocols.md` Section 16 items 3, 4, and 6

## Context

- The security plan enumerates controls as `SC-nn` and binds each control to a configuration field, handing field naming off to the API design (`security-plan.md` Section 2.0, Section 10.1 `R-11`).
- ADR-023 Section 3 structure: links `control: SC-nn` markers next to config fields, `CONTROL_POINT(SC-nn, ...)` at enforcement sites, SC-tagged tests, and documentation statements under the same identifier. Three CI jobs (cross-check, mutation, and config-effect) detect missing links (`SC-64`).
- Requirements:
  - `REQ-API-14`: Every public configuration field must affect behavior, or fail at construction if it cannot be applied.
  - `REQ-SEC-08`: Controls that are defined but non-functional are forbidden. `REQ-SEC-06`: Removing a control must cause a test to fail.
  - `REQ-SEC-03`, `REQ-TST-10`: Bind only to the specified address and allow querying the actual bound address and port (the kernel-assigned port when port 0 is requested).
  - `REQ-TLS-20`: Disabling verification must be an explicit, visible choice.
- Previously, multiple "non-functional controls" existed — configured but never enforced (`R2-C88`, `R2-C91`). The listener ignored the bind address and `local_endpoint()` returned the requested value verbatim (`R2-C110`).
- TLS design: the sole way to disable verification is a dedicated, explicitly named factory function — never a `bool` parameter. Compatibility-path `verify_cert=false` delegates to that function and carries a deprecation notice and warning (Section 16 item 3, ADR-022 Consequence 4).
- TLS fields passed by consumers: `use_ssl`, `ca_cert_path`, `verify_certificate`, `cert_path`, `key_path`, `tls_version` (`R4-C71`). `pacs_bridge` uses `secure_messaging_client(id, verify_cert)` (`R4-C74`).

## Options

### Placement of Control Markers

- (A) One fixed-format line in the header doc comment. Gains: the field definition and marker live together and change together; CI reads only the installed headers. Loses: malformed comments could be missed, so format validation is required.
- (B) A separate table (e.g., YAML) listing field paths and SCs. Gains: easy to parse mechanically. Loses: drifts out of sync when fields are added or renamed, requiring an extra cross-check.
- (C) C++ attribute or macro (`NETWORK_CONTROL(SC-01) std::size_t max_connections;`). Gains: visible to the compiler. Loses: adds library-specific macros to public headers and degrades readability of aggregate-initialized structs; only layout-preserving macros are permitted (ADR-046 Section 3).

### Disabling Verification

- (A) One named factory function on the TLS context; compatibility field `false` routes to it internally.
- (B) Keep the compatibility field separate and add the factory function only to the new API. Warnings and counters diverge across the two paths.

### Actual Bound Address

- (A) A new virtual function with a default implementation on `i_protocol_server`, shared by both the compatibility path and the new API.
- (B) Only on the new API listener. Compatibility facade consumers cannot query it.

## Decision

### 1. Control Markers Use Option (A): Fixed-Format Doc Comment

Place the following line in the doc comment immediately above every field of every public configuration struct (both compatibility config structs and new-API limit/policy structs):

```cpp
struct connection_limits {
  /// Server-wide concurrent connection limit. Excess connections are closed immediately on accept.
  /// control: SC-01
  std::size_t max_connections = /* default from REQ-SEC-04 row 1 */;

  /// Read idle deadline. 0 disables.
  /// control: SC-xx
  std::chrono::milliseconds read_idle_timeout{/* provisional value */};
};

struct client_config {                 // Compatibility config struct (baseline name preserved)
  /// If true, applies TLS; construction fails if unavailable. If false, plaintext (D10 recommendation, pending user confirmation).
  /// control: SC-37
  bool use_ssl = false;

  /// If false, constructs an insecure_no_verification context. Deprecated: emits warning log and counter.
  /// control: SC-35
  /// deprecated: tls_client_context::insecure_no_verification
  bool verify_certificate = true;

  /// Application identifier string. Unrelated to security controls.
  /// control: none
  std::string client_id;
};
```

- Format: `/// control: ` followed by a comma-separated list of `SC-nn` or `none`, exactly one line per field. Field names and values in the snippet above are illustrative; actual names follow the baseline (for compatibility structs) and ADR-023 Section 2 (for limit structs).
- Deprecated fields add a `/// deprecated: <replacement>` line. Do not attach the C++ `[[deprecated]]` attribute to the field. Rationale: the attribute warns on every line referencing the field (including lines explicitly setting the default `true`), which can break `-Werror` consumers (same rationale as ADR-044 Section 3). Warnings are emitted only at runtime when the deprecated value is actually supplied (Section 2).
- Test tags: config-effect tests (ADR-023 Section 3) carry a `FIELD("<struct>.<field>")` tag. `none` fields must also have at least one config-effect test (`REQ-API-14`).
- CI cross-check job (added to `SC-64` item (1)):
  1. Every field of every config struct in installed public headers has exactly one `control:` line.
  2. Every `SC` listed in `control:` exists in the security plan's machine-readable SC table, and every row in the SC table with a "Config Field" entry appears in some field's `control:` line.
  3. Every field has at least one test tagged with `FIELD(...)` — the mechanical check for "no unread configuration fields" (`REQ-API-14`).
  4. Every `control: SC-nn` field has at least one `CONTROL_POINT(SC-nn, ...)` in source — the mechanical check for "no non-functional controls" (`REQ-SEC-08`).
- The struct-parsing tool (e.g., libclang-based) is chosen by the test plan; this format is designed to be parseable even with line-oriented regular expressions.
- Rationale: Option (B) drifts when field names change — the exact defect class (config/behavior divergence) we are preventing. Option (C) alters the visual shape of public headers.

### 2. Disabling Verification Uses Option (A): One Named Factory Function

- New API: `tls_client_context::insecure_no_verification(...)` (name per TLS design ADR-022; signature defined by the TLS design). This is the sole public entry point for disabling verification; no `bool` parameter path is provided.
- Compatibility config `verify_certificate = false` (`R4-C71`): the factory internally creates the context via `insecure_no_verification`, emits a warning log on each creation, and increments the `SC-74` "verification-disabled context count" counter. Document its deprecation in public docs and the changelog (`REQ-MIG-11`). Do not remove this field in the first major version (consumer `pacs_system` passes it).
- `secure_messaging_client(id, verify_cert)` (`R4-C74`): not defined (ADR-040 Section 4, S3). The migration guide instructs moving `verify_cert=false` to an `insecure_no_verification` context. The TLS design also decided on removal (TLS design Section 19, `api-compatibility.md` Section 14.0 `T-13`).
- Server-side "client authentication" is not disabling verification. Fields whose meaning flips by role, such as `verify_peer`, are split into two per TLS design Section 16 item 4.

### 3. Actual Bound Address Query Uses Option (A): New Virtual Function on `i_protocol_server`

```cpp
// Illustrative: provisional name. endpoint is the IO design's public address type (IPv6 included, REQ-IO-21)
virtual Result<endpoint> bound_endpoint() const;   // Default implementation: operation_not_supported
```

- After a successful start, returns the actual address and port bound by the kernel (the chosen port when port 0 was requested). Before start or after stop, returns `server_not_started` (-660).
- Do not name it `local_endpoint`. Rationale: the legacy adapter's `local_endpoint()` had a different meaning (returning the requested value, `R2-C110`); reusing the name with a different meaning would cause migrated code to silently receive different values.
- In the new API, listener creation requires an explicit bind address (ADR-023 Section 1). In the compatibility facade, an empty address binds all interfaces and logs the actual bound address at info level on start (`SC-51`, `D10` recommendation, pending user confirmation).
- Consumer-implemented servers (`pacs_system`'s `tls_server`, `R4-C51`) compile via the default implementation (`REQ-API-03`).

### 4. Zero and Negative Values in Compatibility Config Fields (Revision 4, `REQ-SEC-12`)

In the new API, all limits and deadlines treat zero and negative values as construction errors (`invalid_argument`), and off/unlimited modes are selectable only via named values (ADR-023 Section 2 Revision 4, `REQ-SEC-12`). Values translated from compatibility fields into new members are subject to this same rule; accordingly, "translated to named off / infinite wait" below means a compatibility field's `0` enters the new member as a named value, never as numeric `0`. This section defines how legacy numeric fields in compatibility config structs (`R2-C20`) handle `0` (handed off from ADR-023 Section 2). The table covers all numeric fields in `R2-C20`; other compatibility fields (addresses, names, paths, booleans) do not have a zero-value issue.

| Compatibility Field (Default) | Legacy Meaning of `0` (Basis) | New Handling: `0` | New Handling: Negative | Behavioral Change | Warning / Counter | `D10` |
|-------------------------------|-------------------------------|-------------------|------------------------|-------------------|-------------------|-------|
| TCP client `timeout` (30s) | Validated positive only, not enforced; `<= 0` failed construction (`R2-C21`) | `invalid_argument` | `invalid_argument` | None; rejecting `<= 0` matches legacy behavior. Positive values taking effect is `C-27` | None (not translated to off) | Not affected |
| HTTP client `timeout` (30s) | Not in survey (`R2-C20` records default only) | `invalid_argument` | `invalid_argument` | `C-34` if legacy accepted `0` | None | Not affected |
| WebSocket client `ping_interval` (30s) | Never sent Pings for any value (`R2-C47`), including `0` | Translated to named off (same form as `deadline::off`; name defined by TLS design Section 19.3). Legacy no-Ping behavior preserved | `invalid_argument` (TLS design Section 19.3) | None for `0`; positive values are `C-30` | One warning log and one counter per creation (`SC-65` off-warning, `SC-74`) | Not a direct target; preserving legacy behavior aligns with `D10` recommendation (Rationale 3 below) |
| TCP pool `acquire_timeout` (30s) | Infinite wait (`R2-C44`) | Translated to named infinite wait (`pool_wait::forever`, provisional name). Infinite wait preserved | `invalid_argument`; legacy handling not in survey | None for `0`; `C-34` if legacy accepted negative | One warning log and one counter per pool creation (`SC-74`) | Not a direct target; same principle as above |
| TCP pool `pool_size` (10) | Not in survey (`R2-C44` records default only) | `invalid_argument` | `invalid_argument` (if signed) | `C-34` if legacy accepted `0` | None | Not affected |

- Rationale 1 (Rule): Fields with evidence that `0` meant "off" or "unlimited" in the legacy implementation are translated to named off/unlimited values with a warning log and counter. Fields with no such evidence, or where legacy also rejected `0`, fail at construction. Mapping `0` to the default value is not used for any field, because it would silently alter the caller's intent ("turn off") with no observable signal (adding another "unobservable change" to Section 11.2). Interpreting an undocumented `0` as "off" would fabricate an unsupported meaning, so it is surfaced as a construction error.
- Rationale 2 (Does any disabled defense leak through?): Neither field translated to off/unlimited is an inbound defense in the `REQ-SEC-04` table. `ping_interval` controls outbound Pings sent by this side; the peer Ping rate limit (row 27, `SC-27`) and idle connection limit (row 19) remain enforced independently. `acquire_timeout` is the caller's own wait duration, not a resource limit exploitable by a remote peer. Thus preserving legacy `0` as off/unlimited does not disable any remote-peer defense via numeric `0`. Compatibility fields touching `REQ-SEC-04` rows (the two `timeout` fields, `SC-20`, `SC-83`) reject `0`.
- Rationale 3 (`D10`): This choice is not a direct subject of `D10` (compatibility-layer security defaults), because these fields do not govern security defenses like plaintext defaults or bind addresses. However, the principle "preserve legacy behavior on the compatibility path and surface it with warnings" matches the `D10` recommendation. If the user confirms `D10` as "safe defaults on the compatibility layer too", revisit `ping_interval` `0` (candidate: construction error).
- Other legacy settings where `0` meant unlimited have no compatibility-path entry point: `max_pending_bytes` (default `0` = unlimited, `R2-C88`) is absent from facade config structs and all five `tcp_socket` construction sites use the default constructor (`R2-C88`); the new send limit uses ADR-044's default (behavioral change `B-1`). Unified `connection_options` deadline `0` (`R2-C47`) is not defined because the unified layer is S3 (ADR-040, compile error).
- Warning text records the field name and translated value (e.g., "`ping_interval` 0 -> off"). The counter is `SC-74`'s "compatibility fields translated to off", requested from the security plan.

### 5. Compatibility-Layer Logging (Revision 6, `TH-59`, ADR-012 Section 6)

Logs emitted by the API compatibility layer follow ADR-012 Section 6 verbatim. Any string controllable by a remote peer enters logs exclusively through the single "text field" type, which enforces length capping and `\xHH` escaping of control characters. Addresses use the address field formatted numerically from binary values. Log calls never accept raw strings.

| Log Site | Payload | Remote-Controllable Data | Handling |
|----------|---------|--------------------------|----------|
| `verify_certificate=false` warning (`C-19`, Section 2) | Field name, target hostname | Hostname (config may originate from remote input) | Hostname as text field |
| Legacy numeric field `0` warning (`C-34` family, Section 4) | Field name, translated value | None (field name is library-defined; value is numeric) | None |
| Actual bound address info log (`SC-51`, Section 3) | Address, port | None (kernel-provided binary value) | Address field |
| Inner-thread `wait_for_stop` warning (`B-23`, ADR-049) | Component kind | None | None |
| Adoption failure and bundle limit exceeded (ADR-047) | Remote address, error code | Address (`getpeername` binary value) | Address field |
| Callback exception (ADR-043 Section 4) | `what()` | User code may embed remote data in the message | Text field (one of the three in ADR-012 Section 6) |
| OS / resolver error message (ADR-048 Section 1) | OS error number and message | Resolver messages may include queried names | Text field |

- No compatibility-layer log path accepts peer data (received bytes, WebSocket Close reason text, HTTP response header values). WebSocket `closed_by_peer` logs only the numeric Close code (`api-compatibility.md` Section 16.1).
- Strings on legacy callback paths: `message()` in the error callback is a fixed English string per value (ADR-048 Section 1), so even when consumers log it (`R4-C46`), no peer data is mixed in. The observer `on_disconnected` reason string (`optional<string_view>`) carries only the error value's `message()`, never the peer's Close reason text. Rationale: that string flows into consumer logs (`messaging_system` passes it to its disconnect handler), and consumers lack this escaping mechanism. Because the survey did not record what the legacy implementation passed, this is tracked as behavioral change candidate `C-35` (needs verification) and added to `PV-40` (Revision 7). If the legacy implementation passed the peer's Close reason and a consumer uses it outside logging, switch to passing the Close reason after text-field sanitization.
- Test: inject newlines, `\x1b`, and strings of 257+ bytes into each text-field site in the table above and verify that log lines do not split and that escaping and truncation occur (same harness as ADR-012 Section 6).

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-API-14`, `REQ-SEC-08`, `REQ-SEC-06` | Satisfied (mechanically verified by the CI check in Section 1) |
| `REQ-TLS-20` | Satisfied (Section 2) |
| `REQ-SEC-03`, `REQ-TST-10` | Satisfied (Section 3); binding to all interfaces in the compatibility facade remains a tension under the `D10` recommendation (`AR-04`; acceptance requires user confirmation) |
| `REQ-API-03` | Satisfied (the new virtual function has a default implementation) |
| (`TH-59` log forging, no requirement) | Satisfied (Section 5: compatibility-layer logs also use the text-field type from ADR-012 Section 6; judgment-based) |
| `REQ-SEC-12` | Satisfied (Section 4: conversion of compatibility field `0`); the two fields mapping `0` to off/unlimited emit a warning log and increment a counter, and the rest fail at construction |
| `REQ-MIG-11` | Tension: the compatibility field in Section 2 carries a deprecation marker and changelog entry, but does not emit a compiler warning |

## Consequences (Obligations and Constraints)

1. The test plan integrates the CI cross-check job from Section 1 into the `SC-64` gate.
2. Request that the security plan's SC table populate its "Config Field" column in a machine-readable format (`struct.field`) (`api-compatibility.md` Section 14 `T-16`).
3. Tests: verify that `bound_endpoint()` returns a non-zero port when bound to port 0, and that a server bound to a specific address does not accept connections on other interfaces (`REQ-SEC-03`).
4. (Revision 4) Tests: pass `0` and negative values to every row in Section 4's table and verify the specified handling; verify that the two fields translated to off/unlimited emit one warning log and increment one counter (`REQ-SEC-12` verification); verify that `ping_interval` `0` sends no Pings.

## Cost of Reversal

Medium for Sections 2 and 3 (public function names). Low for Section 1 (the comment format can change together with its tooling).

## Pre-Verification

- Verification item in `PV-40` (ADR-043): legacy value and consumer usage of the observer `on_disconnected` reason string (Section 5, `C-35`, Revision 7). Decision-changing findings are in ADR-043's Pre-Verification section.
- `PV-52` Legacy handling of `0` in numeric fields (Revision 5, Section 4, assumption `ASM-35`).
  - What to look for: statically read the validation code in `784f226` for `http_client` config (`timeout`) and `connection_pool` (`pool_size`, `acquire_timeout`), including whether HTTP facade `validate_*_config()` (`R2-C19`) checks these fields. Search the 7 consumers' configurations for any call passing `<= 0` or negative values to these fields.
  - What to run: execute `784f226` with HTTP `timeout` `0` and negative, `pool_size` `0`, and `acquire_timeout` negative, recording construction results (error code, or post-success behavior: no wait, infinite wait, immediate failure).
  - Findings that would change the decision: if the legacy implementation accepted `0` (or negative) to mean "off" or "unlimited", change that row in Section 4 from construction error to named off/unlimited (with warning log and counter) and remove it from `C-34`. If legacy rejected it, remove that field from `C-34` and mark "no behavioral change". If legacy accepted it with a meaning other than off (e.g., substituting the default), keep construction error and record the legacy meaning in `C-34`.

## Conditions for Re-Evaluation

- The tool selected by the test plan cannot parse the comment format.
- The TLS design changes the name or location of the verification-disable factory function.
- The IO design finalizes its public address type (`endpoint` in Section 3).
- `PV-52` produces any of the findings above (Section 4).
- `PV-40`'s reason-string check shows legacy Close-reason forwarding and consumer usage (Section 5).

## Revision History

- Revision 2 (2026-12-06): Updated the `secure_messaging_client` sentence in Section 2 after TLS design Section 19 decided to remove `T-13`. The meaning of "deprecation warning" (runtime log and counter, `/// deprecated:` comment) matches TLS design Section 19.8.
- Revision 3 (2026-12-06): Incorporated second-pass audit decision `J1`. Marked `D10` as "recommendation (pending user confirmation)" and noted that acceptance of `AR-04` requires user confirmation. Decision unchanged.
- Revision 4 (2026-12-06): Added Section 4 handling `0` in compatibility fields, handed off by `REQ-SEC-12` (Requirements Revision 10) and ADR-023 Section 2 Revision 4. Mapped `ping_interval` and `acquire_timeout` (where legacy `0` meant off/unlimited) to named off/infinite wait with warnings and counters, and made the two `timeout` fields and `pool_size` (lacking evidence or rejected in legacy) construction errors without falling back to defaults. Added Consequence 4.
- Revision 5 (2026-12-06): Following Migration Plan `R-23`, added pre-verification `PV-52` (legacy handling of HTTP `timeout`/`pool_size` `0` and `acquire_timeout` negative, `ASM-35`), replacing the initial "No pre-verification". Section 4's decision may change based on `PV-52`.
- Revision 6 (2026-12-06): Added Section 5 for the hand-off from Core Design ADR-012 Section 6 (Revision 5, `TH-59`). Tabulated compatibility-layer log sites, enforcing text-field typing for remote-controllable strings and address-field typing for addresses. Excluded peer Close reason text from observer `on_disconnected` reason strings (judgment).
- Revision 7 (2026-12-06): Tracked the Section 5 reason-string judgment as behavioral change candidate `C-35` (needs verification) and attached its check to `PV-40` (ADR-043), documenting decision-changing findings and the fallback (passing text-field-sanitized Close reason).
