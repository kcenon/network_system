---
doc_id: "NET-GUID-054"
doc_title: "Requirements Index"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Requirements Index

> Status: Index of the four requirements documents. The tables in Section 6 are mechanically extracted from the source documents. If the index differs from a source document, the source document is authoritative.
> Format and evidence rules are in `../../meta/plan-conventions.md`; scope and user decision items are in `../charter/scope.md`.

## 1. Documents and Areas of Responsibility

| Document | Area | Assumption IDs | Primary Supporting Research |
|----------|------|----------------|-----------------------------|
| `runtime.md` | `RT` runtime and threading model, `IO` sockets and OS multiplexing, `TMR` timers, `BUF` buffers and backpressure | `ASM-01`–`ASM-19` | R1, R3, R5, R6 |
| `api-migration.md` | `API` public API and compatibility, `MIG` migration | `ASM-20`–`ASM-39` | R1, R2, R4 |
| `tls-protocol-security.md` | `TLS`, `PRT` protocols, `SEC` security | `ASM-40`–`ASM-59` | R2, R7, R8 |
| `testability-build.md` | `TST` testability, `BLD` build and distribution, `OBS` logging and instrumentation | `ASM-60`–`ASM-79` | R2, R9, R10 |

The gap index is in `gap-analysis.md`.

## 2. How to Read This Index

- Criteria for requirement levels (Mandatory, Recommended, Optional) are defined in `meta/plan-conventions.md` Section 3. "The existing implementation behaves that way" is not sufficient on its own to make a requirement Mandatory.
- Some requirements are conditionally Mandatory—their applicability depends on a design decision or user decision. These are listed in the "Level Condition" column of the Section 6 tables. Examples: `REQ-IO-13`–`REQ-IO-15` depending on the multiplexing backend, `REQ-BLD-01` depending on the Windows support level (D4), and protocol requirements depending on protocol scope (D2).
- Requirements marked "New work" did not exist or did not work in the legacy implementation. They are counted as greenfield work rather than compatibility preservation.
- Requirements state *what* must hold. *How* it is achieved is handed off to design decisions in Section 4 of each document and received by `../architecture/`.

## 3. Cross-Area Boundary Check

Each requirements document lists items handed off to other areas in its Section 5. Keyword searches were used to check whether each hand-off appeared as a requirement or decision in the receiving document, and items that initially appeared missing were verified directly against the source text (2026-12-06, main session).

### 3.1 Hand-offs Covered on the Receiving Side

| Sending Side | Item | Receiving Side |
|--------------|------|----------------|
| Testability | Clock injection (`REQ-TST-01`) | Runtime `REQ-RT-18` |
| Testability | Replaceable socket layer (`REQ-TST-02`) | Runtime `REQ-RT-19` |
| Testability | Single-step loop execution on the calling thread (`REQ-TST-04`) | Runtime `REQ-RT-17` |
| Testability | Self-contained install package (`REQ-BLD-13`), single version source (`REQ-BLD-20`) | API `REQ-MIG-05`, `REQ-MIG-03` |
| Runtime | Removal of asio types from public headers | API `REQ-API-03`, `REQ-API-04`, `REQ-API-09` |
| Runtime | Stop semantics (Runtime Section 4.4) | API `REQ-API-26`–`REQ-API-28`, `GAP-API-03` |
| Runtime | Thread safety of callback registration (`REQ-RT-07`) | API `REQ-API-25`, `REQ-API-30` |
| Runtime | Error codes for limit exhaustion | API `REQ-API-13`, `REQ-API-19` |
| Runtime | Entry point adopting an already-open socket (`REQ-IO-27`) | API Section 4.8 |
| Runtime | External pool injection, callback executor | API `REQ-API-23` |
| Runtime | Guidance for removing consumer workarounds | API `GAP-MIG-09`, `REQ-API-07`, Appendix B |
| API | Write queue and serialization (`REQ-API-15`, `REQ-API-16`) | Runtime `REQ-BUF-01`, `REQ-BUF-02` |
| API | Path to notify callers of write failures (`REQ-API-18`) | Runtime `REQ-RT-11` (each operation completes exactly once as success, error, or cancellation) |
| API | Callback execution order (`REQ-API-23`, `REQ-API-24`) | Runtime `REQ-RT-02`, `REQ-BUF-02` |
| API | Handling exceptions thrown by user callbacks | Runtime Section 4.10 (handed off to design decision) |
| Runtime | Instrumentation items (pending bytes, in-flight operations), test job if io_uring is chosen | Testability `REQ-OBS-05`, `ASM-63` |

### 3.2 Hand-offs Without a Requirement on the Receiving Side

The items below were not entered as requirements in any requirements document. Design or planning documents must pick them up. Rather than retrofitting requirements into the requirements documents, they are recorded here for hand-off.

| ID | Item | Details | Receiving Target |
|----|------|---------|------------------|
| X-01 | Global lookup in thread_system `thread_context` | The default constructor queries the global logger registry (`R3-C61`). This may conflict with `REQ-TST-07`, which forbids mutable global state | Architecture thread_system integration decision (Runtime Section 4.11) |
| X-02 | List of public API calls permitted to block the caller | Runtime requires eliminating synchronous blocking operations inside the library. The public contract states "may block when the send queue is full" and "blocks until stop completes" (`R2-C115`, `R1-C104`). Which calls may block must be decided in one place | Architecture stop semantics and limit policy decisions (Runtime Sections 4.4 and 4.9, API Sections 4.3 and 4.5) |
| X-03 | Documenting lack of `fork()` support | Handed off from the Runtime document to the API document, but no requirement exists in the API document | "Unsupported Usage" section of the API compatibility design (`plan/architecture/api-compatibility.md`) |
| X-04 | Synchronization wrappers and static thread-safety analysis | `REQ-TST-05` is in the Testability document. The Runtime document does not specify how synchronization primitives are wrapped | Architecture test-seam decision (Testability Decision 4) |
| X-05 | Synchronous `event_bus` publication blocking the event loop | Handed off from Runtime to Testability/Instrumentation. Instrumentation (`REQ-OBS-03`) addresses the calling thread, but does not decide whether `event_bus` is used | Architecture observability decision (Testability Decision 11) |
| X-06 | Operational guidance for fd limits | Handed off from Runtime to Security, with no receiving requirement | Operational guidance in the Security Plan |
| X-07 | Consolidation of behavioral change lists | API document Appendix B (B-1–B-24 and C-01–C-36) and the Security document appendix mapping table are maintained separately. The list required by `REQ-MIG-07` must merge both | `../execution/migration.md` |
| X-08 | Source of cryptographic randomness | Testability excludes cryptographic RNG from injection (`REQ-TST-03`). Security specifies requirements only for WebSocket masking keys (`REQ-PRT-23`) and hash seeds (`REQ-SEC-11`). There is no general requirement covering QUIC connection IDs, stateless reset tokens, or DTLS cookie secrets | Control list in the Security Plan |
| X-09 | Whether FIPS is required | Handed off from Security to Testability/Build, but neither document decides it | User decision (Section 5) |

### 3.3 Boundaries with the TLS, Protocol, and Security Document

The receiving IDs below were matched by keyword search. Semantic alignment is re-verified during the architecture phase and plan review.

| Sending Side | Item | Receiving Side |
|--------------|------|----------------|
| Runtime | Default limits and overflow behavior (pending send bytes, pending receive bytes, connection count) | Security `REQ-SEC-04` (limits table, 28 rows) |
| Runtime | Deadlines (connect, read idle, write stall, overall idle, handshake) | Security `REQ-SEC-04` table, `REQ-TLS-14` |
| Testability | OpenSSL minimum version check (`REQ-BLD-12`) | Security `REQ-TLS-30`, `DC-02`, `ASM-55` |
| Testability | Querying the actual bound address (`REQ-TST-10`) | Security `REQ-SEC-03` |
| Testability | List of fuzz targets (`REQ-TST-06`) | Security `REQ-SEC-07`, `GAP-SEC-10` |
| API | Security-named entry points must not fall back to plaintext | Security `REQ-SEC-01`, `REQ-SEC-02` |
| API | No unread configuration fields (`REQ-API-14`) | Security `REQ-SEC-06`, `REQ-SEC-08` |
| Security | Per-connection serialization of SSL objects (`REQ-TLS-07`), write queue (`REQ-TLS-04`) | Runtime `REQ-RT-04`, `REQ-BUF-01` |
| Security | Cancellation and lifetime after handshake timeout (`REQ-TLS-14`) | Runtime `REQ-TMR-06`, `REQ-RT-11` |
| Security | Re-armable timers used by DTLS and QUIC (`REQ-TLS-41`) | Runtime `REQ-TMR-01`, `GAP-TMR-04` |
| Security | Failure of one connection must not propagate to other connections (`REQ-SEC-05`) | Runtime `REQ-RT-21` |
| Security | Plaintext default and compatibility (`DC-08`), default bind address (`DC-09`) | API `REQ-API-06`, `REQ-API-21`. Decisions are handled by architecture |
| Security | Items excluded from logs (`REQ-SEC-09`) | Testability handed instrumentation details to Security. Verification methods are handled by the Test Plan |

The requirement to honor the configured bind address initially appeared absent from the API document, but is covered by `REQ-SEC-03` in the Security document.

### 3.4 Feedback Returned from Design and Downstream Phases and Its Disposition

Design documents do not directly modify requirements documents. Conflicts or omissions are recorded in each design document's "Feedback to Requirements" section; the main session adjudicates each item and assigns updates to the requirements owner. Assigned IDs are never renamed. Modified requirements record before/after wording in the "Revision History" at the end of each requirements document.

Two criteria govern adjudication: if design makes a requirement more precise, the requirement wording is updated; if a requirement protects the verification means of another Mandatory requirement, the requirement stands and the design is revised.

#### Core Runtime Design (`../architecture/runtime-architecture.md` Section 14)

| Item | Target | Disposition | Action Taken |
|------|--------|-------------|--------------|
| 14.1-1 | `REQ-IO-24` calls permitted to block | Accepted | Aligned the list with the table in ADR-003 Section 2. Defined "critical sections not counted as blocking" in a testable way |
| 14.1-2 | "Outside callbacks" in `REQ-RT-09`, `REQ-API-26` | Accepted | Replaced with "external thread" (a thread not driving any runtime loop and not inside any callback) |
| 14.1-3 | Close notifications on stop in `REQ-RT-10`, `REQ-API-24` | Decided by API compatibility design | ADR-043 decided that connections ended by stop or execution-environment destruction do not emit a close notification. Added that clause to `REQ-API-24` while leaving `REQ-RT-10` unchanged. This decision was made without verifying legacy behavior and may be overturned by `PV-40` |
| 14.1-4 | `REQ-TST-07` prohibition of stray threads | Rejected; design revised | The initial design detached one thread. Preserved the requirement and revised ADR-003 Section 5 and ADR-009 (moved thread ownership to the execution environment outside the runtime). Aligned the measurement point to "after execution-environment destruction." Added lifetime rules as `REQ-RT-22`–`REQ-RT-26` |
| 14.1-5 | `REQ-IO-14` verification target | Accepted | Changed to "configurations used by the runtime." If a completion-skip configuration is added later, the same test applies |
| 14.1-6 | `REQ-OBS-03` logging and loop threads | Partially accepted | A contract alone cannot separate pass from fail. Split and added contract (`REQ-OBS-07`) and instrumentation (`REQ-OBS-08`) |
| 14.1-7 | `REQ-BUF-09` pool task queue upper bound | Accepted | Scoped to count only name-resolution tasks submitted by the runtime. Stated explicitly that user-offloaded tasks are not counted |
| 14.1-8 | `REQ-BUF-08` exceeding connection limit | Accepted | Aligned with `REQ-SEC-04` Row 1 to retain only "accept-then-close" |
| 14.1-9 | `REQ-RT-04` and default loop count | Recorded only | Requirement unchanged. Recorded in open questions that default loop count 1 is an unbacked provisional value (to be finalized via `PV-02`, `PV-06`) |
| 14.2-1 | Receive pause and resume | Added | `REQ-BUF-10` (Recommended). Backed only by design decision, with no consumer evidence |
| 14.2-2 | Public contract for callback exceptions | Added | `REQ-API-31` (Mandatory), `REQ-API-32` (Recommended) |
| 14.2-3 | Waiting for stop completion from an internal thread | Added | `REQ-API-33` (Mandatory) |
| 14.2-4 | New assumptions | Registered | `ASM-15`–`ASM-19`. `ASM-17` and `ASM-19` rely on static inspection of thread_system code |
| 14.2-5 | Means to inject a runtime | Added | `REQ-API-34` (Mandatory). Mandatory basis is the test seam (`REQ-RT-17`, `REQ-RT-18`) |
| 14.2-6 | Execution-environment destruction blocked by in-flight name resolution | Handed off as risk | Not added as a requirement; received by `../execution/risks.md` |

