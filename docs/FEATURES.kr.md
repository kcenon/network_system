---
doc_id: "NET-FEAT-001"
doc_title: "Network System - 상세 기능"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "FEAT"
---

# Network System - 상세 기능

> **SSOT**: 이 문서는 `network_system` v1.0.0 (`KCENON_NETWORK_GENERATION == 2`, Zero-Asio)에 포함된 모든 기능을 요약합니다.

> **언어:** [English](FEATURES.md) | **한국어**

## 핵심 아키텍처 및 의존성

- **Zero-Asio 네이티브 OS 백엔드**: macOS/BSD `kqueue`(`EV_CLEAR`), Linux `epoll`(`EPOLLET`), Windows 10/11+ `IOCP`(`AcceptEx` / `ConnectEx`).
- **최소 생태계 의존성**: `KCENON_NETWORK_STRICT_DEPS=ON`일 때 `common_system`과 `thread_system`만 필수로 요구하며 `-DKCENON_NETWORK_STRICT_DEPS=OFF`로 단독 로컬 빌드도 지원합니다. Asio, `nghttp2`, `grpc++`, `msquic`, `protobuf`, `zlib`, `LZ4`, `container_system`, `logger_system`, `monitoring_system` 의존성이 전혀 없습니다.
- **선택적 OpenSSL 3.5+ / 4.x**: TLS 지원은 기본 활성화(`KCENON_NETWORK_ENABLE_TLS=ON`)되어 있으며, `-DKCENON_NETWORK_ENABLE_TLS=OFF` 시 OpenSSL 없이 TCP, UDP, HTTP/1.1, WebSocket 및 sans-I/O 코덱을 빌드할 수 있습니다.
- **모듈형 CMake 타겟**: 10개 공개 라이브러리(`network`, `network_tls`, `network_http`, `network_ws`, `network_facade`, `network_http2`, `network_grpc`, `network_quic`, `network_http3`, `network_dtls`), 통합 타겟 `kcenon::network_all`, 그리고 53개 단독 컴파일 가능 공개 헤더를 제공합니다.

## 지원 프로토콜 (9개 Facade)

| 프로토콜 | 주요 기능 |
|---|---|
| **TCP & TLS 1.2/1.3 / mTLS** | `tcp_facade`, `create_connection_pool`, 차용 span 콜백(`set_span_receive_callback`), CRL 및 체인 검증, OCSP stapling, 무중단 `reload_tls()`, 외부 소켓 편입(`adopt_stream_socket()`) |
| **UDP** | `udp_facade`, 제한된 데이터그램 큐, 브로드캐스트, 멀티캐스트 그룹, 피어별 유휴 만료 |
| **DTLS 1.2+** | `dtls_facade`, 단일 소켓 다중 피어 demux, HMAC-SHA256 stateless 쿠키 교환(증폭 공격 방어) |
| **HTTP/1.1 & HTTPS** | `http_facade` + `core::http_server`, 라우팅(`GET`/`POST`/`PUT`/`DELETE`/`PATCH`), 청크 전송, 킵얼라이브, 인트리 RFC 9110 gzip 압축/해제 |
| **WebSocket & WSS** | `websocket_facade`, RFC 6455 프레이밍/UTF-8 검증, 자동 ping/pong 킵얼라이브, 서브프로토콜 협상, 인트리 RFC 7692 `permessage-deflate` |
| **HTTP/2 (`h2`)** | `http2_facade` + `core::http2_server` / `http2_client`, TLS ALPN `"h2"`(`h2c` 제외), RFC 7541 HPACK 정적/동적 + Huffman, 흐름 제어, 트레일러, RFC 9218 우선순위, RFC 8441 Extended CONNECT, Rapid Reset 및 CONTINUATION 플러드 방어 |
| **gRPC** | `grpc_facade` + `core::grpc_server` / `grpc_client`, Unary 및 Server/Client/Bidi 스트리밍, 인트리 RFC 1952 gzip, 인터셉터, `Health/Check+Watch`, `ServerReflection v1/v1alpha`, `round_robin` / `pick_first` LB |
| **QUIC** | OpenSSL 3.5+/4.x 네이티브 QUIC 기반 `quic_facade`, 멀티 스트림(`SSL_new_stream`), 단방향 스트림(`SSL_STREAM_FLAG_UNI`), TLS 1.3 세션 티켓 재개 및 0-RTT 초기 데이터, 1-RTT 키 업데이트, `RESET_STREAM` |
| **HTTP/3** | `http3_facade` + `core::http3_server` / `http3_client`, RFC 9114 프레이밍, RFC 9204 QPACK 정적/동적 테이블, RFC 9218 `PRIORITY_UPDATE`, RFC 9220 Extended CONNECT (`connect-udp`, `webtransport`, `websocket`) |

## 런타임, 보안 및 관측성

- **`execution_env` 스레드 소유권**: 이벤트 루프 스레드, 지연 생성 블로킹 워커 풀, 리퍼 스레드 및 `thread_system::thread_pool`용 `external_submit` 주입 지원.
- **제한된 백프레셔 및 데드라인**: 연결별 송신 예약(`B <= C`), 별도 제어 예산(`K <= K_max`), 읽기 유휴 / 쓰기 정체 / 핸드셰이크 / 종료 대기 데드라인 및 `EMFILE` 백오프.
- **명시적 보안 기본값**: `transport_security::tls_strict()`로 호스트명 및 피어 인증서 검증 기본 적용, 릴리스 환경 `SSLKEYLOGFILE` 차단, `secure_buffer` 메모리 소거, OS CSPRNG 기반 `crypto_random_bytes()`.
- **텔레메트리**: 락-프리 `runtime_metrics` 카운터 및 토큰 버킷 기반 `rate_limited_logger`.
