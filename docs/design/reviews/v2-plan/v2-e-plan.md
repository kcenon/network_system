---
doc_id: "NET-GUID-079"
doc_title: "V2-E Plan Verification: Request Fulfillment and Executability"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# V2-E Plan Verification: Request Fulfillment and Executability

> Verifier: v2-e (independent verification). Did not participate in authoring this document bundle. Modified none of the plan documents.
> Baseline date: 2026-12-06. Evaluation criteria are the user's original request and `meta/plan-conventions.md`.

## 0. Verification Scope

### 0.1 What Was Done

- Read in full: `meta/plan-conventions.md`, `plan/charter/scope.md`, `plan/execution/roadmap.md`, `wbs.md` (all 198 rows), `risks.md` (all 70 entries), `plan/architecture/adr/ADR-009`, `ADR-025`.
- Read relevant sections: `migration.md` §§4, 5, 6.3, 10, 11; `runtime-architecture.md` §§2–4; `api-compatibility.md` §4; Decision sections of `ADR-010` and `ADR-012`; `index.md` assumption index (77 entries); `testability-build.md` §5; `TST-PERF-*`, `TST-BLD-01`, `TST-API-06` in `test-items.md`; `traceability.md` §§0–1; `R3` §2.A items `R3-C45`, `C49`, `C55`, `C57`, `C59`, `C61`, `C98`, `C100`.
- Scripted checks (`python3 -I`, `$TMPDIR/v2e/`):
  - Extracted all 198 work items from the `wbs.md` tables and checked the Predecessors column for broken references, self-references, and cycles. **0 broken references, 0 cycles, 0 duplicate IDs.**
  - Re-summed per-phase effort totals and "no basis" counts. They **match** the `roadmap` §10 table (total 187.5–462.9, no basis 76).
  - Re-computed longest paths from the Predecessors column: 38.8–88.9 through `WBS-5.16`, and 45.5–106.3 through `WBS-6.15`, **matching** `roadmap` §11.
  - Extracted 27 work items that are not a predecessor of any other item (no successors) (V2-E-06).
  - Inserted "second record" dependencies stated in exit criteria as predecessor edges and re-ran cycle detection (V2-E-01).
  - Mapped each of the 31 ADRs to whether a Phase 1+ implementation work item lists it in "Related Identifiers" or "Description" (V2-E-09).
  - Checked whether all 77 assumptions appear at least once in `wbs.md`, and whether all 44 PVs appear in work items (0 missing in both).
  - Verified that the 8 input hashes in `traceability.md` §0 match the first 12 characters of the sha256 digests of the current files (all match; the traceability matrix is up to date).
- `thread_system` primary source (`/Users/raphael/Sources/thread_system`): used only read-only commands `git show b06b66df:<path>`, `git ls-tree`, `git log`, and `git merge-base --is-ancestor`. Executed no state-mutating commands. Files read: `include/kcenon/thread/interfaces/thread_context.h`, `include/kcenon/thread/core/thread_pool.h`, `include/kcenon/thread/adapters/common_executor_adapter.h`, `src/impl/thread_pool/thread_pool.cpp` (partial), plus a search for `thread_context()` default arguments across headers and `src/`.
- Sampling: read all 198 exit criteria to check verifiability (the request required at least 30). Sampled 22 assumption/PV verification work items (16 assumptions, 6 PVs).

### 0.2 What Was Not Done

- Did not read the bodies of research documents R1, R2, R4–R10, first-pass verification (`reviews/v1-research/`), the 4 requirements domain documents, `tls-and-protocols.md`, `test-plan.md`, `security-plan.md`, or `threat-model.md` outside the sections listed above. Whether claims inside them match their underlying evidence is outside this report's verdict.
- For 29 of the 31 ADRs (all except ADR-009 and ADR-025), only skimmed the Decision sections. Did not audit whether option comparisons in each ADR are fair.
- Did not open scratchpad clones of `network_system` (`784f226`) or downstream consumer repositories. Judgments about consumer usage rely on descriptions in `api-compatibility.md`, `ADR-025`, and `migration.md`.
- Only read `b06b66df` for `thread_system`. Did not fetch the latest remote `develop` (no `fetch` performed). Local `develop` is at `8cbb9460`.
- Did not run `tools/build_trace.py` (since it rewrites the traceability matrix). Substituted hash comparison instead.

## 1. Verdict Against the Original Request

### 1.1 (a) Is `asio` Dependency Zero?

- Design: none of the four targets—runtime core, OS backend, integration, and test support—contain `asio` (`runtime-architecture.md` §2.2). Paths where consumers previously passed an `asio` socket are replaced by OS socket adoption (`api-compatibility.md` §4.3, ADR-047).
- Enforcing checks: `TST-BLD-01` (0 `asio` includes/links in installed artifacts and the build graph), `TST-API-06` (0 occurrences of `asio` in public headers), `TST-BLD-02` (compiling installed headers in an environment without `asio`). `TST-BLD-01` is in the Phase 1 exit criteria (`roadmap` §2.2).
- What remains: legacy test peers (`tests/support/`) sit on top of `asio`, and "whether to keep `asio` as a test-only dependency" remains an open question (`testability-build.md:688`). No work item in `wbs.md` closes this question. It is also unspecified whether `TST-BLD-01` checks test targets (included in V2-E-09).
- Verdict: **Zero dependency holds in design and checks for production code and installed artifacts.** Test code remains undecided.

### 1.2 (b) What `thread_system` Owns vs. What This Module Builds Directly

Evidence: `ADR-009` Context, §2 table, §3; `runtime-architecture.md` §§2.1, 3, 4.1; `R3-C45` (no shared timer), `R3-C49` (no same-key serialization), `R3-C98` (no I/O multiplexing).

| Concurrency capability | Owner | What is used from `thread_system` | Notes |
|------------------------|-------|-----------------------------------|-------|
| Loop thread creation and join | `thread_system` | `thread_base`-derived worker; a vessel that runs one loop function once | No wakeup hook (`R3-C57`) → non-reusable, new object per loop (U1) |
| Name resolution (`getaddrinfo`) worker | `thread_system` | One `thread_pool`, default `job_queue` | Lazily created on first resolution |
| Offloading executor | `thread_system`, `common_system` | `thread_pool` + `IExecutor` adapter | Delayed execution (`execute_delayed`) not used |
| Cancellation notification for offloaded work | `thread_system` | Only `cancel`/`is_cancelled` of `cancellation_token` | Callback registration not used |
| Logging/monitoring context | `thread_system` | Explicit construction of `thread_context` | `ASM-17` |
| Event loop (iteration order, wait, wakeup) | **This module** | None | `eventfd`, `PostQueuedCompletionStatus`, `EVFILT_USER` directly |
| Cross-thread work channel (posting queue) | **This module** | None | Cannot wait simultaneously on `job_queue` and the OS backend |
| Per-connection serialization (`strand` equivalent) | **This module** | None | `R3-C49` |
| Timers and deadlines | **This module** | None | Per-loop binary heap (`R3-C45`) |
| Send queue, backpressure, watermarks | **This module** | None | `thread_system` backpressure queue not used |
| Cancellation of runtime-internal operations | **This module** | None | Operation object CAS (ADR-003 §8) |
| Stop gate, outstanding-work counter, stop-only pump | **This module** | None | ADR-003 |
| Callback dispatcher and exception isolation | **This module** | None | `catch (...)` |
| Slot table, generation tokens | **This module** | None | ADR-004 |
| Execution environment, link handle, in-use counter | **This module** | (Owns the `thread_system` components above internally) | ADR-009 §3 |
| Reap list, reaper thread, cycle detection (F3) | **This module** | Thread created via loop thread provider | Only when `PV-14` passes |
| Thread naming | **This module** | None (`R3-C59`) | U4 |