Drafting these requirements uncovered a design gap: ADR-009 Section 3 did not specify whether destroying the execution environment while runtimes remain attached is a contract violation or a normal path. The design designated it as a normal path (ADR-009 Revision 2). Runtimes do not point directly to the execution environment; instead, both share ownership of a link object, and handles remaining after destruction receive defined error codes. This was split into `REQ-RT-24` (destruction and join from an external thread), `REQ-RT-25` (safety of handles remaining after destruction), and `REQ-RT-26` (runtime creation during destruction). Destruction from an internal thread remains a contract violation (`REQ-RT-23`).

#### TLS and Protocol Design (`../architecture/tls-and-protocols.md` Section 14)

| Item | Target | Disposition | Action Taken |
|------|--------|-------------|--------------|
| 1 | Missing HTTP/1.1 client requirements | Accepted | Consumers use the client (`R4-C32`, `R4-C97`). Added `REQ-PRT-48`–`REQ-PRT-54`. Only statements backed by research were promoted to requirements, with normative subjects verified against RFC copies. Unbacked items were recorded as `GAP-PRT-09`, `GAP-PRT-10` and linked to `PV-32` (exhaustive MUST checklist) |
| 2 | `REQ-PRT-23` verification wording | Accepted | Changed to "verify call to cryptographic RNG source." Source properties are captured in `ASM-59` |
| 3 | `REQ-TLS-11` scope | Accepted | Narrowed to graceful close. Added `REQ-TLS-44` requiring that connections closed without `close_notify` not be reported as clean shutdowns |
| 4 | Test scope of `REQ-TLS-19`, `REQ-SEC-03` | Accepted | Changed to "all implemented transports." Updated `REQ-TLS-15` and `REQ-TLS-16` in the same way |
| 5 | `REQ-TLS-03` test (2) | Accepted | Run only in configurations with session resumption enabled |
| 6 | `REQ-SEC-04` Row 17 | Accepted | Uses the same mechanism and value as the runtime close-wait deadline. Added close-wait to the deadline list in `REQ-TMR-06` |
| 7 | Counterexample candidates for `ASM-53` | Accepted | Added `pacs_bridge`'s `verify_cert` argument and `file_trans_system` QUIC self-signed environments to the verification tasks |
| 8 | `REQ-TLS-22` and default value | Clarified wording | The requirement is to provide the mechanism. The default (off) is ADR-022's decision, and per-deployment policy is set by the Security Plan. Acceptability in regulated deployments remains an open question |
| 9 | Assumption registration | Registered | `ASM-59` and second range `ASM-80`–`ASM-82` |
| 10 | Whether consumers use HTTP server and compression | Open question | Input to decision point J-1 |
| 11 | `REQ-SEC-02` and plaintext default in compatibility layer | User decision | Scope document D10. Kept the requirement intact and noted that if the compatibility layer preserves the plaintext default, `REQ-SEC-02` is satisfied only on the new API |
| 12 | TLS input staging upper bound | Accepted | `REQ-SEC-04` Row 35 ("fixed by design") |

When the core runtime design incorporated feedback from the TLS and protocol design (Revision 3, `runtime-architecture.md` Section 14.3), two rows were added to the limits table: Row 36 for concurrent connections in handshake, and Row 37 for per-connection control output upper bound. Row 21 (send upper bound) was clarified to apply only to user data and its reservation. Because the research evidence for the record expansion upper bound (`R7-C108`) covers TLS 1.3 only, assumption `ASM-100` was registered for TLS 1.2.

#### API Compatibility Design (`../architecture/api-compatibility.md` Section 12)

| Item | Target | Disposition | Action Taken |
|------|--------|-------------|--------------|
| R-01 | `REQ-API-24` close notification on stop | Accepted | Same as 14.1-3 above |
| R-02 | `REQ-RT-10` | Unchanged | Design confirmed no change is needed. Closed the API document's notice that wording might change |
| R-03 | `REQ-API-33` waiting for stop on an internal thread | Accepted; split in two | Returning a context error applies to the new function `try_wait_for_stop()`. Because `wait_for_stop()` returns `void` and is overridden by consumers (`R4-C51`), its return type is preserved; calling it from an internal thread returns without blocking and emits a log entry (`REQ-API-37`, Mandatory) |
| R-04 | `REQ-API-03` types where pure virtuals must not be added | Accepted | Added `i_protocol_client`. No consumer implementing this interface appeared in research, so part of the basis is engineering judgment |
| R-05–R-07 | New assumptions | Registered | `ASM-31` (consumers do not release the last handle of a legacy-form component inside its own callback, `PV-41`), `ASM-32` (consumers do not forward-declare types, `PV-45`; one counterexample candidate exists), `ASM-33` (`common_system` accepts the new error constants; if false, the first release cannot ship) |
| R-08 | Verification task for `ASM-23` | Accepted | Added checking consumer build configurations for `-Werror` and `/WX` |
| R-09 | `REQ-API-32` exception handler | Accepted | Registration slot exists only on the form that accepts an injected runtime |
| R-10 | `REQ-API-36` unsupported usage | Accepted | Added releasing the last handle of a legacy-form component on a forbidden path. Scope is not duplicated in the requirement text and instead references ADR-041 Section 3. Whether this handling is acceptable is a user decision (Scope document D11) |
| R-11 | `REQ-MIG-01` unit of coexistence | Accepted | Unit is the build target. Mixing headers of both modules in a single translation unit is out of scope, and tests verify that mixing them surfaces as a compile error |
| R-12 | Appendix B behavioral change candidates | Accepted | Added C-01–C-17. Added a "How Consumers Observe It" column to every row and flagged rows that consumers cannot observe. The final consolidated list is merged in `../execution/migration.md` (X-07) |
| R-13 | `REQ-API-14` configuration value errors | Accepted | Separated error codes for unsupported values versus out-of-range or contradictory values |

As API compatibility design and TLS/protocol design aligned (API compatibility Revisions 1–2, TLS/protocol Revisions 2–3), the number of new error constants requested from `common_system` may increase from four to five. That outcome is reflected in the wording of `ASM-33`.

#### Security Plan (`../security/security-plan.md` Section 10.1)

| Item | Target | Disposition | Action Taken |
|------|--------|-------------|--------------|
| R-1 | Three limits missing from the `REQ-SEC-04` table | Accepted | Added Row 38 (write stall deadline), Row 39 (name-resolution queue), and Row 40 (EMFILE retry interval). Row 38 has no provisional value yet; the detailed plan places it as a prerequisite task for runtime implementation |
| R-2, R-4 | (Resolution record) | N/A | Resolved by requirements revisions before the Security Plan was written |
| R-3 | Close-wait expiration test in `REQ-TMR-06` | Verified | Verification line already includes close-wait expiration tests for both plaintext and TLS |
| R-5 | `GAP-PRT-09`, `GAP-PRT-10` | Deferred to detailed plan | Promote to requirements once `PV-32` (RFC 9112 client MUST checklist) finishes. Tracked as a `WBS` item |
| R-6 | Verification of warning rate limiting | Added | `REQ-OBS-09` (Mandatory). Suppressed count is recorded in the next emitted log entry |
| R-7 | Timeline in `REQ-BLD-22` | Accepted | Removed the hardcoded value from the requirement text and pointed to Security Plan Section 6.1. Audits cross-check the values across both documents |
| R-8 | Reproducible builds | Not added as a requirement | No supporting research. Recorded as an open question (`testability-build.md` Section 5.4) |
| R-9, R-10 | Research supplements (FIPS-approved algorithms; slow read and handshake CPU asymmetry) | Deferred to detailed plan | Added as `WBS` items to append and verify claims in the research documents (Conventions Section 1.5) |
| R-11 | Items to enter API design | Received by design | ADR-050 (control markers on config fields, `insecure_no_verification`, actual bound-address query) |
| R-12 | Tests for controls lacking requirement verification lines | Received by Test Plan | Covered in `../test/`. Closure checked during the second review pass |

#### Disposition of Section 3.2 Items

| ID | Disposition |
|----|-------------|
| X-01 | ADR-009 Section 4. The execution environment constructs `thread_context` with an injected logger and monitor. Existence of that constructor is an assumption (`ASM-17`) verified by `PV-09` |
| X-02 | Table in ADR-003 Section 2. Public documentation is `REQ-API-35` |
| X-03 | `REQ-IO-29` and `REQ-API-36`. Documentation location is decided by the API compatibility design |
| X-04 | ADR-011 Section 4 |
| X-05 | ADR-012 Section 5. Do not publish to `event_bus` |
| X-06–X-09 | Receiving documents were still in progress at that checkpoint; closure checked in the second review pass |

#### Feedback Returned from Later Phases (Added 2026-12-06)

Items returned to requirements from the Test Plan, Security Plan, execution plans, and second review pass are not copied into this section. The authoritative disposition status lives in the tables below, and the final check confirmed zero "Open/Unresolved" entries across all tables.

| Source | Location | Disposition Record |
|--------|----------|--------------------|
| Test Plan | `../test/test-plan.md` Section 12 | Status column of the table |
| Security Plan | `../security/security-plan.md` Section 10.1 | Status column of the table |
| API Compatibility Design | `../architecture/api-compatibility.md` Section 12 | Status column of the table |
| Roadmap | `../execution/roadmap.md` Section 12 | Status column of the table |
| Migration Plan | `../execution/migration.md` Section 17 | Status column of the table |
| Second Review Pass | `../../reviews/v2-plan/report.md` | `../../reviews/v2-plan/dispositions/req-*.md` |

Items X-06–X-09 from Section 3.2 were also closed through this path: X-07 was merged into Appendix B (`api-migration.md`), X-08 was received by ADR-027 Section 3-1, X-09 was received by Security Plan Section 9 U-1, and X-06 (operational guidance for fd limits) was received by Security Plan Section 3.4 "Operational Guidance" Item 1 (`security-plan.md`).

## 4. Design Decisions Spanning Multiple Documents

Design decisions handed off in Section 4 of each requirements document are grouped by topic below. The architecture phase produces an Architecture Decision Record (ADR) for each group. "Hard to Reverse" reflects the designation in the requirements documents.

| Group | Handed Off From | Hard to Reverse |
|-------|-----------------|-----------------|
| Multiplexing backends | Runtime 4.1 | Yes |
| Threading model, callback thread, per-connection serialization | Runtime 4.2, 4.3; API `REQ-API-23`, `REQ-API-24` | Yes |
| Stop and cancellation semantics, late-event protection | Runtime 4.4, 4.5; API `REQ-API-26`–`REQ-API-28`; Section 3.2 X-02 | Yes |
| Buffer ownership, send/receive API shape, unified write path | Runtime 4.8; API 4.9 | Yes |
| Policy when limits are reached (send, receive, connection count) | Runtime 4.9; API 4.5 | No |
| Timer data structure and clock | Runtime 4.6; Testability Decision 2 | Yes for clock injection mechanism |
| Name resolution | Runtime 4.7 | No |
| Scope of `thread_system` usage, exceptions in user callbacks | Runtime 4.10, 4.11; Section 3.2 X-01 | No |
| Result delivery style (callbacks, futures, coroutines, senders) | Runtime 4.12 | Yes (public API) |
| Test seams: socket layer placement, deterministic simulation, synchronization wrappers | Testability Decisions 1, 3, 4; Section 3.2 X-04 | Yes for socket layer |
| Public API compatibility: baseline, facade return types, per-session callbacks, concrete-class consumers | API 4.1, 4.2, 4.3, 4.4, 4.7, 4.8 | Yes |
| Distribution form, ABI, header paths, namespaces, package name | API 4.6, 4.10; Testability Decision 5 | Yes |
| Observability: whether logging, metrics, and tracing live in the library | Testability Decision 11; Section 3.2 X-05 | No |
| TLS integration model, backend abstraction, operations allowed during `WANT_WRITE` | Security `DC-01`, `DC-04`, `DC-07` | No |
| OpenSSL minimum version and version branching | Security `DC-02`; Scope document D3 | No |
| TLS policy and secure defaults: minimum version, session resumption, revocation checking, plaintext default | Security `DC-03`, `DC-05`, `DC-06`, `DC-08` | Yes for `DC-08` |
| Default bind address, configuration surface for limits | Security `DC-09`, `DC-10` | No |
| Protocol scope and implementation approach: QUIC, HTTP/2, gRPC, DTLS, h2c | Security `DC-11`, `DC-12`, `DC-15`; Scope document D2 | No (decided at phased decision points) |
| Protocol details: oversized field blocks, forbidden characters | Security `DC-13`, `DC-14` | No |

