---
doc_id: "NET-SECU-004"
doc_title: "network_system Security Plan"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "SECU"
---

# network_system Security Plan

> Document location: `plan/security/security-plan.md`. Control IDs `SC-nn` are defined by this document. Threats `TH-nn`, unmitigated threats `UT-nn`, and accepted risks `AR-nn` are in `threat-model.md`.
> Date: 2026-12-06. Conventions: `meta/plan-conventions.md`. Revision history is at the end of the document.
> This document does not claim "compliance" with any standard or regulation. Within the scope covered by the research, it states only that "this item is supported." Schedules and effort estimates are omitted. This document does not mint test item IDs (`TST-`); it points to the "Verification" line of requirements. Starting from Revision 1, it cites only the test item IDs created by the test plan (§2.0a).

## 0. How to Read This Document

- "New work": A control or procedure that must be newly built in the new repository. Under `meta/plan-conventions.md` §6, even if something similar existed in the legacy repository, it is counted as new work if porting/reimplementation is required. The fact that something existed previously is recorded via its claim ID.
- "Provisional value": A numeric value without direct empirical backing. Its finalization method is noted alongside it.
- "Judgment": A decision that does not follow directly from evidence. Its rationale is attached.
- The control catalog (§2) lists only controls actually enforced by code or CI. Items that are only documented recommendations are placed in §3.4 "Operational Guidelines."

## 1. Security Principles

| ID | Principle | Basis | Controls Enforcing This Principle |
|----|-----------|-------|-----------------------------------|
| PR-1 | Do not keep controls that are only defined and not enforced. Every security configuration field has an enforcement point and a test | `R2-C77`, `R2-C82`, `R1-C161`, `R2-C90`, `REQ-SEC-06`, ADR-023 item 3 | SC-64 |
| PR-2 | Every limit has a finite default. "Unlimited" can be chosen only via a named value, and choosing it emits a warning. (Rev. 2) The same applies to deadlines: 0 and negative values for limits and deadlines are construction errors, and disabling is chosen only via a named value | `R8-C01`, `R2-C89`, `R2-C91`, `R2-C47`, `REQ-SEC-04`, `REQ-SEC-12`, ADR-023 item 2 (Rev. 4) | SC-01~SC-34, SC-79~SC-84, SC-65 |
| PR-3 | Names signifying "security" (`wss://`, `https://`, `secure_*`, `use_ssl=true`) never operate in plaintext. They either apply TLS or return a construction error | `R2-C81`, `R2-C109`, `R2-C113`, `REQ-SEC-01`, ADR-022 item 8 | SC-37 |
| PR-4 | Verification is enabled by default. There is only one explicitly named factory function to disable it, and using it logs a warning and increments a counter | `R2-C79`, `R2-C80`, `R7-C09`, `REQ-TLS-15`, `REQ-TLS-20` | SC-35, SC-36 |
| PR-5 | TLS policy is determined in one place (the policy compiler). Users cannot pass raw cipher strings | `R2-C75`, `R2-C111`, ADR-022 | SC-38, SC-39, SC-40 |
| PR-6 | Code that parses remote input lives in an I/O-free core, with one fuzz target per core | `R9-C12`, `R9-C13` (fuzz targets must be deterministic), `R2-C60` (no legacy HTTP/1.1 or WebSocket fuzz target), ADR-024 | SC-55, SC-68 |
| PR-7 | Failures stay contained within that connection. An error, limit breach, or callback exception on one connection does not stop other connections | `REQ-SEC-05`, ADR-009 item 5, ADR-024 item 4 | SC-55, SC-69 |
| PR-8 | Secrets never leave into logs, metrics, or error strings. Key logging cannot be enabled in release builds | `R7-C119`, `R7-C123`, `REQ-SEC-09`, `REQ-TLS-32`, `REQ-TLS-33` | SC-59~SC-63 |
| PR-9 | Quality gates block merges. `continue-on-error` and unrecorded skips are prohibited | `R2-C68`, `R2-C69`, `R2-C70`, `R10-C31`, `REQ-BLD-02`, `REQ-BLD-03` | SC-66, SC-67, SC-68, SC-72 |
| PR-10 | Out-of-scope protocols have no public API. What cannot be invoked is not an attack surface | `R2-C40`, `R2-C42`, ADR-025 item 3 | SC-73 |
| PR-11 | Dependencies are version-pinned, and advisories and end-of-life dates are tracked | `R7-C83`, `R7-C88`, `R10-C31`, `R10-C49`, `REQ-BLD-14` | SC-50, SC-77, SC-78 |

## 2. Control Catalog

### 2.0 Column Definitions

- **TH**: Threats mitigated. **REQ**: Requirements. **ADR**: Architecture decisions.
- **Config Field / Default**: In the tables below, this column states only the struct and default value. Configuration fields in `struct.field` format have their authoritative source in §2.0a (Rev. 1).
- **Disable**: "Not allowed" means it cannot be disabled via configuration. "unlimited" means it can be lifted only via a named value (with a warning log and metric). (Rev. 2) The same applies to `deadline::off` (example name) for deadlines; 0 is a construction error, not disablement (ADR-023 item 2 Rev. 4). "Selectable" means it can be changed via a policy field. "Build" means it changes only via build configuration.
- **Test**: Points to the requirement's "Verification" line. Under ADR-023 item 3, every row is subject to a `CONTROL_POINT(SC-nn, ...)` enforcement point, tests tagged with the same SC ID, and three CI jobs (cross-check, mutation, configuration-effect). Therefore this column lists only what is needed in addition to the requirement's verification line. (Rev. 2, V2-C-20) Exceptions: rows whose §2.0a Config Field cell is "None (CI)" or "None (build option)" and rows in §2.7 have CI gates or build configurations as their enforcement points, so they have no `CONTROL_POINT`. Structural controls rather than predicate checks (SC-46, SC-56, SC-57, SC-58, SC-63, SC-69, etc.) also have no predicate to disable via `CONTROL_POINT`. The "disable method" for each such row (mutation point, bad-implementation switch, artifact-modification demonstration, or N/A with rationale) is specified per row in the test plan (§10.1 R-19, `REQ-SEC-06` verification in Requirements Rev. 10).
- **Status**: All are "New work." Where something similar existed in the legacy repository, the claim ID is attached.
- "Conditional (J-n)" marks rows whose enforcement point comes into existence when that decision point opens. Before it opens, there is no public API and thus no entry point (ADR-025 item 3). They are kept in the table so controls are not omitted when the decision point opens.

### 2.0a Machine-Readable Source: Config Fields, Conditionality, and Tests (Rev. 1)

The machine-readable SC table for SC-64 is the combination of this section and the tables in §2.1~§2.7. The cross-check job (ADR-023 item 3, ADR-050 item 1 four checks, `TST-SEC-01`) reads the columns below.

- **Config Field**: Uses `struct.field` format (ADR-050 item 1). Fields whose names are not yet finalized in design are written as `<TBD: meaning>`. Final names are assigned by the API design, at which point only this cell changes (SC numbers do not change). "Example name" indicates an illustrative name from an ADR that is not yet finalized. Rows marked "None" are exempt from ADR-050 cross-check #2 ("every row with a Config Field cell appears in some field's `control:` annotation"). Controls for compatibility configuration fields follow the table in `tls-and-protocols.md` §19.3.
- **Conditional**: Rows whose enforcement point exists only after decision points (J-1~J-4) open. For rows where this column is non-empty, the cross-check job does not treat "no enforcement point" or "only Deferred tests" as a failure (Test Plan §12 R-10). Once the decision point opens, this cell is cleared; from that point onward, missing enforcement points or behavioral tests cause a failure. "Partial" means only some predicates in the row are conditional (SC-40).
- **Tests/Checks**: Aggregates the "Control" column from `plan/test/test-items.md`. The "Test" column in §2.1~§2.7 points to requirement verification lines, whereas this column points to the test items executing those verification lines. Re-extracted from the current "Control" column of the test plan in the Rev. 1 addendum. Tests sent back under R-13 and R-14 are now included in this column.
- **Kind**: Classification from Test Plan §3.6. (Rev. 2 regeneration) Behavioral 62, Demonstration 14, Deferred 13, Total 89 (matching Test Plan §3.6). "Cross-check only" and "No test" are 0. For Behavioral controls, the disable method is shown in parentheses: `V` = `CONTROL_POINT` predicate mutation (47), `S` = bad-implementation switch (15). The four policy-compiler application rows (SC-36, SC-38, SC-40, SC-43) entered `V` via the "weakest-value mutation" defined in ADR-023 item 3-1 (Rev. 5). Changes in Rev. 2 (Test Plan §3.6): SC-64, SC-68, SC-75, SC-77, SC-61, and SC-85 are Demonstration (SC-75 and SC-77 moved from Cross-check only; SC-64 and SC-68 moved from Behavioral), and SC-86~SC-89 are Behavioral. Changes in Rev. 1 addendum: SC-06 moved from Behavioral to Deferred (Test Plan R-23), SC-50 moved from Demonstration to Behavioral (`TST-INT-36`), SC-71 moved from Cross-check only to Demonstration (build without hardening), and SC-74 had its "partial" marker removed. No row lacks control coverage.

| SC | Config Field (`struct.field`) | Conditional | Tests/Checks (`plan/test/test-items.md`) | Kind (Test Plan §3.6) |
|----|-------------------------------|-------------|------------------------------------------|------------------------|
| SC-01 | `connection_limits.max_connections` (ADR-050 example name) | - | `TST-SIM-09`, `TST-INT-34`, `TST-INT-37`, `TST-SEC-05` | Behavioral (V) |
| SC-02 | `connection_limits.<TBD: concurrent connections per remote address>`. Default is smaller than row 1 (value set by `WBS-0.18`), IPv6 aggregated by prefix (ADR-023 item 2 Rev. 4) | - | `TST-SIM-09`, `TST-INT-34`, `TST-INT-37` | Behavioral (V) |
| SC-03 | `http1_limits.<TBD: request line>` | - | `TST-UNIT-07` | Behavioral (V) |
| SC-04 | `http1_limits.<TBD: header section>` | - | `TST-UNIT-07`, `TST-SEC-05` | Behavioral (V) |
| SC-05 | `http1_limits.<TBD: header count>` | - | `TST-UNIT-07` | Behavioral (V) |
| SC-06 | `http1_limits.<TBD: body>` | J-1 | `TST-HLD-02` | Deferred |
| SC-07 | `websocket_limits.<TBD: message>` | - | `TST-UNIT-19` | Behavioral (V) |
| SC-08 | `websocket_limits.<TBD: frame>` | - | `TST-UNIT-19` | Behavioral (V) |
| SC-09 | `h2_limits.<TBD: concurrent streams>` | J-2 | `TST-HLD-04` | Deferred |
| SC-10 | `h2_limits.<TBD: max frame>` | J-2 | `TST-HLD-04` | Deferred |
| SC-11 | `h2_limits.<TBD: high-cost frame rate>` | J-2 | `TST-HLD-04` | Deferred |
| SC-12 | `h2_limits.<TBD: post-limit extra decoding>` | J-2 | `TST-HLD-04` | Deferred |
| SC-13 | `grpc_limits.<TBD: message>` | J-2 | `TST-HLD-05` | Deferred |
| SC-14 | `grpc_limits.<TBD: metadata>` | J-2 | `TST-HLD-05` | Deferred |
| SC-15 | `decompression_limits.<TBD: decompressed output>` | J-1 | `TST-HLD-03` | Deferred |
| SC-16 | `tls_limits.<TBD: handshake timeout>` | - | `TST-SIM-26`, `TST-INT-34`, `TST-INT-42` | Behavioral (V) |
| SC-17 | `connection_limits.<TBD: close wait>` | - | `TST-SIM-03`, `TST-IOP-03` | Behavioral (V) |
| SC-18 | `http1_limits.<TBD: header receive timeout>` | - | `TST-SEC-05` | Behavioral (V) |
| SC-19 | `connection_limits.read_idle_timeout` (ADR-050 example name), `connection_limits.<TBD: total idle>` | - | `TST-SIM-03` | Behavioral (V) |
| SC-20 | `connection_limits.<TBD: connect establishment>`. Compat: `timeout` in TCP client / HTTP client config (§19.3) | - | `TST-CON-05`, `TST-SIM-03`, `TST-SIM-36` | Behavioral (V) |
| SC-21 | `connection_limits.<TBD: send high watermark>`, `connection_limits.<TBD: send cap>`. Compat: send saturation policy (ADR-044 item 2) | - | `TST-SIM-08`, `TST-PERF-07`, `TST-API-13` | Behavioral (V) |
| SC-22 | `quic_limits.<TBD: CRYPTO buffer>` | J-3 | `TST-HLD-06` | Deferred |
| SC-23 | `quic_limits.<TBD: active_connection_id_limit>` | J-3 | `TST-HLD-06` | Deferred |
| SC-24 | `quic_limits.<TBD: server connection count>` | J-3 | `TST-HLD-06` | Deferred |
| SC-25 | `dtls_limits.<TBD: pending connection count and wait time>` | J-4 | `TST-HLD-07` | Deferred |
| SC-26 | `grpc_limits.<TBD: ping interval and strikes>` | J-2 | `TST-HLD-05` | Deferred |
| SC-27 | `websocket_limits.<TBD: incoming Ping rate>` | - | `TST-UNIT-20`, `TST-SIM-36` | Behavioral (V) |
| SC-28 | `http1_limits.<TBD: chunk extension>` | - | `TST-UNIT-07` | Behavioral (V) |
| SC-29 | `connection_limits.control_output_limit` (ADR-023 example name). Send side: `websocket_options.ping_interval` (§19.3) | - | `TST-SIM-27`, `TST-INT-34`, `TST-PERF-07` | Behavioral (V) |
| SC-30 | `tls_limits.max_handshaking` (ADR-023 example name) | - | `TST-PERF-03`, `TST-PERF-06`, `TST-SEC-04`, `TST-SEC-05` | Behavioral (V) |
| SC-31 | `connection_limits.<TBD: write stall>` | - | `TST-SIM-03` | Behavioral (V) |
| SC-32 | None (runtime fixed value) | - | `TST-SIM-19`, `TST-INT-44` | Behavioral (V) |
| SC-33 | None (runtime fixed value) | - | `TST-FLT-11` | Behavioral (V) |
| SC-34 | None (design fixed, row 35) | - | `TST-SIM-07`, `TST-SIM-28`, `TST-PERF-07` | Behavioral (V) |
| SC-35 | `tls_client_policy.server_auth`. Compat: `client_config.verify_certificate` (ADR-050 example name, baseline `R2-C20`) | - | `TST-SIM-33`, `TST-INT-35`, `TST-INT-19`, `TST-INT-31` | Behavioral (V) |
| SC-36 | None (expected name in connect target / adoption options is a parameter). Compat: TCP client `host` | - | `TST-INT-20`, `TST-INT-21` | Behavioral (V) |
| SC-37 | `client_config.use_ssl` (ADR-050 example name). Compat: `use_ssl` in TCP server / HTTP client config (struct names from baseline `R2-C20`) | - | `TST-SIM-38`, `TST-INT-35`, `TST-INT-18`, `TST-BLD-16` | Behavioral (S) |
| SC-38 | None (fixed settings) | - | `TST-INT-25`, `TST-CNF-03`, `TST-CNF-04` | Behavioral (V) |
| SC-39 | Compat config `cipher_list`, TCP server config `tls_version` (struct names from baseline) | - | `TST-UNIT-02` | Behavioral (V) |
| SC-40 | `tls_client_policy.min_version`, `tls_server_policy.min_version`, `tls_*_policy.<TBD: profile>`. Compat: `tls_version` | Partial (J-3, J-4) | `TST-INT-38`, `TST-INT-25`, `TST-CNF-04` | Behavioral (V), partial |
| SC-41 | `tls_server_policy.client_auth` | - | `TST-INT-22`, `TST-INT-23` | Behavioral (V) |
| SC-42 | `tls_client_policy.revocation`, `tls_server_policy.revocation` | - | `TST-INT-24` | Behavioral (V) |
| SC-43 | `tls_server_policy.<TBD: session resumption>`, `tls_server_policy.<TBD: ticket key rotation interval>` | - | `TST-FLT-13`, `TST-INT-26` | Behavioral (V) |
| SC-44 | None (no API) | - | `TST-INT-27` | Behavioral (S) |
| SC-45 | `tls_client_policy.<TBD: trust anchors>`. Compat: TCP client `ca_cert_path` | - | `TST-INT-32` | Behavioral (V) |
| SC-46 | None | - | `TST-INT-03` | Behavioral (S) |
| SC-47 | None | - | `TST-SIM-24`, `TST-SIM-25` | Behavioral (V) |
| SC-48 | None | - | `TST-SIM-23`, `TST-FUZ-09`, `TST-CNF-03` | Behavioral (S) |
| SC-49 | None (CI) | - | `TST-BLD-15` | Demonstration |
| SC-50 | None | - | `TST-INT-36`, `TST-BLD-04`, `TST-BLD-05` | Behavioral (V) |
| SC-51 | None (required parameter in new API). Compat: server config address (empty = all interfaces) | - | `TST-INT-17`, `TST-INT-33` | Behavioral (V) |
| SC-52 | None | - | `TST-UNIT-04`, `TST-UNIT-08`, `TST-UNIT-24`, `TST-UNIT-09`, `TST-UNIT-10`, `TST-UNIT-11`, `TST-UNIT-12`, `TST-UNIT-14`, `TST-CNF-06` | Behavioral (V) |
| SC-53 | None | - | `TST-UNIT-05`, `TST-UNIT-06`, `TST-UNIT-09`, `TST-UNIT-13`, `TST-CNF-06` | Behavioral (V) |
| SC-54 | None. Compat: WebSocket server `path` (§19.3) | - | `TST-UNIT-16`, `TST-UNIT-17`, `TST-UNIT-18`, `TST-UNIT-20`, `TST-UNIT-21`, `TST-UNIT-25`, `TST-SIM-37`, `TST-CNF-01`, `TST-CNF-02` | Behavioral (V) |
| SC-55 | None | - | `TST-UNIT-07`, `TST-UNIT-15`, `TST-UNIT-16`, `TST-UNIT-19`, `TST-SIM-35`, `TST-FUZ-01`, `TST-FUZ-02`, `TST-FUZ-03`, `TST-FUZ-04`, `TST-FUZ-05`, `TST-FUZ-06`, `TST-FUZ-07`, `TST-PERF-02`, `TST-SEC-07` | Behavioral (V) |
| SC-56 | None | - | `TST-CON-08`, `TST-FLT-07`, `TST-FLT-08`, `TST-FLT-09`, `TST-SIM-26`, `TST-INT-42`, `TST-LIFE-11` | Behavioral (S) |
| SC-57 | None | - | `TST-SIM-21`, `TST-SIM-27`, `TST-SIM-30`, `TST-SIM-31`, `TST-INT-04`, `TST-INT-41` | Behavioral (S) |
| SC-58 | None | - | `TST-LIFE-01`, `TST-LIFE-02`, `TST-LIFE-08`, `TST-LIFE-10`, `TST-LIFE-11`, `TST-LIFE-12`, `TST-BLD-08` | Behavioral (S) |
| SC-59 | None | - | `TST-SIM-39`, `TST-SEC-06`, `TST-SEC-11` | Behavioral (V) |
| SC-60 | `tls_client_policy.cleanse_plaintext`, `tls_server_policy.cleanse_plaintext` (struct placement is a judgment), `tls_server_policy.<TBD: credentials>`. Compat: TCP server `cert_path`, `key_path` | - | `TST-SEC-10` | Behavioral (S) |
| SC-61 | None (build option `NETWORK_TLS_KEYLOG`) | - | `TST-SEC-08` | Demonstration |
| SC-62 | None | - | `TST-SEC-08` | Behavioral (S) |
| SC-63 | None | - | `TST-UNIT-17`, `TST-FLT-13`, `TST-BLD-15`, `TST-BLD-18` | Behavioral (S) |
| SC-64 | None (CI) | - | `TST-SEC-01`, `TST-SEC-02`, `TST-SEC-03` | Demonstration |
| SC-65 | All fields of limit structs (value rules) | - | `TST-UNIT-02`, `TST-SIM-36`, `TST-SEC-04` | Behavioral (V) |
| SC-66 | None (CI) | - | `TST-CHK-05` | Demonstration |
| SC-67 | None (CI) | - | `TST-BLD-06`, `TST-BLD-11` | Demonstration |
| SC-68 | None (CI) | - | `TST-FUZ-08`, `TST-BLD-10`, `TST-BLD-11` | Demonstration |
| SC-69 | `runtime_options.<TBD: callback exception handler>` | - | `TST-SIM-17`, `TST-INT-40` | Behavioral (S) |
| SC-70 | `runtime_options.<TBD: warning rate>` | - | `TST-SIM-32`, `TST-PERF-05` | Behavioral (V) |
| SC-71 | None (CMake presets) | - | `TST-BLD-13` | Demonstration, partial (MSVC) |
| SC-72 | None (CI) | - | `TST-BLD-11`, `TST-BLD-12` | Demonstration |
| SC-73 | None | - | `TST-SEC-09`, `TST-BLD-16` | Demonstration |
| SC-74 | None (metrics) | - | `TST-SIM-09`, `TST-SIM-25`, `TST-SIM-26`, `TST-SIM-27`, `TST-SIM-36`, `TST-INT-36`, `TST-INT-37`, `TST-INT-19`, `TST-INT-31`, `TST-SEC-04`, `TST-SEC-05`, `TST-SEC-08` | Behavioral (S) |
| SC-75 | None (CI) | - | `TST-CHK-06` | Demonstration |
| SC-76 | None (release) | - | `TST-CHK-07` | Demonstration |
| SC-77 | None (release) | - | `TST-CHK-08` | Demonstration |
| SC-78 | None (CI) | - | `TST-CHK-09` | Demonstration |
| SC-79 | `http1_limits(client).<TBD: response status line>` | - | `TST-UNIT-15` | Behavioral (V) |
| SC-80 | `http1_limits(client).<TBD: response header section>` | - | `TST-UNIT-15` | Behavioral (V) |
| SC-81 | `http1_limits(client).<TBD: response header count>` | - | `TST-UNIT-15` | Behavioral (V) |
| SC-82 | `http1_limits(client).<TBD: response body>` | - | `TST-UNIT-15` | Behavioral (V) |
| SC-83 | `http1_limits(client).<TBD: response header receive timeout>`. Compat: HTTP client `timeout` | - | `TST-SIM-29`, `TST-SIM-36` | Behavioral (V) |
| SC-84 | `http1_limits(client).<TBD: response chunk extension>`, `http1_limits(client).<TBD: response chunk line>` | - | `TST-UNIT-15`, `TST-UNIT-11` | Behavioral (V) |
| SC-85 | None (CI, installed artifact inspection) | - | `TST-BLD-18` | Demonstration |
| SC-86 | None | - | `TST-INT-09` | Behavioral (S) |
| SC-87 | None | - | `TST-CON-09` | Behavioral (S) |
| SC-88 | None | - | `TST-SIM-14`, `TST-SIM-16`, `TST-INT-13` | Behavioral (S) |
| SC-89 | `websocket_server_options.<TBD: allowed Origin list>` | - | `TST-UNIT-26` | Behavioral (V) |