Assessment: **Usage of `thread_system` is not merely nominal, but the substance of "concurrency control" is built directly by this module.** `thread_system` owns two things: "a vessel to create and join threads" and "a pool to run blocking work." Synchronization, serialization, time, backpressure, cancellation, and stop semantics all live inside this module. The rationale is grounded in evidence: `thread_system` lacks I/O multiplexing, timers, and a serial executor (`R3-C98`, `R3-C45`, `R3-C49`). However, the plan itself notes that this usage "can be swapped to `std::thread` with a single seam implementation" (ADR-009 "Cost of Reversal: Low", `roadmap` end of §11). This means `thread_system` is a replaceable component. Since legacy `network_system` also ran loops as `thread_system` pool tasks (`R1-C91`, `R1-C92`, ADR-009 Context), `thread_system`'s share in the new design has not increased substantially over legacy. This point is not accurately reflected in the briefing material for user decision D9 (V2-E-03).

If upstream changes U1–U7 are not adopted: nothing breaks. The plan provides workarounds for every one (ADR-009 "Changes Needed in `thread_system`" table). However, each workaround shifts responsibility onto this module instead of `thread_system` (no U1 → worker cannot be reused; no U4 → manual thread naming; no U5 → `catch (...)` in every wrapper). Conversely, even if all of U1–U7 are accepted, none of the "This module" rows in the table above move into `thread_system`. There is only a single condition for re-evaluation if U1 lands: "revisit moving the cross-thread work channel to `thread_system`" (ADR-009 Condition for Re-evaluation 4).

If `PV-09` fails, even the loop-thread vessel falls back to `std::thread` (`roadmap` §6.2 `PV-09` row). If `ASM-17` is false, "the entire execution environment switches to a `std::thread` implementation" (`ADR-009:308`). In that case, `thread_system` usage approaches zero. However, `ASM-17` is in fact true (V2-E-04).

### 1.3 (c) Does "Replacing the Legacy `network_system`" Hold?

Items absent from the initial release (`api-compatibility.md` §§4.2–4.5, ADR-025):

| Absent item | Tier | Consumers using it (per plan narrative) |
|-------------|------|-----------------------------------------|
| HTTP/1.1 server (`http_facade::create_server`), HTTP/WebSocket compression, permessage-deflate | Pre-Decision (J-1) | Unconfirmed. `PV-42` checks the role of 1 `http_facade` site in `messaging_system` |
| HTTP/2, gRPC | Pre-Decision (J-2) | None |
| QUIC (classes, facade, `quic_session`) | Pre-Decision (J-3) | `file_trans_system`, default OFF (`ASM-30`) |
| DTLS | Pre-Decision (J-4) | None |
| h2c, reliable UDP | Excluded (S3) | None |
| Concrete classes (`messaging_server/client`, `secure_messaging_client`, `http_client`, `messaging_udp_client`, `unified_*`), `asio` socket constructors, `network_system::initialize`, global `namespace network_system` | Removed (S3) | `pacs_bridge`, `file_trans_system`, `pacs_system`, etc. Source modifications required |

Assessment: The plan defines "replacement" as **"replacing the scope actually used by consumers with source compatibility at the public interface level"** (D2, D5). Under that definition, it holds. Among investigated consumers, the only dependencies on pre-decision elements are one default-OFF path and one site whose role is unconfirmed. However, three issues weaken this definition:
1. Archiving the legacy repository (completion of replacement) can be deferred indefinitely via J-3 "Defer", with no decision point to break the deferral (V2-E-15).
2. The plan contains no performance comparison against the legacy module. The exit criteria for "replacement" have no performance-regression check (V2-E-10).
3. The WBS chain leading to archival conflicts with the plan's own default conclusion and blocks upon execution (V2-E-02).

### 1.4 (d) The Five Deliverables

| Request | Location | Use of foundational evidence |
|---------|----------|------------------------------|
| Foundational research | `research/` R1–R10, `reviews/v1-research/` | Claim ID system, 1st-pass cross-verification |
| What is needed | `plan/requirements/` (206 Mandatory, 81 Recommended/Optional, gaps) | Claim ID or "Judgment" per requirement |
| How it is architected | `plan/architecture/` 3 design docs, 31 ADRs | Claim IDs in Context of each ADR |
| Test configuration | `plan/test/` | Target `REQ` and controls per test item |
| Maintaining security | `plan/security/` 84 controls, threat model | Requirements, tests, and work items per control (0 empty cells in traceability matrix) |
| Detailed plan | `plan/execution/` roadmap, 198 WBS items, 70 risks, migration, traceability | Effort premises E1–E8 are all "Judgment" |

Assessment: All five (six) deliverables exist, and requirements, architecture, and controls are anchored to the foundational materials. The major portion not anchored to foundational materials is **effort and runtime core size**, which the plan explicitly acknowledges (`roadmap` §§9, 13).

## 2. Findings

Severities: Blocking (fails to fulfill the request or blocks execution when followed), Major (claims exceed their evidence, or work items/risks are missing), Minor (notation).

### V2-E-01 [Blocking] The Exit Criteria of `WBS-0.1` Create a Hidden Cycle

