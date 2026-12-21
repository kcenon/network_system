---
doc_id: "NET-ADR-030"
doc_title: "ADR-046 Distribution Format, ABI Policy, and Public Scope of Injection Points"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-046 Distribution Format, ABI Policy, and Public Scope of Injection Points

- Status: Proposed (2026-12-06, Revision 7)
- Reversibility: Hard to reverse (ABI policy, SONAME, and shape of public injection points). Pre-verification before finalization: `PV-46`
- Related: `../api-compatibility.md` §10. ADR-045, ADR-011 items 1 and 5, ADR-007, ADR-008. `runtime-architecture.md` §15.2 item 12. Test and Build Requirements §4 Decision 5

## Context

- The existing build option defaults to `BUILD_SHARED_LIBS OFF` (`R2-C107`). Whether any consumer or packager requires shared libraries is unknown (`ASM-64`).
- Consumer linking patterns:
  - `file_trans_system` locates library files with `find_library(... NAMES NetworkSystem network_system)` (`R4-C13`).
  - `dicom_viewer` locates the static library `NetworkSystem` built by `pacs_system` and wraps it in an `IMPORTED` target (`R4-C30`).
  - `database_server` locates sub-libraries directly inside the provider build directory and uses `/WHOLEARCHIVE` on MSVC (`R4-C21`).
- Macros that alter ABI:
  - The existing `Result` type switches between the `common_system` type and an internal fallback depending on `KCENON_WITH_COMMON_SYSTEM` (`R2-C13`). `file_trans_system` sets the same definition to match ABI (`R4-C16`). `REQ-API-11` requires `Result` to always be the `common_system` type regardless of build options.
  - Test builds attach `NETWORK_ENABLE_TEST_INJECTION` as a `PUBLIC` definition, opening friend-based injection paths in library headers (`R2-C108`). `REQ-TST-09` excludes test hooks from default builds and installed packages.
- Decision 5 options: (a) static only, (b) shared only, (c) both, (d) higher header-only share. Options (b) and (c) make `REQ-BLD-06` (shared-library linker hardening) mandatory. Option (d) shifts hardening macros into consumer translation units (`R10-C08`, `R10-C71`). Whether to apply `-z,nodlopen` is also decided here (`R10-C71`(b)).
- §15.2 item 12: Runtime option injection points (`clock_source`, `resolver`, `ILogger`, tracing hooks, exception handler, seed source, backend factory) appear in installed headers. Which ones are public versus test-only is decided by this ADR. ADR-011 item 5 treats clock and resolver injection points as operational features kept in default builds, while keeping fake implementations strictly in test targets.
- Requirements: `REQ-API-11`, `REQ-BLD-11`, `REQ-TST-13`, `REQ-BLD-01`, `REQ-BLD-02`, `REQ-MIG-03`, `REQ-MIG-05`, `REQ-MIG-10`, `REQ-BLD-06`, `REQ-BLD-09`, `REQ-BLD-10`, `REQ-BLD-13`, `REQ-TST-09`, `REQ-API-34`, `REQ-RT-18`.

## Options

### Distribution Format (Decision 5)

| Option | Pros | Cons |
|--------|------|------|
| (a) Static only | Matches existing default (`R2-C107`). No ABI management required. Fits consumer file-based linking (`R4-C13`, `R4-C30`) | Blocks packagers that require shared libraries (`ASM-64`) |
| (b) Shared only | Single copy per process | Breaks linking setup of all existing static consumers. Introduces `REQ-BLD-06` and ABI management |
| (c) Both, static default | Supports both models | Requires shared-library ABI management and `REQ-BLD-06`; doubles the test matrix |
| (d) Higher header-only share | Reduces linking friction | Hardening flags are determined in consumer translation units (`R10-C08`). Runtime and backends cannot be header-only (judgment) |

### Scope of ABI Stability

- (a) ABI stability across a major version: Requires wrapping all public classes in PIMPL and making configuration structs opaque. Because configuration struct field names and types are part of source compatibility (`REQ-API-02`), they cannot be made opaque.
- (b) ABI stability within a minor version (across patch releases only): Minor versions that append fields to configuration structs change the ABI. `SONAME` encodes both major and minor numbers.
- (c) No ABI guarantee: Little practical difference under static default, but packagers shipping shared libraries would have to rebuild dependents on every patch release.

## Decision

### 1. Distribution Format: (c) Both, Static Default

