---
doc_id: "NET-ADR-018"
doc_title: "ADR-023 Bind Address Defaults, Limits Configuration Surface, and Control-Config-Test Traceability"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-023 Bind Address Defaults, Limits Configuration Surface, and Control-Config-Test Traceability

- Status: Proposed (2026-12-06, Rev 5)
- Hard to reverse: Sections 1 (bind defaults) and 2 (configuration shape) are exposed in the public API and are therefore finalized together with the API compatibility design. Section 3 (control inventory structure) is not.
- Related: `tls-and-protocols.md` Sections 7 and 8. ADR-006, ADR-007, ADR-022, ADR-024
- Inputs: `DC-09`, `DC-10`. `REQ-SEC-06`, `REQ-SEC-08`

## Context

- The existing listener discards the bind address and passes only the port, opening on all IPv4 interfaces. `local_endpoint()` returns the requested value verbatim (`R2-C110`, `R2-C92`). `REQ-SEC-03` requires binding only to the supplied address and reporting the actual bound address. The default when no address is provided is `DC-09`.
- Existing server consumers create servers using `tcp_facade`'s `server_config` (`pacs_system`, `database_server`, `common_game_server`, `R4-C03`, `R4-C32`). Whether they pass an address is not recorded in the survey. Their servers currently accept connections on all IPv4 interfaces (`R2-C110`).
- Limits: Previously, configuration fields existed without being read (`R2-C77`, `R2-C85`, `R2-C91`), or mechanisms existed without being used (`R2-C49`, `R2-C89`, `R2-C90`). `REQ-SEC-04` defines finite defaults and exceed behaviors for 28 limits. The core runtime design provides the mechanisms (ADR-006, ADR-007). The surface for receiving values was left as `DC-10` (ADR-006 Consequence 4).
- Existing tests failed to catch the gap between "defined" and "enforced" (`R2-C77`: only tests read the configuration field). `REQ-SEC-06` requires a test for each control that fails in a build with that control disabled, and `REQ-SEC-08` requires every security feature claimed in documentation to appear in the control inventory. Existing documentation claims features that do not exist (pinning, hostname verification API, `validate_origin`, Retry) (`R2-C79`, `R2-C85`, `R2-C93`).
- `REQ-API-14`: Every public configuration field must affect behavior, and values that cannot be applied must produce an error.
- Test seam: querying the actual bound address (`REQ-TST-10`).

## Options

### When no bind address is provided (`DC-09`)
- (a) Loopback. Gained: prevents accidental external exposure. Lost: existing server consumers that omit the address stop accepting external connections, and the failure only surfaces at runtime.
- (b) All interfaces. Gained: matches existing behavior. Lost: risks accidental external exposure.
- (c) Required argument. Gained: the choice is explicit in source code. Lost: source code that creates a server without an address does not compile.

### Limits configuration surface (`DC-10`)
- (a) Put all limits into a single configuration struct per server.
- (b) Have every component accept one shared limits object.
- (c) Define one limits struct per layer (connection, TLS, HTTP/1.1, WebSocket, ...) and have each component's configuration hold only the structs it needs.

### Demonstrating that controls are active (`REQ-SEC-06`)
- (A) Write tests manually for each control and verify via review.
- (B) Bind the control inventory, configuration fields, enforcement points, and tests by shared identifiers and cross-check mechanically. Verify via mutation builds that disable each enforcement point that its tests fail.
- (C) Delegate to a general-purpose mutation testing tool. No tool was selected in the survey. Without targeting enforcement points specifically, it cannot demonstrate control-to-test correspondence. Deferred (revisited in the test plan).

## Decision

### 1. Bind address: required argument (c) in the new API; preserve (b) and surface it in the compatibility facade
- Listener creation functions in the new API take the bind address as a required argument. "All interfaces" is a named value (`any_ipv4()`, `any_ipv6()`, etc.; illustrative names). Rationale: whether to expose externally is a deployment decision the library cannot make, and a default hides that decision.
- In the compatibility facade, a server configuration with an empty address binds to all interfaces as before. On listener startup, the actual bound address is logged at info level. Rationale: (a) would break three server consumers at runtime without a compile-time failure. Whether it is IPv4-only or dual-stack is decided by the I/O design (B-10).
- On either path, the listener binds only to the supplied address, and the actual address and port (kernel-assigned when port is 0) can be queried (`REQ-SEC-03`, `REQ-TST-10`).

