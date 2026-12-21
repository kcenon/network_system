---
doc_id: "NET-GUID-019"
doc_title: "문제 해결 가이드"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# 문제 해결 가이드

> **SSOT**: 이 문서는 **network_system v1.0.0 문제 해결 가이드**의 단일 진실 공급원(SSOT)입니다.

> **Language:** [English](TROUBLESHOOTING.md) | **한국어**

`network_system` v1.0.0 (`KCENON_NETWORK_GENERATION == 2`)에서 자주 발생하는 빌드, TLS, 프로토콜 및 런타임 문제 해결 방법을 정리합니다.

## 1. 빌드 및 의존성 문제

### CMake 구성 시 `common_system` 또는 `thread_system`을 찾을 수 없음

- **원인**: `KCENON_NETWORK_STRICT_DEPS` 기본값이 `ON`이므로 `find_package`로 `common_system` 및 `thread_system`을 요구합니다.
- **해결**:
  - 설치/vcpkg 경로를 `-DCMAKE_PREFIX_PATH=...`로 지정하거나,
  - 독립 로컬 빌드가 목적이면 `-DKCENON_NETWORK_STRICT_DEPS=OFF`로 구성하세요.

### OpenSSL 버전 부족 또는 QUIC 심볼 누락

- **원인**: `KCENON_NETWORK_ENABLE_TLS=ON` 빌드는 TLS 1.3 BIO-pair, QUIC (`SSL_new_stream`), HTTP/3 지원을 위해 **OpenSSL `>= 3.5`**를 요구합니다. 구형 `libssl1.1` 또는 `3.0` 패키지로는 QUIC 타깃을 빌드할 수 없습니다.
- **해결**: OpenSSL `>= 3.5`(예: Homebrew, vcpkg)를 설치해 `-DOPENSSL_ROOT_DIR=...`를 전달하거나, TLS 없이 빌드하려면 `-DKCENON_NETWORK_ENABLE_TLS=OFF`를 사용하세요.

### 독립 헤더 컴파일 또는 C++20 표준 오류

- **원인**: C++20 미만 표준 또는 지원하지 않는 컴파일러 버전으로 빌드한 경우입니다.
- **해결**: CMake `>= 3.24` 및 C++20 컴파일러(GCC 13+, Clang 17+, AppleClang 14+, MSVC 2022+)를 사용하고 `make check-headers`로 53개 공개 헤더의 독립 컴파일을 확인하세요.

## 2. 연결 및 포트 바인딩 문제

### `start()` 호출 직후 `send()`가 실패함

- **원인**: `i_protocol_client::start()`는 비동기적으로 TCP/TLS/WS 연결을 수립하므로 `set_connected_callback` 완료 전에 `send()`를 호출하면 미연결 오류가 발생합니다.
- **해결**: [`examples/tcp_echo.cpp`](../../examples/tcp_echo.cpp)처럼 `set_connected_callback` 또는 `is_connected()` 대기를 거친 뒤 데이터를 전송하세요.

### 포트 이미 사용 중 오류 (`bind` 실패)

- **원인**: 동일 포트 점유 또는 이전 소켓의 `TIME_WAIT` 상태 때문입니다.
- **해결**: 테스트 및 동적 서비스에서는 `port = 0`으로 바인딩한 뒤 `srv->start(0)` 성공 후 `srv->bound_port()`로 할당된 포트를 조회하세요.

### TLS / HTTP/2 / gRPC / QUIC / HTTP/3 / DTLS에서 `operation_not_supported` 반환

- **원인**: `-DKCENON_NETWORK_ENABLE_TLS=OFF` (`KCENON_NETWORK_TLS_ENABLED == 0`)로 빌드되어 보안 프로토콜이 비활성화된 상태입니다.
- **해결**: OpenSSL `>= 3.5` 환경에서 `-DKCENON_NETWORK_ENABLE_TLS=ON`으로 재빌드하세요.

## 3. TLS, 보안 정책 및 프로토콜 문제

### 인증서 / 호스트명 / 해지 검증 실패로 TLS 핸드셰이크 중단

- **원인**: `transport_security::tls_strict()`는 피어 인증서 검증(`verify_peer = true`), SAN 일치 및 `revocation_policy`(`ocsp_staple_required`, `crl_check`)를 엄격하게 적용합니다.
- **해결**:
  - 사설 CA 사용 시 `tls_policy_config::ca_bundle_path` 또는 `ca_directory`를 설정하세요.
  - HTTP/2 (`http2_facade`) 및 gRPC (`grpc_facade`)는 평문 `h2c`를 허용하지 않으므로 (`REQ-SEC-02`) ALPN `"h2"`가 협상되도록 TLS를 구성해야 합니다.
  - 격리된 테스트에서만 검증을 생략해야 할 때는 `transport_security::insecure_no_verification()`을 명시하세요 (`runtime_metrics::insecure_no_verification_used` 카운터가 증가합니다).

### `SSLKEYLOGFILE` 환경 변수가 적용되지 않음

- **원인**: 프로덕션 키 유출 방지를 위해 `tls_policy_config::reject_keylog_env` 기본값이 `true`입니다.
- **해결**: 운영 환경에서는 기본값을 유지하고, 필요한 격리 디버깅 환경에서만 명시적으로 조정하세요.

## 4. 런타임, 스레딩 및 백프레셔 문제

### `execution_env` 소멸 시 교착 또는 `env_shutting_down` 오류

- **원인**: `execution_env` 소멸자는 이벤트 루프 및 워커 스레드를 조인하므로 콜백 스레드 내부에서 `execution_env`를 파괴하면 교착이 발생합니다. 또한 종료된 `env_handle`을 사용하는 연산은 안전하게 `env_shutting_down` 오류를 반환합니다.
- **해결**: `env.handle()`을 사용하는 서버/클라이언트를 모두 `stop()`한 뒤 사용자/메인 스레드에서 `execution_env::shutdown()` 또는 소멸을 수행하세요(`env_handle::is_on_env_thread()`로 확인 가능).

### 백프레셔 거부 (`backpressure_rejections` 증가)

- **원인**: 느린 수신자 세션 또는 `max_blocking_queue` 포화로 전송 큐 제한이나 `pause_receive()` 백프레셔가 동작한 경우입니다.
- **해결**: `runtime_metrics`의 `backpressure_rejections` 및 `timeouts_fired`를 모니터링하고, `set_writability_callback()` 기반 전송 속도 조절 또는 `execution_env_options::max_blocking_queue` / `worker_pool_threads` 상향을 검토하세요.

## 5. 검증 및 진단 명령

```bash
# 전체 CTest 스위트 실행
ctest --test-dir build --output-on-failure

# 내장 런타임 및 프로토콜 벤치마크 실행
make bench

# 저장소 CI 및 헤더 게이트 검증
make check-gates && make check-headers && make check-docs
```

## 참고 문서

- [빠른 시작 가이드](QUICK_START.kr.md)
- [사용 예제](USAGE_EXAMPLES.kr.md)
- [아키텍처](../ARCHITECTURE.kr.md)
- [API 레퍼런스](../API_REFERENCE.kr.md)
