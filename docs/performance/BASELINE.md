---
doc_id: "NET-PERF-008"
doc_title: "Network System - Performance Baseline Metrics"
doc_version: "1.1.0"
doc_date: "2026-12-20"
doc_status: "Released"
project: "network_system"
category: "PERF"
---

# Network System - Performance Baseline Metrics

> **SSOT**: This document is the single source of truth for **Network System - Performance Baseline Metrics**.

**English** | [한국어](BASELINE.kr.md)

**Version**: development (matches `VERSION`)
**Last Updated**: 2025-10-26 (Asia/Seoul)
**Phase**: Phase 0 - Foundation
**Status**: ⚠️ Synthetic microbenchmarks captured; real network baselines pending

---

## 📋 Overview

This document summarizes the CPU-only Google Benchmark results currently available for network_system. The measurements below cover message allocation/copy, mocked connection handling, and session bookkeeping; they do **not** include socket I/O, kernel-level networking, or TLS. Real end-to-end baselines will be added after the remaining roadmap items land.

**Primary Measurement Environment**: Intel i7-12700K (production reference)
**Secondary Environment**: Apple M1 (development testing)

---

## System Information

### Reference Hardware Configuration (Primary)
- **CPU**: Intel i7-12700K @ 3.8GHz (12 cores, 20 threads)
- **RAM**: 32 GB DDR4
- **Network**: Loopback (localhost testing)
- **OS**: Ubuntu 22.04 LTS
- **Compiler**: GCC 11.4 with -O3 optimization
- **Build Type**: Release
- **C++ Standard**: C++20

### Development Hardware Configuration (Secondary)
- **CPU**: Apple M1 (ARM64, 8 cores)
- **RAM**: 8 GB
- **Network**: Loopback (localhost testing)
- **OS**: macOS 26.1
- **Compiler**: Apple Clang 17.0.0
- **Build Type**: Release (-O3)
- **C++ Standard**: C++20

---

## Performance Metrics (Intel i7-12700K, Ubuntu 22.04, GCC 11 `-O3`)

The following table captures the CPU-only Google Benchmark results from `benchmarks/message_throughput_bench.cpp`. Each benchmark runs entirely in-process (allocating `std::vector<uint8_t>` buffers and copying them); no sockets are opened and no packets leave the host. Use these numbers to reason about serialization/copy overheads only.

| Benchmark | Payload | CPU time per op (ns) | Approx throughput | Scope |
|-----------|---------|----------------------|-------------------|-------|
| MessageThroughput/64B | 64 bytes | 1,300 | ~769,000 msg/s | In-memory allocation + memcpy |
| MessageThroughput/256B | 256 bytes | 3,270 | ~305,000 msg/s | In-memory allocation + memcpy |
| MessageThroughput/1KB | 1 KB | 7,803 | ~128,000 msg/s | In-memory allocation + memcpy |
| MessageThroughput/8KB | 8 KB | 48,000 | ~21,000 msg/s | In-memory allocation + memcpy |

Connection and session benchmarks (`benchmarks/connection_bench.cpp`, `benchmarks/session_bench.cpp`) currently use mock objects that emulate work (for example, by calling `std::this_thread::sleep_for`). Because they do not exercise real sockets or memory pools, previous claims about connection establishment time, memory consumption, or session overhead have been removed until representative measurements exist.

---

## Current Findings

- ✅ Google Benchmark suites compile and run with `NETWORK_BUILD_BENCHMARKS=ON`
- ✅ Synthetic serialization/memory-copy hot paths are measured and reproducible
- ✅ WebSocket protocol support (RFC 6455) implemented with client/server API
- ⚠️ Real network latency/throughput and memory baselines have not yet been captured (TCP, UDP, WebSocket)
- ⚠️ Zero-copy pipelines and connection pooling remain roadmap items (see `IMPROVEMENTS.md`)

---

## Baseline Validation

### Phase 0 Checklist
- [x] Benchmark infrastructure (`benchmarks/` + Google Benchmark) ✅
- [x] Synthetic serialization/copy metrics captured ✅
- [x] Real network throughput baseline ✅ (Phase 7)
- [x] Real latency distribution (P50/P95/P99) ✅ (Phase 7)
- [x] Memory footprint under load ✅ (Phase 7)
- [x] Concurrent connection stress baseline ✅ (Phase 7)

---

## Real Network Performance Metrics

**Status**: 🔄 Load testing infrastructure ready; awaiting initial baseline run
**Phase**: Phase 7 - Network Load Testing & Real Baseline Metrics

Unlike the synthetic CPU-only benchmarks above, the following metrics will measure actual TCP/UDP/WebSocket communication over the network stack, including:
- Real socket I/O and kernel network stack overhead
- Protocol framing and handshake costs
- End-to-end latency distributions (P50/P95/P99)
- Memory consumption during real network operations
- Concurrent connection handling capacity