**Partially covered controls and verification methods for remaining parts.** (Rev. 2 regeneration) Follows the "partially covered predicates" list in Test Plan §3.6. Kind counts are per control and are counted separately from this table.

| SC | Covered Part | Remaining Part | Verification Method |
|----|--------------|----------------|---------------------|
| SC-38 | Minimum version, suites, `renegotiation_info`, renegotiation rejection, no compression, security level 2 (`TST-INT-25`). Disable method is application-row mutation (`V`, ADR-023 item 3-1) | Needs verification of whether an OpenSSL peer can be constructed to offer renegotiation, compression, or weak keys (Test Plan R-30 (4)). If not, those predicates remain a gap | Result of Test Plan R-30 (4) |
| SC-40 | Messaging and standard profiles (`TST-INT-25`, `TST-CNF-04`). Per-path profile mapping and version mismatch (`TST-INT-38`) | Datagram and QUIC profiles | When J-4 and J-3 open, add profile floor tests to `TST-HLD-07` and `TST-HLD-06`. The "Partial" value in the Conditional column lets the cross-check job pass until then |
| SC-42 | CRL and OCSP stapling hard/soft fail (`TST-INT-24`) | Method for building a test server that attaches a staple needs confirmation | Test plan |
| SC-50 | Configure-time version floor (`TST-BLD-04`), three-version builds (`TST-BLD-05`), runtime major-version mismatch (`TST-INT-36`) | Whether a binary built against 3.5 can load a 4.x libssl is not in the research (`TST-INT-36` needs verification). Reverted the "resolved" status from the Rev. 1 addendum | Test plan verification |
| SC-52 | Expanded cases via `TST-UNIT-04`, `09`, `11`, `20`, `25` (common to SC-52~SC-54) | Machine cross-check verifying that every predicate has a test | Test Plan §13 item 12 |
| SC-53 | Expanded cases via `TST-UNIT-04`, `09`, `11`, `20`, `25` (common to SC-52~SC-54) | Machine cross-check verifying that every predicate has a test | Test Plan §13 item 12 |
| SC-54 | Expanded cases via `TST-UNIT-04`, `09`, `11`, `20`, `25` (common to SC-52~SC-54) | Machine cross-check verifying that every predicate has a test | Test Plan §13 item 12 |
| SC-59 | Canary markers in secrets, headers, bodies, Close reasons (`TST-SEC-06`), text-field sanitization (`TST-SEC-11`), observer reason strings (`TST-SIM-39`) | Whether the text-field type covers every remote-string path | Cross-check once the list of log call sites exists |
| SC-60 | Post-destruction observation (`TST-SEC-10`) | Observation method needs confirmation; exact semantics of `cleanse_plaintext` await ADR-027 cleanup | Test plan, TLS design |
| SC-65 | Construction errors for 0 and negative values, warnings for named disablement (`TST-SEC-04`, four configuration paths) | No per-predicate cross-check confirming the four paths cover all constructors in the first release | Test plan |
| SC-71 | Linker hardening, compiler hardening flags, standard library hardening on/off (`TST-BLD-13`) | Inspection of MSVC artifacts (`/guard:cf`, `/CETCOMPAT`, etc.) | Inspection method is absent from research (remaining part of R-14, Threat Model AR-15) |
| SC-74 | (Resolved) Pass criteria of behavioral tests now include "the corresponding counter increments by 1" | None | - |

(Rev. 2 regeneration) SC-68 (fuzzing gate) from the initial table became Demonstration via the demonstration PR in `TST-BLD-11` and was removed from this table. SC-75 and SC-77 became Demonstration via demonstration changes in `TST-CHK-06` and `TST-CHK-08` (action pinned by tag, SBOM with one dependency removed). The earlier judgment in this document "not to add demonstrations" (V2-C-18) is withdrawn.

### 2.1 Resource Limits: Rows of the `REQ-SEC-04` Table (SC-01 ~ SC-28)

The `REQ-SEC-04` table has 40 rows after Requirements Rev. 5 (41 rows after Rev. 10). Rows 1~28 match row numbers 1:1 with SC numbers. Rows 29~34 (HTTP/1.1 client responses, Rev. 1) are SC-79~SC-84 in §2.1a; row 41 (response chunk line length, Rev. 2) is covered by SC-84; row 35 (TLS input buffering) is SC-34; row 36 (`H`) is SC-30; row 37 (`K_max`) is SC-29; row 38 (write stall) is SC-31; row 39 (resolution queue) is SC-32; row 40 (`EMFILE` retry) is SC-33. Defaults and their bases come from the `REQ-SEC-04` table. Finalization of provisional values follows that table and `ASM-54` (per-consumer measurement).

| SC | Limit (`REQ-SEC-04` row) | TH | Struct / Default | Disable | Enforcement Point (ADR) | Test (Verification Line) | Status |
|----|--------------------------|----|------------------|---------|-------------------------|--------------------------|--------|
| SC-01 | Server connection count (1) | TH-01, TH-11, TH-54 | `connection_limits` / 1000 | unlimited | Close immediately after accept (ADR-006 item 4) | `REQ-SEC-04` verification, `REQ-BUF-08` verification. Connections in handshake are also counted (`tls-and-protocols.md` §15 item 4). (Rev. 1) Adopted connections are counted per `adoption_group` (provisional name; if omitted, runtime default group with limit `runtime_options::adoption_limits`, default equal to `connection_limits`). Not combined with server component counts. Exceeding the limit disconnects immediately and emits one `connection_limit_exceeded` (`network.runtime`) error notification and one close notification (ADR-047 item 1 Rev. 4, `api-compatibility.md` §9). Test is the ADR-047 item 1 public-doc test (adoption exceeding group cap ends with error + close notification) | New work. Legacy had no cap (`R2-C89`) |
| SC-02 | Connections per remote address (2) | TH-01, TH-54 | `connection_limits` / provisional | unlimited | Close immediately after accept (ADR-006 item 4). Adopted connections disconnect immediately per group with `connection_limit_exceeded` | `REQ-SEC-04` verification. (Rev. 1) Adopted connections are counted per group the same as SC-01 (ADR-047 item 1 Rev. 4) | New work |
| SC-03 | HTTP request line (3) | TH-06 | `http1_limits` / 8192 | unlimited | Core L1 (ADR-024 item 3) | `REQ-SEC-04`, `REQ-PRT-07` verification | New work. Legacy had no cap (`R2-C84`) |
| SC-04 | Header section size (4) | TH-06 | `http1_limits` / 64 KiB | unlimited | Core L2 | `REQ-SEC-04`, `REQ-PRT-07` verification | New work |
| SC-05 | Header field count (5) | TH-06 | `http1_limits` / 100 | unlimited | Core L3 | `REQ-SEC-04` verification | New work |
| SC-06 | Body (6) | TH-06 | `http1_limits` / 10 MiB | unlimited | Core L1 (declared), L2 (accumulated) | `REQ-SEC-04` verification | New work, Conditional (J-1). In this phase, the only path using the request parser is the WebSocket server handshake, and handshake requests with a body are rejected with 400 (SC-54, `tls-and-protocols.md` §8.1). Body limit 413 applies after J-1 (Requirements PRT §2.10 applicability table). Hence no enforcement point exists yet (Test Plan R-23) |
| SC-07 | WebSocket message (7) | TH-06, TH-13 | `websocket_limits` / 10 MiB | unlimited | Core L2 | `REQ-SEC-04`, `REQ-PRT-24` verification | New work |
| SC-08 | WebSocket frame (8) | TH-06, TH-13 | `websocket_limits` / same as row 7 | unlimited | Core L1 (64-bit length field) | `REQ-SEC-04`, `REQ-PRT-02` verification | New work |
| SC-09 | HTTP/2 concurrent streams (9) | TH-08 | Conditional (J-2) / 100 | unlimited | Core L3 or external library config (`PV-30`) | `REQ-SEC-04`, `REQ-PRT-13` verification | New work, Conditional |
| SC-10 | HTTP/2 max frame (10) | TH-08 | Conditional (J-2) / 16384 | Not allowed (value adjustable only within protocol bounds) | Core L1 | `REQ-SEC-04`, `REQ-PRT-15` verification | New work, Conditional |
| SC-11 | HTTP/2 high-cost frame rate (11) | TH-08, TH-05 | Conditional (J-2) / provisional | unlimited | Core L4 | `REQ-SEC-04`, `REQ-PRT-18`, `REQ-PRT-19` verification | New work, Conditional |
| SC-12 | HTTP/2 post-limit extra decoding (12) | TH-08 | Conditional (J-2) / same as row 4 | Not allowed | Core L2, ADR-026 item 1 (a) | `REQ-SEC-04`, `REQ-PRT-11` verification | New work, Conditional |
| SC-13 | gRPC message (13) | TH-08 | Conditional (J-2) / 4 MiB | unlimited | Core L1 | `REQ-SEC-04` verification | New work, Conditional |
| SC-14 | gRPC metadata (14) | TH-08 | Conditional (J-2) / 8 KiB / 16 KiB | unlimited | Core L2 | `REQ-SEC-04` verification | New work, Conditional |
| SC-15 | Decompressed output (15) | TH-07 | `decompression_limits` / message limit of that protocol | Not allowed (tracks message limit) | Core L5, bounded decompression wrapper | `REQ-SEC-04`, `REQ-PRT-46`, `REQ-PRT-47` verification | New work, Conditional (J-1). Legacy had no cap (`R2-C87`) |
| SC-16 | TLS handshake time (16) | TH-02, TH-03, TH-54 | `tls_limits` / 10 s | `deadline::off` (named value, warning + counter; 0 is a construction error, ADR-023 item 2 Rev. 4) | Per-connection heap timer (ADR-007 item 8) | `REQ-SEC-04` verification | New work |
| SC-17 | TLS shutdown wait (17) = runtime close wait | TH-02 | `tls_limits` or `connection_limits` / provisional | `deadline::off` | Close-wait deadline of ADR-003 item 6 | `REQ-SEC-04`, `REQ-TLS-10` verification | New work. Row 17 was merged with close wait in Requirements Rev. 1, and the deadline entered ADR-007 Rev. 3 and `REQ-TMR-06` |
| SC-18 | HTTP header receive time (18) | TH-02 | `http1_limits` / 30 s | `deadline::off` | Per-connection heap timer | `REQ-SEC-04` verification | New work |
| SC-19 | Idle connection (19) | TH-02 | `connection_limits` / 5 min | `deadline::off` | Read-idle and total-idle deadlines (ADR-007 item 8) | `REQ-SEC-04` verification | New work. Legacy never invoked cleanup (`R2-C91`) |
| SC-20 | Connection attempt time (20) | TH-02, TH-12 | `connection_limits` / provisional | `deadline::off` | Connection establishment deadline | `REQ-SEC-04` verification | New work |
| SC-21 | Send queue (21) | TH-04 | `connection_limits` / high watermark 1 MiB, cap provisional | unlimited | `send` fails immediately (ADR-006 item 1, reserved load `B ≤ C`) | `REQ-SEC-04`, `REQ-BUF-05`, `REQ-BUF-06` verification | New work. Legacy had definition only (`R1-C161`) |
| SC-22 | QUIC CRYPTO buffer (22) | TH-09 | Conditional (J-3) / >= 4096 | Not allowed | OpenSSL QUIC config or Core L2 (`PV-29`) | `REQ-SEC-04` verification | New work, Conditional |
| SC-23 | QUIC `active_connection_id_limit` (23) | TH-09 | Conditional (J-3) / >= 2 | Not allowed | Same | `REQ-SEC-04` verification | New work, Conditional |
| SC-24 | QUIC server connection count (24) | TH-09 | Conditional (J-3) / 10000 | unlimited | Same | `REQ-SEC-04` verification | New work, Conditional |
| SC-25 | DTLS listener pending connections / time (25) | TH-10 | Conditional (J-4) / 256, 30000 ms | unlimited | `DTLSv1_listen` cookie front-end (`PV-28`) | `REQ-SEC-04`, `REQ-TLS-37`, `REQ-TLS-38` verification | New work, Conditional |
| SC-26 | gRPC ping interval / strike count (26) | TH-05, TH-08 | Conditional (J-2) / 300000 ms, 2 | unlimited | Core L4 | `REQ-SEC-04` verification | New work, Conditional |
| SC-27 | WebSocket incoming ping rate (27) | TH-05 | `websocket_limits` / provisional | unlimited | Core L4 | `REQ-SEC-04` verification | New work |
| SC-28 | HTTP chunk extension length (28) | TH-06 | `http1_limits` / provisional | unlimited | Core L1 | `REQ-SEC-04` verification | New work |

