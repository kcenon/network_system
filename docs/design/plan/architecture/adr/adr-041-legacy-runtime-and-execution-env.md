---
doc_id: "NET-ADR-025"
doc_title: "ADR-041 Runtime, Execution Environment, and Runtime Injection for Legacy Creation Paths"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-041 Runtime, Execution Environment, and Runtime Injection for Legacy Creation Paths

- Status: Proposed (2026-12-06, Revision 4)
- Hard to reverse: Yes (public contract: thread count, destruction rules, process termination conditions, and public types for runtime injection). Pre-verification before finalization: `PV-41`
- Related: `../api-compatibility.md` Section 5; `runtime-architecture.md` Sections 3.1.1, 4.4, and 15.2 item 7; ADR-002; ADR-003 items 1, 2, and 5; ADR-009 items 1 and 3 (Revision 2); ADR-042; Requirements API Decision 4.12

## Context

- The legacy public API has no parameter slot for a runtime or execution environment. Facade functions `create_client(const client_config&)` and `create_server(const server_config&)` accept only a single config argument (`R2-C19`). The existing implementation gives each component its own `io_context`, whose `run()` task occupies one pool thread for a long duration (`R1-C91`, `R1-C92`; whether every component uses this pattern was determined from grep results of `run()` call sites rather than line-by-line inspection of each component's startup code). The pool is created with `max(32, hardware_concurrency()*4)` threads (`R1-C93`).
- Core design objects (`runtime-architecture.md` Section 3.1.1, ADR-009 item 3 Revision 2):
  - Execution environment: owns the loop thread provider and the resolution/offload pool. Owned by the user.
  - Runtime: holds N loops. Created either from an execution environment handle (shared reference to a link object) or without an execution environment for caller-driven mode (ADR-009 item 3-9).
  - A runtime does not own the execution environment object; it co-owns only the link object (item 3-7).
  - The execution environment may be destroyed from an external thread. Remaining attached runtimes are a normal path (items 3-1 to 3-3, `REQ-RT-24`).
  - Handles remaining after destruction return defined results (item 3-4, `REQ-RT-25`).
  - Destruction from an internal thread (loop thread, inside a user callback, or a pool worker of that execution environment) is F1: diagnostic output followed by `std::terminate` (item 3-6, `REQ-RT-23`). Core design Revision 4 broadened this scope to "everywhere other than a user thread" (ADR-003 item 1 Judgment (B)).
- Constraints imposed on this decision by the core design (`runtime-architecture.md` Section 15.2 item 7):
  - (a) An execution environment cannot be a static storage duration object or a lazily created singleton (`REQ-TST-07`).
  - (b) Destruction occurs only on an external thread. The compatibility layer defines how "execution environment shut down" is represented in legacy API results.
  - (c) Runtimes and components do not hold shared ownership of the execution environment. If a component is to "own its own execution environment", a mechanism is needed to hand off destruction to an external thread, and that mechanism must not leave any unjoined threads behind.
  - (d) Any default execution environment must have an explicit lifetime.
  - (e) Process termination on internal destruction must be documented under "unsupported usage".
- Requirements:
  - `REQ-API-34` (Mandatory): accept a user-created runtime so multiple components can share it. The mandatory basis is the test seam for caller-driven execution (`REQ-RT-17`) and clock injection (`REQ-RT-18`).
  - `REQ-TST-07` (Mandatory): no mutable global state, and all library-created threads are joined when their owning object ends. The existing implementation uses singletons and intentional leaks (`R1-C98`, `R2-C53`).
  - `REQ-RT-22` (Mandatory): no `detach`. Zero threads remaining after execution environment destruction.
  - `REQ-RT-20` (Recommended): thread count does not scale linearly with the number of components.
  - Source compatibility: `REQ-API-01`, `REQ-API-02`, D5.
- Whether consumers drop the last reference to a component inside a callback has not been investigated. What is known:
  - `pacs_system` maintains a dedicated closing thread to avoid closing sessions inside callbacks (`R4-C63`). Server stop occurs on the consumer's destruction path (`R4-C75`).
  - `database_server` and `file_trans_system` call `stop()` in their destructors (`R4-C77`).
  - `messaging_system` reconnects by calling `start` again on the same client (`R4-C66`).
  - Existing destructors call stop (`R1-C110`). Callbacks run on the `io_context::run()` thread (`R1-C105`). Stopping from inside its own callback therefore appears to wait on its own thread (`R1-C155`(b), suspected, not runtime-verified).

## Options

Comparison criteria: source compatibility (D5), remaining threads and global state (`REQ-TST-07`, `REQ-RT-22`), thread count (`REQ-RT-20`), consumer code changes required, and behavior when dropping the last reference inside a callback.

### Option A: Require an explicit runtime object
Remove legacy creation functions and provide only creation functions that take a runtime.
- Source compatibility: Broken. All four facade consumers (`pacs_system`, `messaging_system`, `database_server`, `common_game_server`, `R4-C32`, `R4-C39`) must be modified.
- `REQ-TST-07`: Satisfied. No globals. Destroying the execution environment externally joins all threads.
- Thread count: Execution environment's N loops + pool workers. Independent of component count.
- Code changes: One additional argument per creation call, plus architectural changes to decide where to place the execution environment and runtime (typically near `main`).
- Release inside callback: Dropping a component is safe (ADR-003 item 2, return after start). Only dropping the execution environment internally is F1.

### Option B: Explicit initialize/shutdown calls with a process-default execution environment
`network::initialize()` creates a default execution environment and runtime in a global pointer, and `network::shutdown()` destroys them.
- Source compatibility: Creation calls compile, but consumers that do not call `initialize()` fail at runtime. Two lines (initialize/shutdown) must still be added.
- `REQ-TST-07`: Violated. A global pointer is mutable global state. There is precedent where the existing `network_system::initialize` (`R1-C93`) global pool ended up intentionally leaked due to static destruction issues (`R1-C98`, `R2-C53`).
- Thread count: One per process.
- Release inside callback: Internal `shutdown()` is F1.

### Option C: Per-component dedicated execution environment and runtime
Legacy creation functions create a dedicated execution environment and runtime per component. The returned handle owns them.
- Source compatibility: Compiles as-is with no initialization call.
- `REQ-TST-07`: Satisfied when the last handle is released externally.
- Thread count: 1 loop + pool workers per component. Tension with `REQ-RT-20`. The existing implementation also occupied 1 pool thread per component (`R1-C92`, grep-based).
- Code changes: None.
- Release inside callback: Dropping the last handle on any internal thread triggers internal destruction of the execution environment. All such cases are F1 (ADR-009 item 3-6).

### Option D: Option C plus a destruction delegation mechanism
When the last handle is dropped on an internal thread, hand off the execution environment to another entity instead of destroying it immediately.
- Option D-1: Process-global reaper thread. This is global state with no owner to join the thread. Rejected for violating `REQ-TST-07`.
- Option D-2: Hand off to the other execution environment that owns the current thread. If component A (execution environment X) is dropped inside a callback of component B (execution environment Y), X is placed into Y's "reap list". A pool worker of Y destroys X. Y's pool worker is neither X's thread nor inside a callback, so it is an external thread with respect to X (per `REQ-RT-23`). Any items left in the list when Y is destroyed are processed on the external thread. (Revision 3: the core design accepted this with a modification — the processor is Y's dedicated reaper thread rather than Y's pool worker; see Decision Section 3.)
  - `REQ-TST-07`: Satisfied. No globals, no detach. X's threads are joined by Y's thread, and Y's thread is joined on Y's destruction.
  - Remaining case: Dropping X from X's own thread has nowhere to hand off to. Self-callback release and callback-captures-self cycles fall here. Only this case remains F1.
  - Cost: Adds a "reap list" to the execution environment (feedback to core design). Destroying X occupies a thread of Y for the duration of X's stop and join. If X's resolution worker is blocked in `getaddrinfo`, that duration extends accordingly (ADR-009 item 3-3 step 4).

### Option E: Option C plus detach
Violates `REQ-TST-07` and `REQ-RT-22`. Already rejected by ADR-003 item 5.

### Option G: Defer destruction or refuse release upon detecting self-thread release (Revision 4, 2nd Review V2-D-02)

An alternative to replacing process termination for the self-thread release F1 case remaining in Option F.
- Option G-1: Defer destruction until after the last loop iteration of that execution environment. The loop thread finishes stopping, joins its own pool and reaper thread, and exits. What remains is an owner to join that loop thread itself. Evaluating candidates in order:
  - Process-global reaper thread: this is Option D-1. Violates `REQ-TST-07`.
  - Another execution environment: this branch is specifically Section 3's "no Y to hand off to" case, so none exists (otherwise it would already take Option D-2's reap path).
  - Next user-thread call: the last handle was dropped, so no further user calls will ever reach that execution environment.
  - Nobody joins it: equivalent to Option E's detach. Violates `REQ-RT-22` and `REQ-TST-07` (rejected by ADR-003 item 5).
  - Therefore, no viable form for a join owner was found in this design or the core design (ADR-009 items 3-6, 3-10). This is the mechanism that Section 4 item (2) previously noted as something to request from the core design.
