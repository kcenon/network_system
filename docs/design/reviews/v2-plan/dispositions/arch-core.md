---
doc_id: "NET-ARCH-039"
doc_title: "Second-Pass Cross-Verification Disposition Log: Core Design (`arch-core`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# Second-Pass Cross-Verification Disposition Log: Core Design (`arch-core`)

Authored: 2026-12-06. Target documents: `plan/architecture/runtime-architecture.md`, `plan/architecture/adr/ADR-001`–`ADR-012`. Rulings and rules: `rulings.md`.

Each finding was evaluated by re-reading the design document source and cited research sources rather than the review report's summary alone. Revisions produced by this disposition are "Rev 5" of `runtime-architecture.md` and `ADR-002`, `005`, `008`, `009`, `011`.

## 1. Disposition Table

| Finding | Disposition | Modified locations | One-line summary |
|---|---|---|---|
| V2-E-03 (J2) | Incorporated | ADR-009 new section after Context ("What `thread_system` Owns vs. What This Module Builds Directly"), Option (f), Judgment below §2 table, Satisfaction table D9 row, Cost of Reversal; `runtime-architecture.md` §7 preamble | Stated `thread_system`'s share as two items (thread vessel and blocking work pool) and tabulated the twelve items built directly. Cross-checked against V2-E §1.2 table to verify matching rows. Fixed "only the cross-thread work channel belongs to core" and "not narrowing the project premise." Compared Option (f) upstream extension solely from existing research evidence (`R3-C98`, `C45`, `C49`, `C57`), marking design, acceptance, and impact as "not in research" and handing off to D9 briefing |
| V2-E-04 | Incorporated | ADR-009 §4, Consequence 3, Conditions for Re-evaluation (`ASM-17` false path), Pre-Verification `PV-09` re-read | Corrected `ASM-17` false path from Option (c) to Option (e) (the resolution pool also goes through `thread_context`, so (c) does not hold). Documented that `thread_context` default-arg paths on pool/worker construction and `thread_pool_builder` are not used, and added them to Consequence 3 checks and `PV-09`. Kept `ASM-17` open until a research claim is promoted (V2-E's source check is not a research claim) |
| V2-A-03 | Incorporated | ADR-009 §2 table (cancellation token row), §3-4; `runtime-architecture.md` §7 table | Source check: §2 table said "passes the connection's token to the work," leaving a path for users to call `register_callback` (`R3-C43`: callbacks run on the thread calling `cancel()`). Pass only a read-only view exposing `is_cancelled()` to user work, keeping the token inside the runtime |
| V2-A-04 | Incorporated | ADR-009 §4, Satisfaction table `X-01` row, `PV-09` re-read | Documented the judgment that the default configuration does not hit `thread_base`'s global logger path (`do_work` always succeeds, `catch (...)`, no `after_stop` override) and added its check to `PV-09`. Handed off adding a research claim |
| V2-A-07 | Incorporated | ADR-005 Context | Narrowed "serialization exists only in plaintext TCP" to "posting operation initiation onto the socket executor exists only in plaintext TCP; no queue serializes writes one at a time anywhere" |
| V2-A-12 | Partially incorporated | ADR-009 Context, ADR-002 Context | Attached "judged by grepping" caveat to `R1-C92` citations. Handed off ADR-041 side |
| V2-B-03, V2-D-07 (J3) | Incorporated | ADR-011 §1, §5, Revision History; `runtime-architecture.md` §8 table | Removed OS random calls from the `sys_api` table and placed them in a single `crypto_random` file. Fault injection swaps a translation unit at link time in test builds. Documented that `sys_api` is a per-instance constant table rather than a global pointer (`V2-D-07` note on "runtime-mutable pointers"). Reverted Rev 4's `R-25` change |
| V2-B-25 | Incorporated | `runtime-architecture.md` §15.2 item 14 | Fixed `REQ-API-9` to `REQ-API-09` |
| V2-C-26 | Incorporated | `runtime-architecture.md` §13 `PV-14` (3) and decision-changing outcomes | Forced cycle formation via a test hook, evaluate only runs where instrumentation confirms cycle formation, and record the count of unformed runs separately |
| V2-D-01 (J9) | Partially incorporated | ADR-008 §5 | Documented the worker-exhaustion path, existing mitigations (worker count, queue cap, resolver injection, pending-resolution count visibility), and missing mitigations (no dedicated resolver pool: shared with offloading in default config; no elapsed-time instrumentation; no per-name cap). Built no new mechanism (notified Main session). Added after Main session ruling: adopted in-flight resolution count and max elapsed time instrumentation in ADR-008 §5 and ADR-012 §3 (Rev 5), backed by `REQ-OBS-10` (newly added by Requirements). Dedicated resolver pool and per-name cap remain "candidate, not adopted" with limitations and deciding measurements recorded. Handed off threat registration |
| V2-D-09 (core share) | Incorporated (location log) | §2 of this document | Consolidated design locations for SIGPIPE, close-on-exec, and fork in §2. No design change |
| V2-D-10 | Partially incorporated | `runtime-architecture.md` end of §8 | Listed the checks dropped in Release builds (loop-affinity assertions, reap-list assertions, F1 debug assertions). Handed off whether to enable in Release and cost measurement |
| V2-E-08 | Partially incorporated | `runtime-architecture.md` §13 `PV-01` decision-changing outcomes | Tabulated fallback paths per outcome (revisit Option (a) / escalate Option (e) to user / research item). ADR-001's Pre-Verification section already stated them. `PV-13` already has per-outcome paths. Handed off rework effort and `roadmap` §6.2 column |
| V2-E-23 | Partially incorporated | ADR-009 "Changes Needed in `thread_system`" preamble | Kept identifiers unchanged (Rule 4) and noted that `U1`–`U7` are local names within this ADR, distinct from security decisions `U-1`–`U-11`. Handed off namespace convention |
| J1 check | Incorporated | ADR-009 Context, Satisfaction table D9 row; `runtime-architecture.md` §7 preamble | Marked D9 as "Recommendation (pending user confirmation)." No occurrences of D10 or D11 written as "decided" exist in my documents (`grep` verified) |
| V2-C-17 | Handed off | Test Plan (`TST-INT-15`) | Not a rejection. Info design provides for "fixed constants": per-env resolver/offload pool worker count (ADR-008 §2 config value, provisional default 2), reaper threads max 1 (ADR-009 §3-10), loop threads configurable. Test Plan writes the formula from these |
| V2-B-17 | Handed off | Requirements (`REQ-API-36`), Scope D11 | ADR-009 already covers "any non-user thread" and caller-driven threads (ADR-003 §1 Judgments (B), (C)). The narrower documents need the fix |
| V2-E-12 | Handed off | Roadmap Risk Register | Risks related to ADR-009 (re-running `PV-09` when `thread_system` version changes) belong to the Risk Register |
| V2-E-09 | Handed off | WBS | Implementation items for ADR-012 §§3–4 (instrumentation and trace hooks) |
| V2-C-06 | Handed off | Test Plan | `REQ-RT-15` pool-path test. Design is in ADR-009 §5 (`catch (...)`) |
| V2-C-03 (J10) | Incorporated | `runtime-architecture.md` §11.1, ADR-001 Satisfaction table | Under stricter traceability rules, resolved the 6 "Scope-row only" requirements owned by this document (`REQ-IO-06`, `10`, `11`, `12`, `13`, `16`) by splitting rows and fixing verdict wording (`REQ-IO-13` "attached" → "Satisfied"). Decisions did not change. Kept `REQ-API-26` as an actual tension of ADR-003 (inner thread) |
| V2-D-04 (`REQ-SEC-12`, handed off from TLS Design) | Incorporated | ADR-007 §8 and Satisfaction table, ADR-006 §7-1 (new) and Satisfaction table, `runtime-architecture.md` §9.2 | In public config paths (including `runtime_options`), 0 and negative values are construction errors rather than disabled; disabled is a named value converted to an internal representation at a single validation function. Among runtime options, only deadline used 0 for disabled. Runtime values without a disabled mode also treat 0 as a construction error (Judgment). Handed off "0 (disabled)" in `REQ-TMR-06` verification text to Requirements |
| V2-D-02 (`K-12`, API Design request) | Incorporated | ADR-009 §3-10 instrumentation, §3-6 F1 diagnostics, ADR-012 §3 | Added cumulative count of releases placed on the reap list to the snapshot. F3 diagnostics had wording while F1 did not, so added F1 diagnostic items |
| Security Plan `R-18` (`TH-59`, `V2-D-09` log injection) | Incorporated | ADR-012 §6, ADR-009 §5 | Addresses are formatted solely from binary values into numeric notation; string fields (hostname, exception `what()`, OS/resolver error text) pass through a single text-field type enforcing a length cap (provisional 256 bytes) and control-character replacement. Handed off using the same rule for TLS debug cert subject/SAN and compatibility-layer logs |
| `REQ-API-26` strict empty cell (Main session request) | Incorporated | ADR-003 Satisfaction table and §2 table | Requirement wording was already split into outer (`REQ-API-26`) and inner (`REQ-API-27`), making the tension row stale. Split into separate "Satisfied" rows per requirement and documented the completion-check path for inner `stop()`. Handed off inner `stop()` return value to API Design (ADR-049) |
| `PV-06` fallback paths (Detailed Plan note) | Incorporated | ADR-011 Pre-Verification, `runtime-architecture.md` §13 | Added fallback paths for failures of each of the four checks. Initially only (4) had one |
| Re-check `v2-recheck-de.md` (ADR-009 (d), architecture `ASM-17`) | Incorporated | ADR-009 Option (d), `runtime-architecture.md` §12.2 `ASM-17` row, §13 `PV-09` row | Aligned (d)'s "satisfies the project premise" with the D9 Tension. Changed `ASM-17` false path from (c) to (e) (fixed both §13 and §12.2 where the same sentence appeared) |
| V2-E-19 | Handed off | Respective documents | My documents do not state an ADR count |

For findings pointing to my documents as locations or recommendations whose edits belong in other documents (`V2-A-02`, `A-06`, `A-08`, `A-11`, `B-01`, `B-02`, `B-05`, `B-08`, `B-10`, `B-18`, `B-19`, `C-03`, `C-09`, `C-15`, `D-19`, `E-26`), verified the source text and confirmed no changes are needed here. They appear in each owning role's disposition log.

## 2. `V2-D-09`: Locations Within Core Design

Consolidated so Security Plan can reference them directly.

| Item | Design location | Requirements, Assumptions, Pre-Verification |
|------|-----------------|--------------------------------------------|
| SIGPIPE | `runtime-architecture.md` §2.1 diagram (platform socket layer), §5.2 (adopted handles: suppress SIGPIPE on calling thread), §5.4 write errors, §6.3 table SIGPIPE row (Linux `MSG_NOSIGNAL` per send, macOS `SO_NOSIGPIPE` per socket, never alters process-wide signal disposition) | `REQ-IO-10`, `ASM-05` |
| close-on-exec | `runtime-architecture.md` §2.1 diagram, §5.2 (adopted handles), §6.3 table accept row (`accept4(SOCK_CLOEXEC)`, macOS `accept`+`fcntl`) and close-on-exec race row (race remains on macOS, documented). ADR-001 §6 (`eventfd(EFD_CLOEXEC)`). Windows socket inheritance prevention | `REQ-IO-06`, `REQ-IO-07`, `ASM-12`, `ASM-15`, `PV-07`, `PV-08` |
| fork | `runtime-architecture.md` §6.3 table fork row, §15.2 item 15 (unsupported usage, documented publicly) | `REQ-IO-29` |
| Stop/destruction inside callback (reentrancy) | ADR-003 §1 Judgments (A)–(D), §2 table. ADR-009 §3-6 (F1), §3-10 (F3) | `REQ-API-36` |
| Log injection | Core uses only the injected logger (ADR-012). Content sanitization belongs to Security Plan and ADR-012 | `REQ-OBS-01` |

## 3. Handoffs to Other Documents

- Research: promote `thread_context` explicit constructor (`V2-E-04`), `thread_pool`/`thread_worker` default arguments and `thread_pool_builder` path (`V2-E-04`), and `thread_base` global logger path (`V2-A-04`) to R3 claims. Once promoted, close `ASM-17`.
- Main session (`scope` D9 briefing): ownership table and Option (f) from ADR-009 (J2). All three J9 candidates were incorporated per ruling (instrumentation adopted, other two candidates).
- Requirements: the new instrumentation items (ADR-012 §3 snapshot) were backed by Requirements as `REQ-OBS-10` and linked in the ADR-008 and ADR-012 satisfaction tables.
- Detailed Plan: whether measurements for the two J9 candidates are Pre-Verification or operational instrumentation.
- Security Plan: register worker-exhaustion threat and residual risk (uncancellable in-flight resolution) as Accepted Risk or unmitigated threat (J9; ADR-008 §5 records paths, mitigations, and candidate limitations). `V2-D-09` locations (§2). Whether to accept `V2-D-10` checks dropped in Release.
- Test Plan: fixed constants from `V2-C-17` (§1); cycle-formation hook from `V2-C-26` as a test-support target item; RNG test translation unit for `TST-FLT-13` and `TST-BLD-16` series (J3); `V2-C-06`.
- TLS Design: aligning ADR-027 §3-1, ADR-024 §2-1, and §19.2 per J3.
- Roadmap: `V2-E-08` rework effort, `V2-E-12` risks, `V2-E-23` namespace conventions.
- Requirements & Scope: `V2-B-17` (broaden `REQ-API-36` and D11 wording). Update `REQ-TMR-06` verification from "when deadline is set to 0 (disabled)" to "when a named disabled value is chosen" (conflicts with `REQ-SEC-12`).
- API Design: whether the compatibility layer translates 0 (meaning unlimited) in legacy configs to disabled or to default (ADR-007 §8). Test Plan: 0/negative construction-error tests per config path (ADR-006 §7-1 table).

## 4. Counts

- Findings handled: 21 (excluding the J1 check row; the J3 row bundles two findings). 10 Incorporated, 5 Partially Incorporated, 6 Handed Off, 0 Rejected.
- Traceability script (`python3 -I tools/build_trace.py`) result: 0 empty decision/test/WBS cells across 206 Mandatory requirements; 0 empty WBS cells and 0 mismatches across 44 Pre-Verifications.
