---
doc_id: "NET-API-001"
doc_title: "API 참조"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "API"
---

# API 참조

> **SSOT**: 이 문서는 **network_system v1.0.0 (Zero-Asio)** 공개 API(`KCENON_NETWORK_GENERATION == 2`)의 단일 진실 공급원입니다.

> **언어:** [English](API_REFERENCE.md) | **한국어**

## 개요

`network_system` v1.0.0은 `${CMAKE_INSTALL_INCLUDEDIR}/kcenon/network/...` 아래에 설치되는 **53개 단독 컴파일 가능 C++20 공개 헤더**(`cmake/public_headers.cmake`)를 제공하며, **9개 프로토콜 Facade**와 **10개 공개 CMake 라이브러리**(및 통합 타겟 `kcenon::network_all`)로 구성됩니다.

모든 공개 헤더에는 OS 소켓, OpenSSL, Asio 헤더가 **전혀** 포함되지 않으며, 예외 대신 `result<T>` / `void_result` (`kcenon::common::Result<T>`)를 반환합니다.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="./assets/diagrams/nine-protocol-facades-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="./assets/diagrams/nine-protocol-facades.svg">
  <img src="./assets/diagrams/nine-protocol-facades.svg" alt="통합 인터페이스, 코어 서버/클라이언트, transport_security 및 execution_env와 연결되는 9개 프로토콜 Facade">
</picture>

## 공개 헤더 (53개) 및 CMake 타겟

### CMake 타겟 (`lib/cmake/network_system/network_system-config.cmake`)

| CMake 타겟 | 범위 |
|---|---|
| `kcenon::network` | 코어 런타임(`event_loop`, `stream_conn`, `datagram_sock`), OS 백엔드(`kqueue`/`epoll`/`IOCP`), `execution_env`, `system_resolver` |
| `kcenon::network_tls` | 선택적 TLS 1.2/1.3 & mTLS 엔진 (`OpenSSL >= 3.5`; `-DKCENON_NETWORK_ENABLE_TLS=OFF` 시 생략) |
| `kcenon::network_http` | HTTP/1.1 파서, `http_client_adapter`, `http_server`, RFC 9110 gzip |
| `kcenon::network_ws` | WebSocket 프레이밍 및 스트림 어댑터, RFC 6455, RFC 7692 `permessage-deflate` |
| `kcenon::network_facade` | `tcp_facade`, `udp_facade`, `http_facade`, `websocket_facade`, `adopt_stream_socket`, `connection_pool` |
| `kcenon::network_http2` | `http2_facade`, `core::http2_server`, `core::http2_client`, HPACK (RFC 7541), TLS ALPN `"h2"` |
| `kcenon::network_grpc` | `grpc_facade`, `core::grpc_server`, `core::grpc_client` (Unary + 스트리밍, Health, Reflection, LB) |
| `kcenon::network_quic` | OpenSSL 3.5+/4.x 네이티브 QUIC 기반 `quic_facade` (멀티 스트림, 단방향 스트림, 0-RTT, 키 업데이트) |
| `kcenon::network_http3` | `http3_facade`, `core::http3_server`, `core::http3_client`, QPACK (RFC 9204), RFC 9220 Extended CONNECT |
| `kcenon::network_dtls` | `dtls_facade` (DTLS 1.2+ 단일 소켓 다중 피어 demux + HMAC-SHA256 stateless 쿠키) |
| `kcenon::network_all` | 10개 타겟 전체를 링크하는 통합 INTERFACE 타겟 (기존 별칭 `network_system::network_system`) |

### 헤더 그룹 (`<kcenon/network/...>`)

| 그룹 | 헤더 목록 |
|---|---|
| 최상위 / 코어 (14) | `version.h`, `export.h`, `fwd.h`, `result.h`, `clock.h`, `observability.h`, `crypto_random.h`, `resolver.h`, `execution_env.h`, `transport_security.h`, `adopt.h`, `tcp_client.h`, `tcp_server.h`, `network_system.h` |
| 타입 및 통합 (2) | `types/result.h`, `integration/thread_integration.h` |
| 인터페이스 (5) | `interfaces/i_network_component.h`, `interfaces/connection_observer.h`, `interfaces/i_session.h`, `interfaces/i_protocol_server.h`, `interfaces/i_protocol_client.h` |
| Facade (9) | `facade/tcp_facade.h`, `facade/udp_facade.h`, `facade/http_facade.h`, `facade/websocket_facade.h`, `facade/http2_facade.h`, `facade/grpc_facade.h`, `facade/quic_facade.h`, `facade/http3_facade.h`, `facade/dtls_facade.h` |
| 프로토콜 타입 (5) | `http/http_types.h`, `http2/http2_types.h`, `grpc/grpc_gzip.h`, `grpc/grpc_types.h`, `http3/http3_types.h` |
| 코어 컴포넌트 (12) | `core/connection_pool.h`, `core/http_server.h`, `core/http_client.h`, `core/messaging_server.h`, `core/messaging_client.h`, `core/secure_messaging_client.h`, `core/messaging_udp_server.h`, `core/messaging_udp_client.h`, `core/messaging_ws_server.h`, `core/messaging_ws_client.h`, `core/messaging_quic_server.h`, `core/messaging_quic_client.h` |
| 세션·호환·실험 (6) | `session/session.h`, `session/messaging_session.h`, `session/quic_session.h`, `detail/session/messaging_session.h`, `compat/legacy_adapters.h`, `experimental/quic_server.h` |

## 런타임 환경 및 보안 프리미티브

### `execution_env` 및 `env_handle` (`<kcenon/network/execution_env.h>`)

