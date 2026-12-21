---
doc_id: "NET-ADR-029"
doc_title: "ADR-045 Header Paths, Namespaces, Package Names, and Coexistence with the Legacy Module"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-045 Header Paths, Namespaces, Package Names, and Coexistence with the Legacy Module

- Status: Proposed (2026-12-06, Revision 5)
- Reversibility: Hard to reverse (namespaces, header paths, package and target names). Pre-verification before finalization: `PV-45`
- Related: `../api-compatibility.md` §10. ADR-040, ADR-046. Requirements API decisions 4.6, 4.10, 4.11. Scope document D1

## Context

- D1: The new module lives in a new repository. The legacy `network_system` remains separate.
- Source compatibility (`REQ-API-01`) requires preserving the `#include` spellings and symbol spellings used by consumers. Consumers use paths such as `<kcenon/network/interfaces/i_protocol_server.h>` (`R4-C51`) and names such as `kcenon::network::session::messaging_session` (`R4-C96`, `R4-C47`).
- Coexistence (`REQ-MIG-01`): Linking both the legacy module and the new module into the same executable must produce no duplicate symbols, no ODR violations, and no CMake target name collisions. Such executables arise naturally during migration—for example, an application linking both a migrated `pacs_system` and an unmigrated `messaging_system` (`GAP-MIG-07`).
- Package distinction (`REQ-MIG-02`): Consumers must be able to distinguish at configure time whether a discovered package is the legacy module or the new module.
- Existing naming is already fragmented:
  - Provider `784f226` exports package `network_system` (config `lib/cmake/network_system`) and target `network_system::network_system` (`R4-C42`).
  - The vcpkg port exports package `NetworkSystem` and target `NetworkSystem::network-all` (`R4-C88`).
  - Consumers reference `NetworkSystem::NetworkSystem`, `NetworkSystem::network`, and library filenames `NetworkSystem` and `network_system` (`R4-C42`, `R4-C09`, `R4-C13`, `R4-C30`).
  - `pacs_system` creates its own wrapper target `network_system` after a four-stage lookup (`R4-C03`).
  - `database_server` tries multiple candidate names and locates sub-libraries directly (`R4-C21`).
- Use of global `namespace network_system`:
  - `monitoring_system` references `network_system::core::http_client` and similar symbols (`R4-C41`, default-OFF code path).
  - `pacs_system` defines aliases inside `namespace network_system::session` in its own headers (`R4-C47`).
  - `common_system` places error constants inside `namespace network_system` (`R3-C84`); that namespace belongs to `common_system`.
  - `REQ-API-08`: The new module defines no names in `namespace network_system`.
- Installed headers:
  - `784f226` installs `src/internal/` into `include/kcenon/network/internal/` (`R2-C03`, `R1-C86`).
  - The vcpkg port manually copies headers missed by CMake (`R4-C87`).
  - `REQ-API-05`: Public and private headers are separated by an explicit manifest. `REQ-API-04`: Installed headers do not include asio. `REQ-BLD-13`: Each installed public header compiles standalone.
- Legacy repository maintenance scope (Decision 4.11): Unpinned consumers immediately pick up changes on the legacy repository (`R4-C105`). `REQ-MIG-12` prevents breaking changes from landing on the legacy default branch during the transition window.

## Options

### Namespaces and Headers (Decision 4.6)

#### (a) Same header spellings and namespace, distinct ABI name via inline namespace
`namespace kcenon::network { inline namespace abi { ... } }`. Consumer references to `kcenon::network::interfaces::i_session` resolve to `kcenon::network::abi::interfaces::i_session`, embedding `abi` in the mangled link name.
- Pros: Consumer source code requires no edits (`REQ-API-01`). Distinct mangled names eliminate duplicate symbols and link-time ODR collisions with the legacy module (`REQ-MIG-01`).
- Cons:
  - A single translation unit cannot include both legacy and new headers; identical spellings refer to two entities, causing ambiguity or redefinition errors (caught at compile time).
  - Objects from the legacy module and the new module are distinct types; a target cannot pass a legacy session to a new-module function (caught at compile time).
  - If a consumer forward-declares `namespace kcenon::network::interfaces { class i_session; }` before including the real header, a separate namespace and entity are created outside the inline namespace, causing ambiguity errors on subsequent use (caught at compile time). The same declaration after including the real header reopens the inline namespace and compiles cleanly (judgment based on language rules; to be verified with the `PV-45` prototype).
  - The table in R4 §2.7 notes that a `database_server` header forward-declares `i_session` and `i_protocol_server` for struct fields (`gateway_server.h:64-67`). That table row carries no claim ID, so it is not cited as evidence and is instead queued for `PV-45`. If true, that consumer header could break under this option.
  - Using GCC/Clang `abi_tag` attributes to alter only link names is an alternative, but MSVC has no equivalent mechanism, so it cannot serve as a cross-platform solution across all three platforms (judgment).

