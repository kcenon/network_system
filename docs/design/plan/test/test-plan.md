---
doc_id: "NET-QUAL-006"
doc_title: "Test Plan"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "QUAL"
---

# Test Plan

> Status: Draft (2026-12-06). The test item table is in `test-items.md`.
>
> Input documents:
> - Conventions: `meta/plan-conventions.md`
> - Scope: `plan/charter/scope.md`
> - Requirements: four documents under `plan/requirements/`, read through their revision histories. The TLS document is at revision 3, the runtime document through `REQ-RT-26`, and the API document through `REQ-API-36`.
> - Architecture: `plan/architecture/runtime-architecture.md` (revision 3 supplement) and `tls-and-protocols.md` (revision 1), ADR-001~012, ADR-020~027, ADR-040~050
> - API compatibility architecture: `plan/architecture/api-compatibility.md`. Created after this document was nearly complete. Read §11 (behavior change list), §12, §15~18, and §21, and reflected them in §9 and the item table.
> - Security plan: `plan/security/security-plan.md` and `threat-model.md`. Also created near the end. Reflected the control table (§2), §4.3, §4.6, §10.1 R-12, and threat model §5 (§3.5, §3.6, §3.7).
> - Research: `research/r09-testing-methods.md` §2, `reviews/v1-research/summary.md` §4~5

## 0. Rules of This Document

- What tools and techniques can do is stated solely using claim IDs from the "Facts" section of `R9`. Tool facts absent from research are marked "To be verified" along with a verification task. `[Secondary]` claims (numerical figures in `R9-C25`~`C28`) are not used as evidence.
- Any numerical threshold newly defined by this document is marked "provisional". Finalization methods are collected in §11.4. Numerical values given in a requirement's verification clause follow that requirement.
- Security controls are referenced by REQ ID. Control numbers are assigned by the security plan; this document does not invent control numbers.
- Schedules and effort estimates are omitted. Cadences (per-PR, nightly, weekly, release) are execution triggers, not schedules.

## 1. Test Strategy and Layers

### 1.1 Strategy

1. Deterministic testing is the center of judgment.
   - Runtime semantics (ordering, stop, deadlines, limits) are verified first on the simulation backend with a fake clock and fixed seeds (ADR-011 §4).
   - The same seed yields the same result, so any failure is reproducible from a single seed.
2. The simulation risks diverging from real OS behavior. This is mitigated in two ways:
   - Run the same contract test suite (`CON`) across all four backends: epoll, kqueue, IOCP, and simulation.
   - Races across multiple loops and real backends are handled in the `INT` layer with TSan and `sys_api` fault injection, because they fall outside the scope of deterministic replay (ADR-011 §4).
3. All code that parses remote input resides in I/O-free cores (ADR-024).
   - Cores are tested from three directions: hand-crafted cases (`UNIT`), fuzzing (`FUZ`), and conformance tools (`CNF`).
   - Boundaries between adapters and the runtime are verified by `SIM` and `CNF-06`.
4. Whether tests actually catch buggy implementations is verified separately (§3). Test count is not used as a quality metric; the "Defect Distinguished" column of each item is the reason that test exists.
5. Quality gates must block merges (`REQ-BLD-02`). In the legacy implementation, CI was not blocked even when sanitizer, static analysis, or coverage jobs failed (`R2-C68`~`C70`).

### 1.2 Layers

| Abbr | Layer | Purpose | Seams Used | Environment | Defects Caught | Defects Not Caught |
|------|-------|---------|------------|-------------|----------------|--------------------|
| `UNIT` | Unit | Verify pure logic (timers, configuration, error values) and protocol core rules | Core `feed(span)` entry point, fake clock | `core`. Three OSes, mainly A config | Rule violations, boundary values, overflows, limit check placement | Adapter deviating from core behavior, thread races, OS behavioral differences |
| `CON` | Backend Contract | Verify that all four backends uphold the same contract and that simulation matches real OSes | `io_backend` swap | `os` three OSes and `sim` | Per-backend notification drops, EOF vs. remaining data ordering, connection verdict | Bugs shared by all backends (error in the contract itself), multithreaded races |
| `FLT` | Syscall Fault Injection | Force rare syscall outcomes (EINTR, EAGAIN, short I/O, reset, Nth failure) on real backends | `sys_api` decorator | `os` mainly L·M; IOCP cases on W | Double completion on error paths, double `close`, lifetime-release timing bugs | Conditions under which the kernel actually returns those values (injection only simulates return values) |
| `SIM` | Deterministic Simulation | Deterministically verify runtime, transform layer, and adapter semantics (ordering, stop, deadlines, limits, TLS state) | Simulation backend, fake clock, fake resolver, caller-driven execution, seed source, instrumentation query | `sim`. Single loop | Ordering, stop, deadline, and limit bugs; memory upper bound when peer stops reading; TLS `WANT_*` handling | Multi-loop races, real kernel behavior, wall-clock-dependent bugs |
| `INT` | Real Socket Integration | Verify public API contracts over real sockets and multiple threads; verify TLS against real peers | Port 0, `clock_source` (partial) | `os` three OSes; concurrency items in T config | Data races, multi-loop deadlocks, real RST·SIGPIPE·EINTR, certificate verification | Rare interleavings (TSan only observes executed paths), data races on Windows (no TSan `[R9-C06]`) |
| `LIFE` | Shutdown and Lifetime | Verify execution context and runtime creation/destruction, leftover threads, leaks, and death tests | Thread count query, caller-driven execution, death tests | `os`·`sim` | Detached threads, leftover threads, handle memory access after destruction, static-destruction leaks | Consumer-side shutdown ordering bugs (owned by consumer tests) |
| `FUZ` | Fuzzing | Feed random inputs to cores to find memory errors and invariant violations | Core entry points (1:1 with ADR-024) | `core` L, F config | Memory errors and overflows on unanticipated inputs | Semantic misparsing (misinterpreting without crashing); owned by `UNIT` and `CNF` |
| `CNF` | Conformance | Find specification violations via external conformance tools and MUST checklists | Harness executables (`REQ-TST-11`) | `os` L, Docker | Specification violations missed by our own tests | Sides lacking tools (TLS client, HTTP/1.1 client), outdated parts of tools (`ASM-73`) |
| `IOP` | Interoperability | Verify real wire interoperation with other implementations | Harnesses, port 0 | `os` L·M | Defects that only agree with our own implementation | Defects shared with the peer implementation |
| `PERF` | Load and Soak | Scale, isolation, long-running leak detection, and limit-value finalization measurements | Instrumentation query | `os` L, nightly·weekly | Defects surfacing only at scale, slow leaks, one connection slowing down others | Defects visible in short tests (owned by other layers); low discriminative power on noisy runners (`ASM-72`) |
| `SEC` | Security Controls and Mutation | Verify every control has a test and that disabling the control causes that test to fail; check secret leaks, limit defaults, and error-path coverage | `CONTROL_POINT` (ADR-023 §3), mutation builds | `build`, `core`, `sim` | Tests that fail to exercise a control, unread configuration fields, unlimited defaults | Threats missing from the control list itself (owned by the threat model) |
| `API` | Source Compatibility and ABI | Verify consumer code compiles unchanged, old and new modules link together, and every behavior change has a test | Consumer usage corpus, baseline SHA | `build`·`os` | Missing declarations, type changes, ODR violations, ABI breaks | Consumer usage absent from the corpus (corpus scope is the boundary) |
| `BLD` | Build and Packaging | Dependency enforcement, installation completeness, configuration checks, blocking effectiveness of quality gates, static source scans | Build graph, link map, source search | `build` | Asio re-introduction, missing installed files, seam bypass, toothless gates | Defects that only manifest at runtime |

Regression tests for legacy defects do not form a separate layer. Each resides in the layer where the defect manifests and is mapped to its test ID in §8.

## 2. Test Items

### 2.1 Item Counts

The item table is in `test-items.md`.

| Layer | Item Count |
|-------|-----------:|
| `UNIT` | 24 |
| `CON` | 9 |
| `FLT` | 13 |
| `SIM` | 39 |
| `INT` | 45 |
| `LIFE` | 12 |
| `FUZ` | 9 |
| `CNF` | 7 |
| `IOP` | 3 |
| `PERF` | 7 |
| `SEC` | 11 |
| `API` | 14 |
| `BLD` | 18 |
| Total (Enabled) | 211 |

The table above counts only test items running in this phase (state `Enabled`). Items in other states are counted separately.

| State | Layer | Item Count | Description |
|-------|-------|-----------:|-------------|
| Enabled | 13 layers above | 211 | Tests running in this phase. Every item is assigned to at least one slot in the §4.2 matrix (verified by `TST-CHK-10`). |
| Audit | `CHK` | 10 | Judges 4 mandatory requirements not coverable by tests (§2.4), procedural controls without runtime behavioral tests (§3.6), and cross-checking the CI matrix against enabled items (`TST-CHK-10`) via artifact, record, and configuration inspection. |
| Deferred | `HLD` 7, `UNIT` 1 | 8 | 38 mandatory requirements not applicable in this phase (§2.3). Enabled when the corresponding decision point or design choice opens. `TST-UNIT-08` was moved to Deferred because it tests the request-body path after J-1. |
| Total | | 229 | |

### 2.2 Coverage of Mandatory Requirements

- There are 211 mandatory requirements (`index.md` §6 index, 291 total requirements; includes the five promoted to mandatory after the second review: `REQ-PRT-55`, `REQ-PRT-56`, `REQ-PRT-57`, `REQ-SEC-12`, `REQ-TST-09`).
  - 38 are not applicable in this phase (§2.3). `REQ-PRT-04` was added after the applicability table in Requirements PRT §2.10 placed it "after J-1".
  - Of the remaining 173, 169 are covered by at least one enabled test item.
  - The remaining 4 (`REQ-MIG-08`, `09`, `12`, `17`) cannot be covered by automated tests and are mapped to audit items `TST-CHK-01`~`04` (§2.4).
  - The 38 non-applicable requirements are mapped to deferred items `TST-HLD-01`~`07` and `TST-UNIT-08` (§2.3).
- Headline counts are reported as four numbers (second review V2-C-04): Enabled 169 / Audit 4 / Deferred 38 / Unmapped 0. The 42 deferred and audit items are placeholders; they are not tests executing in this phase.
- Being "mapped" does not prove verdict quality. 86 mandatory requirements are mapped to only a single enabled test item. If that single item's pass criteria omit part of the requirement's verification clause, that part is tested by nothing (§13 item 10).
- Where the second review (V2-C-16) cross-checked requirement verification clauses against pass criteria and found missing verdicts, the items were updated as follows. This cross-check was not performed for every item (§13 item 10).

| Requirement | Verdict Present in Verification Clause but Missing | Updated Item |
|-------------|----------------------------------------------------|--------------|
| `REQ-RT-11` | Interleaving cancel, close, and `stop`; 0 LSan leaks | TST-CON-08 (a) |
| `REQ-RT-12` | Closing 1,000 pending connections and destroying owning objects; Windows `closesocket` after pending `WSARecv`/`WSASend` | TST-CON-08 (b), TST-FLT-08 |
| `REQ-RT-13` | Exactly 1 close syscall per socket, ASan | TST-INT-12 |
| `REQ-RT-09`, `REQ-API-26` | `stop` while holding a callback in progress, client `stop` | TST-INT-11 (b) |
| `REQ-RT-15` | 1,000 throws of `int` and `runtime_error` in a real pool, pool worker count unchanged | TST-INT-40 |
| `REQ-BUF-04` | Real backend, three platforms | TST-INT-41 |
| `REQ-BUF-09` | Real pool, unbounded queue | TST-INT-44 |
| `REQ-API-19` | Process memory growth <= limit + constant | TST-SIM-08 |
| `REQ-TST-07` | Symbol check on writable data sections | TST-BLD-08 (2) |
| `REQ-IO-10` | Error reported once after RST | TST-INT-09 |
| `REQ-TLS-03` | `update_requested` KeyUpdate on a read-only connection | TST-SIM-20 |
| `REQ-TLS-07` | Concurrent send and receive requests on one connection (T) | Moved to TST-INT-04 (removed from TST-INT-03) |
| `REQ-TLS-10` | Three cases x three versions all "complete" | TST-SIM-24 |
| `REQ-TLS-44` | Idle deadline expiration is not "normal close" | TST-SIM-03 |
| `REQ-PRT-02` | chunk-size overflow values, CL `2^63`, `2^64-1`, `max - header_len` | TST-UNIT-04, TST-UNIT-11 |
| `REQ-PRT-03` | Variants (case, whitespace, list) and allowing `10, 10` | TST-UNIT-04 |
| `REQ-TLS-32`, `REQ-TLS-33` | Full install artifacts, contrast against `enable-sslkeylog` libssl | TST-SEC-08 (K-22) |
| `REQ-RT-27` | Judge only runs where cycle formation is confirmed by instrumentation; simulation config | TST-LIFE-12 |
| `REQ-PRT-55`, `REQ-PRT-56`, `REQ-PRT-57`, `REQ-SEC-12`, `REQ-TST-09` | New mandatory requirements | TST-UNIT-25, TST-UNIT-20 (two layers, Close 1002), TST-UNIT-09, TST-SEC-04 (four config paths and ADR-006 §7-1 table), TST-BLD-18 (with demonstration) |
| `REQ-SEC-04` rows 2 and 36 | Per-remote-address default < server-wide default; no `H` when `N = unlimited` | TST-SEC-04 |
| `REQ-SEC-06` | Disable method per row; absent means unsatisfied | §3.4 switches, §3.6 Disable Method column |

- Mapping was verified mechanically against the "Target REQ" column of `test-items.md`. The detailed plan's traceability table uses this column as its source of truth and distinguishes Enabled, Audit, and Deferred via the "State" column.
- The `REQ-SEC-04` table requires a test for every row (`REQ-SEC-06` related clause: all rows including rows 35~40). After the TLS document revision, the table has 40 rows. Active rows map as follows:

| `REQ-SEC-04` Row | This Phase | Test |
|------------------|------------|------|
| 1, 2 (server / per-remote-address connections) | Active (TCP, TLS, WebSocket servers) | TST-SIM-09, TST-SEC-05 |
| 3, 5, 28 (request line, field count, chunk extension) | Active (WebSocket server handshake uses the request parser). HTTP/1.1 server behavior is J-1 | TST-UNIT-07 |
| 4 (header section) | Active (WebSocket handshake) | TST-UNIT-07, TST-SEC-05 |
| 7, 8 (WebSocket message / frame) | Active | TST-UNIT-19 |
| 16 (TLS handshake timeout) | Active | TST-SIM-26, TST-INT-42 |
| 17 (close wait) | Active | TST-SIM-03, TST-IOP-03 |
| 18 (request header receive timeout) | Active (WebSocket handshake) | TST-SEC-05 |
| 19, 20 (idle, connect attempt) | Active | TST-SIM-03, TST-CON-05 |
| 21 (pending send bytes) | Active | TST-SIM-08 |
| 27 (WebSocket Ping rate) | Active | TST-UNIT-20 |
| 29~34 (HTTP/1.1 client response) | Active | TST-UNIT-15, TST-SIM-29 |
| 35 (TLS input buffering, fixed by design) | Active | TST-SIM-28 |
| 36 (in-flight handshake count `H`) | Active (TLS, WSS listeners) | TST-PERF-03, TST-SEC-05 |
| 37 (control output `K_max`) | Active | TST-SIM-27 |
| 38 (write stall deadline) | Active | TST-SIM-03 |
| 39 (name resolution queue 1024) | Active | TST-SIM-19 |
| 40 (`EMFILE`/`ENFILE` accept retry 100 ms) | Active | TST-FLT-11 |
| 9~14, 26 (HTTP/2, gRPC) | J-2 | §2.3 |
| 6 (body) | J-1. Handshake requests with a body return 400 (TLS architecture §8.1), so no path hits the body limit in this phase | §2.3, TST-HLD-02 |
| 15 (decompression) | J-1 | §2.3 |
| 22~24 (QUIC) | J-3 | §2.3 |
| 25 (DTLS) | J-4 | §2.3 |

`TST-SEC-04` (default value check) checks the defaults of all rows. Rows after a decision point are added when their limit struct is introduced.

### 2.3 Mandatory Requirements Not Applicable in This Phase

These requirements are not activated by the current decision points (ADR-025) or design selections. Each row has at least one deferred item (`TST-HLD-nn`, state `Deferred (enabled when J-n opens)`). When a decision point opens, its deferred item is split into per-requirement test items and switched to Enabled.