Items received by the Test Plan, Security Plan, or execution plans rather than architecture decisions: Windows concurrency check gap (Testability Decision 6), fuzzing infrastructure (Decision 7), HTTP/2 client conformance tooling (Decision 8), performance benchmarking environment (Decision 9), SLSA level and signing (Decision 10), and parallel operation period (API 4.11).

## 5. User Confirmation Results (Finalized 2026-12-07)

Along with D1–D11 in `../charter/scope.md` Section 6 and U-1–U-14 in `../security/security-plan.md` Section 9, all 10 open questions below were **finalized through user Q&A on 2026-12-07**.

| Question | Raised By | Finalized Decision (2026-12-07) |
|----------|-----------|---------------------------------|
| Does "adapter" in D5 include concrete-class compatibility adapters? | API | **Finalized (recommendation revised)**: **Included.** Provide compatibility adapters not only for public interfaces (`i_*`) but also for legacy concrete classes (`messaging_server`/`messaging_client`, etc.) (`ADR-040`, `api-compatibility.md`) |
| Must D6 mandatorily deliver a known-defects list and verification evidence? | API | **Finalized (recommended)**: Yes (`REQ-MIG-08`, `REQ-MIG-16`) |
| Who owns migrating consumer repositories? | API (`ASM-28`) | **Finalized (recommended)**: Each consumer's respective owner. This project delivers the new module, adapters, guides, and tooling |
| Will security fixes be backported to the legacy repository during the transition period? | API 4.11 | **Finalized (recommended)**: `../execution/migration.md` Section 10.3 (d) — only memory-safety fixes with no behavioral change are merged to the default branch; policy fixes drive migration |
| Is a completion notification required for every `send`? | Runtime (`ASM-10`), API 4.9 | **Finalized (recommended)**: Not required (`ASM-10` retained, re-verified via `PV-04`) |
| Is the default configuration single-loop or multi-threaded? | Runtime | **Finalized (recommended)**: Single-loop (`N=1`) default, with multi-loop (`N>1`) configuration supported |
| Is automatic reconnection provided? | Runtime | **Finalized (recommended)**: Not provided (application/consumer layer responsibility) |
| When UDP send blocks, should packets be dropped or queued? | Runtime | **Finalized (recommended)**: Follow the architecture's limit policy (`ADR-006`) |
| Is a FIPS-validated module required? | Security (Section 3.2 X-09) | **Finalized (recommended)**: Not required; however, do not block applications from loading the FIPS provider and maintain 1 handshake test (`U-1` (a)+(b)) |
| Do consumers rely on plaintext defaults or verification-disabling paths? | Security (`ASM-53`) | **Finalized (recommended)**: Assume they do not, and keep pre-migration verification against consumer code (alongside finalized `D10`) |

## 6. Index

<!-- INDEX START -->

### Count by Level

| Document | Area | Mandatory | Recommended | Optional | Total |
|----------|------|----------:|------------:|---------:|------:|
| `runtime.md` | `RT` | 23 | 4 | 0 | 27 |
| `runtime.md` | `IO` | 18 | 8 | 3 | 29 |
| `runtime.md` | `TMR` | 5 | 1 | 0 | 6 |
| `runtime.md` | `BUF` | 8 | 2 | 0 | 10 |
| `api-migration.md` | `API` | 29 | 7 | 1 | 37 |
| `api-migration.md` | `MIG` | 12 | 5 | 0 | 17 |
| `tls-protocol-security.md` | `TLS` | 38 | 6 | 0 | 44 |
| `tls-protocol-security.md` | `PRT` | 54 | 3 | 0 | 57 |
| `tls-protocol-security.md` | `SEC` | 8 | 4 | 0 | 12 |
| `testability-build.md` | `TST` | 9 | 9 | 1 | 19 |
| `testability-build.md` | `BLD` | 6 | 18 | 0 | 24 |
| `testability-build.md` | `OBS` | 1 | 9 | 0 | 10 |
| Total | | 211 | 76 | 5 | 292 |

### `runtime.md`

| ID | Level | Requirement (First Sentence or Title) | Level Condition |
|----|-------|---------------------------------------|-----------------|
| `REQ-RT-01` | Mandatory | The runtime must provide an event loop that receives OS I/O notifications and executes registered completion handlers without Asio. | without this, no other mandatory requirement can be tested |
| `REQ-RT-02` | Mandatory | No more than one user callback or internal completion handler belonging to the same connection may execute concurrently. | Hard to reverse (threading model |
| `REQ-RT-03` | Mandatory | Receive callbacks on the same connection must be invoked in the exact order in which bytes were read from the socket. | behavior consumers actively rely on |
| `REQ-RT-04` | Recommended | The runtime must provide a configuration in which callbacks for different connections can execute concurrently across multiple threads. | operational quality |
| `REQ-RT-05` | Mandatory | All public methods must operate without data races when invoked concurrently from any thread. | public API contract |
| `REQ-RT-06` | Mandatory | Public methods must never invoke a user callback synchronously on the calling thread. |  |
| `REQ-RT-07` | Mandatory | Calling callback setter methods while a connection is active must be thread-safe, and events processed after the setter returns must be delivered to the new callback. | behavior consumers actively use |
| `REQ-RT-08` | Mandatory | Calling `stop` from inside a user callback of that object must not deadlock. | public API contract |
| `REQ-RT-09` | Mandatory | When `stop` is called from an external thread (a thread neither driving any runtime loop nor inside any runtime callback, `ADR-003` §1), it must return only after all in-progress user callbacks have finished and cleanup of all pending operations is complete. | public API contract |
| `REQ-RT-10` | Mandatory | After `stop` returns (or, when called from a callback, after that callback returns), no user callback registered on that object or its sessions may be invoked again. | behavior consumers actively rely on |
| `REQ-RT-11` | Mandatory | Completion of every asynchronous operation (connect, accept, read, write, name resolution) must be handled exactly once as success, error, or cancellation. |  |
| `REQ-RT-12` | Mandatory | Buffers, connection state, and OS structures (`OVERLAPPED`, data referenced by SQEs) referenced by a pending operation must not be freed until that operation's completion has been processed. | defense against a known defect class |
| `REQ-RT-13` | Mandatory | Calling `stop` or `close` multiple times or concurrently from multiple threads must execute the stop/close procedure exactly once. | public API contract |
| `REQ-RT-14` | Recommended | Runtime shutdown and destruction must release all owned resources without intentional leaks (no-op deleters). | New work |
| `REQ-RT-15` | Mandatory | Every call site invoking user code inside the runtime and every job submitted by the runtime to the `thread_system` pool (name resolution and user-offloaded jobs) must catch both `std::exception` derivatives and all other exceptions (`...`), so that no exception ever reaches the `thread_system` worker loop or the runtime loop. |  |
| `REQ-RT-16` | Mandatory | The runtime must not restart a `thread_system` pool after stopping it; if it needs to run again, it must create a new pool. |  |
| `REQ-RT-17` | Mandatory | The runtime must provide a mode that drives the event loop on the calling thread—one step at a time or until no work remains—without a `thread_system` pool. | without this, REQ-RT-02, 03, 06, 11 and REQ-IO-04 cannot be tested deterministically |
| `REQ-RT-18` | Mandatory | Runtime timers and deadlines must read the current time from an injectable monotonic clock. | without this, REQ-TMR-02, 03, 06 cannot be tested deterministically |
| `REQ-RT-19` | Mandatory | The runtime must have a replaceable layer (syscall seam) for socket and multiplexing system calls. | without this, REQ-IO-02–05, 11, 14 and REQ-BUF-03 cannot be tested |
| `REQ-RT-20` | Recommended | The number of threads used by the runtime must not grow proportionally with the number of open client, server, or connection objects. | operational quality |
| `REQ-RT-21` | Recommended | The amount of work an event loop iteration spends on a single connection must be bounded, so that other connections' events are still processed even when one connection is continuously ready. | operational quality |
| `REQ-RT-22` | Mandatory | The runtime and execution environment (the object owning the loop thread provider and resolution/offloading pool, `runtime-architecture.md` §3.1.1) must never detach any thread, and after the execution environment destructor returns, zero threads created by that execution environment may remain. | needed to test mandatory requirement `REQ-TST-07`). New work |
| `REQ-RT-23` | Mandatory | If an execution environment is destroyed on a non-user thread (any runtime's loop thread, inside `run_once`, inside a user callback, or any execution environment's loop worker, pool worker, reaper thread, or offloaded job), the runtime must detect this and emit a diagnostic. | mechanism to surface violations of REQ-RT-22 |
| `REQ-RT-24` | Mandatory | An execution environment must be destructible on a user thread (`ADR-003` §1), and if attached runtimes still exist at that point, it must stop all of them, join every thread it created, and then return. |  |
| `REQ-RT-25` | Mandatory | After an execution environment is destroyed, method calls and releases on any remaining runtime, component, or session handles must not access freed memory and must return defined results per method (creation and `start` return "execution environment shut down" error; session send returns "connection closed" error; stop-family operations such as `stop` and `wait_for_stop` succeed). | defense against a known use-after-free class |
| `REQ-RT-26` | Mandatory | Creating a runtime from an execution environment during or after its destruction must fail with an "execution environment shut down" error and must not spawn any threads. |  |
| `REQ-RT-27` | Mandatory | If a cycle forms in which reaper threads attempt to destroy each other's execution environments (e.g., two legacy-style components each hold the last handle to the other in callbacks and drop them inside their respective callbacks), the runtime must detect the cycle and emit a diagnostic. | same criterion as REQ-RT-23: mechanism to surface violations of REQ-RT-22; conditional, see Related |
| `REQ-IO-01` | Mandatory | The runtime must provide a multiplexing backend on each of Linux, macOS, and Windows that receives readiness or completion notifications for many sockets in a single wait call. |  |
| `REQ-IO-02` | Mandatory | Readiness-notification backends must not lose subsequent notifications when readable or writable data remains after handling a notification. |  |
| `REQ-IO-03` | Mandatory | When an operation attempted after a readiness notification fails with `EAGAIN`/`EWOULDBLOCK`, the runtime must not treat it as an error and must wait for the next notification. |  |
| `REQ-IO-04` | Mandatory | A late event for a closed fd (handle) must not be delivered to a different connection newly opened with the same descriptor number. | memory safety and misdelivery prevention |
| `REQ-IO-05` | Mandatory | On Linux, `close` must never be retried on the same fd after any error including `EINTR`; on other POSIX platforms, `close` error handling must be defined per platform and centralized in a single wrapper. | defense against a known defect |
| `REQ-IO-06` | Mandatory | On POSIX platforms, every socket created or accepted by the runtime must be non-blocking and close-on-exec before use. |  |
| `REQ-IO-07` | Recommended | On platforms whose creation syscalls accept flags, non-blocking and close-on-exec flags for sockets, eventfd, timerfd, etc. must be passed atomically at creation time. | man page recommendation |
| `REQ-IO-08` | Mandatory | A listener must not close when `accept` returns transient errors (`EAGAIN`, `ECONNABORTED`, and network errors that the Linux man page directs callers to retry), and must continue waiting for subsequent connections. | defense against remotely triggerable denial of service |
| `REQ-IO-09` | Recommended | When the process fd limit (`EMFILE`) or system limit (`ENFILE`) is reached, the listener must not spin in a busy loop retrying `accept` without waiting. |  |
| `REQ-IO-10` | Mandatory | The runtime must prevent `SIGPIPE` from being delivered to the process when writing to a peer-closed socket, without modifying process-global signal disposition. | defense against remotely triggerable process termination |
| `REQ-IO-11` | Mandatory | When a multiplexing wait call or socket syscall fails with `EINTR`, the runtime must not treat it as an error and must retry (`close` follows REQ-IO-05). |  |
| `REQ-IO-12` | Mandatory | Asynchronous connect on POSIX platforms must determine success or failure via `SO_ERROR` after writable readiness. |  |
| `REQ-IO-13` | Mandatory | (When using `AcceptEx`/`ConnectEx` on Windows) Connections created this way must set `SO_UPDATE_ACCEPT_CONTEXT` / `SO_UPDATE_CONNECT_CONTEXT` before address queries, `shutdown`, or socket options are used. | conditional: when §4.1 selects IOCP `AcceptEx`/`ConnectEx |
| `REQ-IO-14` | Mandatory | (For a Windows completion-notification backend) Each operation's `OVERLAPPED` and buffer must be freed exactly once: after dequeuing the completion packet when a packet will arrive, or at the point it is determined that no packet will arrive. | conditional: when §4.1 selects the IOCP completion model; defense against a known use-after-free defect |
| `REQ-IO-15` | Mandatory | (When using `io_uring` on Linux) In environments where `io_uring` cannot be created (`EPERM`, `ENOSYS`, etc.), the runtime must provide the same functionality via `epoll`. | conditional: when §4.1 selects `io_uring |
| `REQ-IO-16` | Mandatory | Even after receiving notification that the peer closed its write direction (`EPOLLRDHUP`/`EPOLLHUP`, `EV_EOF`), the runtime must deliver all remaining data in the receive buffer to the user before signaling EOF. | data loss prevention |
| `REQ-IO-17` | Mandatory | A graceful close request must hand off all already-accepted outbound data on that connection to the kernel before closing the send direction. | defect consumers actively work around). New work |
| `REQ-IO-18` | Recommended | The runtime must provide an immediate abort close (`abort()`, plus internal `abort(reason)`) that discards queued outbound data and tears down the connection immediately, emitting one error notification before the close notification. |  |
| `REQ-IO-19` | Optional | The runtime must provide half-close (closing only the send direction while continuing to receive). | no consumer usage evidence |
| `REQ-IO-20` | Mandatory | Name resolution must be an asynchronous operation that blocks neither the event loop thread nor the thread calling a public method. | blocking the loop stalls every connection on that loop |
| `REQ-IO-21` | Recommended | The runtime must support binding, connecting, sending, and receiving over IPv6 addresses. | New work |
| `REQ-IO-22` | Recommended | When name resolution returns multiple addresses, connect must try subsequent addresses sequentially if the first fails. |  |
| `REQ-IO-23` | Optional | The runtime must provide RFC 8305 connection attempts (concurrent AAAA and A queries, inter-attempt delay). | deferring does not block other requirements |
| `REQ-IO-24` | Mandatory | Except for calls in the "Blocking Allowlist" below when invoked from an external thread, no public method may block waiting for network responses, progress of another thread, or elapsed time. |  |
| `REQ-IO-25` | Recommended | The runtime must provide a path to configure `TCP_NODELAY` and `SO_KEEPALIVE` (plus platform-supported keepalive timing values) on connected sockets. | New work |
| `REQ-IO-26` | Mandatory | The runtime must provide asynchronous UDP receive (including sender address) and send to a specified address. | functionality consumers actively use |
| `REQ-IO-27` | Recommended | The runtime must provide an entry point that adopts a caller-opened TCP socket handle together with an initial callback bundle (receive, error, close) and wraps it as a connection object. | alternative path exists, so not Mandatory |
| `REQ-IO-28` | Optional | The runtime must support a configuration with multiple listeners on the same port to distribute accepts across threads. |  |
| `REQ-IO-29` | Recommended | Runtime documentation must state that using a parent process's runtime objects in a child process created by `fork` is not supported. |  |
| `REQ-TMR-01` | Mandatory | The runtime must provide cancellable one-shot timers that do not occupy a thread while waiting. |  |
| `REQ-TMR-02` | Mandatory | The result of cancelling a timer must accurately indicate whether its handler will be invoked as expired or as cancelled. |  |
| `REQ-TMR-03` | Mandatory | The runtime must support resetting a timer's expiry time, and an expiry from the prior schedule must never be delivered as the new schedule. |  |
| `REQ-TMR-04` | Mandatory | Timers and deadlines must operate on a monotonic clock unaffected by system wall-clock adjustments. |  |
| `REQ-TMR-05` | Recommended | The cost of inserting and cancelling a timer must grow sub-linearly with the number of active timers. | operational quality |
| `REQ-TMR-06` | Mandatory | The runtime must provide per-connection deadlines for connect establishment, read idle, write stall, overall idle, and close wait, terminating the connection with a defined error upon expiry. | defense against known resource-exhaustion attacks; values owned by SEC). New work |
| `REQ-BUF-01` | Mandatory | All outbound data on a connection (plaintext, TLS, upper-layer protocol frames) must pass through a single send queue for that connection before being written to the socket. | Hard to reverse (buffer ownership |
| `REQ-BUF-02` | Mandatory | Data accepted via `send` on a connection must be delivered to the peer in the order accepted, without interleaving bytes from different `send` calls. | public API contract and actual consumer need). Counted as new work because existing code does not meet it |
| `REQ-BUF-03` | Mandatory | The send queue must continue writing after short writes until all accepted bytes have been transmitted. |  |
| `REQ-BUF-04` | Mandatory | Modifying or freeing the caller's buffer immediately after `send` returns must not alter the transmitted data. | public API contract |
| `REQ-BUF-05` | Mandatory | The runtime must support a per-connection (including UDP socket) upper bound on pending send bytes, and any `send` that would exceed the bound must not be enqueued. | defense against memory exhaustion by slow readers). New work (not compatibility with existing behavior). Defaults and overflow policy are in §4.9 and §5.1 |
| `REQ-BUF-06` | Recommended | The runtime must provide a signal notifying the caller once when pending send bytes cross above a high watermark and once when they drop below a low watermark. | New work |
| `REQ-BUF-07` | Mandatory | Per-connection received data buffered by the runtime and not yet delivered to user callbacks must not exceed a byte-based upper bound. | memory exhaustion defense). New work (byte-based). Action on reaching the limit is in §4.9; values in §5.1 |
| `REQ-BUF-08` | Mandatory | The runtime must support a per-listener upper bound on concurrent connections, and once reached must not deliver new connections to the user. | defense against connection flood attacks). New work (TCP). Behavior on reaching the cap is fixed by `REQ-SEC-04` row 1 as "accept and immediately close without delivering to user" (`ADR-006` §4). Values in §5.1 |
| `REQ-BUF-09` | Mandatory | The number of unexecuted jobs submitted by the runtime to the `thread_system` pool must remain within a runtime-tracked upper bound, and runtime backpressure/limits must not rely on pool queue limits or queue-full policies. |  |
| `REQ-BUF-10` | Recommended | The runtime must provide a per-connection mechanism to pause and resume receiving, and must not invoke the connection's receive callback while paused. | New work |

