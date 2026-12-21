---
doc_id: "NET-MIGR-004"
doc_title: "Migration Plan"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "MIGR"
---

# Migration Plan

- Status: Draft (2026-12-06)
- Scope: Plan for migrating consumer repositories that use legacy `network_system` to the new module. Consolidated list of behavior changes (Requirements Index §3.2 X-07). Parallel operation and disposition of the legacy repository.
- Inputs: `meta/plan-conventions.md`, `plan/charter/scope.md` (D1, D2, D5, D6, D10, D11), `research/r04-downstream-consumers.md` (§2 facts), `reviews/v1-research/v1-r03-r04.md` (R4 verdict and §7 re-verification), `summary.md` §5, `plan/requirements/api-migration.md` (Appendix A, Appendix B, Decision 4.11, `ASM-20`–`ASM-34`), `index.md` (§3.2 X-07, §5), `tls-protocol-security.md` (Appendix, `ASM-53`), `plan/architecture/api-compatibility.md` (Rev 3), ADR-025, ADR-041, ADR-045, `tls-and-protocols.md` §19 (Rev 3), `plan/test/test-plan.md` (§2.4, §8, §9, §11.2), `plan/security/security-plan.md` (§3.2, §5.5, §6, §7, §9), `threat-model.md` (AR-02, AR-04, AR-05)
- This document does not modify other documents. Discrepancies or omissions are recorded in §17.
- Identifiers: This document does not create new `REQ`, `ASM`, `ADR`, `PV`, `TST`, `SC`, `WBS`, or `RISK` IDs. Required work items are handed off via the table in §16 so `plan-wbs` assigns IDs. Behavior change row IDs (B-nn, C-nn) reuse the original IDs verbatim. Three change candidates that originally lacked IDs became C-31–C-33 in `api-compatibility.md` Rev 5 (§6.5).
- Evidence notation: Facts about consumers use `[R4-Cnn]`. Statements without claim IDs, such as rows in R4 §2.4 and §2.7 tables, are not used as evidence. `[R4-C104]` is used only for pacs_system's pinning evidence (SOUP version registry), while overlapping writes are read as the patch reason (`v1-r03-r04.md` §7.2, `api-migration.md` §0.3). `[R4-C107]` has not been verified and is not used as sole evidence. The file_trans_system and pacs_system retry portions of `[R4-C66]` are `[unverified]` and are not used.

## 1. Migration Principles and Scope

### 1.1 Principles

1. **The basis of compatibility is the public API contract and actual consumer usage**, not the behavior of the legacy implementation (`meta/plan-conventions.md` §3, `scope.md` §5.3). Behavioral differences resulting from fixing suspected defects in the legacy implementation are not compatibility breaks but "behavior changes", and are disclosed to consumers in the §6 consolidated list (`REQ-MIG-07`).
2. **Migrate one consumer at a time.** Do not switch all consumers at once. Judgment: because pinned and unpinned consumers are mixed (`[R4-C04]`, `[R4-C14]`, `[R4-C22]`, `[R4-C25]`, `[R4-C28]`, `[R4-C105]`), there is no mechanism to synchronize their switchover timing. Therefore, coexistence (§3) is a prerequisite for migration.
3. **Verify before migrating, and keep a rollback path afterward.** For each consumer, verify all "Not Detectable" items against that consumer's code first (§6.3, `api-compatibility.md` §19 Constraint 6), and defer removing legacy module dependencies to the final step (§4.3, §11).
4. **Adding something that did not previously exist is new work.** Examples: migrating a consumer's security defaults to the new API (§8), or security fixes to the legacy repository (§10.3). These are not counted as "compatibility maintenance" (Conventions §6.1).
5. **Place decision gates.** If a consumer's migration yields poor results, stop that consumer and roll back to the legacy module (§11). If pre-verification results invalidate an assumption, change the order or design (§7).

### 1.2 In Scope and Out of Scope for Migration

| Category | Target | Basis |
|----------|--------|-------|
| Migrate | Network dependencies of 7 code consumers: pacs_system, messaging_system, file_trans_system, monitoring_system, pacs_bridge, database_server, common_game_server | `[R4-C32]`, `[R4-C100]`, `api-migration.md` Appendix A |
| Migrate (build only) | Library file linkage in dicom_viewer | `[R4-C30]`, `[R4-C94]` |
| Migrate (port) | Port definition in vcpkg-registry and the two ports depending on it | `[R4-C83]`–`[R4-C89]` |
| Do not migrate | database_system, logger_system, container_system. No network_system dependency in code or build files | `[R4-C91]`–`[R4-C93]` |
| Do not migrate (until decision) | Paths using undecided protocols (QUIC, HTTP/1.1 server, compression) | ADR-025 §2, `api-compatibility.md` §4.5, §5.3 |
| Do not migrate | Independent asio usage by consumers unrelated to network_system (tests, Crow, examples) | `[R4-C54]`–`[R4-C58]` |
| Outside this project | Actual edits in consumer repositories. This project delivers the new module, migration guide, behavior change list, and verification procedure | `scope.md` §7, `ASM-28` |
| Outside this project | Defect fixes in legacy network_system | `scope.md` §5.4, §7. What is permitted in the legacy repo is defined in §10.2 |

It is assumed there are no consumers outside the surveyed scope (private repositories, transitive consumers) (`ASM-20`). If false, the §6 list and guide will be incomplete; add rows to the consumer table (§2) based on §16 W-02 search results.

### 1.3 Who Owns Consumer Migration

- Tentative plan: Each consumer repository's maintainer migrates their own repository. This project delivers the new module, migration guide (§13), behavior change list (§6), verification procedure (§6.3) and search scripts, and the consumer pinned-commit build table (`REQ-MIG-15`) (`ASM-28`, `index.md` §5).
- If `ASM-28` is false and nobody migrates the consumers, the deprecation condition of `REQ-MIG-17` will never be met and both versions must be maintained indefinitely. Therefore, "recorded agreement on owner and order for each consumer" is an entry criterion for the migration phase (Phase 6) (§4.1, W-01).
- Judgment: Another option is for this project to directly submit PRs to consumer repositories (proxy migration). The gain is speed; the loss is blurring ownership of consumer-side review and SOUP procedures (pacs_system, D6). Follow the user decision (confirming `ASM-28`).

## 2. Per-Consumer Current State

Cells marked "Not in survey" were either not covered by R4 or lack a claim ID. Do not fabricate values; hand them off to §16 W-02 (verify missing cells). Disposition tiers follow `api-compatibility.md` §4: S0 (as-is), S1 (retained with shape change), S2 (deprecated), S3 (removed), and "Undecided".

### 2.1 Current State Table

| Repository | Entry Points Used | Protocols and TLS | Build Method | Pinning | `-Werror` | Tier in New Module | Changes Needed |
|------------|-------------------|-------------------|--------------|---------|-----------|--------------------|----------------|
| pacs_system (Mandatory `[R4-C01]`, `[R4-C02]`) | Facade (`tcp_facade` `[R4-C32]`), interfaces (`i_session` `[R4-C79]`, `i_protocol_server` `[R4-C44]`, `i_protocol_client` via `auto` `[R4-C45]`), concrete session cast (`dynamic_pointer_cast<messaging_session>` `[R4-C96]`), `variant` holding `secure_session` `[R4-C80]`, `network_system::session` alias in own header `[R4-C47]`, custom interface implementations over own asio (`tls_server`, `tls_session` `[R4-C51]`), `Result` shim `[R4-C40]`, `internal_include` in build directory `[R4-C06]` | Plaintext TCP server (facade), TLS server via own asio implementation `[R4-C73]`, passes TLS client settings `use_ssl`, `ca_cert_path`, `verify_certificate` `[R4-C71]` (baseline facade rejects `[R4-C72]`) | Unconditional vcpkg dependency `[R4-C01]`, 4-way search order `[R4-C03]`, PUBLIC link `[R4-C06]` | SHA `093691d9` + write serialization patch `[R4-C04]`, `[R4-C05]`. SOUP version registry `[R4-C104]` | Not in survey. Disables `-Wdeprecated-declarations` in one file `[R4-C45]` | Interfaces S1, facade S1, `messaging_session` S2, `secure_session` S2, alias compiles as-is (ADR-045 §1), custom interface implementations rely on `REQ-API-03` (C-15) | Edit per guide. Move session callback path to public setters (`REQ-API-07`), remove `internal_include`, update CMake search lines, remove patch (SOUP-006), clean up shutdown order workaround (optional), update SOUP registry |
| messaging_system (Optional, default ON `[R4-C07]`) | Facades (`websocket_facade`, `http_facade` `[R4-C32]`), `i_protocol_client`, observer `[R4-C45]`, no concrete types `[R4-C99]` | WebSocket client (`create_client` `[R4-C39]`) and auto-reconnect (re-invoking `start` on the same client `[R4-C66]`. Invoking without `stop` after disconnection notice was verified from source by V2 review and API design, awaiting research claim; §6.2 C-04), HTTP `.use_ssl` `[R4-C71]`. Whether `http_facade` is client or server is not in survey (`api-compatibility.md` §4.5, `PV-42`) | 4 target name candidates, package `NetworkSystem` `[R4-C09]`, PRIVATE link and asio PUBLIC `[R4-C10]`, provider `src/` include workaround `[R4-C11]` | None. `find_package` first, fallback `GIT_TAG main` `[R4-C105]` (fallback usage is `ASM-29`) | Not in survey | Facade S1, interface S1. If `http_facade::create_server`, Undecided (J-1) | Edit per guide. One-line return handling for `create_client` (C-03), remove direct asio link and `src/` include, update CMake search lines |
| file_trans_system (Mandatory, forced ON `[R4-C12]`) | Concrete `messaging_server`, `messaging_client`, `messaging_session`, QUIC classes, `http_client`, `thread_pool_interface` `[R4-C97]`. 2 public headers expose network types `[R4-C97]` | Plaintext TCP (concrete), QUIC TLS (`FILE_TRANS_ENABLE_QUIC` default OFF `[R4-C74]`), HTTP client `[R4-C97]`. TCP TLS not in survey | Sibling directory + `find_library` `[R4-C13]`, asio PUBLIC propagation and MSVC `/WHOLEARCHIVE` `[R4-C15]`, `KCENON_WITH_COMMON_SYSTEM` alignment `[R4-C16]`, no `vcpkg.json` `[R4-C17]` | SHA `52d4947e` `[R4-C14]`, reason not in survey | Not in survey | Concrete classes S3 (C-09), QUIC Undecided (J-3), `thread_pool_interface` S2 (C-14) | Edit per guide (14 touched files `[R4-C100]`). If any deployment enables the QUIC path, that path stays on legacy module until J-3 (§5.3) |
| monitoring_system (Optional, default OFF `[R4-C18]`) | Legacy namespace `network_system::core::http_client`, `network_system::udp::udp_client` `[R4-C41]` | HTTP client, UDP client (both default OFF paths) | Target `network_system` or header path, `find_dependency(network_system)`, vcpkg feature `network` `[R4-C19]` | Not in survey | Not in survey | `namespace network_system` S3 (C-12), `http_client` S3, `udp_client` replaced by `udp_facade` (S1) | Already incompatible with 784f226 `[R4-C41]`. If `ASM-30` holds, can be excluded from migration and that path remains broken. If any deployment uses it, edit per guide |
| pacs_bridge (Non-standalone build only `[R4-C27]`) | Concrete `messaging_client`, `secure_messaging_client(id, verify_cert)` `[R4-C74]`, `[R4-C98]`. Passes asio socket to `messaging_session` constructor `[R4-C48]`. Conditional link of provider module targets `[R4-C27]` | MLLP over TCP (server uses own acceptor), TLS client (value passed to `verify_cert` not in survey `[R4-C74]`, `ASM-53`) | No direct declaration. Pulled in with messaging_system and pacs_system in non-standalone build `[R4-C27]` | None. CI tracks default branch HEAD `[R4-C28]`, `[R4-C105]` | Not in survey | Concrete classes S3 (C-09), asio constructor S3, `secure_messaging_client` S3 (T-13) | Edit per guide. Server moves to one of `adopt_stream_socket`, server facade, or existing BSD path `[R4-C60]`. Client moves to `tcp_facade` or new API TLS client. Verification disablement per §8.4 |
| database_server (Mandatory `[R4-C20]`) | Facade (`tcp_facade::create_server`), `i_protocol_server`, `i_session` `[R4-C99]` | Plaintext TCP server | Multiple name candidates and direct `build/libs/*` link, MSVC `/WHOLEARCHIVE` `[R4-C21]`, direct asio search `[R4-C23]`, `KCENON_WITH_COMMON_SYSTEM` `[R4-C24]` | SHA `1876675d` `[R4-C22]`, reason not in survey | Not in survey | Facade S1, interface S1 | Edit per guide. Source change is one return-type site (`gateway_server.cpp:66-67` `[R4-C39]`, C-03). Clean up build config (asio search, macros, `build/libs/*`). Forward declarations in headers have no claim ID in survey table, so verify via `PV-45` (C-13) |
| common_game_server (Mandatory `[R4-C25]`) | Facade TCP/UDP/WebSocket, interfaces, observer `[R4-C99]`. Tests, examples, and benchmarks also use facade directly `[R4-C82]` | Plaintext TCP/UDP, WebSocket. TCP server TLS config (`use_ssl`, `cert_path`, `key_path`, `tls_version="TLSv1.3"`) `[R4-C71]` | FetchContent `GIT_TAG main`, optional subsystems disabled `[R4-C25]`, PRIVATE link `[R4-C26]` | None `[R4-C105]`. Inferred already incompatible with 784f226 `[R4-C39]`, `[R4-C105]` | Not in survey | Facade S1 (auto-start table retained, ADR-042), interface S1 | Edit per guide. `create_*` return handling (C-03, multiple lines in source/examples), FetchContent target. Verify chunk-boundary assumption (`ASM-25`, B-11) |
| dicom_viewer (Indirect) | 0 source includes `[R4-C33]` | - | `find_library` for `NetworkSystem` library file built by pacs_system `[R4-C30]` | `c1f2c750e7f9` in CI `[R4-C31]` | Not in survey | N/A | Change link target. Align file name after pacs_system migrates (C-11, `api-compatibility.md` §19 Constraint 8) |
| vcpkg-registry | Port `kcenon-network-system` `[R4-C83]` | - | Port package name `NetworkSystem` `[R4-C88]`, manual header copy `[R4-C87]`, e2e does not include headers `[R4-C89]` | Tag + SHA512 `[R4-C85]` | - | New port `kcenon-network` (ADR-045 §3) | Add new port. Update dependent ports monitoring (feature `network`) and pacs (unconditional) `[R4-C89]` |
| database_system, logger_system, container_system | None `[R4-C91]`–`[R4-C93]` | - | - | - | - | - | None |

### 2.2 Disposition Summary

| Classification | Consumers | Reason |
|----------------|-----------|--------|
| Migratable via source compatibility layer alone (build config and return-type lines edited) | database_server, messaging_system (if `http_facade` is client), common_game_server | Do not use concrete types `[R4-C99]`. Source edits are C-03 lines `[R4-C39]` |
| Migratable per guide (concrete class replacement) | pacs_bridge, file_trans_system (TCP/HTTP paths), pacs_system | Replacement mechanisms exist (§13.2). pacs_system retains S2 names and can migrate incrementally |
| May remain on legacy module until decision | file_trans_system QUIC path (J-3), messaging_system `http_facade` path if server (J-1) | Undecided protocols. Deployment status and role not in survey (`ASM-30`, `PV-42`) |
| Unknown (not in survey) | Deployments enabling monitoring_system default-OFF path, `-Werror` across 7 consumers, pacs_bridge `verify_cert` value, monitoring_system pinning method, wire connections between consumers | `ASM-30`, `PV-44`, `ASM-53`, `ASM-34`. W-02 |
| Build only | dicom_viewer, vcpkg-registry | `[R4-C30]`, `[R4-C83]` |

## 3. Coexistence Mechanism

### 3.1 Coexistence Conditions (`REQ-MIG-01`, ADR-045)

| Condition | Details | Basis |
|-----------|---------|-------|
| Unit of coexistence is a target | A single CMake target links either the legacy module or the new module, never both. A single translation unit does not include headers from both modules | `REQ-MIG-01`, ADR-045 §1, `api-compatibility.md` §10.3, §19 Constraint 3 |
| Distinct link names | Public declarations of the new module live in `kcenon::network::inline namespace abi`. Source spelling is identical while link names differ, so both modules can coexist in one executable without symbol collisions | ADR-045 §1 |
| Distinct install locations | New headers are installed under `<prefix>/include/kcenon_network/kcenon/network/...` (root name tentative). Both packages can be installed into the same prefix | ADR-045 §2 |
| Distinct package, target, and file names | New module uses package `kcenon_network`, targets `kcenon::network` etc., library file `kcenon_network`, port `kcenon-network` (all tentative). No legacy alias targets are provided | ADR-045 §3, `REQ-MIG-02` |
| Version distinction | New module defines `KCENON_NETWORK_GENERATION` = 2 and version macros | ADR-045 §3, `REQ-MIG-04` |
| Objects cannot cross between modules | Legacy `i_session` and new `i_session` are distinct types. If two consumers share a boundary passing network types, both must migrate in the same release | ADR-045 Consequence 4, `api-compatibility.md` §19 Constraint 3, `PV-45` |

### 3.2 Version Alignment of common_system and thread_system

