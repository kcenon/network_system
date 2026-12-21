---
doc_id: "NET-GUID-034"
doc_title: "사용 예제"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# 사용 예제

> **SSOT**: 이 문서는 **network_system v1.0.0 사용 예제**의 단일 진실 공급원(SSOT)입니다.

> **Language:** [English](USAGE_EXAMPLES.md) | **한국어**

아래 예제는 모두 `network_system` v1.0.0 (`KCENON_NETWORK_GENERATION == 2`) 기준이며, 빌드 가능한 전체 프로토콜 예제는 [`examples/`](../../examples/) 디렉터리에 있습니다.

## 1. 모듈형 CMake 타깃 링크

애플리케이션에서 실제로 사용하는 프로토콜 라이브러리만 선택해 링크할 수 있습니다:

```cmake
cmake_minimum_required(VERSION 3.24)
project(protocol_consumer LANGUAGES CXX)

find_package(network_system 1.0.0 CONFIG REQUIRED)

add_executable(protocol_consumer main.cpp)
target_compile_features(protocol_consumer PRIVATE cxx_std_20)
target_link_libraries(protocol_consumer PRIVATE
    kcenon::network_facade
    kcenon::network_http2
    kcenon::network_grpc
)
```

모든 프로토콜을 한 번에 링크하려면 통합 인터페이스 타깃 `kcenon::network_all` (레거시 별칭 `network_system::network_system`)을 사용하세요.

## 2. 무복사 Span 콜백 및 무중단 인증서 교체 (`tcp_facade`)

```cpp
#include <kcenon/network/facade/tcp_facade.h>

using namespace kcenon::network;

int main() {
    tls_policy_config tls{};
    tls.cert_chain_path = "/etc/certs/server.crt";
    tls.private_key_path = "/etc/certs/server.key";

    auto srv_r = facade::tcp_facade::create_server_secure(
        "tls-srv", "0.0.0.0", 8443, transport_security::tls_strict(tls));
    if (srv_r.is_err()) {
        return 1;
    }
    auto srv = std::move(srv_r.value());

    (void)facade::tcp_facade::set_span_receive_callback(
        srv, [](const std::string& session_id, std::span<const std::uint8_t> bytes) {
            (void)session_id;
            (void)bytes;
        });

    if (srv->start(8443).is_ok()) {
        // 리스닝 소켓을 닫지 않고 서버 인증서/키 재로드
        (void)srv->reload_tls(tls);
        (void)srv->stop();
    }
    return 0;
}
```

## 3. UDP 데이터그램 에코 (`udp_facade`)

```cpp
#include <kcenon/network/facade/udp_facade.h>

using namespace kcenon::network;

auto srv_r = facade::udp_facade::create_server({
    .server_id = "udp-echo",
    .bind_address = "127.0.0.1",
    .port = 0,
    .auto_start = false,
});
```

> 전체 클라이언트/서버 예제: [`examples/udp_echo.cpp`](../../examples/udp_echo.cpp)

## 4. WebSocket 서버 및 클라이언트 (`websocket_facade`)

```cpp
#include <kcenon/network/facade/websocket_facade.h>

using namespace kcenon::network;

facade::websocket_facade::server_config ws_cfg{};
ws_cfg.bind_address = "127.0.0.1";
ws_cfg.port = 0;
ws_cfg.path = "/ws";
auto ws_srv_r = facade::websocket_facade::create_server(ws_cfg);
```

> 전체 클라이언트/서버 예제: [`examples/websocket_echo.cpp`](../../examples/websocket_echo.cpp)

## 5. `execution_env` 및 외부 스레드 풀 통합

`execution_env`는 이벤트 루프 스레드와 지연 생성 블로킹 워커 풀을 소유하며, `external_submit`으로 `thread_system` 등 외부 풀과 연동할 수 있습니다:

```cpp
#include <kcenon/network/execution_env.h>
#include <kcenon/network/integration/thread_integration.h>

using namespace kcenon::network;

int main() {
    execution_env_options opts{};
    opts.default_loop_threads = 2;
    opts.worker_pool_threads = 4;
    opts.max_blocking_queue = 2048;

    execution_env env(opts);
    auto h = env.handle();

    if (h.is_open()) {
        (void)h.post_blocking([]() {
            // I/O 이벤트 루프 밖에서 실행할 블로킹 작업
        });
    }

    // execution_env는 반드시 사용자 스레드에서 종료/파괴해야 합니다
    env.shutdown();
    return 0;
}
```

## 6. 락프리 메트릭 및 속도 제한 로거 (`observability.h`)

```cpp
#include <kcenon/network/clock.h>
#include <kcenon/network/observability.h>

using namespace kcenon::network;

runtime_metrics metrics{};
// 퍼사드 팩토리에 &metrics를 전달하거나 atomic 카운터
// (insecure_no_verification_used, backpressure_rejections 등)를 모니터링합니다.
```

## 7. `result<T>` 오류 처리

실패 가능한 모든 공개 API는 `result<T>` / `void_result` (`kcenon::common::Result<T>` 별칭)를 반환합니다:

```cpp
auto r = srv->start(8080);
if (r.is_err()) {
    const auto& err = r.error();
    std::fprintf(stderr, "Error: %s (code: %d)\n", err.message.c_str(), err.code);
    return 1;
}
```

## 참고 문서

- [`examples/`](../../examples/) — TCP, TLS, UDP, HTTP/1.1, WebSocket, HTTP/2, gRPC, QUIC, HTTP/3, DTLS 실행 예제
- [퍼사드 API 가이드](../FACADE_GUIDE.md)
- [빠른 시작 가이드](QUICK_START.kr.md)