### 2. Limits surface: per-layer limits structs (c)

```
connection_limits    : concurrent connections (server-wide, per remote address), send-queue high-water mark & cap,
                       deadlines (connect, read idle, write stall, total idle, close wait),
                       control output cap K_max (Rev 1)
tls_limits           : handshake timeout, concurrent handshaking connections H (Rev 1),
                       TLS 1.2 reservation extension E12 (Rev 1), F config value (only if PV-34 rejects the formula, Rev 1)
                       (the original "TLS shutdown wait" was merged into connection_limits close wait in Rev 1)
http1_limits         : request line, header section, header count, body, chunk extension, header receive time
websocket_limits     : message, frame, incoming Ping rate, handshake headers (reuses http1_limits)
decompression_limits : decompression output cap (follows protocol message limit)
(post-decision-point) h2_limits, quic_limits, grpc_limits, dtls_limits
```

- The default values of each struct come from the `REQ-SEC-04` table, collected in a single table in one header. Each value carries a comment citing its table row number.
- Server and client configuration structs include only the layer structs they actually use. Example: WebSocket server = `connection_limits` + `tls_limits` (when TLS is enabled) + `websocket_limits` + `http1_limits` (for handshake).
- "Unlimited" can never be a default. It can only be selected via a named value (`unlimited`), and selecting it emits a warning log on construction (`REQ-SEC-04` "finite defaults", ADR-006 Section 1).
- (Rev 4, V2-D-04) Deadlines in public limits structs do not accept 0 (construction error `invalid_argument`). Disabling a deadline requires a named value (`deadline::off`, illustrative name), which emits a warning log and increments a counter on construction just like `unlimited` (SC-65). Internally, the runtime continues to use 0 to mean "off" (ADR-007 Section 8, `REQ-TMR-06`), while the public surface translates the named value to 0. Rationale: allowing numeric 0 to disable deadlines creates an exception to "unlimited only via named value" above and lets slowloris defense disappear from a single configuration mistake. Compatibility fields follow Section 19.3 (some fields already reject `<= 0`).
- (Rev 4, `REQ-SEC-12`) Extend the rule above to all rows of the `REQ-SEC-04` table. For both limits and deadlines, 0 and negative values produce construction error `invalid_argument`. Off and unlimited can only be selected via named values (`unlimited`, `deadline::off`), emitting one warning log and incrementing one counter. Rationale: this also discards the original "size limit 0 = allow 0 bytes" rule below. The requirement's verification clause mandates a construction error for 0 on every row, and a limit allowing 0 bytes effectively disables that layer and has no practical use. The meaning of 0 in legacy compatibility fields is determined by the API design (`api-migration.md`, handed off).
- (Original wording, superseded in Rev 4) A deadline value of 0 means "off" (ADR-007 Section 8, `REQ-TMR-06`). A size/count limit of 0 means "allow 0 bytes", not "off". Rationale: reading 0 as "off" caused the legacy `max_pending_bytes=0` (unlimited, `R2-C88`). Disabling a limit uses a separate value.
- Out-of-range values (negative values, or values contradicting another limit, e.g., frame limit > message limit) produce construction errors (`REQ-API-14`).
- Fields of legacy compatibility configuration structs (`max_message_size`, `idle_timeout`, `handshake_timeout_ms`, etc.) are mapped into these structs and actually read. Fields that cannot be mapped return construction errors (`REQ-API-14`). The mapping table is produced by the API design.
- Rationale: (a) duplicates the same limits across server types, allowing defaults to diverge. (b) forces components to accept unused limits, structurally creating "unread configuration" (`REQ-API-14`). (c) ensures each layer is the sole reader of its own struct.
- Enforcement points and exceed behaviors are specified in ADR-024 and `tls-and-protocols.md` Section 8. Runtime mechanisms (connection count, send queue, deadlines) are handled by ADR-006 and ADR-007.
- **Concurrent handshaking cap `H` (Rev 1).** The mechanism is in core design ADR-006 Section 4 (Rev 3); this ADR defines only the configuration slot.
  - Slot: `tls_limits.max_handshaking` (illustrative name). Read only by TLS server listeners.
  - Default: the core design's provisional value `⌈N / 4⌉` (where `N` is the server-wide concurrent connection limit).
  - (Rev 4, V2-D-06, `REQ-SEC-04` row 36) If `N` is `unlimited` and `H` is not explicitly set, construction fails with `invalid_argument`. `H` is always finite. Test: `N = unlimited` without `H` produces a construction error; supplying `H` enforces that value. (The initial Rev 4 sentence "defaults to `⌈N/4⌉` computed from `N`'s default" was discarded to match requirement row 36.)
  - Must be between 1 and `N` inclusive; out-of-range values produce construction errors. `unlimited` is rejected. Rationale: `H = N` is equivalent to having no separate cap and is permitted, whereas values above `N` are meaningless.
  - Candidate row for the control inventory (handshake-only flood attack).