- Judgment: A single CMake build contains only one `common_system` target and one `thread_system` target. The legacy module also depends on both libraries (vcpkg port dependencies `[R4-C84]`, `KCENON_WITH_COMMON_SYSTEM` alignment `[R4-C16]`, `[R4-C24]`). Therefore, when the legacy and new modules coexist in one executable, both must share the same versions of `common_system` and `thread_system`.
- The new module requires a `common_system` version containing the five new error constants (`ASM-33`, `api-compatibility.md` §19 Constraint 13). In a coexisting build, the legacy module must also compile against that version. It is a judgment that adding constants alone will not break legacy module source (basis: additions do not alter existing names). Verification is performed by W-09 (coexistence combination test).
- `thread_system` changed during the research period and its baseline commit sits on a branch not merged into `develop` (`scope.md` §2). A coexisting build passes only when both the legacy and new modules compile against the `thread_system` version actually used by consumers and produce zero TSan/ASan reports (W-09). Judgment: if `thread_system` header definitions from two versions are mixed, ODR violations can pass silently without link errors. Therefore, link success alone is insufficient; ASan ODR detection is also checked (`REQ-MIG-01` verification).
- The `KCENON_WITH_COMMON_SYSTEM` macro is not needed in the new module (`REQ-API-11`, B-19). During coexistence, consumers keep defining this macro on legacy-module targets and remove it only from new-module targets.

### 3.3 Failure Modes and How They Surface

| Case | How It Surfaces | Response |
|------|-----------------|----------|
| One translation unit includes headers from both modules | Compile error. New `version.h` detects the legacy version macro and triggers `#error` (legacy macro name verified in `PV-45`) | Split the translation unit into two or use only one module |
| One target's include path has both legacy and new roots | Whichever root comes first wins. If new headers come second, it may go undiagnosed (ADR-045 §2) | Consumer CMake links targets instead of manually adding include paths (`REQ-MIG-05`). Affected consumers: file_trans_system `[R4-C13]`, monitoring_system `[R4-C19]`, pacs_system `[R4-C06]`, messaging_system `[R4-C11]` |
| Passing a legacy object to a new function (inter-consumer boundary) | Compile error (distinct types) | Migrate both consumers in the same release (§3.1) |
| Divergent common_system/thread_system versions in a coexisting build | Link error, or silent ODR violation | Single version per build. ASan ODR check (W-09) |
| Consumer removes asio search while legacy module still exists in the same executable | Compile error on legacy module side (missing `<asio.hpp>`, `[R4-C49]`) | Remove asio search only when removing the last legacy module target (§4.3 Step 5) |
| Consumer cannot tell which package was found at configure time | Distinct names prevent mixing. Identify via discovery variable (`REQ-MIG-02`, `TST-API-08`) | Document in the guide to log the discovered package during configure |

### 3.4 Combinations Where Coexistence Actually Occurs

- pacs_bridge non-standalone builds pull in both messaging_system and pacs_system `[R4-C27]`. If the three migrate at different times, both modules coexist in one executable (judgment, `GAP-MIG-07`).
- pacs_system links network_system as PUBLIC and propagates it to downstream consumers `[R4-C06]`, and dicom_viewer links the library file produced by pacs_system `[R4-C30]`.
- pacs_system's public header (`dicom_session.h`) contains the `network_system::session` alias and a session-type `variant` `[R4-C47]`, `[R4-C80]`. Whether other repositories include that header is not in the survey (`ASM-20`). If they do, a network-type boundary exists between that repository and pacs_system. Checking whether other repositories (pacs_bridge, etc.) include pacs_system public headers was added to `PV-45` lookup items (ADR-045 Rev 5, §17 R-11).

## 4. Migration Order and Per-Consumer Procedure

### 4.1 Entry Criteria for Phase 6

Migration (Phase 6) begins only after all of the following are recorded:

1. The first release of the new module is out. The first release comes after the `common_system` release containing the five new constants (`api-compatibility.md` §19 Constraints 1 and 13) and after all hard-to-reverse PVs (`PV-41`, `PV-42`, `PV-45`, `PV-46`, `PV-48`, `PV-49`, `PV-50`) are complete (same section, Constraint 2).
2. The compatibility-layer unit has passed (`test-plan.md` §11.2: `PV-40`–`PV-52` complete, all rows in §9.2 table passing).
3. The §6 consolidated list and §13 migration guide are published (`REQ-MIG-06`, `REQ-MIG-07`).
4. The coexistence test (`TST-API-07`) and the §3.4 combination coexistence test (W-09) have passed.
5. Agreement on owner and order for each consumer is recorded (`ASM-28`, W-01).
6. The plaintext TCP row of the wire interoperability test (`TST-IOP-02`) has passed (§9.4).
7. Baseline commits have been re-extracted (W-23 = `WBS-5.24`; initial pinned-commit build table is W-07 = `WBS-5.17`). The consumer corpus (`PV-42`), §2.1 current-state table, and consumer pinned-commit build table (`REQ-MIG-15`, W-07) are regenerated against each consumer's default-branch commit at that time (or pinned commit at that time for pinned consumers), with a diff list of any new network usage (new calls, new files) compared to the initially extracted commits. Judgment: because the gap between research baseline commits and migration start is long, checking only initial pinned commits would miss newly introduced usage (V2-E-12 §3).
8. Consumers installed via vcpkg (Order 2 messaging_system, Order 6 pacs_system, Separate monitoring_system) start Step 1 only after Order 0 (new port, W-08) is merged into the registry. Other consumers do not wait on this condition.
9. A comparison table against the legacy module performance baseline exists (`WBS-5.23`, `REQ-TST-19`). All metrics—throughput, latency quantile (p99), and memory—must meet the **equal-or-better vs. legacy module (0% regression disallowed, confirmed 2026-12-07)** criterion. Any regressed metric is fixed as a defect and re-measured to pass before migration starts. No absolute numeric targets are set (`scope.md` §7).

### 4.2 Order and Rationale

The order is a judgment based on four criteria: (1) Dependency direction: a consumer that passes network types or library files to another consumer migrates together with or before the receiver. (2) Scope of features used: consumers using only S0/S1 elements go first. (3) Risk: SOUP management (D6), count of touched files, and count of "Not Detectable" candidates. (4) Timing control: pinned consumers choose their own timing.

| Order | Consumer | Rationale | Relationship to Prior Orders |
|-------|----------|-----------|------------------------------|
| 0 | vcpkg-registry new port | Delivery channel for vcpkg consumers (pacs_system `[R4-C01]`, messaging_system feature `[R4-C08]`, monitoring_system feature `[R4-C19]`). Add header include to e2e `[R4-C89]` | After first release tag |
| 1 | database_server | Interfaces only `[R4-C99]`, 2 touched files `[R4-C100]`. Pinned SHA so timing is controllable `[R4-C22]`. No downstream export in survey | None |
| 2 | messaging_system | Interfaces only, documented as hidden behind PIMPL in public headers `[R4-C10]`. 4 touched files. However, pulled into pacs_bridge non-standalone build `[R4-C27]` | After observing Order 1 results (first real-world use of compatibility layer). If `http_facade` role (`PV-42`) is server, that path remains until J-1 |
| 3 | common_game_server | Interfaces only. However, unpinned `[R4-C25]` and inferred already incompatible with 784f226 `[R4-C105]`. Involves chunk-boundary assumption (`ASM-25`), UDP wire (`ASM-34`), and first-time active TLS config (B-5) | Parallelizable with Orders 1 and 2. Judgment: because it tracks legacy default branch, leaving it longer exposes it to §10.2 legacy repo changes; migrating early is beneficial |
| 4 | pacs_bridge | Small footprint (3 touched files), but uses concrete classes and asio socket passing `[R4-C98]`, `[R4-C48]`. BSD alternative already exists `[R4-C60]`. Verification disablement value not in survey (`ASM-53`) | After Order 2. Judgment: non-standalone build pulls in messaging_system, so migrating messaging_system first eliminates one mixed combination |
| 5 | file_trans_system | Concrete classes, 14 touched files `[R4-C100]`, 2 public headers exposed `[R4-C97]`, `thread_pool_interface` S2. QUIC path is J-3 | After concrete-class replacement experience from Order 4. Pinned SHA so timing is controllable `[R4-C14]` |
| 6 | pacs_system | Managed as SOUP (`[R4-C104]`, D6). 12 touched files across three directories, cast path, and custom interface implementations `[R4-C96]`, `[R4-C51]`. Propagated via PUBLIC link to downstream `[R4-C06]` | Uses behavior-change verification records from Orders 1–5 as evidence for SOUP change records. If §8 reproduction experiment X-5 confirms write overlap, reconsider moving earlier (§12.3) |
| 7 | dicom_viewer | Depends on pacs_system's library file name `[R4-C30]` | Same release as or immediately after Order 6 (`api-compatibility.md` §19 Constraint 8) |
| Separate | monitoring_system | Default OFF and already incompatible with 784f226 `[R4-C18]`, `[R4-C41]` | If `ASM-30` holds, skip migration and let consumer decide disposition of that path. If a deployment uses it, schedule in any slot. Update vcpkg port feature `network` (`[R4-C89]`) together with Order 0 |

Decision gate (§4.4): At the end of each order, review that consumer's Step 5 pass record before advancing. If a consumer triggers a §11 rollback condition, pause the next order and determine whether the root cause is in the compatibility layer. If it is a compatibility-layer defect, cut a patch release of the new module and resume from that consumer.

### 4.3 Per-Consumer Procedure and Pass Criteria

| Step | Activities | Pass Criteria |
|------|------------|---------------|
| 1. Pre-check | (a) Inspect failure sites in the build table (`REQ-MIG-15`) built from the consumer's migration-start commit (§4.1.7) against the new module. (b) Execute every row of the §6.3 "Not Detectable" verification procedure against that consumer's code. (c) Check PV results for §7 assumptions affecting that consumer (`ASM-22`, `23`, `25`, `31`, `32`, `34`, `53`). (d) Check whether the consumer uses any undecided elements (§5.3) | Every row in §6.3 has a result for this consumer recorded as "N/A" or "Applicable + Action" with the evidence required by §6.3's determination method, with 0 "Unverified" (including records lacking evidence). Any row whose method is "Test" is added to Step 3 pass criteria. If undecided elements are used, a decision to keep that path per §5.3 is recorded |
| 2. Build switch | Add the new package candidate to CMake search lines (C-11). Remove `KCENON_WITH_COMMON_SYSTEM` and provider `src/` / build-directory includes from new-module targets. Do not remove legacy search lines yet | Consumer configures and links with the new module across all CI configurations. Configure log discovery variable (`REQ-MIG-02`) points to the new module. Zero references to provider source tree or build directory paths (`REQ-MIG-05`) |
| 3. Source edits and behavior-change verification | Fix compile errors per the guide (C-03, C-09, C-12, C-13, C-24, etc.). Decide handling for every "Runtime Error" row in §6 applicable to this consumer | All of the consumer's own tests pass on the new-module build. For each applicable "Runtime Error" row, either a consumer-side test or a "no handling needed" judgment with rationale is recorded. Count of deprecation warnings (C-05, C-14) is recorded |
| 4. Parallel operation | Consumer CI runs both legacy-module and new-module builds together. Cut a consumer release from the new-module build | Both builds pass on the same commit for 7 consecutive nightly runs (tentative value, following `test-plan.md` §11.1 consecutive-green criterion; finalize by adjusting based on actual failure rate of the first two consumers). At least 1 consumer release cut from the new-module build. Zero §11.1 rollback conditions triggered during this period |
| 5. Legacy dependency removal | Remove legacy search lines, legacy-side asio search and macros, and legacy copy patches (pacs_system SOUP-006) | Search across consumer CMake and manifests for legacy package/target/file names (`network_system`, `NetworkSystem`, `kcenon-network-system`) returns 0 matches. That commit SHA is recorded in the deprecation determination log (`REQ-MIG-17`, `TST-CHK-04`) |

- If a consumer cannot accept a row surfacing as "Runtime Error" in Step 3 (e.g., C-08 process termination), that consumer does not proceed to Step 4 and follows the §9 path.
- Step 4 is a judgment. Rationale: there is no evidence that consumer tests cover §6.3 checks, so requiring one real consumer release provides validation.
- The two builds in Step 4 run in consumer CI. Who modifies consumer CI is answered by `ASM-28` and recorded per consumer in W-01. A consumer without an assigned owner does not start Step 1 (V2-E-18).

### 4.4 Undecided Protocols and Consumer Handling

| Decision Gate | Target | Affected Consumers | Handling Until Decision | After Decision |
|---------------|--------|--------------------|-------------------------|----------------|
| J-1 | HTTP/1.1 server, HTTP/WebSocket compression, permessage-deflate | 1 `http_facade` call site in messaging_system (role not in survey, `PV-42`). No consumer uses compression in survey | If server or compression is used, keep only that path on legacy module. If the same target uses the new module for other paths, split targets (§3.1) | If "Include", add additively in a minor version then migrate that path. If "Exclude", consumer migrates to another library or removes the path (ADR-025 (c)). Either way, a conclusion is required before archiving the legacy repo |
| J-2 | HTTP/2, gRPC | None (`api-migration.md` Appendix A) | N/A | Guide lists "No equivalent" |
| J-3 | QUIC | file_trans_system (default OFF `[R4-C74]`, `ASM-30`) | If any deployment enables it, keep only that deployment's QUIC path on legacy module | If "Include" (OpenSSL QUIC), migrate. If "Exclude", file_trans_system uses TCP path (ADR-025 J-3 default conclusion). If "Defer", that consumer stays on legacy module and archiving is deferred |
| J-4 | DTLS | None | N/A | Guide lists "No equivalent" |

## 5. Relationship Between Undecided Elements and Legacy Repository Archiving

### 5.1 Principles

- Consumers using undecided elements may remain on the legacy module until those decisions are reached (ADR-040, ADR-025 §3 Rev 3, `api-compatibility.md` §19 Constraint 11).
- Therefore, archiving the legacy repository (`REQ-MIG-17`) happens only after J-1 and J-3 are decided (§11.2 Condition 2; if blocked, §11.3).

### 5.2 Narrowing the Scope of Remaining Paths

- Judgment: Even consumers with an undecided path migrate their remaining paths. Splitting the undecided path into a separate target results in both modules coexisting in one executable (§3). If the coexistence test fails, the entire consumer stays on the legacy module until the decision.
- Targets: file_trans_system (if a deployment enables QUIC), messaging_system (if `http_facade` is a server).

### 5.3 Verification Sequence

1. `ASM-30`: Are there deployments enabling file_trans_system QUIC or monitoring_system HTTP/UDP paths (W-02)?
2. `PV-42`: Is messaging_system's `http_facade` call a server?
3. J-3: Always run the `ASM-30` check (ADR-025 J-3 Rev 4). If no deployment enables QUIC, close immediately with ADR-025's default conclusion (c) Exclude. In this case, do not run `PV-29` (OpenSSL QUIC prototype); the prototype is used only to decide (b) when a deployment exists. If a deployment exists, (b) OpenSSL QUIC if `PV-29` passes, or (d) Defer if it fails.
4. J-1 (ADR-025 J-1 Rev 4, two stages): Stage 1 always opens once `PV-42` completes. If neither HTTP server nor compression is used, close immediately with default conclusion (c) Exclude without waiting for Stage 1 completion. Proceed to Stage 2 only when usage exists, deciding after ADR-025's "first stage" (runtime, TLS, HTTP/1.1 client, and WebSocket tests passing—not a phase number of the detailed plan) completes and `PV-32`'s server-side MUST count is known.
5. Record decision results in a new ADR even when closed by default conclusion (ADR-025 §3 Rev 4). When both close as Exclude with their new ADRs recorded, §11.2 Condition 2 becomes true. Triggers and default conclusions for decision gates are defined by ADR-025 and followed here (V2 Judgment J7). If ADR-025 changes, re-align this section.

## 6. Consolidated Behavior Change List (X-07)

### 6.1 Sources and Consolidation Rules

- Sources: `api-migration.md` Appendix B (B-1–B-24, C-01–C-33; C-34–C-36 communicated separately by team-lead), `api-compatibility.md` §11 (Rev 15; design outcomes of B rows and C-01–C-36), `tls-and-protocols.md` §19 (§19.2 TLS disabled, §19.3 compatibility field mapping, §19.4 shutdown outcomes), `tls-protocol-security.md` Appendix (suspected defect mapping table).
- Original IDs are preserved. Where columns diverged between sources, design documents (`api-compatibility.md` §11, ADRs) are authoritative and the resolved discrepancies are recorded in §6.4.
- "How Detected" follows the four categories in `api-compatibility.md` §11: Compile Error (including CMake configure/link failure), Warning (compiler warning), Runtime Error (`Result` error, error callback, creation failure, diagnostic termination), and **Not Detectable**. Rows where nothing reaches consumer code and only runtime logs or counters show the change are placed in "Not Detectable" with "(log/counter only)" appended (B-23, C-19, C-32). Non-applicable rows are marked "N/A".
- Affected consumers list only those with R4 evidence. Without evidence, write "Needs verification". Test IDs come from `test-plan.md` §9.2 (version received through C-33, plus later updates).
- "How Detected" and "Tests" are distinct axes. The former is how a consumer leaving legacy code untouched observes the change; the latter is what verifies that behavior in the new module (`REQ-MIG-07` requires a test per row). Thus "N/A" rows also carry tests (C-29, B-10).
- Count: 24 B rows (B-1–B-24) + 36 C rows (C-01–C-36) = 60 rows. Since C-25 is merged into B-20 (`api-compatibility.md` Rev 2), the effective count is 59 rows.

### 6.2 Consolidated List