### `api-migration.md`

| ID | Level | Requirement (First Sentence or Title) | Level Condition |
|----|-------|---------------------------------------|-----------------|
| `REQ-API-01` | Mandatory | The new module must provide the public members and callback type aliases of `i_network_component`, `i_protocol_client`, `i_protocol_server`, `i_session`, `connection_observer`, `callback_adapter`, and `null_connection_observer` such that consumer code compiles without modifying a single character. |  |
| `REQ-API-02` | Mandatory | The new module must preserve the `create_client`/`create_server` names on `tcp_facade`, `udp_facade`, `websocket_facade`, and `http_facade`, as well as the names and types of configuration struct fields used by consumers. |  |
| `REQ-API-03` | Mandatory | The new module must not add pure virtual functions to `i_network_component`, `i_protocol_server`, `i_protocol_client`, or `i_session`. Any added member must be a virtual function with a default implementation. |  |
| `REQ-API-04` | Mandatory | Headers installed by the new module must not include asio headers and must not contain asio types in their declarations. |  |
| `REQ-API-05` | Recommended | The new module should classify installed headers into a documented list of public headers and private headers, and either not install private headers or install them only under a separate path explicitly marked as carrying no compatibility guarantee. |  |
| `REQ-API-06` | Mandatory | If the new module retains the name `kcenon::network::session::messaging_session`, the dynamic type of every session passed to a plaintext TCP server's connection callback must be that type; if it does not retain the name, that name must not be defined anywhere. |  |
| `REQ-API-07` | Mandatory | The new module must provide a means to register per-session receive, error, and close callbacks solely through the public interface, without downcasting to a concrete session type. |  |
| `REQ-API-08` | Recommended | The new module should not define any names in the global `network_system` namespace. |  |
| `REQ-API-09` | Optional | The new module may provide a public entry point without asio types that adopts an OS-level accepted socket handle as a session. |  |
| `REQ-API-10` | Mandatory | Functions in the public interfaces and facades must not allow exceptions to escape; failures must be reported via `Result` errors or error callbacks. |  |
| `REQ-API-11` | Mandatory | `Result<T>` and `VoidResult` in the public API must be the exact same type as `kcenon::common::Result<T>` regardless of build options. |  |
| `REQ-API-12` | Mandatory | The error value type passed to callbacks must be `std::error_code`, and `message()` on every error value passed by the library must be non-empty. |  |
| `REQ-API-13` | Recommended | Error codes in `Result` should use only named constants from the `common_system` error-code table and must not be used for situations that contradict their documented meanings in that table. |  |
| `REQ-API-14` | Mandatory | Every field in a public configuration struct must take effect in behavior, and receiving a value that cannot be applied must cause creation or startup to return an error—distinguishing unsupported values with `operation_not_supported` and out-of-range or mutually inconsistent values with `invalid_argument`. |  |
| `REQ-API-15` | Mandatory | The bytes passed to a single `send` call on a connection must be transmitted contiguously without interleaving with the bytes of another `send`. |  |
| `REQ-API-16` | Mandatory | When a single thread invokes a second `send` after a preceding `send` has returned, the bytes of the two calls must be transmitted in call order. |  |
| `REQ-API-17` | Mandatory | A successful return from `send` must mean "the data was accepted into the send queue" and must not be changed to mean "transmission to the peer has completed." |  |
| `REQ-API-18` | Mandatory | If data that was accepted fails to transmit, the connection must notify the consumer via its error callback or close callback. |  |
| `REQ-API-19` | Mandatory | A `send` call rejected due to the send-queue limit must return an error whose value is distinct from the error returned when sending on a closed connection. |  |
| `REQ-API-20` | Recommended | If send-completion notification is provided, it should be added under a new name without changing existing `send` or callback signatures. |  |
| `REQ-API-21` | Mandatory | Receive callbacks for TCP transports (plaintext and TLS) must deliver unframed byte chunks in the order received, the library must neither prepend nor strip length prefixes, and public header comments must state this. |  |
| `REQ-API-22` | Mandatory | All public methods (including callback setters and `wait_for_stop`) must be free of data races when called concurrently from multiple threads. |  |
| `REQ-API-23` | Mandatory | A public method must not begin executing a user callback on the calling thread before the call returns. |  |
| `REQ-API-24` | Mandatory | Callbacks for a single connection must execute one at a time, with the connected notification preceding the first receive notification and the disconnected/closed notification coming last (connections ended by component shutdown or execution-environment destruction receive neither error nor close notifications). |  |
| `REQ-API-25` | Mandatory | If a server's connection callback replaces the receive and error callbacks of that session, the new callbacks must receive data starting from the very first received byte of that session. |  |
| `REQ-API-26` | Mandatory | After a server's `stop()` called from an external thread (a thread neither driving any runtime loop nor inside any runtime callback) returns, no callback of that server or its sessions may newly start, and `stop()` must return only after any already-running callback has finished (calls from internal threads are covered by `REQ-API-27`). |  |
| `REQ-API-27` | Mandatory | Server/client `stop()` and session `close()` called from inside a callback must return without deadlocking. |  |
| `REQ-API-28` | Mandatory | Even after a server is stopped or destroyed, calls to `send`, `close`, `is_connected`, and `id` on an `i_session` held by a consumer must return defined results (`send` returns an error, `is_connected` returns `false`) and must not cause memory errors. |  |
| `REQ-API-29` | Recommended | The library should release user callbacks registered on a session when the session ends or the server stops. |  |
| `REQ-API-30` | Mandatory | Public documentation must specify under a single rule whether each facade's creation function starts connecting/listening and what calling `start` again on an already-started object returns, and tests must lock in that rule. |  |
| `REQ-API-31` | Mandatory | The library must catch any exception thrown by a user callback regardless of whether it derives from `std::exception`, and under the default policy close only that connection and notify its error callback once with a "callback exception" error value distinct from other errors. |  |
| `REQ-API-32` | Recommended | The public API should provide a means to register a user exception handler that chooses "keep connection" or "close connection" instead of the default policy when a callback throws. |  |
| `REQ-API-33` | Mandatory | `try_wait_for_stop()` called from an internal thread (any thread that is not an external thread, `REQ-API-26`) must not block and must return a "cannot wait in this context" error distinct from other errors. |  |
| `REQ-API-34` | Mandatory | The public API must provide a means to accept a user-created runtime instance so that multiple servers and clients share that single runtime. | The rationale for Mandatory is the test seam: if public components cannot accept a user-created runtime, servers and clients cannot be tested deterministically with caller-driven execution (`REQ-RT-17`, Mandatory) and injected clocks (`REQ-RT-18`, Mandatory) (Convention Section 3: indispensable for testing other mandatory requirements). `REQ-RT-20` is Recommended and is not the Mandatory basis; thread sharing is an accompanying benefit |
| `REQ-API-35` | Mandatory | Public documentation must include a table stating, for every public call (component `stop()`, releasing the last handle to a component, `wait_for_stop()`, runtime `stop()` and last release, execution-environment destruction, session `close()`, `send()`, `start()`, callback setters, and query methods), whether it blocks on external threads and on internal threads. |  |
| `REQ-API-36` | Recommended | The "Unsupported Usage" section of the public documentation should document both destroying an execution environment from a non-user thread (internal thread, caller-driven driving thread, or any execution-environment thread: pool worker, offloaded task, or reaper thread) and releasing the last handle to a legacy-form component on a forbidden path defined by the design (ADR-041 item 3, ADR-009 3-10), stating that both terminate the process after diagnostics. |  |
| `REQ-API-37` | Mandatory | `void wait_for_stop()` called from an internal thread must return immediately without blocking and emit a diagnostic log. |  |
| `REQ-MIG-01` | Mandatory | Linking a CMake target that uses only legacy `network_system` and a CMake target that uses only the new module into the same executable must not produce duplicate symbols, ODR violations, or CMake target name collisions (the unit of coexistence is the target; including headers from both modules in the same translation unit is not supported). |  |
| `REQ-MIG-02` | Mandatory | Consumers must be able to distinguish during CMake configuration whether a found package is legacy `network_system` or the new module. |  |
| `REQ-MIG-03` | Mandatory | For every release, the new module must ensure that the CMake project version, the installed package version file, the vcpkg port version, and the git tag all carry the exact same version number. |  |
| `REQ-MIG-04` | Recommended | The new module should expose its version number via preprocessor macros in a public header. |  |
| `REQ-MIG-05` | Mandatory | Consumers must be able to use the entire public API solely through the installed package (`find_package`), without referencing the provider's build directory or source tree paths. |  |
| `REQ-MIG-06` | Mandatory | The new module must provide a migration guide documenting, for every consumer usage item in Appendix A, its disposition in the new module (unchanged, changed, removed) and how to update it. |  |
| `REQ-MIG-07` | Mandatory | The new module must provide a catalog of every item whose behavior differs from the legacy implementation (suspected defect fixes, newly added controls, default value changes), listing for each item the legacy behavior, the new behavior, the consumer impact, and the test locking it in. |  |
| `REQ-MIG-08` | Mandatory | For every release, the new module must publish a known-defects list (identifier, affected versions, severity, workaround, fixed-in version) as a release artifact. |  |
| `REQ-MIG-09` | Mandatory | The new module must maintain its changelog in a single file, classify each release entry as breaking or non-breaking, and link every entry to its corresponding code change or test. |  |
| `REQ-MIG-10` | Mandatory | Any release containing a change judged "Breaking" under Section 2.0 must increment the major version number. |  |
| `REQ-MIG-11` | Recommended | Before removing any public name, the new module should ship at least one minor release containing both a `[[deprecated]]` annotation naming the replacement and a changelog entry. |  |
| `REQ-MIG-12` | Mandatory | During the migration period, no change that breaks public headers or public behavior may be committed to the default branch of the legacy `network_system` repository. |  |
| `REQ-MIG-13` | Recommended | The new module should emit immutable tags for each release, and the default branch fetched by consumers should match the latest release. |  |
| `REQ-MIG-14` | Mandatory | Any change modifying public headers must pass compilation of the consumer usage corpus (`REQ-API-01`) against the new headers before merging, and impact analysis must not stop at name search. |  |
| `REQ-MIG-15` | Recommended | The new module should maintain a job that attempts to build the pinned commits of all 7 code consumers against the new module and record the results in a table on every release. |  |
| `REQ-MIG-16` | Recommended | On every release, the new module should publish per-platform test execution results and sanitizer execution results as verification evidence. |  |
| `REQ-MIG-17` | Mandatory | Before halting updates to or archiving the legacy `network_system` repository, it must be recorded that each of the 7 code consumers in Appendix A either builds against the new module or has removed its `network_system` dependency. |  |

