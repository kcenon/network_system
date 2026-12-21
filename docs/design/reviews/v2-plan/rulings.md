---
doc_id: "NET-GUID-075"
doc_title: "Second Cross-Verification: Main Session Rulings and Disposition Rules"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Second Cross-Verification: Main Session Rulings and Disposition Rules

Author: 2026-12-06. Scope: five verification reports (`v2-a-evidence.md`, `v2-b-consistency.md`, `v2-c-coverage.md`, `v2-d-security.md`, `v2-e-plan.md`).

Finding counts: 108 total (3 blocking, 56 major, 49 minor).

| Report | Axis | Blocking | Major | Minor |
|---|---|---:|---:|---:|
| V2-A | Evidence cross-check | 0 | 3 | 9 |
| V2-B | Cross-document consistency | 0 | 7 | 18 |
| V2-C | Coverage recount and test quality | 1 | 16 | 9 |
| V2-D | Security | 0 | 14 | 5 |
| V2-E | Request fulfillment and feasibility | 2 | 16 | 8 |

## 1. Disposition Rules

1. Each owner locates and dispositions all findings pertaining to their document across all five reports. The "Location" and "Recommendation" fields of each finding indicate the owner. When a finding spans multiple documents, the rulings below designate the owning document. Where no ruling exists, the document holding the decision (ADR) owns it and the others follow.
2. All blocking and major findings must be dispositioned. Minor findings should also be dispositioned; any rejection requires a stated rationale.
3. Rejections are permitted. If an owner concludes that the verifier is mistaken, record "Rejected" together with primary-source evidence. Do not blindly trust the verifier when editing—re-read the primary source.
4. Do not change existing identifiers. New identifiers must follow range rules. Do not fabricate unsupported numbers.
5. Do not edit someone else's document. Items belonging to another document must be recorded in the "Handed Off" column of the disposition record.
6. Write the disposition record to `reviews/v2-plan/disposition_<owner-name>.md`. Table columns: Finding ID, Disposition (Applied / Partially Applied / Rejected / Handed Off), Location Edited (file and section), One-line Summary. Also record changes in each document's revision history.
7. Upon completion, run `python3 -I tools/build_trace.py` to check for gaps (applicable to owners of requirements, design, test, control, and task documents).

## 2. Rulings

### J1. User Decisions D9, D10, and D11 Are Not Finalized (V2-D-02, V2-D-13, V2-E-03)

D9, D10, and D11 are recommendations from the main session and have not been finalized by the user. Across all documents, replace phrasing such as "accepted" or "decided" for these three with "recommended (pending user confirmation)". Where D10 or D11 is listed as the accepting authority for an accepted risk, revise it to "acceptance holds only upon user confirmation". Assign an accepted-risk ID to the residual risk of `TH-53` and add it to the user decision list (the security plan assigns the ID).

### J2. State thread_system's Share Accurately (V2-E-03, V2-E-04)

thread_system provides two things: the thread creation/join container (`thread_base`) and the pool for blocking tasks (name resolution, offloading). The event loop, connection serialization, timers, backpressure, cancellation, shutdown, reaper mechanism, and cross-thread work channel are built directly by this module. Revise the wording in ADR-009 and `runtime-architecture.md` stating "only the work channel is an exception" to match this fact, and place a table in ADR-009 showing "what thread_system handles vs. what this module builds directly" (cross-checked against the table in the V2-E report). Add "option to extend thread_system to handle more" (moving I/O multiplexing or serial executors into thread_system) to the options in ADR-009, comparing only to the extent supported by research (R3). Where evidence is absent, mark "not in research" and point to a verification task. The main session updates the D9 wording in `scope.md`.

### J3. Placement of OS Randomness Calls (V2-B-03, V2-D-07)

The security control takes precedence. OS CSPRNG calls (`getrandom`, `arc4random_buf`, `BCryptGenRandom`) reside in a single `crypto_random` implementation file only (SC-49, SC-63, `TST-BLD-15`). Do not place them in the production build's `sys_api` function table, and do not leave them as function pointers replaceable at runtime. Failure injection (`TST-FLT-13`) uses a seam that exists only in test builds: substituting a test-only translation unit at link time, while artifact checks (`TST-BLD-16` series) verify that the symbol is absent from production and installed artifacts. The core design removes randomness calls from the `sys_api` table in ADR-011 item 1 and `runtime-architecture.md` §8 and documents this approach. The TLS design (ADR-027 §3-1, ADR-024 §2-1, §19.2), test plan, and security plan align accordingly. The earlier main-session instruction (R-25) is superseded by this ruling.

