---
doc_id: "NET-QUAL-008"
doc_title: "Round 2 Cross-Verification Disposition Record: Test Plan (plan-test)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "QUAL"
---

# Round 2 Cross-Verification Disposition Record: Test Plan (plan-test)

Date: 2026-12-06. Target documents: `plan/test/test-plan.md`, `plan/test/test-items.md`. Rulings and disposition rules: `rulings.md`.

`test-items.md` has no revision history section. Changes to both documents were recorded together in the Round 2 verification row of `test-plan.md`'s revision history (same convention as prior revisions).

## 1. Metrics After Disposition

- Items: 211 enabled, 10 check, 8 deferred, 229 total (previously: 200, 9, 8, 217). New items: `TST-UNIT-25`, `TST-UNIT-26`, `TST-SIM-39`, `TST-INT-40`–`45`, `TST-SEC-11`, `TST-BLD-18`, `TST-CHK-10`.
- 211 Mandatory requirements (`index.md` Section 6 index, regenerated): 169 enabled, 4 check, 38 deferred, 0 blanks. 86 Mandatory requirements with only one enabled test.
- 0 enabled items without a CI slot; 0 enabled items without a unit (`TST-PERF-01` is an additional condition on the runtime core unit). `tools/build_trace.py`: "0 enabled tests not running".
- 89 controls: 62 behavioral (`V` 47, `S` 15), 14 demonstration, 0 cross-check only, 13 deferred, 0 untested. Every row has a disable mechanism. `REQ-SEC-06` is "covered (awaiting demonstration verdict)". Known potential gap candidates: SC-38 items 3–6 (pending peer verification). `tools/build_trace.py`: 0 control test blanks.
- Rejections: 1 partial rejection (`TST-SIM-26` claim in V2-C-12). 0 full rejections.

## 2. Finding-by-Finding Dispositions

