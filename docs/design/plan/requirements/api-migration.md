---
doc_id: "NET-API-005"
doc_title: "Public API Compatibility and Migration Requirements (`API`, `MIG`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "API"
---

# Public API Compatibility and Migration Requirements (`API`, `MIG`)

> Status: Draft (2026-12-06). Conventions follow `meta/plan-conventions.md`. The assumption ID range is `ASM-20`–`ASM-39`.
> This document states only "what is needed." "How" is handed off to the design phase in Section 4.

## 0. Scope and Basis

### 0.1 Scope

- Area `API`: The contract of the public interface exposed by the new module to downstream consumers. Signatures, meanings of return values and errors, send and receive contracts, callback and shutdown contracts, and public header boundaries.
- Area `MIG`: Migrating from the legacy `network_system` to the new module. Parallel operation, version identification, changelogs and known-defect lists, deprecation procedures, and impact-analysis methods.
- The baseline for compatibility is not the behavior of the existing implementation, but the contract documented in the public interface headers and actual consumer usage (`meta/plan-conventions.md` Section 3, `scope.md` Section 5.3).
- The mechanisms that realize the threading model and shutdown semantics (executors, queues, shutdown procedures) are owned by `runtime.md`. This document specifies only the contract observable by consumers and hands off mechanism requirements in Section 5.
- Actually modifying consumer repositories is out of scope (`scope.md` Section 7). This document specifies what the new module must provide so consumers can migrate.
- Written assuming the recommendations in `scope.md` Section 6: D1 (a new repository, keeping the legacy repository intact until migration finishes), D5 (source compatibility at the public `i_*` interface level, handling consumers that depend on concrete classes and asio types via migration guides and adapters), and D6 (supporting the SOUP change procedure of `pacs_system`).

### 0.2 Documents Read

| Document | Scope Used |
|----------|------------|
| `meta/plan-conventions.md`, `plan/charter/scope.md` | Full |
| `research/r04-downstream-consumers.md` | Full Section 2 (facts). Section 3 synthesis table and Section 4 implications were read only as guidance |
| `research/r02-existing-api-tests-security.md` | Sections 2.1–2.3, 2.6–2.9; Section 4 (unverified items and static-inference list) |
| `research/r01-existing-asio-coupling.md` | Sections 2.2, 2.3, 2.4, 2.5, 2.11, 2.12 |
| `reviews/v1-research/v1-r03-r04.md` | R4 verdict, Section 7 narrow re-verification |
| `reviews/v1-research/v1-r02.md` | Verdict table, Section 3, Section 6 (including Section 6.3 notation issue) |
| `reviews/v1-research/v1-r01.md` | Verdict table, Section 6 narrow re-verification |
| `reviews/v1-research/corrections/r04-corrections.md`, `r02-corrections.md`, `r01-corrections.md` | Full |

### 0.3 Claims Excluded and Claims Used with Caution

Excluded:

| Claim | Reason |
|-------|--------|
| `[Unverified]` items in R4 Section 5 (retry policy of `pacs_system`, TCP-side TLS settings and retry loop of `file_trans_system`) | Convention Section 1.2: `[Unverified]` items are not used as evidence |
| `[R4-C81]` | The verifier did not open it, and the author also noted it as a "structural reading observation." It was also dropped from implication evidence (`r04-corrections.md` Section 9) |
| `[R4-C34]` (legacy includes appearing only in documentation) | The verifier did not open it. Not built code, so not needed for requirements |
| The sentence "47 lines calling `remote_endpoint(` / `local_endpoint(`" in `[R1-C156]` | Unresolved in re-verification (minor). The rest of the same claim (0 IPv6 literals, bind is IPv4) is used |
| The old sentence "in-house gRPC server is plaintext" in `[R2-C40]` | Judged incorrect in re-verification and corrected. This document does not cover gRPC |
| "Design implications" sections of R1, R2, and R4 | Convention Section 1.2: read only as guidance |
| Verdict sentences in `v1-*.md` | Verification records, not research claims. Used only via the research claim ID when the same content has been reflected into a research claim |

Used with caution:

