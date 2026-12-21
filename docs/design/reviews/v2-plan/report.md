---
doc_id: "NET-GUID-074"
doc_title: "Second Cross-Verification (Plan Verification) Summary"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Second Cross-Verification (Plan Verification) Summary

> Author: 2026-12-06, main session. Scope: planning documents from `plan/requirements/` through `plan/execution/` and `plan/charter/scope.md`.
> Conclusion: All 3 blocking and 56 major findings were dispositioned. In the targeted re-verification, there were 0 unresolved findings and 0 invalid rejections. The 8 partially resolved findings and 17 new errors found by the re-verification were fixed by the owners, and the main session verified their fix reports. Per the verification rules (one primary verification and one targeted re-verification), no third verification was conducted. The residual confidence under that rule is documented in Section 4.

## 1. Process

1. **Primary verification.** Five verifiers who were not the authors reviewed the plan along separate axes. Each verifier reopened the primary sources from a skeptical standpoint.

   | Report | Axis | Blocking | Major | Minor |
   |---|---|---:|---:|---:|
   | [`v2-a-evidence.md`](v2-a-evidence.md) | Evidence cross-check (whether citations match primary sources) | 0 | 3 | 9 |
   | [`v2-b-consistency.md`](v2-b-consistency.md) | Cross-document consistency | 0 | 7 | 18 |
   | [`v2-c-coverage.md`](v2-c-coverage.md) | Coverage recount and test quality | 1 | 16 | 9 |
   | [`v2-d-security.md`](v2-d-security.md) | Security (threats, controls, accepted risks) | 0 | 14 | 5 |
   | [`v2-e-plan.md`](v2-e-plan.md) | Request fulfillment and feasibility | 2 | 16 | 8 |
   | Total | | 3 | 56 | 49 |

2. **Rulings.** For 12 findings that spanned multiple documents or had conflicting verifier recommendations, the main session issued rulings ([`rulings.md`](rulings.md) J1–J12). For each ruling, a single document was designated as the owner of that decision.
3. **Dispositions.** Eleven document owners dispositioned all findings applicable to their documents. Disposition records are in the 11 `dispositions/<owner>.md` files. Owners did not blindly trust the verifiers when making edits; they re-read the primary sources. Incorrect findings were rejected with supporting evidence. Items belonging to other documents were not edited directly and were instead marked as "Handed Off".
4. **Targeted re-verification.** Two verifiers who had not performed the dispositions re-examined the 59 blocking and major findings. Rather than trusting the disposition records, they opened the current source text at the locations reported as fixed and checked whether new errors had been introduced inside the edited sentences. The results are in [`v2-recheck-abc.md`](v2-recheck-abc.md) and [`v2-recheck-de.md`](v2-recheck-de.md).
5. **Post-re-verification fixes.** Items found during re-verification were localized sentence-level fixes. Owners fixed them, and the main session verified the fixes via fix reports and traceability script output. These fixes were not routed back to verifiers for another pass.

Neither building nor execution was performed at any stage. All verification was conducted by reading documents and code.

## 2. Summary of Rulings

| Ruling | Summary | Owning Document |
|---|---|---|
| J1 | D9, D10, and D11 are recommendations and have not been finalized by the user. Accepted risks AR-02, AR-04, and AR-10 are kept as "Pending confirmation" | `plan/charter/scope.md` §6, `plan/security/threat-model.md` §5.2 |
| J2 | thread_system handles two responsibilities: the thread container (`thread_base`) and the blocking-task pool. State this accurately and add the upstream-extension option to ADR-009 | ADR-009 |
| J3 | Place OS CSPRNG calls in a single implementation file only. Inject failures at link time in test builds | ADR-011, ADR-027 |
| J4 | Randomness failure: synchronous path returns `Result` `internal_error`; asynchronous path emits `crypto_random_failed` in `network.websocket`; ticket keys emit no notification | ADR-048 |
| J5 | Policy values unsupported by a transport map to `operation_not_supported` | ADR-048 |
| J6 | Error category names are `network.runtime`, `network.tls`, `network.http1`, and `network.websocket` | ADR-048 |
| J7 | ADR-025 owns decision points. Unblock archiving the legacy repository from the QUIC prototype | ADR-025 |
| J8 | Calling `start` on a finished client starts a new connection. Silent no-op success is disallowed | ADR-042, ADR-043 |
| J9 | Register name-resolution worker exhaustion as a threat. Adopt in-flight resolution instrumentation only; decide on a dedicated pool and per-name cap after measurement | ADR-008, `threat-model.md` UT-08 |
| J10 | Tighten the traceability script (separate deferred/scope rows, non-running tests, cycles in exit criteria) | `tools/build_trace.py` |
| J11 | All ADRs remain "Proposed". Adoption requires review by a different reviewer and passing preliminary verification | `roadmap.md`, `meta/plan-conventions.md` |
| J12 | Procedural requirements state "Procedural requirement" in the decision column and are not counted as blank cells | `meta/plan-conventions.md` §7 |