### J4. Error Values for Randomness Failure (V2-B-01, V2-B-02)

The owning document is ADR-048. ADR-048 documents synchronous returns and asynchronous error notifications separately as follows:
- The `error_kind` for `crypto_random` failure is `internal_error` regardless of path. Do not use the new constant `secure_transport_unavailable`. That constant covers only three cases: keylog environment, OpenSSL version mismatch, and OpenSSL's own RNG initialization failure.
- Synchronous paths (before connection start, send calls) return a synchronous `Result`.
- Asynchronous paths (masking keys for control frames generated internally by the runtime) emit one error notification and one close notification. The value is `crypto_random_failed` in category `network.websocket`, with `error_kind` set to `internal_error`. Every value in a category must map to an `error_kind`.
- Do not place a same-named value in `network.tls` (TLS-layer randomness is handled by OpenSSL).
ADR-022 item 7, `ASM-33`, TLS design §4.6 & §8.5, ADR-024, ADR-027, and tests `TST-UNIT-22` & `TST-FLT-13` follow this ruling.

### J5. Policy Values Unsupported by a Transport (V2-B-05)

The owning document is ADR-048. Use `operation_not_supported` (when the value itself is valid but unsupported by this transport). When the value itself is invalid, use `invalid_argument`. TLS design §4.6 follows this ruling.

### J6. Error Category Names (V2-B-04)

`kcenon.network` is incorrect. The correct names are `network.runtime`, `network.tls`, `network.http1`, and `network.websocket`. Requirements Appendix B and the migration plan must be corrected.

### J7. Decision Points (V2-B-06, V2-B-07, V2-E-02)

The owning document is ADR-025. The roadmap and WBS follow ADR-025's triggers and default conclusions. Unblock archiving the legacy repository (`WBS-6.15`) from the QUIC prototype: once it is confirmed that there are no QUIC deployments, J-3 closes with its default conclusion and does not block archiving. Where wording between ADR-025 and `migration.md` §5.3 differs, the ADR-025 owner clarifies the ADR and the migration plan follows.

### J8. Reconnection (V2-A-01)

The verifier cited the consumer source (`websocket_transport.cpp:327-465`). The API design owner must read that source directly in the reference copy and make a determination. If the verifier is right: treat a client that has emitted a close notification as "stopped" so that calling `start` again initiates a new connection, and update the scope of `ASM-24` and `PV-43` as well as the "not in research" statement in ADR-043. Silent no-op success is not permitted.

### J9. Name-Resolution Worker Exhaustion (V2-D-01)

Register this as a threat (either revising the residual risk of `TH-12` or adding a new threat). Any portion that cannot be mitigated by controls must be elevated to an accepted risk or an unmitigated threat. The core design must document whether additional mitigations exist beyond worker count, queue limit, and resolver injection (whether a dedicated name-resolution pool is already separated, and observability when workers are blocked). Notify the main session before introducing any new mechanism.

### J10. Traceability Script Rules (V2-C-02, V2-C-03)

Tighten the script. Count "out of scope", "deferred", and "pre-decision" rows separately from "decided" in the summary line (e.g., "Decisions: satisfied N, deferred N, out of scope N, blank N"). Separately count requirements filled only by scope rows. Count enabled tests not assigned to any CI matrix cell as "unexecuted tests" and emit a warning (V2-C-01). Parse task IDs inside exit-criteria prose as dependencies and check for cycles (V2-E-01). Worse numbers are expected; report the post-fix numbers as-is.

### J11. Independence of Design Review and ADR Status (V2-E-12)

All ADRs remain "Proposed". Adoption criteria must include "review by a reviewer other than the author" and "passing linked preliminary verifications" (adoption process in roadmap and conventions). Record this in the risk register.

### J12. Decision Column for Procedural Requirements (V2-C-02)

Requirements demanding release or migration procedures, such as `REQ-MIG-08` and `REQ-MIG-09`, cannot be satisfied by design decisions. Write "Procedural requirement" in the decision column and do not count them as blank cells (exception added to §7 of conventions). The requirements document marks them as procedural requirements, and the traceability script reads that marker to count them separately. Tests (inspections) and tasks must still exist.