| Claim | Handling |
|-------|----------|
| Static-inference claims in R2 (`R2-C73`, TLS version incompatibility in `C75`, `C83`, overlapping writes in `C88`, `C92`, `C111`–`C114`, `C116`, `C117`) | Recorded as "suspected defects." Not stated as runtime-confirmed |
| `[R1-C155]` (conflicting send serialization, self-wait on `stop` inside a callback) | Code-reading judgment. Recorded as "suspected" |
| `[R4-C107]` (11 consumer sites do not use the provider's backpressure API) | Added by the main session without primary verification or re-verification. Not used as sole evidence; marked "needs verification" |
| Parenthetical addition in `[R4-C103]` (built `libs/network-tcp` copy) | The added sentence was not verified. The same fact is cited via verified `[R2-C88]` and `[R1-C161]` |
| Pinning basis of `pacs_system` in `[R4-C104]` (SOUP version registry) | Corrected by the main session after a minor unresolved re-verification item. The corrected content matches the lines directly inspected by the verifier during re-verification (`v1-r03-r04.md` 7.2). Cited as such, reading write overlap as the patch reason rather than the pinning reason |
| `[R2-C115]` | The inline citation `:171-185` does not cover "serialized internally" (`i_protocol_client.h:188-189`) (`v1-r02.md` 6.3). The serialization wording is cited via item 2 of `[R1-C104]` |
| Basis for send serialization | For `i_protocol_client`, the basis is the header wording ("Send operations are serialized internally"). Because the `i_session` header states only "Multiple sends may be queued", the basis for server-session serialization is consumer need (`[R4-C78]`, `[R4-C05]`), not the header. "In call order" does not appear in any header, so this document marks it as a "judgment" (`v1-r02.md` 6.3) |
| `[R2-C24]`, `C96`, `C98`, `C101`, `C102`, `C106` | The verifier opened only part of the cited lines (`v1-r02.md` Section 1). Not used as the sole basis for any mandatory requirement |

## 1. Gaps

### 1.1 `API`

| ID | Gap | Existing State | Basis |
|----|-----|----------------|-------|
| GAP-API-01 | The implementation does not honor the send contract documented in the public headers | `i_protocol_client` promises internal serialization and "returns error if send buffer is full", but the built TCP send path starts an `async_write` on every call without a queue or limit check and returns `ok()` (suspected defect, static inference) | `[R1-C104]` item 2, `[R2-C115]`, `[R2-C88]`, `[R1-C155]`(a), `[R1-C161]` |
| GAP-API-02 | Callback execution rules have gaps | Headers state only "may be invoked on an I/O thread" and "callbacks for different sessions may execute concurrently." There is no wording for serial execution within the same session, ordering between callbacks, `send` inside a callback, or reentrancy rules. Consumers fill these gaps themselves with locks and dedicated threads | `[R1-C104]` items 4 and 6, `[R4-C61]`–`[R4-C64]` |
| GAP-API-03 | Shutdown and lifetime contracts are missing or contradict the implementation | Server `stop` is documented as "blocks until shutdown is complete" and "safe from callbacks." The implementation reads as waiting for its own `run()` to exit from the callback thread (suspected). Consumers observe use-after-free when using session pointers after `stop()`, enforce shutdown ordering manually, and wait an extra 50ms after `stop()` | `[R1-C104]` item 3, `[R1-C155]`(b), `[R4-C75]`, `[R4-C76]`, `[R4-C106]` |
| GAP-API-04 | Public headers and installed internal headers expose asio types | Three session headers place asio types in signatures (`messaging_session(asio::ip::tcp::socket, …)`, `secure_session(…, asio::ssl::context&, …)`, `quic_session::remote_endpoint() -> asio::ip::udp::endpoint`). The umbrella header includes these three plus four internal headers. 25 `src/internal/` headers (42 including transitive includes) are installed into `include/kcenon/network/internal/` with asio types intact. Consequently, consumer builds explicitly configure asio include paths and macros | `[R1-C82]`, `[R1-C83]`, `[R1-C86]`, `[R1-C158]`, `[R2-C03]`, `[R2-C04]`, `[R4-C49]` |
| GAP-API-05 | The boundary of the public surface is undefined | There is no v1.0 tag, and public surface freeze is only a documented candidate. Documentation describes a single consumer with no `detail/` dependency, yet 7 consumers include headers and `pacs_bridge` uses `detail/` directly. Many concrete class headers were moved to `src/internal/` but remain installed and used | `[R2-C02]`, `[R2-C32]`, `[R2-C33]`, `[R4-C36]`, `[R4-C37]`, `[R4-C95]` |
| GAP-API-06 | Facade return types and start behavior diverge from consumer assumptions | All 5 facades return `Result<shared_ptr<…>>`, whereas 3 consumers use the result directly as `shared_ptr` (inferred not to compile against 784f226). Only the TCP client and UDP client/server start inside `create_*`. Consumers assume different auto-start behavior per facade | `[R2-C19]`, `[R2-C21]`, `[R4-C38]`–`[R4-C40]`, `[R4-C65]`, `[R4-C102]` |
| GAP-API-07 | Per-session callbacks cannot be attached through the public interface | The only pure virtual methods on `i_session` are `id`, `is_connected`, `send`, and `close`. `pacs_system` downcasts via `dynamic_pointer_cast<messaging_session>` to swap callbacks, and if the cast fails the replacement silently does not happen | `[R2-C08]`, `[R4-C80]`, `[R4-C96]` |
| GAP-API-08 | The contract for consumer-implemented interfaces is undefined | `tls_server`/`tls_session` in `pacs_system` inherit from `i_protocol_server`, `i_network_component`, and `i_session` and implement them with their own asio. Adding even one pure virtual method breaks compilation of those implementations | `[R4-C51]` |
| GAP-API-09 | The only entry point for adopting an externally accepted connection uses an asio type | `pacs_bridge` passes an `asio::ip::tcp::socket` obtained from its own acceptor into the `messaging_session` constructor. Removing asio breaks this path | `[R4-C48]`, `[R4-C60]` |
| GAP-API-10 | The error model shifts with build macros and integer literals | `Result<T>` aliases `common::Result<T>` when `KCENON_WITH_COMMON_SYSTEM` is enabled and becomes a different type when disabled. Two consumers define the macro explicitly to align ABI. Facades use raw literals (`-6`, which means `not_initialized` in the common table) for unrelated meanings. Private implementations retain exception-throwing paths. Send completion errors are silently discarded | `[R2-C13]`, `[R2-C14]`, `[R2-C16]`, `[R2-C18]`, `[R4-C16]`, `[R4-C24]` |
| GAP-API-11 | Configuration fields are accepted with no effect | TCP facade `timeout` is validated only and never applied. Unified `connection_options`, WebSocket `auto_reconnect` and `ping_interval`, several fields of `tls_config`, and QUIC `verify_server` are never read. TCP facade `use_ssl=true` is rejected with an error | `[R2-C21]`, `[R2-C46]`, `[R2-C47]`, `[R2-C77]`, `[R2-C80]`, `[R4-C72]` |
| GAP-API-12 | Documentation of receive framing contradicts itself | Comments in `messaging_session.h` describe "length-prefixed message framing", but the implementation passes read chunks as-is. `i_protocol_server.h` states "TCP: May deliver partial messages." Consumers treat it as a byte stream and implement their own framing | `[R4-C70]`, `[R4-C101]`, `[R2-C48]`, `[R4-C68]`, `[R4-C69]` |
| GAP-API-13 | There is no migration path for consumers depending on concrete classes | `file_trans_system` and `pacs_bridge` directly construct and call `messaging_server`, `messaging_client`, `secure_messaging_client`, `messaging_session`, `http_client`, and QUIC classes. `monitoring_system` references a legacy namespace that no longer exists (OFF by default) | `[R4-C97]`, `[R4-C98]`, `[R4-C41]`, `[R4-C37]` |

### 1.2 `MIG`

| ID | Gap | Existing State | Basis |
|----|-----|----------------|-------|
| GAP-MIG-01 | Version numbers cannot identify the actual contents | Package version is 0.1.1 and there is no v1.0 tag. On the v0.1.1 tag, the CMake version and vcpkg manifest version disagreed. The contents of the tag referenced by the registry port (0.1.1, port-version 10) are unverified. Consumers identify versions by SHA, and copies fetched from the registry port lack consumer patches and verification evidence | `[R2-C96]`, `[R4-C83]`, `[R4-C85]`, `[R4-C88]`, `[R4-C90]`, `[R4-C04]` |
| GAP-MIG-02 | Package and target names vary across consumers | The provider exports `network_system::network_system`, but consumers use `NetworkSystem::NetworkSystem`, `NetworkSystem::network`, `NetworkSystem::network-all`, and library filenames `NetworkSystem`, `network_system`, etc. `pacs_system` tries four different methods in sequence | `[R4-C42]`, `[R4-C88]`, `[R4-C03]`, `[R4-C09]` |
| GAP-MIG-03 | Consumer builds rely on the provider's build directory and asio propagation | `pacs_system` adds the build directory's `internal_include` and `messaging_system` adds the provider's `src/` to include paths. `file_trans_system` searches sibling directories and library files directly, and `database_server` links `build/libs/*`. Three consumers search for asio directly because of provider headers. Crow in `pacs_system` reuses the provider's fetched copy of asio. The vcpkg port manually copies headers missed by install rules | `[R4-C06]`, `[R4-C11]`, `[R4-C13]`, `[R4-C15]`, `[R4-C21]`, `[R4-C23]`, `[R4-C56]`, `[R4-C87]` |
| GAP-MIG-04 | Changelogs and known-defect lists cannot be trusted | Change history must be maintained in two files, and some changelog entries describe behavior absent from the code (`no_tls` warning, send backpressure, `[[deprecated]]` annotations). `SECURITY.md` supports only "Latest" and has no known-defect list. `pacs_system` tracks defects separately under its own SOUP ID (`SOUP-006`) | `[R2-C103]`, `[R2-C82]`, `[R2-C88]`, `[R2-C98]`, `[R2-C95]`, `[R4-C05]`, `[R4-C104]` |
| GAP-MIG-05 | Breaking changes were introduced without a deprecation procedure | The `Result<T>` return change and internal header moves broke the `pacs_system` build, causing `dicom_viewer` to pin an older SHA. APIs documented as slated for deprecation lack `[[deprecated]]` annotations | `[R4-C31]`, `[R2-C98]` |
| GAP-MIG-06 | Unpinned consumers immediately receive changes on the provider's default branch | `common_game_server` uses `GIT_TAG main`, and `pacs_bridge` CI pulls default-branch HEAD. `messaging_system`'s fallback also defaults to `main`. `common_game_server`'s code is already inferred not to match 784f226 | `[R4-C25]`, `[R4-C28]`, `[R4-C105]`, `[R4-C39]` |
| GAP-MIG-07 | There is no mechanism to use the legacy module and the new module together | Consumers split into pinned and unpinned camps. `pacs_system` links `network_system` as `PUBLIC` and propagates it to its downstream consumer (`dicom_viewer`), while `pacs_bridge` pulls in both `pacs_system` and `messaging_system` in non-standalone builds. Thus two editions can end up in the same executable during migration (judgment: combining these paths into one build is inferred from the facts above) | `[R4-C06]`, `[R4-C27]`, `[R4-C30]`, `[R4-C104]`, `[R4-C105]` |
| GAP-MIG-08 | Impact analysis stops at string search | `pacs_system` captures `i_protocol_client` with `auto`, so name search misses it. The research report's "does not compile" determinations are inferences without builds. Registry e2e verification checks only `find_package` and linking without including headers | `[R4-C45]`, `[R4-C39]`, `[R4-C89]` |
| GAP-MIG-09 | There is no catalog of places where fixing defects changes behavior | Suspected defects and non-functioning controls are scattered (Appendix B). Consumers work around some of them in their own code | Each row of Appendix B |
| GAP-MIG-10 | There is no verification evidence to supply to consumers managing the module as SOUP | Windows builds only without running tests. Sanitizer jobs allow failure. `file_trans_system` notes "dependency leak qualification remains open", and `pacs_system` notes that the registry edition lacks verification evidence | `[R2-C67]`, `[R2-C68]`, `[R4-C50]`, `[R4-C90]` |

## 2. Requirements

### 2.0 Compatibility Judgment Criteria

This judgment table underpins the requirements. A "breaking change" is any change that can break consumer source code or runtime behavior. `REQ-MIG-10` uses this table for versioning rules.

| Change | Judgment | Basis |
|--------|----------|-------|
| Changing the meaning of `send` returning `ok` from "accepted" to something else (e.g. "transmission complete") | Breaking | Judgment. Consumers assume `send` returns before write completion and add a separate close delay (`[R4-C63]`). Acceptance semantics are in `[R2-C18]` |
| Allowing a public function to throw an exception out of the function | Breaking | CI has enforced no `throw` in public headers (`[R2-C15]`) |
| Removing the send serialization guarantee | Breaking | `[R1-C104]` item 2 (`i_protocol_client.h:188-189`), consumer need `[R4-C78]`, `[R4-C05]` |
| Returning an error from `send` when the send queue is full (backpressure rejection) | Non-breaking (within contract) | Header contract already permits "May block if send queue is full" and "Returns error if send buffer is full" (`[R2-C115]`). However, because the legacy implementation always returned `ok()`, it is announced as a behavioral change (Appendix B-1) |
| Adding send-completion notification under a new name (new callback or new function) | Non-breaking | Judgment. An addition that does not alter existing signatures (`[R2-C06]`, `[R2-C08]`) |
| Changing an existing public function signature or adding a pure virtual function to an interface | Breaking | Consumers both call (`[R4-C44]`, `[R4-C45]`, `[R4-C79]`) and implement (`[R4-C51]`) these interfaces |
| Moving a public header path | Breaking | `[R4-C31]` |
| Removing a public name (type, function, alias, macro, CMake target) of the new module after the initial release | Breaking | Judgment. Consumer source using that name fails to compile—no less breaking than a signature change. Moving internal headers without notice broke consumer builds in the legacy provider (`[R4-C31]`). The procedure before removal is `REQ-MIG-11`. Not defining legacy module names in the initial release is announced in the behavioral-change list (Appendix C-09, etc.), not under this row |
| Changing callback thread-invocation rules (e.g. invoking synchronously on the caller's thread) | Breaking | Consumers designed their locking assuming callbacks arrive on a network thread (`[R4-C61]`, `[R4-C64]`) |
| Fixing existing suspected defects and non-functioning controls | Out of compatibility scope; announce as behavioral change | `scope.md` Section 5.1, 5.4. Listed in Appendix B |
| Changing public layers unused by consumers (`i_client`, `i_server`, `unified::*`, `protocol::*` factories, unified template aliases) | Out of compatibility scope | Absent from the include lists of all surveyed consumers (`[R4-C32]`). Unsurveyed consumers are covered by `ASM-20` |

### 2.1 Public API Surface

**REQ-API-01** The new module must provide the public members and callback type aliases of `i_network_component`, `i_protocol_client`, `i_protocol_server`, `i_session`, `connection_observer`, `callback_adapter`, and `null_connection_observer` such that consumer code compiles without modifying a single character.
- Basis: Signatures `[R2-C05]`–`[R2-C09]`. Actual consumer usage `[R4-C44]`, `[R4-C45]`, `[R4-C79]`, `[R4-C99]`. Scope is `scope.md` D5.
- Level: Mandatory
- Verification: Test. Compile a "consumer usage corpus" containing the call patterns of interface-only consumers from Appendix A plus `pacs_system`'s `auto` call pattern against the new headers. Pass if it compiles with zero edits; fail if even one line must be changed. Analysis. Pass if a declaration diff table between the baseline headers (Section 4.1) and the new headers shows 0 missing or changed members.
- Related: GAP-API-05, Decisions 4.1, 4.6, `REQ-MIG-14`

**REQ-API-02** The new module must preserve the `create_client`/`create_server` names on `tcp_facade`, `udp_facade`, `websocket_facade`, and `http_facade`, as well as the names and types of configuration struct fields used by consumers.
- Basis: Facade signatures and fields `[R2-C19]`, `[R2-C20]`. Usage `[R4-C32]` (includes), `[R4-C39]`, `[R4-C65]` (UDP), `[R4-C66]` (`ping_interval`), `[R4-C71]` (`use_ssl`, `cert_path`, `key_path`, `tls_version`, `ca_cert_path`, `verify_certificate`). Return types follow Decision 4.2. No consumer uses `quic_facade` (`[R4-C32]`).
- Level: Mandatory
- Verification: Test. Add creation calls for all 4 facades and assignments to the above fields to the `REQ-API-01` corpus and compile. Lines handling return values follow the migration guidance of Decision 4.2. Fail if even one field assignment fails to compile.
- Related: GAP-API-06, Decisions 4.2, 4.3

**REQ-API-03** The new module must not add pure virtual functions to `i_network_component`, `i_protocol_server`, `i_protocol_client`, or `i_session`. Any added member must be a virtual function with a default implementation.
- Basis: `pacs_system` implements `i_network_component`, `i_protocol_server`, and `i_session` in its own code (`[R4-C51]`). No consumer implementing `i_protocol_client` was found in the survey; however, because the design adds members (`close`, `set_writability_callback`) to this interface (ADR-044), it is included in scope. Unsurveyed implementers may exist (`ASM-20`, judgment).
- Level: Mandatory
- Verification: Test. Compile and instantiate test derived classes (modeled on `tls_server` and `tls_session`) that implement only the baseline interface pure virtual methods against the new headers. Fail if instantiation fails because a class is abstract.
- Related: GAP-API-08, Decision 4.4

**REQ-API-04** Headers installed by the new module must not include asio headers and must not contain asio types in their declarations.
- Basis: Currently 3 session headers and installed internal headers expose asio types (`[R1-C82]`, `[R1-C83]`, `[R1-C86]`, `[R1-C158]`, `[R2-C04]`), forcing three consumers to find asio directly (`[R4-C49]`, `[R4-C15]`, `[R4-C23]`). Interface and facade headers are already free of asio (`[R1-C84]`). Mandatory because removing asio is a primary project goal (`scope.md` Section 1).
- Level: Mandatory
- Verification: Inspection. Pass if a word search for `asio` in the installed output directory yields 0 hits. Test. Compile each installed header standalone in an environment without asio. Fail if any single header fails to compile.
- Related: GAP-API-04

**REQ-API-05** The new module should classify installed headers into a documented list of public headers and private headers, and either not install private headers or install them only under a separate path explicitly marked as carrying no compatibility guarantee.
- Basis: Currently `src/internal/` is installed under the public include path (`[R2-C03]`, `[R4-C37]`), and consumers include that path and `detail/` directly (`[R4-C36]`, `[R2-C32]`). Public surface freeze is only a documented candidate (`[R2-C02]`). Recommended because other mandatory requirements can still be tested without it, though omitting it risks future breaking changes (`[R4-C31]`).
- Level: Recommended
- Verification: Inspection. Compare the installed file list against the public header list. Fail if any header not on the list is installed under an unmarked path.
- Related: GAP-API-05, Decision 4.10

**REQ-API-06** If the new module retains the name `kcenon::network::session::messaging_session`, the dynamic type of every session passed to a plaintext TCP server's connection callback must be that type; if it does not retain the name, that name must not be defined anywhere.
- Basis: `pacs_system` relies on this cast and silently skips callback replacement if the cast fails (`[R4-C96]`). Retaining the name with a different dynamic type causes silent misbehavior, whereas removing the name surfaces the mismatch at compile time (judgment).
- Level: Mandatory
- Verification: Test (if the name is retained). Across 100 plaintext TCP connections (provisional value), fail if `dynamic_pointer_cast<messaging_session>` on the session received in the connection callback returns null even once. Inspection (if the name is removed). Pass if installed headers contain 0 definitions of that name and a test translation unit referencing it produces a compile error.
- Related: GAP-API-07, Decision 4.4

**REQ-API-07** The new module must provide a means to register per-session receive, error, and close callbacks solely through the public interface, without downcasting to a concrete session type.
- Basis: `i_session` has no callback setters (`[R2-C08]`, `[R4-C96]`). Because of this, `pacs_system` wraps three session types in `std::variant` and relies on casting (`[R4-C80]`, `[R4-C96]`). New work.
- Level: Mandatory
- Verification: Test. Pass if test code that includes only public interface headers registers a per-session receive callback inside the connection callback and receives data. Fail if including a concrete-type header is required.
- Related: GAP-API-07, Decision 4.4, `REQ-API-25`

**REQ-API-08** The new module should not define any names in the global `network_system` namespace.
- Basis: `pacs_system` defines `namespace network_system::session { using messaging_session = …; }` in its own headers (`[R4-C47]`). Defining the same name in the provider would cause redefinition collisions (judgment). `monitoring_system` uses old names in this namespace, but it is OFF by default and those names do not exist in 784f226 either (`[R4-C41]`).
- Level: Recommended
- Verification: Inspection. Pass if installed headers contain 0 `namespace network_system` definitions.
- Related: GAP-API-13

**REQ-API-09** The new module may provide a public entry point without asio types that adopts an OS-level accepted socket handle as a session.
- Basis: `pacs_bridge` passes an asio socket to the session constructor (`[R4-C48]`). Because `pacs_bridge` already has a BSD socket path that uses neither `network_system` nor asio (`[R4-C60]`), it has a migration path even without this entry point. Therefore Optional. New work.
- Level: Optional
- Verification: Test. Pass if test code passes a handle obtained from its own `accept` call to create a session and succeeds at echo send/receive.
- Related: GAP-API-09, Decision 4.8

### 2.2 Errors and Exceptions

**REQ-API-10** Functions in the public interfaces and facades must not allow exceptions to escape; failures must be reported via `Result` errors or error callbacks.
- Basis: CI has prevented `throw` in public headers (`[R2-C15]`). Private implementations still contain exception paths escaping constructors (`[R2-C16]`). `std::bad_alloc` is excluded (judgment: out-of-memory is outside this module's error model).
- Level: Mandatory
- Verification: Test. For each fault injection (non-existent certificate path, port in use, unresolvable host, `send` on a closed session, invalid configuration value), invoke the public function and fail if an exception escapes. Inspection. 0 `throw` statements in public headers.
- Related: GAP-API-10

**REQ-API-11** `Result<T>` and `VoidResult` in the public API must be the exact same type as `kcenon::common::Result<T>` regardless of build options.
- Basis: Currently `KCENON_WITH_COMMON_SYSTEM` changes the underlying type (`[R2-C13]`, `[R4-C38]`, `[R2-C106]`). Two consumers define the macro explicitly to match ABI (`[R4-C16]`, `[R4-C24]`). Error handling follows `common::Result<T>` (`scope.md` A5).
- Level: Mandatory
- Verification: Test. Pass if `static_assert(std::is_same_v<kcenon::network::Result<int>, kcenon::common::Result<int>>)` compiles across all supported build-option combinations.
- Related: GAP-API-10

**REQ-API-12** The error value type passed to callbacks must be `std::error_code`, and `message()` on every error value passed by the library must be non-empty.
- Basis: Consumers use `set_error_callback(std::error_code)` and stringify errors via `ec.message()` (`[R4-C46]`, `[R4-C52]`). Removing asio changes the error category. The absence of consumers comparing specific values is tracked in `ASM-22`.
- Level: Mandatory
- Verification: Test. For each error path (connection refused, peer disconnect, resolution failure, TLS failure, send limit), fail if `message()` on the error received by the callback is empty. Callback type compatibility is verified by the `REQ-API-01` corpus.
- Related: GAP-API-10, `ASM-22`

**REQ-API-13** Error codes in `Result` should use only named constants from the `common_system` error-code table and must not be used for situations that contradict their documented meanings in that table.
- Basis: Facades mix literals `-1`, `-6`, and `-600`, using `-6` (`not_initialized` in the common table) for "SSL/TLS not implemented" (`[R2-C14]`).
- Level: Recommended
- Verification: Inspection. Pass if there are 0 integer literals in error-code positions across the source and a mapping table of each code to its usage sites matches the common table's meanings.
- Related: GAP-API-10

**REQ-API-14** Every field in a public configuration struct must take effect in behavior, and receiving a value that cannot be applied must cause creation or startup to return an error—distinguishing unsupported values with `operation_not_supported` and out-of-range or mutually inconsistent values with `invalid_argument`.
- Basis: Multiple fields are accepted and ignored (`[R2-C21]` `timeout`, `[R2-C46]` `auto_reconnect`, `[R2-C47]` connection options and `ping_interval`, `[R2-C77]` `tls_config`, `[R2-C80]` QUIC `verify_server`). Consumers pass these fields (`[R4-C66]`, `[R4-C71]`). Silently ignoring security settings is a non-functioning security control (`meta/plan-conventions.md` Section 3 Mandatory criterion).
- Level: Mandatory
- Verification: Analysis. Build a table mapping every public configuration field to the code path that reads it; fail if any field is unread. Test. For each field, verify that an unsupported value (e.g. an unimplemented TLS version string) returns `operation_not_supported` and an out-of-range value (e.g. negative timeout) or contradictory combination returns `invalid_argument`. Fail if another code is returned or if the call succeeds.
- Related: GAP-API-11, ADR-048 item 2, `ASM-33`, Section 5 (TLS document)

### 2.3 Send Contract

**REQ-API-15** The bytes passed to a single `send` call on a connection must be transmitted contiguously without interleaving with the bytes of another `send`.
- Basis: The `i_protocol_client` header states "Send operations are serialized internally" (`[R1-C104]` item 2). Although the `i_session` header lacks this sentence, consumers require this guarantee: `pacs_system` patched its provider copy because overlapping writes corrupted PDU frames (`[R4-C04]`, `[R4-C05]`, `[R4-C78]`). The legacy implementation initiates a write per call without a queue (suspected defect, `[R2-C88]`, `[R1-C155]`(a)). New work because the legacy implementation did not uphold this guarantee.
- Level: Mandatory
- Verification: Test. On a single connection, 8 threads (provisional value) concurrently call `send` with length-prefixed messages of distinct patterns while the peer reads slowly. Pass if the peer reconstructs every message intact; fail if even 1 message is interleaved. Run for plaintext and TLS, and for both client and server sessions.
- Related: GAP-API-01, Section 5 (`runtime.md`)

**REQ-API-16** When a single thread invokes a second `send` after a preceding `send` has returned, the bytes of the two calls must be transmitted in call order.
- Basis: Judgment. No header states ordering (`v1-r02.md` 6.3), but consumers layer their own framing on top of the connection (`[R4-C68]`, `[R4-C69]`), and reordering breaks that framing. Distinguishes reordering from interleaving (`REQ-API-15`). Relative ordering among concurrent `send` calls from different threads is unspecified.
- Level: Mandatory
- Verification: Test. One thread sequentially calls `send` with 10,000 numbered messages (provisional value). Fail if even one sequence number arrives out of order at the peer.
- Related: GAP-API-01

**REQ-API-17** A successful return from `send` must mean "the data was accepted into the send queue" and must not be changed to mean "transmission to the peer has completed."
- Basis: Existing `send` `Result` indicates acceptance only (`[R2-C18]`). The header likewise states "Queues data for transmission" (`[R2-C115]`). Consumers delay closing to allow the final PDU's pending write to flush (`[R4-C63]`), confirming they expect `send` to return before write completion.
- Level: Mandatory
- Verification: Test. Even when the peer is not reading and the kernel buffer is full, pass if a `send` below the send limit returns success within 100ms (provisional value). Inspection. Pass if header comments document success as "acceptance."
- Related: GAP-API-01, Section 2.0

**REQ-API-18** If data that was accepted fails to transmit, the connection must notify the consumer via its error callback or close callback.
- Basis: Legacy clients silently discard errors in the write completion handler (`[R2-C18]`). The `i_session` header states "Returns error if send operation fails", yet provides no path to report asynchronous failure (`[R2-C115]`). New work to prevent silent data loss.
- Level: Mandatory
- Verification: Test. After `send` returns success, cause the peer to reset (RST) the connection. Fail if neither the error callback nor the close callback is invoked within 2 seconds (provisional value).
- Related: GAP-API-01, GAP-API-10

**REQ-API-19** A `send` call rejected due to the send-queue limit must return an error whose value is distinct from the error returned when sending on a closed connection.
- Basis: The header contract permits buffer-saturation errors (`[R2-C115]`, Section 2.0). The legacy implementation queues without bound (suspected defect, `[R2-C88]`, `[R1-C161]`). Consumer `pacs_system` enforces a 64 MiB send-queue limit and a "TLS send queue is full" error in its own TLS server (`[R4-C73]`). The observation that consumers do not use the provider's legacy backpressure API (`[R4-C107]`, needs verification) is supporting evidence that choosing rejection does not break existing usage. The limit value and unit are defined in `runtime.md`.
- Level: Mandatory
- Verification: Test. Call `send` past the limit while the peer does not read. Pass if `send` calls past the limit return an error distinct from the error returned by `send` on a closed connection. In the same test, fail if process memory growth exceeds the limit plus a constant (provisional value).
- Related: GAP-API-01, Decision 4.5, `ASM-23`, Section 5 (`runtime.md`)

**REQ-API-20** If send-completion notification is provided, it should be added under a new name without changing existing `send` or callback signatures.
- Basis: Judgment. Consumers call and implement the existing signatures (`[R2-C06]`, `[R2-C08]`, `[R4-C44]`, `[R4-C45]`, `[R4-C51]`). Additive notification is non-breaking under Section 2.0. The notification itself is new work; whether to include it is Decision 4.9.
- Level: Recommended
- Verification: Analysis. Pass if `send` and callback types remain unchanged in the `REQ-API-01` declaration diff table.
- Related: Decision 4.9

### 2.4 Receive Contract

**REQ-API-21** Receive callbacks for TCP transports (plaintext and TLS) must deliver unframed byte chunks in the order received, the library must neither prepend nor strip length prefixes, and public header comments must state this.
- Basis: Consumers treat the transport as a byte stream and implement their own framing (`[R4-C68]`, `[R4-C69]`). The implementation already behaves this way (`[R4-C101]`, `[R2-C48]`); only the header comment states the opposite (`[R4-C70]`). Chunk sizes and boundaries are not guaranteed (consumer assumptions are tracked in `ASM-25`).
- Wire compatibility: This requirement also defines the wire format when a process using the legacy module communicates over TCP with a process using the new module during migration. Legacy plaintext TCP send is documented as "Send data directly without pipeline transformation" and transmits bytes unmodified; the only site that actually invokes the compression pipeline is HTTP server response compression (`[R2-C45]`, `[R2-C87]`). Nor does it prepend length prefixes (`[R4-C101]`, `[R2-C48]`). Thus "same wire format as the legacy module" means "the library adds nothing", which this requirement already mandates. No separate requirement was created. The survey contains no evidence that consumers actually mix both modules on the wire, so wire-compatibility testing alone would be weak grounds for Mandatory (the Mandatory basis is the consumer byte-stream usage above). TLS wire format is standardized and covered by the TLS document; WebSocket and HTTP are covered by protocol conformance requirements (`PRT` in `tls-protocol-security.md`). Other transports (UDP) are tracked in `ASM-34`.
- Level: Mandatory
- Verification: Test. Exchange arbitrary byte sequences (including 0-byte, 1-byte, and multi-MiB boundaries) with a raw-socket peer. Pass if concatenating received chunks reproduces the sent bytes with no extra bytes added. Test (`TST-IOP-02`). Connect a legacy-module (784f226) server with a new-module client, and a new-module server with a legacy-module client, over plaintext TCP and exchange the same byte sequences; fail if either direction receives bytes differing from those sent. Inspection. Pass if public header comments contain 0 occurrences of "length-prefixed" and explicitly describe a byte stream.
- Related: GAP-API-12, `ASM-25`, `ASM-34`, `TST-IOP-02`

### 2.5 Threads and Callbacks (API Contract)

Requirements in this section specify only outcomes observable by consumers. Executor structure and shutdown procedures are specified in `runtime.md`.

**REQ-API-22** All public methods (including callback setters and `wait_for_stop`) must be free of data races when called concurrently from multiple threads.
- Basis: Header contract "All public methods must be thread-safe" (`[R1-C104]` item 1). Consumers replace callbacks while running (`[R4-C62]`).
- Level: Mandatory
- Verification: Test. Under a TSan build, concurrently call `send`, `close`, `is_connected`, callback setters, `stop`, and `wait_for_stop` across multiple threads. Fail if even 1 TSan warning is reported (with no suppression file).
- Related: GAP-API-02

**REQ-API-23** A public method must not begin executing a user callback on the calling thread before the call returns.
- Basis: Judgment. Consumers document that callbacks arrive on library-owned threads (`[R4-C61]`) and synchronize callbacks with their own code via their own mutexes (`[R4-C64]`). If a consumer calls `close` or `send` while holding its mutex and a callback fires synchronously inside that call, deadlock or reentrancy occurs. The legacy implementation invokes callbacks from I/O thread completion handlers (`[R1-C105]`), though headers do not state this rule (`[R1-C104]` item 6).
- Level: Mandatory
- Verification: Test. Record entry/exit markers around every public method call and fail if any callback starts on the same thread within that interval. Check the same condition when a public method is called from inside a callback.
- Related: GAP-API-02, Section 5 (`runtime.md`)

**REQ-API-24** Callbacks for a single connection must execute one at a time, with the connected notification preceding the first receive notification and the disconnected/closed notification coming last (connections ended by component shutdown or execution-environment destruction receive neither error nor close notifications).
- Basis: Headers specify only concurrency across different sessions and omit rules within a single session (`[R1-C104]` items 4 and 6). Overlapping or reordered receive chunks break consumer framing layered over the byte stream (`[R4-C68]`, `[R4-C69]`) (judgment). The legacy implementation achieved this because each component had a single `run()` thread (`[R1-C92]`). The basis is not merely legacy behavior, but consumer byte-stream usage requiring this contract.
- Level: Mandatory
- Verification: Test. Record callback entry and exit timestamps per connection. Fail if callback intervals for the same connection overlap, if a receive notification precedes the connected notification, or if any notification follows the close notification. Call `stop()` on a component with active connections, and separately destroy an execution environment; fail if even 1 error or close notification is delivered for those connections.
- Related: GAP-API-02, ADR-003, ADR-043 item 6, Section 5 (`runtime.md`). The parenthetical "no notifications on stop" was decided without verifying legacy behavior (whether 784f226 invokes close callbacks on stop and whether consumers rely solely on that). Pre-verification `PV-40` may overturn this decision, in which case this wording will be updated.

**REQ-API-25** If a server's connection callback replaces the receive and error callbacks of that session, the new callbacks must receive data starting from the very first received byte of that session.
- Basis: `pacs_system` replaces session callbacks inside the connection callback and assumes no data goes to the old path because this occurs before the first read completes (`[R4-C61]`, `[R4-C62]`, `[R4-C96]`).
- Level: Mandatory
- Verification: Test. Repeat 1,000 times (provisional value) with the peer sending data immediately upon connecting. Fail if the first byte is delivered to the pre-replacement callback even once.
- Related: GAP-API-02, GAP-API-07

**REQ-API-26** After a server's `stop()` called from an external thread (a thread neither driving any runtime loop nor inside any runtime callback) returns, no callback of that server or its sessions may newly start, and `stop()` must return only after any already-running callback has finished (calls from internal threads are covered by `REQ-API-27`).
- Basis: Headers state "The method blocks until shutdown is complete" without defining "shutdown is complete" (`[R1-C104]` item 3). `pacs_system` assumes this guarantee so callbacks can capture `this`, yet still waits an extra 50ms after `stop()` (`[R4-C106]`, `[R4-C75]`). New contract. "External thread" follows ADR-003 item 1. A `stop()` called on a loop thread outside a callback (e.g. a posted task or another runtime's callback) does not block and is outside this requirement.
- Level: Mandatory
- Verification: Test. While multiple connections are actively sending and receiving, call `stop()` from an external thread. Fail if any callback entry is recorded after `stop()` returns, or if any callback is still executing when `stop()` returns. Test (waiting for in-flight callback). Hold a connection's receive callback on a latch, call `stop()` from an external thread, verify on a test thread that `stop()` has not returned, and then release the latch. Fail if `stop()` returns before the latch is released (do not rely on sleep delays to order events). Run the same tests for client `stop()`.
- Related: GAP-API-03, ADR-003, Section 5 (`runtime.md`)

**REQ-API-27** Server/client `stop()` and session `close()` called from inside a callback must return without deadlocking.
- Basis: Headers allow calls from callbacks ("Safe to call from any thread including callbacks", `[R1-C104]` item 3). The legacy implementation reads as waiting for its own `run()` to exit from the callback thread (suspected, `[R1-C155]`(b)). One consumer avoids closing in callbacks by using a dedicated thread (`[R4-C63]`). Mandatory because it is a public contract.
- Level: Mandatory
- Verification: Test. Inside connection, receive, and error callbacks, invoke server `stop()`, session `close()`, and client `stop()` respectively. Fail if any call does not return within a 5-second watchdog (provisional value). After return, also check the "no new callbacks" condition of `REQ-API-26` (excluding the currently executing callback itself). Fail if server/client `stop()` does not return success (`ok`, meaning "stop accepted") (ADR-049 item 4), and fail if a subsequent `try_wait_for_stop()` called from an external thread does not return success (confirming shutdown actually started).
- Related: GAP-API-03, ADR-049 item 4, Appendix C-36, Section 5 (`runtime.md`)

**REQ-API-28** Even after a server is stopped or destroyed, calls to `send`, `close`, `is_connected`, and `id` on an `i_session` held by a consumer must return defined results (`send` returns an error, `is_connected` returns `false`) and must not cause memory errors.
- Basis: `pacs_system` enforces shutdown ordering manually because "server->stop() destroys the session's io_context, and destroying a socket after io_context causes use-after-free (crash on Windows)" (`[R4-C75]`). Other consumers assume destructors and `stop()` are safe (`[R4-C77]`).
- Level: Mandatory
- Verification: Test. Under an ASan build, keep a session pointer alive across server `stop()` and server object destruction, then invoke session methods. Fail if ASan reports even 1 issue or if return values violate the rules above. Run the same scenario on Windows (`scope.md` D4). On Windows, do not judge via ASan; judge using the debug heap (detecting use-after-free and double-free) and an allocation counter (net allocation delta of 0 before and after the scenario). Although research facts exist on the Windows port of ASan (`[R9-C02]`), whether MSVC ASan can be used for this verdict is not in the research (needs verification).
- Related: GAP-API-03

**REQ-API-29** The library should release user callbacks registered on a session when the session ends or the server stops.
- Basis: Consumers assume callbacks capturing the session itself create reference cycles and break them manually (`[R4-C76]`). The legacy implementation also has a history of fixing reference-cycle leaks (`[R2-C101]`). Recommended because consumer workarounds exist and other requirements are not blocked without it.
- Level: Recommended
- Verification: Test. Register a callback that captures the session itself, then end the session and stop the server. Fail if a `weak_ptr` to the session has not expired. 0 LSan reports.
- Related: GAP-API-03

**REQ-API-30** Public documentation must specify under a single rule whether each facade's creation function starts connecting/listening and what calling `start` again on an already-started object returns, and tests must lock in that rule.
- Basis: Auto-start behavior varies across provider facades (`[R4-C102]`, `[R2-C21]`), and consumer assumptions diverge (`[R4-C65]`). `common_game_server` relies on auto-start and omits `start`, whereas `pacs_system` and `pacs_bridge` call `start` explicitly. Which option to pick is Decision 4.3.
- Level: Mandatory
- Verification: Inspection. Public documentation includes a per-facade table. Test. Pass if each facade's immediate connection attempt after creation and its return value on repeated `start` match the table. Test (reconnect path, ADR-042 item 2 rev 1). On a finished client (one whose peer disconnected and delivered a close notification, or one after `stop()`), call `start` again without `stop`—once from inside the close notification and once from another thread after the close notification. In each case, fail if the new connection's connected notification (or error/close notification on failure) does not arrive, or if it returns success while doing nothing. Fail if the first notification of the new connection arrives before the prior connection's close notification returns (ADR-043 rev 4).
- Related: GAP-API-06, Decision 4.3, `ASM-24`

**REQ-API-31** The library must catch any exception thrown by a user callback regardless of whether it derives from `std::exception`, and under the default policy close only that connection and notify its error callback once with a "callback exception" error value distinct from other errors.
- Basis: Legacy contracts have no rule for callback exceptions (`[R1-C104]` item 6). Because consumers run their own framing and state handling inside callbacks (`[R4-C64]`, `[R4-C68]`), letting an exception escape to terminate the process or stall other connections would turn a single connection's failure into a global failure (judgment). Policy is ADR-009 item 5; runtime-side requirements are `REQ-RT-15` and `REQ-SEC-05`. New work. Item received back per Section 5.1 of this document.
- Level: Mandatory
- Verification: Test. With multiple open connections, have one connection's receive callback throw (1) `std::runtime_error` and (2) `int`. In each case, fail if the process terminates, if echo on other connections stalls, if that connection's error callback is not invoked exactly once with the "callback exception" error value, or if that connection is not closed. When a server connection callback throws, verify that only that session is closed and the server continues accepting.
- Related: GAP-API-02, ADR-009, `REQ-API-32`, Section 5.1

**REQ-API-32** The public API should provide a means to register a user exception handler that chooses "keep connection" or "close connection" instead of the default policy when a callback throws.
- Basis: User handler in ADR-009 item 5. The survey contains no consumer evidence requiring behavior different from the default policy (`REQ-API-31`), so this is Recommended (judgment). New work. The registration slot is provided by the runtime-taking form (`REQ-API-34`). Legacy-form creators (facades that do not take a runtime) have no handler slot so that no parameters are added to legacy signatures (ADR-043 item 4). Consumers needing a handler on legacy forms migrate to the runtime-taking form.
- Level: Recommended
- Verification: Test. Register a handler and make a receive callback throw. Verify that returning "keep connection" allows subsequent receives on that connection, and returning "close connection" produces the same result as `REQ-API-31`. Verify that if the handler itself throws, the default policy applies.
- Related: ADR-009, `REQ-API-31`

**REQ-API-33** `try_wait_for_stop()` called from an internal thread (any thread that is not an external thread, `REQ-API-26`) must not block and must return a "cannot wait in this context" error distinct from other errors.
- Basis: Headers state `wait_for_stop` is safe from any thread (`[R1-C104]` item 1). Legacy code appears to wait for its own `run()` to exit from callback threads, raising deadlock suspicion (suspected, `[R1-C155]`(b)). A loop thread waiting for its own shutdown can never finish stopping (judgment). Behavior follows the table in ADR-003 item 2. Because the legacy `void wait_for_stop()` has no return type to report an error, the error-returning function is provided separately as `try_wait_for_stop()` (ADR-049 item 2). The `void` form's behavior is `REQ-API-37`. New work.
- Level: Mandatory
- Verification: Test. Call `try_wait_for_stop()` from inside a receive callback, from a task posted to a loop thread, and from another runtime's callback. Fail if it does not return within 100ms (provisional value) or if the returned error is not the context error. Also verify that calling it from an external thread returns success after shutdown completes.
- Related: GAP-API-03, ADR-003, ADR-049 item 2, `REQ-API-35`, `REQ-API-37`

**REQ-API-34** The public API must provide a means to accept a user-created runtime instance so that multiple servers and clients share that single runtime.
- Basis: `REQ-RT-20` (thread count not proportional to object count) holds only when components share a runtime (`runtime-architecture.md` Section 14.2 item 5). A global default runtime is disallowed by `REQ-TST-07` (`runtime-architecture.md` Section 15.2 item 7). The legacy implementation occupied one thread per component (`[R1-C92]`, `[R1-C93]`). Which runtime is used by legacy-form constructors that do not take a runtime is not specified here (left to design). New work.
- Level: Mandatory. The rationale for Mandatory is the test seam: if public components cannot accept a user-created runtime, servers and clients cannot be tested deterministically with caller-driven execution (`REQ-RT-17`, Mandatory) and injected clocks (`REQ-RT-18`, Mandatory) (Convention Section 3: indispensable for testing other mandatory requirements). `REQ-RT-20` is Recommended and is not the Mandatory basis; thread sharing is an accompanying benefit.
- Verification: Test. Pass a single runtime created with 4 loops to 1 server and 200 clients. Fail if process thread count exceeds "configured count + fixed constant" (same constant as `REQ-RT-20`), or if any component's callback executes on a thread other than that runtime's loop threads. Test. Pass a caller-driven runtime and a fake clock to a server and client; fail if they spawn any thread or fail to complete connection, send/receive, and timeout purely via caller-driven stepping.
- Related: ADR-009, `REQ-RT-17`, `REQ-RT-18`, `REQ-RT-20`, `REQ-TST-07`, Decision 4.12

**REQ-API-35** Public documentation must include a table stating, for every public call (component `stop()`, releasing the last handle to a component, `wait_for_stop()`, runtime `stop()` and last release, execution-environment destruction, session `close()`, `send()`, `start()`, callback setters, and query methods), whether it blocks on external threads and on internal threads.
- Basis: Legacy headers document blocking rules only partially (`stop`, "May block if send queue is full", `[R1-C104]` item 3, `[R2-C115]`) and omit in-callback and reentrancy rules (`[R1-C104]` item 6). Because of this gap, consumers add dedicated close threads and fixed sleeps (`[R4-C63]`, `[R4-C106]`). The new design does not follow the header's "May block" wording (ADR-003 item 2), so public documentation must communicate this. The canonical table is ADR-003 item 2 (`runtime-architecture.md` Section 15.2 items 1 and 17). New work.
- Level: Mandatory
- Verification: Inspection. Pass if public documentation contains a table covering all calls above, every row matches ADR-003 item 2, and the compatibility rows added by ADR-049 item 1 (releasing the last handle to a legacy-form component, `try_wait_for_stop()`) are also present and match that table. Test. Measure every row in the table: for "non-blocking" rows, verify under the simulation backend with completions paused that the call returns before completion; for "blocking" rows, verify it does not return before shutdown completion or join. Fail if even one row diverges from the table.
- Related: GAP-API-02, GAP-API-03, ADR-003, ADR-049 item 1, `REQ-API-33`

**REQ-API-36** The "Unsupported Usage" section of the public documentation should document both destroying an execution environment from a non-user thread (internal thread, caller-driven driving thread, or any execution-environment thread: pool worker, offloaded task, or reaper thread) and releasing the last handle to a legacy-form component on a forbidden path defined by the design (ADR-041 item 3, ADR-009 3-10), stating that both terminate the process after diagnostics.
- Basis: An execution environment may be destroyed only on a user thread; destroying it on an internal thread calls `std::terminate` after diagnostics (`runtime-architecture.md` Section 3.1.1, ADR-003 item 2, ADR-009 item 3). Because a legacy-form component owns its own execution environment, releasing its last handle on a forbidden path has the same effect (ADR-041 item 3, ADR-049 item 3). The exact scope of forbidden paths is defined by the design; this requirement points to ADR-041 item 3 (reaper mechanism in ADR-009 3-10) rather than hardcoding the scope. As of core design rev 4, the scope comprises three cases: (1) execution-environment destruction is permitted only on user threads—destroying it not only on loop threads or inside callbacks, but also inside another execution environment's pool worker or offloaded task, is a forbidden path (ADR-003 item 1 ruling (B)); (2) releasing the last handle to a legacy-form component on that component's own execution-environment thread, or on a caller-driven thread with no execution environment to hand off to (F1)—releasing it on another execution environment's thread is not forbidden because that environment's reaper thread reaps it; (3) two legacy-form components holding each other's handles in callbacks, creating a reaping cycle (F3), which is detected and terminated after diagnostics (ADR-009 3-10). Consumers calling these unknowingly will terminate (`ASM-31`). Execution-environment lifetime rules themselves are defined in `REQ-RT-22` and `REQ-RT-23`. The same section also documents using a parent's runtime objects in a `fork` child, which is already required by `REQ-IO-29` and is not duplicated here. Recommended because the condition is detected and diagnosed rather than causing silent misbehavior (judgment). New work.
- Level: Recommended
- Verification: Inspection. Pass if the "Unsupported Usage" section contains both statements plus the `REQ-IO-29` statement, and its description of legacy-form forbidden paths (F1, F3) matches ADR-041 item 3 and ADR-009 3-10. Test. Four death tests: destroying an execution environment inside a callback, destroying an execution environment inside another execution environment's offloaded task, releasing the last handle to a legacy-form component inside its own callback, and having two legacy-form components hold each other's handles in callbacks and breaking the cycle from inside each other's callbacks (F3). Pass if all four terminate abnormally with a diagnostic message (confirming documentation matches behavior). As a control, verify that releasing a legacy-form component inside another execution environment's callback does not terminate, is reaped, and leaves no stray threads.
- Related: `REQ-IO-29`, `REQ-RT-22`, `REQ-RT-23`, `REQ-RT-24`, `REQ-RT-27`, ADR-003 item 1, ADR-009 3-10, ADR-041 item 3, ADR-049 item 3, `ASM-31`

**REQ-API-37** `void wait_for_stop()` called from an internal thread must return immediately without blocking and emit a diagnostic log.
- Basis: Legacy `void wait_for_stop()` is overridden by `pacs_system` in its own components (`[R4-C51]`), so its return type cannot be changed. Since it cannot return an error, returning without blocking and logging a diagnostic are the only viable measures (ADR-049 item 2). In the legacy implementation, calling it inside a callback was a suspected deadlock path (suspected, `[R1-C155]`(b)). Code that frees resources after an immediate return could free them before shutdown finishes, so logging is necessary (Appendix B-23, judgment). New work.
- Level: Mandatory
- Verification: Test. Call `wait_for_stop()` inside a receive callback, inside a task posted to a loop thread, and inside another runtime's callback. Fail if it does not return within 100ms (provisional value) or if no warning log is recorded by the injected logger.
- Related: GAP-API-03, ADR-049 item 2, `REQ-API-33`, `REQ-API-35`

### 2.6 Migration

**REQ-MIG-01** Linking a CMake target that uses only legacy `network_system` and a CMake target that uses only the new module into the same executable must not produce duplicate symbols, ODR violations, or CMake target name collisions (the unit of coexistence is the target; including headers from both modules in the same translation unit is not supported).
- Basis: Judgment. Consumers are split between pinned and unpinned (`[R4-C104]`, `[R4-C105]`), so they migrate at different times. Yet `pacs_system` links `network_system` as `PUBLIC` (`[R4-C06]`, `[R4-C30]`), and `pacs_bridge` brings in both `pacs_system` and `messaging_system` (`[R4-C27]`). Parallel operation (`scope.md` D1) must tolerate both editions meeting in one build.
- Level: Mandatory
- Verification: Test. Build one static library target that includes only legacy `network_system` (baseline SHA) and one static library target that includes only the new module, and link both into a single test executable. Fail on any link error, duplicate symbol, ASan ODR report, or echo-test failure on either server. Inspection. Verify that a translation unit including headers from both modules fails to compile (fail if it compiles silently; list this in "Unsupported Usage" in public documentation).
- Related: GAP-MIG-07, Decision 4.6, ADR-045 item 1, `ASM-32`

**REQ-MIG-02** Consumers must be able to distinguish during CMake configuration whether a found package is legacy `network_system` or the new module.
- Basis: Consumers try multiple package/target names when searching (`[R4-C03]`, `[R4-C09]`, `[R4-C21]`). If names collide, builds proceed without knowing which edition was found (judgment).
- Level: Mandatory
- Verification: Test. Configure a test consumer project against a prefix containing both packages installed side by side. Fail if the consumer cannot determine which package was found using an exported identifier variable (or distinct package name) from the new module.
- Related: GAP-MIG-02, Decision 4.6

**REQ-MIG-03** For every release, the new module must ensure that the CMake project version, the installed package version file, the vcpkg port version, and the git tag all carry the exact same version number.
- Basis: Previously the CMake version and vcpkg manifest version disagreed on a release tag (`[R2-C96]`). The tag contents referenced by the registry port were unverified (`[R4-C83]`, `[R4-C85]`, `[R4-C88]`), and consumers noted that the registry edition differed from their pinned copy (`[R4-C90]`).
- Level: Mandatory
- Verification: Inspection. A release check reads and compares all four values and blocks the release if any one differs.
- Related: GAP-MIG-01

**REQ-MIG-04** The new module should expose its version number via preprocessor macros in a public header.
- Basis: Judgment. During migration, consumers need a way to branch between editions within the same source tree. `pacs_system` already uses a shim accepting both return types to absorb edition differences (`[R4-C40]`).
- Level: Recommended
- Verification: Test. Pass if the macro values match the version from `REQ-MIG-03`.
- Related: GAP-MIG-01

**REQ-MIG-05** Consumers must be able to use the entire public API solely through the installed package (`find_package`), without referencing the provider's build directory or source tree paths.
- Basis: Installed headers referenced uninstalled headers, forcing the port to copy files manually (`[R4-C87]`, `[R2-C03]`). Consumers reference `internal_include` in the build directory, provider `src/`, `build/libs/*`, and sibling directory paths (`[R4-C06]`, `[R4-C11]`, `[R4-C13]`, `[R4-C21]`).
- Level: Mandatory
- Verification: Test. Install into an empty prefix, then in a test project using only `find_package` and target linking, include, compile, and link each installed public header one by one. Fail if any single one fails.
- Related: GAP-MIG-03, Decision 4.10

**REQ-MIG-06** The new module must provide a migration guide documenting, for every consumer usage item in Appendix A, its disposition in the new module (unchanged, changed, removed) and how to update it.
- Basis: Consumers have different dependency types: interface-only (`[R4-C99]`), concrete classes (`[R4-C96]`–`[R4-C98]`), asio type exchange (`[R4-C48]`, `[R4-C51]`), and build-only (`[R4-C30]`). D5 specifies handling concrete-class and asio-type dependencies via guides and adapters. Build-side items (removing asio search, `KCENON_WITH_COMMON_SYSTEM`, package/target names, Crow's asio reuse path) are also included in the guide (`[R4-C10]`, `[R4-C15]`, `[R4-C16]`, `[R4-C23]`, `[R4-C24]`, `[R4-C56]`).
- Level: Mandatory
- Verification: Inspection. Pass if every row and every "Work Needed for Migration" item in Appendix A has a corresponding entry in the guide. Demonstration. Update one representative example per dependency type (interface-only, concrete class, asio socket handoff) following the guide, build against the new module, and pass an echo test.
- Related: GAP-API-13, GAP-MIG-03, Decision 4.7

**REQ-MIG-07** The new module must provide a catalog of every item whose behavior differs from the legacy implementation (suspected defect fixes, newly added controls, default value changes), listing for each item the legacy behavior, the new behavior, the consumer impact, and the test locking it in.
- Basis: Suspected defects and non-functioning controls in the existing implementation are not compatibility targets (`scope.md` Section 5.1, 5.4). Fixing them changes behavior, and some consumers have workarounds for those defects (`[R4-C05]`, `[R4-C63]`, `[R4-C75]`). The draft catalog is Appendix B.
- Level: Mandatory
- Verification: Inspection. Pass if every row in Appendix B has all four columns populated and its test column points to an actual test ID. Check that it is updated on every release.
- Related: GAP-MIG-09

**REQ-MIG-08** For every release, the new module must publish a known-defects list (identifier, affected versions, severity, workaround, fixed-in version) as a release artifact.
- Basis: `pacs_system` pins this module via a SOUP version registry (IEC 62304 §8.1.2 note) (`[R4-C104]`) and tracks provider defects under its own ID (`SOUP-006`) (`[R4-C05]`). The provider's `SECURITY.md` has no defect list (`[R2-C95]`). New work. Because the fields must match the consumer's procedure, `ASM-27` must be verified (needs verification).
- Level: Mandatory
- Kind: Process Requirement
- Verification: Inspection. Pass if the release artifacts include the list with all five fields present. Fail if any public issue classified as a defect is missing from the list.
- Related: GAP-MIG-04, `ASM-27`, `scope.md` D6

**REQ-MIG-09** The new module must maintain its changelog in a single file, classify each release entry as breaking or non-breaking, and link every entry to its corresponding code change or test.
- Basis: Currently two files must be kept in sync (`[R2-C103]`), and changelog entries describe features absent from the code (`[R2-C82]`, `[R2-C88]`, `[R2-C98]`). Breaking changes landed unannounced, forcing consumers to pin (`[R4-C31]`).
- Level: Mandatory
- Kind: Process Requirement
- Verification: Inspection. Before each release, verify that every changelog entry links to a commit or test ID. Fail if even 1 entry lacks a link.
- Related: GAP-MIG-04, GAP-MIG-05

**REQ-MIG-10** Any release containing a change judged "Breaking" under Section 2.0 must increment the major version number.
- Basis: Judgment. Unpinned consumers immediately pull default-branch changes (`[R4-C105]`), and breaking changes previously landed without notice (`[R4-C31]`). Version numbers must signal breakage so consumers can set pin ranges.
- Level: Mandatory
- Verification: Analysis. Check public header diffs and the behavioral-change list (`REQ-MIG-07`) between releases against the Section 2.0 table. Fail if a breaking change is present without a major version bump.
- Related: GAP-MIG-05, GAP-MIG-06

**REQ-MIG-11** Before removing any public name, the new module should ship at least one minor release containing both a `[[deprecated]]` annotation naming the replacement and a changelog entry.
- Basis: APIs documented as slated for deprecation lacked annotations (`[R2-C98]`). Because `pacs_system` disables `-Wdeprecated-declarations` (`[R4-C45]`), annotations alone do not reach it; hence a changelog entry is also required. "One minor release" is provisional (to be finalized when setting the parallel-operation window).
- Level: Recommended
- Verification: Inspection. Pass if every public name removed in a release had both the annotation and a changelog entry in the preceding release.
- Related: GAP-MIG-05

**REQ-MIG-12** During the migration period, no change that breaks public headers or public behavior may be committed to the default branch of the legacy `network_system` repository.
- Basis: `common_game_server` and `pacs_bridge` consume the latest default branch of the legacy repository (`[R4-C25]`, `[R4-C28]`, `[R4-C105]`). D1 specifies leaving the legacy repository intact until migration completes. Whether security fixes may be merged is Decision 4.11.
- Level: Mandatory
- Kind: Process Requirement
- Verification: Inspection. List all commits touching `include/` on the legacy repository's default branch during the migration period. Fail if any change falls outside the categories permitted by Decision 4.11.
- Related: GAP-MIG-06, Decision 4.11

**REQ-MIG-13** The new module should emit immutable tags for each release, and the default branch fetched by consumers should match the latest release.
- Basis: Unpinned consumers fetch the default branch (`[R4-C105]`), whereas pinned consumers pin by SHA or tag (`[R4-C104]`). Judgment: if consumers carry the same habit to the new module, an in-development default branch will repeat the same breakage.
- Level: Recommended
- Kind: Process Requirement
- Verification: Inspection. Pass if tag protection is enabled and the default branch HEAD matches the latest release tag.
- Related: GAP-MIG-06

**REQ-MIG-14** Any change modifying public headers must pass compilation of the consumer usage corpus (`REQ-API-01`) against the new headers before merging, and impact analysis must not stop at name search.
- Basis: Call sites using `auto` evade name search (`[R4-C45]`). The survey's compile verdicts were inferences without builds (`[R4-C39]`). Registry e2e does not include headers and thus misses API changes (`[R4-C89]`). Without this check, `REQ-API-01` and `REQ-API-02` cannot be enforced.
- Level: Mandatory
- Verification: Inspection. Verify that the corpus compilation job is a required status check on PRs modifying public headers. Fail if it is not required or if any PR merged with it failing.
- Related: GAP-MIG-08

**REQ-MIG-15** The new module should maintain a job that attempts to build the pinned commits of all 7 code consumers against the new module and record the results in a table on every release.
- Basis: The corpus captures only call patterns found by the survey; real repositories may contain usages the survey missed (`auto` in `[R4-C45]`, `ASM-20`). Modifying consumer repositories is out of scope, so results are recorded as "Builds / N sites to fix."
- Level: Recommended
- Kind: Process Requirement
- Verification: Demonstration. Pass if release artifacts contain a table listing the build outcome and number of failure sites for each of the 7 code consumers in Appendix A.
- Related: GAP-MIG-08

**REQ-MIG-16** On every release, the new module should publish per-platform test execution results and sanitizer execution results as verification evidence.
- Basis: Consumers managing the module as SOUP report missing verification evidence (`[R4-C50]`, `[R4-C90]`). Legacy CI does not run tests on Windows and allows sanitizer failures (`[R2-C67]`, `[R2-C68]`). Format and generation of evidence are defined in `testability-build.md`.
- Level: Recommended
- Kind: Process Requirement
- Verification: Inspection. Pass if release artifacts include per-platform test results and sanitizer results with 0 failures, or with every failure linked to an entry in the known-defects list (`REQ-MIG-08`).
- Related: GAP-MIG-10, `scope.md` D6

**REQ-MIG-17** Before halting updates to or archiving the legacy `network_system` repository, it must be recorded that each of the 7 code consumers in Appendix A either builds against the new module or has removed its `network_system` dependency.
- Basis: There are 7 code consumers (`[R4-C32]`, `[R4-C100]`). Three of them fail configuration without `network_system` (`[R4-C01]`, `[R4-C12]`, `[R4-C20]`). Unpinned consumers immediately receive legacy repository changes (`[R4-C105]`).
- Level: Mandatory
- Kind: Process Requirement
- Verification: Inspection. Pass if the retirement decision record contains, for every consumer, either a commit SHA building against the new module or a commit SHA removing the dependency. Do not retire if any entry is blank.
- Related: GAP-MIG-06, GAP-MIG-07, Decision 4.11, `ASM-28`

### 2.7 Summary by Level

| Area | Mandatory | Recommended | Optional | Total |
|------|----------:|------------:|---------:|------:|
| `API` | 29 | 7 | 1 | 37 |
| `MIG` | 12 | 5 | 0 | 17 |
| Total | 41 | 12 | 1 | 54 |

Recommended: `REQ-API-05`, `08`, `13`, `20`, `29`, `32`, `36`, `REQ-MIG-04`, `11`, `13`, `15`, `16`. Optional: `REQ-API-09`.

## 3. Assumptions

Verification tasks are added as `WBS` items in `plan/execution/wbs.md`; IDs are assigned in that document.

| ID | Assumption | Impact if False | Verification Task |
|----|------------|-----------------|-------------------|
| ASM-20 | There are no code consumers of `network_system` outside the 12 repositories surveyed in R4, nor are there downstream consumers of consumers (such as users of the header-only `monitoring_system` exporter or of `pacs_system`'s `network_system::session` alias) | Consumers using layers marked "Out of compatibility scope" in Section 2.0 will break. Appendix A and the usage corpus will be incomplete | Search all organization repositories and dependent ports in the vcpkg registry for `kcenon/network` includes. Search repositories consuming `pacs_system` and `monitoring_system` for the alias and exporter |
| ASM-21 | Using 784f226 as the source-compatibility baseline matches the interfaces and contracts used by pinned consumers (`093691d9`, `52d4947e`, `1876675d`, `c1f2c750e7f9`, `47cf3192`) | Consumers actually compile against pinned SHAs. If they differ from 784f226, `REQ-API-01` protects the wrong baseline. Editions with different `create_*` return types are already mixed (`[R4-C39]`) | Fetch all five pinned SHAs and diff their `interfaces/` and `facade/` headers against 784f226. Verify the purpose of both SHAs in `pacs_system`'s `dependency-manifest.json` |
| ASM-22 | Consumers do not compare callback `std::error_code` values against specific numeric values or categories (asio error constants), using only `message()` or boolean truthiness | Removing asio changes error categories and values, so branches doing equality comparisons would silently take the wrong path | Search the error-callback bodies of all 7 consumers for `==`, `category()`, `value()`, and `std::errc` comparisons |
| ASM-23 | Consumers inspect the return value of `send` | Legacy `send` always returned success (`[R2-C18]`, `[R2-C88]`). Consumers discarding the return value will miss rejections under `REQ-API-19` and lose data; dropping a mid-frame chunk corrupts peer framing | Audit every `send` and `send_packet` call site across all 7 consumers for return-value handling. Record sites that discard it per repository in the impact column of Appendix B-1. Also check whether the 7 consumers treat warnings as errors (`-Werror`, `/WX`), as adding `[[nodiscard]]` to the compatibility interface depends on this (ADR-044 item 3, `PV-44`) |
| ASM-24 | (1) Calling `start(host, port)` again on an already-started TCP client (784f226's `tcp_facade::create_client` starts during creation) succeeds without error. (2) Calling `start` again on a client whose peer disconnected and delivered a close notification, without calling `stop`, starts a new connection in 784f226. (2) was added from second-pass review finding V2-A-01. `messaging_system`'s WebSocket reconnect (`[R4-C66]`) calls `start` again on the same client from another thread after a delay following the close notification, without calling `stop` (`[R4-C108]`). That usage is a verified fact; what remains an assumption is how 784f226 responds to that call. The new module's rule (`start` on a finished client starts a new connection) is set by ADR-042 rev 1 and holds regardless of this assumption. This assumption asks only about 784f226's behavior | `pacs_system` and `pacs_bridge` call `start` separately after creation (`[R4-C65]`). If that fails in 784f226, that path is already failing today and the rationale for Decision 4.3 changes. If (2) is false (784f226 returns something else on a disconnected client), the new module's rule differs from legacy behavior, so legacy behavior must be recorded in Appendix C-04 and announced as a behavioral change. Reconnect in the new module is still guaranteed by ADR-042 rev 1 | `PV-43`: Read the repeated-call paths of `startable_base` and `messaging_client::start_client` in 784f226 and verify return values by test. Include calling `start` again after disconnect (from another thread) in the same test. The consumer reconnect path is registered as `[R4-C108]` and removed from verification scope |
| ASM-25 | Consumers do not depend on receive chunk size or boundaries (up to 4096 bytes per read, `[R2-C34]`) | Within the inspected scope of `common_game_server`, no accumulation buffer for partial frames across chunks was visible (`[R4-C69]`). If chunk sizes change in the new module, messages could be lost | Inspect all of `game_network_manager.cpp` for an accumulation buffer. If none exists, record it in the impact column of Appendix B-11 and notify the consumer. Test: run the consumer parser against a peer sending 1 byte at a time |
| ASM-26 | The `secure_session` branch in `pacs_system` is never executed | `pacs_system` does not construct concrete sessions (`[R4-C96]`), and the TCP facade rejects TLS (`[R4-C72]`). Yet `dicom_session` also accepts `secure_session` (`[R4-C80]`). If this branch is actually exercised, the TLS session type also falls under `REQ-API-06` | Trace any path in `pacs_system` that creates or passes a `secure_session` |
| ASM-27 | The five fields in `REQ-MIG-08` are sufficient for the known-defects list accepted by `pacs_system`'s SOUP procedure | If fields are missing, the consumer must reformat the list and it may fail regulatory checks | Read `pacs_system`'s SOUP registry documentation and the format under `validation/`. Obtain the user's decision on D6 |
| ASM-28 | Migration work inside consumer repositories is owned by each repository's maintainer; this project delivers only the new module and guides | If nobody migrates consumers, the retirement condition in `REQ-MIG-17` is never met and both editions must be maintained indefinitely | Confirm ownership and migration order for consumers with the user |
| ASM-29 | `messaging_system`'s `unified_find_dependency` fallback (`GIT_TAG main`) is not used in real builds | If used, `messaging_system` also becomes an unpinned consumer within `REQ-MIG-12`'s blast radius | Check `messaging_system` CI configuration and build logs to see whether the FetchContent path runs (`[R4-C105]` noted this was unverified) |
| ASM-30 | No deployment enables the default-OFF paths (`monitoring_system` HTTP/UDP adapters, `file_trans_system` QUIC) | If any deployment enables them, `http_client`, `udp_client`, and QUIC classes require support and the protocol order in `scope.md` D2 changes | Confirm with each repository owner and search CI and packaging configs for those options being enabled. If the HTTP path is used, also check `PV-51` (whether legacy `http_client::get/post` blocked and what consumers expect, Appendix C-33) |
| ASM-31 | Consumers do not drop the last handle to a legacy-form component (a facade object created without a runtime) from inside its own callback, have no self-cycle (a component's callback strongly capturing its own component), and have no mutual cycle where two legacy-form components hold each other's handles in callbacks. Added 2026-12-06; expanded same day to include mutual cycles | Consumers with such code will terminate after diagnostics in the new module (self-release is F1, ADR-041 item 3, Appendix C-08; mutual cycle is F3, ADR-009 3-10). The judgment in ADR-041 item 4 that process termination is acceptable breaks down. Either the guide must move those consumers to the runtime-taking form, or additional support must be requested from core design | `PV-41`: Search all 7 consumers for component release inside callbacks (`reset()`, member reassignment, container erasure) and callbacks capturing `shared_from_this()` or a component `shared_ptr`. Also search for two legacy-form components capturing each other's `shared_ptr` in callbacks |
| ASM-32 | Consumers do not forward-declare types in `kcenon::network` before including the actual headers. Added 2026-12-06 | Because the new module uses an inline namespace (ADR-045 item 1), a forward declaration preceding the real header causes an ambiguity compile error (Appendix C-13). If that line sits in an unmodifiable location (a consumer's public header included by its own downstream consumers), the inline-namespace decision must be revisited. Counterexample candidate: the R4 Section 2.7 table notes that `gateway_server.h:64-67` in `database_server` forward-declares `i_session` and `i_protocol_server`; that table row has no claim ID so it was not used as evidence | `PV-45`: Search the pinned commits of all 7 consumers for forward declarations and specializations inside `namespace kcenon::network` or `namespace kcenon { namespace network`. Inspect the `database_server` lines above first |
| ASM-33 | `common_system` accepts five new constants in the `-600` range of its error-code table (`send_queue_full`, `wait_in_callback_context`, `execution_environment_shut_down`, `operation_not_supported`, `secure_transport_unavailable`). The fifth targets three cases: key-logging environment, OpenSSL version mismatch, and failure initializing OpenSSL's own RNG (during TLS context creation). Core `crypto_random` failure maps to `internal_error` (`-99`) regardless of path, not this constant (ADR-048 item 1 rev 3). The change request to `common_system` must use this exact description. Added 2026-12-06; revised same day from four to five | It would be impossible to emit the distinct errors required by `REQ-API-19`, `REQ-API-33`, and `REQ-API-14` while satisfying `REQ-API-13` (named common constants only). The initial release cannot ship (ADR-048 item 2) | Submit a change request to `common_system` and confirm acceptance. Record the accepted commit SHA in the baseline |
| ASM-34 | Legacy UDP transport adds no custom framing (header, prefix, compression marker) to datagrams—or consumers do not mix legacy and new modules over UDP. Added 2026-12-06 | The survey established only that plaintext TCP adds nothing (the wire-compatibility basis of `REQ-API-21`) and did not inspect the UDP send path. If the legacy module adds framing and consumers mix editions as services migrate at different times, peers will misparse datagrams, requiring a new requirement that the compatibility layer use the legacy UDP wire format. Consumers using UDP are `common_game_server` (facade UDP, `[R4-C65]`) and `monitoring_system` (OFF by default, `[R4-C41]`) | (1) Read the `udp_client` and `udp_server` send paths in 784f226 to check whether any bytes are added to datagrams. (2) Add a UDP row to `TST-IOP-02` exchanging datagrams between legacy and new modules. (3) Confirm with each repository owner whether services in a single deployment can migrate at different times (mixing legacy and new modules on the wire) alongside `ASM-28` |
| ASM-35 | The legacy implementation (784f226) either did not accept non-positive HTTP client `timeout`, non-positive connection-pool `pool_size`, or negative pool `acquire_timeout`, or no consumer configuration passes such values. Added 2026-12-06 | The survey records only default values for these fields (`[R2-C20]`, `[R2-C44]`). If the legacy implementation accepted them and a consumer passes them, creation will fail with `invalid_argument` in the new module (Appendix C-34). If `0` historically meant "off" or "unlimited", ADR-050 item 4 requires translating it to a named disable value rather than a creation error, so the design must be revisited | (1) Read `http_client` config handling and the `connection_pool` constructor (`src/core/connection_pool.cpp`) in 784f226 to check validation and semantics of all three values. (2) Search configurations across all 7 consumers (especially `file_trans_system` and `monitoring_system` for HTTP client, and any pool users) for values passed to these three fields |

`ASM-36`–`ASM-39` are left unassigned.

## 4. Decisions Handed Off to the Design Phase

Items marked "Hard to reverse" fall under `meta/plan-conventions.md` Section 6.4. Pre-confirmation verifications are listed alongside each item.

### 4.1 Source-Compatibility Baseline — Hard to reverse

- Options: (a) Public headers of 784f226. (b) Common subset across the SHAs pinned by consumers. (c) Use the actual compilable consumer code (corpus) itself as the baseline without tying to a single header revision.
- Constraining requirements: `REQ-API-01`, `REQ-API-02`, `REQ-MIG-14`.
- Relevant facts: Facade usage in three consumers is inferred not to match 784f226 (`[R4-C39]`). Pinned SHA contents were not opened (`ASM-21`).
- Verification before confirmation: Header diff under `ASM-21` and corpus compilation.

### 4.2 Return Type of Facade Creation Functions — Hard to reverse

- Options: (a) Keep `Result<shared_ptr<i_protocol_*>>`. (b) Revert to returning `shared_ptr` and report failure via another mechanism. (c) Provide both (under different names).
- Constraining requirements: `REQ-API-02`, `REQ-API-10` (no exceptions), `REQ-API-11`, `REQ-MIG-06`.
- Relevant facts: 784f226 uses (a) for all 5 facades (`[R2-C19]`, `[R4-C38]`). Three consumers use `shared_ptr` directly (`[R4-C39]`). `pacs_system`'s shim accepts both forms (`[R4-C40]`). Whichever option is chosen, some consumers must update once.
- Verification before confirmation: Compile the corpus under both options and count lines requiring edits.

### 4.3 Start-Timing Rule

- Options: (a) No facade `create_*` starts automatically; all start via `start`. (b) Keep per-facade differences like 784f226 and lock them in documentation. (c) Clients start on creation; servers start on `start`.
- Constraining requirements: `REQ-API-30`, `REQ-API-25` (callback registration before connection callback), `REQ-API-02`.
- Relevant facts: `common_game_server` relies on auto-start, omits `start`, and compensates with `is_connected()` because the connection notification can arrive before callbacks are attached (`[R4-C65]`). `pacs_system` and `pacs_bridge` call `start` (`[R4-C65]`). Current behavior of repeated `start` is `ASM-24`.
- Judgment note: (a) eliminates events arriving before callback registration but breaks `common_game_server`'s code (a behavioral change under Section 2.0 that must be listed in Appendix B).

### 4.4 Per-Session Callback Mechanism and Concrete Session Types — Hard to reverse

- Options: (a) Add virtual setters with default implementations to `i_session`. (b) Introduce a separate public interface for session events. (c) Keep the concrete `messaging_session` name and castability. Both (a) and (b) can be combined with (c).
- Constraining requirements: `REQ-API-03` (no pure virtuals), `REQ-API-06` (if name retained, dynamic type must match), `REQ-API-07`, `REQ-API-25`.
- Relevant facts: `[R4-C96]`, `[R4-C80]`, `[R2-C08]`. Server sessions for other protocols such as WebSocket already use different internal types (`[R2-C12]`).
- Verification before confirmation: Use test code modeled on `pacs_system`'s `route_session_events` to measure lines to change and `REQ-API-25` compliance for each option.

### 4.5 Behavior on Send Saturation

- Options: (a) Immediate error. (b) Block up to a timeout, then error. (c) Caller-selectable setting.
- Constraining requirements: `REQ-API-19` (return error if not accepted, distinct from closed), `REQ-API-17` (acceptance semantics), `REQ-API-23` and `REQ-API-27` (judgment: blocking on a callback thread can stall draining of that very connection).
- Relevant facts: Headers permit both (`[R2-C115]`). Limit units and values are set in `runtime.md`.
- Core design outcome (2026-12-06): Because `send` never blocks, only (a) remains (ADR-006 Outcome 1, `runtime-architecture.md` Section 15.2 item 2). Selection of the error constant is left to the API compatibility design.

### 4.6 Names, Header Paths, Namespaces, and Packages — Hard to reverse

- Options: (a) Keep legacy header paths and namespace, differentiating only the ABI name (e.g. an inline namespace such as `inline namespace abi`). (b) Use new header paths and namespace, providing thin compatibility headers exporting legacy names. (c) Completely new names only.
- Constraining requirements: `REQ-API-01` (compile without source edits), `REQ-MIG-01` (coexistence in one executable), and `REQ-MIG-02` (distinguishing found packages) pull against each other. `REQ-API-08`.
- Relevant facts: Target/package names are already split five ways (`[R4-C42]`, `[R4-C88]`). Coexistence paths are in GAP-MIG-07.
- Verification before confirmation: Run the `REQ-MIG-01` link test with prototypes of each option. For options reusing header paths, also test which headers get picked up when both editions appear on the include path of a consumer (`pacs_bridge` non-standalone build).

### 4.7 Handling Consumers Using Concrete Classes and Auxiliary APIs

- Options: (a) Provide only a migration guide. (b) Provide thin compatibility adapters exposing only the methods used by consumers on `messaging_server`, `messaging_client`, `secure_messaging_client`, and `http_client`. (c) Provide those adapters marked as deprecated. Whether to retain `integration::thread_pool_interface` (exposed in `file_trans_system`'s public headers, `[R4-C97]`) is also decided here.
- Constraining requirements: `REQ-MIG-06`, `REQ-MIG-11`, `scope.md` D5.
- Relevant facts: Concrete-class dependencies reside in `file_trans_system` (14 touching files) and `pacs_bridge` (3 files) (`[R4-C97]`, `[R4-C98]`, `[R4-C100]`). `monitoring_system`'s usage is OFF by default and already mismatched (`[R4-C41]`).

### 4.8 Entry Point for Adopting External Sockets

- Options: (a) Provide an entry point accepting an OS handle. (b) Do not provide it and guide `pacs_bridge` to migrate to the server facade or its BSD path.
- Constraining requirements: `REQ-API-09` (Optional), `REQ-MIG-06`.
- Relevant facts: `[R4-C48]`, `[R4-C60]`. Handle ownership and platform-specific handle types must be reviewed alongside the runtime design.

### 4.9 Send-Completion Notification

- Options: (a) Omit. (b) Add via a new callback. (c) Add a new send function (returning a completion future or taking a callback argument).
- Constraining requirements: `REQ-API-20`, `REQ-API-17`.
- Relevant facts: Because consumers cannot observe completion, they delay closing by 500ms or more (`[R4-C63]`). New work.

### 4.10 Installation Strategy for Private Headers

- Options: (a) Do not install them (hide from public headers via PIMPL, etc.). (b) Install under a separate path such as `detail/` marked as carrying no compatibility guarantee.
- Constraining requirements: `REQ-API-04`, `REQ-API-05`, `REQ-MIG-05`.
- Relevant facts: `[R2-C03]`, `[R4-C37]`, `[R4-C87]`. `pacs_bridge` includes `detail/` directly (`[R2-C32]`).

### 4.11 Parallel-Operation Window and Legacy Repository Maintenance Scope

- Options: For duration, (a) until all 7 consumers migrate, or (b) a fixed number of releases or calendar period. For the legacy repository, (a) accept no changes at all, or (b) accept security fixes only.
- Constraining requirements: `REQ-MIG-12`, `REQ-MIG-17`, `REQ-MIG-11`.
- Relevant facts: Unpinned consumers immediately receive legacy repository changes (`[R4-C105]`). Pinned consumers coexist with legacy pinned copies for a long time (`[R4-C104]`).
- Resolution (`plan/execution/migration.md` Section 10, 2026-12-06 response): Duration is governed not by calendar dates but by the exit criteria in Section 10.1 (migration records for all 7 consumers, conclusions of J-1 and J-3, notice period after end-of-support announcement, and the last consumer passing Stage 4). Permitted change categories on the legacy repository are listed in Section 10.2. For security fixes, among options (a)–(d) in Section 10.3, option (d) is recommended (only memory-safety fixes that do not alter behavior go to the default branch; policy changes are not backported and instead accelerate the affected consumer's migration), awaiting user decision.

### 4.12 Runtime and Execution Environment Used by Legacy-Form Constructors

- Options: Legacy facades and constructors that do not take a runtime (a) create a runtime per component, (b) use the default runtime of a user-held context object, or (c) use a default runtime whose lifetime is controlled by explicit init/shutdown calls.
- Constraining requirements: `REQ-API-01`, `REQ-API-02` (source compatibility), `REQ-API-34` (runtime injection), `REQ-API-36`, `REQ-RT-20`, `REQ-TST-07` (no static default runtime).
- Related constraints: `runtime-architecture.md` Section 15.2 item 7 (a)–(e). Under (a), thread count scales with component count, which must be documented publicly.
- Added 2026-12-06. Decided by the API compatibility design (ADR-040 onward).

## 5. Handoffs to Other Domain Documents and Open Questions

### 5.1 `runtime.md` (`RT`, `IO`, `TMR`, `BUF`)

| Requirement in This Document | Handed-Off Content |
|------------------------------|--------------------|
| `REQ-API-15`, `16` | Per-connection write queue and single-in-flight-write mechanism for both plaintext and TLS paths. Legacy implementations differ in serialization mechanism per socket wrapper (`[R1-C152]`, `[R1-C153]`) |
| `REQ-API-19` | Send-limit unit (byte-based) and default value; receive-queue limit (legacy stops the session at 2,000 queued messages, `[R2-C18]`, `[R1-C151]`) |
| `REQ-API-18` | Path to surface write failures to error/close callbacks |
| `REQ-API-23`, `24` | Executor invoking callbacks, per-connection serial execution, event ordering |
| `REQ-API-26`, `27`, `28` | Shutdown procedure, avoiding self-wait on in-callback stop, session-handle lifetime. Whether to retain legacy "intentional leaks" (`[R1-C98]`, `[R2-C53]`) |
| Open question (closed) | What happens when a user callback throws an exception. Decided in ADR-009 item 5 and received back as `REQ-API-31` and `REQ-API-32` on 2026-12-06 |

### 5.2 `tls-protocol-security.md` (`TLS`, `PRT`, `SEC`)

- Facade-level TLS: The TCP facade currently rejects `use_ssl`, yet consumers pass TLS settings (`[R4-C71]`, `[R4-C72]`) and `pacs_system` maintains its own asio TLS server (`[R4-C73]`, `[R4-C51]`). If the new module provides TLS on the facade, `pacs_system`'s `tls_server` becomes unnecessary; if not, `REQ-API-03` continues to support that custom implementation.
- Specific requirements for security configuration fields under `REQ-API-14` (verification defaults, hostname verification, minimum TLS version).
- New-behavior definitions for the security rows of Appendix B (B-5–B-9, B-12, B-13).
- Security defect fixes are behavioral changes; please add them to the `REQ-MIG-07` catalog.
- TLS wire compatibility (added 2026-12-06): During migration, the new module may connect with legacy-module TLS peers. Legacy unified clients read as TLS 1.2-only while servers read as TLS 1.3-only (suspected, `[R2-C75]`). Please have the TLS document specify whether the new module's version policy interoperates with legacy peers and verify via the TLS row of `TST-IOP-02`.

### 5.3 `testability-build.md` (`TST`, `BLD`, `OBS`)

- Placing the consumer usage corpus compilation job (`REQ-API-01`, `REQ-MIG-14`) and the pinned consumer build job (`REQ-MIG-15`) in CI.
- Version consistency check (`REQ-MIG-03`), version macros (`REQ-MIG-04`), package identification (`REQ-MIG-02`), installed-package self-containment test (`REQ-MIG-05`), and coexistence link test (`REQ-MIG-01`).
- Format of release verification evidence (`REQ-MIG-16`) and generation of the known-defects list (`REQ-MIG-08`).
- Sanitizer conditions for Section 2.5 tests (running TSan, ASan, and LSan with no suppression files).

### 5.4 Open Questions (User Decisions)

1. Does "adapters" in D5 include concrete-class compatibility adapters (Option (b) of Decision 4.7)?
2. D6: Should the known-defects list and verification evidence be mandatory deliverables? (`REQ-MIG-08` is currently Mandatory; if D6 changes, downgrade to Recommended.)
3. Ownership and migration sequence for consumer repositories (`ASM-28`).
4. Whether to merge security fixes into the legacy repository during the migration window (Decision 4.11).

## Appendix A. Per-Consumer Dependency Table

"Touching files" follows the definition in R4 Section 1.3 (`[R4-C100]`). "Dependency type" is classified into Interface (public interfaces and facades only), Concrete (depends on concrete classes), asio (exchanges asio types), and Build (build-only dependency).

| Repository | Dependency Type | Touching Files | Pinning Method | Work Needed for Migration |
|------------|-----------------|---------------:|----------------|---------------------------|
| `pacs_system` (mandatory dependency, `[R4-C01]`, `[R4-C02]`) | Interface + Concrete (`dynamic_pointer_cast<messaging_session>`, `[R4-C96]`) + asio (implements `i_protocol_server` & `i_session` using its own asio, `[R4-C51]`) | 12 | SHA `093691d9` + write-serialization patch, SOUP version registry (`[R4-C04]`, `[R4-C104]`) | Move session callback path to public API (`REQ-API-07`, Decision 4.4). Decide whether to keep `factory_result` shim (Decision 4.2). Retaining `tls_server` relies on `REQ-API-03`; if facade TLS is provided, it can be replaced. Write-serialization patch (`SOUP-006`) becomes unnecessary via `REQ-API-15` (Appendix B-2). Remove `internal_include` path (`[R4-C06]`). Shutdown-order workaround and 50ms wait become unnecessary via `REQ-API-26`, `28`. Update SOUP registry (`REQ-MIG-08`) |
| `messaging_system` (optional, default ON, `[R4-C07]`) | Interface (facade, `i_protocol_client`, observer, `[R4-C99]`) | 4 | Unpinned; `find_package` first, fallback defaults to `main` (`[R4-C105]`, `ASM-29`) | Update `create_client` return handling (`[R4-C39]`, Decision 4.2). Remove direct asio link and `src/` include workaround (`[R4-C10]`, `[R4-C11]`). Reconnect loop can remain as-is (`[R4-C66]`) |
| `file_trans_system` (mandatory, forced ON, `[R4-C12]`) | Concrete (`messaging_server`, `messaging_client`, `messaging_session`, QUIC, `http_client`, `thread_pool_interface`, `[R4-C97]`) | 14 | SHA `52d4947e` (`[R4-C14]`), reason unverified (`[R4-C104]`) | Replace concrete classes with interfaces or compatibility adapters (Decision 4.7). Clean up exposure in 2 public headers (`[R4-C97]`). Replace sibling-directory and library-file search with `find_package` (`[R4-C13]`, `REQ-MIG-05`). Clean up `KCENON_WITH_COMMON_SYSTEM` ABI define (`[R4-C16]`, `REQ-API-11`). Test-side asio remains independent of provider (`[R4-C54]`) |
| `monitoring_system` (optional, default OFF, `[R4-C18]`) | Concrete (legacy namespaces `network_system::core::http_client`, `network_system::udp::udp_client`, `[R4-C41]`) | 3 | Not in survey | Already incompatible with 784f226 (`[R4-C41]`). If `ASM-30` holds, can be excluded from migration scope. Header-only, so downstream consumers receive its headers (`ASM-20`) |
| `pacs_bridge` (non-standalone builds only, `[R4-C27]`) | Concrete (`messaging_client`, `secure_messaging_client`, `[R4-C98]`) + asio (passes asio socket to session constructor, `[R4-C48]`) | 3 | No direct declaration; CI fetches default-branch HEAD (`[R4-C28]`, `[R4-C105]`) | Move socket-handoff path to entry point (`REQ-API-09`), server facade, or BSD path (`[R4-C60]`). Replace concrete clients with interfaces or adapters (Decision 4.7). Directly exposed to legacy default-branch changes (`REQ-MIG-12`) |
| `database_server` (mandatory, `[R4-C20]`) | Interface (facade, `i_protocol_server`, `i_session`, `[R4-C99]`) | 2 | SHA `1876675d` (`[R4-C22]`), reason unverified (`[R4-C104]`) | Update `create_server` return handling (`[R4-C39]`). Remove asio search and macros (`[R4-C23]`). Clean up `KCENON_WITH_COMMON_SYSTEM` (`[R4-C24]`). Replace direct `build/libs/*` linking with package target (`[R4-C21]`) |
| `common_game_server` (mandatory, `[R4-C25]`) | Interface (TCP/UDP/WebSocket facades, interfaces, observer, `[R4-C99]`); tests, examples, and benchmarks also use facades directly (`[R4-C82]`) | 4 | Unpinned (`GIT_TAG main`, `[R4-C25]`, `[R4-C105]`) | Update `create_*` return handling (`[R4-C39]`). Address auto-start assumption (`[R4-C65]`, Decision 4.3). Address chunk-boundary assumption (`ASM-25`). Adopting pinning after migrating to the new module is up to the consumer (`REQ-MIG-13`) |
| `dicom_viewer` | Build (links library file `NetworkSystem` built by `pacs_system`, `[R4-C30]`, `[R4-C94]`) | 0 (0 source includes, `[R4-C33]`) | Pinned in CI to `c1f2c750e7f9` with documented reason (`[R4-C31]`) | `find_library` fails if the library filename changes. Align name after `pacs_system` migrates (Decision 4.6) |
| `vcpkg-registry` | Port definition (`[R4-C83]`–`[R4-C89]`) | - | Tag `v${VERSION}` + SHA512 (`[R4-C85]`) | New port name and version (`REQ-MIG-03`). Remove manual header copying (`[R4-C87]`, `REQ-MIG-05`). Add header includes to e2e verification (`[R4-C89]`). Update dependent ports `monitoring` and `pacs` |
| `database_system`, `logger_system`, `container_system` | None (`[R4-C91]`–`[R4-C93]`) | 0 | - | No code changes. Legacy examples in documentation are outside this project |

The 7 code consumers are `pacs_system`, `messaging_system`, `file_trans_system`, `monitoring_system`, `pacs_bridge`, `database_server`, and `common_game_server` (`[R4-C32]`). By dependency type, 3 are interface-only (`messaging_system`, `database_server`, `common_game_server`, `[R4-C99]`), 4 depend on concrete classes (`pacs_system`, `file_trans_system`, `pacs_bridge`, `monitoring_system`), and 2 exchange asio types (`pacs_bridge`, `pacs_system`) (`[R4-C53]`).

### A.1 Summary of Migration Requirements by Dependency Type

| Type | What the New Module Provides | Requirements |
|------|------------------------------|--------------|
| Interface-only | Source compatibility, preserved facade fields, guidance on return-type decision | `REQ-API-01`, `02`, `REQ-MIG-06` |
| Concrete classes | Public mechanism for per-session callbacks, concrete-name rules, mapping table or adapters | `REQ-API-06`, `07`, `REQ-MIG-06`, Decision 4.7 |
| asio types | Entry point without asio (optional), interfaces that do not break consumer implementations | `REQ-API-03`, `09`, Decision 4.8 |
| Build-only | Distinguishable packages and names, self-contained installed package | `REQ-MIG-02`, `03`, `05`, Decision 4.6 |

## Appendix B. Candidate Behavioral Changes for the Migration Guide

Draft of `REQ-MIG-07`. Rows marked "(suspected)" in "Legacy Behavior" are static inferences not confirmed at runtime. "New Behavior" reflects the outcome of following this document's requirements or points to the owning domain document. The test column is filled in by the test plan. Rows starting with `C-` were added by the API compatibility design (`api-compatibility.md` Section 11). "Detection Method" takes one of four values: Compile error, Warning, Runtime error, or **Silent** (unobservable at compile time or via errors). Rows marked **Silent** (in bold) allow consumer code to keep running while producing different outcomes, so each consumer must review them prior to migration (`api-compatibility.md` Section 11.2).

| ID | Item | Legacy Behavior | New Behavior | Consumer Impact | Detection Method |
|----|------|-----------------|--------------|-----------------|------------------|
| B-1 | Send limit | Queues without bound; `send` always succeeds (suspected, `[R2-C88]`, `[R1-C161]`) | Never blocks; returns an error immediately when over the limit (`REQ-API-19`, `runtime-architecture.md` Section 15.2 item 2). Header wording "May block if send queue is full" is not followed | Consumers discarding the return value lose data (`ASM-23`). Consumers expecting saturation to wait must retry themselves | Runtime error |
| B-2 | Overlapping writes | Starts a write on every call without a queue (suspected, `[R2-C88]`); fixed by consumer patch (`[R4-C05]`) | Per-connection serialization (`REQ-API-15`, `16`) | `pacs_system`'s `SOUP-006` patch becomes unnecessary, providing grounds to close that entry in the SOUP registry | **Silent** |
| B-3 | Write-failure notification | Silently discards completion errors (`[R2-C18]`) | Error or close callback (`REQ-API-18`) | Error callbacks are invoked more frequently than before | Runtime error |
| B-4 | TCP facade `timeout` | Validated only, never applied (`[R2-C21]`) | Applied or rejected (`REQ-API-14`) | Connection attempts that previously waited indefinitely may now time out | Runtime error |
| B-5 | TCP facade `use_ssl` | Rejected with `-6` error (`[R2-C21]`, `[R4-C72]`) | Defined by TLS document (Section 5.2) | When TLS is enabled, certificate paths and `verify_certificate=true` passed by consumers take effect for the first time (`[R4-C71]`), exposing invalid paths or mismatched certificates | Runtime error |
| B-6 | TLS client hostname verification | None (`[R2-C79]`) | Defined by TLS document | Connections fail if the certificate name does not match the target host; affects `pacs_bridge`'s `secure_messaging_client` (`[R4-C74]`) | Runtime error |
| B-7 | QUIC server certificate verification | No verification code; accepts any certificate (`[R2-C80]`) | Defined by TLS document. QUIC is pending judgment (J-3) and absent from the initial release (C-24); this change applies only if QUIC is added after J-3 | `file_trans_system`'s QUIC (default OFF, `ASM-30`) fails in environments using self-signed certificates | N/A (initial release); Runtime error after J-3 |
| B-8 | HTTPS, `wss://` | HTTPS rejected; `wss://` silently runs plaintext (`[R2-C81]`); `secure_ws_*` aliases plaintext classes (`[R2-C109]`) | Defined by TLS document | `messaging_system`'s HTTP `.use_ssl` (`[R4-C71]`) either works for the first time or continues to be rejected | Runtime error or Compile error |
| B-9 | TLS client `start` | Synchronous resolve/connect with no timeout and 10s handshake wait (`[R2-C17]`); stack-object reference after timeout (suspected, `[R2-C116]`) | Merged into B-22 (`api-compatibility.md` Section 11.1): never blocks and reports result via callback (`runtime-architecture.md` Section 15.2 item 11); handshake timeout expiration reports `handshake_timeout` in `network.tls` | Connection-wait logic in `pacs_bridge` (`[R4-C67]`) sees different timing and results. Code assuming the handshake finished when `start()` returns must wait for the connection callback | Compile error (`secure_messaging_client` removed, same as B-22) |
| B-10 | Server bind address | IPv4-only bind (including suspected, `[R2-C92]`, `[R1-C156]`) | Compatibility facade has no address field in server config (`[R2-C20]`), so it keeps binding IPv4 all interfaces (`0.0.0.0`) without widening to dual-stack. New API binds only to the given address (fixing ignored address in `[R2-C110]`). Whether `::` accepts IPv4 in the new API is owned by IO design (`api-compatibility.md` Section 11 rev 5, ADR-023 item 1) | No change on compatibility path. Consumers moving to the new API choose the bind address explicitly | N/A (compatibility path). Unclassified row: not a "silent change", retained only to preserve ID (`api-compatibility.md` Section 11.3) |
| B-11 | Receive chunk size | Up to 4096 bytes per read (`[R2-C34]`) | Not guaranteed (`REQ-API-21`) | Consumers relying on chunk boundaries lose messages (`ASM-25`) | **Silent** |
| B-12 | Idle connection cleanup | Configured only, not operational (`[R2-C91]`) | Defined by runtime/security documents | If enabled by default, long-quiet connections (such as DICOM associations) are disconnected | Runtime error |
| B-13 | TCP server connection count limit | None (`[R2-C49]`, `[R2-C89]`) | Defined by security document | Setting a default cap rejects connections above that cap | **Silent** |
| B-14 | Receive queue limit | Stops session at 2,000 queued messages (count-based, `[R2-C18]`, `[R1-C151]`) | Defined by runtime document | Conditions under which slow callbacks cause disconnection change | **Silent** |
| B-15 | `stop` inside a callback | Reads as waiting for its own thread to exit (suspected, `[R1-C155]`(b)) | Returns without deadlocking (`REQ-API-27`) | Consumers' dedicated close threads (`[R4-C63]`) become unnecessary (still work if left in place) | **Silent** |
| B-16 | Sessions and callbacks after `stop` | `stop` destroys the session's `io_context`, causing use-after-free (`[R4-C75]`, consumer report) | Defined results (`REQ-API-26`, `28`) | `pacs_system`'s shutdown-order workaround and 50ms wait (`[R4-C75]`, `[R4-C106]`) become unnecessary | **Silent** |
| B-17 | Intentional leaks during static destruction | Thread pools, `io_context`, etc. intentionally not freed (`[R1-C98]`, `[R2-C53]`) | Defined by runtime document | Switching to proper cleanup removes the need for consumer leak suppressions (`[R4-C50]`), but consumers using network objects during static destruction may surface issues | **Silent** |
| B-18 | Framing comment in session header | Claims "length-prefixed" (`[R4-C70]`) | Documents byte stream (`REQ-API-21`) | No behavioral change; comment fix only | **Silent** |
| B-19 | `Result` type | Changes type based on build macro (`[R2-C13]`) | Always `common::Result` (`REQ-API-11`) | Consumer ABI-alignment defines (`[R4-C16]`, `[R4-C24]`) become unnecessary | Compile error (only code using members of the standalone `Result`) |
| B-20 | Pending sends on `stop` | Cancels socket then closes on stop (`[R1-C107]`); no documented flush guarantee | Component `stop()` discards queued sends and aborts immediately (`runtime-architecture.md` Section 5.5, Section 15.2 item 10) | To guarantee final sends flush, call session `close()`, wait for the close notification, and then call `stop()`. TLS `close_notify` may also be omitted on `stop()` (Section 15.1 item 6) | **Silent** |
| B-21 | When callback setters take effect | `callback_adapter` docs say "set before starting" (`[R1-C104]` item 4) | Safe to call at any time; applies to events dispatched after the setter returns (`runtime-architecture.md` Section 15.2 item 5, `REQ-API-25`) | Runtime callback replacement (`[R4-C62]`) is guaranteed by contract. Events already dispatched just before the setter call may still reach the old callback | **Silent** |
| B-22 | Blocking during `start()` and connection initiation | Plaintext `start()` is async; `secure_messaging_client` blocks up to 10s (`[R2-C17]`) | None block (`runtime-architecture.md` Section 15.2 item 11, B-9) | Consumers relying on blocking start must move to the connection callback or a synchronous adapter (defined by design) | Compile error (`secure_messaging_client` removed) |
| B-23 | `stop()` and `wait_for_stop()` on internal threads | Header documents in-callback `stop()` as "blocks until shutdown is complete" (`[R1-C104]` item 3); implementation suspected of self-wait deadlock (`[R1-C155]`(b)) | Internal `stop()` starts shutdown and returns immediately; internal `wait_for_stop()` returns immediately and logs a warning; new `try_wait_for_stop()` returns a context error (`REQ-API-27`, `REQ-API-33`, `REQ-API-37`) | Consumers capturing `this` in callbacks must call `wait_for_stop()` from an external thread before destruction (`runtime-architecture.md` Section 15.2 item 1). Code freeing resources after waiting inside a callback will free them before shutdown completes | **Silent** (visible only in logs) |
| C-01 | Close notification on `stop` | Unverified (`PV-40`) | Connections ended by component stop or execution-environment destruction receive neither error nor close notifications (`REQ-API-24`, ADR-043 item 6) | Consumers performing cleanup exclusively in the close notification miss cleanup on stop | **Silent** |
| C-02 | Send saturation on compatibility path | Queues without bound (suspected, `[R2-C88]`) | Rejects and closes the connection (ADR-044 item 2) | Error callback and close notification are delivered | Runtime error |
| C-03 | Facade return type | 784f226 returns `Result<shared_ptr<…>>` (`[R2-C19]`, `[R4-C38]`); three consumers assign directly to `shared_ptr` (`[R4-C39]`) | Keeps `Result<shared_ptr<…>>` (ADR-042 item 1) | Those lines must be updated | Compile error |
| C-04 | Repeated `start` | Unverified (`ASM-24`) | While running: succeeds if same target, returns `already_exists` if different target. On a finished client (after stop or after close notification): starts a new connection regardless of target; the first notification of the new connection arrives after the prior close notification returns (ADR-042 item 2 rev 1, ADR-043 rev 4) | Code restarting with a different target while running fails. `messaging_system`'s reconnect (`[R4-C66]`) proceeds as a new connection | Runtime error (when targeting a different endpoint while running) |
| C-05 | `messaging_session` deprecation; setter return type `VoidResult` | Downcasts to concrete type to call setters (`[R4-C96]`) | Marked `[[deprecated]]` (ADR-043 item 3) | `pacs_system` disables `-Wdeprecated-declarations` (`[R4-C45]`), so it will see this only via the changelog | Warning |
| C-06 | Error categories, values, and `message()` text | `std::error_code` with asio error categories (`[R4-C46]`) | Layer-specific categories `network.runtime`, `network.tls`, `network.http1`, `network.websocket` (provisional names, frozen in initial release) and `error_kind` (ADR-048 item 1) | Branches comparing against asio constants take different paths (`ASM-22`, `PV-49`). Log strings change | **Silent** |
| C-07 | Threading structure of legacy form | One `io_context` and `run()` thread per component, plus 32+ shared pool threads (`[R1-C92]`, `[R1-C93]`) | 1–3 threads per component (1 loop, pool on first demand, reaper thread on first demand; ADR-041 item 2 rev 3) | Thread count and scheduling change | **Silent** |
| C-08 | Dropping last handle to a legacy-form component in its own callback; mutual reaping cycle (F3) | Destructor calls stop, which waits on its own `run()` thread (suspected, `[R1-C110]`, `[R1-C155]`(b)) | Process terminates after diagnostics (F1 in ADR-041 item 3, F3 in ADR-009 3-10, `REQ-API-36`) | Code doing this terminates the process (`ASM-31`). Cycles occur when two components hold each other's handles in callbacks | Runtime error (process termination) |
| C-09 | Concrete classes, asio constructors, `network_system::initialize`, pool manager (QUIC is in C-24) | Publicly exposed and used by consumers (`[R4-C97]`, `[R4-C98]`, `[R4-C48]`) | Not defined (ADR-040 item 4, ADR-047) | Migrate to public interfaces or runtime-taking forms per the guide | Compile error |
| C-10 | Moving to shared runtime | N/A (new API) | Callbacks on the same runtime execute serially on a single loop (N=1) (ADR-041 item 2) | Callbacks of different components wait on each other | **Silent** |
| C-11 | Package, target, and library filenames; install root | Five divergent naming conventions (`[R4-C42]`, `[R4-C88]`) | New names only (ADR-045 items 2 and 3) | Update build configs, including `dicom_viewer`'s `find_library` (`[R4-C30]`) | Compile error (CMake configure or link step) |
| C-12 | `namespace network_system` | `monitoring_system` uses legacy names (`[R4-C41]`, default OFF) | Not defined (ADR-045 item 1, `REQ-API-08`) | `monitoring_system`'s default-OFF path remains broken | Compile error |
| C-13 | Consumer forward declarations preceding real headers | Compiles without error | Becomes ambiguous with the inline namespace (ADR-045 item 1); replace with the public forward-declaration header | Update those lines (`ASM-32`) | Compile error |
| C-14 | `thread_pool_interface`, `basic_thread_pool` | Exposed in `file_trans_system`'s public headers (`[R4-C97]`) | Marked deprecated (ADR-047 item 2) | Removed in the next major version | Warning |
| C-15 | Virtual methods added to interfaces (`close`, `try_wait_for_stop`, setters, etc.) | Absent | Virtual methods with default implementations (`REQ-API-03`, ADR-043 item 3, ADR-049 item 2) | Consumer derived classes with a member of the same name and signature will unintentionally override them (`PV-48`) | **Silent** |
| C-16 | Relationship between per-session callbacks and server callbacks | Unverified (`PV-48`) | When a per-session callback is set for an event kind, the server callback is not invoked (ADR-043 item 3) | If 784f226 differed, one path's handler will be skipped | **Silent** |
| C-17 | Previously unread configuration fields | Accepted and ignored (`[R2-C21]`, `[R2-C46]`, `[R2-C47]`, `[R2-C77]`) | Applied or returned as creation error (`REQ-API-14`) | Overlaps with B-4; previously succeeding creation calls may now fail | Runtime error (creation `Result`) |
| C-18 | Non-empty `cipher_list`, unknown `tls_version` string | Several `tls_config` fields are unread (`[R2-C77]`) | Creation error (TLS design Section 16 item 4, SC-39) | Creation fails for previously ignored settings | Runtime error (`invalid_argument`, `invalid_policy` in `details`) |
| C-19 | Compatibility `verify_certificate=false` | Passed via facade config by consumers (`[R4-C71]`); TCP facade rejected TLS (`[R4-C72]`) | `insecure_no_verification` context, deprecated (ADR-050 item 2, SC-35) | Unverified TLS actually operates and emits warnings | **Silent** (visible only in logs: warning log and SC-74 counter per creation; no compiler warning) |
| C-20 | Bare LF in HTTP/1.1 responses | Custom parser (`[R2-C39]`); bare LF handling not in survey | Rejected (TLS design Section 16 item 17, ADR-026) | HTTP against non-compliant peers fails | Runtime error (`malformed` in `network.http1`) |
| C-21 | Sending fields containing forbidden characters | Not in survey | Returns error while keeping the connection open (ADR-044 item 1.8) | Code sending such fields fails | Runtime error (`invalid_argument`) |
| C-22 | `SSLKEYLOGFILE` set in release builds | Not in survey (new control) | Refuses to create TLS context (ADR-027, SC-62) | TLS fails to start in deployments with that environment variable set | Runtime error (`secure_transport_unavailable`, `keylog_environment` in `details`) |
| C-23 | Timing of connected notification on TLS connections | Secure client `start()` blocked through handshake (`[R2-C17]`); notification timing not in survey | Connected notification arrives after handshake and verification; on failure, error and close notifications arrive with no connected notification (ADR-043 item 1.7) | Code sending before the connected notification sees shifted timing | Runtime error (on failure) |
| C-24 | Facades and classes for pending-judgment protocols (QUIC, HTTP server, etc.) | Publicly exposed (`[R2-C19]`); `file_trans_system` QUIC is default OFF (`[R4-C74]`) | Absent in initial release (`api-compatibility.md` Section 4.5, ADR-025); decided after J-1, J-3 | Those paths stay on the legacy module until judgment | Compile error |
| C-25 | (Merged into B-20, `api-compatibility.md` rev 2) | - | - | - | - |
| C-26 | TLS session resumption | Not in survey | Off by default (ADR-022 item 5) | Reconnect handshake cost may increase; no functional difference | **Silent** |
| C-27 | TCP client `timeout` (default 30s) | Validated only, never applied (`[R2-C21]`) | Actually enforced as connect deadline (TLS design Section 19.3); specific case of B-4, C-17 | Connections taking longer than 30s fail | Runtime error (error notification `connect_timeout`) |
| C-28 | Byte accounting for send saturation | No limit (suspected, `[R2-C88]`) | Judged by reserved bytes including framing and TLS expansion (ADR-044 item 1.7, TLS design Section 19.4) | `send_queue_full` triggers earlier than raw user-byte count | Runtime error (`send_queue_full`) |
| C-29 | Error notification for `abort()` | N/A (new member) | Emits `operation_cancelled` once before the close notification, for both plaintext and TLS (ADR-044 item 5, `REQ-TLS-44`) | N/A for legacy code; new code observes it in the error callback | N/A (new member) |
| C-30 | WebSocket `ping_interval` (default 30s) | Unread (`[R2-C47]`) | Actually sends Ping at that interval; 0 disables, negative returns creation error (TLS design Section 19.3) | Local code runs unchanged; observable only on the wire and at the peer | **Silent** |
| C-31 | Minimum TLS version | `secure_messaging_client/server` read as 1.3-only; unified client reads as 1.2-based (suspected, `[R2-C75]`) | Compatibility TCP facade TLS uses `standard` (1.2+, preferring 1.3); new API TCP TLS defaults to `messaging` (1.3) (TLS design Section 19.3, ADR-022 item 3) | Connecting with new-API defaults to a 1.2-only peer fails handshake; compatibility path widens accepted versions | Runtime error (`protocol_version_mismatch` in `network.tls`); compatibility path does not fail |
| C-32 | WebSocket server upgrade request targeting a path other than `path` (default `"/"`) | Not in survey | Responds 404 then closes (SC-54, TLS design Section 19.3) | Clients connecting to other paths are rejected | Server side **Silent** (no callback, metrics and logs only); client side Runtime error (`handshake_rejected` in `network.websocket`) |
| C-33 | Scope of HTTP client `timeout` (default 30s) | Not in survey; whether legacy `get/post` blocked until result is also not in survey (`PV-51`) | Applies to both connect deadline and response-header reception time (SC-20, SC-83, TLS design Section 19.3); new request API delivers results via callback (`api-compatibility.md` Section 4.6) | Requests taking >30s for response headers fail. Consumers relying on blocking calls (`file_trans_system` `cloud_http_client`, `monitoring_system` `http_transport`) must add waiting on a user thread (`ASM-30`, `PV-51`) | Runtime error (`connect_timeout` or `timeout` in `network.http1`) |
| C-34 | Non-positive numeric fields whose legacy validation is not in the survey (HTTP client `timeout` <= 0, pool `pool_size` <= 0, pool `acquire_timeout` < 0) | Not in survey; `[R2-C20]` and `[R2-C44]` state defaults only (`acquire_timeout` 0 means infinite wait, `[R2-C44]`) | Creation error `invalid_argument` (`api-compatibility.md` Section 10.5 rev 9, ADR-050 item 4, `REQ-SEC-12`). `ping_interval` 0 and `acquire_timeout` 0 are not in this row: they map to named disable/infinite-wait preserving legacy behavior with a warning log and counter (SC-74) | A change only if legacy code accepted these values (`ASM-35`); consumers using such configs fail at creation | Runtime error (creation failure) |
| C-35 | Reason string in observer `on_disconnected` (`optional<string_view>`, `[R2-C09]`) | What legacy code passed (e.g. whether peer WebSocket Close reason was forwarded) is not in the survey | Populated only with `message()` of the error value (fixed text); peer WebSocket Close reason text is not included (`api-compatibility.md` Section 11.2 rev 13, ADR-050 item 5, ADR-012 item 6) | Needs verification (`PV-40`, ADR-043 rev 5). If legacy code forwarded Close reasons, consumers displaying or parsing that string receive different values while code keeps running. If non-log usage is confirmed, this switches to passing sanitized Close reasons | **Silent** |
| C-36 | Component `stop()` called from an internal thread (inside a callback) | Reads as waiting for its own `run()` thread to exit (suspected deadlock, `[R1-C155]`(b)) | Initiates shutdown and returns success without waiting; success means "stop accepted" (`api-compatibility.md` Section 11.2 rev 15, ADR-049 item 4, ADR-003 item 2) | Code assuming shutdown completed after in-callback `stop()` and freeing resources will free them prematurely; check completion via `try_wait_for_stop()` on an external thread. No such call was found in surveyed consumers (verify `PV-50`) | **Silent** |
| B-24 | Callback exception | No documented rule (`[R1-C104]` item 6) | Caught by the library; closes only that connection and reports a "callback exception" error (`REQ-API-31`) | Consumers relying on exceptions to terminate the process must call `std::terminate` from a handler (`REQ-API-32`) | Runtime error |

## Revision History

| Date | What Changed | Before | After | Reason |
|------|--------------|--------|-------|--------|
| 2026-12-06 | Initial draft | - | - | - |
| 2026-12-06 | `REQ-API-26` | Excluded "`stop()` called inside a callback" | Narrowed scope to `stop()` called from an external thread (defined in ADR-003 item 1); handed internal threads to `REQ-API-27`; added ADR-003 to Related | `runtime-architecture.md` Section 14.1 item 2 |
| 2026-12-06 | `REQ-API-24` | Related: GAP-API-02, Section 5 | Added ADR-003 to Related; body unchanged. Noted that API compatibility design will decide whether stop emits close notifications, after which "close notification coming last" may change (adding an exclusion for stop if omitted) | `runtime-architecture.md` Section 14.1 item 3 |
| 2026-12-06 | Added `REQ-API-31` | - | Public contract for callback exceptions (catch all, close only that connection, distinct error value) | `runtime-architecture.md` Section 14.2 item 2, Section 15.2 item 6 |
| 2026-12-06 | Added `REQ-API-32` | - | User exception handler (Recommended), split from `REQ-API-31` (one requirement per sentence) | `runtime-architecture.md` Section 14.2 item 2, ADR-009 item 5 |
| 2026-12-06 | Added `REQ-API-33` | - | Internal-thread `wait_for_stop()` returns a context error without blocking | `runtime-architecture.md` Section 14.2 item 3 |
| 2026-12-06 | Added `REQ-API-34` | - | Runtime injection and sharing; Mandatory, needs verification | `runtime-architecture.md` Section 14.2 item 5, Section 15.2 item 7 |
| 2026-12-06 | Finalized `REQ-API-34` level | Mandatory (needs verification); basis was only Recommended `REQ-RT-20` | Mandatory; changed basis to test seam (`REQ-RT-17`, `REQ-RT-18`) and added caller-driven test to verification | Main session ruling: without runtime injection, mandatory test seams cannot be used on public components |
| 2026-12-06 | Related lines of `REQ-API-30`, `REQ-API-36` | `REQ-API-30`'s Related line had shifted below `REQ-API-36` while inserting new requirements; `REQ-API-36` lacked runtime requirement IDs | Moved Related line back under `REQ-API-30`; filled `REQ-RT-22`, `REQ-RT-23` in `REQ-API-36` | Main session cleanup |
| 2026-12-06 | Added `REQ-API-35` | - | Public documentation of the blocking-rules table | `runtime-architecture.md` Section 15.2 items 1 and 17 (X-02) |
| 2026-12-06 | Added `REQ-API-36` | - | Public documentation of unsupported usage (destroying execution environment on internal thread); left `fork` to `REQ-IO-29` | `runtime-architecture.md` Section 15.2 item 7(e), item 15 (X-03) |
| 2026-12-06 | Decisions 4.5, 4.12, Section 5.1, Section 2.7, Appendix B | - | Recorded core design outcome in 4.5; added 4.12 (legacy constructor runtime); closed callback-exception question in 5.1; updated summary counts; updated B-1, B-9 and added B-20–B-24 | `runtime-architecture.md` Section 15.2 items 2, 5, 10, 11 |
| 2026-12-06 | `REQ-API-24` | No notification rule on stop | Added "connections ended by component shutdown or execution-environment destruction receive neither error nor close notifications" and stop/destruction cases to verification; noted in Related that this was decided without verifying legacy behavior and may be overturned by `PV-40` | `api-compatibility.md` Section 12 R-01, ADR-043 item 6 |
| 2026-12-06 | Closed prior revision note | `REQ-API-24` revision note foreshadowed wording changes after API decision | Reflected and closed via row above; `REQ-RT-10` unchanged (holds as written when no notification is emitted on stop); revisit both if `PV-40` overturns | `api-compatibility.md` Section 12 R-02 |
| 2026-12-06 | `REQ-API-33` | Internal `wait_for_stop()` returned context error | Moved error return to new `try_wait_for_stop()`; split `void wait_for_stop()` behavior into `REQ-API-37` | `api-compatibility.md` Section 12 R-03, ADR-049 item 2 |
| 2026-12-06 | Added `REQ-API-37` | - | Internal `void wait_for_stop()` returns immediately without blocking and logs a diagnostic; documented why `void` is kept (consumer overrides, `R4-C51`) | `api-compatibility.md` Section 12 R-03 |
| 2026-12-06 | `REQ-API-03` | Three target interfaces | Added `i_protocol_client` to make four | `api-compatibility.md` Section 12 R-04, ADR-044 |
| 2026-12-06 | Added `ASM-31`, `ASM-32`, `ASM-33` | - | No self-callback release of legacy-form components (`PV-41`), no forward declarations before real headers (`PV-45`, `database_server` counterexample candidate), `common_system` accepts four new constants (change request) | `api-compatibility.md` Section 12 R-05, R-06, R-07 |
| 2026-12-06 | `ASM-23` verification task | Checked return-value handling only | Added check for `-Werror`/`/WX` in build configs | `api-compatibility.md` Section 12 R-08, ADR-044 item 3 |
| 2026-12-06 | `REQ-API-32` | Did not state where the handler slot lives | Stated that the runtime-taking form provides the slot and legacy-form creation does not | `api-compatibility.md` Section 12 R-09, ADR-043 item 4 |
| 2026-12-06 | `REQ-API-36` | Internal-thread execution-environment destruction only | Added releasing the last handle to a legacy-form component on forbidden paths defined by the design (ADR-041 item 3), referencing the ADR rather than hardcoding scope (scope may widen per core design K-01 ruling) | `api-compatibility.md` Section 12 R-10, ADR-041 item 3, ADR-049 item 3 |
| 2026-12-06 | `REQ-MIG-01` | "Link together into one executable" | Clarified unit of coexistence as target (one module per target, both in one executable); mixing in one translation unit is unsupported and inspected for compile error | `api-compatibility.md` Section 12 R-11, ADR-045 item 1 |
| 2026-12-06 | Appendix B | Five columns, B-1–B-24 | Added "Detection Method" column and bolded silent rows; added C-01–C-17; aligned B-23 new behavior with `REQ-API-33`, `37` | `api-compatibility.md` Section 12 R-12, Section 11 |
| 2026-12-06 | `REQ-API-14` | "Creation or startup returns an error" | Distinguished unsupported values (`operation_not_supported`) from out-of-range/inconsistent values (`invalid_argument`) | `api-compatibility.md` Section 12 R-13, ADR-048 item 2 |
| 2026-12-06 | Section 2.7 summary | Mandatory 40, Recommended 12, Optional 1 | Mandatory 41, Recommended 12, Optional 1, Total 54 | Added `REQ-API-37` |
| 2026-12-06 | `REQ-API-28` verification | "Also run on Windows" (ASan judgment) | On Windows, judge via debug heap and allocation counter; marked MSVC ASan usability as "needs verification" (`R9-C02`) | `test-plan.md` Section 12 R-8 |
| 2026-12-06 | `REQ-API-35` verification | Compared only against ADR-003 item 2 | Added compatibility rows from ADR-049 item 1 (last release of legacy-form handle, `try_wait_for_stop()`) | `test-plan.md` Section 12 R-13 |
| 2026-12-06 | `REQ-API-21` basis & verification | Did not address wire compatibility | Noted that because legacy plaintext TCP adds nothing on the wire (`R2-C45`, `R2-C87`, `R4-C101`, `R2-C48`), this requirement also serves as the TCP wire-compatibility requirement; added cross-edition test (`TST-IOP-02`); did not create a duplicate requirement; noted wire compatibility alone is weak grounds for Mandatory | `test-plan.md` Section 12 R-9 |
| 2026-12-06 | Added `ASM-34` | - | Legacy UDP adds no custom framing or consumers do not mix editions over UDP; verify by reading 784f226 UDP send path, `TST-IOP-02` UDP row, and consumer deployment topology | `test-plan.md` Section 12 R-9 |
| 2026-12-06 | Section 5.2 | - | Handed off TLS wire compatibility (version policy with legacy TLS peers) to the TLS document | `test-plan.md` Section 12 R-9 |
| 2026-12-06 | `ASM-33` | Four new constants | Added fifth constant `secure_transport_unavailable` (TLS environment failure) | ADR-048 item 2, `api-compatibility.md` R-07 |
| 2026-12-06 | Section 2.7 summary | Mandatory 41, Recommended 12, Optional 1 | Unchanged (no new requirements) | - |
| 2026-12-06 | `REQ-API-36` basis, verification, related | Basis covered only own thread and caller-driven thread, foreshadowing expansion if reap list were rejected | Updated scope to three cases matching core design rev 4: execution-environment destruction only on user threads (forbidden in other environments' pool workers/offloaded tasks too), F1, and new F3 (mutual reaping cycle between legacy-form components); expanded death tests to four and added reaping control test; added `REQ-RT-24`, `REQ-RT-27`, ADR-009 3-10 to Related; requirement sentence unchanged | Core design rev 4, ADR-009 3-10, ADR-003 item 1 ruling (B) |
| 2026-12-06 | `ASM-31` | Self-callback release and self-cycle | Added mutual cycle where two legacy-form components hold each other's handles in callbacks; added mutual-capture search to `PV-41` | Core design rev 4 (F3) |
| 2026-12-06 | `REQ-API-36` requirement sentence | "on a thread designated as a forbidden path by the design (ADR-041 item 3)" | "on a forbidden path defined by the design (ADR-041 item 3, ADR-009 3-10)" because F3 is a cycle condition rather than a thread condition | Team-lead accepted this document's feedback |
| 2026-12-06 | Appendix B | Up to C-17; C-07 "1 loop + 1 pool"; C-08 F1 only; QUIC in C-09; B-7 "Compile error" | Added C-18–C-30 (C-25 placeholder merged into B-20); updated C-07 to 1–3 threads (including reaper); added F3 to C-08; moved QUIC from C-09 to C-24; noted B-7 occurs only after J-3 with detection "N/A (initial release); Runtime error after J-3". Row count: 24 B + 30 C = 54 (53 effective excluding C-25) | `migration.md` Section 17 R-02, R-03, R-08, Section 6.4, `api-compatibility.md` Section 11 |
| 2026-12-06 | Decision 4.11 | "Decided in `migration.md`" | Updated with resolution (Section 10.1 exit criteria, Section 10.2 permitted kinds, Section 10.3 recommendation (d), awaiting user decision) | `migration.md` Section 17 R-12 |
| 2026-12-06 | Appendix B, `ASM-30` | 54 rows up to C-30 (53 effective) | Added C-31 (minimum TLS version), C-32 (WebSocket path 404), C-33 (HTTP client timeout scope) to reach 57 rows (56 effective); linked `PV-51` in `ASM-30` | `api-compatibility.md` Section 11 rev 5 |
| 2026-12-06 | Appendix B-10 | New behavior "Defined by IO document", detection "**Silent**" | Compatibility facade keeps IPv4 all interfaces (no dual-stack widening); new API binds only given address; detection "N/A (compatibility path)". Row count unchanged (57 rows, 56 effective) | `api-compatibility.md` Section 11 rev 5 |
| 2026-12-06 | `ASM-33` | Fifth constant target included "crypto RNG failure" | Refined targets to key-logging environment, OpenSSL version mismatch, and OpenSSL RNG init failure; stated `crypto_random` failure maps to `internal_error` | Second-pass review V2-B-02, Ruling J4, ADR-048 item 1 rev 3 |
| 2026-12-06 | Appendix C-06 | Category `kcenon.network` | `network.runtime`, `network.tls`, `network.http1`, `network.websocket` (provisional) and `error_kind` | Second-pass review V2-B-04, Ruling J6 |
| 2026-12-06 | `REQ-API-36` requirement sentence | "destroying an execution environment on an internal thread" | "destroying an execution environment from a non-user thread (internal thread, caller-driven driving thread, or any execution-environment thread)", matching ADR-003 item 1 ruling (B) | Second-pass review V2-B-17 |
| 2026-12-06 | `REQ-API-26` verification | Did not force an in-flight callback | Added test holding a receive callback on a latch while calling `stop()` | Second-pass review V2-C-05 |
| 2026-12-06 | `ASM-24`, `REQ-API-30` verification | Covered only repeated calls on already-started clients | Added calling `start` again without `stop` after a close notification to assumption (2) and verification; test fails only on no-op success, deferring new-connection vs. error to ADR-042 pending API design source check | Second-pass review V2-A-01, Ruling J8 (partial) |
| 2026-12-06 | `REQ-MIG-08`, `09`, `12`, `13`, `15`, `16`, `17` | No kind marker | Added attribute `- Kind: Process Requirement` for release/migration process requirements that cannot be satisfied by design decisions (answered as "Out of Scope" or "recommendations and constraints" in `api-compatibility.md` Section 20). `REQ-MIG-03`, `10`, `11`, `14` have ADR decisions and were not marked | Second-pass review V2-C-02, Ruling J12, Convention Section 7 exception |
| 2026-12-06 | `REQ-API-30` verification, `ASM-24`, Appendix C-04, B-9, B-10 | Deferred reconnect outcome to ADR-042; C-04 had running-state rules only; B-9 said "follows B-22 (not separate in Section 11)"; B-10 had no classification note | Verification: check that `start` on a finished client starts a new connection (both inside close notification and from another thread) and that the new connection's first notification follows return of the prior close notification. Narrowed `ASM-24` (2) to ask only about 784f226 behavior after recording the design owner's source check. Added finished-client rule and notification order to C-04. Aligned B-9 with the merged row in `api-compatibility.md` Section 11.1. Added Section 11.3 (unclassified) note to B-10 | Ruling J8, ADR-042 item 2 rev 1, ADR-043 rev 4, `api-compatibility.md` Section 11 rev 8 |
| 2026-12-06 | Appendix C-19 | "Not a runtime error; warning log and counter per creation" (outside the four categories) | "**Silent** (visible only in logs: warning log and SC-74 counter per creation; no compiler warning)", matching B-23 | `migration.md` Section 17 R-17, V2-B-15 (category ownership in `api-compatibility.md` Section 11.1) |
| 2026-12-06 | Added Appendix C-34, `ASM-35` | 57 rows up to C-33 | Added C-34 (non-positive values for numeric fields without surveyed legacy validation cause creation error) matching `api-compatibility.md` Section 11.1, reaching 58 rows (57 effective); added `ASM-35` to verify legacy meaning of 0 | `api-compatibility.md` rev 9 Section 10.5, ADR-050 rev 4 item 4 |
| 2026-12-06 | Added Appendix C-35 | 58 rows up to C-34 | Added C-35 (observer `on_disconnected` reason string contains only `message()`, not peer Close reason; needs verification `PV-40`) matching `api-compatibility.md` Section 11.2, reaching 59 rows (58 effective); updated `index.md` X-07 range to C-01–C-35 (team-lead instruction) | `api-compatibility.md` Section 11.2 rev 13, ADR-050 rev 6 item 5, ADR-043 rev 5 |
| 2026-12-06 | Section 2.0 judgment table | No row for removing public names | Added row "Removing a public name of the new module after the initial release = Breaking" so `REQ-MIG-10` (major version bump on breaking change) also covers public name removal; distinguished not defining legacy names in the initial release as announced via the behavioral-change list | Judgment handed off by ADR-040 rev 3 (item 3, Outcome 4) |
| 2026-12-06 | Added Appendix C-36, updated `REQ-API-27` verification | 59 rows up to C-35; verification checked only no deadlock and no new callbacks | Added C-36 (in-callback `stop()` returns success without waiting, meaning "stop accepted") matching `api-compatibility.md` Section 11.2, reaching 60 rows (59 effective). Added checks to `REQ-API-27` verification that return value is success and subsequent external `try_wait_for_stop()` succeeds, catching error-returning (ADR-049 item 4 rejected option (b)) and no-op (option (c)) implementations. Updated `index.md` X-07 range to C-01–C-36 | `api-compatibility.md` rev 15, ADR-049 item 4 rev 6 |
| 2026-12-06 | `ASM-24` | Recorded consumer path (2) as "verified from source by design owner, not yet a research claim", with verification task "register as claim in R4" | Cited consumer path as research claim `[R4-C108]` and removed that item from verification tasks; only 784f226's response remains an assumption | Registered `R4-C108` (second-pass review V2-A-01) |
