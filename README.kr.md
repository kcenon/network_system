# Network System

Status: active | Published release: [v0.1.1](https://github.com/kcenon/network_system/releases/tag/v0.1.1) | 개발 버전: **2.0.0** (`KCENON_NETWORK_GENERATION == 2`, Zero-Asio)

> **언어:** [English](README.md) | **한국어**

[![CI](https://github.com/kcenon/network_system/actions/workflows/ci.yml/badge.svg)](https://github.com/kcenon/network_system/actions/workflows/ci.yml)
[![Code Quality](https://github.com/kcenon/network_system/actions/workflows/code-quality.yml/badge.svg)](https://github.com/kcenon/network_system/actions/workflows/code-quality.yml)
[![Coverage](https://github.com/kcenon/network_system/actions/workflows/coverage.yml/badge.svg)](https://github.com/kcenon/network_system/actions/workflows/coverage.yml)
[![Documentation](https://github.com/kcenon/network_system/actions/workflows/build-Doxygen.yaml/badge.svg)](https://github.com/kcenon/network_system/actions/workflows/build-Doxygen.yaml)

## 개요

`network_system` v2.0.0은 **Asio 의존성이 완전히 제거된 C++20 비동기 네트워킹 라이브러리**입니다. 네이티브 OS 이벤트 멀티플렉싱(macOS/BSD `kqueue`, Linux `epoll`, Windows 10/11+ `IOCP`)과 OpenSSL 3.5 LTS / 4.x만을 사용하며 **추가 서드파티 의존성이 0개**입니다.

지원 프로토콜:
- **전송 계층**: TCP, TLS 1.2/1.3, mTLS (CRL 폐기 검증, OCSP stapling 및 무중단 `reload_tls` 인증서 교체), UDP, DTLS 1.2+ (stateless cookie + 단일 소켓 다중 피어 demux), QUIC (OpenSSL 3.5+/4.x 네이티브, 멀티 스트림, 단방향 스트림, 키 업데이트, `RESET_STREAM`)
- **애플리케이션 계층**: HTTP/1.1 & HTTPS (chunked, keep-alive, RFC 9110 gzip), WebSocket & WSS (RFC 6455, 서브프로토콜, RFC 7692 `permessage-deflate`), HTTP/2 over TLS (`h2`, HPACK, 흐름 제어, 트레일러, RFC 9218 우선순위, RFC 8441 Extended CONNECT), gRPC (Unary/Streaming, gzip, 인터셉터, `Health`, `ServerReflection v1/v1alpha`, health-aware `round_robin`/`pick_first` LB), HTTP/3 (RFC 9114, QPACK 정적/동적 테이블, RFC 9218 `PRIORITY_UPDATE`, RFC 9220 Extended CONNECT)

`include/kcenon/network/**`의 **53개 공개 헤더 전체**는 단독 컴파일이 가능하며 OS 소켓·OpenSSL·Asio 헤더를 노출하지 않습니다.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/diagrams/ecosystem-self-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/diagrams/ecosystem-self.svg">
  <img src="docs/assets/diagrams/ecosystem-self.svg" alt="kcenon 생태계 내 network_system 의존성 구조">
</picture>

## 요구 사항

| 의존성 | 요구 사양 |
|---|---|
| C++20 컴파일러 | GCC 13+, Clang 17+, MSVC 2022+, Apple Clang 14+ |
| CMake | 3.24+ |
| 운영체제 | Linux (`epoll`), macOS/BSD (`kqueue`), Windows 10/11+ (`IOCP`) |
| OpenSSL | 3.5 LTS 또는 4.x (`-DKCENON_NETWORK_ENABLE_TLS=OFF` 시 선택) |
| [common_system](https://github.com/kcenon/common_system), [thread_system](https://github.com/kcenon/thread_system) | `-DKCENON_NETWORK_STRICT_DEPS=ON`(기본값) 시 필수 |

## 빠른 시작

### 소스 빌드

```bash
cmake -S . -B build -DKCENON_NETWORK_BUILD_EXAMPLES=ON
cmake --build build -j
ctest --test-dir build --output-on-failure --timeout 15
```

`common_system`/`thread_system` 없이 단독 빌드하려면 `-DKCENON_NETWORK_STRICT_DEPS=OFF`를, TLS 없이 빌드하려면 `-DKCENON_NETWORK_ENABLE_TLS=OFF`를 전달합니다.

### CMake 연동

```cmake
find_package(network_system 2.0.0 CONFIG REQUIRED)

# 통합 타겟 (기존 호환 alias network_system::network_system 함께 제공)
target_link_libraries(my_app PRIVATE kcenon::network_all)

# 또는 프로토콜별 모듈 타겟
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

## 문서

- [문서 인덱스](docs/README.kr.md) ([English](docs/README.md)) — 한국어 문서 목차 및 전체 SSOT 레지스트리
- [아키텍처 개요](docs/ARCHITECTURE.kr.md) ([English](docs/ARCHITECTURE.md)) — Zero-Asio 이벤트 루프, TLS BIO 엔진 및 모듈 타깃
- [퍼사드 API 가이드](docs/FACADE_GUIDE.md) 및 [API 레퍼런스](docs/API_REFERENCE.kr.md)
- [빠른 시작 가이드](docs/guides/QUICK_START.kr.md) ([English](docs/guides/QUICK_START.md))
- [성능 베이스라인](docs/performance/BASELINE.kr.md) 및 [벤치마크 가이드](docs/BENCHMARKS.kr.md)
- [생태계 통합 (Ecosystem Integration)](docs/ECOSYSTEM.kr.md) 및 [kcenon Ecosystem Overview](https://github.com/kcenon/common_system/blob/main/docs/ECOSYSTEM_OVERVIEW.md)
- [마이그레이션 가이드 (`0.1.x` Asio → `1.0.0` Zero-Asio)](docs/MIGRATION.kr.md)
- [변경 이력 (CHANGELOG)](CHANGELOG.md) 및 [버전 정책 (VERSIONING)](VERSIONING.md)
- [아키텍처·요구사항·검증 설계 문서](docs/design/plan/charter/scope.md)
- [실행 가능한 프로토콜 예제](examples/) (`tcp`, `udp`, `http`, `websocket`, `tls`, `http2`, `grpc`, `quic`, `http3`, `dtls`)

## 검증 게이트

```bash
make check-format      # clang-format 검사
make check-headers     # 53/53 공개 헤더 단독 컴파일 및 순수성 검사
make check-ci          # 오류 은폐 및 금지 API 검사
make check-gates       # 버전 정합성 및 Zero-Asio/h2c 정책 게이트
make check-docs        # 요구사항/WBS/이슈/추적성 검증
make test-fuzz         # ASan+UBSan 프로토콜 퍼즈 코퍼스 및 libFuzzer 실행
make test-resilience   # 연결 폭주·백프레셔·타임아웃 복원력 테스트
make test-install      # 하위 find_package + pkg-config 통합 테스트
# CI에서 24h 연속 soak 및 interleaved A/B 성능 회귀 게이트를 함께 검증합니다
```

## 라이선스

Apache-2.0 WITH LLVM-exception. [LICENSE](LICENSE) 및 [LICENSE-THIRD-PARTY](LICENSE-THIRD-PARTY)를 참고하세요.
