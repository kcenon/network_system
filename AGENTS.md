# network_system

Repository guidance for AI coding agents working on `kcenon_network` (`KCENON_NETWORK_GENERATION == 2`).

## Project Overview

`kcenon_network` v1.0.0 is an **Asio-free C++20 asynchronous networking library** replacing legacy `kcenon/network_system`.

- **OS Backends**: Native `kqueue` (macOS/BSD), `epoll` (Linux), `IOCP` (Windows) behind `execution_env`.
- **Protocols**: TCP, TLS 1.2/1.3, mTLS, UDP, DTLS 1.2+, HTTP/1.1, HTTPS, WebSocket/WSS, HTTP/2 (`h2` over TLS), gRPC (Unary + Server/Client/Bidi streaming, `gzip` RFC 1952, interceptors, `Health/Check+Watch`, `ServerReflection v1`, round-robin LB), OpenSSL 3.5+/4.x native QUIC (multi-stream, unidirectional streams, session resumption, 1-RTT key update, `RESET_STREAM`), and HTTP/3 (RFC 9114 + RFC 9204 QPACK static/dynamic/Huffman).
- **Dependencies**: C++20 stdlib + OpenSSL 3.5+/4.x (optional when `-DKCENON_NETWORK_ENABLE_TLS=OFF`) + `kcenon` ecosystem (`common_system`, `thread_system`).

## Hard Invariants

1. **Zero new third-party dependencies**: No `asio`, `nghttp2`, `grpc++`, `msquic`, `protobuf`, or `zlib`.
2. **Public header hygiene (`TST-BLD-02`, `REQ-API-04`)**: Every header in `cmake/public_headers.cmake` must compile standalone and contain zero OS socket, OpenSSL, or Asio includes.
3. **Thread discipline**: No raw `std::thread` or `std::jthread` in `include/` or `src/` outside `src/integration/execution_env.cpp`.
4. **Security policy (`REQ-SEC-02`, `ADR-028`)**: Plaintext HTTP/2 (`h2c`) is intentionally excluded; HTTP/2 and gRPC require TLS with ALPN `"h2"`.
5. **4-way version consistency (`TST-BLD-14`)**: `CMakeLists.txt`, `include/kcenon/network/version.h`, `vcpkg.json`, and `CHANGELOG.md` must match.
6. **English documentation**: Keep `docs/`, `README.md`, `CHANGELOG.md`, `CONTRIBUTING.md`, `CODE_OF_CONDUCT.md`, and `VERSIONING.md` strictly in English.
7. **Formatting & license**: Follow `.clang-format` (Google-based, 4-space indent, 100-column limit) and include the Apache-2.0 WITH LLVM-exception header on all C++ files.

## Common Commands

```bash
# Configure & test (Static + TLS + Examples)
cmake -S . -B build/cmake-tls -DKCENON_NETWORK_STRICT_DEPS=OFF -DKCENON_NETWORK_BUILD_EXAMPLES=ON
cmake --build build/cmake-tls -j
ctest --test-dir build/cmake-tls --output-on-failure --timeout 15

# No-TLS build (zero OpenSSL)
cmake -S . -B build/cmake-notls -DKCENON_NETWORK_STRICT_DEPS=OFF -DKCENON_NETWORK_ENABLE_TLS=OFF
cmake --build build/cmake-notls -j
ctest --test-dir build/cmake-notls -L "NO_TLS" --output-on-failure --timeout 15

# Quality & static gates
make check-format
python3 -I tools/check_standalone_headers.py
python3 -I tools/check_ci_gates.py
python3 -I tools/check_gates.py
make check-docs

# Fuzzing (ASan+UBSan), benchmarks, and install consumer test
make test-fuzz
make bench
make test-install
```

## Documentation & Branching Conventions

- **Diagrams**: Active Markdown docs use declarative Light/Dark SVG pairs under `docs/assets/diagrams/`. Do not embed Mermaid blocks in active docs.
- **Doc checks**: Run `python3 scripts/readme_lint.py README.md README.kr.md`, `make check-docs`, and `common_system` `diagram-gen lint` / `doc_audit`.
- **Branching**: Feature PRs squash-merge into `develop`; `develop` promotes to `main` via merge commit (`gh pr merge --merge`). Never direct-push to `main` or `develop`.