| Finding | Disposition | Location Modified | Description |
|---------|-------------|-------------------|-------------|
| V2-C-01 (Blocking) | Applied | `test-plan.md` Sections 4.1–4.2 (K-01, K-05, K-13, K-14, K-15, K-22, assignment rules), `test-items.md` Section 0, `TST-CHK-10` | Assigned six items to slots (CNF-05 → K-13, CNF-07 & IOP-03 → K-15, SEC-08 → K-14 & K-22, SEC-09 → K-14, SEC-10 → K-01 & K-05). Added check `TST-CHK-10` to cross-check the matrix against enabled items. Manual audit confirmed 0 enabled items without a slot. |
| V2-C-02 | Handed Off | - | Traceability script (Ruling J10). No Test Plan share. |
| V2-C-03 | Handed Off | - | Same. |
| V2-C-04 | Applied, Handed Off | `test-plan.md` Section 2.2 | Recorded four header metrics (enabled, check, deferred, blank). Linking `TST-HLD-02`–`07` to per-decision-point WBS items handed off to the Execution Plan. |
| V2-C-05 | Applied | `TST-INT-11` (b)(c), `TST-SIM-13`, `test-plan.md` Section 3.4 S-4 | Hold callback with a latch, verify stop initiation via instrumentation, wait the 200ms (required) observation window, and release. Server and client. Switched toggle cross-check target to `TST-INT-11` (b) and removed that claim from `TST-SIM-13`'s fault column. |
| V2-C-06 | Applied | `TST-INT-40`, `TST-SIM-17`, Section 3.4 S-6 | 1,000 iterations each of `int` and `runtime_error` in offload/resolution tasks on the real pool, invariant pool worker count. Compile failure for cancellation-view registration unit. |
| V2-C-07 | Applied | `TST-INT-41`, Section 3.4 S-2 | Fill kernel send buffer, then overwrite/free while write is pending across three platforms; `W` uses debug heap. |
| V2-C-08 | Applied | `test-items.md` Section 0 (`W` verdict tools), `TST-CON-08` (b), `TST-FLT-08`, `test-plan.md` Sections 4.1 & 4.3 | Rule for reading `W · A` via debug heap detection and allocation counter delta. Added `closesocket` with pending `WSARecv`/`WSASend` followed by owning object destruction. |
| V2-C-09 | Applied (Error codes pending design) | `TST-UNIT-11`, `TST-UNIT-04`, `TST-HLD-02`, Section 12 R-27 | Chunk-size `FFFFFFFFFFFFFFFF`, `10000000000000000`, many leading zeros, limit+1, and CL 2^63, 2^64-1, max − header length. Sent R-27 for missing rows in ADR-026 Clause 5 table. |
| V2-C-10 | Applied | `TST-UNIT-04` | Case, whitespace, and list variants plus case accepting `Content-Length: 10, 10` (fail if rejected). |
| V2-C-11 | Applied (Build method needs verification) | `TST-SEC-08` (4), Sections 4.1–4.2 K-22 (`O-kl`), Section 10 `PV-27`, Section 13.18 | On `enable-sslkeylog` libssl slot: build detection, runtime guard (`keylog_environment`, counter), and guard-off control (file created). If the control does not create a file, treat the run as failed. |
| V2-C-12 | Partially Applied, Partially Rejected | `TST-INT-41`–`43`, `TST-INT-40`, Section 5 pair table, Section 13.2 | Paired previously unpaired SIM-12, 17, 26, 31 (plus SIM-15, 19) with `INT` counterparts and documented nine pair tables in Section 5. Rejected: `TST-SIM-26`'s "race between deadline timer and late completion on different threads" cannot occur by design—ADR-002 processes a connection's completions, timers, and callbacks on its single loop thread. Therefore `TST-INT-42` checks whether the real backend preserves that serialization rather than multi-thread races. Did not adopt the recommendation to add slots per SIM item; recorded as a limitation in Section 13.2. |
| V2-C-13 | Applied | `TST-PERF-01`, Section 2.4 `REQ-IO-01` | Process thread count during 10,000 connections ≤ `TST-INT-15` formula. |
| V2-C-14 | Applied | `TST-INT-03`, `TST-INT-04` | Moved `REQ-TLS-07` to INT-04 and added concurrent receive requests. |
| V2-C-15 | Applied | `TST-SIM-03` | Added `REQ-TLS-44` to targets; TLS idle deadline expiry is not a "clean close". Stop case on requirement verification row belongs to Requirements (already fixed). |
| V2-C-16 | Applied | `TST-CON-08`, `TST-INT-12`, `TST-SIM-08`, `TST-INT-44`, `TST-BLD-08`, `TST-INT-09`, `TST-SIM-20`, Section 2.2 cross-check table | Fixed seven items and added a verification-row cross-check table in Section 2.2. Did not cross-check every item (Section 13.10). |
| V2-C-17 | Applied | `TST-INT-15`, `TST-SIM-35`, `TST-LIFE-09`, `TST-SIM-24`, `TST-BLD-09`, `TST-SIM-15`, Section 11.4 | Constant formula, 10,000 iterations (provisional), metric comparison rules, expected results for three cases, and result table. Moved SIM-15's blocking row to `TST-INT-11` (c). |
| V2-C-18 | Applied | `TST-CHK-06`, `TST-CHK-08`, Section 3.6, Section 2.4 `REQ-SEC-06` | Added demonstration modifications, making SC-75 and SC-77 demonstrations. Counted `REQ-SEC-06` as "partially covered" (due to four `A` pending-design items). |
| V2-C-19 | Partially Applied | `TST-INT-25` (SC-38), `TST-INT-24` (SC-42), `TST-SEC-06` (SC-59), `TST-SEC-04` (SC-65), `TST-BLD-11` (SC-68), `TST-SEC-10` (SC-60), Section 3.6 partial list | Added cases for missing verdicts on six controls. SC-65 is pending design (R-29); peer setups for SC-38 and 42 need verification. Did not reclassify all controls at per-verdict granularity (Section 13.12). |
| V2-C-20 | Applied (Four `A` pending design) | Section 3.4 S-1–S-14, Section 3.6 disable-mechanism column, Section 12 R-26 | Disable mechanism per control (`V`, `S`, `N`, `A`). Added nine toggles for structural controls. Returned mutation definitions for enforcement-row controls (SC-36, 38, 40, 43) to ADR-023. |
| V2-C-21 | Applied | `TST-BLD-13`, Section 3.6 | Added compile hardening flag check and placed SC-71 on the partial list (stdlib hardening and MSVC remain). |
| V2-C-22 | Applied | Section 11.1, Section 11.2 slot column | All assigned PR slots green + 7 consecutive runs on assigned nightly/weekly slots (excluding K-09, K-19). Toggle cross-check and pending-design failures also block pass. |
| V2-C-23 | Applied | Section 7.2, Section 11.3 Clauses 3–4 | Intermediate classifications count as failures with a fixed exception list. Forbid retry keywords on Mandatory, `T`, and toggle-targeted items. Clarified relationship between Clauses 4 and 6. |
| V2-C-24 | Partially Applied | `TST-INT-01`, `09`, `11`, `30`, `37`, `TST-SIM-34`, Section 11.4 | Annotated the flagged slots and added new provisional values to Section 11.4. Did not perform an exhaustive machine search of all slots. |
| V2-C-25 | Applied, Handed Off | Section 5 (death-test harness and execution mode), Section 13.16, Section 12 R-30 | Child-process mode (re-exec default). Checking `abort` dialog settings and TSan child execution handed off to Execution Plan. |
| V2-C-26 | Applied | `TST-LIFE-12`, Section 5, Section 10 `PV-14`, Section 13.17 | Formation hook, judge only runs with formation confirmed by instrumentation, record unformed count, simulation column, and narrowed retraction condition. |
| Ruling J3 (V2-B-03, V2-D-07) | Applied | `TST-FLT-13`, `TST-BLD-15`, `TST-BLD-18`, Section 5, Section 12 R-25 | Swap in a test-build-only translation unit at link time. `TST-BLD-18` checks absence of those symbols in production/installed artifacts (assigned new number BLD-18 since the `TST-BLD-16` series has fewer assertions; BLD-16 is the TLS-disabled build item). |
| Ruling J4 (V2-B-01) | Applied (Table pending design) | `TST-UNIT-22`, `TST-FLT-13`, Section 12 R-28 | Sync `internal_error`, async `network.websocket` `crypto_random_failed` (`internal_error`), 0 values in `network.tls`. Will follow ADR-048's table once revised. |
| V2-B-10 | Applied | Section 11.2 compatibility layer | `PV-40`–`PV-51`. |
| V2-B-12 | Applied | Section 9.2 | "through C-33". |
| V2-B-13 | Applied | Section 3.6 | Rewritten based on Security Plan Revision 2. The "type" column in Section 2.0a must be regenerated by Security Plan (handed off). |
| V2-B-16 | Applied | Section 9.2 C-08 | Added `TST-LIFE-11`, `12`. WBS-4.2 handed off. |
| V2-B-19 | Pending Design | `TST-UNIT-22` | `error_kind` rows for sync-only values to be decided by ADR-048 Clause 1 (R-28). |
| V2-B-20 | Handed Off | - | Scope of `wait_in_callback_context` belongs to the ADR-048 table. `TST-UNIT-22` will follow when the table changes. |
| V2-D-03 | Pending Design | `TST-SEC-08` (2) | Whether to use an allowlist (Debug only) or config-name list is decided by ADR-027 and SC-61. |
| V2-D-04 | Applied (Meaning of 0 pending design) | `TST-SEC-04`, `TST-SIM-03`, Section 12 R-29 | Construction error for 0/negative on public deadlines/limits (`REQ-SEC-12`), warning + counter on named disable sentinel. Mismatches with ADR-023 Clause 2 and SC-65 sent via R-29. |
| V2-D-05 | Applied (Prefix value pending design) | `TST-SEC-04`, `TST-SIM-09` | Asserted remote-address default < server-wide default. IPv6 prefix-grouping case will be added once `WBS-0.18` sets the value. |
| V2-D-06 | Applied | `TST-SEC-04` | Construction error when `N = unlimited` and `H` is omitted. |
| V2-D-09 | Partially Applied, Handed Off | Controls column of `TST-INT-09`, `TST-CON-09`, `TST-SIM-14`, `TST-INT-13`, `TST-SIM-16` | Tagged with SC-86–88 created by Security Plan. Remaining threat registrations belong to Security Plan. |
| V2-D-14 (Hand-off from TLS Design owner) | Applied | `TST-INT-22` | Handshake failure for client without certificate under `client_auth = required`. |
| V2-D-18 | Handed Off | - | Criteria for turning `TST-FLT-12` into an automated gate in G-8 belong to Security Plan & WBS. Kept as pre-release execution (K-17) in this document. |
| V2-E-17 | Applied, Handed Off | Section 8 X-7 | In-callback `stop` reproduction experiment. Moving to WBS-0.86 handed off to Execution Plan. |
| V2-E-23 | Handed Off | End of Section 4.2 assignment rules | K numbers (CI slots) collide with K-01–K-11 in `api-compatibility.md` Section 13. Per the rule not to rename identifiers, disambiguated here by writing "slot K-nn". Namespace cleanup belongs to Conventions. |
| V2-E-25 | Applied, Handed Off | `TST-PERF-06`, Section 11.2 | Documented as an item ending with "record exists". Roadmap P-5 wording handed off. |
| TLS Design owner hand-off (ticket key failure) | Applied | `TST-FLT-13` | On ticket key generation failure, full handshake without issuing a ticket and counter 1. |
| TLS Design owner hand-off (fragment/Close two layers) | Applied | `TST-UNIT-25`, `TST-UNIT-20` | Two layers: core and adapter over simulation. |
| New Mandatory `REQ-PRT-55`, `56`, `57`, `REQ-SEC-12`, `REQ-TST-09` | Applied | `TST-UNIT-25`, `TST-UNIT-20`, `TST-UNIT-09`, `TST-SEC-04`, `TST-BLD-18` | All five covered by enabled tests. Error codes for `REQ-PRT-57` pending design (R-27). |

