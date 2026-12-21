---
doc_id: "NET-GUID-070"
doc_title: "Disposition Record: plan-sec (`plan/security/threat-model.md`, `plan/security/security-plan.md`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Disposition Record: plan-sec (`plan/security/threat-model.md`, `plan/security/security-plan.md`)

Date: 2026-12-06. Scope: 35 findings across the five Round 2 cross-verification reports referencing the Threat Model, the Security Plan, or their identifiers (TH, UT, AR, SC, PR, G, U, R) (V2-B: 7, V2-C: 6, V2-D: 19, V2-E: 3). Disposition rules and rulings: `rulings.md`. Document-side records: `threat-model.md` "Revision 2" and `security-plan.md` "Revision 2".

Summary: 35 items (1 Blocking, 22 Major, 12 Minor). Applied 25, Partially Applied 3, Handed Off 7. Some applied items also handed off sub-parts to other documents (see table descriptions). Partially Rejected 1 (V2-D-14). Replaced reviewer recommendation with a ruling 1 (V2-B-03, Ruling J3). Zero findings were rejected in full.

Counts after disposition:

- Threats: 62 (TH-01–TH-62; new: TH-55–TH-62). Unmitigated Threats: 9 (UT-01–UT-09; new: UT-08, UT-09). Accepted Risks: 18 (AR-01–AR-18; new: AR-10–AR-18), of which 5 are "awaiting confirmation" (AR-02, AR-03, AR-04, AR-10, AR-12).
- Controls: 89 (SC-01–SC-89; new: SC-85–SC-89). Counts by test type cover only the 84 controls classified in the Test Plan (61 behavioral, 8 demonstration, 2 cross-check only, 13 deferred); the 5 new ones are "uncategorized".
- User Decisions: 13 (U-1–U-14, excluding U-9; new: U-12–U-14). Newly added return items: R-17–R-23.

Alternative chosen over reviewer suggestions: V2-D-04–06 (deadline 0, SC-02 default, `H` when `unlimited`) were already fixed by ADR-023 Revision 4 and Requirements Revision 10. Therefore, rather than creating accepted risks, aligned the residuals of TH-01, TH-03, and TH-41 and SC-65 with the design.

