---
doc_id: "NET-API-006"
doc_title: "Round 2 Verification Disposition Record: `api-migration.md` (Owner: req-api)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "API"
---

# Round 2 Verification Disposition Record: `api-migration.md` (Owner: req-api)

Date: 2026-12-06. Baseline: `rulings.md`. Target: findings across the five reports pointing to `api-migration.md` (domains `API`, `MIG`, Appendices A & B, `ASM-20`–`ASM-39`) as a location or recommendation, plus Rulings J1, J4, J6, J8.

Search method: Searched the five reports for `req_api_migration`, `REQ-API`, `REQ-MIG`, `ASM-2x`, `ASM-3x`, and "Appendix B" (and its Korean equivalent), and read the full text of matching findings. Source texts were re-verified in ADR-003 Clause 1, ADR-042, ADR-048 Clauses 1–2, and this document.

## 1. Disposition Table

| Finding | Disposition | Location Modified | Description |
|---|---|---|---|
| V2-A-01 (Major, Ruling J8) | Applied | `ASM-24`, `REQ-API-30` verification, Appendix C-04/B-9/B-10, Revision History | Initially Partially Applied (added reconnection path (2) to `ASM-24` and only "silent no-op success is a failure" to `REQ-API-30`). Later, the API Design owner directly read the consumer source, confirmed the reviewer was right, and published ADR-042 Clause 2 Revision 1 (`start` on a finished client starts a new connection) and ADR-043 Revision 4 (first notification of the new connection follows the previous close notification). Updated `REQ-API-30` verification to include starting a new connection and notification ordering, narrowed `ASM-24` (2) to an assumption asking only about `784f226` behavior, and updated C-04 to complete the requirements share. |
| V2-B-02 (Major, Ruling J4) | Applied | `ASM-33`, Revision History | Fixed the targets of the fifth constant `secure_transport_unavailable` to key-logging environment, OpenSSL version mismatch, and OpenSSL internal PRNG initialization failure. Documented that `crypto_random` failure maps to `internal_error` regardless of path (verified in ADR-048 Clause 1 Revision 3). The matching sentence at `index.md:590` is updated during index generation. |
| V2-B-04 (Major, Ruling J6) | Applied | Appendix B C-06, Revision History | Updated category names to `network.runtime`, `network.tls`, `network.http1`, `network.websocket` (provisional) and `error_kind` (verified in ADR-048 Clause 1). `migration.md` 6.2 C-06 handed off. |
| V2-B-17 (Minor) | Applied, Partially Handed Off | `REQ-API-36` requirement statement, Revision History | Broadened the prohibition scope for execution context destruction to "non-user threads (internal threads, caller-driven driver threads, and execution context threads)", matching ADR-003 Clause 1 Ruling (B). `scope.md` D11 wording handed off to the main session. |
| V2-C-05 (Major) | Partially Applied, Handed Off | `REQ-API-26` verification, Revision History | This requirement's verification had the same weakness of not forcing an in-flight callback. Added a test that holds a receive callback with a latch, calls `stop()`, and fails if `stop()` returns before the latch is released. Test items (`TST-INT-11`, `TST-SIM-13`) and Section 3.4 cross-check handed off to the Test Plan. |
| V2-C-16 (Minor) | Handed Off | - | The verification row for `REQ-API-19` ("process memory growth") is decidable and needs no edit. What is missing is the pass criterion in `TST-SIM-08`, so handed off to the Test Plan. |
| V2-C-02 (Major) | Handed Off | - | Belongs to the traceability script and `api-compatibility.md` Section 20. Opinion from this document: `REQ-MIG-08` (known defects list) and `REQ-MIG-09` (changelog) are release-process requirements that do not require a design decision (judgment). Whether to list them as exceptions in Conventions Section 7 is up to the main session. |
| V2-B-12 (Minor) | Handed Off | - | "Through C-17" at `test-plan.md:588` is a Test Plan sentence. Appendix B currently has 57 rows (56 effective) through C-33. |
| V2-B-14 (Minor) | Handed Off | - | Owned by `api-compatibility.md` Section 11. This document's B-9 ("follows B-22") and B-10 ("N/A (compatibility path)") already align with the ruling's direction. Once `api-compatibility.md` adds a merged B-9 row, B-9's description here will be aligned. |
| V2-B-15 (Minor) | N/A | - | This document uses four classifications and already marks B-23 with "(visible only in logs)", matching the recommendation. The file to fix is `migration.md`. |
| V2-B-25 (Minor) | Handed Off | - | Fix `REQ-API-9` at `runtime-architecture.md:715` to `REQ-API-09`. The definition in `api-migration.md` is correct. |
| V2-D-09 (Major) | Handed Off | - | Belongs to the Threat Model. `REQ-API-27`, `REQ-API-33`, and `REQ-API-37` in this document can be linked as controls for the "stop/reentrancy inside callback" threat. |
| Ruling J1 | N/A | - | This document contains no mentions of D9, D10, or D11 (0 search hits). |

## 2. Counts

- Findings processed: 12 (Ruling J1 is a ruling, not a finding, so counted separately).
  - Applied: 4 (V2-A-01 changed from Partially Applied after the design decision, V2-B-02, V2-B-04, V2-B-17 with partial hand-off).
  - Partially Applied: 1 (V2-C-05).
  - Handed Off: 6 (V2-C-16, V2-C-02, V2-B-12, V2-B-14, V2-B-25, V2-D-09).
  - N/A: 1 (V2-B-15).
- Rejections: 0. Re-verified the facts of all five substantive findings (V2-B-02, 04, 17, V2-A-01, V2-C-05) against the source texts, and all were accurate.
- No new requirements added. Totals remain 41 Mandatory, 12 Recommended, 1 Optional.

## 3. Remaining Items

- None. V2-A-01 was fully applied to match ADR-042 Revision 1. The consumer source was registered as `R4-C108`, which `ASM-24` now cites.
