# Contributing to Network System

**Version:** 1.0.0 (staged, Zero-Asio Generation 2)
**Last Updated:** 2026-12-14

Thank you for your interest in contributing to Network System! This guide explains how to build, test, and submit changes.

---

## Table of Contents

- [Code of Conduct](#code-of-conduct)
- [Getting Started](#getting-started)
- [Development Setup](#development-setup)
- [Making Changes](#making-changes)
- [Code Style](#code-style)
- [Testing and Verification Gates](#testing-and-verification-gates)
- [Documentation](#documentation)
- [v1.0 API Freeze Policy](#v10-api-freeze-policy)
- [Submitting Changes](#submitting-changes)
- [Review Process](#review-process)

---

## Code of Conduct

This project adheres to a code of conduct. By participating, you are expected to:

- Be respectful and inclusive
- Welcome newcomers and help them learn
- Focus on what is best for the community
- Show empathy towards other community members

---

## Getting Started

### Prerequisites

Before contributing, ensure you have:

- C++20 compatible compiler:
  - **macOS**: Xcode / Apple Clang 14+
  - **Linux**: GCC 13+ or Clang 17+
  - **Windows**: Visual Studio 2022+ (MSVC 17.4+)
- CMake 3.24 or higher
- Ninja (recommended) and Git
- **Ecosystem dependencies** (required when `-DKCENON_NETWORK_STRICT_DEPS=ON`, default; omit with `-DKCENON_NETWORK_STRICT_DEPS=OFF` for standalone local development):
  - [common_system](https://github.com/kcenon/common_system)
  - [thread_system](https://github.com/kcenon/thread_system)
- **Optional third-party dependency**:
  - OpenSSL 3.5 LTS or 4.x (required when `-DKCENON_NETWORK_ENABLE_TLS=ON`, default; omit with `-DKCENON_NETWORK_ENABLE_TLS=OFF` for No-TLS builds)
- **Zero Asio / zero zlib / zero fmt**: `network_system` v1.0.0 uses native OS event multiplexing (`kqueue`, `epoll`, `IOCP`) and has no Asio, zlib, or fmt dependencies.

### First-Time Contributors

1. **Browse open issues**:
   - [Open Issues](https://github.com/kcenon/network_system/issues)

2. **Read the current v1.0.0 documentation**:
   - [Architecture, Requirements & Verification Suite](docs/design/plan/charter/scope.md)
   - [Migration Guide (`0.1.x` Asio to `1.0.0` Zero-Asio)](docs/MIGRATION.md)
   - [Ecosystem Integration](docs/ECOSYSTEM.md)
   - [SOUP Register](docs/SOUP.md)

---

## Development Setup

### 1. Fork and Clone

```bash
git clone https://github.com/YOUR_USERNAME/network_system.git
cd network_system
git remote add upstream https://github.com/kcenon/network_system.git
```

### 2. Install Dependencies

#### Ubuntu/Debian

```bash
sudo apt update
sudo apt install -y cmake ninja-build build-essential libssl-dev
```

*(Ensure OpenSSL 3.5+ is available for TLS builds, or pass `-DKCENON_NETWORK_ENABLE_TLS=OFF`.)*

#### macOS

```bash
brew install cmake ninja openssl@3.5
```

#### Windows (vcpkg / Visual Studio 2022)

Install Visual Studio 2022 with the C++ CMake tools and Ninja, and provide OpenSSL 3.5+ via vcpkg or `OPENSSL_ROOT_DIR`.

### 3. Build

```bash
# Standalone local build (no installed common_system/thread_system required)
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DKCENON_NETWORK_STRICT_DEPS=OFF \
  -DKCENON_NETWORK_BUILD_EXAMPLES=ON
cmake --build build -j
```

### 4. Run Tests

```bash
ctest --test-dir build --output-on-failure --timeout 15
```

---

## Making Changes

### 1. Create a Feature Branch

```bash
git checkout -b feature/your-feature-name
```

### 2. Make Your Changes

- Follow the code style guidelines and header-purity rules (no OS socket, OpenSSL, or Asio includes in public headers)
- Write tests for new features and bug fixes
- Update documentation as needed

### 3. Commit Your Changes

```bash
git add .
git commit -m "feat: add your feature description"
```

Use conventional commit messages:
- `feat:` for new features
- `fix:` for bug fixes
- `docs:` for documentation
- `refactor:` for code refactoring
- `test:` for adding tests
- `chore:` for maintenance tasks

---

## Code Style

- Follow modern C++20 best practices (RAII, smart pointers, `Result<T>` error returns, no exceptions in public headers)
- Format code with `make format` (`clang-format`) and verify with `make check-format`

---

## Testing and Verification Gates

Run the repository verification gates before opening a pull request:

```bash
make check-format      # clang-format check
make check-headers     # 53/53 standalone header purity check (zero Asio/OpenSSL/OS leaks)
make check-ci          # failure-swallowing & banned API check
make check-gates       # version consistency & zero-Asio/h2c policy gate
make check-docs        # requirements/WBS/issues/traceability verification
make test-fuzz         # ASan+UBSan protocol fuzz corpus runner
make test-resilience   # connection storm, backpressure & timeout resilience suite
make test-install      # downstream find_package + pkg-config integration test
```

---

## Documentation

- Update documentation for any public API or operational behavior changes
- Keep `README.md` and `README.kr.md` synchronized and passing `python3 scripts/readme_lint.py README.md README.kr.md`
- Update `CHANGELOG.md` under `[Unreleased]` for user-visible changes

---

## v1.0 API Freeze Policy

After the `v1.0.0` tag is published, the **public API surface is frozen** under
[Semantic Versioning](https://semver.org/spec/v2.0.0.html). The authoritative public header
manifest is defined in [`cmake/public_headers.cmake`](cmake/public_headers.cmake) (53 public
headers under `include/kcenon/network/`).

### What is frozen

For every public header listed in `cmake/public_headers.cmake`:

- **No symbol removal** — A type, function, or macro that exists at v1.0 may not be removed for the entire v1.x cycle. Use `[[deprecated]]` to signal intent; remove only at v2.0.
- **No rename** — Renaming a public type, function, or namespace is a breaking change.
- **No signature change** — Argument types, return types, default arguments, `noexcept` qualifiers, template parameter packs, and concept constraints are part of the contract.
- **No `throw` introduction** — Enforced by CI. Public functions either return `Result<T>` / `VoidResult` or are `noexcept`.
- **Header purity** — Enforced by `make check-headers`. Public headers must compile standalone and never leak OS socket, OpenSSL, or Asio headers.

### What remains free to evolve

- **`include/kcenon/network/detail/`** and `src/` internals — Not part of the v1.0 public contract and may be reorganized, renamed, or deleted in any v1.x patch.
- **Adding new public symbols** is non-breaking as long as it does not shadow or conflict with existing usage.
- **Adding new overloads** is non-breaking as long as it does not change overload resolution for existing call sites.
- **Source-only changes** behind the public headers (algorithmic improvements, performance optimizations, bug fixes) are non-breaking.

### Submitting changes that touch public headers

Pull requests modifying any header listed in `cmake/public_headers.cmake` must:

1. State whether the change is **additive** (new symbol / new overload) or **breaking** (removal / rename / signature change).
2. Pass `make check-headers` and `make check-gates`.
3. Target a future major version line if breaking rather than the v1.x line.

When in doubt, open an issue against [#964](https://github.com/kcenon/network_system/issues/964) before opening the PR.

---

## Submitting Changes

1. Push your feature branch: `git push -u origin feature/your-feature-name`
2. Open a Pull Request on [GitHub](https://github.com/kcenon/network_system/pulls)
3. Ensure all required CI checks pass before merge

---

## Review Process

1. **Automated checks**: CI pipelines run unit/integration/resilience tests, sanitizers, header purity, and doc audit checks
2. **Code review**: Maintainers review your code
3. **Feedback**: Address any requested changes
4. **Merge**: Squash merge once approved and green

### Local macOS Verification

Ready same-repository PRs into `develop` and `develop -> main` promotions verify macOS arm64 suites locally via the trusted controller (`kcenon-ci`) outside this checkout:

```bash
kcenon-ci plan --repo network_system --pr <number>
kcenon-ci run --repo network_system --pr <number> --merge-sha <reviewed-merge-sha> --publish
kcenon-ci verify-cleanup
```

The read-only Linux workflow `.github/workflows/local-macos.yml` (`macos-15 / clang`) validates the owner-issued `kcenon/macos-isolated` commit status against the PR number, full merge commit SHA, and verified runner removal. Hosted macOS runners are reserved for `v*` release tags.

---

## Questions?

- **Issues**: [GitHub Issues](https://github.com/kcenon/network_system/issues)
- **Email**: kcenon@naver.com

---

Thank you for contributing to Network System!