No Test Plan share: V2-A-04, V2-A-12, V2-B-04, V2-B-05, V2-B-25 (confirmed by search that `REQ-API-9`, `kcenon.network`, and `invalid_policy` do not appear in the Test Plan), V2-D-19, V2-E-09, V2-E-10, V2-E-24, V2-E-26.

## 2a. Addendum (Nine Design Revision Notices)

| Notice | Disposition | Location Modified | Description |
|--------|-------------|-------------------|-------------|
| ADR-048 Revisions 4–5 (J4, J5) | Applied, Pending Design Resolved | `TST-UNIT-22`, `TST-FLT-13`, `TST-UNIT-02`, Section 12 R-28 | One `error_kind` per category value, three new conditions, sync-only names excluded from categories, and ticket key "async, no notification" row. |
| `REQ-TST-09` Mandatory | Applied | `TST-BLD-18` | Two demonstrations (PUBLIC macro, linking test translation unit into production). |
| Four new Mandatory reqs + verification row updates | Applied | `TST-UNIT-09`, `11`, `20`, `25`; `TST-SEC-04`; `TST-SEC-08`; `TST-SIM-03`; Section 3.6 | Expanded pass criteria of existing items; no new items added. |
| `REQ-SEC-12` scope (ADR-006 7-1) | Applied, Pending Design Resolved | `TST-SEC-04`, `TST-SIM-03`, Section 12 R-29 | 4 config paths × ADR-006 Clause 7-1 table. Values without a disable option also lack a named disable sentinel. |
| Reconnection (ADR-042/043, C-04) | Applied, J8 Pending Resolved | `TST-INT-29` (2), Section 9.2 C-04 | After stop, after close notification, and consumer pattern (close notification callback → other thread → `start` without `stop`). Silent no-op success is failure. First notification ordering. |
| TLS Design Revision 4 Addendum | Applied, R-27 Resolved | `TST-UNIT-20`/`25` (Close 1002, two layers), `TST-UNIT-09`, `TST-UNIT-11`, `TST-SEC-04`, `TST-FLT-13`, `TST-INT-32` | Windows system store documented as a `REQ-TLS-21` exception. |
| Security Plan R-19 (1)–(13) | Applied | Section 3.4 S-15–S-19, Section 3.6, `TST-UNIT-26` (SC-89), `TST-BLD-13` (stdlib hardening), `TST-FLT-12` (G-8 criteria), `TST-SEC-04` (SC-65) | Switched to disable mechanisms accepted by `REQ-SEC-06`'s verification row (eliminated the negative-test classification). Section 2.0a can now be regenerated. |
| C-34, C-19 | Applied | Section 9.2, `TST-SEC-04`, `TST-SIM-36`, `TST-INT-39`, `TST-INT-31` | Migration Plan's listing of `TST-SEC-04` is accurate; behavior (0 Pings + warning for `ping_interval` 0, infinite wait for `acquire_timeout` 0) is also verified by `TST-SIM-36` and `TST-INT-39`. |
| Log injection (`TH-59`, SC-59), C-35 | Applied | `TST-SEC-11`, `TST-SEC-06`, `TST-SIM-39`, Section 9.2 C-35, Section 11.4 | Newline, control chars, C1, U+2028/2029, invalid UTF-8, and overlong values for each string kind. Line count 1, round-trip, boundary truncation. 256-byte confirmation input. |

