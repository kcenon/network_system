---
doc_id: "NET-GUID-073"
doc_title: "Disposition Log: req-sec (`plan/requirements/tls-protocol-security.md`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Disposition Log: req-sec (`plan/requirements/tls-protocol-security.md`)

Written: 2026-12-06. Scope: 28 findings across the five second-pass cross-verification reports referencing `tls-protocol-security.md` or its identifiers (`REQ-TLS`, `REQ-PRT`, `REQ-SEC`, `GAP-TLS/PRT/SEC`, `ASM-40`–`59`, `80`–`85`). Disposition rules and rulings are in `rulings.md`. Changes on the requirement document side are recorded in the revision history of `tls-protocol-security.md` under "Revision 10".

Summary: 28 findings (1 Blocking, 18 Major, 9 Minor). Applied 14, Partially applied 3 (including 1 partially rejected: `V2-D-14`), Handed off 11. Zero findings were rejected in full. Added 4 new requirements (`REQ-PRT-55`, `-56`, `-57`, `REQ-SEC-12`) and 1 new assumption (`ASM-85`).

| Finding | Disposition | Location Modified | One-Line Summary |
|---------|-------------|-------------------|------------------|
| V2-A-02 (Major) | Applied | Section 2.2 REQ-TLS-21 (Applicability, Verification, Related), Section 5.6 item 10 | R7-C63 states that `winstore` cannot be enumerated. Scoped the requirement to enumerable stores, leaving the Windows system store as an exception without a substitute check in design. Elevated unchecked constraints (EKU, etc.) to Open Question 10. Handed off: ADR-022 satisfaction verdict and the "results that would change a decision" entry for `PV-26` are to be fixed in the TLS architecture. |
| V2-A-10 (Minor) | Partially applied | Section 2.20 REQ-SEC-11 Basis | Stated explicitly that the mitigation itself (secret seed) is a judgment and added the rationale. The basis for `REQ-SEC-10` already separates the two buffers via R7-C118. Handed off: lines 10 and 12 of ADR-027 are to be fixed in the TLS architecture. |
| V2-B-11 (Minor) | Handed off | - | `PV-31` row in Section 12 of the TLS architecture. The confirmation task for `ASM-59` in this document was already aligned to an OS-call check in Revision 7. |
| V2-B-21 (Minor) | Applied | Section 2.18 REQ-SEC-04 Related | Added `SC-79`–`SC-84` to "`SC-01`–`SC-34`" and documented the row mapping (rows 1–28 -> `SC-01`–`28`, rows 29–34 -> `SC-79`–`84`). Values were cross-checked against the table in `security-plan.md` Section 2. |
| V2-B-22 (Minor) | Handed off | - | Align the parenthetical in `security-plan.md` `SC-34` with the row 35 definition in `REQ-SEC-04` (sum of BIO input + retention buffer + plaintext read buffer). The row 35 definition in this document is unchanged. |
| V2-C-01 (Blocking) | Handed off | - | Test plan Section 4.2 matrix. The verification lines for `REQ-PRT-01`, `REQ-TLS-32`, and `-33` in this document remain as-is (criteria for `TLS-32` and `-33` were strengthened under `V2-D-03` and `V2-C-11` below). |
| V2-C-03 (Major) | Handed off | - | Traceability script and architecture traceability matrix (Ruling J10). The applicability-timing table in Section 2.10 of this document already classifies `REQ-PRT-04` and `-09` as "after J-1". |
| V2-C-09 (Major) | Applied | Section 2.9 REQ-PRT-02 Verification | Chunk-size integer overflow (R8-C14) is already covered by `REQ-PRT-02`. Specified in the Verification line the exact length fields and chunk-size values (`FFFFFFFFFFFFFFFF`, `10000000000000000`, values with many leading zeros, limit+1) that hand-written tests must cover, and noted fuzzing as supplementary. Handed off: test plan `UNIT-11`, etc. |
| V2-C-10 (Major) | Applied | Section 2.10 REQ-PRT-03 Verification | Specified mutation examples (`Chunked`, trailing whitespace, `gzip, chunked`, `10, 20`) and the accepted case `10, 10`, stating that an implementation rejecting the accepted case fails. Handed off: `TST-UNIT-04`. |
| V2-C-11 (Major) | Applied | Section 2.5 REQ-TLS-33 Verification | Must pass even against an `enable-sslkeylog` `libssl`, and the control configuration with the defense disabled must produce the keylog file. Do not judge using only a `libssl` built without that option. Handed off: test matrix cells. |
| V2-C-14 (Minor) | Handed off | - | Adding `REQ-TLS-07` to the targets of `INT-04`. The requirement verification line is already accurate as written. |
| V2-C-15 (Minor) | Applied | Section 2.1 REQ-TLS-44 Verification | Updated the `stop` case to "0 'clean shutdown' notifications" (ADR-003 items 4–7). Handed off: adding `REQ-TLS-44` to `SIM-03` targets. |
| V2-C-16 (Minor) | Handed off | - | Adding the `REQ-TLS-03` (1) KeyUpdate case to test item `SIM-20`. |
| V2-C-18 (Major) | Handed off | Section 2.19 REQ-SEC-06 Verification (together with V2-C-20) | Do not allow exceptions to `REQ-SEC-06`. As the verifier demonstrated, `SC-75` and `SC-77` can also demonstrate "fails when disabled" via artifact-modification demonstrations. Added "artifact-modification demonstration" as one of the disablement methods on the Verification line. Handed off: adding demonstrations to test plan `TST-CHK-06` and `08`. |
| V2-C-20 (Major) | Partially applied | Section 2.19 REQ-SEC-06 Verification | Added a "how to disable" method (verdict mutation, bad-implementation switch, or artifact-modification demonstration) to each row of the control list, counting any missing row as unsatisfied. Handed off: adding switches in test plan Section 3.4 and the column in Section 3.6 table. |
| V2-C-23 (Minor) | Handed off | - | Retry keyword restrictions and acceptance criteria for intermediate Autobahn classifications are defined by the test plan. No change on the requirements side. |
| V2-D-03 (Major) | Applied | Section 2.5 REQ-TLS-32 Verification | Changed the verification target from build-type names to all installation and packaging artifacts. Handed off: allowlist (`Debug` only) in ADR-027 and `SC-61`. |
| V2-D-04 (Major) | Applied (new requirement) | Section 2.18 REQ-SEC-12 | Limits and deadlines must not be disabled via `0` or negative values; disabled and unlimited must be expressed only via named values. Basis: R2-C47, R2-C88 (existing defects of the same class), R8-C131. Handed off: aligning ADR-023 ("`0` deadline means disabled") to this requirement, converting `0` in legacy compatibility fields (`api-migration.md`), and `AR-06`. |
| V2-D-05 (Major) | Applied | Section 2.18 REQ-SEC-04 row 2, Section 3 ASM-85 | Added IPv6 prefix-level aggregation and "default must be smaller than row 1" (judgment) to row 2. Did not fabricate a number (`WBS-0.18`). IPv6 allocation unit is absent from the research, so elevated to `ASM-85`. Handed off: ADR-023 default wording and `TH-01` residual. |
| V2-D-06 (Major) | Applied | Section 2.18 REQ-SEC-04 row 36 | Even if row 1 is `unlimited`, `H` must remain finite, and omitting an explicit setting causes a construction error. Handed off: ADR-023 validation rule and warning text, plus one test. |
| V2-D-08 (Major) | Handed off | - | Mapping table in Threat Model Section 4. On the requirements side, this document already maps R2-C78 to `REQ-TLS-18` and the R2-C83 `stoull` class to `REQ-PRT-03` (malformed `Content-Length`). |
| V2-D-09 (Major) | Handed off | Section 5.1 | Threat model. Log injection has no supporting factual claim in the research and was not elevated to a requirement (rationale recorded in Section 5.1). `SIGPIPE`, `CLOEXEC`, `fork`, and reentrancy belong to the runtime and API requirements. |
| V2-D-11 (Major) | Applied (2 new requirements) | Section 2.12 REQ-PRT-55, REQ-PRT-56 | Elevated R8-C207 (fragment ordering and prohibition on interleaving) to `REQ-PRT-55`, and R8-C208/C210 (Close body status code and forbidden codes) to `REQ-PRT-56`. Receiver-side behavior (fail the connection) is the same judgment as `REQ-PRT-24`. Kept `REQ-PRT-24` separate without broadening it because it covers header rules (one requirement per sentence). |
| V2-D-12 (Major) | Applied (new requirement) | Section 2.10a REQ-PRT-57 | The client must not send a request line containing CR, LF, NUL, or SP in the method or request target. Basis: R8-C243 (not cross-verified; verification needed, `ASM-58`). Kept separate rather than broadening `REQ-PRT-08`, which covers fields only. `Sec-WebSocket-Protocol` values are header fields and are already covered by `REQ-PRT-08`. Handed off: ADR-026 items 2–3 error rules and tests. |
| V2-D-13 (Major) | Applied | Section 2.17 REQ-SEC-02, -03 Related | Updated "user decision D10" to "recommended option for D10, awaiting user confirmation" (Ruling J1). This document contains no mentions of D9 or D11. |
| V2-D-14 (Major) | Partially applied, partially rejected | Section 2.2 REQ-TLS-18 Basis, Verification, Related | Rejected part: while "`REQ-TLS-15` covers only client-side verification" is true, server-side client authentication is already required by `REQ-TLS-18` ("A server configured to require client authentication must reject a client that does not present a certificate"). No new requirement was created. Applied part: added R2-C78 to the Basis of `REQ-TLS-18`, and specified that tests run against every implemented server transport (DTLS after J-4). Handed off: Threat Model Section 4 R2-C78 row and `SC-41` test row. |
| V2-D-16 (Minor) | Applied | Section 2.12 REQ-PRT-30 Related, Section 5.1 | Recorded that the default is no list and handed off operational guidance to Security Plan Section 3.4. |
| V2-E-06 (Major) | Handed off | - | WBS dependency ordering (`WBS-0.19` as a predecessor to `5.16`, etc.). The Related line of `REQ-SEC-04` in this document already points to the provisional-values task. |