#### (b) New header path and namespace + thin compatibility headers under legacy names
Define the library under a new name (e.g., `kcenon::net`) and provide alias headers at legacy spellings.
- Pros: Clean separation between new and legacy names.
- Cons: Compatibility alias headers still redefine `kcenon::network::...`, incurring the same single-translation-unit restriction when coexisting in one executable. Because aliases do not change link names, coexistence still relies on the new namespace's mangling. This gives the same effect as (a) while doubling the naming surface to maintain. Consumer forward declarations (`class i_session;`) also collide with type aliases (compile error).

#### (c) Completely new names only
- Cons: Forces edits to every consumer's `#include` directives and symbol names, violating D5 and `REQ-API-01`.

### Installation Path

- (a) Same installation path as the legacy module (`<prefix>/include/kcenon/network/`). Installing both packages into the same prefix overwrites header files; single-prefix package managers such as vcpkg cannot install both simultaneously.
- (b) Separate installation root (`<prefix>/include/kcenon_network/kcenon/network/...`), with the exported target's include directory pointing to that root. Consumer `#include` spellings remain unchanged, and both packages can be installed side by side in the same prefix.

### Package and Target Names

- (a) Reuse legacy names (`network_system`, `network_system::network_system`). Consumer CMake files work unchanged, but packages cannot be distinguished (`REQ-MIG-02` violation) and target names collide in a single configuration (`REQ-MIG-01` violation).
- (b) Export new names only. Consumers update their CMake discovery lines.
- (c) Export new names plus an optional compatibility alias target under the legacy name. Enabling the option reintroduces the problems of (a) in that configuration.

## Decision

### 1. Namespaces: (a) Same Spelling, Distinct ABI via Inline Namespace

- All public declarations reside inside `namespace kcenon::network { inline namespace abi { ... } }`. Sub-namespace spellings (`interfaces`, `facade`, `session`, etc.) match `784f226`.
- The inline namespace name `abi` is provisional. When a major version bump changes the ABI, the inline namespace name changes (ADR-046).
- Nothing is defined in global `namespace network_system` (`REQ-API-08`). `monitoring_system`'s default-OFF path (`R4-C41`) is a migration guide item. `pacs_system`'s own aliases (`R4-C47`) are consumer code and continue to compile as-is because the target `kcenon::network::session::messaging_session` exists (ADR-043 item 3).
- A public forward-declaration header `kcenon/network/fwd.h` (provisional name) is provided, placing forward declarations of public types inside the inline namespace. Consumers that write manual forward declarations replace those lines with a single include of this header. Because this is a source change, it is documented in the migration guide and behavior change list (`C-13`).
- Consequence: Within a single executable, the legacy module and the new module coexist at the target boundary. Any single translation unit includes only one of the two, and objects cannot be passed across the boundary between them.

### 2. Installation Path: (b) Separate Installation Root

- Public headers install under `<prefix>/include/kcenon_network/kcenon/network/...` (root name provisional). The exported target's `INTERFACE_INCLUDE_DIRECTORIES` points to `<prefix>/include/kcenon_network`. Consumer `#include <kcenon/network/...>` spellings remain unchanged.
- Reason: Both packages must be installable in the same prefix so a mixed set of migrating consumers can be built in one environment (judgment). Consumers that manually add include directories instead of linking the target (`R4-C13`, `R4-C19`) must update that path; this is a build-configuration change, not a source change.
- If a single target has both the legacy and new include roots on its include path, whichever appears first wins and the mix may go undetected. Therefore, the primary public header (`kcenon/network/version.h`, provisional name) checks for the legacy module's version macro and emits `#error` if detected. The exact legacy macro name is identified in `PV-45`.

