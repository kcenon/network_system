# Network System

Status: active | Published release: [v0.1.1](https://github.com/kcenon/network_system/releases/tag/v0.1.1) | Target: **2.0.0** (`KCENON_NETWORK_GENERATION == 2`, Zero-Asio)

> **Language:** **English** | [한국어](README.kr.md)

[![CI](https://github.com/kcenon/network_system/actions/workflows/ci.yml/badge.svg)](https://github.com/kcenon/network_system/actions/workflows/ci.yml)
[![Code Quality](https://github.com/kcenon/network_system/actions/workflows/code-quality.yml/badge.svg)](https://github.com/kcenon/network_system/actions/workflows/code-quality.yml)
[![Coverage](https://github.com/kcenon/network_system/actions/workflows/coverage.yml/badge.svg)](https://github.com/kcenon/network_system/actions/workflows/coverage.yml)
[![Documentation](https://github.com/kcenon/network_system/actions/workflows/build-Doxygen.yaml/badge.svg)](https://github.com/kcenon/network_system/actions/workflows/build-Doxygen.yaml)

## Overview

`network_system` v2.0.0 is an **Asio-free C++20 asynchronous networking library** built on native OS event multiplexing (`kqueue` on macOS/BSD, `epoll` on Linux, `IOCP` on Windows 10/11+) and OpenSSL 3.5 LTS / 4.x with **zero additional third-party dependencies**.

Supported protocols:
- **Transport**: TCP, TLS 1.2/1.3, mTLS (with CRL revocation, OCSP stapling, and zero-downtime `reload_tls` certificate rotation), UDP, DTLS 1.2+ (stateless cookies + multi-peer demux), QUIC (OpenSSL 3.5+/4.x native, multi-stream, uni streams, key update, `RESET_STREAM`)
- **Application**: HTTP/1.1 & HTTPS (chunked, keep-alive, RFC 9110 gzip), WebSocket & WSS (RFC 6455, subprotocols, RFC 7692 `permessage-deflate`), HTTP/2 over TLS (`h2`, HPACK, flow control, trailers, RFC 9218 priorities, RFC 8441 Extended CONNECT), gRPC (Unary/Streaming, gzip, interceptors, `Health`, `ServerReflection v1/v1alpha`, health-aware `round_robin`/`pick_first` LB), HTTP/3 (RFC 9114, QPACK static/dynamic, RFC 9218 `PRIORITY_UPDATE`, RFC 9220 Extended CONNECT)

All **53 public headers** under `include/kcenon/network/**` are standalone-compilable and leak **zero** OS socket, OpenSSL, or Asio headers.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/diagrams/ecosystem-self-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/diagrams/ecosystem-self.svg">
  <img src="docs/assets/diagrams/ecosystem-self.svg" alt="network_system dependency position in the kcenon ecosystem">
</picture>

## Requirements

| Dependency | Requirement |
|---|---|
| C++20 compiler | GCC 13+, Clang 17+, MSVC 2022+, or Apple Clang 14+ |
| CMake | 3.24+ |
| OS | Linux (`epoll`), macOS/BSD (`kqueue`), Windows 10/11+ (`IOCP`) |
| OpenSSL | 3.5 LTS or 4.x (optional when `-DKCENON_NETWORK_ENABLE_TLS=OFF`) |
| [common_system](https://github.com/kcenon/common_system), [thread_system](https://github.com/kcenon/thread_system) | Required when `-DKCENON_NETWORK_STRICT_DEPS=ON` (default) |

## Getting Started

### Build from Source

```bash
cmake -S . -B build -DKCENON_NETWORK_BUILD_EXAMPLES=ON
cmake --build build -j
ctest --test-dir build --output-on-failure --timeout 15
```

For standalone local development without installed `common_system`/`thread_system`, pass `-DKCENON_NETWORK_STRICT_DEPS=OFF`. For No-TLS builds (TCP, UDP, HTTP/1.1, WebSocket, and sans-I/O codecs), pass `-DKCENON_NETWORK_ENABLE_TLS=OFF`.

### CMake Consumption

```cmake
find_package(network_system 2.0.0 CONFIG REQUIRED)

# Umbrella target (legacy alias network_system::network_system is also provided)
target_link_libraries(my_app PRIVATE kcenon::network_all)

# Or modular protocol targets
target_link_libraries(my_app PRIVATE
    kcenon::network_facade
    kcenon::network_http2
    kcenon::network_grpc
    kcenon::network_quic
    kcenon::network_http3
    kcenon::network_dtls
)
```

### vcpkg

```bash
vcpkg install kcenon-network-system --overlay-ports=vcpkg-ports
```

## Documentation

- [Documentation Index](docs/README.md) ([한국어](docs/README.kr.md)) — Full SSOT index and Korean index
- [Architecture Overview](docs/ARCHITECTURE.md) ([한국어](docs/ARCHITECTURE.kr.md)) — Zero-Asio event loop, TLS BIO engine, and modular targets
- [Facade API Guide](docs/FACADE_GUIDE.md) and [API Reference](docs/API_REFERENCE.md) ([한국어](docs/API_REFERENCE.kr.md))
- [Quick Start Guide](docs/guides/QUICK_START.md) ([한국어](docs/guides/QUICK_START.kr.md))
- [Performance Baseline](docs/performance/BASELINE.md) and [Benchmarks Guide](docs/BENCHMARKS.md)
- [Ecosystem Integration](docs/ECOSYSTEM.md) and [kcenon Ecosystem Overview](https://github.com/kcenon/common_system/blob/main/docs/ECOSYSTEM_OVERVIEW.md)
- [Migration Guide (`0.1.x` Asio → `1.0.0` Zero-Asio)](docs/MIGRATION.md)
- [Changelog](CHANGELOG.md) and [Versioning Policy](VERSIONING.md)
- [Architecture, Requirements & Verification Suite](docs/design/plan/charter/scope.md)
- [Runnable Protocol Examples](examples/) (`tcp`, `udp`, `http`, `websocket`, `tls`, `http2`, `grpc`, `quic`, `http3`, `dtls`)

## Verification Gates

```bash
make check-format      # clang-format check
make check-headers     # 53/53 standalone header purity check
make check-ci          # failure-swallowing & banned API check
make check-gates       # version consistency & zero-Asio/h2c policy gate
make check-docs        # requirements/WBS/issues/traceability verification
make test-fuzz         # ASan+UBSan protocol fuzz corpus & libFuzzer runner
make test-resilience   # connection storm, backpressure & timeout resilience suite
make test-install      # downstream find_package + pkg-config integration test
# Continuous CI also enforces 24h soak & interleaved A/B perf regression gates
```

## License

Apache-2.0 WITH LLVM-exception. See [LICENSE](LICENSE) and [LICENSE-THIRD-PARTY](LICENSE-THIRD-PARTY).