| ID | What Changes | How Detected | Affected Consumers | How to Check | Tests |
|----|--------------|--------------|--------------------|--------------|-------|
| B-1 | Send limit: immediate error on saturation without blocking. Compatibility path also disconnects (C-02) | Runtime Error | All code consumers calling `send`: pacs_system `[R4-C79]`, database_server & common_game_server `[R4-C32]`, file_trans_system & pacs_bridge (`send_packet` `[R4-C97]`, `[R4-C98]`), messaging_system `[R4-C45]`. Return-value handling needs verification (`ASM-23`, `PV-44`) | Return-value handling at `send`/`send_packet` call sites | TST-SIM-08, TST-API-13 |
| B-2 | Overlapping writes eliminated (per-connection serialization) | **Not Detectable** | pacs_system (copy patch `[R4-C04]`, `[R4-C05]`). Other consumers need verification | §6.3 | TST-INT-04 |
| B-3 | Write failure after acceptance delivered as error callback followed by disconnection notice | Runtime Error | Consumers registering error callbacks: pacs_bridge, file_trans_system, database_server, messaging_system `[R4-C46]` | Whether error callback body tolerates increased frequency | TST-INT-07 |
| B-4 | tcp facade `timeout` applied or returns creation error | Runtime Error | `tcp_facade::create_client` users: pacs_system `[R4-C45]`, common_game_server examples `[R4-C65]` | `timeout` values passed | TST-CON-05, TST-UNIT-02, TST-SEC-03 |
| B-5 | `use_ssl=true` applies TLS or returns creation error. Baseline rejects with `-6` `[R4-C72]`. Package built with TLS disabled returns `operation_not_supported` (§19.2) | Runtime Error | common_game_server, pacs_system client, messaging_system HTTP `[R4-C71]` | Whether passed certificate paths and verification values are valid | TST-INT-18, TST-INT-19 |
| B-6 | TLS client hostname verification | Runtime Error | pacs_bridge `[R4-C74]`, clients enabling TLS (pacs_system `[R4-C71]`) | Target hostname vs. certificate name | TST-INT-20 |
| B-7 | QUIC server certificate verification. Absent in first release (no QUIC), so this row arises only if QUIC is added at J-3. In the first release, consumers see C-24 | N/A (first release). Runtime Error after J-3 | file_trans_system (default OFF) `[R4-C74]` | At J-3 | J-3 (ID assigned then) |
| B-8 | HTTPS and `wss://` do not proceed in plaintext. No `secure_ws_*` aliases | Runtime Error or Compile Error | messaging_system HTTP `.use_ssl` `[R4-C71]`. `wss://` usage needs verification | Search URL schemes and aliases | TST-INT-18 |
| B-9 | TLS client `start` is non-blocking. Merged into B-22 (`api-compatibility.md` §11.1 Rev 8). Handshake timeout expiry is `handshake_timeout` in `network.tls` | Compile Error (`secure_messaging_client` removed, same as B-22) | pacs_bridge `[R4-C67]`, `[R4-C74]` | Same as B-22 | TST-SIM-15, TST-SIM-26 |
| B-10 | Server listen address. Compatibility facade keeps IPv4 all-interfaces (`0.0.0.0`), not broadened to dual-stack. New API binds only to the given address (`api-compatibility.md` §11.3 "Unclassified Rows", Rev 8) | N/A (no change on compatibility path; unclassified row). Visible in source when migrating to new API because address is written explicitly | TCP servers: pacs_system, database_server, common_game_server `[R4-C44]`, file_trans_system `[R4-C97]` | Address passed when migrating to new API (§8.3) | TST-INT-17 |
| B-11 | Receive chunk size not guaranteed | **Not Detectable** | pacs_system, file_trans_system `[R4-C68]`, common_game_server `[R4-C69]` | §6.3 | TST-SIM-06, TST-INT-08 |
| B-12 | Idle connection cleanup. Defaults set by runtime/security design | Runtime Error | Servers holding long-lived quiet connections. Needs verification | Max silent duration of connections | TST-SIM-03 |
| B-13 | Server connection count cap. Excess connections closed immediately on accept | **Not Detectable** | Four TCP servers (same as B-10) | §6.3 | TST-SIM-09 |
| B-14 | Read pause instead of session stop at receive queue limit | **Not Detectable** | All receiving consumers | §6.3 | TST-SIM-07 |
| B-15 | `stop` inside a callback returns immediately | **Not Detectable** | pacs_system (dedicated close thread `[R4-C63]`) | §6.3 | TST-SIM-14, TST-INT-13 |
| B-16 | Deterministic session and callback outcomes after stop | **Not Detectable** | pacs_system `[R4-C75]`, `[R4-C106]` | §6.3 | TST-INT-14, TST-LIFE-04 |
| B-17 | Intentional leaks during static destruction removed | **Not Detectable** | file_trans_system `[R4-C50]` | §6.3 | TST-LIFE-08, TST-LIFE-01 |
| B-18 | Session header comments updated to byte stream | **Not Detectable** (no behavioral change) | None | §6.3 | TST-API-06 |
| B-19 | `Result` is always the common type | Compile Error (only code using custom `Result` members) | Macros no longer needed in file_trans_system `[R4-C16]`, database_server `[R4-C24]`. pacs_system shim `[R4-C40]` | Search custom `Result` member usage | TST-API-03 |
| B-20 | `stop()` and `abort()` drop queued data and do not send `close_notify`; only `close()` sends it (C-25 merged) | **Not Detectable** | `stop()` in destructors: database_server, file_trans_system `[R4-C77]`. pacs_system shutdown order `[R4-C75]` | §6.3 | TST-SIM-13, TST-SIM-25 |
| B-21 | Setters callable anytime, effective for events after return | **Not Detectable** | pacs_system `[R4-C62]` | §6.3 | TST-SIM-12 |
| B-22 | `start()` and connection initiation are all non-blocking. `secure_messaging_client` removed | Compile Error | pacs_bridge `[R4-C74]`, `[R4-C98]` | Code waiting for connection completion (`[R4-C67]`) | TST-SIM-15, TST-INT-29 |
| B-23 | Inner `wait_for_stop()` returns immediately with a warning log | **Not Detectable** (log only) | pacs_system (`wait_for_stop` override `[R4-C51]`). Call context needs verification (`PV-50`) | §6.3 | TST-SIM-14, TST-SIM-16 |
| B-24 | Callback exceptions caught and only that connection closed | Runtime Error | Needs verification | `throw` and throwing calls inside callbacks | TST-SIM-17 |
| C-01 | No error/disconnection notice for connections ended by stop (`stop()`, execution environment destruction) | **Not Detectable** | pacs_system (cleanup `[R4-C76]`), common_game_server (session map `[R4-C64]`). `PV-40` | §6.3 | TST-SIM-13 |
| C-02 | Compatibility path saturation: reject + disconnect | Runtime Error | Same as B-1 | Same as B-1 | TST-SIM-08, TST-API-13 |
| C-03 | Facade return type `Result<shared_ptr<...>>` | Compile Error | database_server, common_game_server, messaging_system `[R4-C39]`. Absorbed by shim in pacs_system `[R4-C40]` | Lines assigning return value to `shared_ptr` | TST-API-01 |
| C-04 | Repeated `start`. While active (connecting or connected): same target succeeds (no-op), different target returns `already_exists`. On an ended client (after stop, or once connection is determined to end, including calls inside disconnection notice): starts a new connection regardless of whether `stop` was called; no silent no-op success. The first notice of the new connection arrives only after the prior connection's disconnection notice returns (ADR-042 §2 Rev 1, ADR-043 Rev 4, `api-compatibility.md` C-04 Rev 8) | Runtime Error (when active with different target) | pacs_system calls `start` after creation `[R4-C65]`; whether target matches needs verification (`PV-43`). messaging_system reconnect calls `start` again on the same client `[R4-C66]`. That it is invoked from an executor task or `std::thread` without `stop` after disconnection notice was verified from source by V2 review (V2-A-01) and API design (ADR-042 Rev 1), awaiting research claim registration. This path establishes a new connection under the "ended client" rule. Legacy module behavior on the same path is recorded by `PV-43`; if legacy also established a new connection, the consumer sees no change | Compare `start` args with creation config. For messaging_system, verify in §4.3 Step 3 via consumer test that auto-reconnect receives a new connected notice after peer disconnect | TST-INT-29 |
| C-05 | `messaging_session` deprecated, setter return type `VoidResult` | Warning. pacs_system disables warnings `[R4-C45]`: changelog only in that case | pacs_system `[R4-C96]`; file_trans_system & pacs_bridge use concrete session `[R4-C97]`, `[R4-C98]` | Setter return-value usage | TST-API-14, TST-API-05 |
| C-06 | Error categories change to `network.runtime`, `network.tls`, `network.http1`, `network.websocket` (names tentative, fixed at first release, ADR-048 §1); numeric values and `message()` strings change. Compare via `error_kind` | **Not Detectable** | 4 error-callback consumers `[R4-C46]`. `ASM-22`, `PV-49` | §6.3 | TST-UNIT-22 |
| C-07 | Legacy-style thread structure: 1–3 threads per component (loop, pool on first need, reaper on first need). No shared pool | **Not Detectable** | Facade users: pacs_system, database_server, common_game_server, messaging_system `[R4-C32]` | §6.3. Load test (`api-compatibility.md` §19 Constraint 10) | TST-INT-30 |
| C-08 | Releasing last handle of legacy-style component in its own callback (F1), or reaper cycle between two legacy-style components (F3) → diagnostic then termination | Runtime Error (process termination) | Needs verification (`ASM-31`, `PV-41`) | §9.2 | TST-LIFE-10 (F1), TST-LIFE-12 (F3) |
| C-09 | Concrete classes, asio constructors, `network_system::initialize`, pool manager removed (QUIC read under C-24, §6.4) | Compile Error | file_trans_system `[R4-C97]`, pacs_bridge `[R4-C98]`, `[R4-C48]` | Guide §13.2 | TST-API-14 |
| C-10 | Moving to shared runtime serializes callbacks on the same runtime (N=1) | **Not Detectable** | Only consumers migrating to runtime form | §6.3 | TST-INT-30 |
| C-11 | New package, target, file names, and install root | Compile Error (configure/link) | 7 code consumers, dicom_viewer `[R4-C30]`, vcpkg-registry `[R4-C88]` | Per-consumer CMake lines in guide | TST-API-08, TST-BLD-02 |
| C-12 | `namespace network_system` removed | Compile Error | monitoring_system (default OFF) `[R4-C41]` | - | TST-API-14 |
| C-13 | Forward declarations preceding real headers become ambiguous with inline namespace | Compile Error | Needs verification (`ASM-32`, `PV-45`). database_server has a note in survey table without claim ID | Replace with `fwd.h` include | TST-API-14 |
| C-14 | `thread_pool_interface`, `basic_thread_pool` deprecated | Warning | file_trans_system `[R4-C97]` | - | TST-API-14 |
| C-15 | Virtual functions with default implementations added to interfaces | **Not Detectable** | pacs_system (`tls_server`, `tls_session` `[R4-C51]`). `PV-48` | §6.3 | TST-API-02 |
| C-16 | Server callback not invoked for event kinds that have a per-session callback set | **Not Detectable** | pacs_system (server callback `[R4-C44]` and per-session callback replacement `[R4-C96]`). `PV-48` | §6.3 | TST-SIM-12 |
| C-17 | Previously ignored config fields now honored or return creation error | Runtime Error (creation `Result`) | Overlaps B-4. messaging_system `ping_interval` `[R4-C66]` (C-30) | Field values passed | TST-SEC-03, TST-UNIT-02 |
| C-18 | Non-empty `cipher_list` or unknown `tls_version` string → creation error | Runtime Error | common_game_server passes `"TLSv1.3"` `[R4-C71]` (accepted value). `cipher_list` usage needs verification | Strings passed | TST-UNIT-02 |
| C-19 | Compatibility `verify_certificate=false` routes to `insecure_no_verification` context with warning log and counter per creation | **Not Detectable** (log/counter only: warning log and SC-74 counter) | pacs_system client `[R4-C71]` (value needs verification). pacs_bridge follows same path via guide (§8.4) | §6.3 | TST-INT-31 |
| C-20 | HTTP/1.1 response bare LF rejected | Runtime Error | HTTP client users: file_trans_system `[R4-C97]`, messaging_system `[R4-C32]`. Peer server response format needs verification | Peer server responses | TST-UNIT-13 |
| C-21 | Sending protocol fields containing forbidden characters returns `invalid_argument`, keeping connection alive | Runtime Error | HTTP/WebSocket consumers. Provenance of field values needs verification | Lines putting external input into fields | TST-UNIT-09, TST-CNF-06 |
| C-22 | In release builds, `SSLKEYLOGFILE` environment prevents TLS context creation (`secure_transport_unavailable`) | Runtime Error | Deployment environments of all TLS consumers. Needs verification | Deployment env vars | TST-SEC-08 |
| C-23 | Connected notice for TLS connections delivered after handshake and verification | Runtime Error (on failure) | TLS consumers `[R4-C71]`, `[R4-C74]` | Code sending immediately in connected notice | TST-SIM-33 |
| C-24 | Facades and classes for undecided protocols (QUIC, HTTP server, compression) absent in first release | Compile Error | file_trans_system QUIC `[R4-C74]`. messaging_system `http_facade` role needs verification (`PV-42`) | §4.4 | TST-SEC-09 |
| C-25 | Merged into B-20 | - | - | - | (B-20) |
| C-26 | TLS session resumption disabled by default | **Not Detectable** | TLS consumers | §6.3 | TST-INT-26 |
| C-27 | TCP client `timeout` (default 30s) applied for the first time as connection establishment deadline | Runtime Error (`connect_timeout`) | Same as B-4 | Whether any connections take >30s | TST-SIM-36 |
| C-28 | Send saturation byte accounting includes framing and TLS expansion | Runtime Error (`send_queue_full` arrives earlier) | Same as B-1 | Consumers sending near the limit | TST-API-13 |
| C-29 | `operation_cancelled` error notice on `abort()` (both plaintext and TLS) | N/A (new member, does not affect legacy code; new callers see it in error callback) | None. Legacy code receives the internal disconnect reason on internal closes (saturation close is C-02). If consumer subclass has a member with the same name, see C-15 | Error callback in new code calling `abort()` | TST-SIM-34, TST-SIM-25 |
| C-30 | WebSocket `ping_interval` (default 30s) actually sends Ping; negative value is creation error | **Not Detectable** | messaging_system (sets it `[R4-C66]`), common_game_server WebSocket `[R4-C32]` | §6.3 | TST-SIM-36 |
| C-31 | TLS minimum version. Compatibility TCP facade TLS uses `standard` (1.2+, 1.3 preferred); new API TCP TLS defaults to `messaging` (1.3). Legacy module reads as 1.3-only for `secure_messaging_client/server` and 1.2-based for unified client (suspected, `[R2-C75]`) | Runtime Error (connecting to a 1.2-only peer with new API default fails handshake with `network.tls` `protocol_version_mismatch`). Compatibility path widens accepted versions so does not surface as failure | TLS client pacs_bridge `[R4-C74]` when migrating to new API. Peer version needs verification (`ASM-53`, U-4) | TLS versions accepted by peer servers | TST-INT-38 |
| C-32 | WebSocket server upgrade request for a path other than configured `path` (default "/") returns 404 then closes (SC-54). Legacy behavior not in survey | **Not Detectable** (server side: log/metrics only). Client side sees Runtime Error `network.websocket` `handshake_rejected` | common_game_server WebSocket `[R4-C32]` (whether server and `path` value need verification) | §6.3 | TST-SIM-37 |
| C-33 | HTTP client `timeout` (default 30s) applies to both connection establishment deadline and response header reception (SC-20, SC-83). Legacy behavior not in survey | Runtime Error (`connect_timeout` or `network.http1` `timeout`) | `http_client` users: file_trans_system `[R4-C97]`, monitoring_system (default OFF) `[R4-C41]`. messaging_system HTTP `[R4-C71]` `timeout` config needs verification | Whether any requests take >30s for response headers | TST-SIM-36 |
| C-34 | Non-positive values for compatibility numeric fields whose legacy validation was not surveyed return creation error `invalid_argument`: HTTP client `timeout` <= 0, TCP pool `pool_size` <= 0, pool `acquire_timeout` < 0 (`api-compatibility.md` §10.5 Rev 9, ADR-050 §4). Behavior change only if legacy implementation accepted those values. The other three in the same table are not changes: TCP `timeout` <= 0 was also rejected by legacy (`R2-C21`); `ping_interval` == 0 and `acquire_timeout` == 0 map to named disable / infinite wait preserving legacy semantics (no Ping `R2-C47`, infinite wait `R2-C44`) with a warning log and SC-74 counter per creation | Runtime Error (creation failure) | Needs verification. `http_client` users: file_trans_system `[R4-C97]`, monitoring_system (default OFF) `[R4-C41]`. TCP pool is not in the survey usage table (`[R4-C32]`, `PV-42`). No consumer in survey passes 0 or negative to these fields | (1) Search: find lines setting HTTP client `timeout`, `pool_size`, `acquire_timeout`, `ping_interval` in consumer code and config files (including env var defaults and test fixtures), and determine if 0/negative or externally supplied; if external, ask owner for allowed range. (2) Verify legacy 0 semantics: statically read and test 784f226 handling of HTTP client `timeout` <= 0, `pool_size` <= 0, `acquire_timeout` < 0 (`PV-52`, `ASM-35`, W-25); if legacy rejected them, this row shrinks to "no change". (3) For `ping_interval`/`acquire_timeout` == 0, check remaining sites in Step 4 via SC-74 counter "compatibility fields mapped to disabled" (§8.2) | TST-SEC-04 (0 and negative on legacy compat fields), TST-SIM-36, TST-INT-39 (actual field application) |
| C-35 | Observer `on_disconnected` reason string (`optional<string_view>`) carries only the error value's `message()` (fixed per value) and not the peer's WebSocket Close reason text (`api-compatibility.md` §11.2 Rev 13, ADR-050 §5). Legacy value not in survey; behavior change only if legacy passed the Close reason | **Not Detectable** (code runs identically, only string content differs). Needs verification (`PV-40`) | Observer-style client consumers: messaging_system (`websocket_transport.cpp`, `http_transport.cpp`), common_game_server (example client) `[R4-C45]`. API design reported from source that messaging_system forwards this string to its disconnect handler, awaiting research claim registration | §6.3 | TST-SIM-39 |
| C-36 | Component `stop()` called from an inner thread (inside a callback) initiates stop and returns success without waiting. Success means "stop accepted"; completion is checked from an outer thread via `try_wait_for_stop()` (`api-compatibility.md` §11.2 Rev 15, ADR-049 §4). Legacy implementation reads as waiting for its own `run()` thread to exit (suspected deadlock, `R1-C155`(b)). Return-value counterpart of B-15 (immediate return) | **Not Detectable** (code runs identically; only code assuming stop is finished upon return frees resources prematurely) | No in-callback `stop()` confirmed in surveyed consumers. pacs_system closes sessions on a dedicated thread `[R4-C63]`. API design verified from source that messaging_system calls `stop()` only in user-invoked `disconnect()`, awaiting research claim registration. Remaining consumers via `PV-50` | §6.3 | TST-SIM-14, TST-INT-13 |

