---
doc_id: "NET-ARCH-038"
doc_title: "Second-Pass Cross-Verification Disposition Log: API Compatibility Design (`arch-api`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# Second-Pass Cross-Verification Disposition Log: API Compatibility Design (`arch-api`)

Authored: 2026-12-06. Target documents: `plan/architecture/api-compatibility.md` (Rev 8), `ADR-040`–`ADR-050`. Criteria: disposition rules and rulings `J1`, `J3`, `J4`, `J5`, `J8`, `J12` in `rulings.md`.

## Summary

- Findings from the five reports touching this owner's documents: 27 (12 Major, 15 Minor). Items touching rulings only (J3) were counted as `V2-B-03` and `V2-D-07`.
- Dispositions: 12 Incorporated, 10 Partially Incorporated, 5 Handed Off Only, 0 Rejected. 1 Partial Rejection: did not use the `error_kind` value suggested by `V2-B-01` (`security_failure`); Ruling J4 fixed it as `internal_error`.
- Modified documents and revisions: `api-compatibility.md` Rev 8, `ADR-041` Rev 4, `ADR-042` Rev 1 (added Revision History section), `ADR-043` Rev 4, `ADR-044` Rev 3, `ADR-046` Rev 7, `ADR-047` Rev 5, `ADR-048` Rev 4, `ADR-049` Rev 5, `ADR-050` Rev 3. `ADR-040` and `ADR-045` were not modified.
- J8 assessment: the verifier is right. Directly read `messaging_system` reference `src/impl/adapters/websocket_transport.cpp`. Observer `on_disconnected` (around line 327) calls `schedule_reconnect()` if `auto_reconnect` is enabled and retries remain. That function (around lines 420–465) calls `client_->start(config_.host, config_.port)` after a delay on an executor task or `std::thread` without `stop`. `stop()` is called only inside the user's `disconnect()`.
- `build_trace.py` result (last run): 211 Mandatory requirements, 2 empty decision cells (21 strict). Both are `REQ-MIG-08` and `REQ-MIG-09`, owned by this role. By excluding "Out of scope" from the decision cell in §20, the fact that no design decision exists became visible as empty cells. Both requirements were marked "Procedural Requirement" by the Requirements document. Once the script reads that marker (J12), they drop out of empty cells. 84 controls with 0 empty cells, 0 pre-verification mismatches.

## Disposition Table