### 3. Package, Target, and File Names: (b) New Names Only

| Item | Legacy Module (`784f226` and port) | New Module (provisional names) |
|------|------------------------------------|--------------------------------|
| CMake package | `network_system`; port: `NetworkSystem` | `kcenon_network` |
| Exported target | `network_system::network_system`; port: `NetworkSystem::network-all` | `kcenon::network` (optional components such as TLS use separate targets like `kcenon::network_tls`, ADR-046) |
| Library filename | `network_system`, `NetworkSystem` | `kcenon_network` |
| vcpkg port | `kcenon-network-system` | `kcenon-network` |
| Version macros | Verified in `PV-45` | `KCENON_NETWORK_VERSION_MAJOR/MINOR/PATCH`, generation discriminator macro `KCENON_NETWORK_GENERATION` = 2 |

- No legacy-name alias targets are exported. Reason: the library must not offer configurations that violate `REQ-MIG-01` or `REQ-MIG-02`. Consumer CMake lookup scripts already probe multiple candidate names (`R4-C03`, `R4-C09`, `R4-C21`), so adding one candidate is a small build update. Per-consumer CMake lines are documented in the migration guide.
- Package version files, vcpkg port version, git tags, and version macros all share the exact same version number (`REQ-MIG-03`, `REQ-MIG-04`).

### 4. Public vs. Private Headers (Decision 4.10): (a) Private Headers Are Not Installed

- An explicit manifest of installed headers is maintained in the repository (`REQ-API-05`). Headers outside the manifest are never installed.
- Public headers correspond to the table in `api-compatibility.md` §10: the D5 set (ADR-040 item 1), the new API, and public injection points in the integration layer (ADR-046 item 2).
- The `internal/` tree from `784f226`, backends, protocol implementations, and test-hook headers are not installed (`REQ-TST-09`).
- Under `detail/`, only `detail/session/messaging_session.h` is installed (ADR-043 item 3, S2). This header includes no other `detail/` headers.
- Public headers do not include asio, OS socket headers (`<sys/socket.h>`, `<winsock2.h>`), or OpenSSL headers (`REQ-API-04`). Native handle types are exposed as integer aliases (ADR-047).
- An automated check compiles each installed public header standalone from the install tree (`REQ-BLD-13`).
- Umbrella header: `kcenon/network/network_system.h` in `784f226` included `internal/` headers (`R2-C03`). The new module provides an umbrella header of the same name including only public headers, unless consumer corpus verification (`PV-42`) shows no consumer includes it, in which case it is omitted.

### 5. Legacy Repository Maintenance Scope (Decision 4.11)

- Recommendation: During the transition period, the legacy repository's default branch accepts only security fixes and build fixes, with no changes to public headers or public behavior (`REQ-MIG-12`). The window and end criteria are governed by `plan/execution/migration.md` (`REQ-MIG-17`).
- Judgment: Adding a bridge in the legacy repository (e.g., forwarding headers pointing to the new module) would expose unpinned consumers (`R4-C105`) to unannounced behavior changes from the new module.

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-API-01` | Tension (mostly satisfied: same `#include` spellings and symbol names). Consumer forward declarations placed before the real header break (`PV-45`). Build configuration (package name, manually added include paths) must be updated |
| `REQ-API-04`, `REQ-API-05`, `REQ-BLD-13` | Satisfied (Section 4) |
| `REQ-API-08` | Satisfied (Section 1) |
| `REQ-MIG-01` | Tension (partial, handed off). Collisions created by the new module (link names, CMake target names, installed headers) are prevented at the target boundary by Sections 1–3. Mixing within one translation unit fails to compile, and mixing include paths on one target triggers the `#error` in Section 2. Remaining gap: shared dependencies (`common_system`, `thread_system`) exist at a single version per executable; whether the legacy module (`784f226`) compiles cleanly against the version required by the new module without duplicate symbols or ODR violations cannot be decided by this ADR (Consequence 5). Owner: Migration Plan §3.2 and `RISK-62` (release owner). Verification: coexistence test `WBS-5.19` |
| `REQ-MIG-02`, `REQ-MIG-03`, `REQ-MIG-04` | Satisfied (Section 3) |
| `REQ-MIG-05` | Satisfied (full public API available solely from the installed package) |
| `REQ-MIG-12` | Tension (recommendation in Section 5) |
| Consumer CMake files | Tension. Discovery lines must be updated; per-consumer guidance is provided in the migration guide |