## 3. Results

### 3.1 Dispositions

- All 108 findings have a row in the disposition records.
- Zero findings were rejected in full. Four were partially rejected, with rationale recorded in the disposition records:
  - V2-B-01: Followed Ruling J4 instead of the proposed `error_kind` value.
  - V2-C-04: The claim that "`TST-HLD-02`–`07` are missing from the WBS" was incorrect; they were already present before disposition.
  - V2-C-12: Rejected one claim concerning `TST-SIM-26`.
  - V2-D-14: The claim that "it does not lead to a new control" was incorrect; a test exists for SC-41.
- The 3 blocking findings were dispositioned as follows:
  - V2-E-01 (task cycle): Split out confirmation tasks `WBS-0.91`–`0.93`. Even when references inside exit criteria are counted, there are 0 cycles.
  - V2-E-02 (legacy repository archiving blocked on QUIC prototype): Allowed J-3 to close with its default conclusion so archiving is not blocked.
  - V2-C-01 (tests not running in any CI matrix cell): Assigned a CI cell to every enabled test. There are 0 enabled tests that do not run.

### 3.2 Targeted Re-verification

| Re-verification | Reviewed | Resolved | Partially Resolved | Unresolved | Invalid Rejection | New Errors |
|---|---:|---:|---:|---:|---:|---:|
| V2-A·B·C | 27 | 22 | 5 | 0 | 0 | 8 |
| V2-D·E | 32 | 29 | 3 | 0 | 0 | 9 |
| Total | 59 | 51 | 8 | 0 | 0 | 17 |

The Resolved column includes V2-C-12 and V2-D-14, whose partial rejections were upheld.

Most of the 17 new errors originated **not in the documents where decisions were updated, but in downstream documents that copied those decisions**. A few examples:

- ADR-009 was updated to "option (e) if `ASM-17` is false". However, two sections in `runtime-architecture.md` and `roadmap.md` still retained "(c)".
- Effort totals in Section 6.2 of the roadmap were summed manually. When task efforts changed later, the totals were not re-summed, leaving 15 rows stale.
- Places that cited row numbers or ID ranges in prose became stale when rows were added to the source tables.

Owners did not merely fix the flagged line; they searched across each document for matching phrasing and updated all occurrences. Several additional instances of the same defects were caught in unflagged locations (`runtime-architecture.md` §12.2, `ADR-023` row 82, `migration.md` R-17–R-19). Row numbers and ranges were replaced with references to the source structure, such as "all rows in that section".

### 3.3 Post-Re-verification Fixes