| Finding | Disposition | Modified locations | One-line summary |
|---|---|---|---|
| V2-A-01 | Incorporated | ADR-042 §2, Consequence 1, Pre-Verification; ADR-043 Context, §1 item 9; `api-compatibility.md` §3.1 table, §6, C-04, §18 `PV-43` | Defined client states "running / finished." Calling `start` on a finished client (after stop or after termination notification) opens a new connection regardless of `stop`. The first notification of the new connection fires only after the previous termination notification returns. No silent success on a finished client (J8). Requirements already added `ASM-24` (2). Handed off R4 claim registration for the primary source |
| V2-A-06 | Partially incorporated | `api-compatibility.md` §11.1 `C-31` | Tagged `R2-C75` with "suspected, static inference, unconfirmed at runtime." Handed off the three sites in ADR-024, ADR-025, and TLS Design |
| V2-A-08 | Incorporated | ADR-049 Context, Decision (two places) | Quoted verbatim as "blocks until shutdown is complete" |
| V2-A-11 | Incorporated | ADR-048 Context, ADR-044 Context | Marked `R3-C80` as out-of-sample / 2nd-pass cross-checked. Narrowed `R2-C18`'s subject to "TCP client's `send`" |
| V2-A-12 | Partially incorporated | ADR-041 Context, (c) | Added grep-basis caveat to `R1-C92`. Handed off ADR-002 and ADR-009 |
| V2-B-01 | Incorporated (1 partial rejection) | ADR-048 §1, §1-1 (new), Consequence 2; `api-compatibility.md` §§16.1, 16.2 | Sync path uses `Result` `internal_error` (`details` `crypto_random_failed`), async path (control-frame masking key) uses `network.websocket` `crypto_random_failed` with `error_kind` `internal_error`, and `network.tls` has no value (J4). Did not use `security_failure` suggested by verifier as an example. Handed off TLS Design §§4.6, 8.5, 19.5, ADR-024 §2-1, ADR-027 §3-1, `TST-UNIT-22`, `TST-FLT-13` |
| V2-B-02 | Handed off | None (ADR-048 §2 was already aligned since Rev 3) | Changing "random failure" in ADR-022 §7 and "cryptographic random failure" in `ASM-33` to "OpenSSL's own random initialization failure" belongs to TLS Design and Requirements |
| V2-B-03 | Partially incorporated (aligned) | ADR-046 §4 table | Added `crypto_random` fault-injection seam row per J3 (test builds only, 0 symbols in installed artifacts). Core Design ADR-011 owns the decision |
| V2-B-05 | Incorporated | ADR-048 §1-1 item 5, §2 table; `api-compatibility.md` §16.2 | Valid value unsupported by this transport maps to `operation_not_supported`; invalid value maps to `invalid_argument` (J5). Handed off TLS §4.6 `invalid_policy` row |
| V2-B-09 | Incorporated | `api-compatibility.md` §3.1 table `048` row | Fixed "four" to "five." This was the sole remaining occurrence. Handed off closing `WBS-0.14`, `RISK-18`, and `roadmap` §12 item 6 |
| V2-B-14 | Incorporated | `api-compatibility.md` §11.1 (`B-9`), §11.3 (new) | Kept `B-9` row as "merged into `B-22`." Moved `B-10` from §11.2 to new §11.3 "Rows Outside Classification (ID Preserved)." The verifier's claim that "Appendix B states `B-9` was handed to `B-22`" is not literal (Appendix B's `B-22` points to `B-9`), though the conclusion is the same |
| V2-B-15 | Handed off | None | §11's four classifications in `api-compatibility.md` are canonical (no change to this doc). Migration Plan aligns via the "observable only in logs" marker |
| V2-B-16 | Partially incorporated | ADR-041 Consequence 4 | Added `TST-LIFE-10`, `11`, `12` to test items. Handed off Migration Plan §6.2 `C-08`, Test Plan §9.2, and `WBS-4.2` |
| V2-B-17 | Handed off | None | ADR-041 §§3 and 5 already cover the broader scope (any non-user thread, caller-driven driving thread). Broadening `REQ-API-36` wording (Requirements) and D11 explanation (Main session) remains |
| V2-B-18 | Incorporated | ADR-048 Context | Aligned runtime value summary and noted `api-compatibility.md` §16.1 is canonical |
| V2-B-19 | Incorporated | ADR-048 §1, §1-1 item 2; `api-compatibility.md` §16.1 | Sync-only names are `details` strings, not category values; hence they have no mapping, and all category values have mappings. Withdrew `local_misuse` mappings for `invalid_policy` and `invalid_field`. Handed off TLS §19.5 table |
| V2-B-20 | Incorporated | ADR-048 §2 table; `api-compatibility.md` §16.2 | Added TCP pool `acquire` inside callback to `wait_in_callback_context` applicability |
| V2-B-24 | Incorporated | ADR-046 §2 | Fixed garbled text to "R4 usage table row 1" |
| V2-C-02 | Incorporated | `api-compatibility.md` §20 | `REQ-MIG-08`, `09`, `13`, `15`, `16` rows: design location "None", verdict "Procedural requirement; this design holds no decision" plus location in Migration Plan. Marked `12` and `17` as procedural requirements as well. Handed off script rules (J10, J12) |
| V2-D-02 | Partially incorporated | ADR-041 Option (g) (new), summary table, §4, Consequence 2 (5), Conditions for Reconsideration; `api-compatibility.md` §5, §13 `K-12` | Evaluated and rejected alternatives that defer destruction or reject release (no join owner, leaks). Documented security trade-off (termination vs. silent resource accumulation). §4 states "Design judgment; acceptance holds only upon D11 user confirmation" (J1). Requested a counter for releases routed to the reaper from Core Design (`K-12`). Handed off AR number, `TH-53` control column, and D11 decision question |
| V2-D-05 | Partially incorporated | ADR-047 §1, Consequence 5 | Stated that the adoption bundle inherits ADR-023's fields, defaults, and aggregation granularity verbatim, and added to public-documentation obligations that `SC-02` does not alter verdicts under current defaults. Defaults and IPv6 prefix granularity belong to ADR-023 |
| V2-D-06 | Partially incorporated | ADR-047 §1, Consequence 5 | Noted that the bundle has no `H` so this issue does not arise, while noting that if the bundle is `unlimited` there is no library-level cap at all. `H` when `N` is `unlimited` belongs to ADR-023 |
| V2-D-07 | Partially incorporated (aligned) | ADR-046 §4 table | Same as `V2-B-03` |
| V2-D-13 | Partially incorporated | `api-compatibility.md` §§14.1, 20, 11.3 `B-10`; ADR-050 §1 example, §3, requirements table | Marked D10 as "Recommendation (pending user confirmation)", and `AR-02`/`AR-04` as "acceptance holds only upon user confirmation" (J1). Handed off Threat Model owner column and U list |
| V2-D-19 | Handed off | None | `TH-54` control column belongs to Security Plan. Facts from ADR-047 Rev 5 (no `H` in bundle, `SC-02` ineffective in default config) can serve as supporting evidence |
| V2-E-16 | Partially incorporated | `api-compatibility.md` §4.0 (new) | Consolidated the "Elements absent from the initial release and their consumers" table and this document's definition of "replacement" in one place. Consumer column copies only evidence present in this document, writing "No record" where absent. D2/D5 briefing and `scope.md` belong to the Main session |
| V2-E-23 | Handed off | None | `K-01`–`K-12` in `api-compatibility.md` §13 are identifiers and are not renamed (Disposition Rule 4). Namespace prefixes belong to Conventions and README |