- Location: `plan/execution/wbs.md:19` (`WBS-0.1`), `:32` (`WBS-0.9`), `:72` (`WBS-0.32`)
- Source text: `WBS-0.1` exit criteria: "D9, D10, and D11 are re-confirmed after reviewing `PV-09`, `PV-14`, and `PV-41` results (second record)", Predecessors: "None". `WBS-0.9` Predecessors: "`WBS-0.1`".
- Why it is a defect: Because its exit criteria require PV results, `WBS-0.1` cannot finish until `WBS-0.32`, `0.37`, and `0.54` finish. Yet those PVs list `WBS-0.10 → WBS-0.9 → WBS-0.1` as predecessors. Script-verified paths: `0.32 → 0.10 → 0.9 → 0.1`, `0.37 → 0.26 → 0.24 → 0.10 → 0.9 → 0.1`, `0.54 → 0.32 → 0.10 → 0.9 → 0.1`. Executed literally per exit criteria, the repository (`WBS-0.9`) can never be created. Cycle checks inspecting only the Predecessors column (including the traceability script) miss this. `roadmap` §5.1 explains "ask twice" as a procedure, but the WBS collapsed it into one work item.
- Recommendation: Split `WBS-0.1` into "Initial Record" (Predecessors: None) and "D9/D10/D11 Secondary Confirmation" (Predecessors: `WBS-0.32`, `0.37`, `0.54`, `0.57`, `0.85`). Add the secondary confirmation work item as a predecessor to `WBS-0.5` and `WBS-0.8`. Split `WBS-0.2` the same way (U-3 after `PV-27`, U-8 after `PV-32`) (V2-E-05).

### V2-E-02 [Blocking] Archiving the Legacy Repository (`WBS-6.15`) Is Tied to J-3's Prototype Work and Trigger, Preventing Closure via the Plan's Own Default Conclusion