| Re-verification Item | Location Fixed | Owner |
|---|---|---|
| V2-A-01 remaining: reconnect source is not a research claim | Registered as `R4-C108` (main session read `messaging_system@2f19c99` source directly). Cited by ADR-042, ADR-043, and `ASM-24` | Main session, arch-api, req-api |
| V2-A-01 remaining: missing test for direct `start` inside callback | `TST-INT-29` (d) | plan-test |
| V2-B-01, New Errors 2, 3, 4: stale wording on randomness failure | ADR-048 §2 table and hash seed timing; TLS design §4.6 note | arch-api, arch-sec |
| V2-C-01, New Error 8: missing macOS cell for `TST-IOP-03` | Narrowed environment to Linux and documented as a limitation (`test-plan.md` §13 item 7) | plan-test |
| V2-C-03: conditional "Satisfied" counted as satisfied | Marked `REQ-PRT-10` and `11` in ADR-026 as "Deferred (J-2)". Deferred count rose from 36 to 38 | arch-sec |
| V2-C-19 remaining | Added both SC-68 pass criteria and demonstration to `TST-BLD-11`; verification task `WBS-0.82` for `TST-SEC-10` | plan-test |
| New Error 1: `REQ-TLS-21` "TBD on Windows" | Marked stale text in ADR-022 §4; aligned `REQ-TLS-21` exception condition with design | arch-sec, req-sec |
| New Error 5: chunk line limit attached to wrong row | Added `REQ-SEC-04` row 41 (client chunk line length, no provisional value, `WBS-0.18`), referenced row 34, expanded `REQ-PRT-53` and SC-84, made `TST-UNIT-11` decidable without a fixed value (test configures limit L) | arch-sec, req-sec, plan-sec, plan-test |
| New Errors 6, 7; DE New Error 8: stale statuses and numbers | Marked `migration.md` R-16–R-20 "Applied"; updated `test-plan.md` §3.6 figures | plan-mig, plan-test |
| V2-E-03, DE New Error 3: D9 wording | Updated ADR-009 option (d) to "partially adheres"; documented comparison with upstream-extension option (f) and the thinness of its evidence in `scope.md` D9 | arch-core, main session |
| V2-E-04, DE New Error 4: "option (c)" | Updated `runtime-architecture.md` §12.2 & §13 and `roadmap.md` §6.2 to (e) | arch-core, plan-wbs |
| V2-E-16: items absent from the first release and meaning of "replacement" | Pointed `scope.md` D2 & D5 rows to `api-compatibility.md` §4.0 and Appendix B | main session |
| DE New Errors 1, 2: threat model references | TH-53 → §2.4 SC-58; TH-31 marked "Reflected" | plan-sec |
| DE New Errors 5, 6, 7: effort totals and references | Recalculated all rows in roadmap §6.2 (15 rows updated); `WBS-4.13`, `WBS-5.9` | plan-wbs |
| DE New Error 9: withdrawn text in ADR-023 | Marked rows 82–83 as withdrawn | arch-sec |

### 3.4 Final Traceability Numbers

Final output of `python3 -I tools/build_trace.py` (2026-12-06, reflecting all post-re-verification fixes):

```
Mandatory requirements 211: decision gaps 0 (strict 1), test gaps 0, task gaps 0
Decisions: satisfied 139, procedural requirement 4, deferred 38, assigned 29, scope-row/tension/handoff only 1, out-of-scope only 0, blank 0
Tests: enabled 169, inspection-only 4, held-only 38, blank 0 / unexecuted enabled tests 0
Controls 89: requirement gaps 0, test gaps 0, task gaps 0
Preliminary verifications 45: task gaps 0 / Assumptions 79: verification task gaps 0
Tasks 220, effort 197.3–490.6 person-weeks (excluding post-decision-point 170.9–417.6), ungrounded 81, cycles 0, warnings 0
Critical path 47.1–110.8 person-weeks
```

The 1 strict gap is `REQ-MIG-01`. Aligning the release versions of common_system and thread_system cannot be decided by the design. It is addressed in migration plan §3.2, `RISK-62`, and `WBS-5.19`, and was intentionally left blank.

## 4. What This Verification Does Not Guarantee

1. **There is no third verification.** Post-re-verification fixes (Section 3.3) were verified only through owner reports and script output. As the re-verification showed, stale phrasing frequently lingered next to edited sentences. Similar stale wording may therefore remain near the fixes in Section 3.3. We judge these to be phrasing mismatches rather than defects that alter decisions.
2. **The traceability script checks only whether links exist.** It does not check whether a linked decision actually satisfies a requirement. "0 gaps" is not a claim about quality. Quality was sampled by the verifiers (V2-C's test quality inspection).
3. **The quote-checking tool `check_quotes.py` could not be re-run in this pass.** It requires local copies of the RFCs, which resided only in the session's ephemeral temporary directory.
4. **Primary-source checks were conducted only against the baseline commits of the reference copies.** Those reference copies also resided in the ephemeral temporary directory and are not included in this bundle (see the Baseline Commits section of README).
5. **None of the user decisions have been finalized.** Ruling J1 merely ensured that this fact is accurately recorded in the documents. Final confirmation of D9, D10, D11 and accepted risks AR-02, AR-03, AR-04, AR-10, and AR-12 remains with the user.
