---
doc_id: "NET-ARCH-040"
doc_title: "Round 2 Cross-Verification Disposition Record: TLS & Protocol Design (arch-sec)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# Round 2 Cross-Verification Disposition Record: TLS & Protocol Design (arch-sec)

- Date: 2026-12-06.
- Target documents: `plan/architecture/tls-and-protocols.md`, ADR-020–ADR-027.
- Inputs: `rulings.md`, and the five review reports (`v2-a-evidence.md`, `v2-b-consistency.md`, `v2-c-coverage.md`, `v2-d-security.md`, `v2-e-plan.md`).
- Methodology:
  - Located all findings across the five reports that point to the above documents as a location or recommendation, including findings assigned to this owner by the rulings.
  - Re-read the evidence claims (R7, R8) and the original design text before deciding. Verified evidence claims: `R7-C63`, `R7-C84`, `R7-C85`, `R7-C110`, `R7-C118`, `R8-C177`, `R8-C207`, `R8-C208`.
- Recorded as "Revision 4" in each document's revision history. Added a new revision history section to ADR-021.

## Summary

| Disposition | Count |
|-------------|------:|
| Target rows (29 findings + 2 ruling items: J1, J4 hand-offs) | 31 |
| Applied | 22 |
| Partially Applied (this document's share applied, remainder handed off) | 8 |
| Hand-off Only | 1 |
| Rejected | 0 |

- Addendum (three main session directives): 9 rows, all applied (B3 applied + handed off). See the "Additional Dispositions" section below.

- Reason for zero rejections: upon re-reading the source texts, the reviewers' factual observations were correct for all findings.
- Three fixes differed from the reviewers' recommendations; all three were counted as "Applied":
  - V2-B-01: Set `error_kind` to `internal_error` rather than `security_failure`, following Ruling J4.
  - V2-B-19: Removed synchronous names from the category values.
  - V2-D-04: Blocked deadline 0 only on the public surface; the runtime's internal 0 rule remains unchanged.

## Disposition Table

| Finding | Disposition | Location Modified | Description |
|---------|-------------|-------------------|-------------|
| V2-A-02 (Major) | Applied | ADR-022 Clause 4, Satisfaction Table, Re-evaluation Conditions; TLS Design Section 12 `PV-26`, Section 13 | Re-read `R7-C63` and confirmed the reviewer is right. <br>• Windows winstore cannot enumerate the store, so `REQ-TLS-21` was changed to "Partial" (Windows default path undecided). <br>• Added "Fallback via Windows exception" to `PV-26` outcomes that change the decision. <br>• Documented the condition that store constraints (EKU, name constraints, expiration overrides) are not checked. <br>• Kept winstore as the default (judgment and rationale in Clause 4). Risk registration handed off to the Security Plan. |
| V2-A-05 (Minor) | Applied | ADR-021 Clause 1 | Fixed the reason 3.6 is excluded from the list using `R7-C85` (13-month support) and `R7-C84` (released 2025-10-01). |
| V2-A-06 (Minor) | Partially Applied | TLS Design Section 4.3, ADR-024 Consequences, ADR-025 Clause 1 Table | Added "suspected, static inference" to all three places. `api-compatibility.md` line 416 belongs to API Design and is handed off. |
| V2-A-09 (Minor) | Applied | ADR-026 Context | Split blank lines into "reject or ignore that line" (cross-checked against `R8-C177` source). The decision (reject) is unchanged. |
| V2-A-10 (Minor) | Applied | ADR-027 Context | Added "judgment" and rationale to the hash seed sentence. Corrected `SSL_OP_CLEANSE_PLAINTEXT` to "clears OpenSSL's internal copies; app buffers are the app's responsibility" (`R7-C110`, `R7-C118`). |
| V2-B-01 (Major) | Applied (Ruling J4) | TLS Design Sections 4.6, 8.5, 19.5; ADR-024 Clause 2-1; ADR-027 Clause 3-1 | • Removed `crypto_random_failed` from `network.tls`. <br>• `crypto_random_failed` (async) in `network.websocket` has `error_kind` `internal_error`, firing one error notification followed by one close notification. <br>• Split ADR-027's "`Result` on any path" into synchronous and asynchronous paths. <br>• Adding the `internal_error` condition to `error_kind` is handed off to ADR-048. |
| V2-B-02 (Major) | Applied | ADR-022 Clause 9.7 | Corrected the third target of the new constant to "OpenSSL internal PRNG initialization failure". The `ASM-33` wording in Requirements is handed off. |
| V2-B-03 (Major) | Applied (Ruling J3) | ADR-027 Clause 3-1, ADR-024 Clause 2-1, TLS Design Section 10 Table & 19.2 Test 7 | • OS RNG calls reside only in the single `crypto_random` implementation file—omitted from the `sys_api` table and not exposed as a function pointer. <br>• Fault injection swaps in a test-build-only translation unit at link time; absence of those symbols in production and installed artifacts is checked via artifact inspection. <br>• Clarified "no injection" as "neither value injection nor fault injection in production builds". |
| V2-B-05 (Major) | Applied (Ruling J5) | TLS Design Section 4.6 `invalid_policy` row | Removed "values unsupported by the transport" and moved them to `operation_not_supported`. |
| V2-B-06 (Major) | Applied (Ruling J7) | ADR-025 J-1 | Split the trigger into two stages. <br>• Always open once `PV-42` results arrive; if unused, close immediately as excluded. <br>• Only when used, decide after passing "first-stage" tests (runtime, TLS, HTTP/1.1 client, WebSocket) and obtaining the `PV-32` server MUST count. Clarified that this "first stage" is not a phase number from the Execution Plan. <br>• Handed off to the Roadmap and WBS. |
| V2-B-07 (Major) | Applied (Ruling J7) | ADR-025 J-3 | `ASM-30` check is always performed. If no deployment exists, close as excluded without `PV-29`. `PV-29` is conditional. Handed off to the Roadmap and WBS-J3.3. |
| V2-B-10 (Minor) | Partially Applied | TLS Design Section 0 | Fixed Core Architecture PV range to `PV-01`–`PV-15`. `PV-50` in `test-plan.md` and `migration.md` is handed off. |
| V2-B-11 (Minor) | Applied | TLS Design Section 12 `PV-31` | Changed "to be created" to "elevate documentation verification of supported platform OS calls to a research claim". |
| V2-B-19 (Minor) | Applied | TLS Design Sections 4.6, 8.5, 19.5 | Designated synchronous failure names (`no_trust_anchors`, `library_version_mismatch`, `keylog_environment`, `invalid_policy`, `invalid_field`) as `details` names rather than category values. Thus all category values are asynchronous and all map to `error_kind` (consistent with J4's "every value in a category has a mapping"). Left the `local_misuse` row blank. Handed off to ADR-048 Clause 1 line 61 to align the wording. |
| V2-C-03 (Major) | Partially Applied | TLS Design Section 13, ADR-025 Satisfaction Table | • Split range row `REQ-PRT-03`–`09` into `03`–`08` (decided) and `09` (deferred J-1). <br>• Marked the decision column for `REQ-PRT-10`–`22`, `31`, `32`–`41`, `43`–`45`, and `REQ-TLS-43` as "Deferred: ADR-025 J-n". <br>• Also marked `REQ-PRT-22` and `44` in the ADR-025 Satisfaction Table as "Deferred (J-2)". <br>• Script rules (Ruling J10) handed off to the respective owner. |
| V2-C-09 (Major) | Applied (Design) + Handed Off (Tests) | TLS Design Section 8.2 L1, ADR-024 Clause 3 L1 | The design lacked explicit rules. Added three rules: <br>• Before adding a digit, if `v > (max − d)/16`, it is `malformed`. <br>• Leading zeros are accepted, but the entire chunk line must fit within the limit. <br>• The value is used as a buffer size only after comparison against the limit. <br>Hand-crafted test cases handed off to the Test Plan. |
| V2-C-15 (Minor) | Hand-off Only | - | The design statement (Section 19.4: `stop()` emits no notification at all) is already correct. The stop case in the requirement verification row is handed off to Requirements, and adding `REQ-TLS-44` to `TST-SIM-03`'s targets is handed off to the Test Plan. |
| V2-D-03 (Major) | Applied | ADR-027 Clause 4-1 & Consequence 3, TLS Design Section 10 Table | Changed key-logging guard to an allowlist. <br>• On single-config generators, enabled only when `CMAKE_BUILD_TYPE` is `Debug`. <br>• On multi-config generators, compiled only under `$<CONFIG:Debug>`. <br>• Verified via inspection that installed/packaged artifacts have zero references to the callback. <br>SC-61 and gate G-9 handed off to the Security Plan. |
| V2-D-04 (Major) | Applied | ADR-023 Clause 2 | Setting deadline to 0 on the public limits struct is a construction error. Disabling is selected solely via a named sentinel value, which emits a warning and increments a counter. The internal runtime 0 rule (ADR-007 Clause 8) remains unchanged. Adding "disable deadline" to AR-06 and SC-65 is handed off to the Security Plan. |
| V2-D-05 (Major) | Applied | ADR-023 Clause 2 | Documented that the per-remote-address limit was inactive in the default configuration. Added IPv6 prefix-grouping configuration (default /64, provisional value, no research claim). TH-01 residual handed off to the Security Plan. (Addendum) Updated to match Requirements Revision 10 Row 2: default is smaller than Row 1, and both the value and the IPv6 default prefix are determined by `WBS-0.18`; retracted the /64 provisional value and "same value" wording. |
| V2-D-06 (Major) | Applied | ADR-023 Clause 2 `H` | When `N = unlimited`, the default for `H` is `⌈N/4⌉` computed from `N`'s default value; `H` must be finite, and this is noted in the warning text. Added one test. (Addendum) Updated to match Requirement Row 36: "construction error if `H` is not explicitly specified". |
| V2-D-07 (Major) | Applied (Ruling J3) | Same as V2-B-03 | Removed any mechanism to swap the implementation in production builds (link-time test translation unit, artifact inspection). Elevating `REQ-TST-09` to Mandatory and registering the threat are handed off to Requirements and the Security Plan. |
| V2-D-11 (Major) | Partially Applied | TLS Design Section 10.2 `ws_frame_codec` | Added design rules: <br>• A continuation without a start frame or a new data frame mid-fragment triggers 1002; control frames may appear between fragments (`R8-C207`). <br>• A 1-byte Close payload triggers 1002 (`R8-C208`); unaccepted status codes trigger 1002 (judgment); invalid UTF-8 in the Close reason triggers 1007. <br>Expanding `REQ-PRT-24` and `27` is handed off to Requirements (no new requirement created here). |
| V2-D-12 (Major) | Partially Applied | ADR-026 Clause 2-3 | Extended outbound error rules to the start-line. Method accepts token characters only; request-target containing CR, LF, NUL, SP, or other control characters is an error. Same applies to WebSocket handshake request-targets. Expanding `REQ-PRT-08` is handed off to Requirements. |
| V2-D-14 (Major) | Partially Applied | ADR-022 Clause 2 | Added rule that with `client_auth = required`, a client without a certificate fails the handshake. Also noted that `R2-C78` and `R2-C111` are blocked by this field (DTLS follows J-4). Security Plan Section 4 table and SC-41 tests handed off. |
| V2-D-17 (Minor) | Partially Applied | ADR-022 Clause 6 | Documented that disabling revocation checks by default is a recommendation awaiting U-2, and that AR-03 holds only once U-2 is confirmed. Threat Model AR table handed off. |
| V2-E-02 (Blocking) | Applied (Ruling J7) | ADR-025 J-3, Clause 3 | If no deployment exists, J-3 closes without a prototype and does not block archival. Dependency ordering between WBS-J3.x and WBS-6.15 handed off to the Execution Plan. |
| V2-E-20 (Minor) | Applied | ADR-025 Header, Clause 3 | Fixed header revision number. Even when a decision point closes with the default conclusion, the outcome is recorded in a single new ADR (ADR-028 or later). The task completion criterion is "a new ADR exists". Handed off to the Roadmap and WBS. |
| V2-E-21 (Minor) | Applied (Ruling J7) | ADR-025 J-1 | Same as V2-B-06. When unused, it closes right after `PV-42`, shortening the archival path. |
| Ruling J1 | Applied | TLS Design Section 19.7 | Changed "D10 is a decision to retain…" to "is a recommendation awaiting user confirmation". All other mentions of D10 already read "recommendation". |
| Ruling J4 scope hand-off | Applied | Above V2-B-01, Addendum A | Re-verified once ADR-048 Revision 4 (Clause 1-1) was published (see Addendum below). |

## Additional Dispositions (Revision 4 Addendum)

Incorporated three main session directives into the same Revision 4: align with ADR-048 Revision 4, decide new requirements from Requirements Revision 10, and update ADR-025 wording plus Core J3 references. Verified evidence: `R7-C63`, `R7-C76`, `R8-C207`, `R8-C208`, `R8-C210`, Core ADR-011 Clause 1, `runtime-architecture.md` Section 8.

| Item | Disposition | Location Modified | Description |
|------|-------------|-------------------|-------------|
| A. Cross-check ADR-048 Clause 1-1 | Applied | TLS Design Section 19.5 Table & 19.5.4; ADR-022 Clauses 9.7 & 5-1; ADR-027 Clause 3-1 | • Section 19.5 Table: removed the condition text on the `internal_error` row and added `connect_failed` and `cancelled` rows. No layer category value maps to those two (judgment: connection refused, resolution failure, and cancellation are runtime values). <br>• Corrected `details` from "layer value name" to synchronous-only names. <br>• Narrowed Section 19.5.4 `internal_error` to synchronous paths (previously "on any path such as hash seed, ticket key, etc."). <br>• Gap found during cross-check: server ticket key generation is an async path inside the handshake and was missing from the ADR-048 table. Decided to omit issuing a ticket and record only a log and counter (ADR-022 Clause 5-1; continuing to use stale keys violates `R7-C76`). Added return-value check to `PV-35`. Handed off to ADR-048. |
| B1. `REQ-PRT-55`, `56` | Applied | ADR-024 Clause 4-2 (new) & Satisfaction Table; TLS Design Section 10.1 `ws_frame_codec` & Section 13 | Both fragment ordering violations and invalid Close payloads (1 byte, 1005, 1006, 1015) perform `send_then_close` with Close 1002. Narrowed the initial "unacceptable status code, judgment" to the three codes in `R8-C210`; other ranges checked in `PV-32`. |
| B2. `REQ-PRT-57` | Applied | ADR-026 Clause 2-3, Clause 5 Table, Satisfaction Table; TLS Design Section 13 | The start-line rule in Clause 2-3 (V2-D-12) was already decided. Added rows to the Clause 5 Table and Satisfaction Table. Closed the V2-D-12 requirements hand-off. |
| B3. `REQ-SEC-12` | Applied + Handed Off | ADR-023 Clause 2 & Satisfaction Table; TLS Design Section 13 | Both limits and deadlines treat 0 and negative values as construction errors. Dropped "allow 0 bytes" for size limits (the requirement's verification text demands a construction error for 0 on every row). Conversion of legacy compatibility field 0 handed off to API Design. |
| B4. `REQ-TLS-21` | Applied | ADR-022 Clause 4 & Satisfaction Table; TLS Design Section 12 `PV-26` & Section 13 | Recorded the Windows system store as a requirement exception without an alternative verdict. Judgment: on a store supporting lookup by name only (`R7-C63`), a fixed root-name list creates false errors and becomes stale. Changed verdict from "Partial" to "Satisfied". |
| B5. `REQ-SEC-04` Row 2 | Applied | ADR-023 Clause 2 | See V2-D-05 Addendum above. |
| B6. `REQ-SEC-04` Row 36 | Applied | ADR-023 Clause 2 `H` | See V2-D-06 Addendum above. |
| C. ADR-025 J-1 & J-3 wording | Applied | ADR-025 J-1 Title, J-3 first line | Renamed J-1 title to "HTTP/1.1 Server and Compression" so it is not misread as an opening trigger. Noted that "first stage" applies only to the two-stage decision and differs from Roadmap "Phase 1". Bolded in J-3: "If it is confirmed that no QUIC deployment exists, closes as excluded without `PV-29` prototype". |
| E. Section 19.3 compatibility field 0 | Applied | TLS Design Section 19.3 `ping_interval` & pool rows | Aligned with ADR-050 Revision 4 Clause 4. New API 0 is a construction error; disabling uses `ping_interval::off` (example name). Only compatibility 0 translates to named disable / infinite wait with a warning and SC-74 counter. The hand-off above ("API Design (5)") was resolved by ADR-050. |
| F. Hash seed timing | Applied | ADR-027 Clause 3-1, TLS Design Section 13 & 19.5.4 | Drawn once inside `create_*`. Failure is a synchronous `internal_error`, so it fits the existing ADR-048 synchronous row with no row to hand off. |
| G. Log injection (`TH-59`) | Applied + Handed Off | ADR-027 Clause 2, TLS Design Section 10 Log row | Certificate subject/SAN, SNI, and peer ALPN list are emitted at debug level strictly as ADR-012 Clause 6 text fields. Header values, Close reasons, and GOAWAY data remain omitted (stricter rule). Adding log test cases handed off to the Test Plan. |
| H. Test Plan R-26, R-27 | Applied | ADR-023 Clause 3-1 (new, Revision 5), ADR-026 Clause 5 Table (Revision 5) | R-26: Defined allowable mutations for SC-36, 38, 40, and 43 as "enforcing the weakest value" and documented each item's location and expected failing test. R-27: Added `malformed` for chunk-size overflow/syntax error and `limit_exceeded` for line/body limits. The `REQ-PRT-57` row was already present. |
| I. Origin expectations (SC-89, `TST-UNIT-26`) | Applied | ADR-026 Clause 6 (new, Revision 6), TLS Design Section 12 `PV-32` & Section 13 | Missing Origin header is accepted (`R8-C55`, `R8-C57`). Comparison compares (scheme, host, port) case-insensitively on scheme/host with default port filled in (judgment; RFC 6454 is not in research, so verify in `PV-32`). Malformed, duplicate headers, or `null` return 403. |
| J. Four remaining re-verification remarks (`v2-recheck-abc.md`) | Applied + Handed Off | ADR-022 Clause 4; TLS Design Section 4.6 note & Section 8.2 L1; ADR-026 Satisfaction Table & Clause 5 Table | (1) Marked ADR-022's "Windows undecided" as superseded wording. (2) Noted "changed in Revision 4" on the Section 4.6 Revision 2 annotation. (3) Marked `REQ-PRT-10`, `11` as "Deferred (J-2)". (4) Updated chunk line limit from Row 28 to "client chunk line limit, no provisional value (`WBS-0.18`)" and documented `TST-UNIT-11` criteria (test sets L, accepts L, rejects L+1 with `limit_exceeded`, overflow/syntax with `malformed`). Handed off to Requirements: client chunk line row is absent and Row 34 points to Row 28 which lacks a value. (5, Minor) Marked the retracted "/64 provisional value" and "SC-02 inactive" sentences in ADR-023 Clause 2 as retracted. |
| D. Referencing Core J3 | Applied | ADR-027 Clause 3-1, ADR-024 Clause 2-1, TLS Design Section 10 Table & 19.2 Test 7 | Pointed the test translation unit placement to Core ADR-011 Clause 1 and `runtime-architecture.md` Section 8 (Revision 5). Short reads are also treated as failures (injection scope of ADR-011 Clause 1). |

## Hand-offs (Other Documents, Including Requirements Owner)

Hand-offs closed during the Addendum are struck through (`~~`).

| Recipient | Content | Finding |
|-----------|---------|---------|
| API Design (ADR-048) | ~~(1)–(3) `internal_error` condition, synchronous names as `details`, async `crypto_random_failed` row~~ (resolved by ADR-048 Revision 4). (4, Addendum) Add a third path to the Clause 1-1.4 table: `crypto_random` failure during server ticket key generation omits issuing a ticket and records only a warning log and counter with no error notification (ADR-022 Clause 5-1). ~~(5, Addendum) `REQ-SEC-12`: specify in the `api-compatibility.md` mapping table how legacy compatibility field 0 is handled; if 0 is accepted as disabled, the same warning and counter must fire~~ (ADR-050 Revision 4 Clause 4). | V2-B-01, V2-B-19, J4 |
| API Design (`api-compatibility.md`) | Add "suspected, static inference" to `R2-C75` at line 416. Align `local_misuse` mapping in Section 16.1 with TLS Design Section 19.5. | V2-A-06, V2-B-19 |
| Requirements | (1) Fix "cryptographic RNG failure" in `ASM-33` to "OpenSSL internal PRNG initialization failure". ~~(2) `REQ-TLS-21` Windows exception~~ (Requirements Revision 10). (3) Fix the stop case in `REQ-TLS-44` verification row to "0 notifications". ~~(4) Fragment ordering and Close payload~~ (`REQ-PRT-55`, `56`). ~~(5) Outbound start-line~~ (`REQ-PRT-57`). (6) Elevate `REQ-TST-09` to Mandatory. | V2-B-02, V2-A-02, V2-C-15, V2-D-11, V2-D-12, V2-D-07 |
| Core Architecture | ~~Remove RNG calls from `sys_api` table in ADR-011 Clause 1 and `runtime-architecture.md` Section 8, and document the test-build-only translation unit approach (Ruling J3)~~ (Core Revision 5). Document alongside it that ADR-007 Clause 8's "deadline 0 = off" remains an internal runtime rule while the public surface is converted to a named sentinel by ADR-023 Clause 2. | V2-B-03, V2-D-07, V2-D-04 |
| Security Plan | (1) Register unchecked Windows store constraints as a risk. (2) Update SC-61 to allowlist and artifact inspection, and place a 0-callback-reference check in gate G-9. (3) Add "disable deadline (named sentinel)" to AR-06 and SC-65. (4) Record IPv6 prefix grouping in TH-01 residual. (Addendum) Do not add "SC-02 inactive in default config" as it was eliminated by Requirement Row 2 Revision 10 (default < Row 1). (6, Addendum) Expand SC-65 scope to "construction error on 0/negative for all limits and deadlines" (`REQ-SEC-12`). (7, Addendum) Add the `REQ-TLS-21` exception (0 anchors not reported on Windows system store) to the public documentation list. (5) Add `R2-C78` row to Section 4 table and include `client_auth = required` failure in SC-41 tests. (6) Register the threat of test hooks entering production builds as a TH item. (7) Mark AR-03 as awaiting U-2 decision. | V2-A-02, V2-D-03, V2-D-04, V2-D-05, V2-D-14, V2-D-07, V2-D-17 |
| Test Plan | (1) Add chunk-size overflow cases (`FFFFFFFFFFFFFFFF`, `10000000000000000`, many leading zeros, limit+1) to `TST-UNIT-11`, etc. (2) Add `REQ-TLS-44` to `TST-SIM-03` targets. (3) Update `TST-FLT-13` injection location to test-build-only translation unit. (4) Align `TST-UNIT-22` expectation table with Section 19.5 (excluding synchronous names). (5) Add tests for WebSocket fragment ordering and Close payload, forbidden characters on outbound start-line, `client_auth = required`, `H` when `N = unlimited`, and construction error for public deadline 0. (Addendum) Fragment ordering & Close payload tests at two layers (core, adapter) matching `REQ-PRT-55`, `56` verification wording. Expand construction-error tests to 0/negative on all limit rows (`REQ-SEC-12`). Construction error when `N = unlimited` and `H` is omitted. Assert remote address default < server-wide default. Inject ticket key generation failure -> full handshake without ticket and counter 1. (6) Fix PV range `PV-50` to `PV-51`. | V2-C-09, V2-C-15, J3, J4, V2-D-11, V2-D-12, V2-D-14, V2-D-06, V2-D-04, V2-B-10 |
| Execution Plan (Roadmap, WBS, Migration) | (1) Align triggers and default conclusions for J-1 and J-3 with ADR-025 Revision 4. Make J-3 prototype (J3.2) conditional and fix the dependency between J3.3 and WBS-6.15. (2) Fix the completion criterion for decision outcomes to "a new ADR exists". (3) Count "Deferred" cells separately in the traceability script (Ruling J10). (4) Fix `PV-50` to `PV-51` in `migration.md`. (5, Addendum) In Roadmap Section 2.8 table, change J-1 from "after Phase 1 tests pass" to "once `PV-42` results arrive", and J-3 from "deployment with QUIC enabled exists" to "`ASM-30` check (always performed)". Updated ADR-025 in the Revision 4 Addendum (J-1 title, J-3 first line). | V2-B-06, V2-B-07, V2-E-02, V2-E-20, V2-E-21, V2-C-03, V2-B-10 |

## Traceability Script Results

Re-ran `python3 -I tools/build_trace.py` (after this disposition):
- 206 Mandatory requirements: 0 decision blanks, 0 test blanks, 0 task blanks.
- 44 Pre-verifications: 0 mismatches.
- 0 warnings.

Re-ran after the Addendum (the script has been updated per Ruling J10):
- 211 Mandatory requirements: 2 decision blanks (8 strict), 0 test blanks, 0 task blanks.
- Decisions: 137 satisfied, 36 deferred, 30 assigned, 6 range-row/tension/hand-off-only, 2 blanks.
- This owner's requirements (`REQ-TLS-*`, `REQ-PRT-*`, and `REQ-SEC-04`, `12` in ADR-023) have 0 blanks even under strict counting. Range rows that previously counted as strict blanks (`REQ-TLS-09`–`12`, `32`–`33`, `REQ-PRT-03`–`08`, `23`–`29`) were split into single-requirement rows in Section 13. The remaining 2 blanks are `REQ-MIG-08` and `09` (procedural requirements, Ruling J12), which are outside this owner's scope.
- 44 Pre-verifications: 0 mismatches.

(Note from the initial pass below.) At that time, the script did not yet count Ruling J10's "Deferred" cells separately; the "Deferred: ADR-025 J-n" rows in Section 13 were counted as having a decision. Once the script is updated, that count will appear separately.