- `execution_env(execution_env_options opts = {})`: 이벤트 루프 스레드(`default_loop_threads`), 지연 생성 워커 풀(`worker_pool_threads`, 제한된 큐 `max_blocking_queue`) 및 선택적 외부 풀 주입(`external_submit`)을 소유합니다. 반드시 사용자 스레드에서 소멸/`shutdown()`해야 합니다.
- `env_handle`: `execution_env::handle()`에서 반환되는 비소유 핸들로 `is_open()`, `is_on_env_thread()`, `spawn_loop_worker()`, `post_blocking()`, `defer_reap()`를 제공합니다.

### `transport_security` 및 `secure_buffer` (`<kcenon/network/transport_security.h>`)

- 팩토리 생성자:
  - `transport_security::tls_strict(tls_policy_config cfg = {})`: 피어 인증서와 호스트/IP 검증을 활성화(`verify_peer = true`)하며, `tls_profile::messaging_tls13` / `standard_tls12`, `revocation_policy` (`none`, `ocsp_staple_required`, `crl_check`, `crl_check_all`, `crl_and_ocsp_staple_required`), ALPN 목록, `reject_keylog_env = true`를 지원합니다.
  - `transport_security::plaintext()`: 평문 전송을 명시적으로 선택합니다.
  - `transport_security::insecure_no_verification(tls_policy_config cfg = {})`: 경고 로그 및 `runtime_metrics::insecure_no_verification_used` 카운터 증가와 함께 인증서 검증을 비활성화합니다.
- `secure_buffer`: 소멸 시 메모리를 0으로 소거(`wipe()`)하는 이동 전용 버퍼입니다.

### `adopt_stream_socket()` (`<kcenon/network/adopt.h>`)

이미 연결된 POSIX 파일 디스크립터 또는 Windows `SOCKET`(`std::intptr_t`)을 `transport_security` 및 `adopt_options`와 함께 관리되는 `std::shared_ptr<interfaces::i_session>`으로 편입합니다.

### `result<T>` 및 `void_result` (`<kcenon/network/result.h>`)

`kcenon::common::Result<T>` 및 `kcenon::common::VoidResult`의 별칭입니다(`is_ok()`, `is_err()`, `value()`, `error()`).

## 통합 인터페이스

- **`interfaces::i_network_component`** (`interfaces/i_network_component.h`): `is_running()`, `wait_for_stop()`, `try_wait_for_stop()`.
- **`interfaces::i_protocol_server`** (`interfaces/i_protocol_server.h`): `start(port)`, `stop()`, `reload_tls(new_policy)`, `connection_count()`, `bound_port()`, `bound_endpoint()`, 콜백 등록.
- **`interfaces::i_protocol_client`** (`interfaces/i_protocol_client.h`): `start(host, port)`, `stop()`, `is_connected()`, `send(data)`, `close()`, `set_writability_callback()`, 콜백 등록 및 `set_observer()`.
- **`interfaces::i_session`** (`interfaces/i_session.h`): `id()`, `is_connected()`, `send(data)`, `close()`, `abort()`, `pause_receive()`, `resume_receive()`.

## 프로토콜 Facade (`kcenon::network::facade`)

9개 Facade 전체의 설정 구조체와 사용 예제는 [Facade API 가이드](./FACADE_GUIDE.md)에서 확인할 수 있습니다:

| Facade | 헤더 | 주요 메서드 및 코어 타입 |
|---|---|---|
| `tcp_facade` | `facade/tcp_facade.h` | `create_server()`, `create_client()`, `create_server_secure()`, `create_client_secure()`, `create_connection_pool()`, `set_span_receive_callback()` |
| `udp_facade` | `facade/udp_facade.h` | `create_server()`, `create_client()` (broadcast, multicast_group, 피어 유휴 타임아웃) |
| `http_facade` | `facade/http_facade.h` | `create_server()`, `create_client()`, `send_request()`, 및 `core::http_server` (`route`, `get`, `post`, `put`, `del`, `patch`) |
| `websocket_facade` | `facade/websocket_facade.h` | `create_server()`, `create_client()` (RFC 6455 서브프로토콜, RFC 7692 `permessage-deflate`) |
| `http2_facade` | `facade/http2_facade.h` | `send_request()`, 및 `core::http2_server` / `core::http2_client` (TLS ALPN `"h2"` 필수) |
| `grpc_facade` | `facade/grpc_facade.h` | `call_unary()`, 및 `core::grpc_server` / `core::grpc_client` (Unary, Server/Client/Bidi 스트리밍, 인터셉터, `Health`, `ServerReflection`, `round_robin`/`pick_first` LB) |
| `quic_facade` | `facade/quic_facade.h` | `create_server()`, `create_client()`, `exchange_multi_stream()`, `send_unidirectional()` |
| `http3_facade` | `facade/http3_facade.h` | `send_request()`, 및 `core::http3_server` / `core::http3_client` (QPACK 정적/동적 테이블, `connect_protocol()` / `extended_connect()`) |
| `dtls_facade` | `facade/dtls_facade.h` | `create_server()`, `create_client()` (`require_cookie_exchange`, 단일 소켓 다중 피어 demux) |

## 레거시 호환성 (`compat/legacy_adapters.h`)

`[[deprecated]]` v0.x 구체 어댑터(`core::messaging_server`, `core::messaging_client`, `core::secure_messaging_client` 등)는 내부적으로 v1.0.0 Facade와 `transport_security`로 위임합니다. 신규 코드는 `kcenon::network::facade::*`와 `kcenon::network::core::http*_server/client`, `grpc_server/client`를 사용하세요. 자세한 내용은 [MIGRATION.kr.md](./MIGRATION.kr.md)를 참고하세요.