### `tls-protocol-security.md`

| ID | Level | Requirement (First Sentence or Title) | Level Condition |
|----|-------|---------------------------------------|-----------------|
| `REQ-TLS-01` | Mandatory | The TLS layer must not depend on asio or `asio::ssl`. |  |
| `REQ-TLS-02` | Mandatory | Condition: When using an integration model where the application moves ciphertext (BIO pair, memory BIO), the TLS layer must determine the next action from three signals: the return value of each OpenSSL I/O call, the `SSL_get_error` result, and any increase in pending ciphertext on the output side before vs. after the call. |  |
| `REQ-TLS-03` | Mandatory | Every TLS operation — handshake, read, write, and shutdown — must handle both `SSL_ERROR_WANT_READ` and `SSL_ERROR_WANT_WRITE`. |  |
| `REQ-TLS-04` | Mandatory | When `SSL_write` returns `WANT_READ` or `WANT_WRITE`, it must be retried with the same data and length, and no other plaintext may be passed to `SSL_write` until that write completes. |  |
| `REQ-TLS-05` | Mandatory | Determining whether "data is available to read" must account for unprocessed data remaining in the SSL object and input BIO, not only socket-readable events. |  |
| `REQ-TLS-06` | Mandatory | When linking against OpenSSL 3.x, clear the calling thread's error queue before each TLS I/O call, and execute the call, `SSL_get_error`, and error-reason extraction on the same thread with no intervening OpenSSL calls. |  |
| `REQ-TLS-07` | Mandatory | At most one execution flow at a time may access a given `SSL` object and its attached BIOs. |  |
| `REQ-TLS-08` | Mandatory | An `SSL_CTX` must not be mutated after `SSL` objects have been created from it; certificate or trust-anchor rotation must apply to new connections via a new `SSL_CTX`. |  |
| `REQ-TLS-09` | Mandatory | Upon `SSL_ERROR_SSL` or `SSL_ERROR_SYSCALL`, the connection must be terminated as failed even if no error reason is present, and neither `SSL_shutdown` nor any further TLS I/O may be called on that connection afterward. |  |
| `REQ-TLS-10` | Mandatory | Interpret `SSL_shutdown` return value 1 as shutdown complete, 0 as in progress without calling `SSL_get_error`, and only for negative return values call `SSL_get_error` to retry on `WANT_READ`/`WANT_WRITE` or fail otherwise. | Verification needed** (`ASM-40 |
| `REQ-TLS-11` | Mandatory | On a graceful close, send `close_notify` before closing the local write direction (except when an error alert has already been sent). |  |
| `REQ-TLS-12` | Mandatory | When transport EOF arrives without a prior `close_notify`, return a "truncation" outcome to the application distinct from graceful close. |  |
| `REQ-TLS-13` | Recommended | The default shutdown mode should be bidirectional (waiting for the peer's `close_notify`); fast shutdown without waiting should be used only when explicitly selected by the caller. |  |
| `REQ-TLS-14` | Mandatory | When a TLS handshake exceeds its time limit, the connection's TLS state and transport must be cleaned up, and any late-arriving handshake completion must not touch freed state. |  |
| `REQ-TLS-44` | Mandatory | A TLS connection that terminates without sending `close_notify` (due to abort, component stop, connection error, or deadline expiry) must not report "graceful close" to the application. |  |
| `REQ-TLS-15` | Mandatory | TLS clients on all implemented transports must verify the server certificate chain by default and terminate the handshake if verification fails. |  |
| `REQ-TLS-16` | Mandatory | TLS clients must verify the target hostname or IP address against the server certificate by default, and must refuse to start the connection if the expected identity is empty. |  |
| `REQ-TLS-17` | Mandatory | TLS clients must send SNI by default when connecting by hostname. |  |
| `REQ-TLS-18` | Mandatory | Verification success must include confirming that the peer actually presented a credential (certificate), and a server configured for mandatory client authentication must reject clients that present no certificate. |  |
| `REQ-TLS-19` | Mandatory | TLS policy values of the same name (verification enabled/disabled, mandatory vs. optional mTLS, minimum version) must map to the same OpenSSL settings across all transports. |  |
| `REQ-TLS-20` | Recommended | Disabling certificate verification or hostname verification should not be selectable via default arguments or a `bool` parameter, and should be selectable only through a dedicated API whose name makes the insecurity explicit. |  |
| `REQ-TLS-21` | Recommended | If loading trust anchors yields zero anchors, report an error. |  |
| `REQ-TLS-22` | Mandatory | Clients must provide at least one configurable certificate revocation checking mechanism (CRL checking or OCSP stapling verification). | New work (existing implementation has no revocation checking; no related claims in R2 Section 2.6 |
| `REQ-TLS-23` | Mandatory | Must not negotiate SSL 2.0, SSL 3.0, TLS 1.0, TLS 1.1, or DTLS 1.0. |  |
| `REQ-TLS-24` | Mandatory | Must support TLS 1.3 and negotiate TLS 1.3 when both 1.2 and 1.3 are mutually supported. |  |
| `REQ-TLS-25` | Mandatory | In TLS 1.2 and DTLS 1.2, clients must not offer and servers must not select static RSA key exchange, non-ephemeral FFDH, or ephemeral FFDHE cipher suites. |  |
| `REQ-TLS-26` | Mandatory | When TLS 1.2 is permitted, support `renegotiation_info` and `extended_master_secret`, and clients must terminate connections to servers that do not confirm `renegotiation_info`. |  |
| `REQ-TLS-27` | Recommended | Renegotiation in TLS 1.2 and below should be disabled by default. |  |
| `REQ-TLS-28` | Recommended | TLS-level compression should not be used. |  |
| `REQ-TLS-29` | Recommended | OpenSSL security level should be at least 2. |  |
| `REQ-TLS-30` | Mandatory | The build must accept only OpenSSL versions within their support window and fail at configure time if the version is below the chosen minimum. |  |
| `REQ-TLS-31` | Mandatory | The TLS layer must build without deprecation warnings and exhibit identical security behavior across all supported OpenSSL versions. |  |
| `REQ-TLS-32` | Mandatory | Release builds must not contain code that installs a keylog callback. | New work |
| `REQ-TLS-33` | Mandatory | In release configurations, setting the `SSLKEYLOGFILE` environment variable must not write TLS secrets. | Verification needed** (`ASM-48 |
| `REQ-TLS-34` | Mandatory | Condition: If the server issues stateless session tickets, rotate ticket encryption keys on a defined schedule, destroy expired keys, and keep ticket lifetime shorter than key lifetime. |  |
| `REQ-TLS-35` | Mandatory | Condition: If the client performs session resumption, it must not use a ticket more than 7 days after issuance. |  |
| `REQ-TLS-36` | Mandatory | 0-RTT (early data) must be disabled by default, and enabling it must be allowed only when the application protocol explicitly defines replay-safe usage. |  |
| `REQ-TLS-37` | Mandatory | DTLS servers must enable cookie exchange by default. | New work |
| `REQ-TLS-38` | Mandatory | Condition: If using the `DTLSv1_listen` path, cookies must be generated and verified by binding the client address with an integrity value derived from a server secret key. |  |
| `REQ-TLS-39` | Mandatory | Must support DTLS 1.2, and if DTLS 1.3 is also enabled, must prefer negotiating DTLS 1.3. |  |
| `REQ-TLS-40` | Mandatory | A DTLS server configured to allow DTLS 1.3 must not use `DTLSv1_listen`. |  |
| `REQ-TLS-41` | Mandatory | For each DTLS connection, schedule a timer for the next timeout reported by OpenSSL and invoke OpenSSL's event-handling function upon expiry. |  |
| `REQ-TLS-42` | Mandatory | DTLS ciphertext delivery must preserve datagram boundaries. |  |
| `REQ-TLS-43` | Mandatory | An in-house QUIC stack must use only TLS 1.3 via OpenSSL 3.5+ third-party QUIC TLS APIs and call an `SSL_read` variant whenever a post-handshake CRYPTO frame is received. |  |
| `REQ-PRT-01` | Mandatory | Once a decision is made to implement a protocol, before implementation begins, an exhaustive inventory of all MUST and MUST NOT statements in the relevant RFCs (including sections not read by R8) must be produced and added as requirements in this document. |  |
| `REQ-PRT-02` | Mandatory | Every protocol parser must parse length and count fields without integer overflow and reject values exceeding limits before allocating memory. |  |
| `REQ-PRT-03` | Mandatory | Requests whose body length cannot be determined (both `Transfer-Encoding` and `Content-Length` present, `chunked` not the final transfer coding, invalid `Content-Length`, or HTTP/1.0 message with `Transfer-Encoding`) must receive 400 and have the connection closed. |  |
| `REQ-PRT-04` | Mandatory | If the peer closes or the receive timeout expires before a `Content-Length`-delimited body is completely received, report the message as incomplete and close the connection. |  |
| `REQ-PRT-05` | Mandatory | Requests with malformed header syntax (whitespace between field name and colon, whitespace-prefixed line between start-line and first header, CR/LF/NUL inside field values, obs-fold, or bare CR) must be rejected with 400. |  |
| `REQ-PRT-06` | Mandatory | HTTP/1.1 requests with a missing, duplicate, or invalid `Host` header must be rejected with 400, and for absolute-form request targets the host from the request target must be used instead of the received `Host` header. |  |
| `REQ-PRT-07` | Mandatory | Respond with 4xx for header fields or header sections exceeding processing limits, 414 for request targets exceeding limits, and 413 for bodies exceeding limits; never ignore overflowing headers and continue processing. |  |
| `REQ-PRT-08` | Mandatory | Outbound HTTP field names and values must not contain CR, LF, or NUL. | Verification needed** (`ASM-58 |
| `REQ-PRT-09` | Mandatory | The server must either consume the entire request body or close the connection after responding, respond to pipelined requests in the order received, and upon receiving the `close` connection option, close the connection after responding to that request without processing subsequent requests. |  |
| `REQ-PRT-48` | Mandatory | The client must not determine the body length of a response containing both `Transfer-Encoding` and `Content-Length` using `Content-Length`. |  |
| `REQ-PRT-49` | Mandatory | The client must treat a response without `Transfer-Encoding` that has an invalid `Content-Length` as an unrecoverable error. |  |
| `REQ-PRT-50` | Mandatory | If the server closes the connection or the receive timeout expires before a `Content-Length`-delimited response body is completely received, the client must report the response as incomplete and close the connection. |  |
| `REQ-PRT-51` | Mandatory | The client must reject responses with malformed header syntax (whitespace-prefixed line between start-line and first header, CR/LF/NUL in field values, or bare CR). |  |
| `REQ-PRT-52` | Mandatory | The client must treat an HTTP/1.0 response containing `Transfer-Encoding` as a message with invalid framing and close the connection after handling it. |  |
| `REQ-PRT-53` | Mandatory | The client must enforce the `REQ-SEC-04` limits (rows 29–34 and 41) on response status-line length, header section size, header field count, body size, chunk extension length, chunk line length, and response header receive time, failing the response and closing the connection when exceeded. | New work |
| `REQ-PRT-54` | Mandatory | The client must not send a `Content-Length` header in a request that contains `Transfer-Encoding`. |  |
| `REQ-PRT-57` | Mandatory | The client must not send a request line containing CR, LF, NUL, or SP in the method or request target (Revision 10). | Verification needed** (`ASM-58`). New work |
| `REQ-PRT-10` | Mandatory | If a field name or value violates RFC 9113 §8.2.1 forbidden character rules or a message is malformed (connection-specific headers, pseudo-header order/duplication/undefined/missing required, excluding CONNECT), terminate that stream with a `PROTOCOL_ERROR` stream error. |  |
| `REQ-PRT-11` | Mandatory | Received field blocks must be decompressed to completion even if they will be discarded, or else the connection must be closed; impose an upper bound on additional bytes processed after exceeding the header limit and close the connection if that bound is exceeded. |  |
| `REQ-PRT-12` | Mandatory | The HPACK decoder must limit integer and string-literal lengths and treat overlong integer encodings, dynamic table size updates exceeding the protocol limit, and out-of-range indices as decoding errors. |  |
| `REQ-PRT-13` | Mandatory | If a frame length exceeds the advertised `SETTINGS_MAX_FRAME_SIZE` or frame-type limit, or is too short for required data, treat it as `FRAME_SIZE_ERROR`; treat `SETTINGS`/`PING` length and stream-identifier violations as connection errors. | Stream-identifier portion **Verification needed** (`ASM-58 |
| `REQ-PRT-14` | Mandatory | Treat another frame or a frame for another stream interleaved within a field block, unexpected stream identifiers, or `RST_STREAM` on an idle stream as `PROTOCOL_ERROR` connection errors, and never send `RST_STREAM` in response to `RST_STREAM`. | C217 portion **Verification needed** (`ASM-58 |
| `REQ-PRT-15` | Mandatory | Upon receiving `HEADERS` that would exceed the advertised concurrent-stream limit, treat it as a `PROTOCOL_ERROR` or `REFUSED_STREAM` stream error. |  |
| `REQ-PRT-16` | Mandatory | Terminate the stream or connection if `WINDOW_UPDATE` or `SETTINGS_INITIAL_WINDOW_SIZE` would cause a flow-control window to exceed 2^31-1; treat a zero-increment `WINDOW_UPDATE` as a stream error (for a stream window) or connection error (for the connection window); and account for all flow-controlled frames against the connection window. |  |
| `REQ-PRT-17` | Mandatory | The server must send `WINDOW_UPDATE` only for bytes consumed by the application so that buffered receive body data per stream does not exceed its limit. |  |
| `REQ-PRT-18` | Mandatory | Track per-connection consumption of response-cost-inducing frames (`SETTINGS`, `PING`, small frames, empty frames, `PRIORITY` changes) and terminate the connection with `ENHANCE_YOUR_CALM` when a configured limit is exceeded. | New work |
| `REQ-PRT-19` | Mandatory | Keep streams reset by either client or server in the concurrent-stream accounting until application processing finishes, and limit the count and rate of server-sent `RST_STREAM` frames. | New work |
| `REQ-PRT-20` | Mandatory | Close the TCP connection after sending `GOAWAY` due to an error, continue minimal processing of `HEADERS`-family frames after `GOAWAY` to keep compression state synchronized, and on the server treat client-sent `PUSH_PROMISE` as a `PROTOCOL_ERROR` connection error. |  |
| `REQ-PRT-21` | Mandatory | HTTP/2 over TLS must not compress secrets and attacker-controlled data in the same compression dictionary and must not use TLS compression. |  |
| `REQ-PRT-22` | Mandatory | Condition: If HTTP/2 is implemented via an external library (e.g., nghttp2), use a version at or above the releases containing known DoS fixes and pass the tests for `REQ-PRT-11`, `-15`, `-18`, and `-19` using that library's limit settings. |  |
| `REQ-PRT-23` | Mandatory | The server must close the connection upon receiving an unmasked client frame; the client must close the connection upon receiving a masked server frame; the server must not mask frames; and the client must draw a fresh masking key for each frame from a strong entropy source. |  |
| `REQ-PRT-24` | Mandatory | Fail the connection when a frame header violates protocol rules (most significant bit of 64-bit length is 1, non-minimal length encoding, unnegotiated RSV bits, unknown opcode, or control frame exceeding 125 bytes or fragmented). |  |
| `REQ-PRT-25` | Mandatory | Fail the connection if a text message or Close reason is not valid UTF-8. |  |
| `REQ-PRT-26` | Mandatory | Enforce limits on frame size and reassembled message size, discarding data and failing the connection before the limit is exceeded. |  |
| `REQ-PRT-27` | Mandatory | Handle Close frames per RFC 6455 §5.5.1 (reply with Close, send no data frames afterward, never send status codes 1005/1006/1015, and have the server close TCP immediately), and reply with Pong to any Ping received before Close. |  |
| `REQ-PRT-28` | Mandatory | The client must verify `Sec-WebSocket-Accept`, `Upgrade`, and `Connection` in the handshake response and fail the connection if the response indicates an unrequested extension or subprotocol; the server must respond with an HTTP error and abort the handshake on malformed requests or unsupported versions. | Verification needed** (`ASM-58 |
| `REQ-PRT-29` | Mandatory | `wss://` and secure WebSocket configurations must connect over TLS or fail. | New work |
| `REQ-PRT-30` | Recommended | The server should allow configuring an allowed `Origin` list and respond with 403 to any other `Origin` when the list is configured. |  |
| `REQ-PRT-31` | Mandatory | Condition: If `permessage-deflate` is supported, enforce negotiation rejection/failure conditions, compression bit rules, and window-size rules per RFC 7692 §6–§7. |  |
| `REQ-PRT-55` | Mandatory | Fail the connection upon receiving a message-fragment ordering violation (a continuation frame with no fragmented message in progress, or a new text/binary frame before an ongoing fragmented message completes) (Revision 10). | New work |
| `REQ-PRT-56` | Mandatory | Fail the connection upon receiving a Close frame with a 1-byte payload or with a forbidden status code (1005, 1006, 1015) (Revision 10). | New work |
| `REQ-PRT-32` | Mandatory | Send no more than 3 times the bytes received from an unvalidated peer address (including new addresses during connection migration and the closing state). | New work |
| `REQ-PRT-33` | Mandatory | Clients must pad datagrams carrying Initial packets to at least 1200 bytes; servers must discard Initial packets in smaller datagrams, pad datagrams carrying ack-eliciting Initial packets to at least 1200 bytes, and not close the connection solely because a datagram fails the size check. |  |
| `REQ-PRT-34` | Mandatory | Address-validation tokens must be unpredictable and integrity-protected; the server must validate tokens, prevent or limit reuse, and generate `NEW_TOKEN` values uniquely per client. |  |
| `REQ-PRT-35` | Mandatory | Respond to each `PATH_CHALLENGE` with one `PATH_RESPONSE`, perform path validation when the peer address changes, and fall back to the last validated address or discard state if validation fails. |  |
| `REQ-PRT-36` | Mandatory | Send Stateless Reset smaller than the triggering packet (absent loop-prevention state) and without amplifying by 3x or more; compare tokens without leaking their values; and never reuse the same token across multiple connection IDs. |  |
| `REQ-PRT-37` | Mandatory | Enforce connection ID count limits, Version Negotiation response count (one per datagram), and transport parameter validation (`TRANSPORT_PARAMETER_ERROR` on invalid values, no duplicates, ignore unknown parameters) per RFC 9000. |  |
| `REQ-PRT-38` | Mandatory | Close the connection with `STREAM_LIMIT_ERROR` or `FLOW_CONTROL_ERROR` when a peer exceeds stream or flow-control limits; buffer at least 4096 bytes of out-of-order CRYPTO data, and close with `CRYPTO_BUFFER_EXCEEDED` if the buffer overflows during the handshake and is not expanded. | CRYPTO portion **Verification needed** (`ASM-58 |
| `REQ-PRT-39` | Mandatory | Count encrypted packets per key to initiate key update before the confidentiality limit, and immediately close with `AEAD_LIMIT_REACHED` if total authentication-failed packets across the connection exceed the integrity limit. |  |
| `REQ-PRT-40` | Mandatory | Do not acknowledge a packet before decryption and frame processing complete, do not send an ACK in response to an ACK-only packet, and terminate the connection with an error upon receiving an ACK for an unsent packet number. |  |
| `REQ-PRT-41` | Mandatory | Enforce per-connection bounds on reassembly buffers, connection ID tracking, pending path-validation responses, and queued outbound frames, and drop packets or close the connection when packets consuming processing cost without progress exceed a limit. | New work |
| `REQ-PRT-42` | Recommended | A UDP messaging server should not automatically send a response larger than the received datagram to an unauthenticated peer. |  |
| `REQ-PRT-43` | Mandatory | Inbound message size limits must apply to the decompressed size, and if the 4-byte length prefix exceeds the limit, terminate the stream before receiving the body. |  |
| `REQ-PRT-44` | Mandatory | Condition: If using the official gRPC library, override unbounded defaults (concurrent streams -1, idle connection `INT_MAX`, connection age `INT_MAX`, send size -1) with values from `REQ-SEC-04`, and do not use plaintext credentials (`InsecureServerCredentials`) by default. |  |
| `REQ-PRT-45` | Recommended | A gRPC server should enforce a minimum interval and strike limit for data-free pings, closing the connection with `GOAWAY` when exceeded. |  |
| `REQ-PRT-46` | Mandatory | Every decompression path handling remote input (gzip, deflate, `permessage-deflate`, LZ4, gRPC message compression) must enforce an output size cap during decompression. |  |
| `REQ-PRT-47` | Mandatory | LZ4 decompression must use only safe functions that accept an output capacity and must not call `LZ4_decompress_fast`. |  |
| `REQ-SEC-01` | Mandatory | Whenever a name or setting implies a secure transport (`wss://`, `https://`, `secure_*` types, `use_tls=true`), TLS must actually be applied or the connection must fail; it must never proceed in plaintext. | New work |
| `REQ-SEC-02` | Recommended | Plaintext transport should be used only when explicitly selected by name by the caller. |  |
| `REQ-SEC-03` | Mandatory | Listeners must bind only to the bind address provided by the caller and report the actually bound address and port. |  |
| `REQ-SEC-04` | Mandatory | All limits and timeouts in the table below must have finite values, all rows except those marked "design-fixed" must be configurable, and exceeding any limit must trigger the action specified in the table. | Mostly new work |
| `REQ-SEC-05` | Mandatory | When one connection hits a limit or fails, processing of other connections on the same server must continue. |  |
| `REQ-SEC-12` | Mandatory | Limits and deadlines in the `REQ-SEC-04` table must not be disabled via numeric values (0 or negative); disabling or setting them unlimited must be selectable only via named values (Revision 10). | New work |
| `REQ-SEC-06` | Mandatory | Each entry in the security control list (including security-related configuration fields) must have at least one test that fails in a build where that control is disabled or its enforcement code is removed. | New work |
| `REQ-SEC-07` | Mandatory | Every limit-exceeded path and format-error path must have a test exercising that path via remote input under ASan and UBSan builds. |  |
| `REQ-SEC-08` | Recommended | Every feature described as a security feature in documentation should appear in the control list and have a test ID. |  |
| `REQ-SEC-09` | Mandatory | The library must not log private keys, key passphrases, session ticket keys, TLS secrets, or authentication tokens (`Authorization` header, `Cookie`, gRPC auth metadata) at any log level. | New work |
| `REQ-SEC-10` | Recommended | Secrets copied and held by the library (key passphrases, ticket keys) should be overwritten before deallocation in a way the compiler cannot optimize away, and the plaintext cleansing option (`SSL_OP_CLEANSE_PLAINTEXT`) should be configurable. |  |
| `REQ-SEC-11` | Recommended | Hash tables whose keys are attacker-chosen (QUIC connection ID table, header name table) should use a hash function with a per-process secret seed. |  |

### `testability-build.md`

| ID | Level | Requirement (First Sentence or Title) | Level Condition |
|----|-------|---------------------------------------|-----------------|
| `REQ-TST-01` | Mandatory | Clock Source Injection | without this, timeout-related mandatory requirements cannot be tested deterministically |
| `REQ-TST-02` | Mandatory | Replaceable Socket Layer |  |
| `REQ-TST-03` | Recommended | Seed Injection for Non-Cryptographic PRNG |  |
| `REQ-TST-04` | Mandatory | Caller-Thread Step-Driven Event Loop | testing of `REQ-TST-01` relies on this mode |
| `REQ-TST-05` | Recommended | Single Point for Synchronization Primitives |  |
| `REQ-TST-06` | Mandatory | Pure Entry Points for Parsers and State Machines | mitigates parser defects, a known attack class against remote inputs; covers malformed inputs not addressed by `REQ-TST-11 |
| `REQ-TST-07` | Mandatory | No Mutable Global State and No Lingering Threads | fuzzing result reliability in `REQ-TST-06` depends on this requirement |
| `REQ-TST-08` | Recommended | Nth-Call Fault Injection |  |
| `REQ-TST-09` | Mandatory | Isolation of Test-Only Hooks | Rationale: falls under "security controls confirmed non-functional in the existing implementation" (`R2-C108`) and "defense against known attacks" (predictable keys) in Section 3 of the conventions. This requirement guarantees that the Ruling J3 seam is absent from production artifacts. Originally Recommended; see Revision History |
| `REQ-TST-10` | Mandatory | Port-0 Binding and Actual Bound Address Query |  |
| `REQ-TST-11` | Mandatory | Conformance Tool Harness Executables | limited to protocols in scope for each phase; scope follows `scope.md` D2 and decision gates J-1–J-4 |
| `REQ-TST-12` | Recommended | State Machine Observation Points |  |
| `REQ-TST-13` | Mandatory | Separate Sanitizer Configurations |  |
| `REQ-TST-14` | Recommended | Instrumented Dependency Builds (TSan) |  |
| `REQ-TST-15` | Optional | MSan Configuration | ASan, UBSan, TSan, and fuzzing take priority; deferring this does not block other requirements |
| `REQ-TST-16` | Recommended | Coverage Measurement Scope |  |
| `REQ-TST-17` | Recommended | Reproducibility Metadata for Benchmark Results |  |
| `REQ-TST-18` | Recommended | Open-Model Latency Measurement |  |
| `REQ-TST-19` | Recommended | Apples-to-Apples Comparison with Existing Implementation |  |
| `REQ-BLD-01` | Mandatory | Test Execution on Every Supported OS | condition: `ASM-60`, assuming D4 adopts the recommendation; if decided otherwise, downgrade the Windows row to "build only" and revise this requirement |
| `REQ-BLD-02` | Mandatory | Blocking Enforcement of Quality Jobs |  |
| `REQ-BLD-03` | Recommended | Recording and Counting Test Exclusions |  |
| `REQ-BLD-04` | Recommended | Isolation of Windows-Specific Code |  |
| `REQ-BLD-05` | Recommended | Explicit GCC and Clang Hardening Flags |  |
| `REQ-BLD-06` | Mandatory | Linker Hardening for Shared Libraries | condition: when shared library artifacts are produced; prevents a known weakening where a single non-RELRO library disables RELRO for the entire application |
| `REQ-BLD-07` | Recommended | MSVC Hardening Options | condition: when Windows is supported |
| `REQ-BLD-08` | Recommended | `-Werror` Restricted to CI Only |  |
| `REQ-BLD-09` | Recommended | Dual Testing of Standard Library Hardening |  |
| `REQ-BLD-10` | Recommended | Consumer Build Options Documentation |  |
| `REQ-BLD-11` | Mandatory | Mandatory Core Dependencies |  |
| `REQ-BLD-12` | Mandatory | Minimum OpenSSL Version Enforcement |  |
| `REQ-BLD-13` | Mandatory | Self-Contained Installed Package | this is the package contract actually relied upon by downstream consumers |
| `REQ-BLD-14` | Recommended | Direct Dependency Inventory and Pinning |  |
| `REQ-BLD-15` | Recommended | CI Workflow Hardening |  |
| `REQ-BLD-16` | Recommended | Static Analysis Gate |  |
| `REQ-BLD-17` | Recommended | CI Fuzzing Duration, Corpus Persistence, and Coverage Regression Monitoring |  |
| `REQ-BLD-18` | Recommended | Release SBOM | promote to Mandatory if `ASM-66` determines that this library is a directly obligated regulated supplier |
| `REQ-BLD-19` | Recommended | Release Signing and Build Provenance |  |
| `REQ-BLD-20` | Recommended | Single Source of Truth for Version |  |
| `REQ-BLD-21` | Recommended | Dependency Vulnerability Scanning |  |
| `REQ-BLD-22` | Recommended | Vulnerability Intake and Disclosure Process |  |
| `REQ-BLD-23` | Recommended | Support Policy |  |
| `REQ-BLD-24` | Recommended | Memory Safety Mitigation Documentation |  |
| `REQ-OBS-01` | Recommended | Per-Instance Logger Injection |  |
| `REQ-OBS-02` | Recommended | Logging Safety on Shutdown Paths |  |
| `REQ-OBS-03` | Recommended | No Synchronous Execution of Metric/Event Subscribers on the Loop Thread |  |
| `REQ-OBS-04` | Recommended | Consistent Metric Coverage |  |
| `REQ-OBS-05` | Recommended | Observability of Limits and Rejections |  |
| `REQ-OBS-06` | Recommended | Rejection of Unimplemented Exporters |  |
| `REQ-OBS-07` | Recommended | Non-Blocking Contract for Loop-Thread Loggers and Trace Hooks |  |
| `REQ-OBS-08` | Recommended | Latency Telemetry for Logger and Trace Hook Calls |  |
| `REQ-OBS-09` | Mandatory | Rate Limiting of Warning Logs Triggered by Remote Input |  |
| `REQ-OBS-10` | Recommended | Telemetry for In-Flight Name Resolutions |  |

### Assumptions

| ID | Assumption | Document |
|----|------------|----------|
| `ASM-01` | The `thread_system` research baseline `b06b66df` sits on a fix branch not yet merged to `develop` (Scope §2). Behaviors the plan relies on (`thread_pool` `start`/`stop`/restart, `thread_base`, worker exception handling, default queue) remain the same after merge. | `runtime.md` |
| `ASM-02` | R3 behavioral claims based solely on static reading (`R3-C16` queued jobs on stop, `C21` non-`std::exception` terminates, `C22`, `C30`, `C102`) behave the same at runtime. | `runtime.md` |
| `ASM-03` | If the design uses macOS kqueue in level-triggered fashion, registering without `EV_CLEAR` reports current state (`R5-C51` marked this as interpretation only). | `runtime.md` |
| `ASM-04` | Whether `close` returning `EINTR` closes the fd on macOS and FreeBSD is unverified (R5 §4). The plan defines this per platform in a wrapper. | `runtime.md` |
| `ASM-05` | `SO_NOSIGPIPE` is available on all supported macOS versions (checked only in xnu `main` source and man sources, `R5-C58`, `R5-C129`). | `runtime.md` |
| `ASM-06` | macOS does not have `accept4` (based on xnu `main` syscall table; shipped libc unverified, `R5-C59`). | `runtime.md` |
| `ASM-07` | Minimum Windows version is **confirmed by the user as Windows 10/11 or later (D8, 2026-12-07)**. This satisfies the technical API floor of async `GetAddrInfoExW` (Windows 8+, `R5-C88`) and raises the existing build's `_WIN32_WINNT=0x0601` (Windows 7, `R1-C148`). | `runtime.md` |
| `ASM-08` | Supported Linux kernels all provide `accept4` (2.6.28), `*_CLOEXEC` on `eventfd`/`timerfd` (2.6.27), and `EPOLLRDHUP` (2.6.17) (`R5-C10`, `R5-C18`, `R5-C20`). | `runtime.md` |
| `ASM-09` | Consumers do not rely on the current behavior where callbacks of different sessions execute serially (`R1-C92`). The contract permits concurrency (`R1-C104`(4)) and consumers lock shared state themselves (`R4-C64`). | `runtime.md` |
| `ASM-10` | Consumers do not require per-`send` completion notifications such as "handed to kernel". Existing TCP client `send` results mean acceptance only (`R2-C18`, verified for the TCP client path only). Waiting for the final write is met by graceful close (REQ-IO-17). | `runtime.md` |
| `ASM-11` | Design scale is 10,000 concurrent connections per process and ~3 active timers per connection. Provisional, not evidence-based (whether `common_system` default `max_connections=10000` is actually read is unverified, `R3-C94`). | `runtime.md` |
| `ASM-12` | Runtime-created sockets on Windows can be prevented from being inherited by child processes. Not yet researched. | `runtime.md` |
| `ASM-13` | The two conflicts in `R1-C155` (deadlock of `stop` inside callback; ordering of overlapping `send`s) have not been reproduced at runtime. The plan assumes existing code violates these contracts and treats them as new requirements. | `runtime.md` |
| `ASM-14` | Deadlines and timers use a monotonic clock that excludes system suspend time, matching Linux `CLOCK_MONOTONIC` (`R5-C19`) and Windows `GetQueuedCompletionStatusEx` (Windows 8+, `R5-C66`). | `runtime.md` |
| `ASM-15` | On macOS kqueue, `EVFILT_USER` can wake the loop from another thread. | `runtime.md` |
| `ASM-16` | On Windows, a socket accepted via `AcceptEx` can be associated with an IOCP belonging to a different loop than the one that created the accept socket. | `runtime.md` |
| `ASM-17` | `thread_system` `thread_context` has a constructor taking logger and monitor explicitly. **Status: confirmed true in source, awaiting research claim.** In baseline commit `b06b66df`, `include/kcenon/thread/interfaces/thread_context.h` lines 51–60 define `explicit thread_context(std::shared_ptr<ILogger> logger, std::shared_ptr<IMonitor> monitoring = nullptr)`. Re-verified by this document owner via `git show b06b66df:<path>` following 2nd review V2-E-04. `R3-C61` documented only the default constructor on lines 45–48. Kept as an assumption until supplemented in R3 and 1st-verified per conventions, though the explicit constructor definitely exists. What remains is default `thread_context()` call sites: default arguments in three `thread_pool` constructors (`thread_pool.h` lines 199, 212, 240), `thread_worker` constructor default argument (`thread_worker.h` line 81), and `thread_pool_builder` resetting `context_ = thread_context();` (`src/impl/thread_pool/thread_pool_builder.cpp` line 190). The pool passes its `context_` when constructing workers (`src/impl/thread_pool/thread_pool.cpp` lines 450, 509, 747). | `runtime.md` |
| `ASM-18` | Runtime core indirection layers (`sys_api`, `io_backend`, `clock_source`) are acceptable under production load. | `runtime.md` |
| `ASM-19` | In a `thread_system` `thread_base`-derived worker, once `do_work()` runs the loop function once and `should_continue_work()` becomes false, the worker parks on a condition wait until stop is requested (no busy wait), and another thread's `stop()` wakes and joins it. Evidence is static reading of `R3-C56`, `R3-C57` only, unverified at runtime. | `runtime.md` |
| `ASM-100` | Under the TLS 1.2 cipher suites allowed by the design (ECDHE+AEAD, `ADR-022`), per-record expansion does not exceed 256 bytes. Research evidence `R7-C108` for record expansion is from TLS 1.3; the TLS 1.2 value is not in research. | `runtime.md` |
| `ASM-101` | Starting `thread_system` `thread_pool` and `thread_base`-derived workers only spawns threads and does not block the caller waiting for the new threads to become ready. No research evidence. 2nd review (V2-A evidence cross-check table) statically confirmed no wait calls in `thread_base::start()` and `thread_pool::start()` (not yet measured). | `runtime.md` |
| `ASM-20` | There are no code consumers of `network_system` outside the 12 repositories surveyed in R4, nor are there downstream consumers of consumers (such as users of the header-only `monitoring_system` exporter or of `pacs_system`'s `network_system::session` alias) | `api-migration.md` |
| `ASM-21` | Using 784f226 as the source-compatibility baseline matches the interfaces and contracts used by pinned consumers (`093691d9`, `52d4947e`, `1876675d`, `c1f2c750e7f9`, `47cf3192`) | `api-migration.md` |
| `ASM-22` | Consumers do not compare callback `std::error_code` values against specific numeric values or categories (asio error constants), using only `message()` or boolean truthiness | `api-migration.md` |
| `ASM-23` | Consumers inspect the return value of `send` | `api-migration.md` |
| `ASM-24` | (1) Calling `start(host, port)` again on an already-started TCP client (784f226's `tcp_facade::create_client` starts during creation) succeeds without error. (2) Calling `start` again on a client whose peer disconnected and delivered a close notification, without calling `stop`, starts a new connection in 784f226. (2) was added from second-pass review finding V2-A-01. `messaging_system`'s WebSocket reconnect (`[R4-C66]`) calls `start` again on the same client from another thread after a delay following the close notification, without calling `stop` (`[R4-C108]`). That usage is a verified fact; what remains an assumption is how 784f226 responds to that call. The new module's rule (`start` on a finished client starts a new connection) is set by ADR-042 rev 1 and holds regardless of this assumption. This assumption asks only about 784f226's behavior | `api-migration.md` |
| `ASM-25` | Consumers do not depend on receive chunk size or boundaries (up to 4096 bytes per read, `[R2-C34]`) | `api-migration.md` |
| `ASM-26` | The `secure_session` branch in `pacs_system` is never executed | `api-migration.md` |
| `ASM-27` | The five fields in `REQ-MIG-08` are sufficient for the known-defects list accepted by `pacs_system`'s SOUP procedure | `api-migration.md` |
| `ASM-28` | Migration work inside consumer repositories is owned by each repository's maintainer; this project delivers only the new module and guides | `api-migration.md` |
| `ASM-29` | `messaging_system`'s `unified_find_dependency` fallback (`GIT_TAG main`) is not used in real builds | `api-migration.md` |
| `ASM-30` | No deployment enables the default-OFF paths (`monitoring_system` HTTP/UDP adapters, `file_trans_system` QUIC) | `api-migration.md` |
| `ASM-31` | Consumers do not drop the last handle to a legacy-form component (a facade object created without a runtime) from inside its own callback, have no self-cycle (a component's callback strongly capturing its own component), and have no mutual cycle where two legacy-form components hold each other's handles in callbacks. Added 2026-12-06; expanded same day to include mutual cycles | `api-migration.md` |
| `ASM-32` | Consumers do not forward-declare types in `kcenon::network` before including the actual headers. Added 2026-12-06 | `api-migration.md` |
| `ASM-33` | `common_system` accepts five new constants in the `-600` range of its error-code table (`send_queue_full`, `wait_in_callback_context`, `execution_environment_shut_down`, `operation_not_supported`, `secure_transport_unavailable`). The fifth targets three cases: key-logging environment, OpenSSL version mismatch, and failure initializing OpenSSL's own RNG (during TLS context creation). Core `crypto_random` failure maps to `internal_error` (`-99`) regardless of path, not this constant (ADR-048 item 1 rev 3). The change request to `common_system` must use this exact description. Added 2026-12-06; revised same day from four to five | `api-migration.md` |
| `ASM-34` | Legacy UDP transport adds no custom framing (header, prefix, compression marker) to datagrams—or consumers do not mix legacy and new modules over UDP. Added 2026-12-06 | `api-migration.md` |
| `ASM-35` | The legacy implementation (784f226) either did not accept non-positive HTTP client `timeout`, non-positive connection-pool `pool_size`, or negative pool `acquire_timeout`, or no consumer configuration passes such values. Added 2026-12-06 | `api-migration.md` |
| `ASM-40` | On non-blocking BIOs, `SSL_shutdown` returns 0 while in progress and negative with `WANT_*` when transport I/O is needed (R7 U-25; docs conflict, R7-C32) | `tls-protocol-security.md` |
| `ASM-41` | With BIO pairs, the application must detect transport EOF directly and cannot rely on closing the input BIO to trigger `UNEXPECTED_EOF` (R7 U-28) | `tls-protocol-security.md` |
| `ASM-42` | When using memory BIOs, explicitly calling `BIO_set_mem_eof_return(b, -1)` avoids relying on defaults (R7 U-06) | `tls-protocol-security.md` |
| `ASM-43` | kTLS is not mandatory in this scope (R7 U-22: unknown whether compatible with BIO pairs) | `tls-protocol-security.md` |
| `ASM-44` | Without a ticket-key callback, default server ticket-key lifetime and rotation are unknown, so issuing tickets requires a custom key callback (R7 U-26) | `tls-protocol-security.md` |
| `ASM-45` | Explicitly clearing `SSL_OP_LEGACY_SERVER_CONNECT` satisfies `REQ-TLS-26` regardless of its 3.5 default (R7 U-27) | `tls-protocol-security.md` |
| `ASM-46` | The `SSL_set1_dnsname` family was introduced in 4.0 and does not exist in 3.5 (R7 U-29) | `tls-protocol-security.md` |
| `ASM-47` | A way to feed macOS system trust anchors to OpenSSL can be found during design (R7 U-10) | `tls-protocol-security.md` |
| `ASM-48` | libssl built without `enable-sslkeylog` does not read `SSLKEYLOGFILE` (R7-C119; backed by one source file, not cross-verified) | `tls-protocol-security.md` |
| `ASM-49` | Minimum version and security level set in code take precedence over system config (`openssl.cnf`) (R7-C78: supported versions can be affected by system config) | `tls-protocol-security.md` |
| `ASM-50` | Delegating DTLS to OpenSSL satisfies RFC 6347 and 9147 receiver MUSTs (replay detection, AEAD limits, invalid records, DTLS 1.3 cookie rules) | `tls-protocol-security.md` |
| `ASM-51` | OpenSSL 4.1 DTLS 1.3 listener is usable for server roles; resolution of 4.1.0 known issues 33277 and 33278 is not in NEWS (R7-C87) | `tls-protocol-security.md` |
| `ASM-52` | Section 2 protocol requirements cover attack-surface MUSTs from sections read by R8; MUSTs in unread sections are still unknown | `tls-protocol-security.md` |
| `ASM-53` | Downstream consumers do not rely on plaintext defaults, disabled verification paths, or TLS 1.2-only clients | `tls-protocol-security.md` |
| `ASM-54` | Provisional limits in `REQ-SEC-04` do not block normal downstream consumer usage | `tls-protocol-security.md` |
| `ASM-55` | User confirms OpenSSL minimum version 3.5 in scope document D3 | `tls-protocol-security.md` |
| `ASM-56` | OpenSSL 3.5's third-party QUIC TLS API can satisfy RFC 9001 TLS requirements (key update, 0-RTT rejection) in an in-house QUIC stack (R7-C90) | `tls-protocol-security.md` |
| `ASM-57` | Retrying `SSL_read` does not require identical arguments (R7 U-07; rule is documented only for write) | `tls-protocol-security.md` |
| `ASM-58` | Un-cross-verified R8 claims (revised sentences in C213, C217, C227, C240, plus C243, C244) match the original RFC text | `tls-protocol-security.md` |
| `ASM-59` | OS calls used by the design's cryptographic RNG (`crypto_random`, ADR-027 item 3-1, Revision 3) — Linux `getrandom`, macOS `arc4random_buf`, Windows `BCryptGenRandom` — have cryptographic RNG properties (block or report failure before initialization, unpredictable after fork, report failure via return value) and do not fail on minimum supported OS versions. Research documents have no claims on these calls' properties. TLS's own RNG is OpenSSL's internal source and outside this assumption | `tls-protocol-security.md` |
| `ASM-80` | OpenSSL QUIC can run over a socket-less datagram BIO with application-driven event handling and no internal threads (needed only if decision gate J-3 opens) | `tls-protocol-security.md` |
| `ASM-81` | nghttp2 exchanges bytes without internal threads or socket I/O (needed only if decision gate J-2 opens) | `tls-protocol-security.md` |
| `ASM-82` | Whether the linked libssl was built with `enable-sslkeylog` can be detected at build time or runtime | `tls-protocol-security.md` |
| `ASM-83` | The architectural `F` formula (sum of cert-chain DER + client-auth CA name list + fixed 16 KiB margin `F0`, `tls-and-protocols.md` Section 3.6) is at least the maximum consecutive handshake bytes sent without peer reply on one connection | `tls-protocol-security.md` |
| `ASM-84` | OpenSSL moves bytes from the BIO pair input into its internal read buffer even before a full record has arrived, allowing records larger than BIO input + staging to make progress (TLS-side counterpart to `runtime.md` ASM-100 (2)) | `tls-protocol-security.md` |
| `ASM-85` | IPv6 peers can rotate source addresses within a prefix (e.g., /64), bypassing per-address limits (`REQ-SEC-04` row 2). Research documents have no claim on IPv6 allocation prefix sizes | `tls-protocol-security.md` |
| `ASM-60` | Windows is confirmed as Tier-1 support (including test execution; `scope.md` D4 recommendation) | `testability-build.md` |
| `ASM-61` | A dynamic race/leak detection substitute for TSan can be found on Windows | `testability-build.md` |
| `ASM-62` | IPv6 loopback (`::1`) is usable on CI runners | `testability-build.md` |
| `ASM-63` | If the runtime selects a Linux `io_uring` backend, CI runners allow it | `testability-build.md` |
| `ASM-64` | Static library is the default distribution form, and it is unknown whether any consumer or packager uses shared libraries | `testability-build.md` |
| `ASM-65` | The new repository will not initially meet OSS-Fuzz onboarding requirements | `testability-build.md` |
| `ASM-66` | Maintainers of this library are neither CRA manufacturers/stewards nor FDA 524B manufacturers; regulatory obligations fall on consumers (PACS device manufacturers) | `testability-build.md` |
| `ASM-67` | Whether CISA Bad Practices (1) applicability conditions (critical infrastructure/NCF use, "readily available" safe alternatives) apply to this library is undecided | `testability-build.md` |
| `ASM-68` | No HTTP/2 client conformance tool exists outside the research scope, or existing ones are impractical to use | `testability-build.md` |
| `ASM-69` | Sanitizers, coverage, TSA, and `clang-tidy` work properly on C++20 coroutine code | `testability-build.md` |
| `ASM-70` | CI budget for the new repository can sustain 3 sanitizers, fuzzing, and a 3-OS matrix on every PR | `testability-build.md` |
| `ASM-71` | OpenSSL, `thread_system`, and `common_system` can be built with TSan instrumentation flags via vcpkg or source builds | `testability-build.md` |
| `ASM-72` | Performance measurements on GitHub-hosted runners are stable enough for within-run relative comparisons | `testability-build.md` |
| `ASM-73` | Conformance tools for in-scope protocols (h2spec, Autobahn, tlsfuzzer) can run on CI runners | `testability-build.md` |
| `ASM-74` | The chosen SCA tool recognizes C/C++ dependencies installed via vcpkg | `testability-build.md` |
| `ASM-75` | No external conformance tool for HTTP/1.1 clients (and HTTP/1.1 servers if J-1 opens) or TLS clients exists outside the research scope, or existing ones are impractical. Among researched tools, h2spec and tlsfuzzer test servers only `[R9-C45]`, `[R9-C49]` | `testability-build.md` |

<!-- INDEX END -->