- **Control output cap `K_max` (Rev 1).** The mechanism is in core design ADR-006 Section 1-1 (B).
  - Slot: `connection_limits.control_output_limit` (illustrative). Value is either "auto" (default) or a byte count.
  - When "auto", the value is `F + R × (t + 2) + 64 KiB`. `F`, `t`, and `R` are provided by the TLS context used by the connection (ADR-020 Section 8). For non-TLS connections, `F = 0`, `t = 0`, and the default is 64 KiB (provisional). This plaintext default is proposed to the core design (`tls-and-protocols.md` Section 15 item 12).
  - If an explicit byte count is given and is less than `F + R × (t + 2)`, construction fails with an error because that formula is the lower bound for normal connections (ADR-006 Section 1-1 (B)-3).
  - `unlimited` is rejected. Rationale: allowing it would eliminate the per-connection send memory cap `C + K_max`.
  - Candidate row for the control inventory (repeated KeyUpdate/Ping from a non-reading peer).
- **`E12` (Rev 1).** Configuration value for the core design ADR-006 Section 1-1 supplement. Slot is in `tls_limits`; provisional default is 2048. Values below 256 produce a construction error. Rationale: there is no basis for setting it smaller than the TLS 1.3 value.
- **`F` config value (Rev 1, conditional).** Added to `tls_limits` only if `PV-34` rejects the formula (core design `PV-13` rule). Not added beforehand. Rationale: do not add unread configuration fields speculatively (`REQ-API-14`).
- (Rev 4, `REQ-SEC-04` row 2 Rev 10) The default for concurrent connections per remote address must be smaller than row 1 (server-wide). Per the requirements table, there is no provisional value; `WBS-0.18` measurement determines it. This ADR specifies no number. Test: assert row 2 default < row 1 default in the default configuration. Grouping unit is a single IPv4 address or a configurable IPv6 prefix length (`ASM-85`). The default IPv6 prefix length also has no provisional value per the requirements table and is determined by the same task. The Rev 4 "default /64" and "same value" sentences below are replaced by this paragraph.
- (Original wording, superseded in Rev 4) The provisional default for concurrent connections per remote address (`REQ-SEC-04` row 2) equals the server-wide limit. Thus a single remote address can consume up to the server-wide limit, though not unlimited. Rationale: setting an arbitrary low value could block legitimate users behind NAT. Finalization depends on `ASM-54` measurement.
  - (Withdrawn; replaced in Rev 4 addendum by the paragraph above) (Rev 4, V2-D-05) Consequently, in the default configuration this limit (SC-02) does not change any decision. This fact is handed off to the security plan to record as residual risk under threat TH-01.
  - (Partially withdrawn: "default /64, provisional value" and the closing sentence were replaced by the paragraph above; default prefix length has no provisional value, `WBS-0.18`) (Rev 4, V2-D-05) The grouping unit for "remote address" is configurable: a single address for IPv4, and a prefix length (default /64, provisional value) for IPv6. Rationale: counting per individual IPv6 address allows an attacker to rotate addresses within their prefix to bypass the limit. /64 is an unsubstantiated provisional value to be evaluated during `ASM-54` measurement.

### 3. Connecting control inventory, configuration fields, enforcement points, and tests (B)

![ADR-023 control inventory SC-nn traceability structure](../../assets/diagrams/adr-023-control-traceability.svg)