Counts by How Detected (59 effective rows): Compile Error 9 (B-19, B-22, C-03, C-09, C-11, C-12, C-13, C-24; B-9 follows B-22), Compile or Runtime Error 1 (B-8), Warning 2 (C-05, C-14), Runtime Error 21 (B-1, B-3, B-4, B-5, B-6, B-12, B-24, C-02, C-04, C-08, C-17, C-18, C-20, C-21, C-22, C-23, C-27, C-28, C-31, C-33, C-34), N/A 3 (B-7 first release, B-10 compatibility path, C-29), **Not Detectable** 23 (B-2, B-11, B-13, B-14, B-15, B-16, B-17, B-18, B-20, B-21, B-23, C-01, C-06, C-07, C-10, C-15, C-16, C-19, C-26, C-30, C-32, C-35, C-36; among these, B-23, C-19, C-32 are log/counter only). In Rev 3, C-19 moved from "Log" raising the count from 20 to 21; Rev 7 added C-35 and Rev 10 added C-36, bringing it to 23.

### 6.3 Verification Procedure for "Not Detectable" Rows

Before migrating a consumer (§4.3 Step 1), execute each row below against that consumer's migration-start commit (§4.1.7). Record the result as "N/A" or "Applicable + Action", and **record evidence in either case**. Records without evidence count as "Unverified".

The determination method varies by row (choosing the method is a judgment). Do not mark semantic or operational rows that cannot be caught by pattern search as "N/A" based solely on 0 search hits (V2-E-14).

| Determination Method | Meaning | Required Evidence |
|----------------------|---------|-------------------|
| Search | Find candidates with W-05 script patterns and have a human judge each candidate | Pattern, hit count, file:line and judgment per candidate |
| Review | Search only narrows candidates; a human reads the relevant callback/function bodies to judge | List of file:line read and rationale |
| Test | Add a test to consumer Step 3 to determine | Test name and result |
| Owner Answer | Requires operational values or peer-system info; ask consumer owner (or peer-system owner) | Question, respondent, answer |

| ID | Determination Method | What to Search / Check | What Indicates Applicability | Action When Applicable |
|----|----------------------|------------------------|------------------------------|------------------------|
| B-2 | Search | Consumer write-serialization workarounds (provider copy patch files, consumer lock around `send`) | Patch or workaround exists | Works if left in place; remove in Step 5. For pacs_system, provide along with X-5 results as evidence to close SOUP item (SOUP-006) |
| B-11 | Review + Test | Receive callback body | Parses using only bytes from a single callback without an accumulation buffer carrying partial frames to the next callback (drops on parse failure) | Add an accumulation buffer. common_game_server is a candidate `[R4-C69]` (`ASM-25`). Test: add a test to that consumer's Step 3 driving the consumer parser with a peer sending 1 byte at a time. Run this test even if Review concludes "N/A" (judgment: parsers are hard to judge by reading) |
| B-13 | Owner Answer + Search (config) | Expected concurrent connection count (config, docs) | Expected value exceeds new default cap (`REQ-SEC-04` row 1) | Raise cap via config (`ASM-54`) |
| B-14 | Review | Blocking calls inside receive callback (file/DB I/O, `sleep`, long locks) | Callback can block for long periods | Behavior is slowdown rather than disconnect. Move to offloading if throughput expectations exist |
| B-15 | Search + Review | `stop()`/`close()` inside callbacks and dedicated close threads | Assumes in-callback `stop()` blocks until stop completes and frees resources immediately after | Free after `wait_for_stop()` on an outer thread. pacs_system's close thread `[R4-C63]` still works if kept |
| B-16 | Search | Fixed sleeps after `stop()`, lines clearing callbacks to `nullptr` | Present | Works if kept; removal is optional |
| B-17 | Search | Static storage duration objects owning components; network entries in sanitizer suppression files | Static object holds component or execution environment | Static storage duration for execution environment/runtime is unsupported (`api-compatibility.md` §17). Move ownership to `main` scope. Remove suppression entries (`[R4-C50]`) |
| B-18 | Search | "length-prefixed" expectations in consumer comments/docs | Code expecting length prefixing | Expected none (implementation did not behave that way `[R4-C101]`). If present, it is a consumer framing defect |
| B-20 | Search + Review | `stop()` right after `send`, `stop()` inside destructors `[R4-C77]` | Flow requires final message delivery to peer before ending with `stop()` | Call session `close()`, wait for disconnection notice, then `stop()`. TLS peers treat `stop()` as truncation |
| B-21 | Review | Setter calls while running | Expects new callback to receive events from just before the setter call | Change inside connected callback (effective from first receive, `REQ-API-25`) |
| B-23 | Search + Review | `wait_for_stop()` calls and overrides, calls inside functions invoked from callbacks | Frees resources after in-callback `wait_for_stop()` | Move to outer thread. Catch warning log in tests |
| C-01 | Review | Disconnection callback body | Performs cleanup (session map erasure, state update) only in that callback and expects it during stop | Perform cleanup directly after `stop()`. If `PV-40` flips to "emits notice", this row disappears |
| C-06 | Search + Owner Answer (ops tools) | Error callback body comparing with `==`, `category()`, `value()`, `asio::error`, `std::errc`, `message()` strings; ops tools parsing log messages | Compares against specific value, category, or message text | Switch to `error_kind` conditions. Update ops tool patterns (`PV-49`) |
| C-07 | Owner Answer + Test | Number of compatibility facade components in a process | High component count makes thread count an issue | Migrate to runtime form after load test (`TST-INT-30`) |
| C-10 | Review | (When migrating to runtime form) One component's callback waiting on another component's callback (`promise`, condition variable `[R4-C67]`) | Callbacks wait on each other within the same runtime | Increase loop count or move wait to an outer thread |
| C-15 | Search | Member names of consumer classes inheriting interfaces | Same name/signature as `close`, `abort`, `try_wait_for_stop`, `set_writability_callback`, `bound_endpoint`, `pause_receive`, `resume_receive`, or the 5 session setters | Rename or confirm intentional override (`PV-48`) |
| C-16 | Search + Review | Code registering both server callbacks and per-session callbacks | Relied on server callback also handling events for sessions with per-session callbacks | Move that handling into the per-session callback |
| C-19 | Search + Owner Answer | `verify_certificate` (or `verify_cert`) value in compatibility TLS config and its config path | `false` can be passed | Follow §8.4 procedure. If remaining with verification disabled, record consumer in AR-05. Record SC-74 counter value in Step 4 (§8.2) |
| C-26 | Owner Answer | TLS reconnect frequency | Frequent reconnects make handshake cost an issue | Enable resumption (carries AR-09 operational responsibility) |
| C-30 | Owner Answer (peer system) | WebSocket `ping_interval` config and peer Ping handling | Peer cannot handle Ping or expects 0 | Explicitly set `ping_interval=0` (disabled) |
| C-32 | Search (including other repos) + Owner Answer | `path` config at WebSocket server creation; connection URL paths of clients (including other repos) connecting to that server | Server leaves `path` unset (default "/") or client connects to a different path | Match server `path` to client path or fix client URL. Check server 404 metric is 0 in Step 4 |
| C-35 | Review (784f226) + Search | (1) 784f226 shutdown path: inspect what reason string is passed to observer `on_disconnected` (whether WebSocket Close reason text is included). This is a `PV-40` item and is not repeated per consumer. (2) Consumer: find uses of the reason string received by `on_disconnected` (observer) and disconnection callbacks (non-log UI display, parsing, comparison, forwarding to upper handlers) | (1) Legacy passed Close reason AND (2) consumer uses the string outside logging | Switch that usage to Close code or `error_kind`. If any consumer is affected, notify API design under ADR-050 §5 revisit condition (option to pass text-sanitized Close reason). If (1) did not pass it, this row is no change |
| C-36 | Search + Review | Component `stop()` calls inside callback bodies or functions called from callbacks (same pattern as B-15/B-23 search); resource deallocation, owner destruction, or component recreation immediately following; conditionals interpreting return value as "stop complete". Check `PV-50` consumer results first | Assumes stop completion after in-callback `stop()` and frees or recreates resources | Move post-stop handling to an outer thread after `try_wait_for_stop()` (or `wait_for_stop()`). Inside the callback, only call `stop()` and return. Include as an example in guide item 8 (Stop and Lifecycle) |

B-10 was removed from this table in Rev 5 because compatibility-path behavior no longer changes. Servers migrating to the new API specify their address directly per §8.3.

### 6.4 Discrepancies Resolved Between Sources

| Row | Discrepancy | Resolution in This Document | Current Status |
|-----|-------------|-----------------------------|----------------|
| B-7 | Requirements Appendix B described certificate verification in "Old/New behavior" but listed "Compile Error (QUIC class removed, C-09)" in "How Detected". `api-compatibility.md` §11.1 also listed "QUIC class removed" as new behavior | QUIC is undecided (J-3) (ADR-025 §3 Rev 3). In the first release consumers see C-24; B-7's verification change arises only if QUIC is added at J-3. Marked "N/A (first release)" | Resolved (`api-compatibility.md` Rev 5, Requirements Appendix B) |
| C-09 and C-24 | C-09 included "QUIC classes", while C-24 is the absence of undecided protocols (including QUIC) | Read QUIC under C-24 | Resolved (Rev 5) |
| C-07 | Requirements Appendix B and `api-compatibility.md` §11.2 said "1 loop + 1 pool per component (tentative)", while `api-compatibility.md` §5 and ADR-041 §2 (Rev 3) say 1–3 | Written as 1–3 | Resolved (Rev 5, Appendix B) |
| C-08 | Requirements Appendix B listed only F1, while `api-compatibility.md` §11.1 included F3 | Included F3 | Resolved (Appendix B) |
| B-9 | Requirements Appendix B said "Follows B-22 (not separate in §11)", while test plan §9.2 attached its own tests to B-9 | Keep row; How Detected follows B-22; tests per §9.2 | Resolved (B-9 row in `api-compatibility.md` §11.1 Rev 8, merged into B-22) |
| B-20, C-25 | Test plan §9.2 kept a separate C-25 row (`TST-SIM-25`) and attached only `TST-SIM-13` to B-20 | Attach both tests to B-20 | Resolved (test plan R-05 applied) |
| C-27–C-33 | Missing from Requirements Appendix B and test plan §9.2. C-31–C-33 had no IDs | Added to list | Resolved (Appendix B and §9.2 updated through C-33) |
| X-07 scope | Requirements Index §3.2 stated Appendix B had "19 rows" | Consolidated 57 rows (56 effective at the time) | Resolved (§3.2 updated to C-01–C-33) |
| C-19 | `api-compatibility.md` §11.1 wrote "Not a runtime error; warning log and counter", which did not fit the 4 categories. The draft created a 5th category "Log", while B-23 with the same nature was under "Not Detectable" (V2-B-15) | Returned to the 4 categories and classified as "Not Detectable (log/counter only)". Added row to §6.3 | Reconciled (Rev 3) |
| B-10 | `api-compatibility.md` Rev 5 left B-10 in §11.2 ("Not Detectable" table) while writing "No change on compatibility path" in How Detected. Requirements Appendix B B-10 still said "Decided by IO doc" and "Not Detectable" | Classified per content as "N/A (compatibility path)" | Resolved (moved to `api-compatibility.md` §11.3 "Unclassified Rows" in Rev 8; Requirements Appendix B also updated to "No change on compatibility path") |
| C-29 | Draft listed How Detected as "N/A" and Tests as "None (handoff)". Test plan §9.2 attaches `TST-SIM-34`, `TST-SIM-25` | Not a discrepancy. How Detected is "N/A" per `api-compatibility.md` §11 C-29 ("new member, does not affect legacy code"), and Tests verify the new module's behavior per §9.2 (two axes in §6.1) | Reconciled |

### 6.5 Change Candidates Originally Without IDs

The draft placed three changes emerging from `tls-and-protocols.md` §19.3 and `tls-protocol-security.md` Appendix that lacked B/C rows as Candidates 1–3. `api-compatibility.md` Rev 5 assigned IDs and moved them to §6.2. No candidates remain here.

| Draft | Current ID | Basis |
|-------|------------|-------|
| Candidate 1: TLS minimum version | C-31 | TLS design §19.3, ADR-022 §3, `[R2-C75]` (static inference), reproduction experiment X-1 |
| Candidate 2: WebSocket server path mismatch 404 | C-32 | TLS design §19.3, SC-54 |
| Candidate 3: HTTP client `timeout` scope | C-33 | TLS design §19.3, SC-20, SC-83 |

Draft Candidate 3 listed messaging_system HTTP `[R4-C32]` as affected consumer. In row C-33, this was updated to `http_client` consumers (file_trans_system `[R4-C97]`, monitoring_system `[R4-C41]`), and messaging_system was downgraded to "Needs verification". `R4-C32` is a facade usage table, and whether messaging_system's HTTP usage is `http_client` or `http_facade` is determined by `PV-42`.

### 6.6 Mapping to Security Document Appendix (Suspected Defect Mapping Table)

X-07 also requires merging the mapping table from `tls-protocol-security.md` Appendix. Rows in that table are "legacy defects", and behavior changes are the result of requirements preventing those defects. The mapping is as follows:

| Appendix Row (Claim) | In Consolidated List | Notes |
|----------------------|----------------------|-------|
| Missing QUIC certificate verification (`R2-C80`) | B-7, C-24 | J-3 |
| Missing hostname verification / SNI (`R2-C79`) | B-6 | |
| `wss://` plaintext, `secure_ws_*` aliases (`R2-C81`, `R2-C109`) | B-8 | |
| Plaintext default, unused TLS config struct (`R2-C82`, `R2-C77`) | B-5, C-17. Plaintext default itself does not change (D10, §8) | `tls_config` is S3 (§19.3) |
| Inconsistent TLS minimum version (`R2-C75`) | C-31 | X-1 |
| `verify_peer` semantics vary by transport (`R2-C111`) | B-5, B-6, C-19 | Fixed to one meaning |
| Unused gRPC channel TLS config (`R2-C113`), h2c/Insecure (`R2-C40`), gRPC stubs (`R2-C40`, `R2-C42`) | C-24 (J-2) | No consumers |
| Use-after-free in HTTP/1.1 server limit path (`R2-C112`) | No behavior change (defect fix). Server is J-1 | X-2 |
| WebSocket length integer overflow (`R2-C114`) | No behavior change (defect fix) | X-3 |
| Stack access after TLS handshake timeout (`R2-C116`) | B-9 | X-4 |
| Overlapping writes (`R2-C88`, `R4-C103`, `R1-C161`) | B-2 | X-5 |
| Unenforced send backpressure (`R1-C161`, `R2-C88`) | B-1, C-02, C-28 | |
| No idle cleanup / timeouts (`R2-C91`) | B-12, C-27 | |
| Unused rate limiter (`R2-C90`) | No behavior change (generic limiter not required) | |
| No connection count cap (`R2-C89`, `R2-C49`) | B-13 | |
| HTTP/2 limits (`R2-C86`, `R2-C117`) | C-24 (J-2) | |
| HTTP parser validation (`R2-C83`, `R2-C84`) | C-20, C-21 (client parser). Server is J-1 | |
| Decompression output cap (`R2-C87`) | C-24 (J-1) | |
| QUIC address validation, DTLS cookie (`R2-C93`, `R2-C94`) | C-24 (J-3, J-4) | |
| Listener ignores bind address (`R2-C110`) | B-10. Compatibility TCP server config has no address field (§19.3) | Address mandatory in new API |
| CI gates, Windows tests (`R2-C67`–`C70`) | No behavior change (verification system) | |

## 7. Relationship Between Pre-Verification and Assumptions

### 7.1 PVs Required Before Migration