### 2.1a HTTP/1.1 Client Response Limits: `REQ-SEC-04` Rows 29~34, 41 (SC-79 ~ SC-84)

Rows added by Requirements Rev. 1. In scope for this phase (not conditional). All are required to be enforced by `REQ-PRT-53`. Action on breach is "response error, close connection."

| SC | Limit (`REQ-SEC-04` row) | TH | Struct / Default | Disable | Enforcement Point (ADR) | Test (Verification Line) | Status |
|----|--------------------------|----|------------------|---------|-------------------------|--------------------------|--------|
| SC-79 | Response status line length (29) | TH-06, TH-32 | `http1_limits` (client) / 8192, provisional | unlimited | Core L1 (ADR-024) | `REQ-SEC-04`, `REQ-PRT-53` verification | New work |
| SC-80 | Response header section size (30) | TH-06, TH-32 | Same / same as row 4, provisional. Includes WebSocket client handshake | unlimited | Core L2 | Same | New work |
| SC-81 | Response header field count (31) | TH-06, TH-32 | Same / same as row 5, provisional | unlimited | Core L3 | Same | New work |
| SC-82 | Response body size (post-decompression) (32) | TH-06, TH-07, TH-32 | Same / provisional (finalized by consumer response-size measurement, `ASM-54`) | unlimited | Core L1, L2, L5 | Same | New work |
| SC-83 | Response header receive time and body receive stall (33) | TH-02, TH-32 | Same / 30 s, provisional | `deadline::off` | Per-connection heap timer (ADR-007) | Same, `REQ-PRT-50` verification | New work |
| SC-84 | Total response chunk extension length (34) and response chunk line length (41, size digits + extension + CRLF). (Rev. 2) This row covers row 41 | TH-06, TH-32 | Same / no provisional value: row 41 value is set by `WBS-0.18` measurement, and row 34 defaults to the row 41 value unless set separately (Requirements Rev. 10). Tests configure a limit L explicitly | unlimited | Core L1 | `REQ-SEC-04` rows 34 & 41, `REQ-PRT-53` verification (row 41: `TST-UNIT-11`, line of length L accepted, L+1 yields `limit_exceeded`) | New work |

### 2.2 Resource Controls Added by Design (SC-29 ~ SC-34)

Limits enforced by design (ADR-006, ADR-007, ADR-020). SC-29 (row 37), SC-30 (row 36), and SC-34 (row 35) entered `REQ-SEC-04` in Requirements Rev. 1~2, and SC-31 (row 38), SC-32 (row 39), and SC-33 (row 40) entered in Requirements Rev. 5 (R-1 resolved).

