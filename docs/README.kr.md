---
doc_id: "NET-GUID-005"
doc_title: "문서 인덱스"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Network System 문서 인덱스 (`v1.0.0` Zero-Asio)

> **Language:** [English](README.md) | **한국어**

`network_system` v1.0.0 (`KCENON_NETWORK_GENERATION == 2`)의 활성 문서 안내 페이지입니다. 전체 문서 SSOT 레지스트리와 자동 검증 테이블은 [영문 SSOT 인덱스](README.md)에서 관리합니다.

## 빠른 탐색

### 시작하기 및 가이드

| 문서 | 설명 |
|---|---|
| [빠른 시작 가이드](guides/QUICK_START.kr.md) | 빌드, CMake 소비자 연동, TCP/TLS/HTTP 최소 예제 |
| [사용 예제](guides/USAGE_EXAMPLES.kr.md) | 모듈형 타깃, span 콜백, UDP/WebSocket, `execution_env`, 메트릭 |
| [문제 해결 가이드](guides/TROUBLESHOOTING.kr.md) | 빌드, OpenSSL 3.5+, TLS 정책, 백프레셔 및 런타임 진단 |
| [실행 가능한 예제 (`examples/`)](../examples/) | 9개 프로토콜 전체 실행 예제 소스 |

### 아키텍처 및 생태계

| 문서 | 설명 |
|---|---|
| [아키텍처 개요](ARCHITECTURE.kr.md) | OS 이벤트 루프(`kqueue`/`epoll`/`IOCP`), BIO-pair TLS, 10개 모듈 라이브러리 |
| [기능 개요](FEATURES.kr.md) | 프로토콜별 기능 및 v1.0.0 런타임 보장 사항 |
| [프로토콜 지원 매트릭스](PROTOCOL_SUPPORT.md) | TCP, TLS, UDP, HTTP/1.1, WebSocket, HTTP/2, gRPC, QUIC, HTTP/3, DTLS |
| [생태계 통합](ECOSYSTEM.kr.md) | `common_system`, `thread_system` 의존 관계 및 standalone 모드 |
| [마이그레이션 가이드](MIGRATION.kr.md) | `0.1.x` Asio 기반에서 `1.0.0` Zero-Asio로 이전 |
| [SOUP 등록부](SOUP.md) | 외부 의존성 및 은퇴 목록 (Zero mandatory third-party SOUP) |

### API 및 퍼사드 레퍼런스

| 문서 | 설명 |
|---|---|
| [API 레퍼런스](API_REFERENCE.kr.md) | 53개 공개 헤더, CMake 타깃, 핵심 인터페이스 (`result<T>`, `transport_security`, `execution_env`) |
| [API 빠른 참조](API_QUICK_REFERENCE.md) | 퍼사드, 헤더, CMake 타깃 치트시트 |
| [퍼사드 API 가이드](FACADE_GUIDE.md) | 9개 프로토콜 퍼사드 전체 설정 필드 및 코드 예제 |
| [퍼사드 개요 (`facades/README.md`)](facades/README.md) | 퍼사드별 요약 표 |

### 성능 및 설계 검증

| 문서 | 설명 |
|---|---|
| [성능 베이스라인](performance/BASELINE.kr.md) | v1.1.0(`2026-12-20`) 마이크로벤치마크 및 루프백 처리량 |
| [벤치마크 가이드](BENCHMARKS.kr.md) | `tests/bench/` 하네스, `make bench`, CI 회귀 워크플로 |
| [PV 벤치마크 리포트](design/plan/execution/pv-reports/bench-baseline.md) | 런타임/프로토콜 성능 검증 결과 |
| [설계 헌장 및 범위](design/plan/charter/scope.md) | Zero-Asio 생성 2 요구사항·WBS·아키텍처 계획 문서 |
| [ADR-002: 퍼사드 API 도입](adr/ADR-002-facade-api-introduction.md) | 통합 퍼사드 아키텍처 결정 기록 |

### 거버넌스 및 아카이브

- [README 정책](contributing/README_POLICY.md)
- [v0.x 레거시 아카이브](archive/) — 과거 Asio 기반 v0.x 문서 (참고용, 비활성)