## 2b. Finalization Items

| Notice | Disposition | Location Modified | Description |
|--------|-------------|-------------------|-------------|
| `REQ-PRT-54` answer (ADR-026 Clause 5) | Applied | `TST-UNIT-09` (unchanged), `TST-CNF-06` | Outbound error `invalid_argument`, 0 bytes on wire, connection kept open. Added sending `REQ-PRT-57` followed by a valid request and its response to CNF-06. |
| R-26 resolved (ADR-023 Clause 3-1 Revision 5) | Applied | Section 3.6, Section 2.4 `REQ-SEC-06`, Section 13.15, Section 12 R-26, `TST-INT-26` | Switched four enforcement rows to `V`. Added construction-error case for enabling tickets without rotation config to INT-26 (requested by Clause 3-1 table). |
| R-27 finalized (ADR-026 Clause 5 Revision 5) | Applied | `TST-UNIT-11` | Chunk line limit exceeded → `limit_exceeded`; non-hex / no digits → `malformed`. No remaining blank rows to hand off to TLS Design. |
| V2-D-03 (ADR-027 Revision 4) | Applied, Pending Design Resolved | `TST-SEC-08` (2) | Debug allowlist, multi-config `$<CONFIG:Debug>`; (1) handled by G-6. |
| V2-D-05 | Applied | `TST-SEC-04`, `TST-SIM-09` | Verdict only on Row 2 default < Row 1 assertion. IPv6 prefix case to be added once `WBS-0.18` sets the value. |
| `REQ-OBS-10` (Recommended, new) | Applied | `TST-INT-45`, Section 11.2 runtime core | Exactly matches requirement verification row: primary verdict is in-flight count 3 and max elapsed 6 s even after caller finishes. |
| Origin expectations (ADR-026 Clause 6 Revision 6) | Applied, Hand-off Closed | `TST-UNIT-26` | Judged the two previously record-only cases via the Clause 6.4 table. |
| C-36 (ADR-049 Clause 4 Revision 6) | Applied | `TST-SIM-14`, `TST-INT-13`, Section 9.2 C-36 | In-callback `stop()` returns success; external `try_wait_for_stop()` completes only after stop finishes. |
| Execution Plan (1) `ASM-13` live experiment | Applied | Section 8 X-7 | Live execution on `784f226`, not substituted by corpus or reading. |
| Execution Plan (2) `PV-51`, `PV-52` | Applied | Section 11.2 compatibility layer | Included both: `PV-51` was already present, and added `PV-52` as it sets C-34's expected values. |