### Load Test Infrastructure

The load test suite is implemented in `integration_tests/performance/` with the following components:

**Test Executables:**
- `tcp_load_test` - TCP throughput, latency, and concurrency tests
- `udp_load_test` - UDP throughput, packet loss, and burst performance
- `websocket_load_test` - WebSocket message throughput and ping/pong latency

**Measurement Framework:**
- `MemoryProfiler` - Cross-platform RSS/heap/VM measurement (Linux/macOS/Windows)
- `ResultWriter` - JSON/CSV output for CI integration
- `test_helpers::Statistics` - P50/P95/P99 latency percentile calculation

**Automation:**
- GitHub Actions workflow: `.github/workflows/network-load-tests.yml`
- Metrics collection: `scripts/collect_metrics.py`
- Baseline update: `scripts/update_baseline.py`

### Methodology

Each protocol is tested with:
- **Message sizes:** 64B, 512B, 1KB, 64KB (protocol-dependent)
- **Test iterations:** 1000 messages per test
- **Concurrent connections:** 10 and 50 clients
- **Measurement:** Throughput (msg/s), latency percentiles (P50/P95/P99), memory (RSS)
- **Environment:** Localhost loopback for consistency

### Running Load Tests

```bash
# Build with integration tests
cmake -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=ON
cmake --build build -j

# Run individual protocol tests
./build/bin/integration_tests/tcp_load_test
./build/bin/integration_tests/udp_load_test
./build/bin/integration_tests/websocket_load_test

# Results are written to JSON files:
# tcp_64b_results.json, udp_64b_results.json, websocket_text_64b_results.json
```

### Automated Baseline Collection

The GitHub Actions workflow runs load tests weekly and can be manually triggered:

```bash
# Manual workflow trigger with baseline update
gh workflow run network-load-tests.yml --field update_baseline=true
```

Results are collected per platform (Ubuntu/macOS/Windows) and can be reviewed before merging into BASELINE.md.

### Measured Loopback Metrics (64-byte ping-pong, 1000 iterations)

Measured via `tcp_facade` (with `set_span_receive_callback`), `udp_facade`, and `websocket_facade` over `127.0.0.1` loopback in Release (`-O2`, 100 warmup messages followed by 1000 timed echo roundtrips; median of 3 runs on `darwin-arm64`):

| Protocol   | Throughput   | Latency P50  | Latency P95  | Latency P99  | Memory (RSS) | Platform     |
|------------|--------------|--------------|--------------|--------------|--------------|--------------|
| TCP        | 25,349 msg/s | 0.037 ms     | 0.064 ms     | 0.083 ms     | 2.00 MB      | darwin-arm64 |
| UDP        | 35,707 msg/s | 0.028 ms     | 0.034 ms     | 0.038 ms     | 2.28 MB      | darwin-arm64 |
| WebSocket  | 32,694 msg/s | 0.030 ms     | 0.039 ms     | 0.046 ms     | 2.52 MB      | darwin-arm64 |

### Standalone Runtime and Protocol Benchmarks (Before vs After)

Measured using the CI A/B harness (`tests/bench/bench_runtime.cpp` and `tests/bench/bench_protocols.cpp`, compiled with `g++ -std=c++20 -O2`, 5 rounds via `compare_benchmarks.py` comparing `origin/main` `5b442c85` vs optimized `HEAD` on Apple Silicon `darwin-arm64`, `kqueue` backend):

| Benchmark | Pre-Optimization (Median) | Optimized (Median) | Delta |
|-----------|---------------------------|--------------------|-------|
| `BM_TimerHeapScheduleFire` | 31.40 us | 167.07 ns | -99.5% |
| `BM_WebSocketMaskedCodec1KB` | 1.67 us | 255.98 ns | -84.6% |
| `BM_H2HpackRoundtrip` | 2.55 us | 1.06 us | -58.5% |
| `BM_H2Conn4KDuplex` | 4.51 us | 1.91 us | -57.6% |
| `BM_OsLoopOneWayP99` | 3.79 us | 1.79 us | -52.7% |
| `BM_Http1Parse1KB` | 340.82 ns | 282.62 ns | -17.1% |
| `BM_OsLoopOneWayP50` | 1.88 us | 1.58 us | -15.5% |
| `BM_GrpcFrame4KCodec` | 193.63 ns | 191.54 ns | -1.1% |
| `BM_WsDeflate4KCodec` | 10.16 us | 10.07 us | -0.9% |
| `BM_GrpcGzip4KCodec` | 30.78 us | 30.63 us | -0.5% |
| `BM_H3QpackRoundtrip` | 1.53 us | 1.53 us | -0.1% |
| `BM_SlotTableAllocLookupRelease` | 24.08 ns | 24.07 ns | -0.0% |