| Requirements | Condition | Deferred Items | Additions When Opened |
|--------------|-----------|----------------|-----------------------|
| `REQ-IO-15` | io_uring not adopted (ADR-001). `ASM-63` marked for withdrawal | TST-HLD-01 | If io_uring is adopted, epoll fallback test under `EPERM`·`ENOSYS`; runner sysctl probe job (`R9-C83`) |
| `REQ-PRT-04` | J-1. Requirements PRT §2.10 applicability table: handshake requests do not process bodies | TST-UNIT-08, TST-HLD-02 | Core test for EOF mid-body (enable `TST-UNIT-08`) |
| `REQ-PRT-09`, `REQ-PRT-46`, `REQ-PRT-47`, `REQ-PRT-31` | J-1 (HTTP/1.1 server, compression, permessage-deflate, LZ4) | TST-HLD-02, TST-HLD-03 | Server pipelining/close behavior test, decompression cap test (row 15), LZ4 safe-function source scan, Autobahn permessage-deflate cases (`R9-C44`), evaluate HTTP Garden differential testing (`R9-C23`, to be verified) |
| `REQ-PRT-10`~`REQ-PRT-22`, `REQ-PRT-43`, `REQ-PRT-44` | J-2 (HTTP/2, gRPC) | TST-HLD-04, TST-HLD-05 | h2spec server tests (`R9-C45`), custom client harness (`ASM-68`), nghttp2 corpus reuse (`R9-C24`), gRPC interop cases (`R9-C52`), `PV-30` limit configuration tests |
| `REQ-PRT-32`~`REQ-PRT-41`, `REQ-TLS-43` | J-3 (QUIC) | TST-HLD-06 | QUIC Interop Runner image (`R9-C47`: Docker, `TESTCASE`, exit code 127 for unsupported cases), `PV-29` loop-driving tests, `REQ-TLS-15` QUIC column |
| `REQ-TLS-37`~`REQ-TLS-42` | J-4 (DTLS) | TST-HLD-07 | `PV-28` cookie and datagram boundary tests, `REQ-TLS-19`·`REQ-SEC-03` DTLS columns. No DTLS conformance tool in research (to be verified) |

Total: 38 requirements.

### 2.4 Mandatory Requirements Not Coverable by Tests

| Requirement | Why Tests Cannot Cover It | Alternative Verification | Audit Item |
|-------------|---------------------------|--------------------------|------------|
| `REQ-MIG-08` (known-defects list in release with five fields) | Release artifact and issue-triage management process, not code behavior | Audit: verify list and fields in the release checklist and cross-check against defect-labeled issues. Cross-check script defined by the detailed plan | TST-CHK-01 |
| `REQ-MIG-09` (every changelog entry linked to a commit or test ID) | Traceability between documentation and repository history | Audit: verify links on every changelog entry before release. Presence of the test ID column can be checked with the same script as `TST-API-10` | TST-CHK-02 |
| `REQ-MIG-12` (allowed types of `include/` changes in legacy repo during transition) | Change management in the legacy repository; cannot be observed by tests of the new module | Audit: extract `include/` diffs on the legacy repo default branch during transition and verify against allowed change kinds in Decision 4.11 | TST-CHK-03 |
| `REQ-MIG-17` (per-consumer SHAs in deprecation decision record) | Deprecation decision governance process | Audit: inspect required fields in the deprecation decision record | TST-CHK-04 |

Some requirements are mapped to test items, yet part of the requirement can only be judged by inspection or analysis; tests cannot substitute for that part.

| Requirement | Part Covered by Tests | Part Remaining Outside Tests and Method |
|-------------|-----------------------|-----------------------------------------|
| `REQ-IO-01` | 10k-connection echo and process thread count during run (`TST-PERF-01`) | Analysis: design review confirming backends do not use periodic polling |
| `REQ-API-01` | Corpus compilation (`TST-API-01`) | Analysis: human review of declaration comparison table between baseline and new headers (ADR-040 §1) |
| `REQ-API-14` | Unsupported values (`TST-UNIT-02`), config-effect job (`TST-SEC-03`) | Analysis: table of code paths reading each field |
| `REQ-MIG-06` | Three representative examples (`TST-API-11`) | Audit: verify every row of Appendix A has a guide entry |
| `REQ-MIG-10` | Public symbol and header diff extraction (`TST-API-12`) | Analysis: judge the diff against Requirements API §2.0 table |
| `REQ-MIG-14` | Corpus compilation job (`TST-API-01`) | Audit: verify in repo settings that the job is a required check and no PR merged while failing |
| `REQ-PRT-01` | MUST checklist cross-check job (`TST-CNF-05`) | Audit: completeness of the checklist is owned by the `PV-32` authoring procedure |
| `REQ-TMR-04` | Expiration driven solely by injected clock (`TST-SIM-05`), banned wall-clock API scan (`TST-BLD-07`) | Analysis: per-platform OS backing of `steady_clock` and whether sleep time is included (`PV-10`, `ASM-14`) |
| `REQ-TLS-33` | Distribution libssl black-box (`TST-SEC-08` (3)), `enable-sslkeylog` libssl slot (K-22) build detection, runtime defense, and defense-disabled contrast (`TST-SEC-08` (4)) | The libssl chosen by consumers at deployment is outside testing. Option detection method itself is defined by `PV-27` |
| `REQ-SEC-06` | Cross-check job, mutation job (`TST-SEC-01`, `02`), bad-implementation switches (§3.4), demonstrations (§3.6) | Every control row has a disable method (§3.6; the four apply rows are defined by ADR-023 §3-1 rev 5), so the verification clause's "audit" is satisfied. The "demonstration" (tests failing for every mutation) is judged when the mutation job and switch contrast first run. Known pre-existing gap: SC-38 items 3~6 (security level, compression, renegotiation, legacy connect) may allow mutants to survive because it is unverified whether OpenSSL can synthesize such peers (§12 R-30 (4)). If a mutant survives, that unit fails to pass under §11.1, which mechanically surfaces the gap. On this basis, `REQ-SEC-06` is counted as "Covered (awaiting demonstration verdict)". |

## 3. Verifying That Tests Catch Buggy Implementations

### 3.1 Principles

- Every test states "Defect Distinguished". That column is a claim that the test must fail on an implementation containing that defect.
- This claim is verified using the three methods below. Items for which none of the three methods can be used are listed in §13 under "Items without verification means".

### 3.2 Tests That Fail When a Control Is Disabled (`REQ-SEC-06`)

- Basis: ADR-023 §3 and `PV-33`.
  - Control decision points are wrapped in `CONTROL_POINT`.
  - The mutation job produces a build that forces the decision to "allow".
  - Tests tagged with that point must fail.
- This mechanism is built into the design rather than relying on external mutation-tool capabilities. Mull (`R9-C73`) is not used because its platform support and cost were not verified in research.
- Scope: all rows of the control table in Security Plan §2. Test tags use the exact SC numbers from the security plan; this document does not invent SC numbers. Rows conditional on a decision point acquire enforcement points and tests when that decision point opens. In terms of this document's items, the decision points of the following requirements are in scope:
  - All active rows of `REQ-SEC-04` (§2.2 table)
  - `REQ-TLS-15`, `16`, `18`, `23`, `25`, `26`, `36`
  - Rejection verdicts of `REQ-PRT-03`~`07`, `23`~`28`, `48`~`54`
  - `REQ-SEC-01` (TLS enforcement on secure entry points), `REQ-SEC-03` (bind address)
- Job structure:
  - The cross-check job (`TST-SEC-01`) runs on every PR.
  - The mutation job (`TST-SEC-02`) runs nightly across all points. On PRs, it runs only on points within modified files (provisional; cost subject to `ASM-70`).
  - If even a single mutant survives, that unit (§11) does not pass.
- Each mutant is an independent build, so build cost scales linearly with the number of points. Points judged solely by core and simulation suites rebuild only the core target (judgment: cores are a separate target per ADR-024).

### 3.3 Fault Injection

| Mechanism | Where Used | Basis |
|-----------|------------|-------|
| `sys_api` decorator: EINTR, EAGAIN, short I/O, errors, spurious readiness, missing IOCP packet, Nth failure | All `FLT` | ADR-011 §1 |
| Nth-failure torture: count calls, then fail each call N=1, 2, ... one at a time | `TST-FLT-09` (nightly) | SQLite's repeated Nth-malloc failure `[R9-C42]`, curl torture `[R9-C43]`. Adapting this method to syscalls is a design judgment |
| Simulation backend: arbitrary framing splits, half-close, RST, delay, non-reading peer | `SIM`, `sim` column of `CON` | ADR-011 §2 |
| Fake resolver delays and failures | `TST-SIM-18`, `19` | ADR-011 |
| Malformed TLS records, delayed handshake bytes, stale error queue from TLS peer | `TST-SIM-22`, `23`, `26` | `PV-22` fixture |
| Real-network fault injection (netem `[R9-C37]`, Toxiproxy `[R9-C39]`) | Not used | Judgment: the injections above reproduce the same scenarios deterministically. netem is Linux-only and has timer-resolution limits `[R9-C38]`. Revisit if real latency becomes necessary in `IOP` |

### 3.4 Negative Controls for Tests and Tooling

- A test with an intentional data race must fail in the TSan configuration (`REQ-TST-13`, `TST-BLD-06`).
- A PR with an intentional ASan error must be unmergeable (`REQ-BLD-02`, `TST-BLD-11`).
- "Known-bad implementation" switches are placed in the test-support target (judgment). They target high-value regression invariants and structural controls that lack a predicate expression wrappable in `CONTROL_POINT` (second review V2-C-20). Switches reside only in the test-support target and are never installed (ADR-046 §3: no test hooks in public headers; absence from product and install artifacts verified by `TST-BLD-18`). Each switch is an independent build running nightly (same slot K-13 as the §3.2 mutation job).

| Switch | Bad Implementation | Tests That Must Fail | Control |
|--------|--------------------|----------------------|---------|
| S-1 | Allow receive callback dispatches to overlap | TST-SIM-10, TST-INT-01 | |
| S-2 | Change send to reference caller's buffer directly | TST-SIM-31, TST-INT-41 | SC-57 |
| S-3 | Stop edge-triggered drain after a single read | TST-CON-02 | |
| S-4 | Make `stop()` return without waiting for in-progress callbacks | TST-INT-11 (b). `TST-SIM-13` runs on a single caller-driven loop and cannot create this scenario, so it was removed (V2-C-05) | |
| S-5 | Disable generation checks on late events | TST-FLT-07 | SC-56 |
| S-6 | Remove `catch(...)` from dispatcher and pool task wrappers (catch only `std::exception`) | TST-SIM-17, TST-INT-40 | SC-69 |
| S-7 | Ignore `failed` state and keep calling SSL after a fatal error | TST-SIM-23 | SC-48 |
| S-8 | Allow configuration mutation on an active context | TST-INT-03 | SC-46 |
| S-9 | Disable destruction-diagnostic verdict (B) and collector-cycle (F3) detection | TST-LIFE-10, TST-LIFE-12 | SC-58 |
| S-10 | Swap `crypto_random` source with a fixed-value translation unit and link into product target | TST-UNIT-17, TST-BLD-18 | SC-63 |
| S-11 | Remove limit/policy activation counter increments | Items listed under SC-74 in §3.6 | SC-74 |
| S-12 | Enable configuration allowing early data | TST-INT-27 | SC-44 |
| S-13 | Open a second write path bypassing the send queue | TST-INT-04 | SC-57 |
| S-14 | Make `stop` inside a callback wait for its own `run()` to finish (legacy behavior) | TST-SIM-14, TST-INT-13 | SC-88 |
| S-15 | Disable TLS enforcement on secure names (treat `wss://`·`use_ssl=true` as plaintext; drop secure-name type constraint) | TST-INT-18, TST-INT-35 | SC-37 |
| S-16 | Allow copy/formatting of `secret_bytes` and skip zeroization on destruction | TST-SEC-10 | SC-60 |
| S-17 | Disable key-logging build detection and runtime defense (same build as the defense-disabled contrast config in that slot) | TST-SEC-08 (4) | SC-62 |
| S-18 | Omit `MSG_NOSIGNAL` on send and `SO_NOSIGPIPE` on socket | TST-INT-09 | SC-86 |
| S-19 | Omit close-on-exec on socket creation and accept | TST-CON-09 | SC-87 |

- Each fuzzing harness is verified once at introduction to confirm it catches an intentionally injected out-of-bounds read (judgment).

### 3.5 Handoffs from the Security Plan

Security Plan §10.1 R-12 handed off to this document: tests for controls without a requirement verification clause, allocation failure injection, and SC tagging rules.

| Security Plan Target | Test |
|----------------------|------|
| SC-29 (`K_max`) | TST-SIM-27 |
| SC-30 (in-flight handshake cap `H`) | TST-PERF-03, TST-SEC-05 |
| SC-31 (write stall deadline) | TST-SIM-03 |
| SC-32 (name resolution queue cap, 1025th fails immediately) | TST-SIM-19 |
| SC-33 (`EMFILE`/`ENFILE` accept pause and retry) | TST-FLT-11 |
| SC-49 (banned APIs and patterns) | TST-BLD-15 |
| SC-70 (warning rate limiting) | TST-SIM-32, TST-PERF-05. Promoted to `REQ-OBS-09` in requirements |
| SC-73 (no public API for excluded protocols) | TST-SEC-09 |
| Allocation failure injection (§4.3) | TST-FLT-12. Kept as pre-release execution rather than a gate per security plan |
| SC tagging rules | §3.2. Correspondence between tagged tests and `CONTROL_POINT` is checked by `TST-SEC-01` |

Security Plan §4.3 includes the TLS transform layer (on top of the simulation backend) as a fuzz target. This document places it in `TST-FUZ-09`, excluded from the ADR-024 1:1 core check (§6.1).

### 3.6 Per-Control Tests and Unmapped Controls

- The "Control" column of `test-items.md` lists the control numbers verified by each item, using the numbers from Security Plan §2.
- All 89 controls in Security Plan §2 (SC-01~SC-89; SC-85~SC-89 were added in revision 2) were cross-checked row by row by mechanically collecting the "Control" column and comparing against the 89-control list.
- Each control is classified by the strongest category among its mapped items:
  - Behavioral: has an executable test that fails when the control is disabled (`REQ-SEC-06`). Its "Disable Method" is listed in the table below.
  - Demonstration: a CI/build check verified to fail on a demonstration change that intentionally introduces a violation. Disabling the check would allow the demonstration to pass, satisfying `REQ-SEC-06`.
  - Check-only: reads and compares artifacts or configuration without a demonstration verifying failure when disabled.
  - Deferred: a control behind a decision point, mapped only to deferred items.
- Disable Method (second review V2-C-20, `REQ-SEC-06` verification clause): one of the three methods accepted by the requirement (decision-point mutation, bad-implementation switch, or artifact-change demonstration). Any row without a disable method counts as failing `REQ-SEC-06`.
  - `V`: `CONTROL_POINT` decision mutation (§3.2, `TST-SEC-02`) for controls with a predicate expression.
  - `S`: bad-implementation switch (§3.4 S-n) for structural controls without a predicate expression.
  - Apply rows under `V`: rows where the policy compiler applies settings to OpenSSL (SC-36, 38, 40, 43) are also wrapped in `CONTROL_POINT(SC-nn, item, applied_value)`, and mutation applies "the weakest value accepted by the library". Grouped calls are disabled one by one via item number. Tests required to fail per item are defined in ADR-023 §3-1 table (rev 5): SC-36 item 1 `TST-INT-20`, item 2 `TST-INT-21`; SC-38 items 1·2 `TST-INT-25`, `TST-CNF-03`, `TST-CNF-04`, items 3~6 `TST-INT-25`; SC-40 `TST-INT-25`, `TST-CNF-04`, `TST-INT-38`; SC-43 items 1·2 `TST-INT-26`. If a weaker value is not accepted by that version, that version row is marked "N/A".

| Category | Disable Method | Count | Controls |
|----------|----------------|------:|----------|
| Behavioral | `V` | 47 | SC-01~05, SC-07, SC-08, SC-16~21, SC-27~36, SC-38, SC-39, SC-40, SC-41, SC-42, SC-43, SC-45, SC-47, SC-50, SC-51~55, SC-59, SC-65, SC-70, SC-79~84, SC-89 |
| Behavioral | `S` | 15 | SC-37(S-15), SC-44(S-12), SC-46(S-8), SC-48(S-7), SC-56(S-5), SC-57(S-2, S-13), SC-58(S-9), SC-60(S-16), SC-62(S-17), SC-63(S-10), SC-69(S-6), SC-74(S-11), SC-86(S-18), SC-87(S-19), SC-88(S-14) |
| Demonstration | | 14 | SC-49(`TST-BLD-15`), SC-61(`TST-SEC-08` (2): CMake change removing format check fails to trigger configure error), SC-64(`TST-SEC-01`: demonstration of an active control with `CONTROL_POINT` removed), SC-66(`TST-CHK-05`), SC-67·SC-72(`TST-BLD-11`), SC-68(`TST-BLD-11` fuzzing demo PR), SC-71(`TST-BLD-13`), SC-73(`TST-SEC-09`, `TST-BLD-16`), SC-75(`TST-CHK-06`), SC-76(`TST-CHK-07`), SC-77(`TST-CHK-08`), SC-78(`TST-CHK-09`), SC-85(`TST-BLD-18`: contrast showing symbols present in test build artifacts) |
| Check-only | | 0 | - |
| Deferred | | 13 | SC-06(`TST-HLD-02`), SC-09~15, SC-22~26 (`TST-HLD-03`~`07`) |
| No test | | 0 | - (SC-89 moved to `V` by adding `TST-UNIT-26`; Security Plan R-19 (3)) |
| Total | | 89 | |