- Option G-2: Refuse release. A `shared_ptr` deleter cannot return a failure, so refusal means "leave it undestroyed". The execution environment and its threads persist until process exit, violating `REQ-RT-14` (no leaks) and `REQ-TST-07` (thread join). This mirrors the existing implementation's intentional leak (`R1-C98`, `R2-C53`).
- Security comparison (`TH-53`): If a remote peer can steer a consumer down that code path, Option F results in process termination (loss of availability). Unjoined Option G-1 and Option G-2 leak one execution environment and its threads on every trigger. Judgment: leaked resources accumulate without bound and silently without diagnostics, whereas termination surfaces with a named diagnostic. Neither eliminates the availability threat; eliminating the threat requires consumers not to drop the last handle inside their own callback (migrating to the runtime form, Section 4 item (1)).
- No precedent or measurements for such a mechanism exist in the investigation. The comparison above is derived from the requirements and core design rules.
- Rejected: no form avoids violating mandatory requirements (`REQ-TST-07`, `REQ-RT-22`, `REQ-RT-14`).

### Option F: Optional runtime parameter; default to Option C + Option D-2
Add new overloads accepting a runtime and new API creation functions where a runtime is mandatory. Legacy calls without a runtime use Option C + Option D-2.
- Source compatibility: Legacy calls compile and operate as-is. Adding overloads is a non-breaking change per Requirements API Section 2.0.
- `REQ-TST-07`: Satisfied.
- Thread count: Legacy form scales with component count (tension). Passing a runtime eliminates linear scaling.
- Code changes: None. Consumers wanting fewer threads or no F1 add one argument to their creation call.
- Release inside callback: In the legacy form, only self-thread release is F1. In the runtime form, only internal destruction of the execution environment itself is F1.