- **Enforcement point marker.** Security decisions (limit comparisons, verification checks, forbidden-character rejections, etc.) are wrapped in `CONTROL_POINT(SC-nn, predicate)` (illustrative name). In normal builds it returns the predicate result verbatim. In mutation builds, the specified `SC-nn` decision is forced to "allow".
- **Mechanical cross-check (CI check).** (1) Every public configuration field carrying a `control:` annotation is present in the inventory. (2) Every row in the inventory has its configuration field (if applicable), at least one enforcement point, and at least one test. (3) Every sentence in public documentation claiming a security feature references an `SC-nn`, and that `SC-nn` exists in the inventory (`REQ-SEC-08`). Missing any of the three fails CI.
- **Mutation testing.** For each `SC-nn`, at least one tagged test must fail in a build that disables its enforcement point (`REQ-SEC-06`). If none fails, the control is reported as "uncovered by tests".
- **Configuration-effect testing.** For every public configuration field, there is one test demonstrating an observable difference when a non-default value is supplied (`REQ-API-14`). For security fields, the mutation tests above serve this role as well.
- **Policy compiler outputs.** For TLS policy fields (ADR-022), the enforcement point is the corresponding row in the policy compiler's mapping table. Mutation builds skip or weaken that row's OpenSSL call.
- The contents of the control inventory (which items count as controls) are defined by the security plan (`tls-protocol-security.md` Section 5.1). This ADR defines only the structure.
- **(Rev 3: API compatibility design T-14) Same mechanism as ADR-050 Section 1.** Field annotations, enforcement points, test tags, and the cross-check job are unified into one mechanism following the ADR-050 Section 1 format.
  - Annotations are `/// control: SC-nn[, SC-mm]` or `/// control: none`. Exactly one line is placed on every public configuration field, expanding item (1) above from "annotated fields only" to "all fields".
  - Configuration-effect tests carry the `FIELD("<struct>.<field>")` tag. This serves as the mechanical check against unread fields.
  - Fields of TLS policy structs (`tls_client_policy`, `tls_server_policy`) and limits structs (`connection_limits`, `tls_limits`, `http1_limits`, `websocket_limits`) carry the same annotation line. Policy compiler mapping rows invoke OpenSSL inside `CONTROL_POINT(SC-nn, ...)`. The cross-check job therefore parses a single format.
  - The mutation tests above are not in ADR-050 and remain in place (SC-64 item (2)).

### 3-1. "Allow" mutations for application lines (Rev 5, test plan R-26)

Lines that apply settings to OpenSSL rather than evaluating a predicate (policy compiler application lines) are wrapped as `CONTROL_POINT(SC-nn, applied_value)`. In a mutation build, `applied_value` is replaced with the "permissive value" in the table below. If the control's test fails under the mutation, the test covers the control.

- Rule (judgment): The permissive value is defined as "apply the weakest value accepted by the library", not "omit the call". Rationale: for items where OpenSSL's default already matches our setting (e.g., a feature already disabled in a given version), omitting the call does not change behavior, making it impossible to distinguish a test gap from a lucky library default. Where the library default is the opposite of our setting, "omit" and "weakest value" coincide.
- When one control groups multiple calls, the marker carries an item number (`CONTROL_POINT(SC-38, 3, ...)`). Mutations are enabled one item at a time. No new control IDs are minted.

| Control | Wrapped site (policy compiler; per-connection values at transport `SSL` creation) | Uncontrolled implementation (permissive value) | Tests that must fail under mutation |
|---------|-----------------------------------------------------------------------------------|------------------------------------------------|-------------------------------------|
| SC-36 | Branch setting expected hostname and SNI during client `SSL` creation (ADR-022 Section 1, "per-connection values") | Item 1: do not set expected hostname (only chain verification remains). Item 2: do not send SNI | Item 1: `TST-INT-20` (connection fails with `hostname_mismatch` on mismatched certificate). Item 2: `TST-INT-21` (certificate selected via SNI). Enabled separately from the SC-35 (verification itself) mutation |
| SC-38 | Fixed configuration block (ADR-022 Section 2) | Item 1: set minimum version to the lowest TLS version accepted by the library. Item 2: set cipher list including non-AEAD and non-ECDHE suites. Item 3: security level 0. Item 4: do not set `SSL_OP_NO_COMPRESSION`. Item 5: do not set `SSL_OP_NO_RENEGOTIATION`. Item 6: do not clear `SSL_OP_LEGACY_SERVER_CONNECT` | Items 1, 2: `TST-INT-25`, `TST-CNF-03`, `TST-CNF-04` (connection fails against peer offering only weak version/suites). Items 3–6: `TST-INT-25` (peer offering renegotiation, compression, or weak keys). Whether OpenSSL can construct such peers is under verification in the test plan (R-30 (4)). If it cannot, that item's mutation survives, mechanically signaling a test gap |
| SC-40 | Profile-to-minimum-version mapping function (ADR-022 Section 3) | Return the global floor (TLS 1.2) for all profiles so `messaging` accepts 1.2 | `TST-INT-25`, `TST-CNF-04` (`messaging` server rejects a TLS 1.2-only peer), `TST-INT-38` (`protocol_version_mismatch`). Enabled separately from SC-38 Item 1: SC-40 governs per-profile differences; SC-38 governs the global floor |
| SC-43 | Server-context ticket configuration branch and construction check requiring rotation config when enabling tickets (ADR-022 Sections 5 and 5-1) | Item 1: when resumption is disabled, do not set ticket count 0 or `SSL_OP_NO_TICKET` (OpenSSL defaults to stateless tickets, `R7-C131`). Item 2: allow enabling tickets without rotation config and do not register the key callback | Item 1: `TST-INT-26` case "0 tickets when disabled" (`PV-23` case). Item 2: "construction error when tickets enabled without rotation config" and old-key ticket falling back to full handshake after advancing injected clock past rotation period and validity (`TST-INT-26`; if the first case is missing from that item, handed off to the test plan to add) |