| Finding | Disposition | Location Modified | One-Line Summary |
|---------|-------------|-------------------|------------------|
| V2-B-02 (Major) | Handed Off (Follows) | `security_plan` Section 2.9 SC-63 row, SC-63 | The "RNG failure" wording in ADR-022 Clause 7 and `ASM-33` is fixed by TLS Design and Requirements. Following Ruling J4, this document sets `error_kind` to `internal_error` and separates sync vs. async. Documented that `secure_transport_unavailable` is not used. |
| V2-B-03 (Major) | Applied (Ruling J3) | `security_plan` SC-49, SC-63, Section 4.6; `threat_model` TH-38, TH-55 | Ruling J3 overturned the reviewer's recommendation ("fix to a single `sys_api` default implementation slot"). OS RNG calls reside only in the single `crypto_random` implementation file and are absent from the production `sys_api` table. Fault injection uses a test-build translation unit only. Clarified "no injection" as "neither value injection nor fault injection in production builds". Hand-off: `TST-FLT-13`'s "`sys_api` decorator" wording (R-19 (4)). |
| V2-B-08 (Minor) | Handed Off | - | `index.md` cross-reference table. Locations where X-06 (Section 3.4.1) and X-09 (Section 9 U-1) close in this document remain unchanged. |
| V2-B-13 (Minor) | Handed Off | `security_plan` Section 10.1 R-19 (11) | Outdated SC-06 and SC-50 descriptions in Test Plan Section 3.6. The canonical Section 2.0a is accurate. |
| V2-B-21 (Minor) | Applied, Handed Off | `security_plan` PR-2, Section 6.4 | Added SC-79–SC-84 to both occurrences of "SC-01–SC-34" in this document. The `REQ-SEC-04` related row was already fixed by Requirements Revision 10. |
| V2-B-22 (Minor) | Applied | `security_plan` SC-34 | Replaced parenthetical with the `REQ-SEC-04` Row 35 definition (sum of BIO input + buffered + plaintext read buffers). |
| V2-B-23 (Minor) | Applied | `threat_model` TH-38 | Clarified which document each revision refers to: "(Threat Model Revision 1, ADR-027 Revision 3)". |
| V2-C-01 (Blocking) | Handed Off | `security_plan` Section 10.1 R-19 (10) | Test Plan Section 4.2 matrix. Impact on this document: `TST-SEC-08` (SC-61, SC-62), `TST-SEC-09` (SC-73), and `TST-SEC-10` (SC-60) do not run in any CI slot. |
| V2-C-11 (Major) | Applied, Handed Off | `security_plan` SC-62 | Documented that an `enable-sslkeylog` libssl slot is required to run (2) and (3); do not pass on a libssl without that option alone. Hand-off: matrix slot (R-19 (5)). |
| V2-C-18 (Major) | Applied, Handed Off | `security_plan` Section 2.0a SC-75/SC-77 paragraph | Retracted this document's initial unsupported judgment ("do not add demonstrations") and specified artifact-modification demonstration methods. Hand-off: demonstrations for `TST-CHK-06`, `08` (R-19 (6)). |
| V2-C-19 (Major) | Partially Applied, Handed Off | `security_plan` Section 2.0a partially-covered controls table | Added covered and missing verdicts for SC-38, SC-42, SC-59, SC-60, SC-65, and SC-68 to the table. Because test-type classification belongs to the Test Plan, kept the counts (61/8/2/13) unchanged. Hand-off: per-verdict reclassification and missing cases (R-19 (7)). |
| V2-C-20 (Major) | Partially Applied, Handed Off | `security_plan` Section 2.0 "Tests" | The sentence "every row has a `CONTROL_POINT`" was wrong. Corrected to exempt CI/build rows and structural controls. Hand-off: "how to disable" column and bad-implementation toggles (R-19 (8)). |
| V2-C-21 (Minor) | Applied, Handed Off | `security_plan` SC-71, Section 2.0a SC-71 row | Noted in the remaining-gaps column that compile-phase flags and standard library hardening lack tests; elevated MSVC to AR-15. Hand-off: tests (R-19 (9)). |
| V2-D-01 (Major) | Applied | `threat_model` TH-12 residual, Section 5.1 UT-08; `security_plan` Section 3.4.12, R-20 | Ruling J9. The residual claim "bounded by connect-attempt deadline" was wrong: workers remain blocked up to the OS resolver's timeout (ADR-008 Clauses 4–5 Revision 5). Since controls cannot prevent this, elevated to UT-08. Documented existing mitigations (worker count, queue cap, resolver injection, and in-flight resolution instrumentation per ADR-012 Revision 5). "Pending design": dedicated resolver pool separation and per-name cap deferred to main session decision (R-20). |
| V2-D-02 (Major) | Applied | `threat_model` TH-53, Section 5.2 AR-10; `security_plan` SC-58, Section 9 U-12 | Ruling J1. SC-58's terminate-after-diagnostic behavior is what creates TH-53, so removed SC-58 from TH-53's controls column (and TH-53 from SC-58's TH column). Elevated the residual to AR-10 (awaiting user confirmation) and added the decision question and alternatives to U-12. Deferred destruction and refusing release were evaluated and rejected in ADR-041 (g). Hand-off: decision task in Roadmap & WBS (R-23). |
| V2-D-03 (Major) | Applied (Follows Design) | `security_plan` SC-61, G-6 | ADR-027 Revision 4 switched to an allowlist (`Debug` only). Followed SC-61's updated statement and test (0 callback references across installed/packaged artifacts) and placed the artifact check in G-6. |
| V2-D-04 (Major) | Applied (Follows Design) | `threat_model` TH-41; `security_plan` PR-2, SC-65, "disable" column on 7 deadline rows, Section 2.0 | ADR-023 Revision 4 and `REQ-SEC-12` changed 0 and negative values to construction errors. PR-2's exception disappeared, so no accepted risk was created. Legacy compatibility field 0 handed off to API Design (R-17). |
| V2-D-05 (Major) | Applied | `threat_model` TH-01 residual | Documented that SC-02 was inactive under the initial defaults, that ADR-023 Revision 4 fixed it to "smaller than Row 1, per IPv6 prefix", and that effectiveness cannot be judged until `WBS-0.18` sets the values. Also updated `security_plan` Section 2.0a SC-02 cell. |
| V2-D-06 (Major) | Applied | `threat_model` TH-03 residual | ADR-023 Revision 4: construction error if `N = unlimited` and `H` is omitted. Documented that the gap is closed. |
| V2-D-07 (Major) | Applied | `threat_model` TH-55 (new); `security_plan` SC-85 (new), SC-49, SC-63, Section 4.6, G-6 | Registered the threat of test seams entering production artifacts (`R2-C108`). SC-85 is the artifact inspection for `REQ-TST-09` (Mandatory); tested by `TST-BLD-18` in the active Test Plan. |
| V2-D-08 (Major) | Applied | `threat_model` Section 4 | Expanded Section 4 scope to R1/R2 security defects and added 14 V2 rows (`R2-C76`, `R2-C78`, `R2-C85`, latter half of `R2-C112`, `R1-C151`/`C152`, `R2-C115`/`R1-C155`(a), `R1-C153`, `R1-C154`, `R1-C155`(b), `R1-C157`, `R2-C18`, `R2-C47`, `R2-C108`, `R2-C101`). Added `stoull` to row 5.3 and `R1-C125` to row 5.1. The four previously unmapped controls were: `R2-C78`→SC-41, `R2-C108`→SC-85 (new), `R1-C153`→SC-21/SC-57 plus J-2 pre-verification, `R1-C155`(b)→SC-88 (new). |
| V2-D-09 (Major) | Applied | `threat_model` Section 3.7a TH-56–TH-60; `security_plan` SC-86–SC-88 (new), Section 3.4.14, R-18, R-21 | SIGPIPE (TH-56, SC-86, `REQ-IO-10`), CLOEXEC (TH-57, SC-87, `REQ-IO-06`/`07`), fork (TH-58, AR-12, `REQ-IO-29` Recommended), log injection (TH-59, SC-59, judgment: no research basis), stall inside callback (TH-60, SC-88). Design locations: `runtime-architecture.md` Section 8 (SIGPIPE, `accept4`), ADR-049 Clause 2, `api-compatibility.md` Section 17 (no fork detection), ADR-027 Clause 2 (log fields). Hand-offs: runtime/API-layer log rules (R-18), fork detection (R-21). |
| V2-D-10 (Major) | Applied | `threat_model` TH-61, UT-09; `security_plan` Section 4.8 (new), R-22 | List points to `runtime-architecture.md` Section 8 (Revision 5). Placed in UT-09 until runtime cost when enabled is measured. Hand-off: measurement task (R-22). |
| V2-D-11 (Major) | Applied (Follows Req & Design) | `threat_model` TH-33 | Added fragment ordering and Close payload to entry points and linked `REQ-PRT-55`, `REQ-PRT-56`. Reflected in design at `ws_frame_codec` (TLS Design Revision 4); covered by SC-54. |
| V2-D-12 (Major) | Applied (Follows Req & Design) | `threat_model` TH-31 | Added client request-line splitting to entry points and linked `REQ-PRT-57` (needs verification `ASM-58`). Reflected in design at ADR-026 Clause 2-3 Revision 4; covered by SC-53. |
| V2-D-13 (Major) | Applied | `threat_model` TH-21, TH-39, AR-02, AR-04, AR-01; `security_plan` Section 3.2, U-7, Section 9 U-13 | Ruling J1. Updated "D10" to "D10 recommendation, awaiting user confirmation", and changed AR-02/AR-04 owner to "acceptance holds only upon user confirmation". U-7's "retained per Scope Document decision" was wrong; placed the D10 confirmation question in U-13. During the same check, also found AR-01's "Scope Document Section 5.5 (user confirmed)" was wrong (Scope Section 5 item 5 is not a decision item) and fixed it to "request premise". |
| V2-D-14 (Major) | Partially Applied, Partially Rejected | `threat_model` Section 4 V2 row (`R2-C78`); `security_plan` SC-41 | Rejected part: "does not lead to a new control" is wrong—SC-41 already has `TST-INT-22` (required server rejects client without certificate, `test-items.md` row 154). Applied part: Section 4 mapping row, updated SC-41 test column to include `TST-INT-22` running on every server transport (DTLS after J-4), and added `R2-C78` to status column. |
| V2-D-15 (Minor) | Applied | `threat_model` Section 3 SC column; `security_plan` Sections 2.1–2.7 TH column, SC-64 | Cross-checked both sides by script and resolved all 32 mismatches (e.g., removed SC-83 from TH-06 and mapped SC-83 to TH-02). Re-checking including new rows yielded 0 mismatches and 0 SCs missing from TH. Made bidirectional TH↔SC cross-reference check explicit in SC-64 job. |
| V2-D-16 (Minor) | Applied | `threat_model` TH-62 (new), AR-13; `security_plan` SC-89 (new), Section 3.4.13 | Documented Origin allowlist off-by-default as a threat, control, accepted risk, and operational guideline. Marked the attack pattern itself as judgment since it is absent from research. Hand-off: tests (R-19 (3)). |
| V2-D-17 (Minor) | Applied | `threat_model` Section 5.2 | Added a "Status" column (`established`, `awaiting confirmation`, `design proposal`, `temporary`). AR-03 is "awaiting confirmation (U-2)". `design proposal` follows Ruling J11 (all ADRs are proposals). |
| V2-D-18 (Minor) | Applied | `threat_model` AR-14–AR-16, AR-18; `security_plan` G-8 | Elevated lack of reproducible builds (AR-14), lack of MSVC artifact checks (AR-15), and Windows ASan non-blocking status (AR-16) with re-evaluation conditions. Added criteria to G-8 for converting to an automated gate, and elevated manual review until then to AR-18 (added via Execution Plan hand-off). Hand-off: verdict criteria (R-19 (12)). |
| V2-D-19 (Minor) | Applied | `threat_model` TH-54, AR-11 | Prepended "`H` not applied" to the controls column and elevated the residual to AR-11 (owner: applications using handoff). |
| V2-E-05 (Major) | Handed Off | `security_plan` Section 10.1 R-23 | Predecessor relationships for decision tasks belong to Roadmap & WBS. Handed off request to add new U-12 and U-13 to their tables and tasks. |
| V2-E-09 (Major) | Handed Off | - | Missing ADR-012 instrumentation implementation task. SC-74 (counters) and Section 3.4.12 (resolution instrumentation monitoring) depend on it. WBS jurisdiction. |
| V2-E-23 (Minor) | Handed Off | - | Identifier namespace cleanup (U-n, R-n, etc.) belongs to Conventions. This document kept existing numbers unchanged. |

Other cross-verification findings that only cited the Threat Model or Security Plan as cross-check references (V2-A-12, V2-B-25, V2-C-26, V2-E-01, V2-E-26) required no changes here and are omitted from the table.

## Hand-offs Received from Design Set Processing (Addendum)

Sources: Security Plan row of `arch-sec.md` "Hand-offs", `arch-core.md` Sections 2–3, `arch-api.md` "Hand-offs" and Addendum, `req-runtime.md` hand-off list.

| Incoming Item | Disposition | Location Modified | One-Line Summary |
|---------------|-------------|-------------------|------------------|
| arch-sec (1), (7) Unchecked Windows store constraints, 0-anchor exception | Applied | `threat_model` AR-17 (new); `security_plan` SC-45, Section 3.4.4 | Elevated `R7-C63` (non-enumerable, unchecked constraints) to an accepted risk and added an operational guideline for public documentation. Re-evaluation condition follows ADR-022's re-evaluation clause. |
| arch-sec (2) SC-61, G-9 | Applied (Different Placement) | `security_plan` SC-61, G-6 | SC-61 was already updated to allowlist + artifact inspection. Placed the 0-callback-reference check on artifacts in G-6 rather than G-9. Judgment: G-9 checks SBOM/signatures/provenance on release assets, whereas G-6 already owns artifact symbol inspection (forbidden patterns, excluded protocol symbols); avoid duplicating the same check across two gates. |
| arch-sec (3), (6) AR-06, SC-65 | Applied | `threat_model` AR-06; `security_plan` SC-65 | Added `deadline::off` to AR-06. SC-65 was already expanded to cover construction errors on 0/negative for all limits and deadlines. |
| arch-sec (4) TH-01 IPv6, retracting SC-02 inactive | Applied | `threat_model` TH-01 | Documented IPv6 prefix grouping. Removed "SC-02 inactive in default config" as current state, leaving only "initial design" history. Current residual is that Row 2 values and IPv6 default prefix await `WBS-0.18` measurement. |
| arch-sec (5) `R2-C78`, SC-41 | Already Applied | `threat_model` Section 4, `security_plan` SC-41 | See V2-D-14 above. |
| arch-sec (6), (7) Test hook threat, AR-03 | Already Applied | TH-55, SC-85, Section 5.2 status column | See V2-D-07, V2-D-17 above. |
| arch-sec addendum: server ticket key RNG failure | Applied | `security_plan` SC-43, Section 2.9 SC-63 row, SC-74 | Omit ticket issuance and emit warning log + counter (ADR-022 Clause 5-1 Revision 4, ADR-048 Clause 1-1 Revision 5). Do not continue using stale keys (`R7-C76`). |
| arch-core Section 2 V2-D-09 locations | Applied | `threat_model` TH-56–TH-60; `security_plan` SC-86, SC-87 | Corrected earlier erroneous pointers to `runtime-architecture.md` "Section 8" for SIGPIPE/CLOEXEC to Sections 6.3, 5.2, 5.4, and ADR-001 Clause 6. Added Windows inheritance (`ASM-12`, `PV-07`) and macOS wakeup pipe (`ASM-15`) to TH-57 residual. Accepted hand-off under R-18 that log sanitization belongs to Security Plan and ADR-012. |
| arch-core Section 3 J9, V2-D-10 acceptance | Applied | `threat_model` TH-12, UT-08; `security_plan` Section 3.4.12, R-20, Section 4.8 | Documented Ruling J9 (only instrumentation adopted; two candidates not yet adopted). Remaining risk (non-cancellable in-flight resolution) is UT-08. V2-D-10 is not accepted prior to measurement and remains in UT-09 (rationale in Section 4.8). |
| arch-api: TH-53 AR number, AR-02/04 owner, TH-54, ADR-041 (g) | Already Applied, Augmented | `threat_model` TH-53, AR-10, AR-02, AR-04, TH-54, AR-11 | Added rejection of ADR-041 (g) and observation means (K-12 cumulative counter, ADR-009 Clauses 3-6 & 3-10 diagnostics) to TH-53 residual. |
| arch-api addendum: compatibility field 0, SC-74 counter | Applied | `security_plan` SC-65, SC-74, R-17 (resolved); `threat_model` TH-41 | ADR-050 Clause 4 resolved R-17. Added count of compatibility fields converted to disabled to SC-74. |
| req-runtime hand-offs (TH-12, SIGPIPE/fd-leak/fork) | Already Applied | TH-12, TH-56–TH-58 | See V2-D-01, V2-D-09 above. |
| New Recommended requirement `REQ-OBS-10` | Applied | `threat_model` TH-12, UT-08; `security_plan` Section 3.4.12 | Linked in-flight resolution instrumentation as the basis for observation means. |

## Main Session Rulings Applied (Addendum)

| Item | Disposition | Location Modified | One-Line Summary |
|------|-------------|-------------------|------------------|
| R-17 Ruling | Applied | `security_plan` R-17 (resolved), SC-65, SC-74 | ADR-050 Clause 4, `api-compatibility.md` Section 10.5, C-34. Only 0 in `ping_interval` and `acquire_timeout` converts to named disable with warning + SC-74 counter; all others are construction errors. |
| R-20 Ruling (J9) | Applied | `threat_model` UT-08; `security_plan` R-20 (resolved) | Only instrumentation adopted. Both candidates are "candidate, not yet adopted" and even if adopted do not prevent exhaustion itself (ADR-008 Clause 5). Updated UT-08's "pending design" to this status and the determining measurement. |
| R-21 Ruling | Applied | `threat_model` TH-58, AR-12; `security_plan` R-21 (resolved), Section 9 U-14 (new) | No new mechanism; detection mechanism is a candidate, not yet adopted. Elevated remaining risk AR-12 to user decision U-14 with status "awaiting confirmation". |
| TH-59 Design Confirmed (ADR-012 Clause 6 Revision 5) | Applied | `threat_model` TH-59; `security_plan` SC-59, R-18 (resolved) | Canonical source is ADR-012 Clause 6, TLS layer is ADR-027 Clause 2. Put the three text fields, 256 bytes (provisional), and control-character replacement into SC-59, narrowing residual to "spoofed content using printable characters, consumer re-display". No tests exist for text fields (handed off to Test Plan). |
| G-6 Placement | Retained | - | Approved by main session. |

## Section 2.0a Regeneration (Addendum)

After Test Plan processing (228 items), regenerated from the controls column of `test-items.md` and `test-plan.md` Section 3.6: 62 behavioral (initial regeneration: `V` 43, `S` 15, `A` 4), 14 demonstration, 13 deferred, total 89—matching Test Plan Section 3.6. Cross-check-only and no-test counts are 0. Aligned the partially-covered controls table with Section 3.6. Reverted SC-50's "resolved" status (`TST-INT-36` needs verification). R-19 is resolved. Final regeneration (after Test Plan completion): four enforcement rows (SC-36, 38, 40, 43) entered `V` via ADR-023 Clause 3-1 Revision 5 mutations, making behavioral 62 = `V` 47, `S` 15. Removed "pending design" markers. SC-38 items 3–6 await Test Plan R-30 (4) verification results.

## Hand-offs to Other Documents

| Return Item | Recipient | Content |
|-------------|-----------|---------|
| R-17 | (Resolved) API Design | Legacy compatibility field 0. Decided by ADR-050 Revision 4 Clause 4. |
| R-18 | (Resolved: ADR-012 Revision 5 Clause 6) Core Architecture, API Design | Whether runtime/API-layer logs either reject remote-derived strings as fields or escape control characters (TH-59). |
| R-19 | Test Plan | (1) SC-85 test-build cross-check verification (`TST-BLD-18` created) (2) SC-86–SC-88 Section 3.6 classification (tags attached) (3) SC-89 test (4) `TST-FLT-13` injection method (J3, fixed) (5) `enable-sslkeylog` libssl slot (6) SC-75/SC-77 demonstrations (7) Missing verdicts from V2-C-19 (8) "How to disable" column (9) SC-71 compile/stdlib hardening (10) CI slots for `TST-SEC-08`–`10` (11) Outdated Section 3.6 descriptions (12) G-8 automated gate verdict criteria (13) SC-65 0/negative construction-error cases. |
| R-20 | (Resolved: Ruling J9) Core Architecture, Main Session | Whether to create dedicated resolver pool separation and per-name concurrent resolution cap (J9). If created, closes UT-08 and adds control rows. |
| R-21 | (Resolved: Ruling, via U-14) Core Architecture, API Design | Whether to include a fork-detection mechanism (TH-58, AR-12). |
| R-22 | Execution Plan (`wbs.md`) | Task to measure cost of enabling checks omitted in release builds (UT-09). |
| R-23 | Execution Plan (`roadmap.md` Section 5, `wbs.md`) | Decision tasks for U-12 (D11 confirmation) and U-13 (D10 confirmation). |

## Traceability Script

`python3 -I tools/build_trace.py` (after Section 2.0a regeneration): "89 controls: 0 requirement blanks, 0 test blanks, 0 task blanks". The 1 test blank from the initial run (SC-89) was filled by the Test Plan's `TST-UNIT-26`.