## Handoffs

| Recipient | What | Finding |
|-----------|------|---------|
| Research | Register `messaging_system` `websocket_transport.cpp` reconnect path (termination notification → `schedule_reconnect` → `start` without `stop`) as an R4 claim | V2-A-01 |
| Requirements | `ASM-24` (2) is verified true by this owner's source reading. Design starts a new connection on a finished client regardless of `784f226` result. Align Appendix B `C-04` new behavior with `api_compat` `C-04`. Change "cryptographic random failure" in `ASM-33` to "OpenSSL's own random initialization failure." Broaden `REQ-API-36` scope to "non-user threads (inner threads, caller-driven driving threads)" | V2-A-01, V2-B-02, V2-B-17 |
| TLS & Protocols Design | §4.6: delete `crypto_random_failed` row in `network.tls`, reclassify sync-only names from category values to `details` names, move "value unsupported by transport" of `invalid_policy` to `operation_not_supported`. §8.5: change `crypto_random_failed` "`error_kind` no mapping" to `internal_error`. §19.5 item 2: add `connect_failed`, `cancelled`, `internal_error` to `error_kind`; remove `invalid_policy` and `invalid_field` from `local_misuse` row; map `network.websocket` `crypto_random_failed` → `internal_error`. ADR-024 §2-1, ADR-027 §3-1 ("regardless of path" → "synchronous path"), ADR-022 §7 ("random failure"). ADR-023: default per-remote-address cap and IPv6 prefix granularity, `H` when `N` is `unlimited`. Suspected markers on `R2-C112`, `R2-C116`, `R2-C114` | V2-B-01, 02, 05, 19, V2-D-05, 06, V2-A-06 |
| Testing | `TST-UNIT-22`: add `error_kind` column to runtime category too (`api_compat` §16.1), three new conditions, sync-only names absent from category enum. `TST-FLT-13`: `error_kind` of async path value is `internal_error`. New tests from ADR-042 Consequence 1 (`start` without `stop` after termination notification, both inside notification and on another thread, ordering with first notification of new connection). Add `TST-LIFE-11`, `12` to `C-08` row and `WBS-4.2` | V2-B-01, 19, V2-A-01, V2-B-16 |
| Core Design | `K-12`: request instrumentation counter for old-style releases routed to the reaper list. `R1-C92` caveats in ADR-009 and ADR-002 | V2-D-02, V2-A-12 |
| Security Plan | AR number for `TH-53` residual (owner: user, pending D11 confirmation); set `AR-02`/`AR-04` owners to "pending user decision (D10)"; `TH-54` control column (`H` not applicable, residual AR); use ADR-041 (g) comparison as basis for `TH-53` residual | V2-D-02, 13, 19 |
| Main session | Include "a remote peer driving a consumer down that code path can terminate the process" in D11 decision question. Add caller-driven case to D11 explanation. Attach `api-compatibility.md` §4.0 table to D2/D5 decision briefing. Namespace prefixes in Conventions | V2-D-02, V2-B-17, V2-E-16, V2-E-23 |
| Migration Plan | Align §6.1 classification to four categories. Align §6.2 `C-04` new behavior, `B-9` merge, and `B-10` move to §11.3 (one fewer row in §11.2). Procedural location for `REQ-MIG-13` (could not locate) | V2-B-15, V2-A-01, V2-B-14, V2-C-02 |
| WBS & Risks | "Four vs. five" mismatch in `WBS-0.14` exit criteria, `RISK-18`, and `roadmap` §12 item 6 can be closed (fixed the sole remaining spot) | V2-B-09 |
| Traceability script | Read "Procedural Requirement" tag from requirements docs and count separately (J12). Currently `REQ-MIG-08`, `09` show up as empty decision cells | V2-C-02 |