- Static libraries are the default (`R2-C107`, `ASM-64`). Setting `BUILD_SHARED_LIBS=ON` produces shared libraries.
- Shared builds enforce `REQ-BLD-06`: this repository's CMake attaches `-Wl,-z,relro -Wl,-z,now -Wl,-z,noexecstack` as target link options on ELF (Linux) shared-library targets rather than leaving them to consumer or packager link flags. Judgment: the requirement checks `BIND_NOW`, `GNU_RELRO`, and `GNU_STACK` via `readelf`, which targets ELF artifacts; Mach-O and PE do not have these flags. Windows link protections are governed by `REQ-BLD-07`. Artifacts relinked downstream by packagers are not artifacts of this repository.
- Default symbol visibility is hidden; only public API symbols are exported via export macros.
- Header-only code is restricted to templates and small inline functions. The runtime, backends, and protocol handlers live in compiled library targets so that most hardening options are fixed by this repository's build ("options applied by the repository" in the `REQ-BLD-10` documentation).
- `-z,nodlopen` is not applied. Judgment: it is unknown whether any consumer opens the library via `dlopen` (`ASM-64`), and applying it would cause runtime-only failures for such consumers. Document "not applied" and the rationale in the `REQ-BLD-10` documentation.
- No global self-registration patterns (objects registering themselves via static initialization) are used (`REQ-TST-07`). Consequently, consumers linking without `/WHOLEARCHIVE` (`R4-C21`) will not lose functionality.

### 2. Installed Target Decomposition

| Target (provisional name) | Contents | Dependencies |
|---------------------------|----------|--------------|
| `kcenon::network` | Runtime, OS backends, TCP/UDP, public interfaces, `udp_facade`, `transport_security` (plaintext or pointer to abstract `security_context` base type only), `crypto_random` (single OS source, TLS design ADR-027 3-1), integration layer | `common_system`, `thread_system`. Never depends on OpenSSL in any build |
| `kcenon::network_tls` | TLS transform layer, `tls_client_context`, `tls_server_context`, `secure_session`, TLS factory functions | `kcenon::network`, OpenSSL |
| `kcenon::network_facade` | `tcp_facade` (moved out of `kcenon::network` in Revision 2) | `kcenon::network` (+ `kcenon::network_tls` only in TLS-enabled builds) |
| `kcenon::network_ws`, `kcenon::network_http` | WebSocket, HTTP/1.1, and their facades | `kcenon::network` (+ `kcenon::network_tls` only in TLS-enabled builds). Randomness (WebSocket masking keys) uses core `crypto_random`, so non-TLS packages do not depend on OpenSSL (Revision 3) |

- TLS support is a package build option (CMake option, vcpkg feature, enabled by default), not selected by consumers at link time. Two implementations of the same facade name are never installed side by side.
- In a package built with TLS disabled, passing `use_ssl=true` to a compatibility facade fails at construction with `operation_not_supported`. This check occurs before name resolution and socket creation (structural guarantee and test in TLS design §19.2).
- Rationale (Revision 2, adopting TLS design §19.6 item 1): For a facade to invoke TLS without using global registration (forbidden by `REQ-TST-07`) or consumer-side macros (forbidden by Section 3), the facade target must sit above the TLS target. The only alternatives—offering no TLS-enabled facade (breaking `use_ssl=true` consumers `common_game_server` and `pacs_system`, `R4-C71`) or making `kcenon::network` depend on OpenSSL (defeating the target split)—have strictly worse trade-offs.
- Consumers using `tcp_facade` (`pacs_system`, `database_server`, `common_game_server`; R4 usage table row 1, `R4-C32`) add `kcenon::network_facade` to their link targets (covered under `C-11`).
- Purpose of the split: prevents consumers that do not need OpenSSL from linking it. If protocol scope (ADR-025) changes, this table updates accordingly.
- Test-only targets (simulation backend, `sys_api` injection harness, fake clock, fake resolver) are never installed (ADR-011 item 5, `REQ-TST-09`).
- Consumers linking by library filename (`R4-C13`, `R4-C30`) must link all required library files; this is documented in the migration guide.

### 3. ABI Policy: (b) ABI Stability Across Patch Releases Only

