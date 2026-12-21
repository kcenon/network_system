---
doc_id: "NET-GUID-072"
doc_title: "Round 2 Verification Disposition Record: `runtime.md`"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Round 2 Verification Disposition Record: `runtime.md`

Date: 2026-12-06. Owner: Requirements (RT, IO, TMR, BUF). Disposition rules: `rulings.md` Section 1.

Search method: Grepped the five reports (`v2-a-evidence.md`, `v2-b-consistency.md`, `v2-c-coverage.md`, `v2-d-security.md`, `v2-e-plan.md`) for `req_runtime`, `REQ-RT`, `REQ-IO`, `REQ-BUF`, `REQ-TMR`, `ASM-0x`, `ASM-1x`, `ASM-10x`, and proactively included findings pointing to other documents where the same type of phrasing existed in this document.

Source verification: For V2-E-04 and V2-A-03, read only via `git show b06b66df:<path>` in `/Users/raphael/Sources/thread_system` (no state-modifying git commands used). The reviewers' source descriptions were accurate for both findings.

## Disposition Table

| Finding | Severity | Disposition | Location Modified | Description |
|---|---|---|---|---|
| V2-A-03 | Major | Partially Applied, Handed Off | `runtime.md` REQ-RT-15 (requirement statement, rationale, verification, related) | Verified in source (`cancellation_token.h` `cancel()`, `register_callback()`) that `cancellation_token::cancel()` invokes registered callbacks without `try`. Expanded REQ-RT-15's scope to "all user code that may run on runtime threads", citing registered callbacks on passed tokens as an example. Left the prevention mechanism to Design and added a test evaluating either registration rejection or guarded execution. Handed off: ADR-009 Clause 2 table "cancellation token" row and Clause 3.4 (in what form it is exposed). |
| V2-A-04 | Minor | Handed Off (Partially Applied) | `runtime.md` ASM-17 verification task | Satisfaction verdict belongs to ADR-009. Added `thread_base`'s global `thread_logger` usage sites to the `PV-09` checklist in ASM-17. Handed off: ADR-009 Satisfaction Table, R3 supplement. |
| V2-A-06 | Minor | Applied (Proactive) | REQ-RT-12 rationale | Although the finding pointed to another document, the same notation issue existed in REQ-RT-12. Marked `R2-C116` with "suspected, static inference". REQ-RT-25 was already marked. |
| V2-A-07 | Minor | Applied (Proactive) | REQ-RT-05 rationale | Same pattern: narrowed "protected by `post` only in plaintext TCP" to "only `post` at operation initiation exists in plaintext TCP, and there is no write queue anywhere". |
| V2-A-11 | Minor | Applied (Proactive) | ASM-10 | Same pattern: narrowed `R2-C18` to the TCP client path. |
| V2-A-12 | Minor | Applied (Proactive) | GAP-RT-03 | Same pattern: attached the "per grep" qualifier to `R1-C92`. |
| V2-C-03 | Major | Handed Off | None | The observation that REQ-RT-12 and REQ-BUF-04 fill their decision columns solely with "Handed Off" verdicts belongs to the traceability script (J10) and ADR-001/005. No changes needed to the requirement text. |
| V2-C-05 | Major | Applied, Handed Off | REQ-RT-09 verification | Because the requirement text relied on timing ("while sleeping 200ms"), tests drifted to other mechanisms. Specified holding the callback with a latch, confirming stop initiation via instrumentation before releasing, using real loop threads, and noting "cannot be substituted by single-thread driving". Handed off: `test-items.md` TST-INT-11 (or new item), `test-plan.md` Section 3.4 toggle cross-check. |
| V2-C-06 | Major | Applied, Handed Off | REQ-RT-15 verification | Explicitly specified in the requirement: throwing from offload/resolution tasks on the real execution context (`thread_system` pool), invariant pool worker count (internal counter), and 1,000 iterations. Handed off: new test item creation. |
| V2-C-07 | Major | Applied, Handed Off | REQ-BUF-04 verification | Specified "real OS backend, overwrite/free while async write is pending" and stated that simulation cannot substitute. Handed off: `os · L·M·W` item under `INT`. |
| V2-C-08 | Major | Applied, Handed Off | REQ-RT-12 verification, REQ-IO-14 verification | Changed Windows verdict mechanism to "Test Plan's Windows gate mechanisms (debug heap, allocation counter)" and made destroying the owning object after `closesocket` with pending I/O a mandatory test case. Handed off: adding case and configuration tags to TST-FLT-08. |
| V2-C-16 | Minor | Partially Applied, Handed Off | REQ-BUF-09 verification, REQ-IO-10 verification | Removed the ambiguous "pass BUF-05, 07, 08 tests with a pool" from BUF-09 and specified running the resolution-flood test on the real execution context. Updated IO-10's "report as send error" to be decidable. REQ-RT-11 and REQ-RT-13 have clear requirement text, so left them unchanged and handed them off to test items (TST-CON-08, TST-INT-12). |
| V2-C-17 | Minor | Applied | REQ-RT-20 verification | Specified "fixed constant" as pool worker count + 1 reaper thread (`runtime-architecture.md` Section 4.4). TST-INT-15 can use this value. |
| V2-C-25 | Major | Handed Off | None | Platform/configuration differences in death tests (Windows `abort` dialog, TSan with `fork`) are Test Plan execution-mode issues. Left REQ-RT-23 and 27 verdict wording ("emit diagnostic and terminate as specified by design; deadlock is failure") unchanged. |
| V2-C-26 | Major | Applied, Handed Off | REQ-RT-27 verification, related | Judge only runs where cycle formation is confirmed by instrumentation, record unformed count, and add simulation config. Narrowed retraction condition to "no diagnostic in a confirmed-formation run". Handed off: TST-LIFE-12, `PV-14` (3). |
| V2-D-01 | Major | Partially Applied, Handed Off | REQ-IO-20 (limitations, verification, related), Section 5.1 | Documented the worker exhaustion limitation (deadline unblocks only the caller) in the requirement and added a test verifying that when all workers are blocked, address-based connections proceed while name-based connections end at the deadline. Did not turn new mechanisms (elapsed-time monitoring, per-name concurrency cap) into requirements (J9: notify main session before introducing new mechanisms). Handed off: threat registration and TH-12 residual (Security Plan), mitigation review (Core Architecture ADR-008). |
| V2-D-09 | Major | Handed Off (Req Check), Partially Applied | REQ-IO-10 related, Section 5.1 | Answer to "Is it in requirements?": SIGPIPE is in REQ-IO-10 (Mandatory), close-on-exec is in REQ-IO-06 (Mandatory) and REQ-IO-07 (Recommended), and fork is in REQ-IO-29 (Recommended, documentation only). Threat registration and control mapping handed off to the Security Plan. Noted in Section 5.1 that no fork-detection requirement exists in this document and any new mechanism awaits main session judgment. Log injection and callback-stall issues are outside this document's scope. |
| V2-E-03 / J2 | Major | Applied (This Doc's Share), Handed Off | Section 4.11 | Accurately documented what `thread_system` provides (thread container, blocking work pool) vs. what this module builds, and listed requirements and assumptions relying on `thread_system` behavior. This document had no overstatements like "except the task channel". Handed off: `scope.md` D9 wording (main session), ADR-009 Option (f) and table. |
| V2-E-04 | Major | Applied | ASM-17 | Verified explicit constructor in source (`b06b66df:include/kcenon/thread/interfaces/thread_context.h` lines 51–60). Changed status to "Verified true in source, awaiting research claim" and added default-argument paths (`thread_pool.h` lines 199, 212, 240; `thread_worker.h` line 81) and builder path (`thread_pool_builder.cpp` line 190) to the `PV-09` checklist. Also verified that the pool passes its own `context_` to workers (`thread_pool.cpp` lines 450, 509, 747). Handed off: R3 supplemental claim and Phase 1 verification (research supplement task), discrepancy between ADR-009 line 308 and Alternative (c). |
| V2-E-17 | Major | Partially Applied, Handed Off | ASM-13 verification task | Specified that live execution experiments are required for each of the two situations and cannot be substituted by corpus inspection. Handed off: adding "`stop` inside callback" reproduction to the experiment list in WBS-0.85 and 0.86. |
| J1 | Ruling | Applied | REQ-RT-27 related | Marked D11 as "recommendation (awaiting user confirmation)" and noted this requirement will be revisited if confirmed otherwise. |
| V2-A evidence cross-check table (`ASM-101` row) | Info | Applied | ASM-101 | Added the reviewer's static verification (start does not block/wait) to the evidence column. Measurement remains in `PV-09`. |

## Summary Counts

- Numbered findings touching this document: 20 (V2-A 6: 03, 04, 06, 07, 11, 12; V2-C 9: 03, 05, 06, 07, 08, 16, 17, 25, 26; V2-D 2: 01, 09; V2-E 3: 03, 04, 17). Of these, V2-A-06, 07, 11, and 12 pointed to other documents but were proactively included because the same phrasing patterns existed here. In addition, processed 1 Ruling (J1) and 1 unnumbered informational item (`ASM-101` row of the V2-A evidence cross-check table).
- Severity: 13 Major (V2-A-03; V2-C-03, 05, 06, 07, 08, 25, 26; V2-D-01, 09; V2-E-03, 04, 17), 7 Minor.
- Dispositions: 6 Applied (V2-A-06, 07, 11, 12; V2-C-17; V2-E-04), 6 Applied & Handed Off (V2-C-05, 06, 07, 08, 26; V2-E-03), 5 Partially Applied & Handed Off (V2-A-03; V2-C-16; V2-D-01, 09; V2-E-17), 3 Handed Off (V2-A-04 includes partial application; V2-C-03, 25). 0 Rejected.
- Reason for zero rejections: On the two items re-read in source (V2-A-03, V2-E-04), the reviewers' descriptions were accurate. The remainder were cross-checks between requirement text and test items, where the reviewers' quoted text matched this document's current text.

## Hand-off List (Recipient Documents)

- `plan/test/test-items.md`, `test-plan.md`: TST-INT-11 (latch), REQ-RT-15 real execution context item, REQ-BUF-04 `INT` item, TST-FLT-08 `closesocket` case and Windows config tag, TST-CON-08 (close/`stop` and LSan for REQ-RT-11), TST-INT-12 (close syscall count and ASan for REQ-RT-13), TST-INT-09 (REQ-IO-10 error reporting), TST-INT-15 (constant value), TST-LIFE-12 (formation verification), death test execution mode (V2-C-25).
- `plan/architecture/adr/ADR-009`: Form in which cancellation token is exposed to users (V2-A-03), `thread_logger` in Satisfaction Table (V2-A-04), line 308 and Alternative (c) (V2-E-04), Option (f) and J2 table (V2-E-03).
- `plan/architecture/adr/ADR-008`: Mitigations and observation mechanisms for worker exhaustion (V2-D-01, J9).
- `plan/security/`: Worker exhaustion threat and TH-12 residual (V2-D-01), SIGPIPE/fd-leak/fork threat registration (V2-D-09).
- `research/R3` (research supplement): `thread_context` explicit constructor, default-argument and builder paths, lack of exception guard in `cancellation_token::cancel()`, `thread_logger` usage sites in `thread_base`.
- `plan/execution/wbs.md`: ASM-13 experiment (V2-E-17), ASM-17 research supplement task.
- `plan/charter/scope.md`: D9 wording (J2, main session).
