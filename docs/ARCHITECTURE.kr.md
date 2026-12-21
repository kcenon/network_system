---
doc_id: "NET-ARCH-001"
doc_title: "시스템 아키텍처"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# 시스템 아키텍처

> **SSOT**: 이 문서는 **network_system v1.0.0 (Zero-Asio)** 아키텍처(`KCENON_NETWORK_GENERATION == 2`)의 단일 진실 공급원입니다.

> **언어:** [English](ARCHITECTURE.md) | **한국어**

> **관련 문서**:
> [API 레퍼런스](./API_REFERENCE.kr.md) · [Facade 가이드](./FACADE_GUIDE.md) · [생태계 통합](./ECOSYSTEM.kr.md) · [마이그레이션 가이드](./MIGRATION.kr.md) · [SOUP 목록](./SOUP.md) · [성능 기준 메트릭](./performance/BASELINE.kr.md)

## 개요

`network_system` v1.0.0은 **Asio 의존성을 완전히 제거한 C++20 비동기 네트워킹 라이브러리**입니다. 네이티브 OS 이벤트 멀티플렉싱(macOS/BSD `kqueue`, Linux `epoll`, Windows 10/11+ `IOCP`)과 OpenSSL 3.5+ / 4.x 위에서 직접 동작합니다.

핵심 아키텍처 불변식:

- **추가 서드파티 의존성 제로**: `KCENON_NETWORK_STRICT_DEPS=ON`(기본값)일 때 [`common_system`](https://github.com/kcenon/common_system)(`Result<T>`, `VoidResult`, `error_info`)과 [`thread_system`](https://github.com/kcenon/thread_system)(`execution_env`의 `thread_pool` 연동)만 필수로 요구합니다. Asio, `nghttp2`, `grpc++`, `msquic`, `protobuf`, `zlib`, `LZ4`, `container_system`, `logger_system`, `monitoring_system`에 대한 의존성이 없습니다.
- **선택적 TLS**: `KCENON_NETWORK_ENABLE_TLS=ON`(기본값)일 때만 OpenSSL `>= 3.5`(3.5 LTS 또는 4.x)를 요구합니다. `-DKCENON_NETWORK_ENABLE_TLS=OFF`로 빌드하면 OpenSSL 없이 TCP, UDP, HTTP/1.1, WebSocket 및 sans-I/O 코덱을 사용할 수 있습니다.
- **공개 헤더 순수성**: `cmake/public_headers.cmake`에 선언된 **53개 공개 헤더** 전체는 `${CMAKE_INSTALL_INCLUDEDIR}/kcenon/network/...`에 설치되며 단독 컴파일이 가능하고 OS 소켓, OpenSSL, Asio 헤더를 전혀 포함하지 않습니다.
- **9개 Facade와 10개 모듈 라이브러리**: 9개 프로토콜 Facade(`tcp`, `udp`, `http`, `websocket`, `http2`, `grpc`, `quic`, `http3`, `dtls`)가 10개 공개 CMake 라이브러리와 통합 타겟 `kcenon::network_all`(`lib/cmake/network_system/network_system-config.cmake`)을 통해 제공됩니다.

## 생태계 내 위치

`network_system`은 14개 저장소로 구성된 kcenon 생태계의 **Tier 4 (네트워킹)** 계층에 위치합니다:

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="./assets/diagrams/ecosystem-self-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="./assets/diagrams/ecosystem-self.svg">
  <img src="./assets/diagrams/ecosystem-self.svg" alt="network_system을 강조한 kcenon 14개 저장소 생태계 토폴로지">
</picture>

## 계층형 아키텍처

상위 계층은 하위 추상화에만 의존하며, 런타임 코어(`kcenon_network_core`)는 OS 소켓 API, OpenSSL 또는 `thread_system`에 컴파일 타임 의존성이 없습니다.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="./assets/diagrams/zero-asio-layered-architecture-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="./assets/diagrams/zero-asio-layered-architecture.svg">
  <img src="./assets/diagrams/zero-asio-layered-architecture.svg" alt="network_system v1.0.0 Zero-Asio 계층형 아키텍처">
</picture>

### 1. OS 멀티플렉싱 백엔드 (`kcenon_network_backend_os`)

- **macOS / BSD**: `kqueue_backend` — 엣지 트리거 `EV_CLEAR` 이벤트와 `EVFILT_USER` 기반 스레드 간 깨우기.
- **Linux**: `epoll_backend` — 엣지 트리거 `EPOLLET`과 `eventfd(EFD_CLOEXEC)` 스레드 간 깨우기.
- **Windows 10/11+**: `iocp_backend` — I/O Completion Ports (`AcceptEx`, `ConnectEx`, `PostQueuedCompletionStatus`).
- **플랫폼 소켓 계층 (`socket_ops`)**: `NONBLOCK`, `CLOEXEC`, `SIGPIPE` 억제(`MSG_NOSIGNAL` / `SO_NOSIGPIPE`), `EINTR` 재시도 및 `SO_ERROR` 연결 검증을 수행합니다.

### 2. 런타임 코어 (`kcenon_network_core`)

- **5단계 `event_loop`**: (1) `clock_source` 기반 `timer_heap` 만료 타이머 실행, (2) `io_backend` 대기, (3) 스레드 간 게시 작업 드레인, (4) `callback_gate`를 통한 완료 디스패치, (5) 지연 알림 실행 및 `slot_table` 슬롯 회수(세대 토큰으로 ABA 문제 방지).
- **전송 프리미티브**:
  - `stream_conn`: 단일 송신 `send_queue`(데이터 예약 `B <= C` 및 별도 제어 예산 `K <= K_max`), 17 KiB 수신 버퍼 기반 차용 `std::span<const std::uint8_t>` 뷰 전달, 쓰기 정체 및 읽기 유휴 데드라인 관리.
  - `datagram_sock`: 브로드캐스트, 멀티캐스트 및 단일 소켓 다중 피어 DTLS 역다중화를 지원하는 제한된 UDP 데이터그램 전송.
  - `listener`: 동시 연결 수(`max_connections`), IP당 제한 및 `EMFILE` 일시 중지/재시도를 통한 수락 제어.
- **OS 암호학적 난수**: `crypto_random_bytes()`는 OpenSSL 의존성 없이 OS 엔트로피 API를 래핑하여 `KCENON_NETWORK_ENABLE_TLS=OFF` 빌드에서도 동일한 보안 특성을 유지합니다.

### 3. 통합 계층 및 `execution_env` (`kcenon_network_integration`)

- **`execution_env` & `env_handle`**: 스레드는 `execution_env`가 전담 소유합니다(이벤트 루프 스레드, 지연 생성 블로킹 워커 풀, 리퍼 스레드). `include/` 및 `src/`의 다른 어떤 파일에도 원시 `std::thread` 또는 `std::jthread`가 없습니다.
- **안전한 비소유 핸들**: 컴포넌트는 `std::shared_ptr<env_link>`(`env_handle`)로 연결되며, `execution_env::shutdown()` 이후 호출도 댕글링 포인터 없이 종료 상태를 안전하게 관찰합니다.
- **외부 스레드 풀 주입**: `execution_env_options::external_submit`을 통해 `kcenon::thread::thread_pool` 같은 외부 실행기를 주입할 수 있으며, 핵심 I/O 핫 패스에는 스레드 풀 큐잉 오버헤드를 두지 않습니다.
- **이름 해석 및 관측성**: `system_resolver`는 `bounded_resolver` 동시성 제한(`max_in_flight`) 아래에서 블로킹 워커 풀로 `getaddrinfo`를 디스패치하며, `runtime_metrics`와 `rate_limited_logger`가 락-프리 카운터와 경고 속도 제한을 제공합니다.

### 4. TLS 변환 계층 (`kcenon::network_tls`)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="./assets/diagrams/tls-zero-copy-pipeline-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="./assets/diagrams/tls-zero-copy-pipeline.svg">
  <img src="./assets/diagrams/tls-zero-copy-pipeline.svg" alt="TLS 메모리 BIO 파이프라인, 차용 span 수신 경로 및 무중단 reload_tls 인증서 교체">
</picture>

- **`tls_bio_engine`**: 메모리 BIO 쌍(`SSL_write_ex` / `SSL_read_ex`)을 통해 OpenSSL 3.5+/4.x를 구동하므로 `src/transport/`는 OpenSSL에 전혀 의존하지 않습니다.
- **`tls_stream_conn`**: `tls_bio_engine`과 `stream_conn`을 결합하고 핸드셰이크 데드라인을 적용하며 정상 `close_notify` 종료와 피어의 무단 절단을 구분합니다.
- **`tls_context_store`**: `transport_security`(`tls_strict`, `plaintext`, `insecure_no_verification`)를 불변 `tls_context_snapshot`으로 컴파일합니다. `i_protocol_server::reload_tls()`는 락 외부에서 새 `SSL_CTX`를 빌드·검증한 뒤 `std::shared_ptr<const tls_context_snapshot>`을 원자적으로 교체하여 활성 연결을 끊지 않고 인증서를 교체합니다.
- **보안 강화**: 릴리스 빌드에서 `SSLKEYLOGFILE` 환경 변수를 거부(`reject_keylog_env`)하고, `secure_buffer`로 민감한 버퍼를 소거하며, CRL 검증(`crl_check`, `crl_check_all`)과 OCSP stapling을 지원합니다.

### 5. Sans-I/O 프로토콜 코어 및 모듈형 스택

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="./assets/diagrams/protocol-stack-http2-quic-dtls-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="./assets/diagrams/protocol-stack-http2-quic-dtls.svg">
  <img src="./assets/diagrams/protocol-stack-http2-quic-dtls.svg" alt="HTTP/2, gRPC, QUIC, HTTP/3 및 DTLS Zero-Asio 프로토콜 스택">
</picture>

모든 프로토콜 파서, 직렬화기 및 압축 코덱은 외부 프로토콜 라이브러리 없이 C++20 인트리(in-tree)로 구현되었습니다:

| 프로토콜 | CMake 타겟 | 핵심 구현 및 지원 기능 |
|---|---|---|
| 코어 런타임 + `execution_env` | `kcenon::network` | `event_loop`, `kqueue`/`epoll`/`IOCP`, `stream_conn`, `datagram_sock`, `listener`, `adopt_stream_socket` |
| TLS 1.2/1.3 & mTLS | `kcenon::network_tls` | `tls_bio_engine`, `tls_context_store` (`reload_tls`), CRL, OCSP stapling |
| HTTP/1.1 & HTTPS | `kcenon::network_http` | `http1_parser`, `http_client_adapter`, `http_server`, 청크 전송, RFC 9110 gzip |
| WebSocket & WSS | `kcenon::network_ws` | `ws_frame`, `ws_stream_adapter`, RFC 6455 서브프로토콜, RFC 7692 `permessage-deflate` |
| 코어 Facade | `kcenon::network_facade` | `tcp_facade`, `udp_facade`, `http_facade`, `websocket_facade`, `connection_pool` |
| HTTP/2 | `kcenon::network_http2` | `h2_connection`, `hpack` (RFC 7541 + Huffman), TLS 전용 ALPN `"h2"`(`h2c` 제외), RFC 9218 우선순위, RFC 8441 Extended CONNECT |
| gRPC | `kcenon::network_grpc` | `grpc_facade`, `grpc_server`/`grpc_client`, Unary & Server/Client/Bidi 스트리밍, RFC 1952 gzip, 인터셉터, `Health/Check+Watch`, `ServerReflection v1/v1alpha`, `round_robin`/`pick_first` LB |
| QUIC | `kcenon::network_quic` | OpenSSL 3.5+/4.x 네이티브 QUIC (`SSL_new_stream`, `SSL_STREAM_FLAG_UNI`), TLS 1.3 세션 재개, 0-RTT, 1-RTT 키 업데이트, `RESET_STREAM` |
| HTTP/3 | `kcenon::network_http3` | `http3_facade`, `http3_server`/`http3_client`, RFC 9114 프레이밍, RFC 9204 QPACK 정적/동적 + Huffman, RFC 9218 `PRIORITY_UPDATE`, RFC 9220 Extended CONNECT |
| DTLS 1.2+ | `kcenon::network_dtls` | `dtls_facade`, 단일 소켓 다중 피어 demux, HMAC-SHA256 stateless 쿠키 교환 |
| 전체 통합 타겟 | `kcenon::network_all` | 모든 프로토콜 Facade와 모듈 타겟 링크 (기존 별칭 `network_system::network_system`) |

## 빌드 및 패키지 구성

- **공개 헤더**: `cmake/public_headers.cmake`의 53개 헤더가 `${CMAKE_INSTALL_INCLUDEDIR}/kcenon/network/`에 설치됩니다.
- **CMake 패키지 내보내기**: `lib/cmake/network_system/network_system-config.cmake` 및 `network_system-targets.cmake`가 `kcenon::*` 타겟과 기존 호환 별칭(`network_system::network_system`, `NetworkSystem::network-all`)을 제공합니다.
- **pkg-config**: `lib/pkgconfig/network_system.pc`.
- **설계 및 검증 문서**: 상세 ADR(`ADR-001`~`ADR-050`), 요구사항, 위협 모델 및 추적성 매트릭스는 [`docs/design/plan/charter/scope.md`](./design/plan/charter/scope.md)에서 확인할 수 있습니다.