| PV | Role in Migration | Must Complete By | Where This Plan Changes Based on Result |
|----|-------------------|------------------|-----------------------------------------|
| PV-40 | Consumer impact of C-01; legacy reason string for C-35 (Rev 13) | Before Phase 6 start | If "emits notice", C-01 disappears and §6.3 loses a row. If legacy did not pass Close reason, C-35 becomes no change |
| PV-41 | `ASM-31`, C-07 thread count | Before API freeze (hard to reverse) | §7.2 `ASM-31`, §9 |
| PV-42 | Corpus, C-03 edit line count, `http_facade` role (J-1 trigger) | Before API freeze | §4.4, §5.3. If return type changes, C-03 and "Changes Needed" in consumer table |
| PV-43 | C-04, auto-start (`ASM-24`) | Before Phase 6 start | Impact of row C-04 |
| PV-44 | `ASM-23`, `-Werror` | Before Phase 6 start | §7.2 `ASM-23`, `-Werror` column in consumer table |
| PV-45 | `ASM-32`, inter-consumer type boundaries, coexistence prototype | Before API freeze | §3.4, §4.2 order (migrate together if boundary exists) |
| PV-46 | Linkage form (reason for `/WHOLEARCHIVE` `[R4-C15]`, `[R4-C21]`) | Before API freeze | Build items in migration guide |
| PV-47 | pacs_bridge asio path deployments, file_trans_system public headers | Before pacs_bridge / file_trans_system slots in Phase 6 | Count of replacement paths in guide |
| PV-48 | pacs_system path prototype, C-15, C-16 | Before API freeze | If cast path fails, remove `messaging_session` name and expand pacs_system edit scope |
| PV-49 | `ASM-22`, C-06 | Before API freeze | §7.2 `ASM-22` |
| PV-50 | `wait_for_stop` override and call context, B-23. In-callback `stop()` and code assuming stop completion after it, C-36 (Rev 15) | Before API freeze | Impact of rows B-23 and C-36. If code assumes completion, update C-36 impact column and guide items |
| PV-52 | Legacy handling of 0/negative compatibility numeric fields (C-34, `ASM-35`) | Before Phase 6 start (before finalizing guide C-34 item) | If legacy rejected them or 0 meant disabled, drop those fields from C-34 |
| PV-51 | Whether legacy `http_client::get/post` etc. blocked and consumer expectations (file_trans_system `cloud_http_client`, monitoring_system `http_transport`) | Before finalizing guide (W-06), at latest before file_trans_system slot in Phase 6 | §13.2 `http_client` row and guide item 10. If blocking-dependent calls occur inside callbacks, add item to move those calls to user threads |

### 7.2 Contingency Paths When Counterexamples Disprove Assumptions

| Assumption | Counterexample | Path |
|------------|----------------|------|
| `ASM-22` No error-value comparisons | Consumer compares against asio constants, numeric codes, or strings (`PV-49`) | Promote C-06 from "Not Detectable" to a mandatory guide item (ADR-048 revisit condition). Add editing those comparison lines to that consumer's §4.3 Step 1 pass criteria. If comparisons live in public code exposed to the consumer's consumers, that consumer remains on the legacy module until the next major version (judgment) |
| `ASM-23` Return values checked | Sites discard `send` return values (`PV-44`) | That consumer does not advance to Step 4 until return-value handling is added in Step 3. If discarding is widespread and retries are common, return to ADR-044 to change the compatibility default to "reject only". If `-Werror` is absent, revisit `[[nodiscard]]` (ADR-044 §3) |
| `ASM-31` No in-callback release or cycles | Self-callback release or self-cycle (F1) exists | Migrate that consumer to the runtime form instead of legacy form (ADR-041 §4(1)). Releasing anywhere in runtime form is not F1 |
| Same | Mutual cycle between two legacy-form components (F3) exists | Changes D11 judgment. Escalate results to user (ADR-041 `PV-41`). Do not migrate that consumer meanwhile |
| `ASM-32` No preceding forward declarations | Forward declarations exist (`PV-45`) | Replace with `fwd.h` include where editable (C-13). If in a consumer's public header used by its consumers, migrate both in the same release. If uneditable, revisit the inline namespace decision (ADR-045) before API freeze |
| `ASM-34` UDP wire format | Legacy UDP adds framing and consumers intermix | New UDP wire-compatibility requirement needed (return to requirements). Until resolved, peer services communicating over UDP migrate simultaneously. Candidate: common_game_server `[R4-C65]` |
| `ASM-53` No reliance on plaintext default, verification off, or TLS 1.2 pin | pacs_bridge passes `verify_cert=false` | Follow §8.4. If a TLS 1.2-only peer exists, explicitly specify the `standard` profile for that connection (C-31, U-4) |
| `ASM-24` Repeated `start` has no error | Returns error in 784f226 (`PV-43`) | Changing the repeat rule to match is ADR-042's job. Migration plan rewrites impact of row C-04 |
| `ASM-25` No reliance on chunk boundaries | common_game_server lacks an accumulation buffer | Action per §6.3 B-11. Add 1-byte split test to that consumer's Step 3 pass criteria |
| `ASM-30` No deployments enabling default-OFF paths | Deployment exists | If QUIC, triggers J-3 (§4.4). If monitoring_system, migrate HTTP/UDP paths per guide (`http_client` moves to new `http_client`, §13.2; blocking expectation via `PV-51`) |
| `ASM-29` messaging_system fallback unused | Fallback (`GIT_TAG main`) is actually used | messaging_system becomes an unpinned consumer directly exposed to legacy default-branch changes. Add to §10.2 affected list |
| `ASM-21` Pinned SHA contract matches baseline | Differs | Failure sites in consumer pinned-commit build table (`REQ-MIG-15`) increase. Add distinction items to the guide |

## 8. Migration of Security Defaults (D10)

### 8.1 Starting Point Based on Recommendation

D10 is the main session's recommendation awaiting user confirmation (`scope.md` §6, V2 Judgment J1). This section is written on top of that recommendation. AR-02 and AR-04 listed under "Related Risk" below become accepted risks only after the user confirms D10; prior to confirmation, they are proposed risks awaiting acceptance.

| Item | Compatibility Layer (Legacy Spelling) | New API | Related Risk |
|------|---------------------------------------|---------|--------------|
| Plaintext | Plaintext when `use_ssl=false` (default) | `transport_security` mandatory, no default argument | AR-02 |
| `use_ssl=true` | TLS or creation error (never proceeds in plaintext) | - | - |
| Bind | Empty address = all interfaces. Applies to both config-only creation and `runtime&` overloads (T-08) | Address mandatory | AR-04 |
| Disable verification | `verify_certificate=false` → `insecure_no_verification`, warning log and SC-74 counter per creation | Single `insecure_no_verification` factory function | AR-05 |

Basis: `security-plan.md` §3.2, `api-compatibility.md` §14.1–§14.2, `tls-and-protocols.md` §19.1 T-01, T-02, T-08.

Note: Moving to the facade's `runtime&` overload is NOT a migration of security defaults. That overload also follows compatibility rules (plaintext default, empty address) (T-08). Migrating security defaults means moving to the "runtime-required factory functions" (`api-compatibility.md` §4.4).

### 8.2 Using Warning Logs and Counters During Migration

| Mechanism | What It Reports | Use in Migration |
|-----------|-----------------|------------------|
| Actual bind address info log (SC-51), `bound_endpoint()` | Whether a server bound to all interfaces | During consumer parallel operation (§4.3 Step 4), collect logs per server to build a list of "all-interface bind" servers. That list is the input to §8.3 |
| Verification-disabled context warning log and SC-74 counter | Number of TLS contexts created without verification | Build a list of consumers with non-zero counters in integration tests or production. Hold Step 4 pass if no AR-05 acceptance record exists for that consumer |
| Info log when `use_ssl=false` while TLS fields are non-default (§19.3) | Config file prepares TLS yet runs in plaintext | List for asking consumers why they remain on plaintext |

Judgment: These lists do not force consumers to migrate security defaults. Enforcement occurs only if D10 is confirmed differently from the recommendation. This plan scopes its work item to building the lists and handing them to consumer owners (W-14).

### 8.3 Path to the New API

1. Replace each consumer compatibility factory call (`tcp_facade::create_server`, `create_client`, etc.) with the runtime-required factory function, explicitly passing `transport_security` (explicit `plaintext()` if plaintext is used) and the bind address.
2. Choose the bind address by checking the actually required interfaces from the §8.2 logs.
3. Pass criteria (per consumer): 0 compatibility factory calls in consumer source, or a recorded rationale for each remaining call. SC-74 counter is 0 in integration tests, or an AR-05 acceptance record exists.
4. This path is new work (Conventions §6.1). It is separate from §4.3 migration steps and is not included in a consumer's Step 5 pass criteria. Judgment: including it would overturn the D10 recommendation (no consumer edits required) before user confirmation.

### 8.4 Consumer Disabling Verification: pacs_bridge

- Fact: pacs_bridge passes a `bool` to `secure_messaging_client(id, verify_cert)`. The value passed is not in the survey `[R4-C74]`. This class does not exist in the new module (S3, T-13).
- Procedure:
  1. Check the value passed and its configuration path (`ASM-53` verification work, W-02).
  2. If `true`, migrate to default `tls_client_context` + new API TLS client factory, or `tcp_facade` with `use_ssl=true`. Because hostname verification (B-6) applies for the first time, check the peer certificate name.
  3. If `false`, migrate to `tls_client_context::insecure_no_verification(...)` (§19.8). Warning log and SC-74 counter are emitted. Record this consumer in AR-05.
  4. Path to enable verification: pass the peer's CA via `ca_cert_path` (compatibility) or trust-anchor argument (new API). This is new work and the pacs_bridge owner's decision.
  5. If the peer only accepts TLS 1.2, the new API default (`messaging`, 1.3) will fail. Explicitly specify the `standard` profile (C-31).

### 8.5 If D10 Is Confirmed Differently from the Recommendation

| Alternative D10 Decision | What Changes | Migration Constraints |
|--------------------------|--------------|-----------------------|
| Plaintext as mandatory argument (type change) | Every compatibility factory call using plaintext changes; violates `REQ-API-02` (`api-compatibility.md` §14.1) | Breaking under §2.0 criteria, so requires a major version (`REQ-MIG-10`). The "migratable via source compatibility layer alone" classification in §2 disappears |
| Change plaintext default to TLS | Calls omitting `use_ssl` fail at creation due to missing certificate (Runtime Error) | New row in behavior change list. Affected: all consumers using plaintext facades |
| Change bind default to loopback | Servers expecting external traffic silently stop accepting external connections (Not Detectable on server side) | Ship a preceding warning release that logs warnings on empty addresses (`api-compatibility.md` §19 Constraint 12). Build the §8.2 list during the warning release, and change the default only after listed consumers record explicit addresses. Affected: TCP servers of pacs_system, database_server, common_game_server; UDP/WebSocket servers of common_game_server (`api-compatibility.md` §14.1) |
| Compatibility layer also requires TLS choice and bind address | Breaks D5 source compatibility; every consumer edits source | Rewrite §2 and §4.2 order |

## 9. Legacy-Form Creation Path (D11 Confirmed, 2026-12-07)

D11 (per-component execution environment, reaper mechanism, diagnostic termination for F1 and F3) was **confirmed by the user on 2026-12-07 (including U-12)**, establishing acceptance of the residual risk (`TH-53`, `AR-10`) from F1/F3 termination.

### 9.1 What Consumers Keeping Legacy Calls Encounter

| Item | Details | Basis |
|------|---------|-------|
| Threads | 1–3 threads per legacy-form component (1 loop, 1 pool worker on first name resolution/offloading, 1 reaper thread on first reaping of another component). A server that neither resolves nor reaps uses 1 | ADR-041 §2, `api-compatibility.md` §5, C-07 |
| Release from another execution environment's thread | Releasing the last handle inside another component's callback is reaped by that execution environment's reaper thread. Not forbidden | ADR-041 §3, core design ADR-009 3-10 |
| F1 | Releasing the last handle on its own execution environment's thread (including its own callback) or on the driving thread of a caller-driven runtime → diagnostic then process termination | `api-compatibility.md` §17 |
| F3 | Two legacy-form components hold each other's handles in callbacks forming a reaper cycle → detected, diagnostic then termination | Same location, ADR-009 3-10 |
| Exception handler | Legacy form has no slot for a callback exception handler | ADR-043 §4, `REQ-API-32` |

### 9.2 What Consumers Must Check

- `PV-41` lookup items (ADR-041 pre-verification): inside callback bodies or functions called from callbacks, check for component handle `reset()`, `= nullptr`, assignment of another `create_*` result, or destruction of an owning object; callbacks capturing their own component's `shared_ptr` by value; two legacy-form components capturing each other's `shared_ptr` in callbacks.
- Candidates visible in survey (facts only): pacs_system's callbacks capture the session itself and the consumer breaks the cycle `[R4-C76]`. Sessions are not components (server/client), so they are not direct targets of F1/F3 (judgment). Server callbacks capture `this` `[R4-C106]`. messaging_system calls `client_->start(host, port)` again on reconnect `[R4-C66]`; whether it replaces the handle is not in the survey. That reconnect starts from disconnection notice and calls `start` without `stop` from an executor task or `std::thread` was verified from source by V2 review and API design, awaiting research claim registration. Because it re-invokes `start` on the same client without releasing the handle, it is not an F1/F3 target (judgment). The new module handles this `start` as a new connection on an "ended client" (C-04). The `std::thread` used when no executor is present is a user thread, so it does not trip blocking rules (judgment).

### 9.3 Path to the Runtime-Passed Form

1. Consumer creates `execution_environment` and `runtime` in user-thread scope (e.g., `main`). Do not place in static storage duration (`api-compatibility.md` §17).
2. Switch creation lines to the `create_client(cfg, runtime&)` / `create_server(cfg, runtime&)` overloads (ADR-041 §1). Compatibility rules remain unchanged (§8.1 note).
3. Callbacks on the same runtime run in parallel only up to the loop count. With default N=1 they are serialized (C-10). Check §6.3 row C-10.
4. Pass criteria: 0 runtime-less creation calls in that consumer; thread count independent of component count (measured in consumer tests using the same method as `TST-INT-30`).

### 9.4 When `PV-41` Finds a Counterexample

| Counterexample | Procedure |
|----------------|-----------|
| Self-callback release or self-cycle (F1) | (1) Make migrating that consumer to §9.3 mandatory in §4.3 Step 3 (§7.2 `ASM-31`: releasing anywhere in runtime form is not F1). (2) Add that pattern as an example in the guide's F1 section. (3) Do not advance that consumer to Step 4 until migrated |
| Mutual cycle between two legacy-form components (F3) | (1) Escalate results to the user (D11), including the consumer's cycle location (file:line), consumer-side edit to break the cycle, and cost of migrating to §9.3. (2) Do not migrate that consumer until decided. (3) If D11 changes to "forbid all in-callback releases" (Option 4) or another option, rewrite §9.1 and §6 C-08. (4) If the user confirms the recommendation as-is, require breaking the cycle or migrating to §9.3 in §4.3 Step 3, and record the residual risk under `TH-53` accepted risk in the security plan with that consumer's name |
| Reaper mechanism withdrawn due to core design `PV-14` failure | Releases from another execution environment's thread also become F1 (ADR-041 revisit condition). Broaden `PV-41` lookup to "anywhere the last handle of a legacy-form component is released inside any callback" and re-run (W-16) |
| Thread count at 64 components exceeds legacy | Revisit legacy-form pool worker = 0 with core design (ADR-041). Migration plan rewrites C-07 impact |

## 10. Parallel Operation

### 10.1 Criteria Determining Duration

Do not write calendar dates. Parallel operation starts when the first consumer enters Phase 6 and ends when all archiving conditions 1–5 in §11.2 are true (termination conditions and archiving conditions are the same single list, V2-E-15). Re-evaluation when archiving is blocked is covered in §11.3.

