---
doc_id: "NET-PERF-032"
doc_title: "벤치마크 가이드"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "PERF"
---

# 벤치마크 가이드

> **SSOT**: 이 문서는 **network_system 벤치마크 가이드**의 단일 진실 공급원(SSOT)입니다.

> **Language:** [English](BENCHMARKS.md) | **한국어**

## 개요

`network_system` v1.0.0은 외부 Google Benchmark 또는 구 `benchmarks/` 타깃 대신 [`tests/bench/`](../tests/bench/) 아래의 **의존성 없는 자체 C++20 벤치마크 하네스**를 사용합니다. 두 하네스 모두 사람이 읽을 수 있는 요약 표와 CI 회귀 비교용 `--json` 출력을 지원합니다.

## 벤치마크 하네스 구성

| 실행 파일 | 소스 | 측정 항목 |
|---|---|---|
| `bench_runtime` | [`tests/bench/bench_runtime.cpp`](../tests/bench/bench_runtime.cpp) | `slot_table` 토큰 연산, `timer_heap` 스케줄/실행, OS 백엔드(`kqueue`/`epoll`/`IOCP`) 단방향 P50/P99 지연, HTTP/1.1 파서, WebSocket RFC 6455 마스킹 코덱, RFC 7692 `permessage-deflate` |
| `bench_protocols` | [`tests/bench/bench_protocols.cpp`](../tests/bench/bench_protocols.cpp) | HTTP/2 HPACK 인코드/디코드, sans-I/O `h2_connection` 4 KB 양방향 처리량, 5바이트 LPM gRPC 프레이밍, RFC 1952 gRPC gzip 코덱, HTTP/3 QPACK 인코드/디코드 |

엔드투엔드(E2E) 퍼사드 및 루프백 검증 스위트는 [`tests/e2e/`](../tests/e2e/)에 있습니다.

## 로컬 실행 방법

루트 [`Makefile`](../Makefile)을 통해 런타임 및 프로토콜 벤치마크를 빌드하고 실행합니다:

```bash
make bench
```

CI 회귀 비교와 동일한 JSON 결과를 저장하려면 다음과 같이 실행합니다:

```bash
make bench
./build/bench/bench_runtime --json > build/runtime.json
./build/bench/bench_protocols --json > build/protocols.json
```

## 공개 베이스라인 요약 (`v1.1.0`, `2026-12-20`)

전체 측정 결과와 환경 정보는 [성능 베이스라인](performance/BASELINE.kr.md)을 참고하세요(`darwin-arm64`, `-O2` / `-O3 -DNDEBUG`, 커밋 `6cfb13a4`):

- `BM_TimerHeapScheduleFire`: `166.69 ns` (`-O2`) / `165.93 ns` (`-O3 -DNDEBUG`)
- `BM_SlotTableAllocLookupRelease`: `24.44 ns` / `24.21 ns`
- `BM_OsLoopOneWayP50` / `P99`: `1.58 us` / `1.75 us`
- `BM_Http1Parse1KB`: `283.99 ns` / `271.90 ns`
- `BM_WebSocketMaskedCodec1KB`: `264.34 ns` / `262.76 ns`
- `BM_H2HpackRoundtrip`: `1.07 us` / `1.15 us`
- `BM_H2Conn4KDuplex`: `1.90 us` / `1.91 us`
- `BM_GrpcFrame4KCodec`: `199.23 ns` / `196.39 ns`
- `BM_H3QpackRoundtrip`: `1.51 us` / `1.50 us`
- 루프백 퍼사드 중앙값 처리량(64B 핑퐁): TCP `36,063 msg/s`, UDP `37,895 msg/s`, WebSocket `34,132 msg/s`

## CI 워크플로 연동

- [`.github/workflows/benchmarks.yml`](../.github/workflows/benchmarks.yml): PR 및 `main` 푸시 시 `make bench` 실행
- [`.github/workflows/performance-regression.yml`](../.github/workflows/performance-regression.yml): `bench_runtime --json` 및 `bench_protocols --json` 회귀 검사 수행
- [`.github/workflows/network-load-tests.yml`](../.github/workflows/network-load-tests.yml): 프로토콜 부하 및 E2E 스트레스 테스트 실행

## 참고 문서

- [성능 베이스라인](performance/BASELINE.kr.md)
- [PV 벤치마크 리포트](design/plan/execution/pv-reports/bench-baseline.md)
- [퍼사드 API 가이드](FACADE_GUIDE.md)