Changes from the second review:
- SC-75, SC-77: added demonstration changes (action pinned by tag; SBOM with one direct dependency removed) to `TST-CHK-06` and `TST-CHK-08`, moving them from "Check-only" to "Demonstration" (V2-C-18). The reviewer's point that the requirement verification clause need not change is correct.
- SC-68: added fuzzing demo PR and per-target runtime to `TST-BLD-11`, moving it to "Demonstration". The prior edition's "Behavioral" classification mistakenly counted testing a fuzz target as gate effectiveness (V2-C-19).
- SC-64: control-linkage CI. Because the cross-check job (`TST-SEC-01`) is a CI check rather than a behavioral test, it was moved to "Demonstration".
- Following Security Plan R-19 and the revised `REQ-SEC-06` verification clause, the seven prior "negative test (`N`)" controls were moved to methods accepted by the requirement: SC-37, 60, 62, 86, 87 to switches S-15~S-19; SC-50 to version-check decision mutation (`V`); SC-61 to artifact-change demonstration.
- SC-85~SC-88: new controls. Tagged SC-85 on `TST-BLD-18`, SC-86 on `TST-INT-09`, SC-87 on `TST-CON-09`, and SC-88 on `TST-SIM-14`, `TST-INT-13`, `TST-SIM-16`.
- Classification of structural controls as "Behavioral" was manual in the prior edition. Disable methods are now explicit in the table, and switches were added for SC-44, 46, 48, 58, 63, 69, 74, and 88 which previously lacked `S`.

Security Plan §2.0a (machine-readable source) was regenerated from this section and `test-items.md` and matches the table above (Behavioral 62, Demonstration 14, Deferred 13, Total 89). A row-by-row re-audit of the "Tests/Checks" column was not repeated this time (§13 item 12).

- The 13 deferred controls have no items running in this phase and no enforcement points until their decision points open (conditional rows in the security plan).
- Among controls counted as Behavioral or Demonstration, some only cover part of the control statement's verdicts. Verdict-level cross-checking was performed only on the 34 controls inspected in the second review and the items below (§13 item 12):
  - SC-38: version floor, cipher suites, renegotiation_info, renegotiation rejection, no compression, security level 2 (`TST-INT-25`). Whether peers emitting renegotiation, compression, or weak keys can be built with OpenSSL is to be verified. Disable method is apply-row mutation items 1~6 (ADR-023 §3-1); items 3~6 will allow mutants to survive if such peers cannot be constructed.
  - SC-40: datagram and QUIC profiles are added after their decision points.
  - SC-42: CRL and hard/soft OCSP stapling (`TST-INT-24`). How to construct a test server attaching a staple is to be verified.
  - SC-50: whether a binary built against 3.5 can load 4.x libssl is not in research (`TST-INT-36`, to be verified).
  - SC-60: observation method after destruction and after policy compilation is to be verified. The meaning of `cleanse_plaintext` is pending clarification on the ADR-027 side (`TST-SEC-10`).
  - SC-65: creation errors for 0 and negative values and warnings for named disable are checked across four config paths (`TST-SEC-04`). Design alignment is complete (ADR-023·ADR-006 §7-1 rev 4, SC-65 rev 2), resolving the design-pending state. It remains listed here only because a verdict-level check confirming the four paths cover every factory function in the initial release has not been run.
  - SC-71: linker hardening, compiler hardening flags, and standard-library hardening both enabled and disabled (`TST-BLD-13`). No MSVC artifact check exists (method to be verified, Security Plan R-14).
  - SC-59: non-logging of secrets, headers, bodies, and Close reasons (`TST-SEC-06`), text-field sanitization of remote strings (`TST-SEC-11`), and observer reason strings (`TST-SIM-39`). Whether the text-field type covers every remote-string path can only be verified once the inventory of log call sites exists.
  - SC-52, SC-53, SC-54: cases were expanded in this revision via `TST-UNIT-04`, `09`, `11`, `20`, `25`. There is no mechanical check confirming a test exists for every verdict.

### 3.7 Unmitigated Threats and Accepted Risks in the Threat Model

- Unmitigated threats (UT) and accepted risks (AR) in Threat Model §5 are not test targets. Because there is no control (UT) or the risk was explicitly accepted (AR), there is no requirement or control distinguishing pass from fail. Accordingly, this document does not place UT or AR IDs in the "Target REQ" or "Control" columns.
- The table below selects those where observation or measurement still yields useful information. Measurement items exist for recording; pass/fail verdicts rely solely on the requirements or controls already attached to those items.

| Item | Include? | Test | Reason |
|------|----------|------|--------|
| UT-01 Connection rate limiting | No | - | No control exists, so there is no verdict to observe |
| UT-02 GAP-PRT-09·10 response rules | Later | TST-CNF-05 | Tests will be created per row once `PV-32` produces the MUST checklist |
| UT-03 Handshake CPU asymmetry | Yes (measurement) | TST-PERF-06 | Measuring CPU per handshake and CPU while `H` slots are saturated informs quantitative defense decisions |
| UT-04 Lifetime violation inside user callback | No | - | Code outside the library |
| UT-05 Total memory of connections x limits | Yes (measurement) | TST-PERF-07 | Filling every connection to its limit and measuring RSS observes total memory |
| UT-06 Timing side channels | No | - | Out of scope |
| UT-07 RFC sections not read in R8 | Later | TST-CNF-05 | Same as UT-02 |
| AR-01 C++ memory safety | Already present | sanitizer configs, `FUZ`, `TST-FLT-09`, `TST-FLT-12` | Mitigates residual risk; no test measures the risk itself |
| AR-02 Compat facade plaintext default | Yes (observation) | TST-INT-33 | Pins the accepted scope strictly to the compatibility path |
| AR-03 Revocation check off by default | Already present | TST-INT-24 | Verifies default value |
| AR-04 Compat facade bind-all-interfaces | Yes (observation) | TST-INT-33 | Observes actual bind address log alongside mandatory bind on new API |
| AR-05 `insecure_no_verification` | Already present | TST-INT-31 | Observes warning log and counter |
| AR-06 Named `unlimited` | Already present | TST-SEC-04 | Observes warning and metric emission when selected |
| AR-07 Windows race-condition gap | Not measured | §4.4 mitigations | The gap is the absence of a tool and cannot be measured by a test. Failure logs from repeated concurrency tests on `W` feed the risk register |
| AR-08 Distro libssl update lag | No | - | Consumer environment. Only the version floor (`TST-BLD-04`) is checked on our side |
| AR-09 Ticket key exposure window | Already present | TST-INT-26 | Verifies key rotation when resumption is enabled |

The two threats added in Security Plan revision 1 are observable via tests:

| Threat | Test | Verdict |
|--------|------|---------|
| TH-53 Legacy-style component's forbidden paths (F1, F3) triggered inside a callback invoked by peer disconnect | Added release inside close/error callback triggered by peer RST to `TST-LIFE-10` (3); `TST-LIFE-12` (F3) | Diagnose and terminate (SC-58). Residual risk depends on consumer code (`PV-41`) and cannot be reduced by tests |
| TH-54 Adopted sockets are not subject to in-flight handshake cap `H` | `TST-INT-34` (4), (6), `TST-INT-37` (adoption group cap, TSan) | Adopted TLS handshakes proceed even while `H` is saturated (by design). Adoption-group connection and per-remote-address caps (SC-01, SC-02), handshake deadline (SC-16), and `K_max` (SC-29) still apply |

### 3.8 Role of Coverage

- Coverage is used to find missing tests, not as a numeric gate.
  - Reason: SQLite reports that while maintaining 100% MC/DC, code reshaped for MC/DC tended to become more vulnerable to fuzzing, and notes that most test CPU is spent on fuzzing `[R9-C74]`.
  - To the "coverage targets and MC/DC" question handed off by Requirements §5.1, the answer is: "No numeric target; gate only on 100% execution of core error-return points" (judgment).
- Exactly one coverage gate is enforced: every error-return point in the cores must be executed (`REQ-SEC-07`, `TST-SEC-07`).
- Tools: Clang source-based coverage `[R9-C71]`; gcov on GCC configurations `[R9-C72]`.
- Mechanically locating "error-return points" requires markers; fed back in §12 R-11.

## 4. Environments and CI Matrix

### 4.1 Notation

| Symbol | Meaning |
|--------|---------|
| `L`, `M`, `W` | Linux, macOS, Windows |
| A | ASan+UBSan. Leak detection is default on `L` and enabled via `detect_leaks=1` on `M` `[R9-C01]` |
| T | TSan. Requires PIE and full instrumentation `[R9-C07]`. Dependencies (OpenSSL, thread_system, common_system) are also built instrumented (`ASM-71`) |
| R | Release (optimized, no sanitizers) |
| V | Coverage |
| F | libFuzzer with ASan+UBSan (`-fsanitize=fuzzer,address`) `[R9-C14]` |
| S | MSan. Requires full instrumentation and supports Linux-family only `[R9-C05]` |
| `O*` | OpenSSL 3.5, 4.0, 4.1 |
| `O-kl` | OpenSSL 3.5 built with `enable-sslkeylog` (K-22). The sole slot exercising key-logging defenses (2)(3) |
| Debug Heap | MSVC Debug CRT heap checks and test allocation counter (K-07). Memory-error verdict mechanism on `W`. `W · A` in the item table is read as this on `W` (`test-items.md` §0) |
| N | "TLS disabled" package build (TLS architecture §19.2). Does not link OpenSSL |

### 4.2 CI Matrix

Compiler floors are GCC 13, Clang 17, and MSVC 2022. In the Cadence column, "PR" means a required pre-merge check, and "Nightly" / "Weekly" mean scheduled runs on the default branch. All cadences are provisional and finalized once repository visibility and cost (`ASM-70`) are decided.

| Slot | Platform / Compiler | Config | OpenSSL | Layers Run | Cadence |
|------|---------------------|--------|---------|------------|---------|
| K-01 | `L` GCC 13 | A | 3.5 | UNIT, CON, FLT, SIM, INT (excluding T items), LIFE, SEC-03~07, SEC-10, SEC-11, API, BLD | PR |
| K-02 | `L` Clang 17 | A + TSA warnings-as-errors | 4.0 | UNIT, CON, FLT, SIM, INT (excluding T items), LIFE | PR |
| K-03 | `L` Clang 17 | T | 3.5 | INT T items, LIFE T items, all SIM (single loop but has resolver workers) | PR |
| K-04 | `L` Clang 17 | R | 4.1 | UNIT, CON, SIM, INT, LIFE, BLD-05 | PR |
| K-05 | `M` system Clang | A | 3.5 | UNIT, CON, FLT, SIM, INT (excluding T items), LIFE, SEC-10, SEC-11, FUZ-08 | PR |
| K-06 | `M` system Clang | T | 3.5 | INT·LIFE T items | Nightly |
| K-07 | `W` MSVC 2022 Debug | Debug Heap | 3.5 | UNIT, CON, FLT-05·06·08, SIM, INT (excluding T items), LIFE, API-01~05, BLD-12 | PR |
| K-08 | `W` MSVC 2022 | R | 4.1 | UNIT, CON, SIM, INT, LIFE | Nightly |
| K-09 | `W` ASan | A (experimental) | 3.5 | INT-14, LIFE-04, SIM | Nightly, non-gating (§4.4) |
| K-10 | `L` Clang 17 | V | 3.5 | UNIT, SIM, FUZ-08 replay -> SEC-07 | PR (core), Nightly (full) |
| K-11 | `L` Clang 17 | F | None (core), 3.5 for FUZ-09 | FUZ-01~07, FUZ-09 | PR 600s, batch 3600s every 6h (§6) |
| K-12 | `L` Clang 17 | S | None (core) | UNIT core items, FUZ-08 replay | Weekly |
| K-13 | `L` Clang 17 | A | 3.5 | SEC-01 (PR), SEC-02 (Nightly), §3.4 switch builds (Nightly), CNF-05 (PR), CHK-10 (PR) | PR, Nightly |
| K-14 | `L`·`M`·`W` | R | 3.5 | API-01, 07, 08, 09, 10, 11, BLD-01~04, 08, 10, 14, 18, SEC-08 (1)~(3), SEC-09 | PR (when headers/build files change), Nightly (all). SEC-08·SEC-09·BLD-18 also pre-release |
| K-15 | `L` | R, Docker | 3.5, 4.0, 4.1 | CNF-01~04, CNF-06, CNF-07, IOP-01~03 (IOP-03 is `L` only; no `M` slot, §13 item 7) | Nightly; PRs modifying WebSocket/TLS paths |
| K-16 | `L` | R | 3.5 | PERF-01~03, 05~07 | Nightly·Weekly (06·07 weekly) |
| K-17 | `L` | A | 3.5 | PERF-04, FLT-09, FLT-12 | Weekly·Nightly; FLT-12 pre-release (G-8; criteria to promote to automatic gate are in `TST-FLT-12` pass criteria) |
| K-18 | `L` shared library | R | 3.5 | BLD-13 (includes UNIT·SIM builds with stdlib hardening enabled), API-12, API-07 (shared form) | Release, Nightly |
| K-19 | `L`·`M`·`W` | R | - | Probe job: IPv6 loopback (`ASM-62`), non-loopback interface addresses (runner for original `REQ-SEC-03` verdict), per-runner ephemeral port range (finalizing 32 in `REQ-TST-10`) | Weekly |
| K-20 | `L` Clang 17 | A + N | None | INT-35, BLD-15(N), BLD-16, BLD-17(N), BLD-18(N), FLT-13(N), UNIT-17 adapter test (N) | PR |
| K-21 | `L` | R | 3.5 build, 4.0·4.1 runtime | INT-36 | Nightly |
| K-22 | `L` | R | `O-kl` | SEC-08 (4) | Nightly, pre-release |

`O*` items run in K-01 (3.5), K-02 (4.0), and K-04 (4.1). `O*` items in K-15 (CNF-03, CNF-04, CNF-07, IOP-01) run across all three versions. `M` and `W` run only 3.5.