Note: Linux/Windows CI runners update per-platform numbers using `scripts/update_baseline.py`.

---

## Post-`thread_system` P0-P3 (`1e025c97`) / Tier 3 Refresh

Revalidated `network_system` (`2a42834d`) out-of-tree against updated Tier 0-3 `main` checkouts (`common_system` `31978e9`, `thread_system` `1e025c97`, `logger_system` `aa67751`, `database_system` `720ddf5`, `monitoring_system` `d6a8a073`) on an 8-core Apple M1 (`darwin-arm64`, macOS 27.2.1, Apple Clang 21.0.0, `kqueue` backend, OpenSSL 3.5.9).

### Integration Summary

- With `KCENON_NETWORK_STRICT_DEPS=ON`, `kcenon_network_core` links `common_system::common_system` (`31978e9`) and `kcenon_network_integration` links `thread_system::thread_system` (`1e025c97`); `include/kcenon/network/result.h` delegates `Result<T>`, `VoidResult`, and `error_info` directly to `<kcenon/common/patterns/result.h>`.
- `execution_env` owns dedicated event-loop threads (`kqueue`/`epoll`/`IOCP`), a bounded blocking worker pool, and a reaper thread, while exposing `execution_env_options::external_submit` for optional `kcenon::thread::thread_pool` injection (verified end-to-end with `kcenon::thread::make_callable_job()` over live TCP loopback in `test_facade_e2e`).
- Core runtime and protocol hot paths (`slot_table`, `timer_heap`, `event_loop`, `stream_conn`, `http1_parser`, `ws_frame`, `hpack`, `h2_connection`, `qpack`, `grpc`) do not dispatch per-message through `thread_system::thread_pool`, preserving all PR #1239 optimizations with zero regressions.
- Fixed side-effecting `assert(...)` calls in `tests/bench/bench_runtime.cpp`, `tests/bench/bench_protocols.cpp`, and `tests/install/consumer.cpp` so `-O3 -DNDEBUG` Release builds execute cleanly without warnings or stripped setup calls.

### Runtime and Protocol Benchmarks (Post-Tier-3 Refresh, 5-Round Medians)

Measured using the CI harness (`tests/bench/bench_runtime.cpp` and `tests/bench/bench_protocols.cpp`, 1 discarded warmup + 5 rounds, `compare_benchmarks.py` against `2a42834d` same-machine medians):

| Benchmark | Prior `2a42834d` (`-O2`) | Tier 0-3 (`-O2` Median) | Delta (`-O2`) | Tier 0-3 (`-O3 -DNDEBUG` Median) |
|-----------|-------------------------:|--------------------------:|--------------:|---------------------------------:|
| `BM_TimerHeapScheduleFire` | 169.84 ns | 166.69 ns | -1.85% | 165.93 ns |
| `BM_WebSocketMaskedCodec1KB` | 256.52 ns | 264.34 ns | +3.05% | 262.76 ns |
| `BM_H2HpackRoundtrip` | 1.06 us | 1.07 us | +0.86% | 1.15 us |
| `BM_H2Conn4KDuplex` | 1.93 us | 1.90 us | -1.54% | 1.91 us |
| `BM_OsLoopOneWayP99` | 1.79 us | 1.75 us | -2.34% | 1.75 us |
| `BM_Http1Parse1KB` | 282.62 ns | 283.99 ns | +0.49% | 271.90 ns |
| `BM_OsLoopOneWayP50` | 1.58 us | 1.58 us | +0.00% | 1.58 us |
| `BM_GrpcFrame4KCodec` | 191.54 ns | 199.23 ns | +4.01% | 196.39 ns |
| `BM_WsDeflate4KCodec` | 10.13 us | 10.25 us | +1.20% | 10.23 us |
| `BM_GrpcGzip4KCodec` | 30.64 us | 30.92 us | +0.91% | 30.86 us |
| `BM_H3QpackRoundtrip` | 1.54 us | 1.51 us | -1.81% | 1.50 us |
| `BM_SlotTableAllocLookupRelease` | 23.97 ns | 24.44 ns | +1.94% | 24.21 ns |

Summary from `compare_benchmarks.py`: `0 regressions`, `12 neutral` (`-2.34%` to `+4.01%`, CV `0.3%` to `3.6%`).

### Loopback Facade Revalidation (`STRICT_DEPS=ON`)

Measured over `127.0.0.1` loopback in Release (`-O2 -DNDEBUG`, 100 warmup messages + 1000 timed echo roundtrips, 3-run median on `darwin-arm64`) linked against `common_system` (`31978e9`) and `thread_system` (`1e025c97`):

