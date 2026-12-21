---
doc_id: "NET-PERF-007"
doc_title: "성능 베이스라인"
doc_version: "1.1.0"
doc_date: "2026-12-20"
doc_status: "Released"
project: "network_system"
category: "PERF"
---

# 성능 베이스라인

> **SSOT**: 이 문서는 **network_system v1.0.0 성능 베이스라인**의 단일 진실 공급원(SSOT)입니다.

> **Language:** [English](BASELINE.md) | **한국어**

## 개요

아래 베이스라인은 네이티브 OS 이벤트 루프(`kqueue` / `epoll` / `IOCP`), 자체 구현 HTTP/WebSocket/HTTP2/gRPC/HTTP3 코덱 및 OpenSSL 3.5+(`KCENON_NETWORK_ENABLE_TLS=ON`) 기반의 **Zero-Asio Generation 2** 런타임(`KCENON_NETWORK_GENERATION == 2`) 기준 측정값입니다.

## 1. 런타임 및 프로토콜 마이크로벤치마크 (v1.1.0, `2026-12-20`)

### 측정 환경

- **커밋**: `6cfb13a4` (PR `#1241`, `2a42834d` 대비 `1e025c97`/`31978e9` Tier 0–3 최적화 반영 후 재측정)
- **플랫폼**: Apple M1 (`darwin-arm64`), macOS 27.2.1
- **컴파일러 및 TLS**: Apple Clang 21.0.0 (`-O2` 및 `-O3 -DNDEBUG`), `kqueue` 백엔드, OpenSSL 3.5.9
- **측정 절차**: 1회 웜업 + 구성당 5라운드 측정(중앙값 기록)
- **하네스**: [`tests/bench/bench_runtime.cpp`](../../tests/bench/bench_runtime.cpp), [`tests/bench/bench_protocols.cpp`](../../tests/bench/bench_protocols.cpp)

### Tier 3 이후 마이크로벤치마크 결과

| 벤치마크 | `-O2` | `-O3 -DNDEBUG` | 측정 대상 |
|---|---|---|---|
| `BM_TimerHeapScheduleFire` | `166.69 ns` | `165.93 ns` | `timer_heap` 스케줄 및 실행 지연 시간 |
| `BM_SlotTableAllocLookupRelease` | `24.44 ns` | `24.21 ns` | `slot_table` 토큰 할당/조회/해제 및 지연 회수 |
| `BM_OsLoopOneWayP50` | `1.58 us` | `1.58 us` | OS 이벤트 루프(`kqueue`) 단방향 깨우기 P50 |
| `BM_OsLoopOneWayP99` | `1.75 us` | `1.75 us` | OS 이벤트 루프(`kqueue`) 단방향 깨우기 P99 |
| `BM_Http1Parse1KB` | `283.99 ns` | `271.90 ns` | HTTP/1.1 무복사 파서 (1 KB 페이로드) |
| `BM_WebSocketMaskedCodec1KB` | `264.34 ns` | `262.76 ns` | RFC 6455 마스킹 프레임 인코드/디코드 (1 KB) |
| `BM_WsDeflate4KCodec` | `10.25 us` | `10.23 us` | RFC 7692 `permessage-deflate` 내장 코덱 (4 KB) |
| `BM_H2HpackRoundtrip` | `1.07 us` | `1.15 us` | RFC 7541 HPACK 헤더 블록 왕복 처리 |
| `BM_H2Conn4KDuplex` | `1.90 us` | `1.91 us` | Sans-I/O HTTP/2 클라이언트-서버 4 KB 왕복 |
| `BM_GrpcFrame4KCodec` | `199.23 ns` | `196.39 ns` | 5바이트 LPM gRPC 프레임 코덱 (4 KB) |
| `BM_GrpcGzip4KCodec` | `30.92 us` | `30.86 us` | 내장 RFC 1952 gRPC gzip 코덱 (4 KB) |
| `BM_H3QpackRoundtrip` | `1.51 us` | `1.50 us` | RFC 9204 QPACK 헤더 인코드/디코드 |