Assignment rules (second review V2-C-01):
- Every enabled item is assigned to at least one slot above. A slot listing only a layer name runs all enabled items in that layer (excluding items whose Environment column is incompatible with the slot's config, e.g., INT in K-01 excludes T items).
- The six items that lacked a slot in the prior edition (CNF-05, CNF-07, IOP-03, SEC-08, SEC-09, SEC-10) are now assigned to K-13, K-15, K-14·K-22, K-14, and K-01·K-05.
- `TST-CHK-10` cross-checks per-job test lists in CI config against this table, the item table, and the §11.2 unit table. Enabled items in zero slots or zero units must be 0. The same check was run via a manual script while writing this document and yielded 0.
- K numbers here name CI slots. `api-compatibility.md` §13 uses the same prefix K-01~K-11 for feedback items. Within this document, CI slots are always qualified as "slot K-nn" or with §4.2. Namespace separation is handed off to the conventions document (V2-E-23).

### 4.3 Excluded Combinations and Reasons

| Excluded Combination | Reason |
|----------------------|--------|
| TSan on `W` | Windows is not supported `[R9-C06]`. Mitigations in §4.4 |
| Leak detection on `W` | Windows is not on the LSan support list `[R9-C03]`. Leak verdicts on `W` use before/after diffs of the test allocation counter (`test-items.md` §0) |
| `O-kl` on `M`·`W` | How to build option-enabled libssl per platform is not in research (to be verified alongside `PV-27`). Platform differences in build detection and runtime defense are therefore not observed by K-22 (§13) |
| Combining ASan+TSan, TSan+MSan, or LSan+TSan in one build | Incompatible sanitizer combinations `[R9-C09]` |
| Full runtime and TLS under MSan | Requires full instrumentation `[R9-C05]`, which would require building OpenSSL and thread_system under MSan. Restricted to dependency-free cores. Standard library instrumentation issues are noted in §13 |
| All 3 OpenSSL versions x all 3 OSes | Version differences arise in OpenSSL and `ossl_compat`, orthogonal to OS (judgment). macOS concurrent job limit is 5 across plans `[R9-C81]`. Version-OS interaction defects may be missed (§13) |
| Fuzzing on `M`·`W` | Cores contain no platform-specific code (ADR-024). Windows libFuzzer is unsupported without ASan and does not support `/MD` builds `[R9-C14]`. `M` runs corpus replay only (`TST-FUZ-08`) |
| Conformance tools on `M`·`W` | Autobahn recommends its Docker image `[R9-C44]`. Whether Docker is available on hosted `M`·`W` runners is not in research (to be verified: add runner image docs as claims in R9). Only testssl.sh runs on `L`·`M` `[R9-C48]` |
| io_uring slot | io_uring was not adopted (ADR-001). If adopted, inspect runner sysctl first `[R9-C83]` |
| 32-bit builds | Outside scope document. TSan states no plan to support 32-bit `[R9-C06]` |

### 4.4 Windows Tooling Gaps and Mitigations

Gaps:
- No TSan `[R9-C06]`. No LSan `[R9-C03]`.
- Documentation notes ASan on Windows is not as well supported as other ports `[R9-C02]`. That source is Clang documentation; MSVC ASan support is not in research (to be verified).
- UBSan supports Windows `[R9-C04]`; whether it works with MSVC is not in research (to be verified).

Mitigations (judgment):
1. Keep Windows-specific code thin. Only the IOCP backend and Windows `sys_api` implementation are Windows-specific (ADR-001, ADR-011). All runtime, TLS, and protocol code above them is shared and tested under TSan on `L`·`M`.
2. Run the same contract suite (`CON`) and IOCP fault injection (`TST-FLT-08`) on Windows. Deallocation counts are judged with the test allocation counter rather than relying on a memory-error detector.
3. Run concurrency items (`TST-INT-01`, `02`, `11`, `12`, `13`) on `W` as well. While this cannot detect races directly, it catches symptoms (counter violations, deadlocks, crashes). Repeat count is 10x that of `L` (provisional; finalized at 0 failures over 1 week on `W` within job time limits).
4. Statically verify loop capabilities with Thread Safety Analysis (ADR-011). TSA is compile-time with zero runtime cost `[R9-C59]`. Whether Windows sources can be compiled with Clang for TSA is not in research (to be verified: prototype syntax-only checking of `W` sources with Clang on `L`).
5. Add and verify claims in R9 for alternatives to `ASM-61` (such as unresearched Application Verifier). Update K-09 based on findings.
6. K-09 (`W` ASan) is an experimental slot and non-gating until false-positive rate and support scope are verified. The "also runs on Windows" clause of `REQ-API-28` is judged via K-07's Debug Heap and allocation counter (§12 R-8).

### 4.5 Static Analysis

- TSA (`-Wthread-safety` `[R9-C60]`) runs with warnings-as-errors in K-02. Checking for blocking calls and callbacks inside internal lock sections (second check of `REQ-IO-24`, `TST-BLD-07`) combines TSA annotations with source search.
- clang-tidy `[R9-C61]`, Clang Static Analyzer `[R9-C62]`, and CodeQL `[R9-C64]` are not mandatory gates in this document; what to gate on is left to build requirements (recommended `REQ-BLD`) and the detailed plan.

### 4.6 Runners and Cost (Research Claims)

- Public repository standard runners: `L`·`W` 4 CPU/16GB, macOS M1 3 CPU/7GB, free `[R9-C79]`.
- Private repository standard runners: `L`·`W` 2 CPU/8GB, billed against quota `[R9-C80]`.
- Job timeout is 6 hours (5 days self-hosted). macOS concurrent job limit is 5 across plans `[R9-C81]`.
- TSan is 5~15x slower and uses 5~10x memory `[R9-C06]`.
- Given these facts, in a private repository, PR runs of K-03 and K-06 could dominate cost (judgment). If `ASM-70` proves false, move K-03 to nightly and record the reduced "block every PR" coverage of `REQ-BLD-02` as a risk.
- Stability of performance measurements on hosted runners is unverified in research (`ASM-72`, `R9-C58`). Therefore, `PERF` uses relative comparisons within the same run rather than absolute thresholds.

## 5. Seam Usage

| Seam (ADR-011) | UNIT | CON | FLT | SIM | INT | LIFE | FUZ | SEC | PERF |
|----------------|:----:|:---:|:---:|:---:|:---:|:----:|:---:|:---:|:----:|
| `io_backend` swap: simulation backend | | O | | O | | O | | O | |
| `sys_api` decorator (fault injection, syscall counting) | | | O | | O (TLS-off count) | | | | |
| `clock_source` fake clock (sole time source; no wall-clock seam, ADR-011 §8) | O | O (sim) | | O | O (tickets, ADR-022 §5-1) | | | O | |
| `resolver` fake resolver | | | | O | O (failure path) | | | | |
| Caller-driven execution (`run_once`, `run_until_idle`, `run`) | | O (sim) | | O | | O | | O | |
| Seed source | O | O (sim) | O | O | | | | O | |
| Instrumentation query (pending ops, queued bytes, limit counters, runtime internal thread count) | | O | O | O | O | O | | O | O |
| Process thread count query (test-support target, ADR-011 §7 (b), `PV-15`) | | | | | O | O | | | |
| TSA wrapper and loop capability | Full build (K-02) | | | | | | | | |
| Core `feed(span)` entry point | O | | | | | | O | O | |
| `CONTROL_POINT` | | | | | | | | O | |
| Random-source test translation unit (swapped at link time in test builds, ADR-011 §1, verdict J3; absence from product verified by `TST-BLD-18`) | | | O (FLT-13) | | | | | | |
| Collector-cycle formation hook (collector thread waits at barrier right before join, `PV-14` (3)) and "currently collecting context" slot query | | | | | | O (LIFE-12) | | | |
| Death test harness (runs scenario in child process; parent checks exit code and diagnostic message) | | | | | | O (LIFE-02, 10, 12) | | | |
| Bad-implementation switches (§3.4) | | O | O | O | O | O | | O | |

Death test execution method (second review V2-C-25): the scenario runs in a child process. The parent checks that the child exited abnormally (`std::terminate`), that the diagnostic message appears on child stderr, and that it completed within 10s (required value). Child spawning varies by platform: `L`·`M` default to re-executing the test binary (avoiding `fork` in multithreaded processes; judgment), and `W` has no `fork` and only re-executes. Settings to prevent `abort` from popping up a dialog and hanging under K-07 (Debug CRT), and whether a re-executed child runs cleanly under TSan in T config, are to be verified (§12 R-30, §13 item 16).

Thread verdict rule (ADR-011 §7): items checking that no threads remain (`TST-LIFE-01`, `03`, `05`, `11`, `12` control, `TST-LIFE-10` control) pass when the runtime's internal thread count is 0 and the process thread count equals the post-warmup baseline. If the internal count is 0 but the process count differs, thread names are checked to determine whether the extra thread belongs to the runtime; if not, that run is re-executed with the simulated resolver and recorded. Platform query methods are defined by `PV-15`.

The risk of simulation diverging from real OS behavior is mitigated as follows:

1. Every `CON` item has both a simulation column and real-backend columns. A failure on a real backend that passes on simulation is treated as a simulation bug: the case is added to the simulation backend and the corresponding `SIM` items are re-run.
2. For semantics verified in `SIM` that could differ under real threads or real backends, an equivalent-verdict item is placed in `INT`. The pairs are listed below. The second review (V2-C-12) found and added four unpaired items. Remaining `SIM` items were not individually audited for this criterion (§13 item 2).

| `SIM` | `INT` Pair | Real-Environment-Only Aspect |
|-------|------------|------------------------------|
| TST-SIM-13 | TST-INT-11 | Stop waiting for in-progress callbacks |
| TST-SIM-14 | TST-INT-13 | Stop and close from inside a callback |
| TST-SIM-10 | TST-INT-01 | Callback serialization |
| TST-SIM-12 | TST-INT-43 | Setter replacement vs. dispatch on another thread |
| TST-SIM-15 | TST-INT-11 (c) | Blocking methods |
| TST-SIM-17 | TST-INT-40 | Exceptions in thread_system pool worker loop |
| TST-SIM-19 | TST-INT-44 | Resolution task count on real pool queue |
| TST-SIM-26 | TST-INT-42 | Handshake deadline and late bytes on real backend |
| TST-SIM-31 | TST-INT-41 | OS async write submission holding buffer |

3. The list of OS behaviors modeled by the simulation backend (remaining data after half-close, error kind after RST, short writes) is kept identical to the contract-test case list. Simulation does not fabricate behaviors outside that list (judgment).
4. Seed exploration job: nightly runs of the `SIM` suite use N new seeds (provisional: 1,000) outside the fixed seed set. Any failing seed is added to the fixed seed set. This follows FoundationDB's seed-replay approach (verified part of `R9-C25`; judgment).

## 6. Fuzzing Plan

### 6.1 Targets

Targets are 1:1 with the I/O-free cores in ADR-024. Correspondence between the core list and fuzz target list is checked by `TST-BLD-10`.

| Core | Fuzz Target | Invariants (Beyond No Crash) |
|------|-------------|------------------------------|
| `http1_request_parser` | `TST-FUZ-01` | Action enum is a defined value; core allocation <= sum of limits |
| `http1_response_parser` | `TST-FUZ-02` | Same |
| `http1_serializer` | `TST-FUZ-03` | Either returns an error, or re-parsing the output with the request parser reproduces the input |
| `ws_handshake` | `TST-FUZ-04` | Defined result per role |
| `ws_frame_codec` | `TST-FUZ-05` | No length-summation overflow |
| `ws_message_assembler` | `TST-FUZ-06` | Buffered bytes <= limit |
| `ws_close_machine` | `TST-FUZ-07` | State-transition assertions; no data output after Close |

When a decision point opens, its core fuzz target is added under the same rule.

The TLS transform layer is not a core, yet Security Plan §4.3 designates it as a fuzz target, so it is tracked as `TST-FUZ-09`. Because it embeds OpenSSL, whether it satisfies fuzz-target prerequisites (no global state mutation, deterministic `[R9-C13]`) is to be verified by feeding the same input twice and checking identical coverage and results. If it fails those prerequisites, `TST-FUZ-09` is used solely for crash discovery, and reproduction uses malformed-record injection in `SIM`.

### 6.2 Engine and Configuration

- Engine: libFuzzer `[R9-C12]`.
  - Cores satisfy fuzz-target prerequisites by design (survive any input, deterministic, fast, no global state mutation `[R9-C13]`): no I/O, threads, clocks, globals, or loggers (ADR-024).
  - Because the original authors have ceased active work on libFuzzer `[R9-C12]`, the same entry points must be runnable with another engine. Whether AFL++ `[R9-C15]` can directly use `LLVMFuzzerTestOneInput` entry points is not in research (to be verified: add claim to R9).
- Sanitizers: ASan+UBSan `[R9-C14]`. MSan is used only for corpus replay in K-12.
- Build macro `FUZZING_BUILD_MODE_UNSAFE_FOR_PRODUCTION` is defined only in fuzzing builds, with no behavior changes gated on it (judgment: cores have no time or randomness, so there is nothing to alter).
- Stateful cores (`ws_close_machine`, handshake) use harnesses that interpret input bytes as event sequences. Structure-aware mutation (libprotobuf-mutator `[R9-C21]`) is not used initially; revisit if coverage reports show states unreachable by byte harnesses.

### 6.3 Corpus

- Sources:
  1. Hand-crafted cases: raw input bytes from `UNIT` used directly as seeds.
  2. Conformance recordings: frames captured from Autobahn runs (`TST-CNF-01`, `02`) by the harness serve as WebSocket seeds, following nghttp2's practice of seeding from h2spec and client runs `[R9-C24]`.
  3. RFC example messages (RFC 9112, 6455), extracted alongside building the `PV-32` MUST checklist.
  4. Regression inputs: discovered crash inputs and the length values from `R2-C114`.
- Management:
  - Seeds and regression inputs live in per-target directories in the repository and go through PR review.
  - Fuzzer-grown corpora live in a separate storage location. ClusterFuzzLite provides an optional `storage-repo` setting for corpus storage `[R9-C20]`; whether to use it is decided alongside repository visibility.
  - Corpus minimization runs in a weekly job (judgment).

### 6.4 Cadence

- PR: fuzz targets for modified cores run for 600 seconds. This matches the PR-mode value in ClusterFuzzLite's example workflow `[R9-C20]`; CIFuzz also specifies a 600-second minimum scaled to project size `[R9-C19]`.
- Batch: every 6 hours, 3600 seconds per target. Matches ClusterFuzzLite's example batch mode `[R9-C20]` and fits within the 6-hour job limit `[R9-C81]`.
- Replay: every PR replays the full corpus under config A (`TST-FUZ-08`). This is fast and deterministic.
- OSS-Fuzz: a new repository is not expected to meet onboarding criteria initially (`ASM-65`, `R9-C17`). Once eligible, migrate to CIFuzz, which requires OSS-Fuzz integration `[R9-C19]`.

### 6.5 Turning Discovered Inputs into Regression Tests

1. Minimize the crashing input.
2. Place the minimized input in the target's regression directory so `TST-FUZ-08` replays it on every PR.
3. If the defect is a protocol-rule violation, add a named case to `UNIT` and note in its "Defect Distinguished" column that it was discovered via fuzzing.
4. Record the input, target, and commit in the issue. The fix PR may merge only with the test from step 3 included.

## 7. Conformance and Interoperability

### 7.1 Tools and Peers by Protocol

| Target | Conformance Tool | Interop Peer | Notes |
|--------|------------------|--------------|-------|
| WebSocket server | Autobahn `fuzzingclient` mode (e.g., TCP 9001, 521 cases) `[R9-C44]` -> `TST-CNF-01` | Autobahn itself | Opening handshake cases are noted as in development `[R9-C44]`; handshake is covered by `TST-UNIT-21` |
| WebSocket client | Autobahn `fuzzingserver` mode `[R9-C44]` -> `TST-CNF-02` | Same | |
| WSS | No tool. Autobahn runs plaintext; TLS is covered by the TLS row | Peer of `TST-IOP-01` | Judgment: Autobahn image pins OpenSSL 1.1.1w `[R9-C44]`, so WSS results over it have little bearing on our TLS version policy |
| TLS server | tlsfuzzer `[R9-C49]` -> `TST-CNF-03`; testssl.sh `[R9-C48]` -> `TST-CNF-04` | Client from another TLS implementation (below) | tlsfuzzer targets servers and checks that malformed inputs elicit expected alerts `[R9-C49]` |
| TLS client | No tool in research (`ASM-75`). Custom harness and scripted peer -> `TST-CNF-07`. tlsfuzzer targets servers `[R9-C49]`. Whether TLS-Attacker `[R9-C50]` can act as a server to test clients is not in research (to be verified) | Server from another TLS implementation. Certificate variants (`self-signed`, `expired`) from local badssl `[R9-C51]` can serve as peers for `TST-INT-19` | Local badssl requires `/etc/hosts` entries and trusting a root CA `[R9-C51]`. Our client accepts trust anchors via config, so no system store changes are needed (judgment) |
| HTTP/1.1 client | No tool in research; h2spec is for HTTP/2 servers `[R9-C45]` | Custom scripted server (`TST-CNF-06`) | `ASM-75`. `REQ-TST-11` is tested via custom harness and `PV-32` MUST checklist cross-check (`TST-CNF-05`). Selecting a peer HTTP server implementation is to be verified |
| HTTP/1.1 request parser (WebSocket server handshake) | No tool | - | Evaluate HTTP Garden differential testing at J-1; it finds parsing discrepancies across origin servers `[R9-C23]`. How to integrate our parser into that framework is to be verified |
| UDP | No tool | - | Whether `TST-CON-07` suffices is noted in §13 |

The first candidate for "another TLS implementation" is OpenSSL's CLI tools (`s_server`, `s_client`). Capabilities of those tools are not R9 claims, though `REQ-TLS-36`'s verification clause already uses `s_client -early_data`. Marked "to be verified"; the verification task is adding OpenSSL CLI server/client options as claims in R7 or R9. s2n-tls orchestrates interop across client/server binaries of different implementations using pytest `[R9-C70]`; `TST-IOP-01` follows this pattern (judgment).

### 7.2 Verdict Rules

- Autobahn: 0 cases classified as failed in the report. The exact result category names and handling of intermediate categories such as "non-strict" are not in research (to be verified: add report format as a claim in R9). Until verified, every category other than passing (including intermediate categories) is counted as a failure. The only exceptions are case numbers with documented reasons in a pinned list in the harness repo, where edits to the list require review (second review V2-C-23); no per-case manual judgment is permitted.
- permessage-deflate cases: before J-1, the extension is not negotiated, so those cases must complete as "extension declined".
- tlsfuzzer: pin the script list in the harness repo; every script in the list must pass. Scripts expecting features we intentionally reject (TLS 1.1 and below, renegotiation, etc.) are excluded from the list with documented reasons; rejection of those features itself is tested by `TST-INT-25`.
- All reports are preserved as CI artifacts (`REQ-TST-11`).

### 7.3 Limitations of Aging Tools (`ASM-73`) and Mitigations

- Limitations:
  - The Autobahn image is pinned to `pypy:2-7-bullseye` (Python 2.7.18, OpenSSL 1.1.1w) `[R9-C44]`. Without updates, it will not cover post-RFC 6455 changes or newer attack patterns.
  - h2spec targets RFC 7540 and RFC 7541 `[R9-C45]` and may not reflect RFC 9113 changes. Used only at J-2.
- Mitigations:
  1. Attach our own test ID to every row of the MUST checklist (`PV-32`, `TST-CNF-05`). External tool results supplement rather than replace this checklist.
  2. If a tool stops running (e.g., broken container image), phase gate approval (§11) records "no tool result" as a risk and judges solely on the MUST checklist tests; this decision requires human sign-off.
  3. Pin tool versions and review result diffs whenever a version changes.

### 7.4 Additions at Decision Points

| Point | Additions |
|-------|-----------|
| J-1 | HTTP/1.1 server conformance: custom scripted client and MUST checklist (RFC 9112). Evaluate HTTP Garden (`R9-C23`, to be verified). Autobahn permessage-deflate cases (`R9-C44`). Decompression bomb test (`REQ-PRT-46`). LZ4 safe-function scan (`REQ-PRT-47`) |
| J-2 | h2spec `-j` JUnit reporting (`R9-C45`). h2load load testing (`R9-C46`). gRPC interop cases (`R9-C52`). No HTTP/2 client tool in research (`ASM-68`) -> custom harness. nghttp2 corpus (`R9-C24`) |
| J-3 | QUIC Interop Runner (`R9-C47`): requires Python 3, Docker, docker compose, Wireshark 4.5.0+. Receives test case via `TESTCASE`; unsupported exits 127. Add Docker and `linux/amd64` assumptions from Requirements §5.1 to K-15 |
| J-4 | No DTLS conformance tool in research (to be verified). OpenSSL DTLS peer and cookie/boundary tests from `PV-28` |

## 8. Suspected Legacy Defects and Regression Tests

Every item from `summary.md` §5 has a test ensuring the defect does not recur in the new implementation. All §5 items came from code inspection and were not reproduced by execution.

| §5 Item | Claims | Verification Basis | New Implementation Regression Test | Legacy Reproduction Experiment |
|---------|--------|--------------------|------------------------------------|--------------------------------|
| No QUIC certificate verification | `R2-C80` | Search | J-3 (`REQ-TLS-15` QUIC column) | |
| No hostname verification or SNI | `R2-C79` | Search | TST-INT-20, TST-INT-21 | |
| `wss://` plaintext, `secure_ws_*` plaintext alias | `R2-C81`, `R2-C109` | Inspection | TST-INT-18 | |
| Plaintext default, TLS config struct unread | `R2-C82`, `R2-C77` | Inspection | TST-SEC-03, TST-INT-18 | |
| Inconsistent TLS minimum version | `R2-C75` | Static inference | TST-INT-23, TST-INT-25, TST-CNF-04 | * X-1 |
| `verify_peer` semantics differ across transports | `R2-C111` | Inspection | TST-INT-23 | |
| gRPC channel TLS config unread | `R2-C113` | Inspection | J-2 | |
| h2c path, `InsecureServerCredentials` | `R2-C40` | Inspection | J-2 (`REQ-PRT-44`) | |
| HTTP/1.1 server limit-exceeded path reads cleared buffer | `R2-C112` | Static inference | TST-UNIT-07 (core limit+1, ASan), TST-FUZ-01; server path at J-1 | * X-2 |
| WebSocket frame length integer overflow | `R2-C114` | Static inference | TST-UNIT-16, TST-FUZ-05 (pinned regression input) | * X-3 |
| Stack variable access after TLS handshake timeout | `R2-C116` | Static inference (high confidence) | TST-SIM-26 | * X-4 |
| Overlapping writes on a single connection | `R2-C88`, `R4-C103`, `R1-C161` | Inspection (interleaving unexecuted) | TST-INT-04, TST-SIM-30 | * X-5 |
| Send backpressure not enforced | `R1-C161`, `R2-C88` | Inspection | TST-SIM-08, TST-API-13 | |
| No idle cleanup or timeouts | `R2-C91` | Search | TST-SIM-03 | |
| Rate limiter unused | `R2-C90` | Search | No corresponding requirement; connection cap (TST-SIM-09) and Ping rate (TST-UNIT-20) only | |
| No connection count cap | `R2-C89`, `R2-C49` | Search | TST-SIM-09 | |
| HTTP/2 frame size / stream count unenforced, unbounded body | `R2-C86`, `R2-C117` | Static inference | J-2 | * X-6 (only if J-2 opens) |
| HTTP parser lacks header validation, duplicate check, request-line cap | `R2-C83`, `R2-C84` | Inspection | TST-UNIT-05, TST-UNIT-06, TST-UNIT-07 | |
| No gzip/deflate output cap | `R2-C87` | Inspection | J-1 (`REQ-PRT-46`) | |
| No QUIC address validation or DTLS cookie | `R2-C93`, `R2-C94` | Search | J-3, J-4 | |
| Bind address ignored | `R2-C110` | Inspection | TST-INT-17 | |
| Quality gates do not block CI | `R2-C68`~`C70` | Workflow inspection | TST-BLD-11 | |
| Windows builds only (no test execution) | `R2-C67` | Workflow inspection | TST-BLD-12 | |
| gRPC server is a stub | `R2-C40`, `R2-C42` | Inspection | J-2 | |

Additional regression candidates handed off by Requirements §5.1:

| Claim | Summary | New Implementation Test |
|-------|---------|-------------------------|
| `R2-C64` | Legacy flaky-test workarounds (high-frequency send lifetime SEGFAULT, connect-failure cleanup, 22 places skipped under sanitizers) | High-frequency send lifetime: TST-INT-04, TST-INT-14. Connect-failure cleanup: TST-CON-05, TST-FLT-09. The new suite never skips tests under sanitizers; skip markers are allowed only for platform-exclusion labels (checked by `TST-BLD-12`) |
| `R2-C101` | Recently fixed defect categories | Cross-check each category against the table above in the detailed plan; add any uncovered category to this table |

`*` marks items to reproduce against the legacy implementation: items based on "static inference" and overlapping writes whose interleaving was not executed. These are experiments on `784f226`, not tests of the new implementation. Results provide evidence for notifying legacy maintainers and justifying entries in the behavior change list (Appendix B). The detailed plan moves these into `WBS` tasks.

| Experiment | Method | What the Result Changes |
|------------|--------|-------------------------|
| X-1 | Connect each legacy TLS client/server combination against TLS 1.2-only and 1.3-only peers | Whether Appendix B needs a version-floor change row |
| X-2 | Send a limit+1 request to the legacy HTTP/1.1 server under an ASan build | Confidence in `R2-C112`; input to J-1 decision |
| X-3 | Send a frame with `payload_len >= 2^64-14` to legacy WebSocket under a UBSan build | Same (`R2-C114`) |
| X-4 | Connect legacy TLS client to an unresponsive server and trigger the 10s timeout under an ASan build | Wording of Appendix B-9 |
| X-5 | Call `send` concurrently from multiple threads on a legacy session (same verdict as `TST-INT-04`) | Wording of Appendix B-2; justification for pacs_system SOUP-006 patch |
| X-6 | Send frames and streams exceeding advertised limits to legacy HTTP/2 server (only if J-2 opens) | Input to J-2 decision |
| X-7 | Call own `stop()` inside receive callbacks of legacy server and client. Execute an actual `784f226` build; if it does not return within 10s (provisional), record as deadlock. Do not substitute corpus or static code reading | Verification of `ASM-13` (deadlock on `stop` inside callback), which the requirements doc designates as an execution experiment; "legacy" description of SC-88 (`R1-C155` (b)). Same experiment as X-7 in the detailed plan (second review V2-E-17) |

## 9. Compatibility Testing

### 9.1 Source Compatibility and Co-Linking

| Test | Scope | Item |
|------|-------|------|
| Consumer usage corpus compilation | Appendix A call patterns, pacs_system `auto` patterns, all 4 facades and field assignments. Baseline is the D5 set of `784f226` (ADR-040 §1). Return-value lines use the corpus updated per ADR-042 §1 guidance | TST-API-01 |
| Derived-class instantiation | Implementing only baseline pure virtuals | TST-API-02 |
| `Result` type stability | Across every build-option combination | TST-API-03 |
| Session dynamic type and public interface session callbacks | ADR-043 §3 | TST-API-04, TST-API-05 |
| Public header static checks | `throw`, `asio`, documentation comments | TST-API-06 |
| Co-linking legacy and new modules | Single executable, echo on both sides, ASan ODR, `#error` on mixing in one translation unit (ADR-045 §1·2) | TST-API-07 |
| Installation and identification | Dual-package install prefix | TST-API-08, TST-BLD-02 |
| Representative example migrations | Three dependency types | TST-API-11 |
| ABI | Public symbol comparison across patch releases (ADR-046 §3) | TST-API-12 |
| Removed and deprecated names | Negative compilation and deprecation warnings | TST-API-14 |
| Error-value mapping table | Pin the table in `api-compatibility.md` §16 as tests | TST-UNIT-22 |

The corpus is built by `PV-42`. Until `PV-42` completes, `TST-API-01` has nothing to judge; therefore, passing the compatibility layer phase (§11) requires `PV-42` completion.

### 9.2 Per-Row Tests for the Behavior Change List

`REQ-MIG-07` requires a test ID for every row of Appendix B. The source of truth is `api-compatibility.md` §11 (B-1~B-24 filled with design outcomes, plus C-01~C-33). Requirements Appendix B has also been updated through C-33 (second review V2-B-12). Cross-checking is performed by `TST-API-10`.

| Appendix B | Behavior Change | Test |
|------------|-----------------|------|
| B-1 | Immediate error at send limit | TST-SIM-08, TST-API-13 |
| B-2 | Per-connection serialization | TST-INT-04 |
| B-3 | Write failure notification | TST-INT-07 |
| B-4 | tcp facade `timeout` applied or rejected | TST-CON-05, TST-UNIT-02, TST-SEC-03 |
| B-5 | Effect of `use_ssl` | TST-INT-18, TST-INT-19 |
| B-6 | Hostname verification | TST-INT-20 |
| B-7 | QUIC server certificate verification | J-3 (test ID assigned when opened) |
| B-8 | HTTPS, `wss://` | TST-INT-18 |
| B-9 | TLS client `start` non-blocking, safe after timeout | TST-SIM-15, TST-SIM-26 |
| B-10 | Server listen address | TST-INT-17. Dual-stack behavior is defined by IO architecture; IPv6 path added after `ASM-62` verification |
| B-11 | No guarantee on received chunk size | TST-SIM-06, TST-INT-08 |
| B-12 | Idle connection cleanup | TST-SIM-03 |
| B-13 | Connection count cap | TST-SIM-09 |
| B-14 | Receive queue limit | TST-SIM-07 |
| B-15 | `stop` inside callback | TST-SIM-14, TST-INT-13 |
| B-16 | Sessions and callbacks after stop | TST-INT-14, TST-LIFE-04 |
| B-17 | Static destruction leaks | TST-LIFE-08, TST-LIFE-01 |
| B-18 | Framing comments | TST-API-06 |
| B-19 | `Result` type | TST-API-03 |
| B-20 | Drop queued sends on stop (including no close_notify for TLS) | TST-SIM-13 (control condition), TST-SIM-25 |
| B-21 | Effective timing of callback setters | TST-SIM-12 |
| B-22 | Non-blocking `start()` | TST-SIM-15, TST-INT-29 |
| B-23 | Internal `stop()` and `wait_for_stop()` | TST-SIM-14, TST-SIM-16 |
| B-24 | Callback exceptions | TST-SIM-17 |
| C-01 | No disconnect notification on stop | TST-SIM-13 |
| C-02 | Reject + close on saturation in compatibility path | TST-SIM-08, TST-API-13 |
| C-03 | Facade return type `Result<shared_ptr<...>>` | TST-API-01 |
| C-04 | Repeated `start`, reconnect on finished client | TST-INT-29 (1)(2) |
| C-05 | `messaging_session` deprecated, setter returns `VoidResult` | TST-API-14, TST-API-05 |
| C-06 | Error categories and values | TST-UNIT-22 |
| C-07 | Threading model of legacy-style components | TST-INT-30 |
| C-08 | Release of legacy-style component inside own callback | TST-LIFE-10, TST-LIFE-11, TST-LIFE-12 (V2-B-16) |
| C-09 | Removal of concrete classes, etc. | TST-API-14 |
| C-10 | Callback serialization when sharing runtime | TST-INT-30 |
| C-11 | Package, target, file names, install root | TST-API-08, TST-BLD-02 |
| C-12 | Removal of `namespace network_system` | TST-API-14 |
| C-13 | Ambiguity of prior forward declarations | TST-API-14 |
| C-14 | `thread_pool_interface` deprecated | TST-API-14 |
| C-15 | Virtual functions added to interfaces | TST-API-02. Cases for consumer derived classes with same-named members added from `PV-48` results |
| C-16 | Relationship between per-session and server callbacks | TST-SIM-12 |
| C-17 | Previously unread configuration fields | TST-SEC-03, TST-UNIT-02 |
| C-18 | `cipher_list`, unknown `tls_version` | TST-UNIT-02 |
| C-19 | `verify_certificate=false` (silent, visible only in logs) | TST-INT-31 (judged via warning log and counter) |
| C-20 | Rejection of bare LF in responses | TST-UNIT-13 |
| C-21 | Send error on forbidden characters in fields, connection kept alive | TST-UNIT-09, TST-CNF-06 |
| C-22 | Release run with `SSLKEYLOGFILE` set | TST-SEC-08 |
| C-23 | TLS connected-notification timing | TST-SIM-33 |
| C-24 | Absence of pre-decision protocols | TST-SEC-09 |
| C-25 | No close_notify on `stop()` | Merged into B-20 (TST-SIM-25) |
| C-26 | TLS session resumption disabled by default | TST-INT-26 |
| C-27 | TCP client `timeout` applied as connect deadline | TST-SIM-36 |
| C-28 | Send saturation judged on reserved bytes (including framing and TLS expansion) | TST-API-13 |
| C-29 | `operation_cancelled` error notification on `abort()` | TST-SIM-34, TST-SIM-25 |
| C-30 | Actual Ping transmission for WebSocket `ping_interval` | TST-SIM-36 |
| C-31 | TLS minimum version (compat `standard`, new API default `messaging`) | TST-INT-38 |
| C-32 | 404 then close on WebSocket server `path` mismatch | TST-SIM-37 |
| C-33 | HTTP client `timeout` applied to connect and response header receipt | TST-SIM-36 |
| C-34 | Non-positive legacy numeric fields: HTTP `timeout`·`pool_size` <= 0 and negative `acquire_timeout` cause creation error; `ping_interval` 0 and `acquire_timeout` 0 map to named disable / infinite wait with warning and counter | TST-SEC-04 (creation error and mapping), TST-SIM-36 (`ping_interval` 0 behavior and warning), TST-INT-39 (`acquire_timeout` 0 and `pool_size`) |
| C-35 | Observer `on_disconnected` reason string contains `message()` only | TST-SIM-39 |
| C-36 | `stop()` inside callback returns success (stop accepted, not completed); completion observed by external thread via `try_wait_for_stop()` | TST-SIM-14, TST-INT-13 |

### 9.3 Test Conditions Derived from ADR-040~047

- ADR-042 §2: an auto-starting facade may miss the connected notification if callbacks are attached right after creation; this race already existed in `784f226` (`R4-C65`). Therefore `TST-INT-29` does not assert receipt of the connected notification and checks `is_connected()` instead.
- ADR-043 §2: precedence rules between observer and individual callbacks are extracted in `PV-48`; cases will be added to `TST-SIM-12` afterward.
- ADR-049 and `api-compatibility.md` §15: the public blocking table adds compatibility rows (final release of legacy-style handle, `try_wait_for_stop`) to ADR-003 §2. `TST-SIM-15` and `TST-API-09` use this full public table as their reference.
- Among the "unsupported usages" in `api-compatibility.md` §17, the three detected ones are verified by death tests (`TST-LIFE-02`, `TST-LIFE-10`). The four undetected ones (static storage duration objects, `fork` children, using `span` after callback return, and anything other than mixed translation units caught at compile time) are not tested. Mixed translation units are tested by `TST-API-07`.
- ADR-044 §3: compatibility `send` does not carry `[[nodiscard]]`. `TST-API-01` must also pass with `-Werror` (judgment: unknown whether consumers use `-Werror`, `PV-44`).
- ADR-046 §1: both static and shared libraries are distributed, activating the condition on `REQ-BLD-06` (`TST-BLD-13`).

### 9.4 ABI Checking Tool

ADR-046 §3 delegates selecting a public-symbol comparison tool to the test plan. Because R9 has no claims on ABI comparison tools, none is selected yet (to be verified). The verification task is adding candidate ABI comparison tools (named after research) as claims in R9 and validating them. Until then, `TST-API-12` checks only "0 removed or altered symbols" via `nm`-style symbol list diffs. This method does not detect layout changes (e.g., struct size changes from added members); this limitation is recorded in §13.

## 10. Relationship to Pre-Verification (PV)

PVs are prototypes and measurements built to lock down decisions; their contents are not repeated here. The table below separates PV artifacts that remain as permanent tests from those that do not.

| PV | Kept as Permanent Tests | Not Kept |
|----|-------------------------|----------|
| `PV-01` | Echo prototype tests -> TST-CON-01~05, TST-PERF-01 | Syscalls per round trip, idle memory comparison (measurements) |
| `PV-02` | `REQ-RT-02`, `04`, `20`, `21` tests -> TST-INT-01 | Comparison of models A and C |
| `PV-03` | Stop tests -> TST-SIM-13, TST-INT-11, TST-LIFE-01~05 | Comparison of two provider implementations |
| `PV-04` | Send path -> TST-SIM-31, TST-INT-04 | Copies-per-byte measurement, dual-option corpus compile |
| `PV-05` | Defined if coroutines are adopted | All |
| `PV-06` | Contract test suite itself -> all `CON`, all `FLT`, TST-BLD-08 | Indirect-call cost measurement |
| `PV-07` | Windows details -> TST-CON-05, 06, TST-FLT-08 | Verification of `ASM-16`, `ASM-12` |
| `PV-08` | macOS `close` EINTR -> TST-FLT-03 | Reading xnu source |
| `PV-09` | 1,000 create/stop cycles -> TST-LIFE-05, 06 | Re-checking thread_system |
| `PV-10` | None | Per-platform clock backing (analysis) |
| `PV-11` | None (`TST-UNIT-01` checks semantics only) | Scale ratio measurement |
| `PV-12` | Slow logger loop latency -> TST-PERF-05 | Cross-check against `R3-C90` |
| `PV-13` | Pattern suite -> TST-SIM-27 | Measuring max `K` (input to finalizing row 37) |
| `PV-14` | All ten tests remain: (1)(2)(4)(5) -> TST-LIFE-11, (3) -> TST-LIFE-12 (formation hook and confirmation, including sim config), (6) -> TST-LIFE-02, TST-LIFE-10, (7) -> TST-INT-30, (8) -> adds user `IExecutor` case to TST-LIFE-04, (9) -> TST-INT-34, (10) -> TST-SIM-34 | If results retract ADR-009 §3-10 (missed cycle or false detection), TST-LIFE-11·12 and `REQ-RT-27` change |
| `PV-15` | Process thread-count query on three platforms -> test-support target (§5 thread verdict rule) | Query jitter measurements; jittery platforms judge only by internal counter and log the query |
| `PV-20`, `PV-21` | Three-case fixture -> TST-SIM-24, TST-SIM-25 | Recording discrimination return values |
| `PV-22` | Transform-layer tests -> TST-SIM-20~28, TST-IOP-01 | Per-connection memory measurement |
| `PV-23` | Ticket-disabled server check and key rotation -> TST-INT-26 | |
| `PV-24` | `renegotiation_info` rejection -> TST-INT-25 | System config impact check (analysis) |
| `PV-25` | Three-version build -> TST-BLD-05 | FFDHE and `SSL_set1_dnsname` check |
| `PV-26` | Empty trust-store error (recommended `REQ-TLS-21`) -> TST-INT-32 | macOS loading method |
| `PV-27` | Black-box test -> TST-SEC-08 (3); option-built libssl -> K-22 and TST-SEC-08 (4) | Option detection method, `O-kl` libssl build recipe |
| `PV-28`~`PV-30` | Defined when decision points open | |
| `PV-31` | None (`TST-BLD-15` checks source call only, `TST-UNIT-17` checks key shape only, `TST-FLT-13` checks failure handling only) | Properties of OS RNG calls (`ASM-59`, ADR-027 §3-1, doc check) |
| `PV-32` | MUST checklist -> input to TST-CNF-05 | Authoring the checklist |
| `PV-33` | Markers, list, mutation builds -> TST-SEC-01, 02 | |
| `PV-34` | `F` report -> `K_max` calculation input for TST-SIM-27 | Per-chain measurements |
| `PV-36` | TLS client MUST checklist -> reference for TST-CNF-07 | Authoring checklist and responsibility split |
| `PV-35` | Ticket key callback and new-session callback fixture -> TST-INT-26 | Callback names and return values; if verdict cannot be hooked, convert TST-INT-26 to a short-period real-time test |
| `PV-40` | Result determines disconnect-notification verdict in TST-SIM-13 | |
| `PV-41` | Legacy-style self-thread release -> TST-LIFE-10; mutual-capture cycle (F3) -> TST-LIFE-12; thread count by component count -> TST-INT-30 | Resolution latency measurement, hunting mutual captures in consumer code |
| `PV-42` | Corpus -> TST-API-01 | Comparing two return-type options |
| `PV-43` | Per-facade start table -> TST-INT-29 | Recording legacy behavior |
| `PV-44` | Saturation default -> TST-API-13 | Surveying consumer warning flags |
| `PV-45` | Inline namespace prototype -> TST-API-07 | |
| `PV-46` | Link forms -> TST-BLD-13, TST-API-12 | |
| `PV-47` | Asio socket adoption example -> TST-API-11 | |
| `PV-48` | Session member signatures -> TST-API-04, 05, TST-SIM-12 | |
| `PV-49` | Consumer error comparisons -> may update table in TST-UNIT-22 | Consumer code survey |
| `PV-51` | None (whether legacy `http_client` blocks only affects guide entries; non-blocking of new client is TST-SIM-38, TST-API-06) | Static reading of `784f226`, consumer call-context survey |
| `PV-50` | Whether `wait_for_stop` is overridden -> return type in TST-SIM-16 | Consumer code survey |

## 11. Phase Pass Criteria

### 11.1 Common Rules

- A unit passes when both of the following hold on the same commit (second review V2-C-22):
  - All PR slots assigned to that unit's items (§11.2 "Slots" column) are green.
  - All nightly/weekly slots assigned to that unit's items have been green for 7 consecutive recent runs (provisional). Non-gating slots (K-09) and probe jobs (K-19) are excluded from this condition.
- A unit does not pass if any of the following exist:
  - Any quarantined item
  - Any surviving mutant (§3.2) or non-failing switch contrast (§3.4)
  - Any entry for that unit's code in a sanitizer suppression file
- Any failure recorded as "design pending" on an item in the unit table (e.g., 0-value check in `TST-SEC-04`) blocks that unit from passing until the design is aligned and expected values are fixed.

### 11.2 Per-Unit Criteria

| Unit | Required Items | Slots | Additional Conditions |
|------|----------------|-------|-----------------------|
| Runtime Core | UNIT-01~03, all CON, all FLT, SIM-01~19 and SIM-31·32·34·35, INT-01~17 and INT-28·34·37·40~45, LIFE-01~09·11·12, SEC-03, SEC-04, SEC-11, BLD-01·03·06~09·11·12·18 | PR: K-01~05, K-07, K-10, K-13, K-14, K-20. Nightly/Weekly: K-06, K-08, K-16, K-17 | `PV-01`~`PV-03`, `PV-06`, `PV-09`, `PV-14`, `PV-15` complete. TST-PERF-01 passes. TST-FLT-09 torture passes for every N |
| TLS | SIM-20~28, SIM-33, INT-18~27, INT-31, INT-32, INT-35, INT-36, SEC-10, FUZ-09, CNF-03, CNF-04, CNF-07, IOP-01, IOP-03, SEC-08, BLD-04, BLD-05, BLD-15, BLD-16, BLD-17 | PR: K-01~05, K-07, K-11, K-14, K-20. Nightly: K-08, K-15, K-21, K-22 | Passes across all three versions (`O*`). `PV-20`~`PV-27`, `PV-35` complete. Pinned tlsfuzzer list passes |
| Protocols | UNIT-04~21 (excluding deferred UNIT-08), UNIT-24~26, FLT-13, SIM-29, SIM-30, FUZ-01~08, CNF-01, 02, 05, 06, SEC-01, 02, 05, 06, 07, BLD-10 | PR: K-01, K-02, K-04, K-05, K-07, K-10, K-11, K-13, K-14, K-20. Nightly/Weekly: K-08, K-12, K-15 | 0 new crashes across 72 cumulative hours (provisional) of batch fuzzing per target. 0 failures in both Autobahn modes. `PV-32` complete and every row of MUST checklist has a test ID |
| Compatibility Layer | All API, UNIT-22, SIM-36~39, INT-38, INT-39, INT-29, INT-30, INT-33, LIFE-10, SEC-09, BLD-02, BLD-13, BLD-14 | PR: K-01, K-02, K-04, K-05, K-07, K-14. Nightly/Release: K-08, K-18 | `PV-40`~`PV-52` complete (V2-B-10; includes `PV-51` for whether legacy `http_client` blocks and `PV-52` for legacy numeric 0 handling because C-34's expected values depend on it). Every row of §9.2 passes |
| Transition | All four above; IOP-02, PERF-02~07 | Slots of the four above plus K-15, K-16, K-17 | This row lists only new-module tests; per-consumer phases and pass criteria have `plan/execution/migration.md` §4.3 as source of truth. Audit items `TST-CHK-01`~`04` pass (§2.4). `TST-CHK-03` runs throughout transition. `TST-CHK-05`~`09` audit recommended requirements, so they are not pass gates but have results recorded before initial release. `TST-CHK-10` (CI matrix cross-check) is a pass condition for all units. `TST-PERF-06` checks record presence rather than a pass/fail threshold. Deferred items (`HLD`) belong to no unit. Results of §8 reproduction experiments X-1~X-5 recorded. Representative examples (TST-API-11) pass |

### 11.3 Handling Flaky Tests

1. `SIM`, `UNIT`, and `FUZ` replay must be deterministic.
   - If the same seed produces different outcomes, that is a determinism defect, not a flaky test.
   - Never retry; file as a defect.
2. Never retry sanitizer reports.
3. Retries apply only to items carrying an explicit keyword.
   - The two keywords are `timing-dependent` and `flaky`.
   - Follows curl's practice of retrying only tests tagged with keywords such as `flaky` or `timing-dependent` via `--retry` `[R9-C76]`, `[R9-C86]`.
   - Attaching a keyword requires a linked issue explaining the reason.
   - Keywords may not be attached to items covering mandatory requirements, items running in T config, or targets of §3.4 switch contrasts (second review V2-C-23). If such an item flakes, it moves to quarantine under rule 6, blocking its unit from passing.
4. Keyword-tagged items report failure only after 3 consecutive failures, following the mitigation of treating flaky-marked tests as failed only on 3 consecutive failures `[R9-C85]`.
   - Interaction between rules 4 and 6: if a keyword item fails and then passes on retry within one run, that commit has both a pass and a failure, so the failure still feeds rule 6 quarantine detection. Retries affect reporting only and do not exempt an item from quarantine.
5. Every run logs its seed and test execution order.
   - The seed for randomized test ordering is fixed monthly, following curl's practice of deriving the seed from year and month `[R9-C76]`.
6. Quarantine: any item producing both pass and fail on the same commit receives the quarantine label automatically from execution logs, and an issue is filed automatically `[R9-C85]`.
   - Quarantined items keep running but do not block merges.
   - If an item covering a mandatory requirement is quarantined, its unit does not pass per §11.1.
7. Timeouts can be scaled via an environment variable multiplier, following libuv's timeout-scaling env var for slow machines `[R9-C77]`. Default multiplier in T config is 5 (provisional), based on the lower bound of TSan's 5~15x slowdown `[R9-C06]`, finalized from K-03 runtime distributions.
8. No test uses wall-clock `sleep` to synchronize ordering; ordering is synchronized via fake clocks or explicit synchronization points.

### 11.4 Provisional Values Defined Here and Finalization Methods

| Value | Where Used | Finalization Method |
|-------|------------|---------------------|
| `CON-02` 5s timeout | TST-CON-02 | 3x maximum of runtime distributions across `L`·`M`·`W` |
| `CON-08` 10,000 real-backend iterations | TST-CON-08 | Maximum iterations fitting within 10% of job time |
| `UNIT-15` 4 KiB core allocation headroom | TST-UNIT-15 | Measure fixed state size of the core |
| `PERF-04` RSS slope 1 MiB/hour | TST-PERF-04 | Slope distribution across first 3 soak runs |
| `W` concurrency repeat 10x | §4.4 | 0 failures over 1 week and within job time |
| T config timeout multiplier 5 | §11.3 rule 7 | K-03 runtime distribution |
| Seed exploration 1,000 seeds | §5 rule 4 | Maximum fitting within nightly job time |
| Batch fuzzing 72 hours | §11.2 | Distribution of per-target coverage plateau times |
| Nightly 7 consecutive green runs | §11.1 | Re-evaluate from nightly failure rate at first unit pass |
| Mutation job PR scope | §3.2 | Measure full mutation build time |
| `UNIT-11` 4 KiB allocation headroom | TST-UNIT-11 | Same as `UNIT-15` |
| `SIM-08` 64 KiB memory headroom | TST-SIM-08 | 2x maximum net allocation growth when peer is reading |
| `SIM-34` 4 MiB queued volume | TST-SIM-34 | Re-set to minimum value exceeding send cap (row 21) |
| `SIM-35` 10,000 loop iterations and 1/2 ratio | TST-SIM-35 | Per-iteration throughput distribution of a single normal connection; ratio follows `REQ-SEC-05` once fixed |
| `INT-30` 1·8·64 components | TST-INT-30 | Plug in maximum components per process found in consumer survey (`PV-41`) |
| `INT-37` 4 loops, 8 threads, 1,000 iterations | TST-INT-37 | Maximum iterations within 10% of `L` T-config job time |
| `INT-42` deadline 1~50 ms, 1,000 iterations | TST-INT-42 | Range where >=10% of peer bytes land before and >=10% after deadline; iterations within 10% of T-config job time |
| `CON-08` Debug Heap iterations | TST-CON-08 | Same method as `L` |
| Log text-field cap 256 bytes (ADR-012 §6 provisional) | TST-SEC-11 | Inspect max field length logged across the full test suite and feed back to ADR-012 |
| `INT-29` 100 reconnect iterations | TST-INT-29 | Maximum iterations within 10% of T-config job time |
| `FLT-12` 7 consecutive runs for gate promotion | TST-FLT-12 | Re-evaluate from first pre-release run history |
| Nightly/Weekly 7 consecutive runs | §11.1 | Same as "Nightly 7 consecutive green runs" above |

## 12. Feedback to Requirements and Architecture

| ID | Target | Details | Kind | Resolution |
|----|--------|---------|------|------------|
| R-1 | `REQ-TMR-06` and `tls-protocol-security.md` §5.3 | `REQ-TMR-06`'s statement and verification include the close-wait deadline, yet TLS doc §5.3 states it is "not yet in `REQ-TMR-06`'s deadline list". One must be fixed | Conflicting wording | Accepted. Requested fix in Requirements (TLS) document |
| R-2 | `REQ-SEC-03` verification | "Connecting via another interface address fails" requires a non-loopback address on the runner, which is not established in research. Add fallback verdict (`getsockname` returns `127.0.0.1`) when no such address exists, informed by probe job K-19 | Unverifiable wording | Accepted. Updated Requirements (Security) verification. Confirmed reflected: fallback verdict and "1 original-verdict run per release" added to `REQ-SEC-03`; aligned `TST-INT-17` and K-19 |
| R-3 | `REQ-TMR-04` verification and ADR-011 | Verification says "shift fake wall clock +/-1 hour", but ADR-011's `clock_source` does not specify a wall clock. If the runtime never reads wall clock, this test distinguishes nothing. Either add a wall-clock seam or change verification to "clock API scan (`TST-BLD-07`)" | Requirement lacking seam | Accepted. No wall-clock seam added; `REQ-TMR-04` verification updated to "banned wall-clock API scan + expiration via injected clock only + analysis (`PV-10`)". Removed fake wall-clock test from `TST-SIM-05`. Confirmed reflected: ADR-011 §8, `REQ-TMR-04` verification; `TST-SIM-05` and `TST-BLD-07` aligned |
| R-4 | `REQ-TLS-34`, `REQ-TLS-35` verification and ADR-022·027 | "Inject a clock" holds only if OpenSSL's ticket timestamps follow the runtime's injected clock, which architecture lacked. Either specify the wiring or change verification to a short-period real-time test | Requirement lacking seam | Accepted. Verification updated to "injected clock if design provides wiring, otherwise real time". Confirmed reflected: ADR-022 §5-1 and `PV-35`; `TST-INT-26` aligned |
| R-5 | `REQ-TST-11` | Tool list (h2spec, Autobahn, tlsfuzzer) misaligned with scope: h2spec has no use before J-2, and TLS client / HTTP/1.1 client have no tools in research. Specify "in-scope tools per phase" and "custom harness + MUST checklist where no tool exists"; promote HTTP/1.1 client tool absence to an assumption like `ASM-68` | Verification scope | Accepted. Updated `REQ-TST-11` and promoted client-tool absence to an assumption. Confirmed reflected: `REQ-TST-11` verification and `ASM-75`; added `TST-CNF-07`. TLS client MUST checklist remains as R-21 |
| R-6 | `REQ-SEC-05` verification | "2x vs. baseline" flakes under runner noise (`ASM-72`, unverified). Specify same-run relative comparison and repeat count, or add a simulation-backend verdict based on "loop steps progressed by other connections" | Flaky wording | Accepted. Simulation loop-step count became primary verdict. Confirmed reflected: `REQ-SEC-05` primary verdict is simulation; added `TST-SIM-35` and demoted `TST-PERF-02` to secondary |
| R-7 | `REQ-PRT-23` verification | "No duplicates or sequential patterns" left "sequential pattern" undefined (read here as constant difference between consecutive keys). Define it; checking `crypto_random` as source is handled by source scan (`TST-BLD-15`) | Unverifiable wording | Accepted. Verification wording updated. Confirmed reflected: definitions (a)(b) in `REQ-PRT-23` secondary test; `TST-UNIT-17` aligned |
| R-8 | `REQ-API-28` verification | Reading "also runs on Windows" as an ASan test is unverifiable because Windows ASan support is limited `[R9-C02]` and MSVC ASan is unresearched. Specify Debug Heap and allocation counter on Windows | Unverifiable wording | Accepted. Confirmed reflected: `REQ-API-28` verification (Debug Heap and allocation counter); `TST-INT-14` aligned |
| R-9 | Missing requirement (transition) | Legacy-module and new-module consumers may communicate over the wire during transition, with no requirement covering it. `TST-IOP-02` had no target REQ. Decide whether to promote to a requirement | Missing requirement | Requirements (API) checked research for legacy wire-format facts and promoted to requirement/assumption. Confirmed reflected: `TST-IOP-02` and `ASM-34` (UDP row) in `REQ-API-21` verification; TLS row remains as R-24 |
| R-10 | Security Plan §2 | Control table established the target for `TST-SEC-01`, leaving handling of "conditional (J-n)" rows. Add a conditional-marker column in the machine-readable format (SC-64) so the cross-check allows "no enforcement point" for conditional rows | Verdict method | Requested conditional-marker column in Security Plan |
| R-11 | `REQ-SEC-07` and ADR-024 | "Every parser error-return point" cannot be located from coverage reports alone. Add a rule in core design routing error returns through a single function or marker | Requirement lacking seam | Assigned to TLS/protocol architecture. Confirmed reflected: ADR-024 §4-1 (`PARSE_FAIL`·`LIMIT_FAIL`); `TST-SEC-07` aligned |
| R-12 | `REQ-SEC-09` verification | gRPC metadata does not exist before J-2. Change to "for every implemented path" | Scope | Accepted. Requested fix in verification wording |
| R-13 | `REQ-API-35` verification | Verification says "each row matches ADR-003 §2 table", whereas the public table (`api-compatibility.md` §15) also includes compatibility rows from ADR-049 §1 (final release of legacy-style handle, `try_wait_for_stop`). Add ADR-049 §1 to the verification reference; `TST-API-09` checks the combined table | Mismatched reference | Accepted. Confirmed reflected: `REQ-API-35` verification; `TST-API-09` aligned |
| R-14 | `REQ-PRT-03`~`07` | Requirements describe server behavior ("send 400") while HTTP server is J-1, yet WebSocket server handshake uses the same request parser now. Clarify whether these apply to handshake now; this doc assumes yes at core level | Scope | Accepted. Updated to "applies to all paths using the request parser; WebSocket server handshake in this phase". Confirmed reflected: Requirements PRT §2.10 applicability table, which moved `REQ-PRT-04` and body limit to after J-1 (§2.3, R-23) |
| R-15 | `REQ-API-24` and ADR-043 §6 | ADR-043 §6 decided "no disconnect notification on connections ended by stop", while `REQ-API-24` wording was pending (Requirements §14.1-3). `TST-SIM-13` followed the ADR meanwhile | Pending wording | Closed. `REQ-API-24` now states connections ended by stop or context destruction do not receive disconnect notifications (reversible by `PV-40`). Added to `TST-SIM-13` Target REQ |
| R-16 | ADR-046 §3 | "Tool selected by test plan", but research has no ABI comparison tool. Adding claims to R9 comes first (§9.4) | Research gap | Handed off to detailed plan as a research-supplement task |
| R-17 | ADR-011 | `REQ-RT-23`, `REQ-RT-24`, `TST-LIFE-01` need per-platform "process thread count". Add thread-count query as a seam in the test-support target; methods across the 3 OSes are not in research | Requirement lacking seam | Assigned to core architecture (ADR-011). Confirmed reflected: ADR-011 §7 and `PV-15`; adopted as §5 thread verdict rule |
| R-18 | `REQ-TST-10` | "32 is provisional, decided in test plan". This doc retains 32; finalized by reading per-runner ephemeral port ranges in probe job K-19 (not yet in research) | Value finalization | Accepted. Updated `REQ-TST-10`. Confirmed reflected: `REQ-TST-10` verification; added ephemeral port range to K-19 |
| R-19 | ADR-024, ADR-027 §3 | `crypto_random` is not injected (ADR-027 §3) and cores have no global state (ADR-024), so `ws_frame_codec` must receive masking keys from the adapter. Specify who generates keys and when. `TST-UNIT-17` splits core vs. adapter tests; "verify by audit" in `REQ-PRT-23` is handled by `TST-BLD-15` source scan | Design gap | Assigned to TLS/protocol architecture. Confirmed reflected: ADR-024 §2-1 (adapter generates) and ADR-027 §3-1 (OS source); aligned `TST-UNIT-17`, `TST-FLT-13`, `TST-BLD-15` |
| R-20 | Security Plan SC-63 and §4.6 ban list | SC-63 specified "`crypto_random` = `RAND_bytes`", whereas ADR-027 §3-1 (rev 3) switched to OS calls (`getrandom`, `arc4random_buf`, `BCryptGenRandom`). `TST-BLD-15` follows the new design; align control text and ban list | Conflicting wording | Resolved: Security Plan rev 1 updated SC-63 and §4.6 ban list to OS sources (`RAND_bytes` remains only as a banned item) |
| R-21 | `REQ-TST-11` (Requirements §5.4 #7) | No PV was assigned to author the TLS client MUST checklist, blocking judgment of "0 untested MUSTs" in `TST-CNF-07` | Unverifiable wording | Resolved: TLS architecture §19.10 and `PV-36` created; wired as reference for `TST-CNF-07` |
| R-22 | `REQ-PRT-23` verification vs. TLS architecture §19.2 test 7, ADR-027 consequence 4 | Requirement specifies N = 1,000 keys; architecture wrote 10,000. This doc uses 1,000; align them | Conflicting values | Resolved: TLS architecture aligned to N = 1,000 and requirement verdict; `TST-UNIT-17` already used requirement value |
| R-23 | Security Plan SC-06, `REQ-SEC-04` row 6 | TLS architecture §8.1 rejects handshake requests with a body as 400, and Requirements PRT §2.10 placed body limit (413) after J-1, leaving SC-06 with no enforcement point this phase. Mark SC-06 conditional (J-1) or `TST-SEC-01` fails | Scope | Resolved: Security Plan rev 1 marked SC-06 conditional (J-1) |
| R-24 | TLS wire compatibility in `REQ-API-21`, TLS architecture | Requirement delegated legacy TLS peer version compatibility (`R2-C75` suspicion) to the TLS doc. Without pass criteria, `TST-IOP-02` TLS row only logged results. Define criteria (e.g., whether a legacy 1.2-only client must connect to a compat facade server) | Missing pass criteria | Resolved: TLS architecture §19.9 added criteria (judge after recording: interop if versions overlap, otherwise explicit failure); updated `TST-IOP-02` TLS row |
| R-25 | ADR-011 §1 (`sys_api`) and `runtime-architecture.md` §8 | TLS architecture §19.2 test 7 and ADR-027 §3-1 injected OS RNG failures via `sys_api`, yet `sys_api`'s target list (socket calls) excluded RNG calls. Clarify whether RNG calls belong in `sys_api` | Requirement lacking seam | Resolved then revised: core architecture briefly added 3 RNG calls to `sys_api`, then main-session verdict J3 retracted it. RNG calls live solely in `crypto_random` implementation file, with failure injection via link-time swapped test translation unit (ADR-011 §1 rev 5). Updated `TST-FLT-13` accordingly and verified absence from product in `TST-BLD-18` |
| R-26 | ADR-023 §3 | Policy-compiler apply rows (SC-36, SC-38, SC-40, SC-43) set OpenSSL options. Define what the "allow" mutation means when wrapped in `CONTROL_POINT` (omit call vs. apply weakest value); until defined, §3.6 cannot confirm "fail when disabled" | Requirement lacking seam | Resolved: ADR-023 §3-1 (rev 5) defines mutation as applying the weakest accepted value, disabled one item at a time by item number. Moved all four to `V` in §3.6; added creation-error check for enabling tickets without rotation config to `TST-INT-26` |
| R-27 | ADR-026 §2-3 and §5 | (1) §5 table lacked rows for chunk-size overflow and excess digits (TLS architecture §8.2 L1 says `malformed`). (2) §2-3 lacked a row for forbidden characters in request-line method/target (`REQ-PRT-57`). `TST-UNIT-11` and `TST-UNIT-09` held candidate values meanwhile | Missing verdict values | Resolved: (1) TLS architecture §8.2 L1 fixed `malformed`. (2) ADR-026 rev 4 added `REQ-PRT-57` rows to §2-3 and §5. Aligned `TST-UNIT-11` and `TST-UNIT-09` |
| R-28 | ADR-048 §1 | Per verdict J4, record `crypto_random` failure values and `error_kind` for sync/async paths and decide whether sync-only values get `error_kind` rows (V2-B-19); `TST-UNIT-22` and `TST-FLT-13` expected tables follow it | Conflicting wording | Resolved: ADR-048 rev 4·5 §1-1. Aligned `TST-UNIT-22` and `TST-FLT-13` |
| R-29 | ADR-023 §2, Security Plan SC-65, and `REQ-SEC-12` | `REQ-SEC-12` makes 0 and negative limits/deadlines a creation error, whereas ADR-023 §2 treated deadline 0 as disabled and SC-65 treated size limit 0 as allowing 0 bytes. Align all three | Conflicting requirement and design | Resolved: ADR-006 §7-1, ADR-007 §8, ADR-023 §2 (rev 4), SC-65 (rev 2). Aligned `TST-SEC-04` and `TST-SIM-03` |
| R-30 | Detailed plan (WBS) and research | Verification tasks: (1) Autobahn report category names (§7.2), (2) suppressing `abort` dialog in K-07 and child re-exec under T config (§5), (3) `O-kl` libssl build method (K-22), (4) constructing OCSP-stapling server and renegotiation/compression/weak-key peers with OpenSSL (`TST-INT-24`, `TST-INT-25`), (5) symbol inspection tool for writable data sections (`TST-BLD-08`). Promote each to R9 claims or PVs | Research gap | Handed off (detailed plan) |

## 13. Low-Confidence Areas

1. Windows concurrency
   - There is no evidence on how many Windows-specific races the §4.4 mitigations (higher repeat counts and symptom checking without TSan) actually catch.
   - Until `ASM-61` yields results, IOCP backend data races rely on code review and TSA (if feasible).
2. Divergence between simulation and real OS
   - There are 9 contract tests (`CON`). Any OS behavior modeled by simulation beyond those 9 is not cross-checked against real OSes.
   - Whether to expand the contract case list will be revisited after `PV-06`.
   - Some semantics are judged only in `SIM`. Only the nine pairs in §5 have real-thread/backend counterparts; remaining `SIM` items were not individually audited for whether real OS behavior could diverge (V2-C-12).
   - In `TST-SIM-26`, "a late completion touching freed state from another thread" should not occur by design (ADR-002 processes a connection's completions and timers on one loop thread); `TST-INT-42` only verifies that real backends preserve that serialization.
3. MSan slot (K-12)
   - MSan requires full instrumentation `[R9-C05]`. Because cores use the C++ standard library, an instrumented stdlib may be required.
   - How to prepare it is not in research; if infeasible, drop K-12.
4. Ticket tests (`TST-INT-26`)
   - Design wires the injected clock via ticket key callbacks and issue-time tracking (ADR-022 §5-1). Callback return semantics and TLS 1.3 new-session callback timing are unknown until `PV-35`. If unworkable, fall back to a short-period real-time test.
5. ABI checks
   - Symbol comparison alone does not detect layout changes (§9.4).
   - ADR-046 notes config structs cannot be made opaque, making layout breakage a real risk.
6. HTTP/1.1 client and TLS client conformance
   - No external tools exist (`ASM-75`). Custom harnesses and MUST checklists cannot catch mistakes where implementation and tests share the same misinterpretation of the RFC.
   - The TLS client MUST checklist (`PV-36`) is scoped to "MUSTs governing how OpenSSL is called", so violations of MUSTs owned by OpenSSL itself will not be caught by `TST-CNF-07`.
7. OpenSSL versions x OS
   - `TST-IOP-03` (close response time measurement) runs only on `L`. No `M` slot exists because Docker peer availability on `M` runners is unverified; finalizing `REQ-SEC-04` row 17 will not observe `M` peer distributions.
   - `M` and `W` run only OpenSSL 3.5, so version-OS interaction bugs (e.g., version differences in system trust-store loading) may be missed.
8. Performance verdicts
   - The 2x verdict in `REQ-SEC-05` and slope verdict in `PERF-04` may false-fail or false-pass due to runner noise (`ASM-72`).
9. Mutation job cost
   - Each point is an independent build; with many points, nightly runs may exceed time limits. In that case, lengthen cadence rather than shrinking the §3.2 target list (judgment).
10. Test counts and coverage
    - Although 169 mandatory requirements map to enabled test items, mapping does not guarantee every case in a requirement is judged. Table requirements like `REQ-SEC-04` were only checked row-by-row via §2.2.
    - 86 mandatory requirements map to only a single enabled test item (87 at the second review; `REQ-TLS-07` grew to two in this revision). For those, the single item's pass criteria must cover every verdict in the requirement's verification clause. Verdict-level cross-checking was done only for the spots found in the second review (§2.2 table); the rest were checked only for mapping. Full cross-checking belongs to test-authoring tasks in the detailed plan.
    - `W` has no sanitizer verdicts: memory errors rely on Debug Heap and the allocation counter, while UBSan-class verdicts exist only on `L`·`M` (`test-items.md` §0). Undefined behavior in Windows-specific code relies on review.
11. Provisional phase-gate numbers
    - Values such as 72-hour fuzzing and 7 consecutive green nightlies lack empirical grounding (§11.4).
12. Late-arriving documents
    - `api-compatibility.md` and `security-plan.md` arrived when this document was nearly finished. Behavior change list, control table, and R-12 were integrated, but remaining sections (API doc §2~10, Security Plan §3 and §5~9) and `threat-model.md` were not re-read from a testing perspective.
    - Control-to-test mapping (§3.6) was assigned manually from control table requirements and descriptions. Verdict-level splitting was done only for the 34 controls audited in the second review and the "partially covered" list in §3.6; remaining behavioral controls will surface gaps when `TST-SEC-01` and the mutation job first run.
    - Row-by-row comparison between Security Plan §2.0a's "Tests/Checks" column and this document's "Control" column was not repeated after Security Plan revision 2.
13. Allocation failure injection (`TST-FLT-12`)
    - Replacing allocator functions in the test binary also fails allocations inside OpenSSL and thread_system. Whether their failure paths produce defined outcomes is unresearched; scoping failures to our own code's allocations may be necessary.
14. Thread verdicts and collector mechanism
    - Platform thread-count query methods are undecided (`PV-15`). On jittery platforms, falling back to the internal counter alone may miss threads unknown to the runtime (inside thread_system).
    - If `PV-14` fails, `REQ-RT-27` is retracted; `TST-LIFE-12` then converts into a death test for "release from another runtime thread is also F1", and `TST-LIFE-10`'s control and `TST-LIFE-11` disappear.
    - `TST-LIFE-02` (3) (user code releasing the execution context on the collector thread) is interpreted as occurring inside a user callback object's destructor released during collection, relying on ADR-003 §3 item 4 ("blocking stop releases callback objects on the thread that called `stop()`").
15. Items without verification means
    - Initially §3.4 had only five representative "known-bad implementation" switches.
    - Remaining items verify their "Defect Distinguished" claim only through §3.2 mutation (control points) or review.
    - §3.4 now has nineteen switches (S-1~S-19), covering structural controls, though regression invariants without a switch still rely on review.
    - Mutation for the four apply-row controls (SC-36, 38, 40, 43) is defined by ADR-023 §3-1 (R-26 resolved); SC-38 items 3~6 depend on whether suitable peer configurations can be built (R-30 (4)).
    - Switches S-15~S-19 remove controls; confirming each switch build removes only the control without altering unrelated behavior relies on reviewing the switch code.
16. Platform differences in death tests (second review V2-C-25)
    - Windows Debug CRT `abort` can pop up a dialog and hang by default (judgment, not a research claim), causing death cases to hit the 10s limit and be misclassified as deadlocks. Until the suppression setting is verified, K-07 death tests (`TST-LIFE-02`, `10`, `12`) may false-fail.
    - Re-executing the child process is the default under T config, but whether it runs cleanly under TSan is to be verified (§12 R-30).
17. Collector-cycle formation (second review V2-C-26)
    - `TST-LIFE-12` forces cycle formation via a formation hook and judges only runs where instrumentation confirms formation. There is no proof the hook always triggers formation on real threads; if many runs fail to form a cycle, fewer than 1,000 runs enter judgment. That count is logged separately, and the hook is revisited if judged runs are too low (judgment).
18. Key-logging libssl slot (K-22)
    - Building `enable-sslkeylog` libssl in CI and verifying option detection against it are to be verified (`PV-27`). Until verified, `TST-SEC-08` (4) cannot run and no slot exercises `REQ-TLS-33`'s build detection or runtime defense.
19. Log-forging defense (`TST-SEC-11`)
    - Log-forging has no research claims and the rule is a design judgment (ADR-012 §6). Tests cover the string kinds enumerated by design; paths outside that list (new log calls) rely on the text-field type blocking raw strings at compile time.

## 14. Supplementary Testing Techniques (Extended Verification Strategy)

> **Convention Note (Judgment)**: The 12 techniques in this section do not replace the existing 13 active layers (`UNIT`~`BLD`) or items `TST-01`~`TST-CHK-10`. They form an **optional extended verification strategy (judgment)** addressing limitations identified in §13 (semantic gaps in fuzzing, Windows TSan/LSan gaps, 86 single-test mandatory requirements, unmodeled real-network degradation, ABI layout check limits, etc.). Promotion to mandatory CI gates (§4.2 `K-01`~`K-22`) is decided at each introduction phase based on cost and false-positive rate.

### 14.1 Prioritized Supplementary Test Catalog

| Priority | Testing Technique | Existing Limitation Addressed | Target Scope (Modules / Decisions) | Representative Tools / Methods | Recommended Execution Timing |
|----------|-------------------|-------------------------------|------------------------------------|--------------------------------|------------------------------|
| **Tier 1 (Immediate)** | **Differential Testing** | §1.2 `FUZ` limit (semantic misinterpretation without crash), §13 item 6 (shared misinterpretation between parser and tests) | `http1_request_parser`, `http1_response_parser`, `ws_frame_codec` | Feed identical inputs to reference parsers (`llhttp`, `picohttpparser`, etc.) to detect request/response smuggling discrepancies | Phase 3 core development · Nightly |
| **Tier 1 (Immediate)** | **Property-Based / Stateful Testing** | State-transition and operation-order combinations missed by manual `UNIT` cases | `timer_heap`, `send_queue` backpressure invariants, `stream_conn`·`stream_tls_transform` state machines, HTTP/WS round-trips | `RapidCheck` etc. to generate random operation sequences + shrinking to minimal counterexamples on failure | Phases 1~3 · PR / Nightly |
| **Tier 1 (Immediate)** | **Network Emulation / Chaos Testing** | `SIM`/`FLT` do not reproduce real OS TCP stack delay, loss, or blackholing | All 5 deadlines (`connect`, `read_idle`, `write_stall`, `idle`, `close`), kernel send/recv buffer saturation backpressure | Linux `tc netem`, `Toxiproxy`, Windows `Clumsy` to inject packet loss, jitter, MTU fragmentation, half-open links | Phases 1·2·5 · Nightly / Pre-release |
| **Tier 2 (Quality / Formal)** | **Structure-Aware Fuzzing** | Low deep-state reachability of raw byte mutation (`FUZ-01`~`07`) | HTTP/1.1 chunk/header combinations, WebSocket handshake, fragmented control frames, adapters | `libprotobuf-mutator` to preserve valid grammar while mutating boundary values, duplicate headers, and sequences | Phase 3 · Batch / Nightly |
| **Tier 2 (Quality / Formal)** | **Automated Mutation Testing** | §13 item 10 (86 mandatory REQs with 1 test), §13 item 15 (invariants outside manual switches `S-1`~`S-19`) | Protocol cores, runtime core boundary checks (`<`<->`<=`, `±1`, `&&`<->`||`) | LLVM-based `Mull` etc. to measure Mutation Score and strengthen weak assertions | Phases 1~4 · Weekly / Pre-release |
| **Tier 2 (Quality / Formal)** | **Stateless Model Checking** | §4.4 absence of Windows TSan, TSan's dependence on executed interleavings | `op_table` `CAS(pending->completed)`, `stop()` gate (`seq_cst`), `slot_table` generation token, `post_queue` | `Relacy`, `CDSChecker` etc. to exhaustively explore atomic memory orderings (`acquire`/`release`) | Phase 1 core implementation · Weekly |
| **Tier 2 (Quality / Formal)** | **Formal Verification / Bounded Model Checking (BMC)** | §13 item 17 (reliance on collector-cycle formation hook), difficulty reproducing multi-state-machine deadlocks | ADR-003 stop protocol, ADR-041 collector list invariants (`I1`~`I4`, `F1`~`F3`), `L1` integer-overflow functions | `TLA+` (deadlock-freedom / liveness proofs), `CBMC` (proof of overflow-freedom in length/count decoders) | Phase 0 PV (`PV-14`) · Phases 1~3 |
| **Tier 3 (Transition / Resilience)** | **Adversarial Load Testing** | Benign load (`PERF`) does not sufficiently verify normal-connection isolation under hostile traffic | `REQ-SEC-04` limit table, `REQ-RT-21` fairness, handshake cap `H`, Ping rate limit | Measure normal-connection p99 under simultaneous Slowloris, Slow Read, R.U.D.Y, WS Ping Flood, and stalled TLS handshakes | Phase 5 pre-release · Weekly |
| **Tier 3 (Transition / Resilience)** | **Consumer-Driven Contract Testing** | `TST-API-01` focuses primarily on corpus compilation | `pacs_system` (DICOM PDU serialization), `messaging_system` (PIMPL reconnect), `common_game_server` (WS/UDP) | Lock key consumer runtime expectations into contract suites to block "silent" regressions | Phases 4~6 · Before consumer migration |
| **Tier 3 (Transition / Resilience)** | **Shadow / Soak Testing** | Slow memory fragmentation (RSS), fd leaks, and p99.9 drift invisible in short runs | Phase 6 parallel consumer operation (`migration.md` §4.3 step 4) | Replicate real workload traffic simultaneously to legacy and new modules for days and compare responses, RSS, fds, and latency | Phase 6 parallel operation |
| **Tier 3 (Transition / Resilience)** | **Automated ABI Regression Testing (`libabigail` / `abidiff`)** | §13 item 5 (symbol diffs miss config struct layout changes) | Public header struct layouts in `inline namespace abi`, vtables, `-fvisibility=hidden` symbols | Automated `abidiff` / `abi-compliance-checker` comparison between releases | Every minor release after initial release |
| **Tier 3 (Conditional Security)** | **Constant-Time / Side-Channel Testing** | Potential timing leaks when secret-comparison or token-validation paths are added | DTLS cookie verification (`J-4`), QUIC stateless reset token (`J-3`), future auth token comparisons | Statistical timing analysis via `dudect` etc. to verify constant-time comparisons | When `J-3`/`J-4` open or secret comparisons are introduced |

### 14.2 Adoption Principles

- **Separation from existing traceability**: supplementary techniques in this section are excluded from the denominators of mandatory requirement coverage (§2.2) and CI slot assignments `K-01`~`K-22` (§4.2). Once an individual technique reliably catches real defects with zero false positives, promote it by creating a dedicated `TST-*` item and CI slot.
- **Linkage to standard specifications**: detailed execution plans for unit and deterministic-layer supplements (differential, property-based, grammar fuzzing, concurrency model checking, automated mutation) live in [`unit-test-plan.md`](../specs/unit-test-plan.md) §5; detailed plans for integration, security, and transition-layer supplements (network emulation, adversarial DoS, formal verification, consumer contracts, shadow/soak, ABI, constant-time) live in [`integration-and-verification-plan.md`](../specs/integration-and-verification-plan.md) §5.

## Revision History

| Date | What Changed | Before | After | Reason |
|------|--------------|--------|-------|--------|
| 2026-12-07 | Added §14 Supplementary Testing Techniques (Extended Verification Strategy) | Centered on 13 active layers and manual switches `S-1`~`S-19` | Organized 12 techniques (differential, property-based, network emulation, structure-aware fuzzing, automated mutation, concurrency model checking, formal verification, adversarial DoS, consumer contract, shadow/soak, automated ABI, constant-time) into 3 priority tiers linked to `plan/specs/` | Addressed request to supplement §13 limits (semantic parser misinterpretation, Windows TSan absence, 86 single-test REQs, real-network degradation, ABI layout, etc.) |
| 2026-12-06 | Initial draft | - | - | - |
| 2026-12-06 | Client chunk-line limit per ADR-026 §5 and TLS architecture §8.2 L1 | `TST-UNIT-11` treated chunk-line limit as `REQ-SEC-04` row 28 value | Test configures L: accepts length L, `limit_exceeded` at L+1, overflow and syntax errors return `malformed` regardless of L | team-lead message (TLS architecture verdict criteria) |
| 2026-12-06 | Narrow re-verification (`v2-recheck-abc.md`) | INT-29 lacked `start` inside disconnect callback; IOP-03 lacked `M` slot; stale counts in §3.6; SC-68 lacked corpus/coverage regression check; SEC-10 verification task unspecified | INT-29 (d), IOP-03 `L`-only with §13 item 7 limitation, updated §3.6 wording, BLD-11 corpus preservation and coverage regression with demonstration, SEC-10 `WBS-0.82` and `cleanse_plaintext` verdict | team-lead message |
| 2026-12-06 | ADR-049 §4 (rev 6), C-36 | No return-value verdict for `stop()` inside callback | Added success return-value check and external-thread `try_wait_for_stop()` completion check to `TST-SIM-14` and `TST-INT-13`; added §9.2 row C-36 | team-lead message |
| 2026-12-06 | ADR-026 §6 (rev 6) | `TST-UNIT-26` only logged missing-Origin and case-sensitivity comparisons | Judged against §6 item 4 expected table (missing header, case, and default-port differences accepted; port/scheme mismatch and 4 unparseable forms return 403; unparseable allowlist entry is creation error) | team-lead message |
| 2026-12-06 | Finalized second-review items (ADR-023 §3-1 rev 5, ADR-026 §5 rev 5, ADR-027 rev 4, `REQ-OBS-10`, detailed plan X-7 and `PV-52`) | §3.6 had 4 `A` controls design-pending; `REQ-SEC-06` partially covered; 210 enabled | Moved 4 apply rows to `V` (Behavioral 62: `V` 47, `S` 15); `REQ-SEC-06` covered (awaiting demonstration verdict, possible gap in SC-38 items 3~6). Updated `TST-UNIT-11` chunk row, `TST-SEC-08` (2) allowlist, `TST-INT-26` tickets without rotation config, `TST-CNF-06` `REQ-PRT-57`. Added `TST-INT-45` (`REQ-OBS-10`); enabled 211, total 229. Added `PV-52` to §11.2 compat unit; made §8 X-7 an execution experiment; resolved R-26 | team-lead message (design-pending resolved, R-26·R-27, detailed plan) |
| 2026-12-06 | Additional second-review updates (ADR-048 rev 4·5, ADR-024 §4-2, ADR-026 rev 4, ADR-006 §7-1, ADR-042·043 reconnect, ADR-012 §6, `api-compatibility.md` C-34·C-35, Security Plan R-19, `REQ-SEC-06` verification clause) | 207 enabled; R-27~R-29 design-pending; 7 negative-test disable methods; SC-89 untested | 210 enabled (UNIT-26 Origin allowlist, SIM-39 observer reason, SEC-11 log text fields), total 228. Updated UNIT-22·FLT-13 (J4, no-ticket-key-notification row), UNIT-09·11·20·25 (values and Close 1002), SEC-04 (4 config paths, ADR-006 §7-1 table, C-34), SIM-03 (named disable), SIM-36·INT-39 (C-34), INT-29 (3 reconnect cases, consumer patterns), INT-32 (Windows exception), SEC-06 (debug level), BLD-13 (stdlib hardening), BLD-18 (demonstration), FLT-12 (G-8 criteria). Added §3.4 S-15~S-19; §3.6 Behavioral 62 (`V` 43, `S` 15, `A` 4), Demonstration 14, Deferred 13, No test 0. §9.2 C-04·C-19·C-34·C-35. Resolved R-27~R-29 | team-lead message (9 design revision notices), `plan-test.md` |
| 2026-12-06 | Second cross-review handling (26 V2-C items plus test-plan share of V2-A·B·D·E, verdicts J3·J4) | 200 enabled, 9 audit, 217 total; 6 enabled items lacked CI slots; 84 controls (Behavioral 61, Demonstration 8, Check-only 2); 5 switches; contradictory §11.1 pass definition | 207 enabled (added UNIT-25, INT-40~44, BLD-18), 10 audit (CHK-10), 225 total. 211 mandatory (source basis): 169 enabled, 4 audit, 38 deferred, 0 unmapped. Assigned 6 items and K-22 (`O-kl`) in §4.2 plus assignment rules. §3.4 switches S-1~S-14. §3.6 89 controls (Behavioral 62: `V` 41, `S` 10, `N` 7, `A` 4 design-pending / Demonstration 13 / Check-only 0 / Deferred 13 / No test 1) with disable methods. §5 death tests, formation hook, RNG translation unit, and 9 SIM<->INT pairs. Rewrote §11.1, added Slots column in §11.2, keyword limits in §11.3, provisional values in §11.4. §12 R-26~R-30 and updated R-25. Expanded §13 items 2·10·12·15 and added 16~18. §2.2 verification-clause table; §8 X-7 | team-lead message (second review handling), `reviews/v2-plan/dispositions/plan-test.md` |
| 2026-12-06 | Cross-check with ADR-026 §5 (rev 1) | HTTP/1.1 client response pass criteria did not pin error values or allowed "handle as TE" | Aligned `TST-UNIT-09`~`15`, `TST-SIM-29`, `TST-CNF-06` error values (`malformed`, `connection_closed_mid_message`, `timeout`, `limit_exceeded`; send uses `invalid_argument`) and connection close with decision; no new items | team-lead message |
| 2026-12-06 | API compatibility architecture rev 6 | `TST-INT-39` timeout error value to be verified | Finalized as common constant `timeout` (-4) | team-lead message |
| 2026-12-06 | API compatibility architecture rev 5 | Missing C-31~C-33; no tests for HTTP client public surface or TCP pool | Added §9.2 C-31~C-33; added `TST-SIM-37` (path 404), `TST-SIM-38` (HTTP client surface), `TST-INT-38` (TLS min version), `TST-INT-39` (TCP pool); updated `TST-SIM-36` for C-33 and expanded `TST-API-06`·`TST-API-14`; §10 `PV-51` | team-lead message |
| 2026-12-06 | Migration plan R-05, R-14 | B-20 lacked SIM-25; transition unit did not point to consumer procedure | Added `TST-SIM-25` to B-20 and merged C-25 into B-20. C-27~C-30 rows already present (C-29 has `TST-SIM-34`, `TST-SIM-25`). Linked §11.2 transition unit to `migration.md` §4.3 | team-lead message |
| 2026-12-06 | R-21~R-25 outcomes and adoption-group cap | R-21·22·24·25 unresolved; no concurrency test for adoption-group cap | Added `TST-INT-37` (group cap, per-remote-address, default group, separation from server counts, TSan). Updated `TST-IOP-02` TLS row (§19.9), `TST-CNF-07` (`PV-36`), `TST-FLT-13` (ADR-011 §1); §10 `PV-36`; §12 resolutions | team-lead message |
| 2026-12-06 | Security Plan rev 1 R-13, R-14, TH-53, TH-54 | Some §19.2 tests lacked Control column; partial SC-50·71·74 | Populated Control column for INT-35·BLD-16·INT-18·FLT-13; added `TST-INT-36` (K-21), BLD-13 demonstration, SC-74 counter checks on 9 items, expanded INT-34·LIFE-10; recounted §3.6 (Behavioral 61, Demonstration 8, Check-only 2, Deferred 13) and cross-checked §2.0a; §3.7 TH-53·54; resolved R-20·R-23 | team-lead message |
| 2026-12-06 | Final architecture revisions (core rev 4, TLS rev 3, API rev 1~3, requirements revisions) | 183 enabled, 7 deferred, 205 mandatory | 194 enabled (12 new: UNIT-24, FLT-13, SIM-34~36, INT-34·35, LIFE-11·12, CNF-07, BLD-16·17; UNIT-08 deferred), 8 deferred, 206 mandatory (`REQ-RT-27`), 38 N/A (`REQ-PRT-04`). Reflected collector mechanism, thread verdict rule, `abort()` error notification, deadline values, adoption, TLS-off build, shutdown outcome table, error value table, `PARSE_FAIL`, ticket clock, OS RNG source, C-27~C-30, and ADR-050 markers. Added `N` notation and K-20; §10 `PV-14`, `PV-15`, `PV-35`; updated §12 resolutions and added R-20~R-25 | team-lead message (final architecture revisions) |
| 2026-12-06 | team-lead request (traceability rules, feedback resolutions) | 4 untestable mandatory REQs and 37 N/A REQs lacked item IDs; control numbers inside Target REQ column; §12 lacked resolutions | Added audit items `TST-CHK-01`~`09` and deferred items `TST-HLD-01`~`07` (0 unmapped mandatory REQs). Added "Control" and "State" columns to item table and moved control IDs out of Target REQ. Rewrote §3.6 as 84-row control cross-check (Behavioral/Demonstration/Check-only/Deferred). Noted UT·AR are not test targets in §3.7. Converted `TST-SIM-05` to injected-clock test and added `REQ-API-24` to `TST-SIM-13`. Added Resolution column to §12 | team-lead message (R-1~R-19 verdicts) |
| 2026-12-06 | team-lead request (Security Plan R-12, SC tags, Threat Model §5) | Target column lacked control numbers; 178 items | Added SC numbers to security control items; created §3.6 (per-control mapping, 17 unmapped controls) and §3.7 (UT·AR judgment); added mutation demonstrations to SC-49·SC-73 pass criteria; added 5 items (INT-32·33, SEC-10, PERF-06·07), 183 total | team-lead message |
| 2026-12-06 | Integrated late-arriving documents | Compatibility tests covered only Appendix B; controls used REQ IDs only; 166 items | Added `api-compatibility.md` §11 C-01~C-26 to §9.2; received Security Plan R-12 in §3.5; reflected `REQ-API-37` and `REQ-OBS-09` (new mandatory); added 12 items (UNIT-22, FLT-11·12, SIM-32·33, INT-30·31, LIFE-10, FUZ-09, SEC-09, API-14, BLD-15), 178 total | Found both documents and requirement revisions during pre-finalization check |