| Protocol | Throughput | Latency P50 | Latency P95 | Latency P99 | Memory (RSS) | Platform |
|----------|------------|-------------|-------------|-------------|--------------|----------|
| TCP | 36,063 msg/s | 0.028 ms | 0.033 ms | 0.041 ms | 2.44 MB | darwin-arm64 |
| UDP | 37,895 msg/s | 0.026 ms | 0.032 ms | 0.039 ms | 2.73 MB | darwin-arm64 |
| WebSocket | 34,132 msg/s | 0.029 ms | 0.036 ms | 0.042 ms | 3.00 MB | darwin-arm64 |

### Verification Status

- Release Static+TLS+Examples (`-O3 -DNDEBUG`, `KCENON_NETWORK_STRICT_DEPS=ON`): `16/16` CTest suites passed (including `test_facade_e2e` with `kcenon::thread::thread_pool` + `make_callable_job()`).
- Release Install + Consumer (`-DCMAKE_BUILD_TYPE=Release`, `kcenon::network_all` and `network_system::network_system`): `2/2` consumer binaries passed.
- Release No-TLS (`-O3 -DNDEBUG`, `KCENON_NETWORK_STRICT_DEPS=ON`, `KCENON_NETWORK_ENABLE_TLS=OFF`): `13/13` `NO_TLS` CTest suites passed.
- Release Shared+TLS (`-O3 -DNDEBUG`, `BUILD_SHARED_LIBS=ON`, `KCENON_NETWORK_STRICT_DEPS=ON`): `16/16` CTest suites passed.
- Release Standalone (`-O3 -DNDEBUG`, `KCENON_NETWORK_STRICT_DEPS=OFF`): `16/16` CTest suites passed.
- Debug ASan+UBSan (`KCENON_NETWORK_STRICT_DEPS=ON`, `KCENON_NETWORK_ENABLE_TLS=ON`): `16/16` CTest suites passed and `4/4` PV suites passed with 0 sanitizer findings.
- Debug TSan (`KCENON_NETWORK_STRICT_DEPS=ON`, `KCENON_NETWORK_ENABLE_TLS=ON`, `tsan.supp`): `16/16` CTest suites passed with 0 data races.

---

## 🔬 Reproducing These Measurements

All baseline metrics can be independently verified:

### Build Benchmarks

```bash
git clone https://github.com/kcenon/network_system.git
cd network_system

# Build with benchmarks enabled
cmake -B build -DCMAKE_BUILD_TYPE=Release -DNETWORK_BUILD_BENCHMARKS=ON
cmake --build build -j
```

### Run Benchmarks

```bash
# Run all benchmarks
./build/benchmarks/network_benchmarks

# Generate JSON output
./build/benchmarks/network_benchmarks --benchmark_format=json --benchmark_out=baseline_results.json

# Run specific categories
./build/benchmarks/network_benchmarks --benchmark_filter=MessageThroughput
./build/benchmarks/network_benchmarks --benchmark_filter=Connection
./build/benchmarks/network_benchmarks --benchmark_filter=Session
```

### Expected Output (Intel i7-12700K)

```
-------------------------------------------------------------------------
Benchmark                               Time       CPU   Iterations
-------------------------------------------------------------------------
MessageThroughput/64B            1300 ns   1299 ns       538462   # ~769K msg/s
MessageThroughput/256B           3270 ns   3268 ns       214286   # ~305K msg/s
MessageThroughput/1KB            7803 ns   7801 ns        89744   # ~128K msg/s
MessageThroughput/8KB           48000 ns  47998 ns        14583   # ~21K msg/s
```

### Important Notes

- **Hardware dependency**: Results vary by CPU, RAM, and compiler flags
- **Scope**: Benchmarks run entirely on CPU; no socket I/O occurs
- **OS optimization**: Kernel/network tuning is irrelevant until real network runs are captured
- **Loopback testing**: Future network baselines should use consistent loopback or LAN setups
- **Reproducibility**: The synthetic measurements are deterministic on the same hardware

---

## Historical Changes

| Date | Version | Change |
|------|---------|--------|
| 2025-10-26 | 1.0.0 | Initial Phase 0 CPU microbenchmark baseline document created |
| 2026-12-20 | 1.0.1 | Recorded PR #1239 transport, event-loop, protocol codec, and loopback baselines |
| 2026-12-20 | 1.1.0 | Revalidated Release/ASan+UBSan/TSan/No-TLS/Shared/Install suites against `common_system` (`31978e9`) and `thread_system` P0-P3 (`1e025c97`), added `thread_pool` `external_submit` E2E test, fixed `-DNDEBUG` checks in bench/install targets, and refreshed benchmark baselines |

---

**Baseline Established**: 2025-10-26 (Asia/Seoul)
**Maintainer**: kcenon
**Document Status**: Synthetic CPU benchmarks recorded; WebSocket support added; real-world metrics pending