## Consequences (Obligations and Constraints)

1. Link test: Link one static library using the legacy module (`784f226`) and one static library using the new module into the same executable. Verify in both static and shared configurations: 0 duplicate symbols, both sides' echo servers work at runtime, and 0 ODR reports under ASan and UBSan (`REQ-MIG-01`).
2. Negative compile test verifying that including both legacy and new headers in a single translation unit produces a compile error.
3. Dual-install test installing both packages into the same prefix and confirming `find_package` resolves distinct targets for each.
4. Migration plan constraint: If a public boundary between two consumers passes network types across repositories (e.g., one consumer passing `i_session` to another), both consumers must migrate in the same release.
5. Shared dependency versions: A coexisting executable contains a single version of `common_system` and `thread_system`. The new module requires a `common_system` version containing five new error constants (ADR-048 item 2). Whether the legacy module compiles against that version cannot be resolved by naming, path, or package decisions. Migration Plan §3.2 owns version alignment, and the Consequence 1 link test runs against that aligned version. If version alignment fails, `REQ-MIG-01` does not hold for that combination (`RISK-62`).

## Cost of Reversal

High. The inline namespace name is baked into every mangled symbol, and the installation root and package name are embedded in consumer build files. Changing them after the initial release breaks every consumer build again.

## Pre-Verification

- `PV-45` Coexistence and forward declarations.
  - What to check:
    - Search pinned commits of the 7 consumers for forward declarations or template specializations inside `namespace kcenon::network` or `namespace kcenon { namespace network`.
    - Identify the exact version macro name and defining header in `784f226`.
    - Check whether any public function passes network types (`i_session`, `i_protocol_client`, etc.) across consumer boundaries—for example, whether `pacs_bridge` receives sessions from a `pacs_system` API.
    - Check whether any other repository (such as `pacs_bridge`) includes `pacs_system` public headers containing network type aliases and `variant` (`dicom_session.h`, `R4-C47`, `R4-C80`). If so, both consumers must migrate together (migration constraint 3, Revision 5).
  - What to build: Run the Consequence 1–3 tests using two prototypes (legacy `784f226` and a new prototype), including a configuration where both include roots appear on the include path as in `pacs_bridge` non-standalone builds (pre-finalization check for Decision 4.6).
  - Outcomes that change the decision:
    - Any consumer forward declarations will break under the inline namespace. If there are few, handle them as migration guide items. If they sit in unmodifiable locations (a consumer's public header consumed by downstream users), revisit Section 1.
    - If cross-consumer network type boundaries exist, codify Consequence 4 explicitly in the migration plan.
    - If the link test surfaces duplicate symbols (e.g., shared template instantiations or global variables), move their definitions inside the inline namespace.

## Revisit Conditions

- When `PV-45` produces the outcomes listed above.
- If the user revises D5 to allow symbol renaming, making option (c) viable.
- Once the legacy module is archived (`REQ-MIG-17`) and coexistence is no longer needed; moving the installation root back to the standard path can be reconsidered at a major version bump.

## Revision History
- Revision 5 (2026-12-06): Per Migration Plan `R-11`, added checking whether other repositories include `pacs_system` public headers to `PV-45`.
- Revision 6 (2026-12-06): Strict traceability flagged `REQ-MIG-01` as "satisfied at target boundary" (Tension). Re-read the requirement: while this ADR prevents naming collisions, it cannot govern version alignment of shared dependencies (`common_system`, `thread_system`). Changed judgment from "Satisfied" to partial/handed-off (naming the remaining gap and owner) and added Consequence 5.