### Summary

| Option | Legacy Calls | Code Changes | `REQ-TST-07` | Thread Count | Releases Becoming F1 |
|--------|--------------|--------------|--------------|--------------|----------------------|
| Option A | Broken (compile error) | Every creation call | Satisfied | Does not scale | Internal release of execution environment |
| Option B | Compiles; runtime failure without init | Two lines | Violated | Does not scale | Internal `shutdown()` |
| Option C | Unchanged | None | Satisfied | Scales linearly | All internal releases |
| Option C + D-2 | Unchanged | None | Satisfied | Scales linearly | Self-thread release |
| Option E | Unchanged | None | Violated | Scales linearly | None |
| Option G | Unchanged | None | Violated (deferred has no join owner; refusal leaks) | Scales linearly | None (instead threads and execution environments remain leaked) |
| Option F | Unchanged | None (optionally one argument) | Satisfied | Scales only in legacy form | Legacy form: self-thread. Runtime form: internal release of execution environment |

## Decision

Adopt Option F.

### 1. Runtime Injection (New API, `REQ-API-34`)

- Expose both core design types directly in the public API:
  - `execution_environment`: created and owned by the user; non-copyable and non-movable. Options include loop thread count limit, pool worker count (default 2, provisional value from `runtime-architecture.md` Section 4.1), logger, and offload executor (ADR-047). Destruction rules follow ADR-009 item 3 verbatim.
  - `runtime`: created from an execution environment handle and runtime options (loop count N, default 1, ADR-002 item 1; clock and resolver injection; callback exception handler). Created without an execution environment, it is caller-driven only (ADR-009 item 3-9). Users hold it via `shared_ptr` and pass it to multiple components.
- Component creation functions accept a `runtime`:
  - Facades: add `create_client(const client_config&, runtime&)` and `create_server(const server_config&, runtime&)` overloads (ADR-042).
  - New API creation functions (with mandatory `transport_security` parameter from the TLS design, ADR-022 item 8) require `runtime&`.
- Components hold shared ownership of the runtime's internal state, not the execution environment (ADR-009 item 3-7). Thus, if the user destroys the execution environment first, remaining components return defined results (item 3-4, `REQ-RT-25`). Legacy API results are mapped in ADR-048 Section 3.
- Judgment: Do not bundle both into a single monolithic "context" object. A caller-driven runtime must have no execution environment (the second verification test of `REQ-API-34`), and the core design permits attaching multiple runtimes to one execution environment. Bundling the two would prevent expressing either configuration.

