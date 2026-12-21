---
doc_id: "NET-QUAL-009"
doc_title: "Second Cross-Verification Disposition Log: `testability-build.md` (req-test)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "QUAL"
---

# Second Cross-Verification Disposition Log: `testability-build.md` (req-test)

Written: 2026-12-06. Basis: `rulings.md` Section 1 disposition rules and Section 2 rulings.

Located all findings across the five reports referencing this document (`REQ-TST`, `REQ-BLD`, `REQ-OBS`, `ASM-60`–`79`, and sections of this document). There are 12 findings in total and 0 rejections.

| Finding | Disposition | Location Modified | Description |
|---------|-------------|-------------------|-------------|
| V2-D-07 | Applied | `REQ-TST-09`, Section 5.2 | Revised the requirement to "exist only in test builds, and their symbols and definitions must be absent from production and installed artifacts" and promoted it to Mandatory (`R2-C108`, predictable keys, Ruling J3). Added 0-symbol verification and test-build control checks. Handed off: threat registration and `SC-63` wording to the security plan; RNG call placement to `ADR-011` (J3). |
| V2-D-08 | Handed off | Section 5.2 | Control linkage for the `R2-C108` row is owned by the security plan (Threat Model Section 4). The candidate control on this document's side is `REQ-TST-09` inspection. |
| V2-D-03 | Handed off | - | Build-type allowlist and artifact symbol inspection for key logging fall under `REQ-TLS-32`, `SC-61`, and `ADR-027`. Requirements in this document are not evaluated by build-type names. |
| V2-D-10 | Handed off | Section 5.2 | The list of checks omitted in Release builds and associated AR belong to the security plan; loop-thread membership checks belong to `ADR-011` and `ADR-007`. Section 5.2 records only this document's corresponding requirement (`REQ-BLD-09`). |
| V2-D-18 | Partially applied | `REQ-BLD-07`, Section 5.2 | Marked MSVC artifact inspection as "Verification needed" and specified evaluation via command-based inspection. Reproducible builds are already covered in Section 5.4 item 6. Handed off: AR registration for the three items to the security plan; G-8 automation to the detailed plan. |
| V2-A-04 | Partially applied | Section 5.3 | Recorded that the `thread_base` global logger path lacks a research claim and deferred handling until follow-up research completes. Handed off: judgment wording in the `ADR-009` satisfaction table and re-reading scope of `PV-09` to architecture; adding the claim to research (`R3`). |
| V2-C-08 | Partially applied | `REQ-BLD-02` | Specified the target platforms for blocking sanitizers: Linux and macOS. Windows ASan is not required as a gate (`R9-C02`, `R9-C06`, judgment). Handed off: Windows verification means for `REQ-RT-12` to runtime requirements; `TST-FLT-08` cases and "W · A" notation to the test plan. |
| V2-C-16 | Applied | `REQ-TST-07` | Added writable data section symbol inspection and control demonstration to the part covered by this document (no global state judgment). Tooling is marked verification needed. Handed off: the remaining six requirements to their respective documents, and the control table to test plan Section 2.2. |
| V2-C-21 | Partially applied | `REQ-BLD-07` | Handled the MSVC portion jointly with `V2-D-18`. Handed off: adding `SC-71` to the Section 3.6 "partially covered" list and test items for `REQ-BLD-05` and `-09` to the test plan. The verification lines of these requirements already state their criteria. |
| V2-E-09 | Partially applied | Section 5.1 | Recorded options and judgment ((b) rewrite recommended) for the asio test peer. Handed off: decision task (Phase 0), `ADR-012` instrumentation/trace-hook/adapter implementation tasks, and the legacy-repository build retention task to the detailed plan; `TST-BLD-01` test target scope to the test plan. |
| V2-E-10 | Partially applied | Section 5.1, Section 5.4 item 9 | Recorded the need for baseline measurement/comparison tasks and a regression tolerance threshold, and elevated the tolerance threshold to a user decision. Handed off: Phase 0 and 5 tasks to the detailed plan. |
| V2-E-17 | Partially applied | `ASM-70`, Section 5.4 item 2 | Specified the acceptance criterion as "estimated monthly cost at or below the cap set by the user." Although the recommendation suggested setting a provisional value, the cap is a budget decision rather than a value determinable by measurement, so it was elevated to a user decision. Handed off: adding `ASM-71` to the completion criteria of `WBS-0.10` to the detailed plan. |

## Level Changes

- `REQ-TST-09`: Recommended -> Mandatory. Consequently, Mandatory `TST` requirements increase from 8 -> 9 and Recommended decrease from 10 -> 9, while the total requirement count remains 52. This must be reflected in the `index.md` index and count table (handed off) and in the traceability matrix. Because it is now Mandatory, a decision (`ADR-011`, J3), test (artifact symbol inspection paired with `TST-FLT-13`), and task must appear in the traceability matrix.

## Traceability Script

- Ran `python3 -I tools/build_trace.py` per disposition rule 7. Output: 206 mandatory requirements; 0 empty cells each for decisions, tests, and tasks.
- However, this count does not yet include the level change above. The script reads requirement levels from the `index.md` index, which has not yet been updated (`REQ-TST-09` still appears as "Recommended", and `REQ-OBS-09` has an empty level cell). Because `tools/build_req_index.py` modifies another owner's document, it was not run.
- Once the index is updated, `REQ-TST-09` will enter as Mandatory, introducing 1 empty test cell and 1 empty task cell. Currently the traceability row lacks a test and task, and `TST-FLT-13` states "no target mandatory requirement". Target documents for handoff are the test plan (link the artifact symbol inspection item to `REQ-TST-09`) and the detailed plan (task).