- Shared-library `SONAME` includes both major and minor numbers (e.g., `libkcenon_network.so.2.3`). Patch releases share the same `SONAME` and preserve ABI.
- The inline namespace (ADR-045 item 1) tracks the major version. Two minor versions of the same major version cannot coexist in one process; this is accepted within the source-compatibility scope.
- No public macro may alter public header layouts:
  - `Result`, `VoidResult`, and `error_info` are unconditionally `kcenon::common` types (`REQ-API-11`). Switching macros such as `KCENON_WITH_COMMON_SYSTEM` do not exist in public headers; defining them in consumer code (`R4-C16`) has no effect.
  - Configure time therefore requires `common_system` and `thread_system` unconditionally (`find_package(... REQUIRED)`). Missing dependencies fail configuration with no fallback to bundled substitutes (`REQ-BLD-11`, reversing the legacy warning-and-continue behavior in `R2-C106`). The installed `kcenon_networkConfig.cmake` likewise invokes `find_dependency` unconditionally for both (matching the vcpkg port's mandatory dependencies, `R4-C84`). Revision 5.
  - Test-injection macros never appear in public headers (reversing `R2-C108`). Test hooks exist solely in test-only headers and targets.
  - Feature selection (TLS, WebSocket) is expressed through Section 2 targets, not preprocessor macros.
- ABI verification: Each patch release compares exported public symbols against the previous patch release. Tool selection belongs to the test plan.
- Judgment: Option (a) is infeasible because configuration structs cannot be opaque; option (c) forces packagers using shared libraries to rebuild on every patch. Under a static default, option (b) costs only a public symbol comparison check.

### 3-1. Build Configurations and CI Structure (Revision 6)

Captures only the structural constraints mandated by requirements. Which checks run in which CI cells is owned by Test Plan §4 (§4.2 matrix, §4.3 excluded combinations, §4.4 Windows tooling gaps) and is not duplicated here.

- Sanitizers are separate build configurations (CMake presets). ASan+UBSan and TSan are distinct presets. Both presets disable `_FORTIFY_SOURCE`, and the TSan preset builds with PIE (`REQ-TST-13`). Distribution configurations (Section 1 static and shared) carry no sanitizer flags.
- CI runs unit and integration tests on each supported OS (Linux, macOS, Windows) (`REQ-BLD-01`). Conditions on the Windows row (`ASM-60`, D4) follow the requirement.
- Build, unit/integration tests, ASan+UBSan, TSan, and fuzz crash checks are mandatory pre-merge checks. Failure-swallowing constructs (`continue-on-error`, `halt_on_error=0`, `|| true`) are prohibited (`REQ-BLD-02`).

### 4. Public Scope of Injection Points (§15.2 item 12)

| Injection Point | Visibility | Rationale |
|-----------------|------------|-----------|
| `ILogger` (`common_system`) | Public (runtime options) | Operational feature; accepts the `common_system` interface directly (`R3-C89`) |
| Offload executor `IExecutor` (`common_system`) | Public (runtime options) | ADR-047 |
| Callback exception handler | Public (runtime options) | `REQ-API-32` |
| Clock source `clock_source` | Public (runtime options) | `REQ-RT-18` (mandatory). Tests for `REQ-API-34` pass a fake clock to public components. ADR-011 item 5 |
| Resolver `resolver` | Public (runtime options) | ADR-008, ADR-011 item 5. Custom resolvers are also useful in production |
| Non-cryptographic RNG seed source | Public (runtime options) | `REQ-TST-03`. Operational default is system randomness |
| Tracing/metrics hooks | Public (runtime options) | Observability requirement (Test & Build Decision 11). Hook shape is defined by the observability design |
| Backend factory (`io_backend`) | Test-only header; not installed | ADR-011 items 1 and 5. No investigation evidence that users swap backends |
| `sys_api` function table | Test-only header; not installed | ADR-011 item 5 |
| `crypto_random` failure-injection seam (Revision 7) | Not public. Swapped only at link time via a test-only translation unit in test builds. OS RNG calls live in a single `crypto_random` implementation file and are not in the `sys_api` table. Artifact inspection verifies no such symbol exists in production or installed artifacts | Second-pass review decision `J3`, ADR-011 item 1 |

- Public injection interfaces are abstract classes with virtual functions. Adding virtual functions breaks ABI and is therefore allowed only in minor versions (Section 3).
- Fake implementations of public injection points (fake clock, fake resolver) are not installed (`REQ-TST-09`). Users performing deterministic testing implement the public interfaces themselves. Judgment: shipping fake implementations would require maintaining a separate test-support package, for which there is no evidenced consumer demand.

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-API-11` | Satisfied (Section 3) |
| `REQ-BLD-11` | Satisfied (Section 3: both configure time and installed Config require both dependencies with no fallback) |
| `REQ-TST-13` | Satisfied (Section 3-1; full configuration table in Test Plan §4) |
| `REQ-BLD-01` | Satisfied (Section 3-1; Windows row follows `ASM-60` and D4 conditions) |
| `REQ-BLD-02` | Satisfied (Section 3-1) |
| `REQ-BLD-06` | Satisfied (Section 1: repository CMake attaches linker flags on ELF shared targets, and the release job fails if Consequence 1 checks fail; the default static format is outside the requirement's condition) |
| `REQ-BLD-10`, `REQ-BLD-13` | Tension (Sections 1 and 2 enable the required documentation and verification) |
| `REQ-TST-09` | Satisfied (Sections 2 and 4) |
| `REQ-API-34`, `REQ-RT-18` | Satisfied (clock injection point is public) |
| `REQ-MIG-05` | Satisfied (full public API available solely from the installed package) |
| Consumer filename-based linking | Tension. The Section 2 split produces multiple library files; documented in the migration guide |

## Consequences (Obligations and Constraints)

1. Include both static and shared configurations in the CI matrix. Run `REQ-BLD-06` checks on shared artifacts (`BIND_NOW` or `FLAGS_1` `NOW` in `readelf -d`, `GNU_RELRO` in `readelf -l`, and non-`RWE` `GNU_STACK`). Any mismatch fails the release job (`TST-BLD-13`).
2. Run public symbol comparison on every patch release.
3. Verify that installed outputs contain no test-only headers or targets (`REQ-TST-09`).
4. Verify that no `#ifdef` in public headers alters struct/class layout. Platform conditionals are allowed; build-option conditionals are prohibited.

## Cost of Reversal

High. Consumers and packagers rely on the `SONAME` policy and public injection interfaces after the initial release. The target split in Section 2 is Medium (splitting later is more expensive than merging).

## Pre-Verification

- `PV-46` Linking formats and shared-library usage (extends verification work for `ASM-64`).
  - What to check:
    - Triplets used by the vcpkg port and registry (whether dynamic triplets are used).
    - Linking formats across the 7 consumers (static vs. shared, filename linking, direct sub-library linking).
    - Whether any consumer loads the network library—or a plugin linked against it—via `dlopen`.
    - Why `database_server` uses `/WHOLEARCHIVE` (whether it relies on static registration symbols).
  - Outcomes that change the decision:
    - If no consumer or packager uses shared libraries, narrow Section 1 to (a) static only and drop the Section 3 shared ABI policy from the initial release.
    - If no consumer uses `dlopen`, reconsider enabling `-z,nodlopen`.
    - If `/WHOLEARCHIVE` is used for static registration symbols, document the replacement mechanism in the migration guide.

## Revisit Conditions

- When `PV-46` produces the outcomes listed above.
- When a packager or distribution requires shared libraries as the default.
- When the observability design specifies a different mechanism for tracing hooks (e.g., `common_system` `IMonitor`) instead of a public interface.

## Revision History

- Revision 2 (2026-12-06): Adopted TLS design §19.6 item 1 and updated the Section 2 table. Moved `tcp_facade` into `kcenon::network_facade`, and linked `kcenon::network_tls` into facade, WebSocket, and HTTP targets only in TLS-enabled builds (initially `kcenon::network` contained both TCP and UDP facades).
- Revision 3 (2026-12-06): Aligned with TLS design Revision 3 by placing `crypto_random` (OS source) in `kcenon::network` and noting that the WebSocket target does not depend on OpenSSL for randomness.
- Revision 5 (2026-12-06): Added `REQ-BLD-11` (mandatory core dependencies) to Section 3 and the requirements table.
- Revision 6 (2026-12-06): Added Section 3-1 (build configurations and CI structure) and added `REQ-TST-13`, `REQ-BLD-01`, and `REQ-BLD-02` to the requirements table, deferring matrix details to Test Plan §4.
- Revision 7 (2026-12-06): Fixed garbled text from second-pass review `V2-B-24` ("R4 usage table row 1"). Added the `crypto_random` failure-injection seam row to Section 4 per decision `J3` (test-build only, absent from installed artifacts; governed by core design ADR-011).
- Revision 8 (2026-12-06): Strict traceability flagged `REQ-BLD-06` as "applied to shared form" (Tension). Re-read the requirement: added the exact flag set, attachment site (repository CMake target link options), and target format (ELF) to Section 1, and added the check items and release-job failure behavior to Consequence 1. Updated judgment to "Satisfied" as no tension remains.