Example (shape only; names and signatures are not final):

```cpp
namespace kcenon::network {
struct execution_environment_options {
  std::size_t pool_workers = 2;   // runtime-architecture.md Section 4.1, provisional
  std::shared_ptr<common::interfaces::ILogger> logger;     // no logging if null
  std::shared_ptr<common::interfaces::IExecutor> offload;  // ADR-047
};
class execution_environment {
 public:
  static Result<std::unique_ptr<execution_environment>> create(execution_environment_options);
  ~execution_environment();        // external thread only (ADR-009 item 3)
  environment_handle handle() const;
};
struct runtime_options {
  std::size_t loops = 1;           // ADR-002 item 1, provisional
  callback_exception_handler on_callback_exception;  // ADR-043 Section 4
  // Clock and resolver injection slots: ADR-046 Section 2
};
Result<std::shared_ptr<runtime>> make_runtime(environment_handle, runtime_options);
Result<std::shared_ptr<runtime>> make_caller_driven_runtime(runtime_options);
}
```

### 2. Legacy Form: Per-Component Dedicated Execution Environment and Runtime

- Legacy calls `create_client(cfg)` and `create_server(cfg)` without a runtime create a dedicated execution environment and runtime (1 loop) for that component. The deleter of the returned `shared_ptr` owns that execution environment. Neither the runtime nor component internals own the execution environment; the sole owner is the public handle's deleter. This upholds constraint (c) ("internals do not retain it"). The destruction handoff mechanism is specified in Section 3.
- Pool workers: 1 (provisional value, no empirical basis yet; finalized in `PV-41` by measuring thread counts and resolution latency across component counts). The pool is created lazily on the first name resolution or offload request (ADR-009 item 3-11). The reaper thread is also created lazily on the first cross-component reap (item 3-10). Thus a legacy-form component uses 1–3 threads (loop, pool, reaper). A server that neither resolves names nor reaps other components uses only 1 thread. If the lazy-creation assumption (`ASM-101`) fails, all three are created upfront for a constant 3 threads.
- Judgment: Giving each legacy component its own loop thread preserves the existing concurrency shape where callbacks of different components run on different threads (`R1-C92`). Migrating to a shared runtime with N=1 serializes callbacks across those components; this is a behavioral change upon migration to the runtime form (`api-compatibility.md` Section 11 C-10).

### 3. Dropping the Last Handle of a Component with a Dedicated Execution Environment

The deleter branches based on the calling thread's context (the thread-local marker from ADR-003 item 1).

![ADR-041 Legacy Dedicated Execution Environment Last-Handle Release Branching](../../assets/diagrams/adr-041-legacy-handle-drop.svg)

- Diagnostic alternatives: "release outside callbacks (on an external thread)" or "create a runtime and pass it to the creation function".
- "No Y to hand off to": occurs when the internal thread is the driving thread of a caller-driven runtime without an execution environment. Judgment: caller-driven mode is for testing and advanced users (ADR-011 item 2), and the investigation shows no basis for mixing it with legacy-form components.
- The reap list is owned by Y. Any entries not finished by the reaper thread are drained during Y's destruction. No X silently disappears (ADR-009 item 3-10 I4).
- Reason the processor is a reaper thread rather than a pool worker (Core design Revision 4, accepted with modification to K-01): with 1 pool worker (Section 2), destroying X would stall Y's name resolution for an unbounded time.
- F3 (Revision 3): If two legacy-form components hold each other's handles in callbacks (a callback-capture cycle) and break that cycle inside their respective callbacks, the two reaper threads wait on each other while destroying each other's execution environments. Because the library cannot prevent this, it detects the cycle, emits a diagnostic, and calls `std::terminate` (ADR-003 item 1 Judgment (D), ADR-009 item 3-10). Diagnostic alternatives: "break callback-capture cycles from a user thread" or "migrate to the runtime form".

### 4. Judgment on Treating Self-Thread Release (F1) as Process Termination

- Judged acceptable, for the following reasons:
  - Every other path violates mandatory requirements. Detach and leaks violate `REQ-TST-07`, `REQ-RT-22`, and `REQ-RT-14`. A global reaper thread violates `REQ-TST-07`. Deferring destruction and refusing release fail for the same reasons (Option G, Revision 4).
  - The same usage pattern likely failed in the existing implementation as well: existing destructors call stop, and stop waits for its own `run()` thread to exit (`R1-C110`, `R1-C155`(b), suspected).
  - It surfaces with a named diagnostic rather than silent misbehavior, matching the precedent of `std::thread::~thread()` (ADR-009 item 3-6).
  - Option D-2 narrows F1 down to the single "self-thread" case.