- Mutation builds are test-build-only. In production builds, `CONTROL_POINT` returns the applied value unchanged and no mutation-selection symbols exist (same rule as "Enforcement point marker" above).
- If a "permissive value" is rejected by a specific library version (e.g., the lowest version is compiled out), that item's mutation is recorded as "N/A" for that version row. Rationale: a weak value the library cannot accept means the control cannot be disabled on that version.

### 4. Compatibility path bind and configuration fields (Rev 2: API compatibility design T-08, T-09)
- **T-08 accepted.** Section 1 stands unchanged. Only the new API requires the bind address. On the compatibility path—both the config-only facade and the `runtime&` overload—an empty address means all interfaces, and the actual bound address is logged at info level (SC-51). This rests on user decision D10's recommendation.
- **T-09 accepted.** Each compatibility configuration field (`R2-C20`) has four columns: new member, control (SC), handling of unmappable values (error code), and notes. The table lives in a single place—`tls-and-protocols.md` Section 19.3—and both this ADR and the API design point to it. Rationale: two tables would diverge.
- Consequences:
  - No public field becomes unread in the new implementation.
  - TCP client `timeout` (`R2-C21`) and WebSocket `ping_interval` (`R2-C47`), which were previously accepted but ignored, are now actually enforced. Added to the behavior-change list.
  - When `use_ssl=false`, TLS fields are read conditionally. Non-default values emit an info log (`REQ-API-14` interpretation, low confidence).
  - Dead configuration outside public headers (`tls_config` `R2-C77`, WebSocket `auto_reconnect` `R2-C46`) is classified S3.
- The `control: SC-nn` annotation next to each field definition follows the Control column of the Section 19.3 table. The mechanical cross-check in Section 3 verifies that annotations and table match.

