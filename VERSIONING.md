# Versioning Policy

This document is the single source of truth (SSOT) for how `kcenon_network`
(`KCENON_NETWORK_GENERATION == 2`) is versioned and released.

## Overview

`kcenon_network` follows [Semantic Versioning 2.0.0](https://semver.org/spec/v2.0.0/).

## Version Format

Given a version number `MAJOR.MINOR.PATCH`, increment the:

- **MAJOR** version for incompatible (breaking) public API or ABI changes
- **MINOR** version for backward-compatible new functionality
- **PATCH** version for backward-compatible bug fixes

## Where the Version Lives (4-Way Consistency Gate)

The canonical version is declared in [`CMakeLists.txt`](CMakeLists.txt) via
`project(kcenon_network VERSION X.Y.Z ...)` and enforced across all four locations
by `python3 -I tools/check_gates.py` (`TST-BLD-14`):

1. [`CMakeLists.txt`](CMakeLists.txt) — `project(kcenon_network VERSION X.Y.Z ...)`
2. [`include/kcenon/network/version.h`](include/kcenon/network/version.h) —
   `KCENON_NETWORK_VERSION_MAJOR/MINOR/PATCH` and `KCENON_NETWORK_GENERATION` (`2`)
3. [`vcpkg.json`](vcpkg.json) — `version-semver`
4. [`CHANGELOG.md`](CHANGELOG.md) — dated release section

## ABI & SOVERSION Guarantees

- Shared libraries export only symbols annotated with `KCENON_NETWORK_API`
  (`CMAKE_CXX_VISIBILITY_PRESET=hidden`, `CMAKE_VISIBILITY_INLINES_HIDDEN=ON`).
- Public types live inside `kcenon::network::abi` (`inline namespace abi`) for
  explicit ABI boundary management.
- `SOVERSION` tracks `MAJOR.MINOR`; `find_package(kcenon_network CONFIG)` uses
  `SameMajorVersion` compatibility.
- Internal implementation details under `detail::` or `*_internal::` namespaces
  are not part of the public ABI and may change in any release.

## Release Process

1. Update the version in `CMakeLists.txt`, `include/kcenon/network/version.h`,
   and `vcpkg.json`.
2. Move entries in [`CHANGELOG.md`](CHANGELOG.md) from `[Unreleased]` into a
   new dated `[X.Y.Z]` section.
3. Verify all gates pass (`python3 -I tools/check_gates.py`,
   `python3 -I tools/check_standalone_headers.py`, `make check-format`,
   `make check-docs`, CTest across Static/Shared/No-TLS).
4. Create and push a git tag matching `vX.Y.Z`.

## Related Documents

- [`CMakeLists.txt`](CMakeLists.txt) — authoritative `PROJECT_VERSION`
- [`CHANGELOG.md`](CHANGELOG.md) — notable changes following Keep a Changelog 1.1.0
- [`docs/MIGRATION.md`](docs/MIGRATION.md) — migrating from legacy `network_system` v1