## Supplemental Disposition: Legacy Field Zeroes (Team Lead Request, `REQ-SEC-12`)

| Item | Disposition | Modified locations | One-line summary |
|---|---|---|---|
| `REQ-SEC-12` legacy-field 0 conversion (handed off by ADR-023 §2 Rev 4, `V2-D-04` family) | Incorporated | ADR-050 Rev 4 (§4 new, requirements table, Consequence 4); `api-compatibility.md` Rev 9 (§10.5 new, §4.2 pool row, `C-30`, `C-34` new, §20) | Specified per-field handling for all five numeric fields of `R2-C20`. `ping_interval` (`R2-C47`) and `acquire_timeout` (`R2-C44`), where legacy 0 had evidence of meaning off/unlimited, translate to named off / infinite-wait values with a warning and counter. TCP `timeout` (legacy also rejected ≤ 0, `R2-C21`), HTTP `timeout`, and `pool_size` produce construction errors. Rejected translating to defaults. None of these fields are directly subject to D10 (only the principle aligns) |

Handoffs: TLS Design §19.3 `ping_interval` row ("0 = disabled") → "0 translates to named disabled with warning and counter", and TCP pool row → ADR-050 §4. Security Plan `SC-74` → add "count of legacy fields translated to disabled" counter. Test Plan → ADR-050 Consequence 4. Migration Plan §6.2 → `C-34`. Requirements `api-migration.md` should point legacy-field 0 conversion to ADR-050 §4.

## Supplemental Disposition: `C-19` Classification, Ticket Key Path (Team Lead Request)

| Item | Disposition | Modified locations | One-line summary |
|---|---|---|---|
| Migration Plan `R-17` (`C-19` classification) | Incorporated | `api-compatibility.md` Rev 10 (moved from §11.1 to §11.2, §11 preamble rules) | Re-read primary sources (ADR-050 §2, Appendix B `C-19`). Consumer code receives neither an error nor a callback—only a log and counter. By the four-category definitions, this is "Not Detectable (observable only in logs)." Same judgment as Migration Plan |
| Server session ticket key generation failure (TLS Design ADR-022 §5-1 Rev 4) | Incorporated | ADR-048 Rev 5 (§1-1 item 4 table and note) | "Async, no notification" row: connection proceeds, ticket omitted, log and counter emitted. Documented the conditions permitting no notification (disables optional feature only). Because hash seed draw timing is undecided, cannot yet state whether the table covers it (handed off to TLS Design ADR-027) |
| Legacy config 0 and ADR-023 §2 | Incorporated | ADR-050 §4 preamble | Values after moving into new members remain subject to ADR-023 §2 (0 and negative values are construction errors for all limits and deadlines). Clarified that "translating to disabled" enters as a named value |

## Supplemental Disposition: `PV-52`, Compatibility Layer Logging (Team Lead Request)

| Item | Disposition | Modified locations | One-line summary |
|---|---|---|---|
| Migration Plan `R-23` (verifying legacy 0 handling) | Incorporated | ADR-050 Rev 5 (Pre-Verification section); `api-compatibility.md` Rev 11 (§18, `C-34`) | `PV-52` (reading and running `784f226` `http_client` and `connection_pool` validation code, `ASM-35`). If legacy 0 meant disabled, switch that row in §4 to named disabled |
| Handoff from Core Design ADR-012 §6 (`TH-59`) | Incorporated | ADR-050 Rev 6 (§5); `api-compatibility.md` Rev 12 (§10.6) | Tabulated seven compatibility-layer log sites. Remote strings go through the text-field type and addresses through the address-field type. Never accept peer data as log fields. Observer reason string uses `message()` only (Judgment) |
| Consumer impact of observer `on_disconnected` reason string (Team Lead note) | Incorporated | `api-compatibility.md` Rev 13 (§11.2 `C-35` new, §18 `PV-40`, §10.6); ADR-050 Rev 7 (§5, Pre-Verification, Conditions for Reconsideration); ADR-043 Rev 5 (`PV-40` checklist) | Behavior change candidate `C-35` (verification needed; classification: Not Detectable). Attached verification to `PV-40` rather than adding a new PV: reading `784f226` close path and searching consumer close callbacks are the same effort. If legacy passed the Close reason and consumers use it outside logs, switch to passing a text-field-sanitized Close reason |