`2a42834d` 대비 회귀 검사 결과: **회귀 0건, 중립 12건(0 regressions, 12 neutral)**.

### 주요 최적화 개선 폭 (PR `#1239`, `5b442c85` -> 최적화)

| 벤치마크 | 개선 전 (`5b442c85`) | 최적화 후 | 개선율 |
|---|---|---|---|
| `BM_TimerHeapScheduleFire` | `31.40 us` | `167.07 ns` | `-99.5%` |
| `BM_WebSocketMaskedCodec1KB` | `1.67 us` | `255.98 ns` | `-84.6%` |
| `BM_H2HpackRoundtrip` | `2.55 us` | `1.06 us` | `-58.5%` |
| `BM_H2Conn4KDuplex` | `4.51 us` | `1.91 us` | `-57.6%` |
| `BM_OsLoopOneWayP99` | `3.79 us` | `1.79 us` | `-52.7%` |
| `BM_Http1Parse1KB` | `340.82 ns` | `282.62 ns` | `-17.1%` |
| `BM_OsLoopOneWayP50` | `1.88 us` | `1.58 us` | `-15.5%` |

## 2. 루프백 퍼사드 재검증

`-DKCENON_NETWORK_STRICT_DEPS=ON -DCMAKE_BUILD_TYPE=Release`(`-O2 -DNDEBUG`), `darwin-arm64` 환경에서 64B 핑퐁 페이로드(웜업 100회 + 에코 왕복 1,000회, 3회 실행 중앙값)로 측정한 결과입니다:

| 프로토콜 퍼사드 | 처리량 | P50 지연 | P95 지연 | P99 지연 | 최대 RSS |
|---|---|---|---|---|---|
| TCP (`tcp_facade`) | `36,063 msg/s` | `0.028 ms` | `0.033 ms` | `0.041 ms` | `2.44 MB` |
| UDP (`udp_facade`) | `37,895 msg/s` | `0.026 ms` | `0.032 ms` | `0.039 ms` | `2.73 MB` |
| WebSocket (`websocket_facade`) | `34,132 msg/s` | `0.029 ms` | `0.036 ms` | `0.042 ms` | `3.00 MB` |

## 3. 검증 매트릭스 상태

| 검증 구성 | 결과 | 비고 |
|---|---|---|
| Static + TLS + Examples | `16/16` CTest 통과 | 전체 프로토콜 및 예제 타깃 |
| Shared + TLS | `16/16` CTest 통과 | 공유 라이브러리 (`BUILD_SHARED_LIBS=ON`) |
| Standalone (`STRICT_DEPS=OFF`) | `16/16` CTest 통과 | 독립 빌드 |
| ASan + UBSan | `16/16` CTest 통과 | 결함 0건 + PV 4/4 통과 |
| TSan | `16/16` CTest 통과 | 데이터 레이스 0건 |
| `NO_TLS` (`ENABLE_TLS=OFF`) | `13/13` 비-TLS 스위트 통과 | 평문 TCP/UDP/HTTP1/WS + 코덱 |
| Install + Downstream Consumer | `2/2` 통과 | CMake `find_package` + `pkg-config` |

## 4. 재현 방법

`Makefile`을 통해 내장 런타임/프로토콜 벤치마크를 실행할 수 있습니다:

```bash
make bench
```

또는 [`.github/workflows/performance-regression.yml`](../../.github/workflows/performance-regression.yml) 및 [`.github/workflows/benchmarks.yml`](../../.github/workflows/benchmarks.yml)에서 사용하는 것처럼 JSON 출력 모드로 직접 실행합니다:

```bash
./build/bench/bench_runtime --json
./build/bench/bench_protocols --json
```

관련 문서: [벤치마크 가이드](../BENCHMARKS.md) | [PV 벤치마크 리포트](../design/plan/execution/pv-reports/bench-baseline.md)
