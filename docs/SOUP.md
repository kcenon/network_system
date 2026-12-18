---
doc_id: "NET-PROJ-005"
doc_title: "SOUP List &mdash; network_system"
doc_version: "2.0.0"
doc_date: "2026-12-14"
doc_status: "Released"
project: "network_system"
category: "PROJ"
---

# SOUP List &mdash; network_system

> **SSOT**: This document is the single source of truth for **SOUP List &mdash; network_system**.

> **Software of Unknown Provenance (SOUP) Register per IEC 62304:2006+AMD1:2015 &sect;8.1.2**
>
> This document is the authoritative reference for all external software dependencies of
> `network_system` v1.0.0 (`KCENON_NETWORK_GENERATION == 2`, Zero-Asio).
> Every entry includes title, manufacturer, unique version identifier, license, and known anomalies.

| Document | Value |
|----------|-------|
| IEC 62304 Reference | &sect;8.1.2 Software items from SOUP |
| Last Reviewed | 2026-12-14 |
| network_system Version | 1.0.0 (staged; Zero-Asio Generation 2) |

---

## Production SOUP (Mandatory Runtime)

**None.** `network_system` v1.0.0 has **zero mandatory third-party SOUP dependencies**.
Asynchronous I/O is implemented directly on native OS event multiplexing (`kqueue` on macOS/BSD,
`epoll` on Linux, `IOCP` on Windows 10/11+), and HTTP/gRPC/WebSocket gzip compression is
implemented in-tree without external libraries.

---

## Optional SOUP

| ID | Name | Manufacturer | Version | License | Usage | Safety Class | Linking | Known Anomalies |
|----|------|-------------|---------|---------|-------|-------------|---------|-----------------|
| SOUP-003 | [OpenSSL](https://www.openssl.org/) | OpenSSL Software Foundation | 3.5 LTS or 4.x | Apache-2.0 | TLS 1.2/1.3, mTLS, HTTP/2, gRPC, QUIC, HTTP/3, and DTLS (`tls` feature, default `ON`; omitted when `-DKCENON_NETWORK_ENABLE_TLS=OFF`) | C | Dynamic | Tracked via OpenSSL security advisories and CI SHA256-verified builds |

---

## Internal Ecosystem Dependencies

These are first-party kcenon ecosystem components (not third-party SOUP), required when
`-DKCENON_NETWORK_STRICT_DEPS=ON` (default; omitted for standalone local builds with
`-DKCENON_NETWORK_STRICT_DEPS=OFF`):

| Name | Maintainer | Manifest Package | License | Usage |
|------|-----------|------------------|---------|-------|
| [common_system](https://github.com/kcenon/common_system) | kcenon | `kcenon-common-system` | Apache-2.0 WITH LLVM-exception | `Result<T>` error handling, shared interfaces |
| [thread_system](https://github.com/kcenon/thread_system) | kcenon | `kcenon-thread-system` | Apache-2.0 WITH LLVM-exception | Thread pool and execution backend |

---

## Development/Test SOUP (Not Deployed)

**None.** `network_system` v1.0.0 uses in-tree C++20 unit, integration, resilience, fuzz, and
benchmark harnesses (`tests/`) with zero third-party test or benchmark framework dependencies.

---

## Retired SOUP (Removed in v1.0.0 Zero-Asio Migration)

Retained below for IEC 62304 change-control traceability from `v0.1.x` to `v1.0.0`:

| Former ID | Name | Former Version | License | Disposition |
|-----------|------|---------------|---------|-------------|
| SOUP-001 | Standalone Asio | 1.30.2 | BSL-1.0 | **Removed** &mdash; replaced by native OS backends (`kqueue`/`epoll`/`IOCP`) |
| SOUP-002 | zlib | 1.3.1 | Zlib | **Removed** &mdash; replaced by zero-dependency RFC 1952/9110 gzip implementation |
| SOUP-004 | LZ4 | 1.9.4 | BSD-2-Clause | **Removed** &mdash; no longer linked in v1.0.0 |
| SOUP-005 | gRPC | 1.51.1 | Apache-2.0 | **Removed** &mdash; replaced by native HTTP/2-based gRPC implementation |
| SOUP-006 | Protocol Buffers | 3.21.12 | BSD-3-Clause | **Removed** &mdash; no external protobuf runtime dependency in v1.0.0 |
| SOUP-T01 | Google Test | 1.14.0 | BSD-3-Clause | **Removed** &mdash; replaced by in-tree C++20 test harness |
| SOUP-T02 | Google Benchmark | 1.8.3 | Apache-2.0 | **Removed** &mdash; replaced by in-tree benchmark harness |

---

## Safety Classification Key

| Class | Definition | Example |
|-------|-----------|---------|
| **A** | No contribution to hazardous situation | Diagnostics, formatting |
| **B** | Non-serious injury possible | Network I/O, framing |
| **C** | Death or serious injury possible | TLS encryption, certificate validation |

---

## Manifest & Version Control (IEC 62304 Compliance)

External dependencies are declared in [`vcpkg.json`](../vcpkg.json) and enforced in
[`CMakeLists.txt`](../CMakeLists.txt) (`find_package(OpenSSL 3.5 REQUIRED)` when
`KCENON_NETWORK_ENABLE_TLS=ON`). Zero-Asio purity is enforced on every PR by
`make check-headers` and `make check-gates`.

---

## Version Update Process

When updating any SOUP dependency:

1. Update the version requirement in `CMakeLists.txt`, `vcpkg.json`, and CI workflows
2. Update the corresponding row in this document and `Last Reviewed` date
3. Verify known anomalies against CVE databases (OSV / OpenSSL advisories)
4. Run full CI/CD pipeline (`make check-headers`, `make check-gates`, sanitizers, TLS tests)
5. Document the change in the PR description and [`CHANGELOG.md`](../CHANGELOG.md)

---

## License Compliance Summary

| License | Count | Scope | Copyleft | Obligation |
|---------|-------|-------|----------|------------|
| Apache-2.0 | 1 | Optional runtime SOUP (OpenSSL) | No | Include license + NOTICE file |
| Apache-2.0 WITH LLVM-exception | 2 | Internal ecosystem dependencies (`common_system`, `thread_system`) | No | Include license + NOTICE + copyright notice (LLVM exception) |

> **No LGPL or copyleft dependencies** in `network_system`. All runtime and optional dependencies
> are permissive and Apache-2.0 WITH LLVM-exception compatible.