Rationale:
- Previous "non-functioning controls" were missing one of configuration, enforcement, or test (`R2-C77`, `R2-C85`, `R2-C88`, `R2-C90`, `R2-C91`). Binding all three with a shared identifier makes any missing cell mechanically visible.
- Applying mutation builds directly at enforcement points proves per control that removing the control breaks a test. A general-purpose mutation tool (C) does not guarantee that correspondence.

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-SEC-03` | Satisfied (Section 1) |
| `REQ-SEC-04` | Satisfied (provides the surface in Section 2; values from the requirements table; mechanisms in ADR-006, ADR-007) |
| `REQ-SEC-06` | Satisfied (mutation tests in Section 3; application lines in Section 3-1) |
| `REQ-SEC-08` | Satisfied (documentation cross-check in Section 3) |
| `REQ-API-14` | Satisfied (construction errors in Section 2; configuration-effect tests in Section 3) |
| `REQ-SEC-12` | Satisfied (Section 2, Rev 4: 0 and negative values are construction errors; off/unlimited require named values with warning and counter). Conversion of 0 in legacy compatibility fields is delegated to API design |
| `REQ-SEC-02` intent (explicit external exposure by name) | Tension (satisfied for the new API; the compatibility facade's "all interfaces" default remains a tension) |
| `ASM-54` | Tension (unknown whether provisional limits block consumers; remains a tension until measured) |

## Consequences (Obligations and Constraints)

1. API design: new listener creation functions take bind address as a required argument. Empty address in the compatibility facade binds to all interfaces and is documented in public docs and the migration guide.
2. API design: component configurations hold per-layer limits structs as members. "Unlimited" is selectable only via a named value.
   - (Rev 1) `H`, `K_max`, and `E12` do not accept `unlimited`. `K_max` defaults to "auto" (Section 2).
3. Build design: mutation build configurations (disabling enforcement points) are test-only and must not ship in installed packages (same rule as `REQ-TST-09`).
4. Security plan: maintain the control inventory as a machine-readable table with the required columns from Section 3.
5. Test plan: place the mutation job and mechanical cross-check job as CI gates.

## Cost of Reversal

- Sections 1 and 2: Medium–high. Public function arguments and configuration struct shapes.
- Section 3: Low. Annotation and CI check structure; the inventory survives even if tooling changes.

## Pre-Verification

- `PV-34` `F` measurement (added to this section in Rev 3; relates to Rev 1 Section 2 `tls_limits`). Measure handshake output size across certificate chain lengths, key types, and client-auth CA name lists, and compare against the provisional formula for `F` (`tls-and-protocols.md` Section 3.6).
  - Result that changes the decision: if a formula cannot bound the size, add an `F` config field to `tls_limits` (the conditional field in Section 2).
- `PV-33` Control traceability prototype. Attach annotations, inventory entries, and mutation builds to three limits (WebSocket message size, connection count, handshake timeout) and one TLS policy (hostname verification). Verify that each mutation build fails a tagged test and that the mechanical cross-check catches missing cells.
  - Result that changes the decision: if many controls have decisions scattered across multiple sites and cannot be wrapped by a single marker, add a design rule to ADR-024 consolidating each control's decision into a single function.

## Conditions for Revisit

- If API design chooses a different bind-address convention (e.g., making it required on the compatibility facade as well).
- If consumer measurements (`ASM-54`) differ significantly from provisional limits.
- If the test plan adopts a general-purpose mutation tool capable of targeting enforcement points.

## Revision History

- **Rev 1 (2026-12-06).** Core design Rev 3 handed off the configuration surface for `H` and `K_max` to ADR-023 (`runtime-architecture.md` Section 15.1 item 13). Sections 1 and 3 unchanged.
  - Section 2 struct list:
    - Added `K_max` to `connection_limits`.
    - Added `H` and `E12` to `tls_limits` and reserved a conditional slot for `F`.
    - Merged `tls_limits` "TLS shutdown wait" into `connection_limits` close wait, because ADR-007 Section 8 (Rev 3) unified plaintext and TLS close waits into one deadline.
  - Added defaults, ranges, and construction-error rules for `H`, `K_max`, `E12`, and `F` in Section 2.
  - Consequence 2: listed fields that reject `unlimited`.
- **Rev 2 (2026-12-06).** Decided API compatibility design T-08 and T-09 (`api-compatibility.md` Section 14) and added Section 4. Sections 1–3 unchanged. The mapping table itself lives in `tls-and-protocols.md` Section 19.3.
- **Rev 3 (2026-12-06).** Decided API compatibility design T-14 (ADR-050 Section 1) and appended a block to Section 3. Section 3 structure unchanged; aligned annotation format and cross-check scope with ADR-050.
- **Rev 4 (2026-12-06).** Incorporated 2nd cross-review (`reviews/v2-plan/`, disposition log `arch-sec.md`). V2-D-04: made 0 a construction error for public deadlines and required a named value to disable. V2-D-05: noted that the per-remote-address limit was inactive at defaults and added IPv6 prefix grouping. V2-D-06: made omitted `H` with `N = unlimited` a construction error (requirement row 36). In the same revision, incorporated Requirements Rev 10: `REQ-SEC-12` (0 and negative values are construction errors for both limits and deadlines; discarded "0 bytes allowed" for size limits; added row to satisfaction table) and `REQ-SEC-04` row 2 (default must be < row 1; value and default IPv6 prefix determined by `WBS-0.18`; withdrew initial "/64 provisional value").
- **Rev 5 (2026-12-06).** Incorporated test plan R-26 and added Section 3-1, defining "permissive" mutations (applying the weakest value) and required failing tests for application-line controls SC-36, SC-38, SC-40, and SC-43. Sections 1, 2, and 4 unchanged.
- **Rev 5 addendum (2026-12-06).** Re-verification: marked the withdrawn "SC-02 inactive in default configuration" and "default /64, provisional value" statements in Section 2 as withdrawn. The rationale for prefix grouping (counting per individual address lets an attacker rotate addresses within a prefix) remains.
