---
doc_id: "NET-MIGR-002"
doc_title: "마이그레이션 가이드: 레거시 network_system (v1) -> kcenon_network (v2)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "MIGR"
---

# 마이그레이션 가이드: 레거시 `network_system` (v1) → `kcenon_network` (v2)

> **언어:** [English](MIGRATION.md) | **한국어**

이 문서는 하위 C++20 프로젝트를 기존 Asio 기반 `kcenon/network_system` (v1)에서 Zero-Asio 기반 `kcenon_network` v1.0.0(`KCENON_NETWORK_GENERATION == 2`, 네이티브 OS 이벤트 루프 + OpenSSL 3.5+/4.x)으로 전환하는 방법을 요약합니다.

## 1. 빌드 시스템 및 CMake 타겟

### CMake `find_package`

```cmake
find_package(network_system 1.0.0 CONFIG REQUIRED)

# 옵션 A: 통합 타겟 링크 (kcenon::network_all 또는 호환 별칭 network_system::network_system)
target_link_libraries(my_app PRIVATE kcenon::network_all)
# 또는: target_link_libraries(my_app PRIVATE network_system::network_system)

# 옵션 B: 프로토콜별 모듈 타겟 선택 링크
target_link_libraries(my_app PRIVATE
    kcenon::network_facade
    kcenon::network_http2
    kcenon::network_grpc
    kcenon::network_quic
    kcenon::network_http3
    kcenon::network_dtls
)
```

### `pkg-config`

```bash
c++ -std=c++20 main.cpp $(pkg-config --cflags --libs network_system)
```

### No-TLS 빌드

OpenSSL 없이(TCP, UDP, HTTP/1.1, WebSocket 및 sans-I/O 코덱만 포함) 빌드하려면 다음 옵션을 전달합니다:

```bash
cmake -S . -B build/no-tls -DKCENON_NETWORK_ENABLE_TLS=OFF
```

## 2. 헤더 및 네임스페이스 매핑

53개 공개 헤더 전체는 단독 컴파일이 가능하며 OS 소켓, OpenSSL, Asio 헤더를 **전혀** 포함하지 않습니다(`REQ-API-04`, `TST-BLD-02`).

| 레거시 v1 컴포넌트 | v2 공개 헤더 | 비고 |
|---|---|---|
| 통합 헤더 | `<kcenon/network/network_system.h>` | 핵심 타입, 인터페이스 및 기본 Facade 포함 |
| TCP 클라이언트 / 서버 | `<kcenon/network/facade/tcp_facade.h>` | `facade::tcp_facade` + `core::messaging_client` / `core::messaging_server` |
| TLS / mTLS | `<kcenon/network/transport_security.h>` | `transport_security::tls_strict(tls_policy_config)`, CRL 폐기 검증, OCSP stapling |
| UDP 클라이언트 / 서버 | `<kcenon/network/facade/udp_facade.h>` | `facade::udp_facade` + `core::messaging_udp_client` / `core::messaging_udp_server` |
| HTTP/1.1 | `<kcenon/network/facade/http_facade.h>` | `core::http_server`, `core::http_client`, `facade::http_facade`, RFC 9110 gzip |
| WebSocket / WSS | `<kcenon/network/facade/websocket_facade.h>` | `facade::websocket_facade` + `core::messaging_ws_client` / `core::messaging_ws_server`, RFC 7692 `permessage-deflate` |
| HTTP/2 (`h2`) | `<kcenon/network/facade/http2_facade.h>` | TLS 전용 ALPN `"h2"`, RFC 9218 우선순위, RFC 8441 Extended CONNECT, `core::http2_server`, `core::http2_client` |
| gRPC | `<kcenon/network/facade/grpc_facade.h>` | Unary + 스트리밍, 인터셉터, `Health/Check+Watch`, `ServerReflection v1/v1alpha` (`file_containing_symbol`), `round_robin` / `pick_first` LB |
| QUIC | `<kcenon/network/facade/quic_facade.h>` | OpenSSL 3.5+/4.x 네이티브 QUIC, 멀티 스트림, 단방향 스트림, 세션 재개, 키 업데이트, `RESET_STREAM` |
| HTTP/3 | `<kcenon/network/facade/http3_facade.h>` | RFC 9114 + RFC 9204 QPACK 정적/동적 테이블, RFC 9218 `PRIORITY_UPDATE`, RFC 9220 Extended CONNECT (`connect-udp`, `webtransport`, `websocket`) |
| DTLS 1.2+ | `<kcenon/network/facade/dtls_facade.h>` | 단일 소켓 다중 피어 demux + HMAC-SHA256 stateless 쿠키 교환 |
| 레거시 구체 클래스 어댑터 | `<kcenon/network/compat/legacy_adapters.h>` | v1 구체 클래스 이름 호환 래퍼 |

## 3. 주요 동작 차이점

1. **Zero-Asio 의존성**: v2는 `asio::io_context`를 `execution_env` 뒤의 네이티브 OS 백엔드(macOS/BSD `kqueue`, Linux `epoll`, Windows `IOCP`)로 대체합니다. 애플리케이션 코드에서 `<asio.hpp>` 포함을 제거하세요.
2. **명시적 전송 보안 (`REQ-SEC-01`)**: 서버와 클라이언트는 기본적으로 `transport_security::tls_strict()`를 사용합니다. 평문 연결이 필요한 경우 `transport_security::plaintext()`를 명시적으로 전달해야 합니다.
3. **평문 HTTP/2 (`h2c`) 제외 (`REQ-SEC-02`, `ADR-028`)**: HTTP/2와 gRPC는 ALPN `"h2"`를 사용하는 TLS 1.2+를 필수로 요구합니다.
4. **비동기 클라이언트 연결**: `tcp_facade` 클라이언트의 `start()`는 연결을 비동기로 시작하므로, `send()`를 호출하기 전에 `set_connected_callback` 완료를 기다려야 합니다.
5. **세대 분기 가드**: 두 세대를 동시에 지원하는 코드베이스에서는 `#if KCENON_NETWORK_GENERATION >= 2` 매크로로 분기하세요.