## Items Handed Off to Other Documents (New Identifiers)

| Identifier | One-Line Meaning | Target Document(s) |
|------------|------------------|--------------------|
| REQ-PRT-55 | Fail the connection on WebSocket fragment ordering violations (continuation without start, new data frame mid-fragmentation) | TLS & Protocol Architecture (`ws_message_assembler`), Tests (Autobahn fragment cases and unit tests), WBS |
| REQ-PRT-56 | Fail the connection on receiving a 1-byte Close body or status codes 1005, 1006, 1015 | Architecture (`ws_close_machine`), Tests, WBS |
| REQ-PRT-57 | Client must not send request lines with CR, LF, NUL, or SP in method or request target (verification needed) | Architecture (ADR-026 items 2–3, `http1_serializer`, `ws_handshake`), Tests, WBS |
| REQ-SEC-12 | Limits and deadlines cannot be disabled via `0` or negative values; disabled/unlimited only via named values | Architecture (revise ADR-023 item 2 "`0` deadline is off"), API (`0` in legacy compatibility fields), Security Plan (`SC-65`, `AR-06`, `TH-41`), Tests, WBS |
| ASM-85 | Per-address IPv6 limits can be bypassed by rotating addresses within a prefix (absent from research) | Follow-up research task, `WBS-0.18` (default prefix length) |

## Traceability Script

Running `python3 -I tools/build_trace.py` in the repository reports: "206 mandatory requirements: 0 empty decision cells, 0 empty test cells, 0 empty task cells." This is because the index (`index.md`) does not yet know about the new requirements. Since the index file is not owned by this role, `build_req_index.py` was not run in the repository. Running the script in a working copy after regenerating the index reports: "211 mandatory requirements: 4 empty decision cells, 5 empty test cells, 5 empty task cells, 1 empty assumption-confirmation task cell." The empty cells belong to `REQ-PRT-55`, `-56`, `-57`, `REQ-SEC-12` (decision, test, task) and `ASM-85` (confirmation task), plus one (`REQ-TST-09`) owned by another document. These empty cells will be filled by the target documents listed in the table above.