## 2c. Narrow Re-verification (`v2-recheck-abc.md`)

| Finding | Disposition | Location Modified | Description |
|---------|-------------|-------------------|-------------|
| V2-A-01 remaining (INT-29) | Applied | `TST-INT-29` (d) | Directly inside the close notification callback, call `start` without `stop`. Non-blocking return and first notification ordering. |
| New Error 8 (IOP-03 `M`) | Applied (Limitation) | `TST-IOP-03`, Section 4.2 K-15, Section 13.7 | No `M` slot exists, so reduced environment to `L` and recorded as a limitation. |
| New Error 7 (outdated Section 3.6 metrics) | Applied | Section 3.6 | Updated after Section 2.0a regeneration to match. |
| V2-C-19 remaining (SC-68) | Applied | `TST-BLD-11` | Corpus preservation record, coverage regression issue, two demonstrations. |
| Chunk line limit (ADR-026 Clause 5, TLS Design 8.2 L1) | Applied | `TST-UNIT-11` | Verdict where the test configures L. Decidable without a default value. |
| V2-C-19 remaining (SEC-10) | Applied | `TST-SEC-10` | Verification task is `WBS-0.82`. Documented `cleanse_plaintext` verdict per ADR-027 Clause 2. |

## 3. Pending Design

| Return Item | Target | Waiting On | Affected Items |
|-------------|--------|------------|----------------|
| ~~R-26~~ | Resolved (ADR-023 Clause 3-1 Revision 5) | | |
| ~~R-27~~ | Resolved (TLS Design 8.2 L1, ADR-026 Revision 4) | | |
| ~~R-28~~ | Resolved (ADR-048 Revisions 4–5) | | |
| ~~R-29~~ | Resolved (ADR-006 7-1, ADR-023 Revision 4, SC-65 Revision 2) | | |
| ~~-~~ | Resolved (ADR-027 Revision 4, V2-D-03) | | |
| - | `WBS-0.18` (V2-D-05) | IPv6 prefix default value | `TST-SIM-09` |
| ~~-~~ | J8 Resolved (ADR-042 Revision 1, ADR-043 Revision 4) | | Applied in `TST-INT-29` (2) |