- Location: `wbs.md:307` (`WBS-6.15` Predecessors: `WBS-J1.2`, `WBS-J3.3`), `:323`–`:325` (`J3.1` trigger: "deployment exists with QUIC enabled", `J3.2` `PV-29` prototype, `J3.3` Predecessor: `J3.2`), `migration.md:176`
- Source text: `migration` §5.3 item 3: "If both are 'None', J-1 and J-3 have no consumer-side trigger. Once closed with the default conclusion (Exclude), the archival precondition is cleared." ADR-025 J-3: "If no deployment exists, (c) Exclude."
- Why it is a defect: In the WBS, the J-3 decision (`J3.3`) must go through the OpenSSL QUIC prototype (`J3.2`, 1.5–3 person-weeks, Predecessors: `WBS-1.20`, `WBS-2.9`), and `J3.2` sits behind `J3.1`, whose trigger is "a deployment exists with QUIC enabled." If no deployment exists, either (1) `J3.1`'s trigger never fires so `J3.3` never finishes and `WBS-6.15` is permanently blocked, or (2) an unused QUIC prototype must be built. Either outcome contradicts the migration plan's default conclusion. J-1 has the same structure (while `J1.1`'s trigger "after Phase 1 tests pass" holds, when the decision is "Exclude", `J1.4` is not a predecessor of `6.15`).
- Recommendation: Change `J3.3`'s predecessor to "`J3.1` (deployment survey)", and make `J3.2` a conditional work item executed only when "deployment exists." Change `J3.1`'s trigger to "always runs after `ASM-30` evaluation in `WBS-0.85`." Add `WBS-J1.4` and `WBS-J3.5` (consumer handling per decision) to `WBS-6.15`'s predecessors.

### V2-E-03 [Major] `thread_system`'s Share Is Overstated in Summaries of D9 and ADR-009

- Location: `plan/charter/scope.md:81` (D9), `plan/architecture/adr/adr-009-thread-system-integration-exceptions.md:124`, `:266`, `:292`, `plan/execution/roadmap.md:363`
- Source text: D9: "Only the cross-thread work channel does not use `thread_system`." ADR-009 Satisfaction table: "Project Premise (D9) | In the default configuration, loop threads, name resolution, offloading, cancellation token, and executor interface belong to `thread_system` and `common_system`. Only the cross-thread work channel belongs to core." `ADR-009:124`: "This is not narrowing the project premise, but …".
- Why it is a defect: As shown in the §1.2 table, what sits outside `thread_system` is not just one work channel. The event loop, connection serialization, timers, backpressure, internal cancellation, stop gate, and reaper all belong to this module. The phrasing "only" exceeds the evidence (`R3-C98`, `R3-C49`, `R3-C45` in line 11 of ADR-009 Context). Moreover, ADR-009 notes "Cost of Reversal: Low, a single seam implementation," showing that `thread_system` usage is at the level of a swappable component. The user needs to know this distinction when answering D9. Among options (a)–(e), there is no option to "add loops, timers, and a serial executor into `thread_system` (upstream extension)." The option closest to the request wording ("provide concurrency control using `thread_system`, etc.") was not compared. Judgment: that option is likely to be rejected because it is a major change adding I/O backends to `thread_system`, but the reason for rejection must be recorded (`plan-conventions` §4 "at least two options", §6 item 2).
- Recommendation: Revise D9 wording to "`thread_system` owns the thread vessel and blocking work pool; synchronization, serialization, timers, backpressure, cancellation, and stop are built directly by this module," and attach a table like §1.2 to the D9 decision briefing. Add option "(f) Extend `thread_system` upstream (timers, serial executor, wakeable worker)" to ADR-009's options with benefits, drawbacks, and rationale for rejection.

### V2-E-04 [Major] `ASM-17` Can Be Closed Today from Primary Source Yet Remains an Assumption, and Its False-Path Fallback Contradicts Itself Within the ADR

- Location: `ADR-009:202`, `:256`, `:308`, `:60`, `plan/requirements/index.md:572`, `research/r03-thread-system-common-system.md:130` (`R3-C61`)
- Source text: `ADR-009:202`: "Whether an explicit constructor exists is absent from the research (`R3-C61` records only the default constructor)." `ADR-009:308`: "If no explicit `thread_context` constructor exists (`ASM-17` false), switch the entire execution environment to a `std::thread` implementation (Option (c))."
- Verified fact (`git show b06b66df:include/kcenon/thread/interfaces/thread_context.h`): lines 51–60 define `explicit thread_context(std::shared_ptr<ILogger> logger, std::shared_ptr<IMonitor> monitoring = nullptr)`, directly below lines 45–48 cited by `R3-C61`. There is also `thread_context_builder` (line 310).
- Why it is a defect: (1) One of the three items that D9 and `RISK-01` call "assumptions relying solely on static reading" is immediately verified true from primary source. Under Convention §1 item 5, something that can be promoted to a research claim and closed was left open, making D9 look shakier than it is. (2) The false path is called "Option (c)", yet the definition of (c) (`ADR-009:60`) is "`thread_system` is used only for the name-resolution pool and offloading helper", while `:308` says "the entire execution environment on `std::thread`". The two sentences describe different paths. (3) Default argument `thread_context()` appears in three `thread_pool` constructors (`thread_pool.h:199`, `:212`, `:240`) and `thread_worker.h:81`, and `thread_pool_builder.cpp:190` resets to `context_ = thread_context();`. The "0 calls to default constructor" check in ADR-009 Consequence 3 is only meaningful if it explicitly covers these default-argument paths.
- Recommendation: Add a claim for `thread_context`'s explicit constructor to R3, run 1st-pass verification, and close `ASM-17` (one research-supplement work item like `WBS-0.64`–`0.74`). Align the path at `ADR-009:308` with (c). Add "not passing through default-argument paths in `thread_pool`, `thread_worker`, or builder" to the `PV-09` checklist.

### V2-E-05 [Major] Security Decisions U-1–U-11 and Open Questions Are Not Predecessors of Implementation Work Items

- Location: `roadmap.md:188`–`:198` (U table "When needed"), `wbs.md:20` (`WBS-0.2` Predecessors: "None"), `:186` (`2.3`), `:188` (`2.5`), `:189` (`2.6`), `:200` (`3.1`), `:26` (`0.8`), `:21` (`0.3`)
- Source text: `roadmap`: "U-1 FIPS | Before `WBS-2.6`, after `WBS-0.65`", "U-2 | Before `WBS-2.3`", "U-8 | Before `WBS-3.1`, after `PV-32` and `WBS-0.84`", Open Question "Completion notice per `send` (`ASM-10`) | Before `WBS-0.8`, after `PV-04`".
- Why it is a defect: Inspecting ancestor sets by script shows that `WBS-0.2` is not an ancestor of `WBS-2.3`, `2.5`, `2.6`, `3.1`, or `1.10`. The only work items listing `WBS-0.2` as a predecessor are `WBS-0.23` and `0.87`. `WBS-0.3`'s sole successor is `WBS-0.88`, and it is not an ancestor of `WBS-0.8`. Because `roadmap`'s "When needed" column is not enforced by WBS predecessor edges, following the WBS alone lets CSPRNG implementation start without the FIPS decision, or in-house HTTP parser implementation start without the U-8 decision. `WBS-0.2` having Predecessors "None" also contradicts its exit criterion "U-3 after `PV-27`." Furthermore, `roadmap` §2.4 says Phase 3 cores "need only the protocol portion of P-3 (`PV-32`, U-8, `WBS-0.7`)", yet `WBS-0.7` lists all TLS PVs (`WBS-0.39`–`0.52`) as predecessors, so Phase 3 cores cannot start until all TLS PVs finish. The claim in §3.2 that "Phase 3 cores run in parallel with Phases 1 and 2" contradicts the dependency structure.
- Recommendation: Create separate decision work items per U-n (or per bundle with the same "when needed") and add them as predecessors to the "when needed" work items in `roadmap` §5.2. Do the same for Open Questions. Split `WBS-0.7` into a TLS bundle and a Protocols bundle (ADR-024–026), or correct the Phase 3 parallelism claim.

### V2-E-06 [Major] Many Finalization/Verification Items Have No Successors, Allowing the First Release to Ship with Provisional Values and Unverified State

- Location: `wbs.md:52` (`0.19`), `:53` (`0.20`), `:54` (`0.21`), `:113` (`0.65`), `:114` (`0.66`), `:119` (`0.71`), `:121` (`0.73`), `:122` (`0.74`), `:130` (`0.75`), `:131` (`0.76`), `:138` (`0.83`), `:175` (`1.19`), `:251` (`5.16`)
- Source text: `WBS-0.19`: "A table exists ruling 'does not block' (`ASM-54`) for every provisional value." `WBS-5.16` Predecessors: `WBS-5.1`–`5.15`, `WBS-0.15`.
- Why it is a defect: Out of 27 work items with no successors, excluding terminal items (`6.15`, J bundle, conditional items), 12 are "Finalize" or "Verify" items. Specifically: (1) `REQ-SEC-04` limit finalization (`0.19`) is not an ancestor of the first release (`5.16`). Provisional security limits could be released unfinalized (it mitigates `RISK-39` yet lacks a gate). (2) `H`/`K_max` finalization (`0.20`) gates nothing from `WBS-2.2` onward. (3) Default loop/worker count finalization (`0.21`) is not a predecessor of Phase 1 or API freeze. (4) Windows tool verification (`0.76`) is not a predecessor of `WBS-1.4` or `WBS-0.12` (`RISK-06`). (5) Client conformance tool (`0.71`) is not a predecessor of the harness (`2.7`). (6) Requirement change requests (`0.73`, `0.74`) are not predecessors of their implementations (`3.2`, `2.7`).
- Recommendation: Add `0.19` as a predecessor to `WBS-5.16` (or at latest `WBS-4.5` limit-defaults test), `0.20` to `WBS-2.9`, `0.21` to `WBS-0.8` and `WBS-1.20`, `0.76` to `WBS-0.12` and `WBS-1.4`, `0.71` to `WBS-2.7`, `0.73` to `WBS-3.2`, and `0.74` to `WBS-2.7`. Where "no successors" is intentional, state why.

### V2-E-07 [Major] The New vcpkg Port (`WBS-5.18`) Is Not a Predecessor of Consumer Migration

- Location: `wbs.md:253` (`5.18`, no successors), `:293` (`6.1` Predecessors), `:301` (`6.9`), `migration.md` §4.2 Step 0
- Source text: `migration` §4.2: "0 | New port in `vcpkg-registry` | Path for consumers consuming via vcpkg (`pacs_system`, `messaging_system` feature, `monitoring_system` feature) to obtain the new module."
- Why it is a defect: The migration plan puts the new port at Step 0, yet in the WBS, `5.18` is not a predecessor of any work item. Following the WBS, `pacs_system` migration (`6.9`) starts with no way to obtain the package.
- Recommendation: Add `WBS-5.18` as a predecessor to `WBS-6.1` (or at minimum `6.5`, `6.9`, `6.11`).

### V2-E-08 [Major] PV-01 and PV-13 Lack Alternative Paths and Rework Effort When Pre-Verification Overturns the Design

- Location: `roadmap.md:240` (`PV-01`), `:252` (`PV-13`), `:40` (Stop / Pivot), `:248` (`PV-09`), `:253` (`PV-14`), `:270` (`PV-41`)
- Source text: `PV-01` row: "ADRs reopened: ADR-001, 004, 011 / WBS reopened: `WBS-1.2`–`1.5`". §2.1: "Return the affected ADR to 'Proposed' status and send it back to the Design Lead. Implementation stages wait for that ADR's adoption."
- Why it is a defect: `PV-09` (→ `std::thread` provider), `PV-14` (→ withdraw mechanism, simplify to F1), and `PV-41` (→ four D11 alternatives) define concrete paths for each outcome. `PV-01` (backend prototype) and `PV-13` (send scheduling formula) say only "reopen." Both underpin the entire runtime (`PV-01` is a predecessor of nearly every prototype, `RISK-61`), and `PV-13` underpins the TLS prototype and sits on the critical path (`roadmap` §11). There is no specification of what to switch to on failure (e.g., another option in ADR-001, or a different model on Windows only) or how much Phase 0 expands when that happens. Nor does any place in the plan estimate "rework effort when a PV overturns a decision" (V2-E-11).
- Recommendation: Add an "Alternatives by outcome" column to `roadmap` §6.2 specifying fallback paths for `PV-01` and `PV-13` (as well as `PV-02`, `PV-03`, `PV-06`). Record the rework scope (sum of effort of reopened WBS items) for each "High"-reversal-cost ADR if overturned.

### V2-E-09 [Major] Some Architecture Decisions Have No Implementation Work Items

- Location: `ADR-012` Decisions 2–4 (metrics snapshot, trace hooks, queued logger adapter, `IMonitor` adapter), `wbs.md` throughout, `migration.md:481` (§10.2 build fixes permitted), `testability-build.md:688`
- Source text: `ADR-012` §3: "The runtime maintains per-loop counters and gauges and … aggregates and returns them via `metrics_snapshot()`"; §2: "Place a queued logger adapter in the integration layer"; §4: "Emit connection-lifecycle events via … hooks."
- Why it is a defect: Mapping all 31 ADRs against Phase 1+ work items shows only one work item linked to ADR-012: `WBS-1.17` (warning rate limiting). There are no work items to build `metrics_snapshot()` (15+ metrics), trace hooks, the queued logger adapter, or the `IMonitor` adapter. Because `REQ-OBS-01`–`08` are Recommended, they are not checked by the traceability matrix and did not show up as empty cells. Yet the migration plan (`WBS-6.3` "`SC-74` counter value", `migration` §8.2) and tests (`TST-SIM-32` suppression count) depend on this instrumentation. ADR-010 (completion handler form) is also absent from Related Identifiers of implementation items, though it can reasonably be read as part of `WBS-1.6` (Judgment). Other missing items: (1) build maintenance fixes in the legacy repository during the transition period (`migration` §10.2 states they are "permitted, needed for coexistence builds"), and (2) resolving how to handle legacy test peers on `asio` (§1.1).
- Recommendation: Add "Instrumentation and trace hooks" (ADR-012 §§3–4) to Phase 1, and "Queued logger and `IMonitor` adapters" (after `PV-12`) to the integration layer. Add legacy-repo build maintenance to Phase 6. Put the test-peer decision into a Phase 0 decision item.

### V2-E-10 [Major] There Is No Work Item to Measure a Performance Baseline Against the Legacy Module

- Location: `scope.md:90`, `testability-build.md:689`, `index.md:517` (`REQ-TST-19`), `wbs.md` throughout
- Source text: `scope` §7: "Absolute performance target numbers. Since no baseline measurement exists, the plan includes only measurement work." `req_testability` §5.1: "First measure the baseline of legacy `network_system` using the harness of `REQ-TST-17`–`19` (WBS candidate)."
- Why it is a defect: While the scope document states the plan includes measurement work, `wbs.md` has no work item measuring throughput, latency, or memory of `784f226` (`REQ-TST-17`–`19` appear in no work item). `TST-PERF-01`–`07` test either absolute thresholds inside the new module or comparisons within the same run. Consequently, exit criteria for "replacement" (P-5, P-6, `migration` §4.3) have no check for whether the new module is slower or uses more memory than the legacy module. Step 4 of consumer migration checks only consumer test passes.
- Recommendation: Add "Baseline measurement of `784f226`" (same harness, same runner) to Phase 0, and "New module vs. baseline comparison" plus pass criteria (e.g., provisional regression tolerance and how to finalize it) to Phase 5. Escalate the regression tolerance to a user decision.

### V2-E-11 [Major] Effort Ranges Omit Work Items, and There Is No Work Item for Re-estimation (E8)

- Location: `roadmap.md:311`–`:342` (§§9–10), `:383` (§13), `wbs.md:9`
- Source text: E8: "'No basis (provisional)' effort in Phases 1–3 is re-estimated using the LOC and person-weeks spent on prototypes `WBS-0.24` and `WBS-0.29`." §10: "Total 198 | 187.5–462.9 | 76".
- Why it is a defect:
  - Distribution of the 76 no-basis items: Phase 0 16/90, Phase 1 **18/20**, Phase 2 7/9, Phase 3 3/12, Phase 4 **12/14**, Phase 5 7/22, Phase 6 4/15, J 9/16. Phases 1 and 4 are almost entirely without basis and total 57.9–131.7 person-weeks. The plan discloses this in §13 (honestly).
  - However, there is no work item for when re-estimation happens. `RISK-19`'s mitigation items are `WBS-0.24` and `WBS-6.1` (checking Phase 6 entry criteria), yet `6.1` has nothing to do with re-estimation. Nor is there a decision gate to proceed or halt based on the re-estimated numbers (`plan-conventions` §6 item 5).
  - Omitted effort: code review (branch protection requires 1 reviewer, `WBS-0.9`), design review beyond ADR sign-offs, CI maintenance (triaging nightly flakes, fixing findings from 72-hour fuzzing), fixing bugs found by fuzzing/sanitizers, rework when PVs overturn decisions, upstream coordination follow-ups (U1–U7 only budget 0.3–1 for "propose"), supporting consumer maintainers during migration, legacy-repo build maintenance (V2-E-09), post-release vulnerability response, and project management. E3 ("0.2–0.5 per test item") does not state whether it includes review and failure analysis.
  - Presentation: reporting range bounds to one decimal place (187.5, 462.9) conveys false precision when every underlying premise is a Judgment.
- Recommendation: Place a "Post-prototype re-estimation" work item at the end of Phase 0 (right before P-2), with a decision gate to re-ask scope (D2) and platform support (D4) if the re-estimated upper bound exceeds the current upper bound. Either add the omitted items to the estimates or list them as "Excluded" beneath the table. Round totals to integers.

### V2-E-12 [Major] Risks Missing from the Risk Register

- Location: `risks.md` §1 throughout, `:17` (`RISK-01`), `:36` (`RISK-20`), `:93` (`RISK-62`)
- Why it is a defect: The following threaten the plan's premises or execution yet lack dedicated risk entries:
  1. **Independence of design review.** The 3 design documents and 31 ADRs were authored and revised multiple times on the same day (2026-12-06), and all remain "Proposed." ADR adoption requires only "signature of at least 1 reviewer" (`roadmap` §8) without requiring the reviewer to be distinct from the author. Many judgments rest on static reading (e.g., ADR-009 §3-10 "basis for not missing (Judgment)"). `RISK-20` covers only "PV results arrive late."
  2. **Risk of `thread_system` baseline shifting (post-`PV-09`).** `thread_system` continues to change under other work (`scope` §2). `thread_base` lifecycle code was modified recently: `8cbb9460` (2026-10-27, "release lifecycle lock before executing worker jobs", modifying `thread_base.h`, `thread_base.cpp`) and `1459129f` (2026-01-20, extracting `lifecycle_controller`). That is the exact code `ASM-19` and `ASM-101` rely on. `PV-09` reads "the baseline branch at implementation start" once. Nothing re-runs `PV-09` tests when bumping the dependency version pin (`WBS-0.10`). `RISK-01` covers only `PV-09` failure; `RISK-62` covers only coexistence builds.
  3. **Staleness of baseline commits.** The `network_system` baseline `784f226` dates from 2026-10-11, and consumer baselines from 2026-12-06. Given the effort range, migration happens much later. The corpus (`WBS-0.55`), "Not Detectable" searches (`WBS-4.13`), and consumer build table (`WBS-5.17`) all inspect those pinned commits. There is no work item to re-extract the corpus and status table against consumers' then-current commits right before migration. Legacy-repo change monitoring (`WBS-6.2`) does not start until Phase 6.
  4. **Consumer maintainer schedule and buy-in.** Most of the Phase 6 chain is consumer-side work (`roadmap` §11), and each consumer must run 7 consecutive nightly runs of both legacy and new builds in Step 4. There is no risk for maintainers lacking capacity or declining (`RISK-69` covers only whether they accept the plan's judgment).
  5. **Staffing.** Effort spans 187.5–462.9 person-weeks, yet there is no risk for headcount or key-person attrition.
  6. **Project cancellation or prolonged coexistence.** Every decision point only "reopens" or "defers"; there is no criterion to terminate prolonged coexistence where both modules remain active (V2-E-15).
- Recommendation: Add these six as risks with mitigations. In particular, add a work item for item 2 ("re-run `PV-09` tests (1)–(6) in CI whenever bumping the `thread_system` dependency pin") and for item 3 ("re-extract corpus and status table immediately before Phase 6 start", as a predecessor to `WBS-6.1`).

### V2-E-13 [Major] Some Risk Mitigations Point to Work Items That Do Not Address the Risk

- Location: `risks.md:34` (`RISK-18`), `:35` (`RISK-19`), `:90` (`RISK-59`), `:106` (§2 `RISK-03` note), `:42` (`RISK-21`), `:46` (`RISK-25`), `:88` (`RISK-57`)
- Source text: `RISK-59`: "Mitigation: re-run the traceability script on every document revision and reflect empty cells in WBS | `WBS-6.1`." `RISK-19`: "`WBS-0.24`, `WBS-6.1`." `RISK-18`: "Mitigation: … rebuild the traceability matrix on every document revision | `WBS-0.14`, `WBS-1.16`."
- Why it is a defect: `WBS-6.1` is "Verify Phase 6 entry criteria", unrelated to re-running traceability or re-estimating effort. There is no work item in `wbs.md` for re-running the traceability script (only the script name in the §0 preamble). `risks` §2 notes "`RISK-03` should be asked together at the first decision meeting," yet `roadmap` §5 and `WBS-0.1`–`0.3` omit that question. Risks whose early signal is "operations reports" (`RISK-21`), "none" (`RISK-25`), or "review, bug reports" (`RISK-57`) cannot have their trigger evaluated. No risk has an Owner (person or role) column.
- Recommendation: Add a "Re-run traceability and reflect empty cells" item per phase (or per revision) and link `RISK-18` and `RISK-59` to it. Link `RISK-19` to the re-estimation item from V2-E-11. Put `RISK-03` into `WBS-0.3`'s questions. Label risks lacking early signals explicitly as "Accept, no signal." Add an Owner column.

### V2-E-14 [Major] Several of the 20 "Not Detectable" Rows Cannot Be Found by Search, and "Not Applicable" Requires No Evidence

- Location: `migration.md:255`–`:278` (§6.3), `:142` (§4.3 Step 1 exit criteria), `wbs.md:228` (`4.13`)
- Source text: "Searching is done via `W-05`'s script, and humans judge the search results." Exit criteria: "Every row is recorded as … 'Not Applicable' or 'Applicable + Action' with 0 'Unverified'."
- Why it is a defect: B-11 (parsing without an accumulation buffer), B-14 (blocking calls inside callbacks), B-21 (expecting a new callback to receive events from right before the setter), C-07 (component count creating a thread-count issue), C-10 (one callback waiting on another callback), C-26 (TLS reconnection frequency), C-30 (peer Ping handling), and C-32 (connection paths of clients in other repositories) are semantic or operational properties that code-pattern search cannot catch. C-26 and C-30 require production telemetry or peer system details, and C-32 requires inspecting other repositories. Because the exit criteria demand no evidence (file:line, test, maintainer reply) for "Not Applicable", writing "Not Applicable" without checking passes the gate. Script validation (`WBS-4.13`) checks only 2 known positives (`R4-C69`, `R4-C77`).
- Recommendation: Classify each row's verification method into "verified by search" / "manual code review" / "operational measurement or maintainer reply", and make an evidence column mandatory even for "Not Applicable." For unsearchable rows, add tests (e.g., 1-byte split peer test for B-11) to Step 3 for that consumer.

### V2-E-15 [Major] Coexistence and Archival Have No Upper Bound, So "Replacement" May Never End

- Location: `migration.md:462`–`:467` (§10.1), `:546` (§11.2 condition 2), `roadmap.md:159` (P-6)
- Source text: §10.1: "Ends when all of the following are true … 2. J-1 and J-3 have reached a conclusion." §11.2: "If 'Defer', that consumer remains on the legacy module, so do not archive." P-6: "If conditions fall short, defer archival."
- Why it is a defect: Each exit condition is individually decidable. However, a J-3 "Defer" or a rollback of a single consumer (§11.2 condition 4) defers archival indefinitely, with no trigger to re-evaluate that state (e.g., re-evaluating at the Nth minor release after "Defer", or escalating to a user decision). Throughout that period, suspected defects in the legacy module remain deployed (`RISK-14`), and security fixes in the legacy repo may fall outside project scope (`WBS-6.14`). Furthermore, §10.1 (4 conditions) and §11.2 (4 conditions, including rollback condition) list different conditions.
- Recommendation: Attach a re-evaluation trigger to "Defer" (each minor release of the new module, or end of deprecation notice window), and add a decision point in `roadmap` §4 asking the user whether to "accept legacy maintenance cost or drop that path" if deferral persists. Unify the condition lists in §10.1 and §11.2.

### V2-E-16 [Major] D2 and D5 Briefing Materials Do Not Show "What Is Excluded from Replacement" at a Glance

- Location: `scope.md:9`, `:74` (D2), `:77` (D5), `api-compatibility.md` §§4.3, 4.5
- Source text: `scope` §1: "Replace the legacy `network_system`." D2 recommendation: "Start with what consumers actively use. QUIC, HTTP/2, and gRPC at later-stage decision points."
- Why it is a defect: Public elements omitted from the initial release (§1.3 table: HTTP server, compression, HTTP/2, gRPC, QUIC, DTLS, all concrete classes, global namespace, `initialize`) and the consumers requiring source edits as a result are scattered across `api-compatibility.md` §4 and ADR-025, and do not appear in the D2/D5 rows answered by the user. The D2 row omits DTLS, HTTP server, and compression. Assessment: the plan's definition of "replacement" (§1.3) is reasonable, but since the user may have read "replace" in the original request as "feature parity across the board," the decision briefing must surface the difference explicitly.
- Recommendation: Add a "What is absent from the initial release and its consumers" table like §1.3 to `scope` §1 or the D2/D5 briefing, and state the definition of "replacement" in one sentence.

### V2-E-17 [Major] Some Assumption-Verification Work Items Do Not Verify Their Target Assumption

Out of the 22 sampled items (assumptions `ASM-01`, `13`, `17`, `19`, `25`, `29`, `34`, `58`, `61`, `63`, `65`, `70`, `71`, `72`, `74`, `101`; PVs `PV-01`, `09`, `13`, `14`, `32`, `41`), those with defects are:

- `ASM-71` (OpenSSL, `thread_system`, and `common_system` can be built with TSan instrumentation) → `WBS-0.10` (`wbs.md:33`). Exit criteria are "empty target setup, version pinning, `TST-BLD-02` and `03` pass" with no mention of TSan-instrumented builds. It is linked via Related Identifiers without actually verifying it.
- `ASM-70` (CI cost) → `WBS-0.11` (`wbs.md:34`): "Record per-PR cost (minutes) to evaluate `ASM-70`." There is no evaluation threshold (acceptable cost) anywhere, making true/false undecidable.
- `ASM-13` (deadlock on `stop` inside legacy module callback; overlapping `send` ordering) → `WBS-0.85` (corpus and maintainer reply, `wbs.md:146`), `WBS-0.86` (X-1–X-5). A corpus cannot verify runtime behavior of the legacy module. While X-5 tests overlapping `send`, no experiment in X-1–X-5 tests deadlock on `stop` inside a callback.
- `ASM-17` → `WBS-0.32`. Verification content matches, but it can be closed now (V2-E-04).
- `ASM-01` → `WBS-0.32`. One-time re-check; no re-verification when bumping the pinned version later (V2-E-12 item 2).
- `PV-32` → `WBS-0.48`. No independent check on completeness of the "exhaustive list" (exit criteria lack cross-checking by someone other than the list author).
- The remaining 16 items (`ASM-19`, `25`, `29`, `34`, `58`, `61`, `63`, `65`, `72`, `74`, `101`, `PV-01`, `09`, `13`, `14`, `41`) were judged to actually verify their assumption or PV.
- Recommendation: Add TSan-instrumented dependency builds to `WBS-0.10`'s exit criteria or move `ASM-71` to another work item. Set a provisional cost cap for `ASM-70`. Add a "stop inside callback" reproduction to the X experiments or reassign `ASM-13`'s verification item. Require reviewer cross-checking in `WBS-0.48`.

### V2-E-18 [Major] Exit Criteria That Are Weak or Undecidable

Read all 198 rows. Most are decidable via test ID passes or artifact existence. The following are not:

| Work item | Location | Issue |
|-----------|----------|-------|
| `WBS-6.2` | `wbs.md:294` | "extracted at each interval … throughout the transition period." The interval is not specified |
| `WBS-5.6` | `wbs.md:241` | "Manual review record exists." Does not say what must be checked to pass |
| `WBS-5.9` | `wbs.md:244` | "Revision record of re-review exists." Same issue |
| `WBS-0.21`, `0.22`, `0.23` | `wbs.md:54`–`:56` | "Record and rationale of keeping or changing." Passes under any outcome; acceptable as decision tasks, yet does not require measurement values as the basis for finalization |
| `WBS-1.20`, `2.9`, `3.12`, `4.12` | `wbs.md:176`, `:192`, `:211`, `:230` | Pass criteria exist, but there are no work items for what happens on failure (retry count, defect-fix tasks) |
| `WBS-6.4`–`6.11` | `wbs.md:296`–`:303` | `migration` §4.3 Step 4 requires "7 consecutive nightly runs" on consumer CI, yet who modifies consumer CI depends on `ASM-28` |

- Recommendation: Specify an interval (provisional) for `WBS-6.2`. Add review checklists and pass criteria to `5.6` and `5.9`. Pair each phase-gate item with a "defect fix and re-gate on failure" work item.

### V2-E-19 [Minor] ADR Count Stated as 27

- Location: `roadmap.md:302`, `risks.md:36`
- Source text: `roadmap`: "There are 27 ADR files (`ADR-001`–`012`, `020`–`027`, `040`–`050`)." `RISK-20`: "27 ADRs 'Proposed'."
- Why it is a defect: The listed ranges themselves sum to 12 + 8 + 11 = 31, the `adr/` directory has 31 files, and `traceability.md` §0 states "31 ADR files." Adoption bundles A–D (`WBS-0.5`–`0.8`) cover all 31, so execution is unaffected.
- Recommendation: Fix to 31.

### V2-E-20 [Minor] ADR-025 Header Revision Number and Outcome Recording Format Conflict with Other Documents

- Location: `ADR-025:3`, `:93`, `roadmap.md:309`, `wbs.md:316`, `:321`, `:325`, `:329`
- Source text: `ADR-025:3`: "Status: Proposed (2026-12-06, Revision 2)" (body contains Revision 3). `ADR-025:93`: "Outcomes of decision points are recorded in new ADRs (numbered ADR-028 onward) without editing this ADR." `roadmap` §8 item 6: "Decision outcomes are revised in Stage J." `WBS-J1.2`: "ADR-025 has been revised."
- Recommendation: Pick one convention (if following ADR-025 §3, change `WBS-J*.2` and `J*.3` exit criteria to "a new ADR exists").

### V2-E-21 [Minor] J-1 Trigger Differs Across Documents

- Location: `roadmap.md:94`, `wbs.md:315` (`J1.1` Predecessor: `WBS-1.20`), `ADR-025` J-1 header
- Source text: `roadmap` and `wbs`: "After Phase 1 tests pass." `ADR-025`: "End of first stage (after runtime, TLS, HTTP/1.1 client, and WebSocket pass tests)."
- Recommendation: Align on one trigger. If only decision input (`PV-42` result) is needed, pulling the trigger up to "after `WBS-0.55`" shortens the archival path (Judgment).

### V2-E-22 [Minor] "18 out of 18 Items in Phase 1"

- Location: `roadmap.md:341`
- Source text: "All 18 out of 18 items in Phase 1 lack a basis for code effort."
- Why it is a defect: Phase 1 has 20 work items, and 18 lack a basis (same table).
- Recommendation: Fix to "18 out of 20 items."

### V2-E-23 [Minor] Overlapping Identifier Namespaces

- Location: `roadmap.md:184` (`U-1`–`U-11` security decisions) vs. `ADR-009:252` (`U1`–`U7` upstream changes); `test-plan.md` §4.2 `K-01`–`K-19` (CI jobs) vs. `api-compatibility.md` §13 `K-01`–`K-11` (feedback items, cited at `ADR-009:337`); `index.md` `X-01` (boundary item) vs. `test-plan.md` §8 `X-1`–`X-6` (reproduction experiments) vs. `api-compatibility.md` "`X-07`"; `migration.md` §17 `R-01`–`R-14` vs. security plan `R-1`–`R-18` vs. requirements §3.4 `R-5`.
- Why it is a defect: Per-document reference names outside the `plan-conventions` §2 identifier table collide with each other. Readers can confuse "`U-3`" with "`U3`", or "`K-01`" (CI job) with "`K-01`" (feedback item). This is not a convention violation (the conventions do not govern these names).
- Recommendation: Define a list and prefix scheme for intra-document reference names in `plan-conventions` §2 (e.g., upstream changes `UP-n`, feedback items `<doc-abbr>-K-nn`). Place a namespace table in the top-level README (§4).

### V2-E-24 [Minor] Missing "Judgment" and "Provisional" Labels

- Location: `wbs.md:296`–`:301` (`6.4`–`6.9` basis "`E5`: … + parallel operation 0.5–1"), `risks.md:22` (`RISK-06` "Clang TSA if feasible"), `risks.md:20` (`RISK-04` "budget (approx. 100 MiB, Judgment)")
- Why it is a defect: The 0.5–1 person-weeks for parallel operation is a judgment estimate not covered by E5's definition (supplemental research questions, row/consumer checks), yet is labeled E5. "If feasible" in `RISK-06` mitigation is an undecidable phrase (`plan-conventions` §5 item 4 only applies to requirements and exit criteria, hence Minor). The 100 MiB in `RISK-04` is marked "Judgment" yet lacks a finalization method.
- Recommendation: Label parallel-operation effort as "Judgment" with rationale. Change `RISK-06` to "if `WBS-0.76` finds it feasible." Promote `RISK-04`'s budget to Provisional and specify its finalization method (`TST-PERF-07`).

### V2-E-25 [Minor] P-5 Exit Criteria Include a "Record Only" Test

- Location: `roadmap.md:79`, `wbs.md:251`, `test-items.md:227` (`TST-PERF-06` "record only")
- Source text: P-5: "`TST-PERF-02`–`07` … pass."
- Why it is a defect: Because `TST-PERF-06`'s criterion is "record only", it cannot fail. Listing it among pass criteria makes it look as though something is being evaluated.
- Recommendation: State separately that "`TST-PERF-06` has a recorded result."

### V2-E-26 [Minor] What Is Needed in a Top-Level README (Question 8)

There is no top-level `README.md`. Items needed to navigate this bundle that do not currently live in any single place:

1. **One-page summary.** Five lines covering "what is built without `asio` and how, what `thread_system` owns (§1.2 table), what is absent from the initial release (§1.3 table), and the effort range and its weaknesses."
2. **Reading order and document map.** `scope` → requirements index → architecture → ADR list → `test_plan` → `security_plan` → `roadmap` → `wbs` → `risks` → `migration`, with a one-line purpose and status (`Finalized` / `Proposed`) for each document.
3. **Canonical source rules.** When the same fact appears in two documents, which one is canonical (e.g., Phase 6 criteria in `migration.md` §4, effort totals in `traceability.md` §5, decision wording in ADRs). Currently noted separately per document (`RISK-18`).
4. **Consolidated user decisions.** `D1`–`D11`, `U-1`–`U-11` (`U-9` deleted), the 10 open questions in requirements §5, `J-1`–`J-4`, and `RISK-03` in one table with "needed by, recommendation, affected work items" (currently split across `scope` §6, `roadmap` §5, `security_plan` §9, and requirements §5).
5. **Identifiers and namespace table.** Beyond `plan-conventions` §2 IDs, the in-document reference names (`D`, `U`, `U` (upstream), `P`, `J`, `K`, `G`, `X`, `W`, `B`, `C`, `E`, `F`, `I`, `S0`–`S3`, `M`, `L`, `A`, etc.) and where each is defined (V2-E-23).
6. **Baseline commits and reproduction instructions.** `network_system` `784f226`, `thread_system` `b06b66df` (on an unmerged branch), `common_system` `9edf2e5`, consumer SHAs; note that scratchpad clones may be deleted and how to re-fetch them.
7. **Tooling guide.** Working directory, inputs, outputs, and when to re-run `tools/build_trace.py`, `build_req_index.py`, and `check_quotes.py`.
8. **Verification history.** List of 1st-pass (`reviews/v1-research/`) and plan verification (`reviews/v2-plan/`) reports, and where the disposition of each finding is recorded.
9. **Glossary.** Plan-specific terms: inner/outer/user thread, execution environment, link handle, reaper, caller-driven, pre-decision, not detectable, new work, reusing existing materials.
10. **Known limitations.** Links to §4 of this report and the "Low-confidence items" section of each document.

Recommendation: Use these ten items as the table of contents for `README.md`.

## 3. Summary Table

| Severity | Count | IDs |
|----------|------:|-----|
| Blocking | 2 | `V2-E-01`, `V2-E-02` |
| Major | 16 | `V2-E-03` ~ `V2-E-18` |
| Minor | 8 | `V2-E-19` ~ `V2-E-26` |
| Total | 26 | |

## 4. Judgment on Request Fulfillment

Judgment: This plan **conditionally fulfills** the user's request. All deliverables (foundational research, what is needed, architecture, testing, security, detailed plan) are present; requirements, architecture, and controls are anchored to foundational claim IDs; and mandatory empty cells in the traceability matrix are 0. Zero `asio` dependency is enforced in design and checks (`TST-BLD-01`, `TST-API-06`) for production code and installed artifacts. However, "providing concurrency control using `thread_system`, etc." holds more thinly than the phrasing suggests: `thread_system` owns only the thread vessel and blocking work pool, while this module directly builds the substance of concurrency control (loop, serialization, timers, backpressure, cancellation, stop). That rationale (`thread_system` lacks I/O, timers, and a serial executor) is evidence-backed, yet the briefing material for user decision D9 understated it as "only the work channel excepted" (V2-E-03). "Replacement" holds when defined as "interface-level replacement for the scope actually used by consumers," though completion (archiving the legacy repository) has no upper bound and there is no performance comparison. On executability, the Predecessors column has no cycles or broken references, yet a hidden cycle in exit criteria (V2-E-01) and a block in the archival chain (V2-E-02) stall execution if run as written. Many user decisions and finalization items do not gate implementation or the initial release (V2-E-05, V2-E-06). Effort figures honestly disclose their wide ranges and weaknesses, yet omit certain work items and lack a re-estimation task.