| SC | Control | TH | REQ / ADR | Config / Default | Disable | Test | Status |
|----|---------|----|-----------|------------------|---------|------|--------|
| SC-29 | Control output limit `K_max`. If unthrottled control output (TLS alerts, KeyUpdate responses, `close_notify`, pong) exceeds the cap, disconnect with `control_output_limit` | TH-05, TH-04, TH-54 | `REQ-SEC-04` row 37, ADR-006 item 1-1 | `K_max = F + R(t+2) + 64 KiB`. `R` is `2^14+256` for TLS 1.3-only contexts, and the TLS 1.2 value `R12` for contexts allowing TLS 1.2 (Rev. 1, `tls-and-protocols.md` §3.6, §19.6 item 9). Plaintext connections use `F = 0`, `t = 0`, i.e., 64 KiB (ADR-023 item 2). 64 KiB is provisional (finalized from normal peer control-output distribution in load tests) | Not allowed. Byte count is configurable, but values below `F + R(t+2)` are construction errors; no `unlimited` (ADR-023 item 2) | `REQ-SEC-04` row 37 verification, `TST-SIM-27`, `TST-PERF-07`, `PV-13`, `PV-34` (`ASM-83`: formula `F` >= handshake flight), `ASM-100` (TLS 1.2 record expansion <= 256) | New work |
| SC-30 | In-progress handshake cap `H` | TH-03 | `REQ-SEC-04` row 36, ADR-006 item 4 | `H = ⌈N/4⌉` (where `N` is SC-01), provisional (finalized by handshake CPU in load test `TST-PERF-06`). Read only by TLS server listeners. Does not apply to adopted sockets (`adopt_stream_socket`) (ADR-020 item 9, TH-54) | Not allowed. Must be within `[1, N]`; no `unlimited` (ADR-023 item 2, fixed in Rev. 1) | `REQ-SEC-04` row 36 verification, `TST-PERF-03`, `TST-SEC-05` | New work |
| SC-31 | Write-stall deadline | TH-02, TH-04 | `REQ-SEC-04` row 38, `REQ-TMR-06`, ADR-007 item 8 | `connection_limits` / provisional (finalized by interop tests) | `deadline::off` | `REQ-SEC-04` row 38 verification, `REQ-TMR-06` verification (default is also provisional TBD in requirements, Requirements Rev. 5) | New work |
| SC-32 | Name resolution queue cap | TH-12 | `REQ-SEC-04` row 39, `REQ-BUF-09`, ADR-006 item 6 | 1024, provisional (finalized by measuring consumers' concurrent connection attempts) | Not allowed | `REQ-SEC-04` row 39 verification (Requirements Rev. 5 & 9). Immediate failure on the 1025th request | New work |
| SC-33 | Accept pause and retry on `EMFILE`/`ENFILE` | TH-11 | `REQ-SEC-04` row 40, `REQ-IO-09`, ADR-006 item 5 | Retry 100 ms, provisional (finalized by measuring CPU usage on the simulation backend) | Not allowed | `REQ-SEC-04` row 40 verification, `REQ-IO-09` verification | New work |
| SC-34 | Receive buffering cap. Runtime receive buffering (`REQ-BUF-07`) and fixed TLS input buffering cap (follows `REQ-SEC-04` row 35 definition: sum of BIO input + holding buffer + plaintext read buffer. Rev. 2, V2-B-22) | TH-04, TH-06 | `REQ-SEC-04` row 35 (design fixed), `REQ-BUF-07`, ADR-020, ADR-006 item 3 (pause reason set) | Design fixed | Not allowed | `REQ-BUF-07` verification, test after `REQ-SEC-04` row 35 table, `PV-22` (`ASM-84`) | New work |

### 2.3 TLS Policy and Verification (SC-35 ~ SC-50)

| SC | Control | TH | REQ | ADR | Config / Default | Disable | Test | Status |
|----|---------|----|-----|-----|------------------|---------|------|--------|
| SC-35 | Server certificate verification enabled by default. The only way to disable it is the `insecure_no_verification` factory function, which logs a warning and increments a counter | TH-20, TH-43 | `REQ-TLS-15`, `REQ-TLS-20` | ADR-022 | `server_auth = verify` | Selectable (single named factory function `insecure_no_verification`; compat field `verify_certificate=false` routes internally to that function) | `REQ-TLS-15`, `REQ-TLS-20` verification (`TST-INT-19`, `TST-INT-31`, `TST-SIM-33`). Matrix covers `REQ-TLS-19` (implemented transports). (Rev. 1) "TLS disabled" build: translation units using the new API's TLS context fail to compile (compile-fail test), and installed libraries contain 0 OpenSSL symbols (`tls-and-protocols.md` §19.2 tests 4, 5) | New work. Legacy QUIC had no verification code (`R2-C80`) |
| SC-36 | Hostname verification and SNI always set | TH-22, TH-54 | `REQ-TLS-16`, `REQ-TLS-17` | ADR-022, ADR-021 (`ossl_compat`) | None | Not allowed (disabled only together with SC-35) | `REQ-TLS-16`, `REQ-TLS-17` verification (`TST-INT-20`, `TST-INT-21`). (Rev. 1) Client role on adopted sockets also returns `invalid_argument` if expected name is absent (ADR-020 item 9) | New work. Legacy had none (`R2-C79`) |
| SC-37 | TLS enforcement for security-named APIs: URL scheme table, type-constraint `static_assert`, `use_ssl=true` returns a construction error without TLS. New API requires `transport_security` | TH-21, TH-23, TH-54 | `REQ-SEC-01`, `REQ-SEC-02`, `REQ-PRT-29` | ADR-022 item 8 | None | Not allowed | `REQ-SEC-01` verification (`TST-INT-18`). Type constraints via compile-fail tests. (Rev. 1) "TLS disabled" build (`tls-and-protocols.md` §19.2 tests 1~4, 6): `use_ssl=true` returns `operation_not_supported` with 0 calls to `socket`/`bind`/`connect`/`listen`/name resolution during the call; `https://`, `wss://`, and `plaintext()` return `invalid_argument` with 0 calls; 0 `secure_*` headers in the install tree. Adopted sockets also require `transport_security` (ADR-020 item 9) | New work. Legacy used aliases (`R2-C109`) |
| SC-38 | Fixed settings: version floor, ECDHE+AEAD suites only, security level 2, TLS compression off, renegotiation off, `SSL_OP_LEGACY_SERVER_CONNECT` cleared | TH-24, TH-37 | `REQ-TLS-23`~`29` | ADR-022 item 2 | None | Not allowed | `REQ-TLS-23`~`29` verification. Check whether system config lowers settings (`PV-24`) | New work |
| SC-39 | Reject user cipher strings (error if `cipher_list` is non-empty); error on unknown `tls_version` string | TH-25 | `REQ-API-14`, `REQ-TLS-23` | ADR-022 | None | Not allowed | `REQ-API-14` verification | New work |
| SC-40 | Minimum version profiles (messaging 1.3, standard 1.2 preferring 1.3, datagram DTLS 1.2, quic 1.3) | TH-24 | `REQ-TLS-23`~`25` | ADR-022 item 3 | Profile / determined per transport type | Selectable (between profiles only; below floor is not allowed) | `REQ-TLS-23`~`25` verification (`TST-INT-25`, `TST-CNF-04`, `TST-INT-38`). Partially conditional: datagram and quic profiles are created at J-4 and J-3, adding rows to `TST-HLD-06` and `TST-HLD-07` then | New work |
| SC-41 | Role-separated auth fields: `server_auth`, `client_auth = none / optional / required` | TH-25 | `REQ-TLS-18`, `REQ-TLS-19` | ADR-022 | `client_auth = none` | Selectable | `REQ-TLS-18` verification (`TST-INT-22`: required-auth server rejects client without certificate). (Rev. 2, V2-D-14) Runs on every implemented server transport. DTLS server adds the same case when J-4 opens | New work. Legacy overloaded one field with two meanings (`R2-C111`), servers did not require client certs, and DTLS server always used `SSL_VERIFY_NONE` (`R2-C78`) |
| SC-42 | Revocation check policy `revocation = none / crl (hard) / ocsp_stapling (soft/hard)` | TH-29 | `REQ-TLS-22` | ADR-022 item 6 | `none` | Selectable | `REQ-TLS-22` verification (existence of mechanism). Default is §9 U-2 | New work |
| SC-43 | Session resumption disabled by default. Enabling server tickets requires key rotation settings alongside | TH-28 | `REQ-TLS-34` | ADR-022 item 5 | Off. When enabled, rotation 7 days (provisional, finalized with §9 U-5), ticket lifetime half of that | Selectable | `REQ-TLS-34` verification, `PV-23` (0 tickets when disabled). (Rev. 1) When enabled, keys in the key ring are generated via `crypto_random` and creation time is measured with the injected clock. Keys past rotation period + ticket validity trigger a full handshake as "unknown key" and are wiped with `OPENSSL_cleanse` (ADR-022 item 5-1, `PV-35`). (Rev. 2) If `crypto_random` fails to draw a new key, no ticket is issued and only a warning log + counter are emitted; stale keys are not reused (`R7-C76`, ADR-022 item 5-1 Rev. 4, ADR-048 item 1-1) | New work |
| SC-44 | 0-RTT prohibited. No API to enable it | TH-27 | `REQ-TLS-35`, `REQ-TLS-36` | ADR-022 item 5 | None | Not allowed | `REQ-TLS-35`, `REQ-TLS-36` verification | New work |
| SC-45 | Context creation error if 0 trust anchors. (Rev. 2) Applies only to stores whose anchors can be enumerated. Windows system store (`org.openssl.winstore`) cannot be enumerated, so it is an exception to `REQ-TLS-21` and store constraints are not inspected either (Threat Model AR-17, §3.4 item 4) | TH-20, TH-42 | `REQ-TLS-21` | ADR-022 item 4 (Rev. 4) | None | Not allowed | `REQ-TLS-21` verification, `PV-26` | New work |
| SC-46 | Immutable context. Certificate rotation requires a new context | TH-24, TH-25 | `REQ-TLS-08` | ADR-022 | None | Not allowed | `REQ-TLS-08` verification | New work |
| SC-47 | Truncation detection: distinguish clean shutdown from truncation via `SSL_RECEIVED_SHUTDOWN` and report distinct outcomes. Never enable `SSL_OP_IGNORE_UNEXPECTED_EOF` | TH-26 | `REQ-TLS-10`~`12`, `REQ-TLS-44` | ADR-020 item 5 | None | Not allowed | `REQ-TLS-10`~`12`, `REQ-TLS-44` verification, `PV-21` | New work |
| SC-48 | No SSL calls after fatal error (`failed` state). All SSL I/O goes through `tls_call` | TH-17 | `REQ-TLS-09` | ADR-020 items 2, 4 | None | Not allowed | `REQ-TLS-09` verification | New work |
| SC-49 | Forbidden API/pattern check (CI): `SSL_set_fd`, `BIO_new_socket`, `LZ4_decompress_fast`, `SSL_OP_IGNORE_UNEXPECTED_EOF`, `SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER`, `SSL_MODE_ENABLE_PARTIAL_WRITE`, `OPENSSL_VERSION_NUMBER` outside `ossl_compat`, RNG other than `crypto_random` for keys/masks/seeds, (Rev. 1) 0 occurrences of `RAND_bytes` in our code, OS RNG calls (`getrandom`, `arc4random_buf`, `BCryptGenRandom`) restricted to the single `crypto_random` implementation file. (Rev. 2, Decision J3) Also absent from the production `sys_api` table. Test translation units for fault injection live in the test-support target outside this check's scope, and SC-85 verifies their absence from production/installed artifacts. Full list in §4.6 | TH-07, TH-17, TH-26, TH-38, TH-44, TH-55 | `REQ-TLS-02`, `REQ-PRT-46`, `REQ-SEC-11` | ADR-020, ADR-021, ADR-027 items 3, 3-1, consequence 2 | None | Not allowed (build failure) | `TST-BLD-15` (demonstration: job fails on a change introducing a forbidden call) | New work |
| SC-50 | OpenSSL version floor 3.5 (configure fails below), runtime major-version mismatch yields context creation error, CI matrix 3.5 / 4.0 / 4.1 | TH-44, TH-50 | `REQ-TLS-30`, `REQ-TLS-31`, `REQ-BLD-12` | ADR-021 | None | Not allowed | `REQ-TLS-30`, `REQ-TLS-31` verification, `TST-BLD-04`, `TST-BLD-05`, `PV-25`. Runtime major-version mismatch (`secure_transport_unavailable`, `details` containing `library_version_mismatch`) is checked by `TST-INT-36` (Rev. 2, addressing stale text flagged in V2 review: initial text said "no test yet (R-14)") | New work. Legacy had floor 3.0, override 3.4.1 (`R2-C104`) |

### 2.4 Exposure, Protocols, and Lifetime (SC-51 ~ SC-58, SC-86 ~ SC-89)

| SC | Control | TH | REQ | ADR | Config / Default | Disable | Test | Status |
|----|---------|----|-----|-----|------------------|---------|------|--------|
| SC-51 | New listeners require an explicit bind address. Query actual bound address and port. Empty address in compat facade binds all interfaces and logs the actual bound address | TH-39 | `REQ-SEC-03` | ADR-023 item 1 | New API: none (required). Compat: all interfaces (D10) | Not allowed | `REQ-SEC-03` verification | New work. Legacy ignored address (`R2-C110`) |
| SC-52 | HTTP/1.1 message-length ambiguity handling. Server request: TE+CL, chunked not last, malformed CL, or TE in HTTP/1.0 -> 400 and close. Client response: TE+CL does not use CL for length, malformed CL without TE is unrecoverable error, premature EOF before CL is "incomplete" and close, TE in HTTP/1.0 response processed then close. Client request send: never send both TE and CL | TH-30, TH-32 | `REQ-PRT-03`, `REQ-PRT-04`, `REQ-PRT-48`, `REQ-PRT-49`, `REQ-PRT-50`, `REQ-PRT-52`, `REQ-PRT-54` | ADR-024, ADR-026 | None | Not allowed | `REQ-PRT-03`, `REQ-PRT-48`~`50`, `REQ-PRT-52`, `REQ-PRT-54` verification | New work |
| SC-53 | Reject forbidden characters, bare CR, and bare LF on receive (400 and close). On send, return "invalid field" error, keep connection alive, emit no bytes | TH-31, TH-32 | `REQ-PRT-05`, `REQ-PRT-06`, `REQ-PRT-08`, `REQ-PRT-51` (response header syntax) | ADR-026 | None | Not allowed | `REQ-PRT-05`, `REQ-PRT-08`, `REQ-PRT-51` verification | New work |
| SC-54 | WebSocket receive validation (masking, control frame size and fragmentation, reserved bits, opcode, UTF-8, close codes). (Rev. 1) Handshake request with non-zero `Content-Length` or `Transfer-Encoding` returns 400 and closes (`tls-and-protocols.md` §8.1; kept as design decision + design test rather than promoted to a requirement, Requirements Rev. 8) | TH-33, TH-30 | `REQ-PRT-23`~`29` | ADR-024 | None | Not allowed | `REQ-PRT-23`~`29` verification | New work |
| SC-55 | Protocol core rules: overflow-safe comparisons at limit points, always `close_now` after failure, one core per connection. (Rev. 1) Core error returns pass exclusively through `PARSE_FAIL(reason)` and `LIMIT_FAIL(limit_row)` markers, and limit predicates live inside `CONTROL_POINT`. Every reason value has at least one remote-input test (ADR-024 item 4-1) | TH-13, TH-14 | `REQ-PRT-02`, `REQ-SEC-05`, `REQ-SEC-07` | ADR-024 items 3, 4, 4-1 | None | Not allowed | `REQ-SEC-05`, `REQ-SEC-07` verification. Boundary tests (limit, limit+1, max integer). Source check for 0 failure constructions outside markers (ADR-024 item 4-1) | New work |
| SC-56 | Lifetime rules: slot table and generational tokens, reclamation only at end of loop iteration, single cleanup function per connection, single close wrapper. Synchronous adapter wait state is a shared-ownership heap object | TH-15 | `REQ-TLS-14`, `REQ-RT-11`, `REQ-RT-12` | ADR-004, ADR-005 | None | Not allowed | `REQ-TLS-14`, `REQ-RT-12` verification (under ASan build) | New work |
| SC-57 | Single send queue and single flush function per connection | TH-16 | `REQ-BUF-01`, `REQ-BUF-02`, `REQ-TLS-04` | ADR-005 | None | Not allowed | `REQ-BUF-01`, `REQ-BUF-02` verification | New work. Legacy had no queue (`R2-C88`) |
| SC-58 | No static objects, runtime holds shared ownership of logger, `std::terminate` on runtime destruction from an internal thread. (Rev. 1) Self-thread release of legacy-form components (F1) and collector cycles (F3) also log a diagnostic and call `std::terminate` (ADR-041 item 3, ADR-009 item 3-10, ADR-003 item 1 predicates (B)/(D)). (Rev. 2, Decision J1, V2-D-02) Diagnostic termination for F1/F3 is the behavior that creates TH-53 rather than a control mitigating it, so TH-53 was removed from the TH column. TH-53 is covered by Threat Model AR-10 (user confirmation completed in §9 U-12) | TH-18 | `REQ-OBS-02`, `REQ-TST-07`, `REQ-RT-23` | ADR-003, ADR-012 item 7 | None | Not allowed | `REQ-OBS-02`, `REQ-RT-23` verification. Diagnostic messages for F1/F3 (ADR-041 item 5) | New work |
| SC-86 | (Rev. 2) SIGPIPE suppression: `MSG_NOSIGNAL` on every send call on Linux, `SO_NOSIGPIPE` per socket on macOS (at creation and adoption). Never modifies process-global signal disposition | TH-56 | `REQ-IO-10` | `runtime-architecture.md` §6.3 (SIGPIPE row), §5.2, §5.4 | None | Not allowed | `REQ-IO-10` verification (`TST-INT-09`: send to peer-closed socket, process survives, `sigaction(SIGPIPE)` unchanged before and after) | New work |
| SC-87 | (Rev. 2) Close-on-exec: every socket created or accepted by the runtime sets `SOCK_CLOEXEC` at creation (`accept4(SOCK_NONBLOCK\|SOCK_CLOEXEC)` on Linux). On platforms without atomic flag support (macOS `accept`), apply `fcntl` immediately after creation | TH-57 | `REQ-IO-06`, `REQ-IO-07` | `runtime-architecture.md` §6.3 (accept row, close-on-exec race row), §5.2, ADR-001 item 6 | None | Not allowed | `REQ-IO-06` verification (`TST-CON-09`: all sockets have `O_NONBLOCK` and `FD_CLOEXEC`) | New work |
| SC-88 | (Rev. 2) Stop/close inside callbacks never blocks. `try_wait_for_stop` on an internal thread returns "cannot wait in this context" error; `void wait_for_stop` returns immediately without waiting and emits a warning log | TH-60 | `REQ-RT-08`, `REQ-API-27`, `REQ-API-33`, `REQ-API-37` | ADR-003 items 1, 2, ADR-049 item 2 | None | Not allowed | `TST-SIM-14`, `TST-INT-13` (`stop`/`close` in callback returns within 5 s), `TST-SIM-16` (internal wait call returns within 100 ms) | New work. Legacy `stop` inside callback waited on its own `run()` completion (`R1-C155`(b), unexecuted) |
| SC-89 | (Rev. 2) Allowed `Origin` list on WebSocket server. When configured, origins outside the list receive 403 | TH-62 | `REQ-PRT-30` (Recommended) | `tls-and-protocols.md` `ws_handshake` | No list (accepts all origins, Threat Model AR-13) | Selectable | No test initially (R-19; now `TST-UNIT-26` in §2.0a) | New work |

### 2.5 Secrets and Key Logging (SC-59 ~ SC-63)

| SC | Control | TH | REQ | ADR | Config / Default | Disable | Test | Status |
|----|---------|----|-----|-----|------------------|---------|------|--------|
| SC-59 | Logs accept allowlisted fields only. Values of `Authorization`, `Proxy-Authorization`, `Cookie`, `Set-Cookie`, bodies, GOAWAY debug data, and Close reasons cannot be log fields. (Rev. 2) Because remote strings cannot be fields, log-line forgery (TH-59) is also prevented in the TLS/protocol layers. Runtime/API layers (authoritative source: ADR-012 item 6 Rev. 5): only three string fields exist (hostname, callback exception `what()`, OS/resolver error text) and all enter exclusively via a single "text field" type. No log call accepts raw strings. Text fields are truncated at 256 bytes (provisional) on a UTF-8 boundary with the original length appended; 0x00~0x1F, 0x7F, C1, U+2028/U+2029, and invalid UTF-8 are escaped as `\xHH`, and backslashes as `\\`. Address fields are formatted numerically from binary values. Debug-level certificate subject/SAN follow the same rules. Applies regardless of log level | TH-34, TH-59 | `REQ-SEC-09` | ADR-012 item 6 (Rev. 5), ADR-027 item 2 | None | Not allowed | `REQ-SEC-09` verification. Test with canary strings in headers/bodies and verify 0 occurrences in logs. (Rev. 2) Text-field truncation/escaping test was handed off to test plan (now `TST-SEC-11`) | New work |
| SC-60 | `secret_bytes`: non-copyable, move-only, `OPENSSL_cleanse` on destruction, non-formattable. Wiped immediately after policy compilation | TH-35 | `REQ-SEC-10` | ADR-027 item 1 | Plaintext buffer cleansing `cleanse_plaintext` = off | Selectable for plaintext cleansing only | `REQ-SEC-10` verification. Compile-fail test for formatting attempts | New work |
| SC-61 | Key-logging callback exists only in `NETWORK_TLS_KEYLOG` builds. (Rev. 2, V2-D-03) Allowlist: on single-config generators it can be enabled only when `CMAKE_BUILD_TYPE` is strictly `Debug`, and anything else (empty, custom, Release variants) fails configuration. On multi-config generators it compiles only in the `Debug` configuration. Install packages contain only builds with it disabled (initial text used a denylist: "fails if enabled in Release, RelWithDebInfo, MinSizeRel") | TH-36 | `REQ-TLS-32` | ADR-027 items 4, 4-1 (Rev. 4) | None | Build (`Debug` only) | `REQ-TLS-32` verification: 0 references to `SSL_CTX_set_keylog_callback` across all install/package artifacts (inspects artifacts rather than build-type names). Release gate G-6 | New work |
| SC-62 | Three-layer defense against libssl `SSLKEYLOGFILE` path: (1) black-box test of distribution libssl, (2) release configure fails if `enable-sslkeylog` is detected at build time, (3) at release runtime, if the env var is set and detection is "present/unknown", return "keylog environment" error (`secure_transport_unavailable`, `details` containing `keylog_environment`; same for compat `use_ssl=true` construction, C-22) | TH-36 | `REQ-TLS-33` | ADR-027 item 4 | None | (3) may change depending on §9 U-3 | `REQ-TLS-33` verification, `TST-SEC-08`, `PV-27` (`ASM-82`: option detectability). (Rev. 2, V2-C-11) The test matrix must include a cell with libssl built with `enable-sslkeylog` so (2) and (3) actually execute. That cell checks (2) release configure failure, (3) `keylog_environment` error, and that a control build with the defense disabled creates the file. A libssl without the option is insufficient for judgment (`REQ-TLS-33` verification, R-19) | New work |
| SC-63 | `crypto_random`: lives in core target `kcenon::network` with a single OS call source (Linux `getrandom`, macOS `arc4random_buf`, Windows `BCryptGenRandom`). Identical implementation regardless of whether TLS is enabled. On failure, `error_kind` is `internal_error`. Sync paths return `Result` (`details`: `crypto_random_failed`); async paths (masking key for runtime-generated control frames) emit `network.websocket` `crypto_random_failed` (§2.9, Decision J4). Never uses `secure_transport_unavailable`. No non-cryptographic fallback. (Rev. 2, Decision J3) Production builds have neither value injection nor fault injection: OS calls exist only in this single implementation file, are absent from `sys_api`, and are not swappable via runtime function pointers. Fault injection (`TST-FLT-13`) is performed only in test builds via a link-time replacement test translation unit (ADR-011 item 1 Rev. 5). SC-85 verifies that symbol is absent from production/installed artifacts. Used for: WebSocket masking keys (including plaintext `ws://`), hash seeds, ticket keys, and (post-decision) DTLS cookie secrets and QUIC values. TLS handshake randomness continues to use OpenSSL's internal RNG. Masking keys are drawn by the client adapter right before serialization and passed as an argument to the core, which does not know this function (ADR-024 item 2-1) (Rev. 1: initially `RAND_bytes`) | TH-38, TH-55 | `REQ-PRT-23`, `REQ-SEC-11`, X-08 | ADR-027 items 3, 3-1 | None | Not allowed | `REQ-SEC-11`, `REQ-PRT-23` verification (`TST-UNIT-17`, `TST-BLD-15`). `REQ-PRT-23` verification changed in Requirements Rev. 6~7 to "primary judgment is source inspection (keys come only from `crypto_random`); secondary is distribution of N = 1000 keys," identical in TLS-disabled builds. Fault injection on source yields `internal_error` on send (`tls-and-protocols.md` §19.2 test 7). `PV-31` (`ASM-59`) | New work |

### 2.6 Configuration Semantics and Isolation (SC-64 ~ SC-70)

| SC | Control | TH | REQ | ADR | Config / Default | Disable | Test | Status |
|----|---------|----|-----|-----|------------------|---------|------|--------|
| SC-64 | Control-linkage CI. Keep this document's SC table in machine-readable form and run three blocking gate jobs: (1) Cross-check: verify `control: SC-nn` on config fields, `CONTROL_POINT(SC-nn, ...)`, SC-tagged tests, and doc entries are mutually complete. (Rev. 2, V2-D-15) Also verify bidirectional consistency between the SC column of Threat Model §3 TH table and the TH column of §2.1~§2.7 SC tables (expanding range notation). (2) Mutation: verify at least one tagged test fails in a build where the enforcement point is mutated to "allow". (3) Config-effect: verify changing config values changes the decision | TH-40 | `REQ-SEC-06`, `REQ-SEC-08` | ADR-023 item 3 | None | Not allowed | `REQ-SEC-06`, `REQ-SEC-08` verification, `PV-33` | New work |
| SC-65 | Limit value semantics: `unlimited` is only via a named value and emits a warning + metric. (Rev. 2, V2-D-04) 0 and negative values for limits and deadlines are construction errors (`invalid_argument`). Disabling a deadline is only via `deadline::off` (example name) and emits a warning + counter. Out-of-range values are construction errors. Initial text stated "0 for size limits means 0 bytes allowed; 0 for deadlines means disabled" (an exception to PR-2). Zero values on legacy compat fields are defined by ADR-050 item 4 (Rev. 4): 0 on `ping_interval` and `acquire_timeout` maps to named disablement with warning + counter; all others are construction errors (R-17 resolved) | TH-41 | `REQ-SEC-04`, `REQ-SEC-06`, `REQ-SEC-12` | ADR-023 item 2 (Rev. 4) | None | Not allowed | `REQ-SEC-04` verification. Construction errors for out-of-range values | New work |
| SC-66 | Static analysis gate (clang-tidy, Clang Static Analyzer). New warnings block merge | TH-13, TH-14, TH-15, TH-52 | `REQ-BLD-16` | - | None | Not allowed (suppressions require recorded rationale) | `REQ-BLD-16` verification | New work. Legacy was non-blocking (`R2-C69`) |
| SC-67 | Sanitizer gate: separate ASan+UBSan and TSan builds, `halt_on_error` default, failure blocks merge | TH-13~TH-15, TH-19, TH-52, TH-61 | `REQ-TST-13`, `REQ-TST-14` | - | None | Not allowed | `REQ-TST-13`, `REQ-TST-14` verification | New work. Legacy used `continue-on-error` and `halt_on_error=0` (`R2-C68`) |
| SC-68 | Fuzzing gate: 1:1 fuzz target per core, >= 600 s per target on PR, corpus persistence, coverage regression monitoring | TH-13, TH-14, TH-30~TH-33, TH-52 | `REQ-BLD-17`, `REQ-TST-06` | ADR-024 item 2 | None | Not allowed | `REQ-BLD-17` verification | New work. Legacy 5 targets lacked HTTP/1.1 and WebSocket (`R2-C60`) |
| SC-69 | Callback exception isolation: dispatcher uses `catch(...)`, default policy closes only that connection, increments counter | TH-45 | `REQ-RT-15`, `REQ-SEC-05` | ADR-009 item 5 | Callback exception handler / close that connection | Selectable (replace handler) | `REQ-RT-15` verification | New work |
| SC-70 | Warning rate limiting: same kind limited to 1/s per connection/listener (provisional, finalized by log volume in load tests), suppressed count reported on next emission | TH-45 | `REQ-OBS-09` | ADR-012 item 2 | Runtime option (rate configurable, `REQ-OBS-09`) / 1 per second | Selectable (rate value only) | `REQ-OBS-09` verification (`TST-SIM-32`, `TST-PERF-05`) | New work |

### 2.7 Build and Supply Chain (SC-71 ~ SC-78, SC-85)

These rows have CI gates rather than in-code `CONTROL_POINT`s as their enforcement points. They are not targets of the ADR-023 item 3 mutation job. Instead, effectiveness is verified by confirming that the release job fails on a branch with the gate disabled (judgment: code mutation does not fit gate-level controls).

| SC | Control | TH | REQ | Default | Disable | Test | Status |
|----|---------|----|-----|---------|---------|------|--------|
| SC-71 | Hardening flags: GCC/Clang OpenSSF bundle, shared library `-Wl,-z,relro -Wl,-z,now -Wl,-z,noexecstack`, MSVC `/guard:cf /sdl /Qspectre /CETCOMPAT`, test both with standard library hardening on and off | TH-51 | `REQ-BLD-05`~`09` | CMake presets | Not allowed (release preset) | `REQ-BLD-05`~`07`, `REQ-BLD-09` verification, `TST-BLD-13` (inspects `BIND_NOW`, `GNU_RELRO`, `GNU_STACK` on shared libraries). Demonstration of unhardened build is also in `TST-BLD-13`. (Rev. 2) Remaining part: compile-stage flags and stdlib hardening on/off tests were missing (V2-C-21, R-19). Inspection method for MSVC artifacts (`/guard:cf`, etc.) is absent from research (Threat Model AR-15) | New work |
| SC-72 | Blocking gates and platforms: test on all supported OSes, prohibit `continue-on-error`, record rationale for skipped tests, `-Werror` in CI only | TH-52, TH-19 | `REQ-BLD-01`~`03`, `REQ-BLD-08` | - | Not allowed | `REQ-BLD-01`~`03` verification | New work. Legacy Windows ran build only (`R2-C67`) |
| SC-73 | No public API for excluded protocols: h2c, reliable UDP, pre-decision HTTP/2, gRPC, QUIC, DTLS | TH-21, TH-40 | `REQ-SEC-08`, DC-11, DC-15 | ADR-025 item 3 | Not allowed | `TST-SEC-09` (including demonstration). (Rev. 1) In "TLS disabled" build, 0 OpenSSL symbols in installed libraries and 0 `secure_*` headers in install tree (`tls-and-protocols.md` §19.2 tests 4, 5) | New work |
| SC-74 | Limit and policy activation counters: activations per limit kind, handshake failures by reason, truncations, unverified-context count, keylog-environment rejections. (Rev. 2) Count of named disable/unlimited selections (including compat 0-to-off mappings, ADR-050 item 4), ticket-key generation failures (ADR-022 item 5-1), legacy-form releases routed to collector path (ADR-041 consequence 2 (5), observability for TH-53) | All TH (detection), TH-43 | `REQ-OBS-05` | ADR-012 item 3 | Not allowed | `REQ-OBS-05` verification. (Rev. 2) Counter increment checks are attached to the pass criteria of each control's behavioral tests (§2.0a partially covered table, SC-74 row). Initial text ("currently only ... tests are attached") is obsolete | New work |
| SC-75 | CI hardening: pin actions to full commit SHA, default read-only `GITHUB_TOKEN`, prohibit combining `pull_request_target`/`workflow_run` with PR checkout, prohibit self-hosted runners on public repos | TH-46 | `REQ-BLD-15` | - | Not allowed | `REQ-BLD-15` verification | New work |
| SC-76 | Release signing and provenance: upload signature files and SLSA provenance as release assets | TH-47 | `REQ-BLD-19` | - | Not allowed | `REQ-BLD-19` verification | New work |
| SC-77 | SBOM: SPDX or CycloneDX per release, 2026 minimum elements, per-component support level and EOL date | TH-48 | `REQ-BLD-18`, `REQ-BLD-14` | - | Not allowed | `REQ-BLD-18` verification | New work. Legacy repo had a Syft SBOM workflow (`R2-C71`) |
| SC-78 | Dependency pinning and SCA: pin dependency versions (vcpkg baseline/overrides), SCA scan fails on Medium+ severity, EOL check | TH-49, TH-50 | `REQ-BLD-14`, `REQ-BLD-21` | - | Not allowed (exceptions require VEX-style recorded rationale) | `REQ-BLD-21` verification | New work. Legacy repo had Trivy with `exit-code: '1'` (`R2-C71`) |
| SC-85 | (Rev. 2) Production artifacts free of test seams: fault injection, internal state access, and RNG test translation units live only in the test-support target. CMake configs of packages installed from default/release builds (`INTERFACE_COMPILE_DEFINITIONS`, `INTERFACE_LINK_LIBRARIES`) contain no test macros or test targets, and symbol tables of production/installed artifacts contain 0 symbols from test translation units. Run the same check against a test build as a positive control | TH-55 | `REQ-TST-09` | None | Not allowed | `REQ-TST-09` verification (`TST-BLD-18`). Release gate G-6 | New work. Legacy exported test injection macros as PUBLIC (`R2-C108`) |

### 2.8 Counts

- 89 controls in total (SC-85~SC-89 added in Rev. 2). All are "New work" (§0 rule).
- All 41 rows of the `REQ-SEC-04` table are controls (row 41 added in Rev. 2 and covered by SC-84): rows 1~28 are SC-01~SC-28, rows 29~34 are SC-79~SC-84, row 41 is SC-84, row 35 is SC-34, row 36 is SC-30, row 37 is SC-29, and rows 38~40 are SC-31~SC-33. Of these, 13 rows are conditional: J-1 has 2 (SC-06, SC-15), J-2 has 7 (SC-09~SC-14, SC-26), J-3 has 3 (SC-22~SC-24), and J-4 has 1 (SC-25). The initial edition miscounted this as 11 (fixed to 12 in Rev. 1). SC-06 became conditional (J-1) in the Rev. 1 addendum under Test Plan R-23. One row is partially conditional: SC-40.
- There are no longer any design resource controls missing from the requirements table (R-1 resolved in Requirements Rev. 5). SC-70 was promoted to `REQ-OBS-09`, resolving R-6.
- Counts by test kind (Test Plan §3.6, §2.0a, Rev. 2 regeneration): Behavioral 62 (`V` 47, `S` 15), Demonstration 14, Deferred 13, Total 89. Cross-check only and No test are 0. The 13 Deferred controls match the 13 conditional rows. Partially covered controls are listed in the §2.0a table.
- In Rev. 2, SC-58 was corrected as not mitigating TH-53 (removed from TH column).
- Rev. 1 added no new controls; new threats TH-53 and TH-54 were linked to existing controls (SC-58, SC-16, SC-29) and operational guidelines (§3.4 items 9, 10).

### 2.9 Mapping to Error Values, Close Outcomes, and Counters (Rev. 1)

Values observed by consumers when a control activates. Exact values and categories are defined by `tls-and-protocols.md` §19.4~§19.5, `api-compatibility.md` §16, and ADR-048; this document records only the mapping. If a value here differs from those documents, those documents are authoritative.

| Control | On Activation | Category / Value | Close Outcome |
|---------|---------------|------------------|---------------|
| SC-16 | Handshake deadline expired | `network.tls` `handshake_timeout` (no runtime value minted) | One error notification, one close notification |
| SC-17 | Close-wait expired | TLS: `network.tls` `shutdown_timeout`. Plaintext: `network.runtime` `close_timeout` | Same |
| SC-21 | Send cap | `send` returns `send_queue_full`. Compat saturation disconnect emits error notification with same value, no `close_notify` | One close notification if disconnected |
| SC-29 | `K_max` exceeded | `control_output_limit`, no `close_notify` | Same |
| SC-35 | Verification failure | `network.tls` `certificate_verify_failed` (`error_kind` `security_failure`) | Error + close notification without connect notification |
| SC-36 | Name mismatch | `network.tls` `hostname_mismatch` | Same |
| SC-37 | `use_ssl=true` in no-TLS package | `operation_not_supported` (sync `Result`). `https`/`wss` with `plaintext()` returns `invalid_argument` | No socket created |
| SC-39 | Policy error | `invalid_argument` (`details`: `invalid_policy`) | No context created |
| SC-45 | 0 trust anchors | `invalid_argument` (`details`: `no_trust_anchors`) | No context created |
| SC-47 | Truncation / incomplete shutdown | `network.tls` `truncated` / `shutdown_incomplete` | Error notification precedes close notification (`REQ-TLS-44`) |
| SC-50 | Runtime major-version mismatch | `secure_transport_unavailable` (`details`: `library_version_mismatch`) | No context created |
| SC-62 | Keylog environment | `secure_transport_unavailable` (`details`: `keylog_environment`) | Same |
| SC-63 | OS RNG source failure | (Rev. 2, Decision J4) `error_kind` is `internal_error` regardless of path. Sync path (pre-connect, send call): `Result` (`details`: `crypto_random_failed`). Async path (masking key for runtime-generated control frames): `network.websocket` `crypto_random_failed`. Server ticket-key generation (during handshake): no notification, warning log + counter (ADR-048 item 1-1 Rev. 5). Never uses `secure_transport_unavailable` or `network.tls` values | Sync: frame not emitted, connection stays open. Async: one error notification, one close notification. Ticket key: connection continues, ticket omitted |
| SC-52~SC-54, SC-79~SC-84 | Malformed input / limit breach | `network.http1` / `network.websocket` `malformed`, `limit_exceeded`. Outbound field returns `invalid_field` (same category, send `Result`) | Receive side closes; send side keeps connection alive |
| (Abnormal close) `abort()` | User request | `network.runtime` `operation_cancelled`, no `close_notify` | One error notification (both plaintext and TLS), one close notification |
| (Stop) `stop()` | User request | None, no `close_notify` | No close notification (ADR-043 item 6). Not reported as "clean close" |

- Values in this table match the reason names of SC-74 counters. Logs (SC-59) record only the value name and never remote bytes.
- `secure_transport_unavailable` is the current proposal in ADR-048; if renamed, only this table is updated.
- Descriptive names from the initial edition (such as "control output limit exceeded" or "keylog environment") are descriptions of the values above; no wording conflicts existed.

## 3. Secure Defaults and Deployment Policies

### 3.1 Features Disabled by Default in Design

| Item | Default | How to Enable | Burden Assumed When Enabled | Basis |
|------|---------|---------------|-----------------------------|-------|
| Revocation check | `none` | `revocation = crl` or `ocsp_stapling` | CRL distribution/refresh ops, stapling failure policy | ADR-022 item 6, `R7-C67`. §9 U-2 |
| Session resumption (server tickets) | Off | Enable tickets + key rotation config | Ticket key storage and rotation (SC-43) | ADR-022 item 5, `ASM-44` |
| 0-RTT | Off | Cannot be enabled | - | `R7-C74`, `R7-C75` |
| Client certificate requirement | `client_auth = none` | `optional` / `required` | Client certificate issuance and revocation ops | ADR-022 |
| Plaintext buffer cleansing | Off | `cleanse_plaintext` | Performance cost (judgment, unmeasured) | ADR-027 |
| Key logging | Absent in release | Debug build + `NETWORK_TLS_KEYLOG` | All traffic of that build can be decrypted | ADR-027 item 4 |
| TLS compression, renegotiation | Off | Cannot be enabled | - | `R7-C72`, `R7-C129` |
| HTTP / WebSocket compression | Absent (pre-J-1) | J-1 decision | TH-07, TH-37 | ADR-025 |
| `SSL_MODE_RELEASE_BUFFERS` | Off | Design change (`PV-22` result) | - | `tls-and-protocols.md` §12 |

### 3.2 Defaults Retained by the Compatibility Layer (D10 Confirmed, 2026-12-07)

(Rev. 3, 2026-12-07) The design below follows the **user-confirmed** outcomes of scope document D10 and §9 U-13 / U-7. Confirmation of D10 (U-13) establishes acceptance of AR-02 and AR-04.

| Item | Compat Facade | New API | Risk | Visibility Mechanism |
|------|---------------|---------|------|----------------------|
| Plaintext | `use_ssl=false` uses plaintext (default) | `transport_security` required | AR-02 | Docs, breaking-change list |
| `use_ssl=true` | Applies TLS or returns construction error (never proceeds in plaintext) | - | None | SC-37 |
| Bind address | Empty address = all interfaces | Required | AR-04 | Actual bound address log (SC-51) |
| Disabling verification | Compat field `verify_certificate=false` and D5-confirmed concrete adapter `secure_messaging_client(id, false)` delegate internally to an `insecure_no_verification` context. "Deprecation warning" means a warning log and SC-74 counter per construction, `/// deprecated:` doc comment on the field, and a deprecation notice in the changelog — not a compiler warning (ADR-022 item 9, ADR-050 item 2, ADR-040 item 4 Rev. 3) | Single named factory function `insecure_no_verification` | AR-05 | Warning log, counter (SC-35, SC-74) |
| Server verification | Enabled (behavior change) | Enabled | `ASM-53` | Breaking-change list |

### 3.3 Recommended Settings by Deployment Environment

These are recommendations not enforced by the library, so they belong here rather than §2. Recommendations without direct evidence are marked "judgment."

| Item | Internet-Facing | Internal Network | Regulated (Medical, etc., D6) |
|------|-----------------|------------------|-------------------------------|
| Transport | TLS only (do not use `plaintext()`). Basis: `R10-C66` (ASVS 12.2.1 external services require TLS, L1) | TLS. Basis: `R10-C66` (12.3.1 all connections TLS, L2), `R10-C48` (hospital networks are hostile) | TLS. Basis: `R10-C48` |
| Server verification | On, public CA | On, internal CA only as anchor. Basis: `R10-C66` (12.3.4) | On, internal CA only as anchor |
| Client auth | `none` or application auth (judgment: distributing client certs for public services is hard) | `required` recommended. Basis: `R10-C66` (12.3.5 strong inter-service auth, L3) | `required`. Judgment: device-to-device identity verification. Same basis |
| Revocation check | `ocsp_stapling` soft-fail. Basis: `R10-C66` (12.1.4, L3), `R7-C67` (stapling is defeated by active attackers, hence soft-fail) | `crl` hard-fail. Judgment: internal CA controls CRL distribution | `crl` hard-fail. Judgment: §9 U-2 |
| Minimum version | Standard profile (1.2, preferring 1.3). Basis: `R10-C66` (12.1.1) | Messaging profile (1.3). Judgment: same org controls both endpoints | Messaging profile (1.3). Judgment |
| Bind address | Explicit public interface only | Explicit internal interface. Judgment: prefer loopback | Explicit interface |
| Connection counts (SC-01, SC-02) | Keep defaults, set per-address cap. Judgment: mitigate distributed attacks at edge | Defaults | Defaults, tune after consumer measurement (`ASM-54`) |
| Session resumption | Keep off. If performance requires it, enable with 7-day rotation (provisional) | Off | Off. Judgment: reduces key-storage ops |
| `unlimited` | Do not use | Do not use | Do not use. For large images, raise finite limits (`ASM-54`) |
| Metric monitoring | Unverified context count, limit activation counts, handshake failure reasons | Same | Same + record retention (judgment) |

### 3.4 Operational Guidelines (Documented Recommendations Only)

1. **fd limit (X-06).** Set the server process `RLIMIT_NOFILE` soft limit above "SC-01 connection count + listener count + headroom for resolvers, logs, and files." Unprivileged processes can raise soft up to hard, and exceeding hard returns `EPERM` (`R5-C111`). Reaching the limit causes `accept` to return `EMFILE`/`ENFILE` (`R5-C23`), at which point the library pauses accept and retries (SC-33). The headroom value is provisional (finalized by measuring steady-state fd usage of consumer processes).
2. **Key-logging environment variable.** Never set `SSLKEYLOGFILE` globally in production. Release builds refuse to create a TLS context with a "keylog environment" error if the variable is set and the libssl option cannot be confirmed absent (SC-62, §9 U-3). Use a separate `NETWORK_TLS_KEYLOG` debug build for debugging.
3. **Distribution libssl.** Consumers linking dynamically should verify whether their distribution OpenSSL was built with `enable-sslkeylog` (`R7-C123`), and track the distribution OpenSSL version and EOL date (`R7-C83`).
4. **Certificates and trust anchors.** Trust anchors are either an application-selected CA bundle or the platform store. Zero anchors cause a construction error (SC-45). Rotate certificates by creating a new context for new connections (SC-46); existing connections keep using the old certificate until closed. Restrict private key file permissions to the process user only (judgment). (Rev. 2) The Windows default store (`org.openssl.winstore`) does not report zero anchors, and this library does not inspect store-attached EKU, name constraints, or expiration overrides (`R7-C63`, Threat Model AR-17). Deployments where usage constraints matter should pass an explicit CA bundle. Document this exception in public docs.
5. **Ticket keys (when resumption is enabled).** Rotation interval 7 days (provisional, finalized with §9 U-5); keep only the current and immediately previous key in memory. Never write them to disk (`tls-and-protocols.md` §11).
6. **Logging.** An injected `ILogger` must not block the calling thread (ADR-012 contract). For blocking loggers, use the integration layer's queued logger adapter. Consumers set log retention and access controls. Library logs contain no secrets, but do contain addresses and connection IDs.
7. **Metric monitoring.** Alert if the `insecure_no_verification` context count is non-zero (judgment). Spikes in limit activation counts indicate either an attack or misconfigured defaults.
8. **Static-library consumers.** Consumers linking the static library must apply RELRO, `now`, `noexecstack`, and PIE at final link (`R10-C71`, `REQ-BLD-10`).
9. **Adopted sockets (Rev. 1).** Applications starting TLS via `adopt_stream_socket` must enforce accept count, accept rate, and in-progress handshake count in their own accept loop. For adopted connections, the library enforces the handshake deadline (SC-16), `K_max` (SC-29), and per-`adoption_group` connection cap (SC-01) and per-remote-address cap (SC-02); it does not enforce the in-progress handshake cap `H` (SC-30) (ADR-020 item 9, ADR-047 item 1 Rev. 4, TH-54). Accept loops at different trust levels should pass separate adoption groups (judgment: when one group fills, adoptions from other loops sharing that group are also disconnected). Pass only sockets from which nothing has been read.
10. **Releasing legacy-form components (Rev. 1).** Do not drop the last handle to a component created via a legacy factory from inside that component's callback (especially close or error notifications); doing so terminates the process (F1). Break reference cycles where callbacks hold each other's handles from a user thread (F3). Migrating to the runtime-passing form eliminates F1 (ADR-041 item 4, TH-53). (Rev. 2) A non-zero cumulative counter for legacy-form releases routed to the collector path (SC-74) signals code with this ownership pattern; migrate that code to the runtime form.
11. **"TLS disabled" package (Rev. 1).** In this package, `use_ssl=true`, `https://`, and `wss://` all fail at construction; none fall back to plaintext (SC-37). Deployment operators must not deploy this package to services requiring TLS. Judgment: misdeployment loses only availability (startup failure), so no new threat or control was created (§10.2).
12. **Name resolution of remote input (Rev. 2).** Applications resolving hostnames supplied by remote input (proxies, callback URLs, redirect following) should inject an asynchronous resolver with a timeout (ADR-008 item 1). The default resolver ties up workers up to the OS resolver's timeout, allowing a few slow names to stall name resolution for that runtime (TH-12, Threat Model UT-08). Monitor instrumentation for "pending resolution count" and "longest elapsed time of in-progress resolution" (ADR-012 Rev. 5, `REQ-OBS-10`).
13. **WebSocket servers accepting browsers (Rev. 2).** Servers accepting browser clients must configure an allowed `Origin` list (SC-89). The default is no list, which accepts all origins (TH-62, Threat Model AR-13). This is especially critical for servers authenticating users via cookies or browser credentials.
14. **`fork` (Rev. 2).** A child process forked from a process that has created a runtime must not touch runtime, connection, or TLS objects before `execve`. The library does not detect this (TH-58, Threat Model AR-12, `api-compatibility.md` §17).

## 4. Memory Safety and Lifetime

### 4.1 Lifetime Rules in Design

| Rule | Defect Prevented | Basis | Control |
|------|------------------|-------|---------|
| Connection state stored in slot table and referenced by generational token; reclaimed only at end of loop iteration | Use-after-free from late completions (`R2-C116`) | ADR-004, `R10-C20a` (EXP54-CPP), `REQ-RT-12` | SC-56 |
| One cleanup function per connection; cleanup decided by resource presence; single close wrapper | Double-free, leaks | ADR-004, `R10-C68` (CRL-01-009 double-free) | SC-56 |
| One send queue and one flush function; received data passed as borrowed view and not used outside callback | Overlapping writes, reading reclaimed buffer (`R2-C88`, `R2-C112`) | ADR-005 | SC-57 |
| Callback gate (in-flight counter); no callbacks after `stop` returns | Post-stop callbacks | ADR-003, `REQ-RT-10` | SC-56 |
| Destroying the runtime from an internal thread calls `std::terminate` | Self-thread join deadlock, use-after-free | ADR-003, `REQ-RT-23` | SC-58 |
| No static objects; shared ownership of logger | Static destruction order fiasco (`R2-C53`) | ADR-012 item 7 | SC-58 |
| Core has no I/O, threads, clocks, globals, or exceptions | Unfuzzable state, reentrancy | ADR-024, `R9-C13` | SC-55 |
| Length comparisons written as `value > limit - current` | Integer overflow (`R2-C114`) | ADR-024 item 3, `R10-C68` (CRL-01-005, -013, -014) | SC-55 |
| Ownership via `unique_ptr`/shared ownership; no raw `new`/`delete` or `malloc`/`free` | Resource leaks, double-free | `R10-C20` (R.10, R.11, R.20) | SC-66 (clang-tidy) |
| Never invoke callbacks while holding a lock | Deadlock | `R10-C19` (CP.22) | Review rule (§5.1) |

### 4.2 Sanitizers

| Configuration | Contents | Basis |
|---------------|----------|-------|
| ASan + UBSan (+LSan) | Single build. Omit `_FORTIFY_SOURCE`. PIE | `R10-C07`, `R9-C02`, `R9-C03`, `R9-C04`, `REQ-TST-13` |
| TSan | Separate build. Dependencies (`common_system`, `thread_system`) also built with TSan. No static libc link | `R9-C06`, `R9-C07`, `R9-C09`, `REQ-TST-14`, `ASM-71` |
| MSan | Optional. Requires instrumenting all dependencies | `R9-C05`, `REQ-TST-15` |
| Production | Do not link sanitizer runtimes. Minimal UBSan runtime is the only exception | `R9-C10`, `R10-C07` |

### 4.3 Fuzzing

- Targets: HTTP/1.1 request/response parsers, WebSocket frame/handshake, TLS transform layer (over simulation backend, `PV-22`), decompression wrapper (J-1), and post-decision protocols. Strictly 1:1 per core (ADR-024). Basis: `R2-C60` (targets missing in legacy).
- Engine: libFuzzer + ASan/UBSan. Active development of libFuzzer by its original authors has stopped (`R9-C12`), while OSS-Fuzz requires libFuzzer (`R9-C18`).
- PR fuzzing: at least 600 seconds per target (`R9-C19` "should be at minimum 600 seconds", `R9-C20`, `REQ-BLD-17`).
- Coverage regression is monitored (`R10-C70`: curl HTTP/3 audit found fuzz coverage regressions).
- Allocation failure injection: for error paths (TH-14). Fails the Nth allocation incrementing N by 1 (`R9-C42`, `R9-C43` precedent). New work. Judgment: run before release rather than as a blocking CI gate (§5.2 G-8).

### 4.4 Static Analysis

- clang-tidy: `bugprone-use-after-move`, `bugprone-dangling-handle`, `bugprone-exception-escape`, `bugprone-unsafe-functions`, `concurrency-mt-unsafe`, etc. (`R9-C61`). Clang Static Analyzer default checks (`R9-C62`). Basis: `R10-C31` (`static_analysis` MUST), `REQ-BLD-16`.
- Core Guidelines profiles (`Pro.bounds`, `Pro.lifetime`) are implementation-defined by tool (`R10-C18`), so they are not placed in the blocking gate (judgment).

### 4.5 Hardening Flags

Defined by `REQ-BLD-05`~`09`. Basis: `R10-C02`~`R10-C15`, `R10-C71`. When distributing shared libraries, the repository applies linker hardening directly (`R10-C71`, resolving the V1_R10 blocker). Standard library hardening (`_GLIBCXX_ASSERTIONS`, `_LIBCPP_HARDENING_MODE_FAST`) does not alter ABI (`R10-C08`, `R10-C09`). Tested with hardening both enabled and disabled (`R10-C04`, `REQ-BLD-09`).

### 4.6 Forbidden APIs and Patterns (Checked by SC-49)

| Forbidden | Reason | Basis |
|-----------|--------|-------|
| `SSL_set_fd`, `BIO_new_socket` | Transform layer never touches sockets | ADR-020 |
| `SSL_OP_IGNORE_UNEXPECTED_EOF` | Hides truncation as clean EOF | `R7-C37` |
| `SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER`, `SSL_MODE_ENABLE_PARTIAL_WRITE` | Breaks retry rules and send accounting | ADR-020 |
| `OPENSSL_VERSION_NUMBER` outside `ossl_compat` | Keeps version branching in one place | ADR-021 |
| `LZ4_decompress_fast` | No protection against malicious input | `R8-C141` |
| `rand`, `std::random_device`, `std::mt19937`, etc. for keys, masks, cookies, or seeds | Not cryptographic randomness | ADR-027 item 3, `R10-C31` (`crypto_random`) |
| `RAND_bytes` in our code; `getrandom`, `arc4random_buf`, `BCryptGenRandom` outside the `crypto_random` implementation file (Rev. 1). (Rev. 2) RNG entry in production `sys_api` table; runtime function pointer to swap the RNG source | Single RNG source. Both builds (TLS on/off) use the same implementation. No way to swap the RNG source inside a production process (TH-55). Fault injection is via test translation unit in test builds only | ADR-027 item 3-1, consequence 2, Decision J3, ADR-011 item 1 Rev. 5 |
| User format strings containing `%n`, non-literal format strings | Format string attacks | `R10-C68` (CRL-01-008), `R10-C02` (`-Werror=format-security`) |
| `std::thread::detach` | Lifetime cannot be tracked | `R10-C19` (CP.26), `REQ-RT-22` |
| Capturing coroutine lambdas | Use-after-free after first suspension point | `R10-C19` (CP.51) |
| Raw `new`/`delete`, `malloc`/`free` | Unclear ownership | `R10-C20` (R.10, R.11) |

### 4.7 Residual Risks

- Risks inherent to C++ remain (AR-01). The controls above find and reduce defects but cannot eliminate them.
- Fuzzing and sanitizers observe only executed paths (`R9-C11`). Error paths have lower coverage until allocation failure injection runs.
- TSan and LSan are unavailable on Windows (`ASM-61`, `R9-C03`).
- Memory defects inside OpenSSL, zlib, and LZ4 are outside our control; handled only through version pinning and advisory tracking (SC-78).
- Publishing a memory-safety roadmap is non-binding CISA guidance for existing products (`R10-C22`). Publication is handled under `REQ-BLD-24` documentation.

### 4.8 Checks Omitted in Release Builds (Rev. 2)

The authoritative list of checks enabled only in debug builds is in `runtime-architecture.md` §8 "Checks Omitted in Release Builds" (loop-thread affinity assertion, collector-list assertion, F1 debug assertion). The associated threat is TH-61.

- Retained in release: F1 detection and diagnostic `std::terminate` (only the earlier debug assertion is omitted); ADR-006 reservation overruns assert in debug and disconnect + increment a counter otherwise.
- Substitution while omitted in release: CI gates in Debug and TSan configurations (SC-67) exercise the same paths. Judgment: because public entry points post to the loop, the omitted checks catch internal runtime defects (`runtime-architecture.md` §8).
- How to decide whether to enable: a task must measure the runtime cost of enabling them (R-22). Until measured, this stays an unmitigated threat (Threat Model UT-09). Judgment: do not promote to an accepted risk, because accepting it without knowing the cost to enable leaves no basis for acceptance. If measured cost falls below the threshold, enable in release as well; the threshold is set as a provisional value by the measurement task.

## 5. Secure Development Process

### 5.1 During Implementation

**Threat model updates.** Update `threat-model.md` in the same PR whenever any of the following occurs (New work):
1. A new entry point is added (public API, listener type, protocol, configuration field)
2. A new dependency is added or a dependency major version changes
3. A `REQ-SEC-04` row or SC row is added or removed
4. A decision point (J-1~J-4) opens
5. A new CVE class emerges (§6.6)

**Criteria requiring security review.** If a PR touches any path or condition below, apply the "security review" label and require approval from at least one reviewer other than the author (`R10-C32` QA-07.01, L3) (New work):
- Transform layer (`tls_*`), policy compiler, `ossl_compat`
- Protocol core `feed()` and limit points, decompression wrapper
- Slot table, cleanup functions, send queue, callback gate
- `secret_bytes`, log field allowlist, `crypto_random`
- SC table, `CONTROL_POINT`, default values of limit structs
- CI workflows, build hardening presets, dependency versions

**Code review checklist.** Reviewers verify the following on PRs touching the paths above (New work):
1. New security config fields have a `control: SC-nn` marker and an SC table row (the SC-64 cross-check catches empty cells, but humans must catch new controls missing from the table).
2. Length/count handling of remote input goes through core limit points using overflow-safe comparisons.
3. New error paths end in `close_now` and never invoke the core again after failure.
4. New send paths go through the single send queue.
5. Callbacks are never invoked while holding a lock.
6. Log calls use only allowlisted fields.
7. New tests carry SC tags.

**Forbidden pattern check.** SC-49 enforces the §4.6 list in CI.

### 5.2 Release Gates

A release tag is created only when all gates below pass. Every gate is CI-enforced except G-8.

| ID | Gate | Control / Requirement |
|----|------|-----------------------|
| G-1 | Tests pass on all supported OSes; skipped tests have recorded rationale | SC-72 |
| G-2 | ASan+UBSan and TSan builds pass | SC-67 |
| G-3 | 0 new static analysis warnings | SC-66 |
| G-4 | >= 600 s per fuzz target, 0 new crashes, no coverage regression | SC-68 |
| G-5 | All three control-linkage jobs (cross-check, mutation, config-effect) pass | SC-64 |
| G-6 | 0 forbidden patterns, 0 excluded-protocol symbols. (Rev. 2) 0 references to `SSL_CTX_set_keylog_callback` across all install/package artifacts (independent of build-type name, V2-D-03). 0 test-seam symbols and test macros (SC-85) | SC-49, SC-61, SC-73, SC-85 |
| G-7 | SCA: 0 unresolved Medium+ vulnerabilities older than 60 days since disclosure (`R10-C31` `vulnerabilities_fixed_60_days`). Non-affected items have recorded rationale | SC-78 |
| G-8 | Review of allocation failure injection run. Human check (not CI-enforced). (Rev. 2, V2-D-18) Condition to promote to automated gate: promote to a CI gate once the test plan confirms `TST-FLT-12` can run without false positives against a defined pass criterion (expected outcome: only that connection fails, process survives, sanitizers report nothing). Until then it is manual and does not catch regressions automatically (R-19, Threat Model AR-18) | §4.3, judgment |
| G-9 | SBOM, signatures, and provenance are present in release assets | SC-76, SC-77 |
| G-10 | Release notes list fixed CVEs (`R10-C31` `release_notes_vulns`) and breaking-change list | `REQ-MIG-07` |
| G-11 | `threat-model.md` revision history reflects all entry-point changes since the previous release | §5.1 |

### 5.3 Dependency Management

| Dependency | Pinning | EOL / Tracking | Basis |
|------------|---------|----------------|-------|
| OpenSSL | Floor 3.5 (configure fails below), exact version via vcpkg override, CI 3.5 / 4.0 / 4.1 | 3.5: 2030-04-08, 4.0: 2027-05-14, 4.1: 2027-11-23. 5.0 expected 2027-10. EOL versions are dropped from the CI matrix and support list in the next release | `R7-C83`, `R7-C85`, ADR-021 |
| zlib, LZ4 (J-1) | Exact version pin. LZ4 restricted to `LZ4_decompress_safe` | No research yet. Advisory tracking only | `R8-C140`, `R8-C141` |
| `common_system`, `thread_system` | Exact commit or version pin | Same organization. Version changes trigger §5.1 threat-model update criterion 2 | `REQ-BLD-11`, `REQ-BLD-14` |
| nghttp2 (if J-2 opens via external library) | Exact version pin | Research at decision time | `PV-30`, `R8-C150`~`R8-C152` |
| CI Actions | Full commit SHA | Updates proposed by Dependabot | `R10-C37` |

**Advisory tracking.** Monitor OpenSSL security advisories, OSV (note C/C++ commit-level data can miss entries, `R10-C36`), and GitHub Advisory Database. Check cadence is weekly (provisional, adjusted after observing first-year advisory volume). New work. Legacy repo ran weekly Trivy/Grype scans (`R2-C71`).

### 5.4 Supply Chain

| Item | Details | Basis |
|------|---------|-------|
| SBOM | Every release. 2026 minimum elements (author signature, format/version, generation context, component hashes/licenses, etc.). Per-component support level and EOL date (FDA required items) | `R10-C33`, `R10-C34`, `R10-C49`, `REQ-BLD-18` |
| Signing | Sigstore (keyless) or equivalent. Upload signature files as release assets (Scorecard does not inspect GitHub's automatic source tarballs) | `R10-C35`, `R10-C30` |
| Provenance | SLSA Build provenance. Level is Decision 10 (`testability-build.md` §4). L2 is signed provenance from hosted platform; L3 adds isolation | `R10-C27`, `R10-C28` |
| Reproducible builds | No supporting claim in research. Judgment: run a job comparing artifact hashes across two builds of the same commit, container, and dependency versions. Not a blocking gate (no evidence basis) | Judgment |
| CI hardening | SC-75 | `R10-C37`, `R10-C32` |

### 5.5 Regulatory and SOUP Change-Process Support (D6)

This library appears on `pacs_system`'s SOUP list (`R4-C104`). Maintainer legal obligations are not established (D6, `ASM-66`). The items below are artifacts that support consumers' SOUP management; they do not constitute a claim of regulatory compliance.

| Consumer Activity (Guidance-Based) | What We Provide | Basis |
|------------------------------------|-----------------|-------|
| Record SOUP name, manufacturer, exact version | Single version source (`REQ-BLD-20`), SBOM (SC-77) | `R10-C55` ([secondary], not used as sole basis), `R10-C49` |
| Evaluate known anomalies (bugs, vulnerabilities) | Fixed CVEs in release notes, security advisories (GHSA), rationale for unaffected vulnerabilities | `R10-C31`, `R10-C41`, `R10-C50` |
| Regression verification on SOUP change | Breaking-change list (`REQ-MIG-07`), test summary, per-version diff of SC table | `R10-C55` ([secondary]), `REQ-MIG-07` |
| Replacement plan at EOL | Support policy and EOL notices (`REQ-BLD-23`) | `R10-C49`, `R10-C51` |
| Traceability between threat model and SBOM | TH–SC–REQ tables in this document, matching SBOM component names | `R10-C48` |

Judgment: the "Consumer Activity" column includes only scope supported jointly by `R10-C55` ([secondary]) and FDA guidance (`R10-C49`~`R10-C51`, primary). The IEC 62304 full text was not accessed (`R10-C52`).

## 6. Post-Release Security Maintenance

### 6.1 Vulnerability Intake and Disclosure

| Item | Value | Basis |
|------|-------|-------|
| Intake channel | `SECURITY.md` + GitHub private vulnerability reporting. Public issues prohibited | `R10-C40`, `R10-C42`, `R10-C38` |
| Acknowledgment | Within 2 days | `R10-C39` ("say within 1-2 days") |
| Initial response (triage result) | Within 14 days | `R10-C31` (`vulnerability_report_response`). Legacy policy was also 14 days (`R2-C95`) |
| Remediation | No unresolved Medium+ severity vulnerabilities past 60 days after disclosure | `R10-C31` (`vulnerabilities_fixed_60_days`) |
| Embargo | Default <= 90 days. When notifying distro lists, < 7 days preferred, max 14 days | `R10-C39` |
| Publication day | Monday~Wednesday | `R10-C39` |
| CVE | Request from GitHub (CNA). Review typically takes 72 hours | `R10-C41` |
| Disclosure format | Repository security advisory (GHSA). Record fixed version before publication | `R10-C41` |
| CRA Article 14 reporting | If `ASM-66` is wrong and we are treated as a manufacturer: 24 h early warning on awareness of active exploitation, 72 h notification, final report 14 days after fix | `R10-C59`. CRA reporting obligations have been in force since 2026-09-11 (`R10-C56`) |

New work: rewrite `SECURITY.md` (supported versions, timelines, link to threat model). Legacy `SECURITY.md` listed only "Latest" and had no threat model (`R2-C95`).

### 6.2 Fix Distribution and Downstream Notification

1. Fix in a private fork and add regression tests (add the reproducer input to both the fuzz corpus and SC-tagged tests) (`R10-C41`).
2. Cut patch releases for every supported version (support scope defined by `REQ-BLD-23`).
3. Dependabot alerts fire upon advisory publication (`R10-C41`, up to 72 hours).
4. Notify known downstream consumers (`pacs_system`, `pacs_bridge`, `file_trans_system`, etc., R4) under embargo before public disclosure. Judgment: because the downstream ecosystem is small, no formal embargo list is maintained (`R10-C39`: "Unless your project has a significant vendor ecosystem, embargoed notification is probably not necessary"); only same-organization consumers are notified directly.

### 6.3 Continuous Fuzzing and Corpus

- PR fuzzing (>= 600 s) plus scheduled batch fuzzing. Batch cadence is weekly (provisional, finalized by new-coverage gain over the first 3 batches). Legacy repo also ran weekly (`R2-C72`).
- OSS-Fuzz onboarding requires a "significant user base and/or critical" qualification (`R9-C17`, `ASM-65`). Fallback is ClusterFuzzLite (`R9-C20`).
- Persist the corpus in external storage, and commit crash reproducers as regression seeds in the repository. CIFuzz uses the 30-day-old OSS-Fuzz corpus (`R9-C19`).
- Check coverage regression at release gate G-4 (`R10-C70`).

### 6.4 Periodic Reviews

| Target | Cadence | Basis |
|--------|---------|-------|
| Threat model | Every release (G-11) + full review every 6 months (provisional; OSPS Baseline SA-03.02 does not fix a cadence (`R10-C46`); adjust based on rows changed in the first two reviews) | `R10-C46` |
| Limit defaults (SC-01~SC-34, SC-79~SC-84) | Every 6 months (provisional; finalized when consumer measurement `ASM-54` results arrive) | `ASM-54` |
| Cryptographic policy (SC-38, SC-40) | On OpenSSL major releases (April, October) and relevant RFC updates | `R7-C85` (6-month release cycle) |
| Dependency versions and EOL | Weekly advisory check (provisional); drop EOL versions in the last release before EOL | `R7-C83` |
| SC table and docs | Every PR (SC-64) | ADR-023 item 3 |

### 6.5 Retiring End-of-Life Versions

- Support lifetime is defined by `REQ-BLD-23`. CRA Article 13(8) "at least five years" is a manufacturer obligation (`R10-C59`), not binding if `ASM-66` holds. Judgment: because downstream consumers are medical devices, state support end dates explicitly in `SECURITY.md`.
- Announce EOL ahead of the end date in `SECURITY.md` and release notes (`R10-C32` DO-05.01). Lead time is 6 months (provisional, finalized after consulting downstream consumers' SOUP change-process duration).
- The legacy `network_system` (existing repository) is also subject to advance notice (Rev. 1, Migration Plan R-13). Before archiving, record deprecation and EOL conditions in the legacy repo's README and `SECURITY.md`, and archive only after the same 6-month window (same provisional value and finalization method). Procedures and archival conditions are defined by `plan/execution/migration.md` §10.1 item 3 and §11.2. Security fixes for the legacy repo during the notice period follow §10.3 of that document, and defect reporting follows §7 (U-6) of this document. Judgment: because downstream consumers pin the legacy module as medical-device SOUP (`R4-C04`), retiring the legacy module also goes through SOUP change management.
- When an OpenSSL version reaches EOL, our releases that use it as their floor are also removed from the supported list (TH-50).

### 6.6 When a New CVE Class Emerges

1. Check the threat model table to see whether the same class applies to our entry points (TB-1~TB-5).
2. If absent, add a new TH row. Add a supporting claim to the research docs and cite its ID (request from the research doc owner; this document does not cite web sources directly).
3. If a limit is needed, request a row in `REQ-SEC-04`, and add the SC row, config field, `CONTROL_POINT`, and SC-tagged test in the same PR (SC-64 catches omissions).
4. Add the reproducer input to the fuzz corpus and regression tests.
5. If preventable by a forbidden API, add it to §4.6 and SC-49.
6. If it applies to a decision-point protocol, record it under "Threats to Add" in `threat-model.md` §6.

## 7. Handling Suspected Defects in Legacy network_system

Fixing defects in the legacy repository is out of scope for this project (Scope Doc §5.4). Whether to report them is a user decision (§9 U-6).

| Option | Description | Gained | Lost |
|--------|-------------|--------|------|
| (a) Do not report | Use only as requirements and regression tests for the new design | No extra effort | Existing consumers (`pacs_system`, etc.) keep running defective code |
| (b) Privately report only items confirmed by code inspection/search | Report items confirmed via "code inspection", "0 search hits", or "workflow inspection" through the repo's private reporting channel | Reports only confirmed facts | Static-inference items (especially `R2-C116`, high confidence) are omitted |
| (c) (b) + report static-inference items after reproduction | Verify the six items (`R2-C75`, `R2-C111` conclusion, `R2-C112`, `R2-C114`, `R2-C116`, `R2-C117`) in legacy code via reproducer inputs or sanitizer runs, then report | No false reports; reproducers become regression seeds for the new design | Requires reproduction effort |
| (d) Public issues for all | | Fast | Reporting vulnerabilities via public issues violates the legacy `SECURITY.md` rule prohibiting public issues (`R2-C95`) |

**Recommendation: (c).** Rationale:
1. Memory defects (`R2-C112`, `R2-C114`, `R2-C116`) lie on paths reachable via remote input or timeouts and are high-value to report (judgment).
2. Reporting from static inference alone risks false positives; reproduction comes first (`summary.md` §4).
3. Report via the legacy repository's private channel (GitHub Security Advisories or email, `R2-C95`).
4. Auth/crypto gaps (`R2-C79`, `R2-C80`, `R2-C81`, `R2-C109`) may be viewed as missing features rather than bugs. Judgment: because downstream consumers handle medical imaging, treat these gaps as security-advisory worthy too.
5. CRA Article 13(6) requires manufacturers to report component vulnerabilities to their maintainers (`R10-C59`). If a consumer (`pacs_system`) is a manufacturer, this aligns with their obligation (judgment).

## 8. Security Review Procedure When Adding a Protocol at a Decision Point

Follow these steps in order when opening any of J-1~J-4 (New work):

1. **Exhaustive MUST list.** Use `PV-32` to extract every receiver-side MUST from the relevant RFC (`ASM-52`). Tag each MUST with a requirement ID or an "N/A" rationale.
2. **Threat model update.** Promote "Threats to Add" in `threat-model.md` §6 into TH rows, and mark conditional THs (TH-07~TH-10) entry points active.
3. **Limit review.** Re-evaluate defaults of conditional `REQ-SEC-04` rows (SC-06, SC-09~SC-15, SC-22~SC-26) and define finalization methods for provisional values.
4. **Implementation-model review.**
   - Custom implementation: I/O-free core, 1:1 fuzz target, L1~L5 limit-point table (ADR-024).
   - External library (nghttp2, OpenSSL QUIC/DTLS): verify the four rules (no internal threads, no socket I/O, non-blocking, loop-driven timers) via pre-verification (`PV-28`~`PV-30`). Classify the library's CVE history into research claims and add its version to §5.3.
5. **Control linkage.** Add new SC rows, config field markers, `CONTROL_POINT`s, and SC-tagged tests, and pass all three SC-64 jobs.
6. **Conformance testing.** Use public suites where available: Autobahn for WebSocket (`R9-C44`), h2spec for HTTP/2 (`R9-C45`). Attach a TH row or rationale to every failing item.
7. **Security review approval.** At least one reviewer other than the author approves the artifacts from steps 1~6 (§5.1).
8. **Breaking changes and docs.** Document new public APIs, defaults, and exclusions in the breaking-change list and `SECURITY.md`.
9. **Exclusion verification.** If the decision is "exclude," maintain the 0-public-symbols check (SC-73) and leave the conditional SC rows in the table.

## 9. User Decision Outcomes (All Items Confirmed 2026-12-07)

| ID | Decision | Confirmed Outcome (2026-12-07) | Status | Basis |
|----|----------|--------------------------------|--------|-------|
| U-1 | FIPS 140-3 (X-09) | **(a)+(b) confirmed**: FIPS not required, but do not block applications from loading the FIPS provider and keep 1 FIPS-provider-loaded handshake test. `crypto_random` retains the OS-call source | **Confirmed** | `R10-C62`, `R10-C63`, `R10-C64` |
| U-2 | Revocation check default | **(a) confirmed**: Keep `none` default + provide per-deployment recommendations in §3.3. **`AR-03` acceptance established** | **Confirmed** | `R7-C67`, `R10-C66`, ADR-022 item 6 |
| U-3 | Behavior in keylog environment | **(a) confirmed**: Reject at release runtime. If `PV-27` confirms option detectability, reject only when "present" | **Confirmed** | `R7-C123`, `ASM-48`, ADR-027 item 4 |
| U-4 | Minimum version profile split | **(a) confirmed**: Keep split between messaging profile (1.3 floor) and standard profile (1.2 floor, preferring 1.3) | **Confirmed** | `tls-and-protocols.md` §18, `ASM-53` |
| U-5 | Ticket key rotation interval when resumption is enabled | **Confirmed**: Keep 7-day provisional value; finalize to the operating cadence once a consumer enables resumption | **Confirmed** | ADR-022 item 5 |
| U-6 | Reporting suspected defects in legacy repo | **(c) confirmed**: Report code-confirmed items + static-inference items after reproduction via private channel | **Confirmed** | §7 |
| U-7 | Compat facade bind default (all interfaces) | **(a) confirmed**: Retain (D10 confirmed, confirmed alongside U-13). **`AR-04` acceptance established** | **Confirmed** | `tls-and-protocols.md` §18, `R2-C110` |
| U-8 | Custom implementation of HTTP/1.1 and WebSocket | **Confirmed (provisional custom implementation)**: Retain provisional custom implementation; finalize after `PV-32` results (both custom and external follow §8 procedure) | **Confirmed** | `tls-and-protocols.md` §18 |
| U-9 | (Rev. 1: removed from user decisions) Cryptographic RNG source | Design settled on OS calls (ADR-027 item 3-1). Remaining check is `PV-31` | No decision needed | ADR-027 item 3-1 |
| U-10 | Embargo list operation | **(a) confirmed**: No separate embargo list; notify same-organization consumers privately and directly | **Confirmed** | `R10-C39` |
| U-11 | Maintainer CRA/FDA status (`ASM-66`) | **Confirmed**: Maintain "not a manufacturer" assumption (retain documentation prepared for §6.1 CRA timelines) | **Confirmed** | `R10-C56`~`R10-C59` |
| U-12 | D11 confirmation: Accept that a remote peer can terminate the process (TH-53, AR-10) | **(a) confirmed**: Accept as recommended. However, any consumer where `PV-41` finds a counterexample must break the cycle or migrate to the runtime form before migration and be named in AR-10. **`AR-10` acceptance established** | **Confirmed** | Scope Doc §6 D11, ADR-041 item 3, `PV-41` |
| U-13 | D10 confirmation: Accept compat facade plaintext default and all-interface bind (TH-21, TH-39, AR-02, AR-04) | **(a) confirmed**: Retain plaintext default and all-interface bind in compat layer (secure defaults in new API only), remove `use_ssl=true` plaintext path (`SC-37`), log actual bound address (`SC-51`), warn/count verification disablement (`SC-74`). **`AR-02`, `AR-04` acceptance established** | **Confirmed** | Scope Doc §6 D10, ADR-022, ADR-023 item 1 |
| U-14 | Accept undetected use in child after `fork` (TH-58, AR-12) | **(a) confirmed**: Keep documented as unsupported only (`REQ-IO-29`). **`AR-12` acceptance established** | **Confirmed** | `REQ-IO-29`, ADR-049 item 3, `api-compatibility.md` §17 |

The remaining items in `tls-and-protocols.md` §18 (strict `WANT_WRITE` rule, `SSL_shutdown` after truncation, HTTP/2 field block (a), ~100 KiB per-connection TLS memory) belong to pre-verification (`PV-22`) and decision points rather than user decisions. Their security impacts are noted in §10.2.

## 10. Items Sent Back to Requirements/Design and Low-Confidence Items

### 10.1 Items Sent Back

| ID | Target | Details |
|----|--------|---------|
| R-1 | (Resolved: Requirements Rev. 5 rows 38~40) `tls-protocol-security.md` `REQ-SEC-04` | Add rows for the three design-enforced limits missing from the table: write-stall deadline default (SC-31, mechanism in `REQ-TMR-06`), name resolution queue cap (SC-32), and EMFILE retry interval (SC-33), each with a verification line. `K_max`, `H`, and TLS input were resolved in Rev. 1~2 rows 35~37 |
| R-2 | (Resolved) | Merging row 17 with close-wait deadline was resolved in Requirements Rev. 1 and ADR-007 Rev. 3. Kept for the record |
| R-3 | `runtime.md` `REQ-TMR-06` | The default and finalization method for close-wait deadline moved from `REQ-SEC-04` row 17 to runtime (Requirements Rev. 1, §5.3). Confirm `REQ-TMR-06`'s verification line includes a close-wait expiration test |
| R-4 | (Resolved) | Transport lists in `REQ-TLS-19`, `REQ-TLS-15`, `REQ-TLS-16`, and `REQ-SEC-03` were updated to "implemented transports" in Requirements Rev. 1 & 3. Kept for the record |
| R-5 | `tls-protocol-security.md` GAP-PRT-09, GAP-PRT-10 | Response-handling rules lacking R8 backing (bodyless HEAD/1xx/204/304 responses, CONNECT 2xx, obs-fold, no reuse after `Connection: close`, request-response matching) have no requirements. Promote them once `PV-32` produces the RFC 9112 client MUST list, and add response rows to SC-52 then (TH-32, UT-02) |
| R-6 | (Resolved: `REQ-OBS-09`) `REQ-OBS-03` or `REQ-SEC-04` | Attach a verification line to warning rate limiting (SC-70) |
| R-7 | `testability-build.md` `REQ-BLD-22` | Actual timelines are set in §6.1 of this document (2-day ack, 14-day initial response, <= 90-day embargo). Point the requirement wording to that section |
| R-8 | `testability-build.md` | No requirement exists for reproducible builds. Decide whether to make it a requirement and whether to supplement research (§5.4) |
| R-9 | Research (R7) | No factual claim confirms whether policy-compiler suites/groups are approved algorithms under the FIPS provider. Needed if U-1 (c) were chosen. (Rev. 1) Same research must check whether `crypto_random` (OS source) values fall within FIPS scope (ADR-027 item 3-1) |
| R-10 | Research (R8) | No primary sources for slow-read attacks and handshake CPU asymmetry (TH-03, TH-04). Needed to finalize defaults |
| R-11 | API Design (`api-compatibility.md`, in progress) | Must include places for `control: SC-nn` markers on config fields, the `insecure_no_verification` factory function, and actual bound-address queries. This document does not assign field names |
| R-12 | Test Plan (`plan/test/`) | Tests needed for controls without requirement verification lines (SC-29~SC-33, SC-49, SC-70, SC-73), plus allocation failure injection (§4.3) and SC tagging rules. (Rev. 1) All absorbed by Test Plan §3.5. Resolved |
| R-13 | (Resolved: `TST-INT-35`, `TST-BLD-16`, `TST-FLT-13`) Test Plan | (Rev. 1) Assign item IDs and SC control cells to the "TLS disabled" build tests (`tls-and-protocols.md` §19.2 tests 1~7) |
| R-14 | (Resolved; MSVC only remains) Test Plan, Research | (Rev. 1) SC-50 runtime major-version mismatch (`TST-INT-36`), SC-71 unhardened-build demonstration (`TST-BLD-13`), and SC-74 counter checks (9 behavioral tests) were added. Artifact inspection for MSVC hardening flags still needs R10 research |
| R-15 | (Resolved: ADR-047 Rev. 4, `adoption_group` in `api-compatibility.md` §9) API Design (`api-compatibility.md` §9, ADR-047) | (Rev. 1) State whether adopted connections enforce server connection cap (SC-01) and per-remote-address cap (SC-02); if not, document "accept caps are the application's responsibility" (TH-54) |
| R-16 | API Design (`api-compatibility.md` §12), Requirements Assumptions | (Rev. 1) Register the assumption requested by ADR-041 item 4 ("consumer code has no self-callback release or self-cycles") and verify with `PV-41`. Residual risk of TH-53 depends on this assumption |
| R-17 | (Resolved: ADR-050 Rev. 4 item 4, `api-compatibility.md` Rev. 9 §10.5) (Rev. 2) API Design (`api-compatibility.md` §19.3 mapping table, `api-migration.md`) | ADR-023 item 2 Rev. 4 made 0 a construction error for public limits and deadlines and delegated legacy compat-field 0 semantics to API design. Define whether legacy fields (`connection_options` timeout default 0, WebSocket `ping_interval` 0 = off, etc.) map to `deadline::off`, error, or warn. Any mapping must emit a warning and counter to uphold PR-2 (SC-65, TH-41) |
| R-18 | (Resolved: ADR-012 Rev. 5 item 6) Core Design, API Design | (Rev. 2) Handling remote-derived strings in runtime/API layer logs (TH-59). Design settled on a text-field type, length cap, and control-character escaping. Aligned SC-59 and TH-59 |
| R-19 | (Resolved: Test Plan second-pass review; four application-row mutations entered `V` via ADR-023 item 3-1 Rev. 5) (Rev. 2) Test Plan (`test-items.md`, `test-plan.md` §3.6, §4.2) | (1) SC-85: artifact inspection item for `REQ-TST-09` (`TST-BLD-18` created; check test-build positive control on regeneration). (2) SC-86~SC-88: §3.6 classification (SC tags added during processing). (3) SC-89: test for `REQ-PRT-30` (Recommended). (4) `TST-FLT-13`: switch injection to test translation unit (Decision J3; fixed during processing). (5) SC-62: `enable-sslkeylog` libssl matrix cell (V2-C-11). (6) SC-75, SC-77 artifact-change demonstrations (V2-C-18). (7) Missing predicates in SC-38, SC-42, SC-59, SC-60, SC-65, SC-68 (V2-C-19). (8) "Disable method" column for structural controls (V2-C-20). (9) SC-71 compile-stage and stdlib hardening (V2-C-21). (10) CI cells for `TST-SEC-08`, `TST-SEC-09`, `TST-SEC-10` (sole enabled tests for SC-61/62, SC-73, SC-60) (V2-C-01). (11) Stale SC-06/SC-50 wording in §3.6 (V2-B-13). (12) Pass criteria for G-8 automated-gate promotion (V2-D-18). (13) 0 and negative construction-error cases for SC-65 (ADR-023 Rev. 4). Regenerate §2.0a when done |
| R-20 | (Resolved: Decision J9) Core Design (ADR-008 item 5), Main Session | (Rev. 2) Resolver worker exhaustion (TH-12). Adopted only instrumentation for in-progress count and longest elapsed time (ADR-012 item 3, `REQ-OBS-10`). Dedicated resolver pool and per-name cap remain unadopted candidates. Residual risk is Threat Model UT-08 |
| R-21 | (Resolved: Main Session decision) Core Design, API Design | (Rev. 2) `fork` detection (TH-58). No new mechanism built; detection remains an unadopted candidate. Residual risk accepted as AR-12 and raised to §9 U-14 |
| R-22 | (Rev. 2) Execution Plan (`wbs.md`) | Task to measure the cost of enabling checks omitted in release (§4.8, `runtime-architecture.md` §8). Result either closes UT-09 or moves it to an AR |
| R-23 | (Rev. 2) Execution Plan (`roadmap.md` §5, `wbs.md`) | Add U-12 and U-13 to the user decision table and decision tasks. Confirmation of D10 and D11 is a precondition for AR-02, AR-04, and AR-10 (following V2-E-05 decision-task precedence) |

### 10.2 Low-Confidence Items

| Item | Reason |
|------|--------|
| Rows marked "judgment" in §3.3 per-deployment recommendations | Backed only by the ASVS level table (`R10-C66`) and FDA environment assumption (`R10-C48`). Regulated column was not researched against actual regulatory clauses |
| Cadences in §6 (6-month threat model, 6-month limits, weekly advisories, weekly batch fuzzing, 6-month EOL notice) | All are provisional values |
| U-2 revocation check default off | Same reason as `tls-and-protocols.md` §18; may change for regulated deployments |
| U-3 rejection in keylog environment | Detectability is unknown prior to `PV-27` |
| Quantitative defenses for TH-03, TH-04, TH-12 | Rely on provisional design constants without empirical claims |
| 64 KiB margin in SC-29 `K_max` | Provisional; too small disconnects legitimate peers, too large weakens memory defense |
| §7 recommendation (c) rationale 4 (treating feature gaps as advisories) | Unknown how legacy maintainers and consumers view them |
| Verification method for §2.7 gate controls (branch with gate disabled) | Judgment chosen because ADR-023 code mutation does not apply |
| HTTP/1.1 client response controls (SC-52 response part, SC-79~SC-84) | Requirements (`REQ-PRT-48`~`54`) rely only on general receiver claims in R8 and subject checks of the RFC copy; limits rows 29~34 are all provisional |
| Strict `WANT_WRITE` rule and `SSL_shutdown` after truncation | If wrong, tests for TH-17 (calls after fatal error) and TH-26 (truncation) controls (SC-47, SC-48) may vary across OpenSSL versions; decided by `PV-20` and `PV-22` |
| ~100 KiB per-connection TLS memory | Memory budget multiplied by SC-01 default 1000 (~100 MiB, judgment) is not measured (`R7-C109`); measured by `TST-PERF-07` |
| Config field names in §2.0a (Rev. 1) | Most are "TBD" and "example names" are unfinalized; update cells once API design assigns names |
| U-12, U-13 confirmation (Rev. 3, 2026-12-07) | User confirmed (a) on 2026-12-07, establishing acceptance of AR-02, AR-04, and AR-10. However, `PV-41` counterexample check and `ASM-53` consumer confirmation still run in Phase 0 |
| TH-59 (log forgery) and TH-58 (`fork`) | Judgment threats without supporting claims in research; outcomes (log parser spoofing, TLS state reuse) are also judgments |
| Classifying TH-53 as a threat (Rev. 1) | Remote input only triggers callbacks; termination occurs due to where consumer code drops handles. Whether consumers have such code is unknown prior to `PV-41` |
| Remaining part of TH-54 (Rev. 1) | Connection caps apply per adoption group (R-15 resolved). `H` and accept rate remain application responsibilities unverifiable by the library. Group name `adoption_group` is provisional |
| Judgment that "TLS disabled" package introduces no new threat (Rev. 1) | Assumes all security names fail at construction (§19.2 structural guarantee) leaving only availability. §19.2 tests entered as `TST-INT-35`, `TST-BLD-16`, `TST-FLT-13` (R-13 resolved); the judgment itself remains unverified until test execution |

## Revision History

- **Initial Edition (2026-12-06).** 84 controls (all new work), covering all 37 rows of `REQ-SEC-04` (miscounted conditional rows as 11; fixed to 12 in Rev. 1). 11 security principles, 11 release gates, 11 user decisions, 12 send-backs (R-2 and R-4 recorded as resolved). Before finalizing, re-read and incorporated `tls-protocol-security.md` Rev. 1~4, ADR-007 Rev. 3, and `runtime-architecture.md` Rev. 3 updates: `REQ-SEC-04` rows 29~37, `REQ-PRT-48`~`54`, `REQ-TLS-44`, GAP-PRT-09/10, close wait in `REQ-TMR-06`, `ASM-59`, `ASM-80`~`84`, `ASM-100`, `PV-13`, `PV-34`.
- **Revision 1 (2026-12-06).** Aligned with revisions across the three design docs (TLS design §19, §4.6, §8.1, ADR-020 item 9, ADR-022 items 5-1 & 9, ADR-023 items 2~4, ADR-024 items 2-1 & 4-1, ADR-027 item 3-1, `api-compatibility.md` §14 and C-18~C-30, ADR-041, ADR-047, ADR-048, ADR-050, ADR-003 Rev. 4, ADR-009 item 3-10), Test Plan (§3.5~§3.7, §12 R-10), and Requirements Rev. 5~8 plus `REQ-OBS-09`. No identifiers changed.
  - New sections: §2.0a (config fields `struct.field`, Conditional column, test items, verification methods for partially covered controls), §2.9 (error values and close outcomes mapping).
  - Updated controls: SC-29 (`R12`, byte floor, test IDs), SC-30 (fixed Disable cell from "unlimited" to "Not allowed, 1~N"; excluded adopted sockets), SC-35/36/37/73 (TLS-disabled build tests, adopted sockets), SC-40/50/71/74 (remaining parts), SC-43 (ticket key ring and injected clock), SC-49/SC-63 (RNG source moved to OS calls, `internal_error`), SC-54 (handshake body 400), SC-55 (`PARSE_FAIL`/`LIMIT_FAIL`), SC-58 (F1/F3), SC-62 (error value), SC-70 (`REQ-OBS-09`).
  - Updated §3.2 verification-disable row, §3.4 operational guidelines 9~11, §4.6 forbidden list, §9 U-1/U-9, §10 R-1/R-6/R-12 resolved, R-9 expanded, R-13~R-16 added, five rows in §10.2.
  - Bug fix: §2.8 conditional row count fixed from 11 to 12 (1+7+3+1).
  - No new controls; count remained 84. New threats TH-53, TH-54 (`threat-model.md` Rev. 1).
  - Addendum (team-lead R-15 response): updated SC-01/SC-02 (`adoption_group`), operational guideline 9, and §10.2 per ADR-047 Rev. 4, and marked R-15 resolved.
  - Addendum (Test Plan R-20, R-23): verified R-20 across the document (`RAND_bytes` remains only in forbidden-check target SC-49/§4.6 and SC-63 history note; no place specifies `RAND_bytes` as source). Marked SC-06 conditional (J-1) per R-23; conditional rows became 13 (J-1: 2, J-2: 7, J-3: 3, J-4: 1) and counts became Behavioral 60, Deferred 13.
  - Addendum (Test Plan §3.6 update): re-extracted §2.0a Tests/Checks and Kind from `test-items.md` (Behavioral 61, Demonstration 8, Cross-check only 2, Deferred 13). Updated partially covered table (SC-50, SC-74 resolved; SC-71 MSVC only). Marked R-13 resolved and R-14 MSVC-only remaining.
  - Addendum (Migration Plan R-13): added EOL notice for legacy `network_system` in §6.5. The 6-month notice (provisional) matches Migration Plan §10.1 item 3. Migration Plan §10.3 recommendation (d) does not conflict with U-6 (c) (U-6 covers reporting; §10.3 covers fixing).
  - Addendum (new test plan items): re-extracted §2.0a Tests/Checks (`TST-INT-37`, `TST-INT-38`, `TST-SIM-37`, `TST-SIM-38`, SC-83 in `TST-SIM-36`). Kind counts unchanged. SC-40 gained `TST-INT-38` but remains partially covered because datagram/quic profiles are still J-3/J-4 conditional.
  - Addendum (trace script): added `REQ-SEC-04` rows 38~40 to SC-31~SC-33 REQ cells and removed stale R-1 text ("no requirement verification line", "no default row"). Added `REQ-BUF-09` (same queue cap) to SC-32.
- **Revision 2 (2026-12-06).** Processed second cross-review (`reviews/v2-plan/`) findings; disposition record in `reviews/v2-plan/dispositions/plan-sec.md`. No identifiers changed.
  - 5 new controls: SC-85 (production artifacts free of test seams, §2.7), SC-86 (SIGPIPE suppression), SC-87 (close-on-exec), SC-88 (in-callback stop/wait), SC-89 (WebSocket Origin list) (§2.4). Total 89 controls.
  - Updated controls: SC-34 (row 35 definition, V2-B-22), SC-41 (`TST-INT-22`, `R2-C78`, V2-D-14), SC-49/SC-63 (Decision J3: no RNG in production `sys_api`, test translation unit; Decision J4: sync/async errors), SC-50/SC-74 (stale wording), SC-58 (does not mitigate TH-53, Decision J1), SC-59/SC-67 (TH-59, TH-61), SC-61 (allowlist and artifact inspection, V2-D-03), SC-62 (V2-C-11), SC-64 (TH<->SC bidirectional cross-check, V2-D-15), SC-65 and deadline Disable cells (0 is construction error, `deadline::off`, V2-D-04, ADR-023 Rev. 4), SC-71 (V2-C-21), TH column symmetry (V2-D-15).
  - Updated PR-2 (SC-79~SC-84 and deadlines, V2-B-21, V2-D-04), §2.0 (exception for structural controls, V2-C-20), §2.0a (SC-02 default, 5 new rows, 6 partially covered controls, SC-75/SC-77 judgment withdrawn, V2-C-18/19), §2.9 SC-63 (Decision J4), §3.2 and U-7 (D10 recommendation, Decision J1), §3.4 items 12~14, §4.6 (Decision J3), new §4.8 (V2-D-10), G-6/G-8 (V2-D-03, V2-D-18), §6.4.
  - Added §9 U-12 (D11 confirmation, TH-53), U-13 (D10 confirmation), §10.1 R-17~R-23, and two rows in §10.2.
  - Re-extracted §2.0a from `test-items.md` and `test-plan.md` §3.6 after test-plan updates: Behavioral 62 (`V` 47, `S` 15), Demonstration 14, Deferred 13, Total 89 (final regeneration: four application rows SC-36/38/40/43 moved from `A` to `V`). Aligned partially covered table with Test Plan §3.6 (reverted SC-50 resolved status; SC-68/SC-75/SC-77 moved to Demonstration). Resolved R-19.
  - Addendum (Main Session decisions R-20, R-21, ADR-012 Rev. 5): marked R-18, R-20, R-21 resolved. Added §9 U-14 (`fork`, AR-12). Added runtime/API text-field rules to SC-59.
  - Addendum (handoffs from design-doc updates): SC-45 and §3.4 item 4 (Windows store exception, Threat Model AR-17), SC-43 and §2.9 (ticket-key generation failure), SC-74 (disable selection count, ticket-key failure count, collector-path release count), SC-65 and R-17 resolved (ADR-050 item 4), corrected SC-86/SC-87 design location to `runtime-architecture.md` §6.3, §3.4 items 10 & 12, Decision J9 noted in R-20, §4.8 acceptance stance.
  - Addendum (`REQ-SEC-04` row 41): expanded SC-84 to cover row 41 (response chunk line length) without minting a new control; test `TST-UNIT-11`. Fixed stale row 34 wording ("same as row 28, provisional") per Requirements Rev. 10.