## 4. Hand-offs

| Recipient | Content | Finding |
|-----------|---------|---------|
| Core Architecture & TLS Design | ~~`TST-UNIT-26` expected values~~ (closed by ADR-026 Clause 6). Confirmation of ADR-012 Clause 6's 256-byte limit returned via `TST-SEC-11` results. | V2-C-20, R-19 (3), TH-59 |
| Security Plan | Regenerate Section 2.0a from Section 3.6 and `test-items.md` (closing R-19). SC-89 → `TST-UNIT-26`, SC-59 → add `TST-SEC-11` & `TST-SIM-39`, SC-43 → `TST-FLT-13`, SC-65 & 74 → `TST-SIM-36`. | V2-B-13, V2-C-18–20 |
| Execution Plan (WBS) | Link `TST-HLD-02`–`07` to per-decision-point WBS items. `TST-LIFE-11`, `12` in WBS-4.2. `TST-PERF-06` "record exists" in Roadmap P-5. Decide `TST-BLD-01` test-target scope. Move X-7 to WBS-0.86. Five verification tasks from R-30 (Autobahn classification, death-test Windows & TSan, `O-kl` build, OCSP & renegotiation peer, writable data-segment inspection tool). Tasks for new items (`TST-INT-40`–`44`, `TST-UNIT-25`, `TST-BLD-18`, `TST-CHK-10`, K-22). | V2-C-04, V2-B-16, V2-E-25, V2-E-17, V2-C-25 |
| Main Session (README namespace table) | K namespace (CI slots vs. `api-compatibility.md` return items). Closed: handled by team-lead in README. | V2-E-23 |
| Migration Plan | C-34 test column. Closed: aligned in Migration Plan Revision 9. | C-34 |
| Traceability Script | None (verified J10 update: "0 enabled tests not running"). | V2-C-02, V2-C-03 |