## Supplemental Disposition: Three Tensions in Strict Traceability

| Requirement | Disposition | Modified locations | One-line summary |
|---|---|---|---|
| `REQ-MIG-01` | Handed off (partial) | ADR-045 req table, Consequence 5; `api-compatibility.md` §20 | Name, target, and installed-header collisions are prevented by ADR-045. Alignment of `common_system`/`thread_system` versions in a coexisting binary (whether legacy builds against the new version) cannot be fixed by design. Owner is Migration Plan §3.2 and `RISK-62` (Release Lead), verified by `WBS-5.19`. Not marked "Satisfied" |
| `REQ-MIG-10` | Incorporated (Satisfied) | ADR-040 §3, Consequence 4, req table; `api-compatibility.md` §20 | §3 previously tied only S1 to the major version. Broadened to all §2.0 "Breakage" and public-name removals, and tied the initial release's major version to an inline namespace (provisional 2) (legacy port 0.1.1, `R4-C83`). Handoff: whether to add a "public name removal" row to §2.0 table belongs to Requirements |
| `REQ-BLD-06` | Incorporated (Satisfied) | ADR-046 §1, Consequence 1, req table | Attached option set as linker options on ELF shared targets in the repo CMake, and failing the release job if `readelf` check mismatches. Target being ELF is a Judgment read from the requirement's verification method |
| §3.1 "four" | Not applicable | `api-compatibility.md` §3.1 | No "four" appears in the §3.1 table. Row `048` was fixed to "five" in Rev 8. `roadmap.md:407` and `WBS-0.14` also record it as closed. Remaining occurrences of "four" in the doc are the four categories in §11, a quote of old wording in `R-07`, and K-item counts |

## Supplemental Disposition: Return Value of `stop()` on Inner Thread

| Item | Disposition | Modified locations | One-line summary |
|---|---|---|---|
| Handoff from ADR-003 §2 (inner `stop()` return value) | Incorporated | ADR-049 §4, §1 table, req table, Consequence 4, `PV-50`; `api-compatibility.md` §3.1, §11.2 `C-36`, §18 | Returns success. Meaning is "stop accepted," not "finished." Returning a context error would misrepresent an actual stop as a failure and classify a permitted call as `local_misuse`, dropping it. No `stop()` inside callbacks was found in investigated consumers (`R4-C63`, `R4-C106`, `messaging_system` source reading). Legacy is suspected of deadlock (`R1-C155`(b)), hence `C-36` (Not Detectable, verification `PV-50`) |
| Test check for `REQ-API-27` return value | Handed off | Test Plan | Please add checks for inner-callback `stop()` returning success and outer `try_wait_for_stop()` returning success after completion |

## Supplemental Disposition: Two Residual Stale Sentences in ADR-048 (Narrow Re-Verification)

| Item | Disposition | Modified locations | One-line summary |
|---|---|---|---|
| "Regardless of path" in `Result` table | Incorporated | ADR-048 §2 table | Narrowed to synchronous path; async (`network.websocket` `crypto_random_failed`) and ticket key (no notification) refer to §1-1 item 4 |
| Hash seed timing "undecided" | Incorporated | ADR-048 §1-1 item 4 (sync row and hash seed entry) | Drawn once inside `create_*` per ADR-027 §3-1 and TLS Design. Placed in the sync row so the table covers all three usage sites |

## Supplemental Disposition: `R4-C108` Citation for Reconnect Primary Source

| Item | Disposition | Modified locations | One-line summary |
|---|---|---|---|
| `V2-A-01` handoff (R4 claim registration for reconnect primary source) | Incorporated | ADR-042 §2 basis (Rev 2), ADR-043 Context (Rev 6), ADR-049 §4 consumer pattern (Rev 7) | Cited `R4-C108` registered by the Main session and deleted "is not yet a research claim." Kept the part about `stop()` being called only in `disconnect()` as Design's own reading since it sits outside `R4-C108`'s scope. `api-compatibility.md` has no matching sentence, so nothing to edit there |