- This is a design judgment (Revision 4, 2nd Review Judgment J1). Accepting the risk of process termination belongs to user decision D11, which is currently a recommendation awaiting user confirmation; acceptance takes effect only upon user confirmation. The accepted-risk ID for the residual risk (`TH-53`) is assigned by the security plan. Handed off to the main session to include in D11's decision question that "a remote peer steering a consumer into that code path can terminate the process".
- Condition: consumer code must not release its own handle inside its own callback or form a self-cycle. This assumption is not yet in the requirements assumption list; fed back to `api-compatibility.md` Section 12 for registration and verified by `PV-41`.
- If the assumption is falsified, two paths remain: (1) document in the migration guide that the affected consumer should move to the runtime form, where dropping a component anywhere is never F1; (2) request an additional mechanism from the core design (e.g., deferring destruction of a self-released execution environment past its last loop iteration with a separate join owner). Revision 4: this mechanism was evaluated as Option G-1, and no join owner satisfying `REQ-TST-07` was found; revisit if the core design identifies one.

### 5. Public Documentation

- Document the legacy form as "compatibility mode" and the runtime form as the default. Document the legacy form's thread count (1–3 per component: loop, pool, reaper), F1/F3 conditions, and diagnostic messages (Section 15.2 item 7, `REQ-API-36`). Diagnostic list: F1 (destroying an execution environment from a non-user thread, releasing a legacy-form component from its own execution environment's thread, or releasing from a caller-driven driving thread), F3 (reap cycle between legacy-form components).
- Do not mark legacy creation functions themselves as deprecated yet. Judgment: they are members of the D5 set (ADR-040 Section 1) and this path works. Re-evaluate deprecation tagging after `PV-41` results and consumer migration.

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-API-01`, `REQ-API-02` | Satisfied. Legacy calls compile as-is and operate without an initialization call |
| `REQ-API-34` | Satisfied. Overload accepting a runtime; also accepts a caller-driven runtime |
| `REQ-TST-07`, `REQ-RT-22` | Satisfied. No global state. All threads are joined on external release and under Option D-2. Self-thread release is detected and terminated |
| `REQ-RT-14` | Satisfied. No leaks |
| `REQ-RT-20` | Tension: runtime form is satisfied, but legacy form uses 1–3 threads per component. Documented in public documentation |
| `REQ-RT-23`, `REQ-API-36` | Satisfied (Section 3 F1 path and public documentation) |
| `REQ-RT-24`, `REQ-RT-25` | Satisfied (Section 1, ADR-048 Section 3) |
| `REQ-API-27` | Satisfied. `stop()` inside callbacks does not block. Dropping a component returns without blocking unless on its own thread |
| Section 15.2 item 7 (a)–(e) | Satisfied. (a) No static execution environment. (b) Legacy deleter destroys only on external threads; results follow ADR-048 Section 3. (c) Internals do not own the execution environment; delegation leaves no threads behind. (d) Lifetime is user-owned or handle-owned. (e) ADR-049 |

## Consequences (Obligations and Constraints)

1. The integration layer provides both runtime injection and dedicated execution environments, backed by the same execution environment implementation.
2. Requests to the core design (`api-compatibility.md` Section 13):
   - (1) Execution environment "reap list", its processor, and draining remaining entries on destruction. Core design Revision 4 accepted this with modification: the processor is Y's reaper thread rather than Y's pool worker, and remaining entries are processed after joining the reaper thread during Y's destruction (ADR-009 item 3-10).
   - (2) A way to query which execution environment owns the current thread, extending the thread-local marker of ADR-003 item 1.
   - (3) Lazy creation of the pool. Accepted (ADR-009 item 3-11).
   - (4) Scope of "internal thread" in ADR-009 item 3-6. Clarified in Core design Revision 4: only user threads may destroy an execution environment (ADR-003 item 1 Judgment (B)). Destruction from another execution environment's pool worker or offload task is also F1. This ADR's initial reading ("destruction from another execution environment's pool worker is allowed") does not hold. Legacy-form component release follows Judgment (C), where release from another execution environment's thread is handled via that environment's reaper-thread path.
   - (5) (Revision 4, `api-compatibility.md` Section 13 K-12) An instrumentation counter recording the number of legacy-form releases routed through the reap path. Judgment: because F1 terminates after emitting a diagnostic, it cannot be observed proactively in production. Release from another execution environment's thread (reap path) is the permitted form of the same ownership pattern (release inside a callback). A non-zero count signals code close to self-thread release (F1) (2nd Review V2-D-02 recommendation).
3. Document in public docs the legacy form's thread count, F1 conditions and diagnostic messages, and how to migrate to the runtime form.
4. Tests:
   - (1) Verify thread count returns to baseline after external release (apply the `REQ-TST-07` test to the legacy form as well).
   - (2) Verify thread count returns to baseline after releasing inside another component's callback and destroying that component's execution environment, with zero LSan/TSan reports (`TST-LIFE-11`).
   - (3) Death test for self-callback release (`TST-LIFE-10`).
   - (4) Calling remaining component handles after destroying the execution environment first (ASan, `REQ-RT-25` table).
   - (5) Death test for two legacy-form components breaking a mutual callback-capture cycle inside their respective callbacks (F3, core design `PV-14` item (3), `TST-LIFE-12`).

## Cost of Reversal

High. The legacy form's threading model and F1 conditions are published in public documentation, and consumers design their ownership structures around them. The shapes of `execution_environment` and `runtime` form the foundation of the new API. The pool worker count for dedicated execution environments has low reversal cost.

## Pre-Verification

- `PV-41` Release inside callbacks and legacy-form thread count.
  - What to search: In the pinned commits of all 7 consumers, inspect whether component (server, client) handles are released or reassigned inside callback bodies or functions called by callbacks. Targets include `reset()`, `= nullptr`, assignment of another `create_*` result, and destruction of owning objects. Also check whether callbacks registered on a component capture that component's `shared_ptr` by value (self-cycle), and whether two legacy-form components capture each other's handles in callbacks (reaching F3, Revision 3).
  - What to prototype: Dedicated execution environment and Option D-2 delegation. Measure thread count, creation latency, and name resolution latency at 1, 8, and 64 components, and compare against the existing implementation under the same conditions.
  - What to run: The four tests in Consequences item 4.
  - Results that would change the decision:
    - If any consumer releases its own handle inside its own callback or forms a self-cycle, revisit Section 4 and determine the migration path for that consumer.
    - If any consumer forms a mutual callback-capture cycle between two legacy-form components, it can hit F3; escalate that finding to user decision D11 (recommendation, awaiting user confirmation) as it affects D11's judgment.
    - If at 64 components the thread count exceeds the existing implementation under the same conditions, revisit with the core design whether to set legacy pool workers to 0 and route name resolution elsewhere.

## Revisit Conditions

- When `PV-41` produces any of the "results that would change the decision" above.
- When core design `PV-14` fails and the reap mechanism (ADR-009 item 3-10) is withdrawn. In that case, legacy-form release from another execution environment's thread also becomes a forbidden path (F1); update public documentation, the behavioral change list, and `api-compatibility.md` Section 17 together.
- When the core design rejects the Option D-2 mechanism. Fall back to Option C, broadening F1 to "all internal releases", and update public documentation and the behavioral change list accordingly.
- When `thread_system` defines self-thread destruction (ADR-009 U2).
- When the user selects alternative (c) (core directly owns threads) in D9 (recommendation, awaiting user confirmation). Implementation changes, but this ADR's rules remain unchanged.

## Revision History
- Revision 3 (2026-12-06): Aligned with Core design Revision 4. Updated the processor in Section 3 and Consequences item 2 from "Y's pool worker" to "Y's reaper thread", and "after pool join" to "after reaper thread join". Updated Consequences item 2(4) to ADR-003 item 1 Judgments (B) and (C) (initial reading did not hold). Added F3 (reap cycle) and thread count 1–3. Added search items to `PV-41` and `PV-14` failure to "Revisit Conditions".
- Revision 4 (2026-12-06): Incorporated 2nd Review Judgment J1, V2-D-02, and V2-A-12. Evaluated and rejected Option G (deferring destruction or refusing release on self-thread release): deferral has no join owner for the loop thread, and refusal leaks. Documented the security comparison (termination vs. silent resource accumulation). Clarified in Section 4 that this is a design judgment whose acceptance requires user confirmation of D11, and linked Section 4 item (2) to Option G-1's evaluation. Added Consequences item 2(5) for the reap-path release counter (`api-compatibility.md` K-12). Marked D9 and D11 as recommendations. Qualified the `R1-C92` citation as grep-based. Added test IDs (`TST-LIFE-10`–`12`) to Consequences item 4 (V2-B-16).