The notice period (§11.2 Condition 3) is 6 months (tentative value, applying `security-plan.md` §6.5's tentative value to the legacy module as well; finalize by asking downstream consumers for SOUP change procedure lead time, same method as that section).

`REQ-MIG-11`'s "one minor version" (tentative value) is independent of this period and applies to deprecated names inside the new module (`api-compatibility.md` §19 Constraint 5).

### 10.2 What Is Permitted in the Legacy Repository (`REQ-MIG-12`, Decision 4.11)

| Category | Permitted | Basis |
|----------|-----------|-------|
| Changes breaking public headers or public behavior | Forbidden | `REQ-MIG-12` |
| Bridges forwarding to the new module (e.g., headers aliasing legacy names to the new module) | Forbidden | ADR-045 §5 (unpinned consumers would receive unannounced behavior changes) |
| Build fixes (to keep compiling with newer compilers and `common_system` versions) | Permitted; needed for coexisting builds (§3.2) | ADR-045 §5 |
| Security fixes | Per the choice in §10.3 | Decision 4.11 |
| Deprecation notices and end-of-support announcements | Permitted (docs and README. Do not add `[[deprecated]]` to public headers since it introduces new warnings; judgment: `-Werror` usage is not in survey) | §11.2 |

Monitoring: Throughout the migration period, on every commit pushed to the legacy repository's default branch (commit-triggered check), extract the diff of `include/` and verify it against the permitted categories above (`TST-CHK-03`). Running per commit rather than on a time interval is a judgment: catch disallowed changes before they reach unpinned consumers. Directly exposed consumers: common_game_server `[R4-C25]`, pacs_bridge CI `[R4-C28]`, and messaging_system if `ASM-29` is false.

### 10.3 Security Fixes in the Legacy Repository: Options and Trade-Offs

This question was handed off to this document by Requirements Index §5. Because fixing legacy defects is out of scope for this project (`scope.md` §7), the options below define the migration rule ("whoever does it follows this method"). Whether to do it and who owns it are user decisions (alongside U-6).

| Option | Description | Gains | Losses |
|--------|-------------|-------|--------|
| (a) Do not patch | Freeze legacy repository. Disclose defects only via advisories (GHSA) and workarounds | Zero risk of violating `REQ-MIG-12`. Zero work | Consumers remaining on legacy (especially paths waiting on decisions, pinned consumers) run with defects. Consumers end up patching local copies like pacs_system `[R4-C04]` |
| (b) Patch default branch | Fixes land on default branch | Unpinned consumers (common_game_server, pacs_bridge CI) receive fixes immediately | For the same reason, they receive unannounced behavior changes. Policy fixes (verification, version policy) alter behavior and conflict with `REQ-MIG-12`. Pinned consumers must bump pins to receive fixes |
| (c) Patch maintenance tag only | Freeze default branch; release fixes on a maintenance branch and tag | Pinned consumers can opt in. Unpinned consumers unaffected | Unpinned consumers do not receive fixes. Branch maintenance cost |
| (d) Split by fix type | Behavior-preserving memory-safety fixes (e.g., paths of `R2-C112`, `R2-C114`, `R2-C116`) follow (b). Behavior-changing policy fixes (hostname verification `R2-C79`, `wss://` plaintext `R2-C81`, version policy `R2-C75`) follow (a) and accelerate affected consumers' migration slots | Protects everyone from remotely reachable memory defects while honoring `REQ-MIG-12` | Requires judging "behavior-preserving" per fix. Criterion: 0 public header diff on that path before/after fix, existing tests pass, identical wire bytes on valid inputs for the fixed path |

**Confirmed (2026-12-07): (d).** Rationale: (1) Aligns with security plan's judgment (`security-plan.md` §7.1) that memory defects reachable via remote input or timeouts are high-value disclosures. (2) Policy fixes are already handled as behavior changes in the new module (B-5, B-6, B-8); shipping the same change in the legacy repo forces consumers to absorb it twice. (3) Fixes are applied only after reproduction (`security-plan.md` §7(c), reproduction experiments X-1–X-5); unreproduced statically inferred items are not patched.

Condition: Under any option, fix PRs must pass `TST-CHK-03` verification, and if a fix touches files overlapping pacs_system's local copy patch (`[R4-C04]`), notify the pacs_system owner beforehand (judgment: a consumer layering patches on a pinned copy will hit patch conflicts when bumping versions).

### 10.4 When Legacy and New Modules Communicate Over the Wire

| Transport | Interoperable | Basis | Verification |
|-----------|---------------|-------|--------------|
| Plaintext TCP | Yes. Legacy sends raw bytes without length prefixing; new module adds nothing | `REQ-API-21` (wire compatibility), `[R4-C101]`, `[R2-C45]` | `TST-IOP-02` plaintext TCP row. §4.1 Entry Criterion 6 |
| UDP | Assumed | `ASM-34` | `TST-IOP-02` UDP row (adding this row is `ASM-34` verification work). If it fails, §7.2 path |
| TLS | Depends on version policy. Legacy unified client reads as TLS 1.2-only and server as 1.3-only (suspected) | `[R2-C75]` (static inference), `api-migration.md` §5.2 | Table below and `TST-IOP-02` TLS row, reproduction experiment X-1 |
| WebSocket, HTTP/1.1 | Standard wire formats; covered by protocol conformance requirements | `REQ-API-21` wire compatibility paragraph | Conformance tests (`test-plan.md` §7) |

TLS combinations (judgment assuming suspected `[R2-C75]` holds):

| Client | Server | Outcome |
|--------|--------|---------|
| Legacy unified client (1.2-only) | New compatibility facade server (`standard`, 1.2+) | Succeeds |
| Legacy unified client (1.2-only) | New API server (`messaging`, 1.3) | Fails (handshake). C-31 |
| New compatibility facade client (`standard`) | Legacy server (1.3-only) | Succeeds |
| New API client (`messaging`) | Legacy server (1.3-only) | Succeeds |
| New client, hostname verification ON | Legacy server whose cert name mismatches target host | Fails (B-6) |

- Whether consumers connect to each other over the wire is not in the survey (`ASM-34` check (3)). Ask consumer owners in W-02. If connected pairs exist, avoid migration orders that create failing combinations from the table above (do not migrate the server side to new API 1.3 first).

## 11. Rollback and Deprecation

### 11.1 Procedure to Roll Back a Consumer to the Legacy Module

Rollback conditions (roll back if any triggers):
- A failure caused by the new module appears in consumer testing or production, and a patch release of the new module will not ship before that consumer's next release.
- A row recorded as "N/A" in §6.3 proves applicable in production.
- Diagnostic process termination (F1, F3, forbidden execution environment destruction path) occurs in production.

Procedure:
1. Remove the new package candidate from the consumer's CMake search or reorder it so the legacy package takes precedence. Because legacy search lines were kept in Step 2, they do not need to be restored.
2. Revert Step 3 source edits specific to the new module (such as C-03 return-type handling). Consumers with a dual-form shim like pacs_system (`[R4-C40]`) need not revert source. Judgment: the guide recommends writing dual-compatible code (guarded by version macro `REQ-MIG-04`) during Steps 1–2.
3. Update the root cause and §6.3 record; if it is a compatibility-layer defect, return to the §4.2 decision gate.

Points of no return (once any is passed, the procedure above alone cannot roll back):

| Point | Reason | Rollback Beyond This Point |
|-------|--------|----------------------------|
| After Step 5 (legacy dependency removal) | Legacy search lines, asio search, macros, and pacs_system copy patch are deleted | Revert that commit. pacs_system re-applies its patch and reverts SOUP records |
| After adopting new-module-only APIs | Runtime form, `adopt_stream_socket`, session setters, `try_wait_for_stop`, and `insecure_no_verification` do not exist in the legacy module | Revert that code. For pacs_bridge after deleting its asio socket path, switching to the BSD path (`[R4-C60]`) is shorter than restoring the legacy path (judgment) |
| After enabling TLS on compatibility facade for the first time | Legacy tcp facade rejects `use_ssl=true` `[R4-C72]`. Rolling back makes that connection plaintext or fail | Disable TLS or revert to consumer's own TLS. Because this is a security regression, escalate rollback to the user |
| After archiving legacy repository | Legacy module receives no further updates | Can only roll back to the consumer's pinned SHA copy; receives no security fixes |

### 11.2 Deprecation and Archiving of the Legacy Module

Conditions (all must be true to end parallel operation and archive; identical list to §10.1):
1. `REQ-MIG-17`: Each of the 7 code consumers has either a new-module build commit SHA or a dependency-removal commit SHA recorded. Do not archive if even one is blank (`TST-CHK-04`).
2. Conclusions of J-1 and J-3 are recorded in new ADRs (§5.3.5, ADR-025 §3). If "Defer", that consumer remains on the legacy module so do not archive.
3. End-of-support notice has been issued and the notice period (§10.1) has elapsed.
4. The last migrated consumer has passed §4.3 Step 4.
5. No consumer is currently rolled back to the legacy module, or any rolled-back consumer has re-migrated so Condition 1 holds.

Sequence:
1. Document deprecation and end-of-support criteria in legacy repo README and `SECURITY.md` (do not add `[[deprecated]]` to public headers, §10.2).
2. Mark vcpkg port `kcenon-network-system` as deprecated. Remove from baseline only after archiving and after both dependent ports migrate to the new port (`[R4-C89]`).
3. Once Conditions 1–5 are true, archive the legacy repository (read-only). Do not delete tags or commits. Judgment: pinned SHAs of pinned consumers (`[R4-C04]`, `[R4-C14]`, `[R4-C22]`, `[R4-C31]`) must remain fetchable.

Deprecations and changelog on the new module side:
- Deprecated names (`messaging_session`, `secure_session`, `thread_pool_interface`, `basic_thread_pool`) remain for at least one minor version after deprecation (`REQ-MIG-11`, tentative value) and are removed only after records confirm that consumers using them (pacs_system, file_trans_system, pacs_bridge) have migrated (`api-compatibility.md` §19 Constraint 5). Removal occurs in a major version (`REQ-MIG-10`). TCP connection pool factory functions and their settings (`pool_size`, `acquire_timeout`) also remain as S2 under the same rule (`api-compatibility.md` §4.2 Rev 5). `secure_session` and TCP pool were added to Constraint 5's list in Rev 5 (§17 R-07, R-09).
- Maintain the changelog in one file, distinguishing breaking vs. non-breaking entries with commit or test IDs (`REQ-MIG-09`, `TST-CHK-02`). Every row in §6 must have at least one changelog entry.

### 11.3 Re-Evaluation When Archiving Is Blocked (V2-E-15)

§11.2 conditions may fail to become true indefinitely (J-1/J-3 "Defer", rolled-back consumer, or unmigrated consumer). Meanwhile, suspected defects in the legacy module remain deployed (§12) and legacy security fixes may be outside project scope (§10.3). Therefore, define a re-evaluation gate.

- Triggers: (1) Notice period (Condition 3) ends while any of Conditions 1, 2, 4, or 5 is false. (2) Every subsequent minor release of the new module.
- Actions: Record which conditions are false and the responsible consumer/path. If caused by J-1/J-3 "Defer", re-run that decision with current inputs (deployment survey, feasibility of retrying `PV-29`) and record the outcome in a new ADR (ADR-025).
- If the same blocker persists at the second trigger, ask the user. Options: (a) Accept legacy maintenance cost and defect exposure (§12) and continue parallel operation. (b) Remove that path from replacement scope (consumer switches to another library or drops the path, ADR-025 (c)). (c) Accept remaining consumers staying on pinned legacy copies and archive the repo (§11.1 "After archiving legacy repository" rollback constraints apply to those consumers).
- Judgment: Placing triggers at notice-period end and minor releases reuses events already in the plan without inventing new calendar milestones.
- Adding this as a roadmap decision gate belongs to WBS (W-24).

## 12. Handling Suspected Defects in Legacy network_system

### 12.1 Role in the Migration Plan

- Suspected defects (`summary.md` §5) are not fix targets of this project (`scope.md` §5.4). In the migration plan they serve three purposes: (1) Basis for behavior-change rows in the new module (§6.6 mapping table). (2) Risk inventory for consumers remaining on the legacy module. (3) Input that can alter migration order (§12.3).
- Whether to report them to the legacy repository is user decision U-6; this document does not decide it. The security plan recommends (c) (private disclosure after reproduction) (`security-plan.md` §7).

### 12.2 Known Defects List

- Each release of the new module ships its own known defects list (identifier, affected versions, severity, workaround, fixed version) (`REQ-MIG-08`, `TST-CHK-01`). Whether these fields satisfy pacs_system's SOUP procedure is `ASM-27`.
- Judgment: Include a separate section "Suspected Defects Remaining in the Legacy Module" in the migration guide (§13.1 item 14), containing items from `summary.md` §5, verification methods, reproduction results, and corresponding rows in the new module (§6.6). This section is input for migration decisions, not a defect list for the legacy module. If U-6 decides "do not report", also ask the user whether to include this section in a public guide (judgment: publishing it in a public guide is effectively public disclosure, whereas legacy `SECURITY.md` forbids public issues `[R2-C95]`).

### 12.3 Impact of Reproduction Experiment Results on Migration Order

Reproduction experiments are X-1–X-6 from `test-plan.md` §8, run against 784f226.

| Experiment | If "Reproduced" | If "Not Reproduced" |
|------------|-----------------|---------------------|
| X-1 TLS version combinations | Confirm legacy-behavior cell (suspected) in C-31 and promote §10.4 table to fact. Prioritize checking peer TLS version for pacs_bridge (TLS client) in W-02 | Keep C-31 only as a "version policy difference" note |
| X-2 HTTP/1.1 server limit path | Input to J-1 decision. If an HTTP server consumer is confirmed, risk during its wait until J-1 increases | No change |
| X-3 WebSocket length overflow | Consider moving WebSocket consumers (messaging_system, common_game_server) earlier in order (judgment: remotely reachable memory defect) | No change |
| X-4 TLS client timeout | Consider moving pacs_bridge (`secure_messaging_client` user `[R4-C74]`) earlier. Confirm B-9 wording | Revise B-9 wording |
| X-5 Overlapping writes | Confirm B-2. Evidence to close pacs_system SOUP-006. Consider moving unpatched legacy consumers (registry version users `[R4-C90]`) earlier | Leave B-2 wording as "suspected" |
| X-6 HTTP/2 | Only if J-2 opens | - |

## 13. Migration Guide Table of Contents (`REQ-MIG-06`)

### 13.1 Table of Contents

1. How to read this guide: disposition tiers (S0–S3, Undecided), basis of compatibility (§1.1).
2. Quick paths by dependency type: interfaces only, concrete classes, asio types, build only (`api-migration.md` Appendix A.1).
3. Build switch: package/target/file names (C-11), per-consumer CMake search lines (`api-compatibility.md` §19 Constraint 9), removing `KCENON_WITH_COMMON_SYSTEM` (B-19), removing asio search and Crow's asio reuse path (`[R4-C56]`, `[R4-C15]`, `[R4-C23]`), removing provider `src/` and build-directory includes (`[R4-C06]`, `[R4-C11]`), `/WHOLEARCHIVE` (`PV-46`), vcpkg ports and features.
4. Coexistence: target-level unit, forbidden combinations, version alignment (§3).
5. Facades: return type `Result<shared_ptr<...>>` (C-03) and dual-compatible pattern, auto-start table and repeated `start` (ADR-042, C-04), config field mapping table (`tls-and-protocols.md` §19.3).
6. Callback contract: threads, ordering, no notice on stop (C-01), setter effective timing, per-session callbacks (`REQ-API-07`), callback exceptions (B-24).
7. Send contract: meaning of acceptance, saturation (B-1, C-02, C-28), difference between `close()` and `stop()` (B-20).
8. Stop and lifecycle: blocking rules table (`api-compatibility.md` §15), unsupported usage (§17), legacy-form thread counts and F1/F3 (§9).
9. Error values: categories, `error_kind`, mapping table (`api-compatibility.md` §16, C-06).
10. Concrete class replacements (§13.2 table).
11. TLS: `use_ssl`, verification, `insecure_no_verification`, version profiles, TLS-disabled package (B-5, B-6, C-18, C-19, C-22, C-23, C-31).
12. Migrating security defaults to the new API (§8.3).
13. Full behavior change list and "Not Detectable" verification procedure (§6).
14. Suspected defects remaining in the legacy module (§12.2, subject to U-6).
15. Undecided and excluded protocols (§4.4, "No equivalent" list).
16. Rollback (§11.1).
17. Per-consumer appendix: edits and order for each row of Appendix A (§2 table).

Check: Passes if every row in Appendix A and every "Work Needed at Migration" item has a guide entry (`REQ-MIG-06`). Demonstrated by `TST-API-11` (representative examples for the three dependency types).

### 13.2 Replacement Mechanisms for Removed and Undecided Elements

The authoritative table of elements absent in the first release and their consumers is `api-compatibility.md` §4.0 (Rev 8). The table below lists replacement mechanisms per element.

| Element (Tier) | Consumers | Replacement Mechanism | Available / Not Available |
|----------------|-----------|-----------------------|---------------------------|
| `messaging_server` (S3) | file_trans_system `[R4-C97]` | `tcp_facade::create_server` or runtime form + 4 `i_protocol_server` callbacks | Available |
| `messaging_client` (S3) | file_trans_system `[R4-C97]`, pacs_bridge `[R4-C98]` | `tcp_facade::create_client` + individual callback setters. `send_packet` → `send` | Available |
| `secure_messaging_client` (S3) | pacs_bridge `[R4-C74]` | Default `tls_client_context` + new API TLS client, or `tcp_facade` `use_ssl=true`. `verify_cert=false` maps to `insecure_no_verification` | Available |
| `messaging_session` asio socket constructor, `start_session` (S3) | pacs_bridge `[R4-C48]` | `adopt_stream_socket(runtime&, native_socket, session_handlers, options)` (ADR-047), or server facade, or BSD path `[R4-C60]` | Available |
| `http_client` (S3, `get/post/put/del/head/patch`) | file_trans_system `[R4-C97]`, monitoring_system (default OFF) `[R4-C41]` | New HTTP/1.1 client (`api-compatibility.md` §4.4, §4.6 Rev 5; target `kcenon::network_http`, name tentative): `make_http_client(runtime&, transport_security, http_client_options)`, migrating to matching method functions (`get/post/put/del/head/patch`). Results arrive via callback `(std::error_code, http_response)`; no blocking functions. If legacy calls blocked for results, add a user-thread wait with own promise; never block inside callbacks (`api-compatibility.md` §17). Whether legacy blocked is checked in `PV-51`. `https` is via `transport_security` only (C-33, `R2-C39`) | Available (blocking expectation finalized after `PV-51`) |
| `messaging_udp_client`, legacy `network_system::udp::udp_client` (S3) | monitoring_system (default OFF) `[R4-C41]` | `udp_facade::create_client` | Available |
| Names in `namespace network_system` (S3) | monitoring_system `[R4-C41]` | Corresponding elements in `kcenon::network` | Available (follows element rows above) |
| `network_system::initialize/shutdown`, `thread_integration_manager`, pool adapters, `NetworkSystemBridge` (S3) | None in survey | `execution_environment`, `runtime` (ADR-041) | Available |
| `secure_ws_client` and other security aliases (S3) | Not confirmed in survey | `websocket_facade` + TLS (`wss://`) | Available |
| `unified_*`, `i_client`, `i_server`, `protocol::*` factories (S3) | None (`[R4-C32]`, `ASM-20`) | `i_protocol_*` and facades | Available |
| Legacy alias targets (`NetworkSystem::*`) (S3) | All build consumers `[R4-C42]` | New targets (C-11) | Available |
| h2c, reliable UDP (S3, excluded) | None | None | Not available. No consumers so nothing to hand off |
| QUIC classes and facade, `quic_session` (Undecided J-3) | file_trans_system (default OFF) `[R4-C74]` | None until J-3. TCP path if J-3 chooses "Exclude" | Not available until decision (§4.4) |
| `http_facade::create_server`, compression (Undecided J-1) | Needs verification (`PV-42`) | None until J-1 | Not available until decision |
| HTTP/2, gRPC, DTLS (Undecided J-2, J-4) | None | None | Not available. No consumers so nothing to hand off |
| TCP connection pool factory and `pool_size`, `acquire_timeout` (S2, not removed) | Not in survey usage table (`[R4-C32]`). Usage checked in `PV-42` | Retained (`api-compatibility.md` §4.2 Rev 5). `acquire_timeout` blocks only on user threads and returns `wait_in_callback_context` immediately on inner threads; 0 remains infinite wait. Because it is deprecated, guide documents migrating to direct connection creation (judgment) | Available (S2; removed under §11.2 rules) |

## 14. Cross-Check Against 13 Constraints in `api-compatibility.md` §19

| Constraint | Summary | Satisfying Section |
|------------|---------|--------------------|
| 1 | First release comes after `common_system` release with 5 new error constants (aligned with Constraint 13 in Rev 5) | §4.1.1, §3.2 |
| 2 | Complete hard-to-reverse PVs before API freeze | §4.1.1, §7.1 |
| 3 | One module per target; two consumers sharing a type boundary migrate together | §3.1, §3.4, §4.2, §7.2 `ASM-32` |
| 4 | Legacy repo allows only security/build fixes; no bridges | §10.2, §10.3 |
| 5 | Deprecated names (including `secure_session`, TCP pool) kept >= 1 minor version and removed after consumer migration records | §11.2 |
| 6 | Check and record "Not Detectable" items before migration | §6.3, §4.3 Step 1 |
| 7 | Deliver full §11 list and known defects list to pacs_system | §4.2 Order 6, §12.2, §16 W-12 |
| 8 | dicom_viewer aligns file name after pacs_system | §4.2 Order 7 |
| 9 | Guide includes per-consumer CMake search lines | §13.1 item 3 |
| 10 | Verify thread count of legacy-form facade consumers via load test | §6.2 C-07, §6.3 C-07, §9.1 |
| 11 | Undecided-protocol consumers stay on legacy until decision; archive after decision | §4.4, §5, §11.2 Condition 2 |
| 12 | Ship warning release first if changing bind default to loopback | §8.5 |
| 13 | No first release before `common_system` release containing 5 new common constants | §4.1.1, §3.2 |

## 15. Dependencies on User Decisions

| Decision | Option Used in This Plan (Recommendation; Awaiting User Confirmation) | Sections Affected If Confirmed Differently |
|----------|-----------------------------------------------------------------------|--------------------------------------------|
| D1 Repository layout | New repository; legacy repository stays intact until migration completes | If placed as a directory in legacy repo: §3 (coexistence becomes two targets in one repo), §10.2 (new module enters legacy default branch; unpinned consumers receive it immediately), §11.2 (directory deletion instead of archiving) |
| D2 Protocol scope | Start with consumer-used protocols; decide rest at decision gates | §4.4, §5, undecided rows in §13.2 |
| D5 Compatibility level | Source compatibility at public interface level; concrete classes via guide and adapters | If "adapters" means concrete-class compatibility adapters (Decision 4.7(b)): some S3 rows in §13.2 become S2, file_trans_system & pacs_bridge in §2 move to "compatibility layer alone", and both move earlier in §4.2. If compatibility level is lowered, the first row of §2.2 disappears |
| D6 Regulatory scope (`scope.md` §6) | Support pacs_system's SOUP change procedure | If not supported, §12.2 known defects list and `REQ-MIG-16` verification evidence downgrade to Recommended (`index.md` §5), and one rationale for pacs_system's §4.2 slot drops. If regulatory obligation applies, make consumer SOUP change records mandatory in §4.3 Step 4 |
| D10 Compatibility-layer security defaults | Preserve plaintext default and all-interface bind | Entire §8.5 table; §2 classification, §4.2 order |
| D11 Legacy-form creation and in-callback release | Per-component execution environment, reaper, F1/F3 terminate. Decision prompt explicitly states: "If code triggers F1/F3, the process terminates. If a remote peer's disconnect invokes that callback, a remote peer can trigger termination (`TH-53`)" (V2-D-02) | Entire §9, §6.2 C-07/C-08, §7.2 `ASM-31`. If Option (1) (remove legacy calls), all facade consumers must migrate to runtime form and the first row of §2.2 becomes "Edit per guide" |
| U-6 Reporting suspected defects to legacy repo | Security plan recommendation (c) | §10.3 (reproduction backing fixes), §12.2 (whether to publish guide item 14) |
| `ASM-28` Consumer migration owner | Each repository's maintainer | §1.3, §4.1.5, owner of §16 W-15 |

## 16. Work Items to Add to WBS

"W-nn" are reference numbers within this document. WBS IDs were copied from the mapping table at the top of `wbs.md` §7. Merge with existing items if identical to work already handed off by the test plan or other documents (Notes column).

| Ref | WBS | Phase | Name | Completion Criteria | Predecessors | Related IDs | Notes |
|-----|-----|-------|------|---------------------|--------------|-------------|-------|
| W-01 | `WBS-0.88` | Phase 0 | Agreement on consumer migration owners and order | Owner and §4.2 order (or alternate order with rationale) recorded for each of the 7 code consumers, dicom_viewer, and vcpkg-registry. User decision on proxy migration (§1.3) recorded. Consumer CI owner for running Step 4 dual builds recorded per consumer (§4.3) | None | `ASM-28`, `REQ-MIG-17` | |
| W-02 | `WBS-0.85` | Phase 0 | Verify "Not in survey" cells in consumer state table | File:line evidence or owner answer recorded for every "Not in survey" / "Needs verification" cell in §2.1: `-Werror`/`/WX` across 7 consumers, monitoring_system pinning, pacs_bridge `verify_cert` value and peer TLS version, messaging_system `http_facade` role, deployments enabling default-OFF paths, inter-consumer wire connections and UDP mixing, `wss://` usage, `cipher_list` usage. Submit results as R4 claims (Conventions §1.5) | None | `ASM-20`, `ASM-29`, `ASM-30`, `ASM-34`, `ASM-53`, `PV-42`, `PV-44` | Items overlapping PVs satisfied by PV results |
| W-03 | `WBS-0.86` | Phase 0 | Legacy module reproduction experiments X-1–X-5 | Results of all 5 experiments on 784f226 (reproduced/not reproduced, inputs, sanitizer output) recorded and corresponding §12.3 table actions applied | 784f226 build environment | `R2-C75`, `R2-C112`, `R2-C114`, `R2-C116`, `R2-C88`, `test-plan.md` §8 | Handed off by test plan §8; merge if present |
| W-04 | `WBS-4.11` | Phase 4 | Public edition of consolidated behavior change list | All 59 effective rows in §6 have legacy behavior, new behavior, How Detected, impact, and test ID; 0 rows with empty or "handoff" test cell. `TST-API-10` passes | Compatibility layer implementation (R-02–R-05 resolved) | `REQ-MIG-07`, X-07, `TST-API-10` | |
| W-05 | `WBS-4.13` | Phase 4 | "Not Detectable" verification search scripts | Search patterns scripted for every row in §6.3 (23 rows) whose method includes "Search", plus recording templates for Review/Test/Owner Answer rows, with per-row results run on pinned commits of all 7 consumers. Script detects known positives (`[R4-C69]` site, `[R4-C77]` site) | W-04 draft | `api-compatibility.md` §19 Constraint 6 | |
| W-06 | `WBS-4.14` | Phase 4 | Migration guide | All 17 items of §13.1 TOC present; guide entry exists for every row of Appendix A. `TST-API-11` passes | W-04 (R-06, R-07 resolved), `PV-51` result | `REQ-MIG-06`, `TST-API-11`, `PV-51` | |
| W-07 | `WBS-5.17` | Phase 5 | Consumer pinned-commit build table | Build results (builds / N sites to fix) of pinned commits of all 7 code consumers against the new module included in release artifacts | First release candidate | `REQ-MIG-15` | Merge if present |
| W-08 | `WBS-5.18` | Phase 5 | New vcpkg port and dependent port updates | `kcenon-network` port in registry with e2e compiling public headers. Changes pointing monitoring and pacs port dependencies to the new port prepared | First release tag | `REQ-MIG-03`, `REQ-MIG-05`, `[R4-C89]`, C-11 | Registry edit owner is `ASM-28` |
| W-09 | `WBS-5.19` | Phase 5 | Coexistence test for real consumer combinations | §3.4 combinations (pacs_bridge non-standalone build with messaging_system on new + pacs_system on legacy, and vice versa) built with consumer `common_system`/`thread_system` versions: 0 link errors, 0 ASan ODR reports, 0 TSan reports, both-side echo passes | `TST-API-07` pass, version info from W-02 | `REQ-MIG-01`, ADR-045 Consequence 1, `PV-45` | |
| W-10 | `WBS-5.15` | Phase 5 | Complete wire interoperability test matrix | `TST-IOP-02` contains plaintext TCP, UDP, and TLS (5 combinations from §10.4) rows with results recorded | W-03 X-1 | `TST-IOP-02`, `REQ-API-21`, `ASM-34`, `R2-C75` | |
| W-11 | `WBS-5.20` | Phase 5 | Legacy module end-of-support notice and deprecation mark | Deprecation and termination criteria written in legacy repo README, `SECURITY.md`, and legacy port. Notice start timestamp recorded | First consumer entering Phase 6 | `REQ-MIG-11`, `security-plan.md` §6.5 | |
| W-12 | `WBS-5.21` | Phase 5 | pacs_system SOUP change package | Record of delivering full §6 list, known defects list, X-5 results, and verification evidence to pacs_system owner | W-03, W-04 | `api-compatibility.md` §19 Constraint 7, `REQ-MIG-08`, `REQ-MIG-16`, `ASM-27` | |
| W-13 | `WBS-6.2` | Phase 6 | Legacy repository change monitoring | Throughout migration, every commit to legacy default branch has its `include/` diff extracted (commit-triggered check) with 0 changes outside §10.2 permitted categories | Phase 6 start | `REQ-MIG-12`, `TST-CHK-03` | |
| W-14 | `WBS-6.3` | Phase 6 | Security defaults status table | For each consumer in parallel operation, "all-interface bind" server list, SC-74 counter value, and plaintext-with-TLS-fields config list delivered to owner | Consumer enters Step 4 | AR-02, AR-04, AR-05, SC-51, SC-74, D10 | New work |
| W-15 | WBS-6.4–WBS-6.11 (database_server 6.4, messaging_system 6.5, common_game_server 6.6, pacs_bridge 6.7, file_trans_system 6.8, pacs_system 6.9, dicom_viewer 6.10, monitoring_system 6.11) | Phase 6 | Per-consumer migration execution (one item per slot: database_server, messaging_system, common_game_server, pacs_bridge, file_trans_system, pacs_system, dicom_viewer, monitoring_system) | All §4.3 Steps 1–5 pass criteria recorded for that consumer and Step 5 commit SHA logged in deprecation determination record. For monitoring_system, if `ASM-30` holds, satisfied by a "do not migrate" decision record | §4.1 entry criteria, Step 4 pass of prior slot (§4.2) | `REQ-MIG-17`, `TST-CHK-04` | Owner is `ASM-28`. Split into 8 items |
| W-16 | `WBS-6.13` | Phase 6 | Expand verification scope on `PV-14` failure (conditional) | Only if core design `PV-14` fails: search results for "anywhere the last handle of a legacy-form component is released inside any callback" across all 7 consumers recorded, and §9 and §6 C-08 updated | `PV-14` failure | `PV-41`, `ASM-31`, D11 | Conditional |
| W-17 | `WBS-6.14` | Phase 6 | Legacy repository security fix handling (conditional) | Only if user decides §10.3 option and U-6: fixes for reproduced defects shipped per chosen method and passing `TST-CHK-03` | W-03, user decision | Decision 4.11, U-6, `REQ-MIG-12` | Conditional. May be outside project scope (`scope.md` §7) |
| W-18 | `WBS-6.15` | Phase 6 | Legacy repository deprecation determination and archiving | Record that all §11.2 Conditions 1–5 are true and record of archiving execution | All W-15, new ADRs for J-1 & J-3 (§5.3: if unused, J-1 closes immediately after `PV-42`; if no QUIC deployment, J-3 closes as Exclude without `PV-29`), W-19, W-20, notice period elapsed after W-11 | `REQ-MIG-17`, `TST-CHK-04` | |
| W-19 | `WBS-J1.4` | Phase J1 | Consumer handling per J-1 conclusion | After J-1 decision: if "Include", path migrated; if "Exclude", consumer replacement decision recorded | J-1 decision | ADR-025 J-1, C-24 | Conditional |
| W-20 | `WBS-J3.5` | Phase J3 | file_trans_system QUIC path handling per J-3 conclusion | After J-3 decision: record of migrating path or switching to TCP path; if "Defer", record of deferring archiving | J-3 decision | ADR-025 J-3, B-7, C-24, `ASM-30` | Conditional |
| W-21 | `WBS-5.22` | Phase 5 | Warning release on D10 change (conditional) | Only if D10 decides to change bind default to loopback: release logging warnings on empty addresses ships, and release changing default ships only after §8.2 listed consumers record explicit addresses | User decision D10 | `api-compatibility.md` §19 Constraint 12, AR-04 | Conditional |
| W-22 | (assigned by WBS) | Phase 6 | Legacy repository build maintenance | Throughout migration, whenever `common_system`/`thread_system` versions change, build pass records exist for legacy module under consumer versions and supported compilers; fixes stay within §10.2 "Build fixes" and pass `TST-CHK-03` | Phase 6 start | `REQ-MIG-12`, ADR-045 §5, §3.2 | V2-E-09. New work. Owner may be outside project (`ASM-28`) |
| W-23 | `WBS-5.24` | Phase 5 | Re-extract baseline commits right before migration | §4.1.7: regenerate corpus, §2.1 state table, and pinned-commit build table against current commits of all 7 consumers, with diff list of network usage vs. initial commits. If diffs exist, re-run §6.3 checks and W-05 script on new commits | W-02, W-05, W-07 | `PV-42`, `REQ-MIG-15` | V2-E-12 §3. New work. Predecessor of Phase 6 start (§4.1) |
| W-24 | (assigned by WBS) | Phase 6 | Re-evaluation when archiving is blocked | At each §11.3 trigger: record of false conditions and causes, record of re-running "Defer" decisions. If same blocker persists at second trigger, record of user answer to §11.3 options | Notice period end (after W-11) | `REQ-MIG-17`, ADR-025 | V2-E-15. Conditional (when archiving conditions are not true at notice-period end). Place on roadmap decision gate |
| W-25 | (assigned by WBS) | Phase 0 | Verify legacy handling of 0/negative compatibility fields | Static read locations (file:line) and test results on 784f226 for HTTP client `timeout` <= 0, TCP pool `pool_size` <= 0, and `acquire_timeout` < 0 (accepted/rejected, meaning if accepted) recorded, and §6.2 row C-34 updated accordingly | 784f226 build environment (same as W-03) | `REQ-SEC-12`, ADR-050 §4, C-34, `PV-52` | Execution of `PV-52` (Rev 11). Merge if same as PV work. If legacy also rejected, C-34 shrinks to no change for that field |

Count: 25 items (6 conditional: W-16, W-17, W-19, W-20, W-21, W-24; W-15 splits into 8 per-consumer items). W-22–W-24 added in V2 review disposition (Rev 3); W-25 added for C-34 (Rev 6).

## 17. Handoffs Back to Other Documents

| No. | Target | Content | Rationale | Disposition |
|-----|--------|---------|-----------|-------------|
| R-01 | `api-compatibility.md` §19 Constraint 1 | Change "four new error constants" to "five" or merge with Constraint 13 | Constraint 13, R-07, and `ASM-33` say five; contradictory within the same section | Applied. `api-compatibility.md` Rev 5: updated Constraint 1 to "five" and noted equivalence with Constraint 13 |
| R-02 | `api-compatibility.md` §11.2 C-07, `api-migration.md` Appendix B C-07 | Change "1 loop + 1 pool per component (tentative)" to "1–3 (loop, pool on first need, reaper on first need)" | Conflicts with `api-compatibility.md` §5 and ADR-041 §2 (Rev 3) | Applied. `api-compatibility.md` Rev 5 C-07 (1–3), Requirements Appendix B C-07 |
| R-03 | `api-compatibility.md` §11.1 C-09, `api-migration.md` Appendix B C-09, B-7 | Remove QUIC from C-09 and place under C-24. Change B-7 How Detected to "N/A (first release), Runtime Error after J-3" | QUIC is undecided (ADR-025 §3 Rev 3, `api-compatibility.md` §4.5) | Applied. `api-compatibility.md` Rev 5 C-09, B-7; Requirements Appendix B |
| R-04 | `api-compatibility.md` §11 | Assign C-nn IDs to §6.5 Candidates 1–3 and add rows | Changes arising from `tls-and-protocols.md` §19.3 and `[R2-C75]` lacked rows | Applied. `api-compatibility.md` Rev 5 assigned C-31 (TLS min version), C-32 (WebSocket path 404), C-33 (HTTP client `timeout` scope). Integrated into §6.2, §6.5 |
| R-05 | `plan/test/test-plan.md` §9.2 | Attach test IDs to C-27–C-30. Add `TST-SIM-25` to B-20 and mark C-25 as "Merged into B-20". Update header "C-01–C-26" | `REQ-MIG-07` requires a test ID per row | Applied. Test plan §9.2: `TST-SIM-25` on B-20, C-25 merged into B-20, C-27 `TST-SIM-36`, C-28 `TST-API-13`, C-29 `TST-SIM-34` & `TST-SIM-25`, C-30 `TST-SIM-36`. Also received C-31–C-33 (`TST-INT-38`, `TST-SIM-37`, `TST-SIM-36`) |
| R-06 | `api-compatibility.md` §4.4, §4.5 | Specify new API public HTTP client element replacing `http_client` (request methods `get/post/...`) | `http_facade::create_client` returns `i_protocol_client` without request methods; guide could not specify replacement for file_trans_system `cloud_http_client` | Applied. New HTTP/1.1 client in `api-compatibility.md` §4.4, §4.6 (callback-based, no blocking functions). Legacy `get/post` blocking check is new `PV-51`. Integrated into §13.2, §7.1 |
| R-07 | `api-compatibility.md` §4.2 | Decide disposition of TCP pool settings `pool_size`, `acquire_timeout` | `tls-and-protocols.md` §19.3 delegated to API design | Applied. `api-compatibility.md` §4.2: retained TCP pool as S2 (deprecated), added to Constraint 5 list. Integrated into §13.2, §11.2 |
| R-08 | `api-migration.md` Appendix B, `index.md` §3.2 X-07 | Add C-18–C-30 to Appendix B and include F3 in C-08. Fix "19 rows" in X-07 | Row counts and content diverged between sources (§6.4) | Applied. Requirements Appendix B updated through C-33 (F3 in C-08); `index.md` §3.2 X-07 updated to C-01–C-33 |
| R-09 | `api-compatibility.md` §19 Constraint 5 | Add `secure_session` (S2) to deprecated names list and list pacs_system (`[R4-C80]`) as consumer | S2 in §4.3 yet missing from Constraint 5 list | Applied. Added `secure_session` and pacs_system (`R4-C80`) to `api-compatibility.md` §19 Constraint 5 |
| R-10 | `api-compatibility.md` §11.2 B-10 | Define new behavior reflecting IO design's dual-stack decision; note relation to `R2-C110` (ignored bind address) | Previously open ("decided by IO design"), leaving §6.3 B-10 without verification criteria | Applied (closed in another direction). B-10 confirmed: compatibility facade keeps IPv4 all-interfaces without broadening to dual-stack; new API binds only to given address. Updated §6.2 B-10 to "N/A (compatibility path)" and removed from §6.3. Remaining table placement issue is R-15 |
| R-11 | ADR-045 `PV-45` lookup items | Add checking whether other repos (pacs_bridge, etc.) include pacs_system public header (`dicom_session.h` alias and `variant`, `[R4-C47]`, `[R4-C80]`) to "inter-consumer network type boundaries" | If boundary exists, both consumers must migrate together (Constraint 3) | Applied. ADR-045 `PV-45` lookup items, `api-compatibility.md` §18 `PV-45` |
| R-12 | `api-migration.md` Decision 4.11 | Replace "decided in `migration.md`" with outcome: duration per §10.1 conditions, permitted types per §10.2, security fixes per §10.3 options & recommendation (d) (awaiting user decision) | Return of handed-off decision | Applied. Requirements Decision 4.11 outcome points to §10 of this document |
| R-13 | `plan/security/security-plan.md` §6.5 | Add legacy network_system (pre-archive notice) to end-of-support notice targets, or point to §10.1.3 of this document | §6.5 covered only new-module versions, leaving legacy notice without basis | Applied. Security plan §6.5 added legacy network_system end-of-support notice (6-month tentative notice period matching §10.1.3) |
| R-14 | `test-plan.md` §11.2 "Migration" unit | Point per-consumer pass criteria to §4.3 of this document | §11.2 migration unit only listed new-module-side tests | Applied. Test plan §11.2 migration unit points to §4.3 |
| R-15 | `api-compatibility.md` §11.2 B-10, `api-migration.md` Appendix B B-10 | `api-compatibility.md`: remove B-10 from §11.2 ("Not Detectable" table) or note "no change on compatibility path". Appendix B: update new behavior "decided by IO doc" and How Detected "Not Detectable" to Rev 5 decision (compatibility facade keeps IPv4 all-interfaces; new API binds only to given address) and "N/A (compatibility path)" | Table placement mismatched Rev 5 content, and Appendix B B-10 kept pre-Rev 5 wording | Applied. `api-compatibility.md` §11.3 (Rev 8), Requirements Appendix B B-10 |
| R-16 | `api-migration.md` Appendix B C-06 | Change category name `kcenon.network` to `network.runtime`, `network.tls`, `network.http1`, `network.websocket` (tentative names) and `error_kind` | Name does not exist in ADR-048 §1 (V2-B-04, V2 Judgment J6). Fixed in §6.2 of this document | Applied. Requirements Appendix B C-06 updated to four categories and `error_kind` (V2-B-04, J6) |
| R-17 | `api-compatibility.md` §11.1 C-19, `api-migration.md` Appendix B C-19 | Classify How Detected under the 4 categories as "Not Detectable (log/counter only)" and move C-19 to §11.2 | Did not fit the 4 categories, while B-23 of the same nature is "Not Detectable" (V2-B-15) | Applied. C-19 in `api-compatibility.md` and Requirements Appendix B updated to "Not Detectable (log/counter only)" |
| R-18 | `test-plan.md` §9.2 C-08 | Add F3 death test `TST-LIFE-12` to test cell | F3 test was missing (V2-B-16). Fixed in §6.2 of this document | Applied. Test plan §9.2 C-08 now lists TST-LIFE-10, TST-LIFE-11, TST-LIFE-12 |
| R-19 | `wbs.md`, `roadmap.md` | (1) Add §16 W-22–W-24. (2) Absorb updated completion/predecessor criteria of W-05, W-13, W-18 (`WBS-4.13`, `WBS-6.2`, `WBS-6.15`). (3) Add `WBS-5.18` (new port) as predecessor of messaging_system, pacs_system, monitoring_system migrations (`WBS-6.5`, `WBS-6.9`, `WBS-6.11`) (§4.1.8, V2-E-07). (4) Add W-23 as predecessor of `WBS-6.1`. (5) Add §11.3 re-evaluation to roadmap decision gates | V2 review V2-E-07, V2-E-09, V2-E-12, V2-E-14, V2-E-15, V2-E-18 | Applied. `wbs.md` absorbed W-01–W-25 (W-22 `WBS-6.17`, W-23 `WBS-5.24`, W-24 `WBS-6.16`, W-25 `WBS-0.100`) and `WBS-5.18` predecessors |
| R-20 | `threat-model.md`, `security-plan.md` | Assign accepted-risk ID to `TH-53` with owner "User (after D11 confirmation)" and set AR-02/AR-04 owner to "Awaiting user decision (D10)". Leave slot for §9.4(4) "recording by consumer name" | V2-D-02, V2-D-13, V2 Judgment J1. Updated §8, §9, §15 of this document | Applied. Threat model AR-10 (`TH-53`, D11 recommendation); AR-02/AR-04 owner "Awaiting user confirmation" |
| R-21 | ADR-025 J-3 | Explicitly state "if no deployment exists, skip `PV-29` and close as (c) Exclude" | Readable from prior wording, yet WBS made prototype a predecessor of the decision (V2-E-02, V2 Judgment J7). §5.3 follows ADR-025 | Applied. ADR-025 Rev 4 (J-1 two stages; J-3 excludes without prototype if no deployment; results in new ADR). Re-aligned §5.3, §11.2, §11.3 (Rev 4) |
| R-22 | ADR-042 §2, ADR-043, `api-migration.md` `ASM-24`, `api-compatibility.md` §18 `PV-43` | Define outcome of calling `start` with same target after disconnection notice without `stop` | V2-A-01, V2 Judgment J8. Rewrite §6.2 C-04, §2.1 messaging_system row, §9.2 per outcome | Applied. ADR-042 Rev 1 ("active" vs. "ended" definitions; `start` on ended client opens new connection), ADR-043 Rev 4, `api-compatibility.md` C-04 & §6, `PV-43` (Rev 8). Rewrote §6.2 C-04, §2.1, §9.2 (Rev 5). R4 claim registration for consumer source remains |
| R-23 | `test-plan.md` §9.2, `api-compatibility.md` §18 | Add C-34 row to §9.2 with test ID (`TST-SEC-04` legacy compat field 0 case). Decide whether legacy 0/negative check (W-25) is a PV (ADR-050 says "no PV") | Legacy behavior of C-34 not in survey, so whether it is a change depends on that check | Applied. `PV-52` added to `api-compatibility.md` §18 (Rev 11); C-34 row in test plan §9.2 (`TST-SEC-04`, `TST-SIM-36`, `TST-INT-39`) |
| R-24 | `test-plan.md` §9.2, `api-compatibility.md` §18 `PV-40` | Add C-35 row and test (reason string holds only `message()` and not peer Close reason text) to §9.2 (`PV-40` lookup already updated in Rev 13) | C-35 lacked a test row | Applied. Test plan §9.2 C-35 row (`TST-SIM-39`) |

## 18. Low-Confidence Items

| Item | Why Confidence Is Low | How to Verify |
|------|-----------------------|---------------|
| §4.2 migration order | Weighting of the four criteria is judgment; inter-consumer wire connections and type boundaries are not in survey | W-01 (owner agreement), W-02, `PV-45` |
| messaging_system does not expose network types externally | Evidence is a single CMake comment `[R4-C10]`; full header audit not performed | `PV-45` boundary check |
| §3.2 `common_system`/`thread_system` version alignment | That legacy module compiles on new `common_system` version is judgment; `thread_system` changed during survey | W-09 |
| §4.3 Step 4 "7 consecutive nightly runs" | Borrowed tentative value from test plan | Failure frequency of first two consumers |
| §10.1 6-month notice period | Applied security plan's tentative value to legacy module as-is | pacs_system SOUP procedure lead time (asked alongside W-12) |
| §10.3 recommendation (d) | That "behavior-preserving fix" can be judged per fix is judgment; fix owner may be outside project | User decision; test criterion on first fix |
| §10.4 TLS combination table | Legacy version policy is statically inferred (`[R2-C75]`); inter-consumer TLS links not in survey | W-03 X-1, W-02 |
| §6.2 Affected Consumers column | Listed only consumers with R4 claims; blank does not mean "unaffected" | W-05 script results |
| §6.2 C-32 affected consumers | Whether common_game_server WebSocket is a server and uses `path` is not in survey | W-02 |
| §11.1 recommendation of "dual-compatible form" | Branching source with version macros adds complexity; consumers may not accept it | Ask during W-01 agreement |
| Judgment excluding §8.3 from Step 5 pass criteria | Intended to honor D10 recommendation; security side may want it included | D10 user decision |
| §13.2 `http_client` row "Available" | New client is callback-based and legacy blocking behavior is not in survey (`PV-51`); if blocking-dependent calls sit inside callbacks, migration effort grows | `PV-51`, W-06 |
| §13.2 TCP pool guidance | Advising migration to direct connection creation is judgment; no consumers found in survey | `PV-42` corpus |
| §6.3 per-row determination method | Which rows can be caught by search is judgment; Review and Owner Answer rows rely on human judgment quality | Recall on search rows during first consumer application of W-05 (known positives `[R4-C69]`, `[R4-C77]`) |
| messaging_system reconnect and C-04 | Path verified from source but not yet registered as R4 claim; whether legacy established a new connection on the same path awaits `PV-43` | Research claim registration, `PV-43`, messaging_system Step 3 consumer test |
| §11.3 re-evaluation triggers | Whether notice-period end and minor releases are the right cadence is judgment | First re-evaluation record |
| dicom_viewer handling | Only checked `find_library` name alignment; whether pacs_system bundles new module statically or exports shared awaits `PV-46` | `PV-46` |

## Revision History

| Date | Changes | Reason |
|------|---------|--------|
| 2026-12-06 | Draft | - |
| 2026-12-06 | Rev 1: Absorbed §17 R-01–R-14 outcomes. Extended §6 through C-33 (56 effective rows, 20 "Not Detectable": B-10 removed, C-32 added), C-27–C-33 test IDs, two axes ("How Detected" vs. "Tests") in §6.1, status column in §6.4, Candidates in §6.5 became C-31–C-33, removed B-10 and added C-32 in §6.3. Added `PV-51` in §7.1. Updated `http_client` (new HTTP/1.1 client) and TCP pool (S2) rows in §13.2. Updated Constraints 1 & 5 in §14. Updated W-04–W-06 in §16. Added disposition column and R-15 in §17. Added two rows in §18. Removed `[unverified]` mark in §2.1 file_trans_system row | team-lead message (outcomes of 14 handoffs) |
| 2026-12-06 | Rev 2: Added WBS ID column in §16 (`wbs.md` §7 mapping table) | team-lead message (mapping table location) |
| 2026-12-06 | Rev 11: Updated §17 R-16–R-20 dispositions to "Applied" after source verification (Requirements Appendix B C-06/C-19, test plan C-08, WBS W-22–W-25, threat model AR-02/04/10) | team-lead message (narrow re-verification) |
| 2026-12-06 | Rev 10: Added C-36 (in-callback `stop()` returning success, `api-compatibility.md` §11.2 Rev 15, ADR-049 §4) to §6.2 and §6.3 (59 effective rows, 23 "Not Detectable"). Updated `PV-50` row in §7.1. Updated counts in §16 W-04/W-05. Test cell TST-SIM-14, TST-INT-13 (test plan §9.2) | team-lead message (C-36) |
| 2026-12-06 | Rev 9: Aligned §6.2 C-34/C-35 test cells with test plan §9.2 (kept C-19 `TST-INT-31`). Closed §17 R-23/R-24 | team-lead message (test cells) |
| 2026-12-06 | Rev 8: Aligned with new `WBS-6.1` predecessors by noting `WBS-5.17`/`WBS-5.24` in §4.1 Condition 7 and adding Condition 9 (performance comparison `WBS-5.23`). Updated §16 W-23 WBS cell | team-lead message (`WBS-6.1` predecessors) |
| 2026-12-06 | Rev 7: Added C-35 (observer `on_disconnected` reason string, `api-compatibility.md` §11.2 Rev 13, ADR-050 §5) to §6.2 and §6.3 (58 effective rows, 22 "Not Detectable"). Updated §16 W-04/W-05 counts and linked W-25 to `PV-52`. Added `PV-52` to §4.1.2 and §7.1. Updated §17 R-23 disposition, added R-24 | team-lead message (C-35) |
| 2026-12-06 | Rev 6: Added C-34 (<= 0 on compatibility numeric fields, `api-compatibility.md` §10.5 Rev 9, ADR-050 §4) to §6.2 (57 effective rows, 21 Runtime Error). Added search for 0/negative call sites and legacy behavior check to How to Check. Updated §16 W-04 count, added W-25. Added §17 R-23 | team-lead message (C-34) |
| 2026-12-06 | Rev 5: Absorbed reconnect (Judgment J8) outcome and `api-compatibility.md` Rev 8. Updated §6.2 C-04 (active vs. ended, new connection, first notice order), B-9 (merged into B-22), B-10 (unclassified row). Updated §2.1 messaging_system row, §9.2. Resolved B-9/B-10 in §6.4. Updated §17 R-15/R-22 dispositions and §18 | team-lead message (reconnect disposition) |
| 2026-12-06 | Rev 4: Aligned §5.3.3–5 (J-1 two stages, J-3 always checked, results in new ADR), §11.2 Condition 2, §11.3, §16 W-18 predecessor, and §17 R-21 disposition with ADR-025 Rev 4 | team-lead message (ADR-025 revision) |
| 2026-12-06 | Rev 3: V2 cross-review disposition (`reviews/v2-plan/dispositions/plan-mig.md`). Updated §6.2 C-06 category names (J6), C-08 test `TST-LIFE-12`, moved C-19 to 4-category "Not Detectable (log/counter only)" (21 "Not Detectable" rows), added C-04 reconnect note. Updated §6.1 four categories. Added determination method column and evidence mandate, C-19 row, and B-11 test in §6.3. Added §4.1 Conditions 7 (baseline re-extraction) & 8 (vcpkg port) and `PV-51` in item 2. Updated §4.3 Step 1 criteria. Aligned §5.3 with ADR-025 J-1/J-3 wording (J7). Marked §8, §9, §15 as recommendations awaiting user confirmation (J1). Added §9.4 F3 (4) and escalation materials. Unified §10.1 and §11.2 condition lists and added §11.3 re-evaluation. Changed §10.2 monitoring to per-commit. Updated §16 W-01/W-05/W-13/W-18 and added W-22–W-24. Added §4.3 Step 4 CI owner. Added §17 R-16–R-22 and three rows in §18 | team-lead message (V2 review finding dispositions) |
