---
doc_id: "NET-GUID-033"
doc_title: "빠른 시작 가이드"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# 빠른 시작 가이드

> **SSOT**: 이 문서는 **network_system v1.0.0 빠른 시작**의 단일 진실 공급원(SSOT)입니다.

> **Language:** [English](QUICK_START.md) | **한국어**

`network_system` v1.0.0 (`KCENON_NETWORK_GENERATION == 2`, Zero-Asio)의 빌드부터 첫 TCP/TLS/HTTP 서버 작성까지 빠르게 안내합니다.

## 1. 사전 요구 사항

- **C++20 컴파일러**: GCC 13+, Clang 17+, AppleClang 14+, 또는 MSVC 2022+
- **CMake**: `>= 3.24`
- **생태계 의존성**: `common_system` + `thread_system` (`KCENON_NETWORK_STRICT_DEPS=ON` 기본값 사용 시 필수; 단독 로컬 빌드는 `-DKCENON_NETWORK_STRICT_DEPS=OFF` 지정)
- **TLS (선택, 기본값 `ON`)**: OpenSSL `>= 3.5` (평문 TCP/UDP/HTTP1/WS 및 sans-I/O 코덱만 필요할 때는 `-DKCENON_NETWORK_ENABLE_TLS=OFF`)

## 2. 빌드 및 설치

```bash
# 독립 빌드 + 단위 테스트 + 실행 가능한 프로토콜 예제 활성화
cmake -S . -B build \
  -DKCENON_NETWORK_STRICT_DEPS=OFF \
  -DKCENON_NETWORK_BUILD_EXAMPLES=ON \
  -DCMAKE_INSTALL_PREFIX=/usr/local
cmake --build build -j
ctest --test-dir build --output-on-failure
cmake --install build
```

## 3. 소비자 프로젝트 `CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.24)
project(my_network_app LANGUAGES CXX)

find_package(network_system 1.0.0 CONFIG REQUIRED)

add_executable(my_network_app main.cpp)
target_compile_features(my_network_app PRIVATE cxx_std_20)
target_link_libraries(my_network_app PRIVATE kcenon::network_all)
```

TCP/UDP/HTTP1/WebSocket만 사용하는 경우 전체 타깃 대신 `kcenon::network_facade`만 링크할 수 있습니다.

## 4. 최소 TCP 에코 서버 및 클라이언트 (`tcp_facade`)

모든 `facade::` 팩토리는 예외 대신 `result<T>` (`kcenon::common::Result<T>`)를 반환하며, 평문 통신은 `transport_security::plaintext()`를 명시적으로 전달해야 합니다:

```cpp
#include <kcenon/network/facade/tcp_facade.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

int main() {
    using namespace kcenon::network;

    facade::tcp_facade tcp;

    facade::tcp_facade::server_config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.port = 0;  // 임시 포트 자동 할당
    scfg.security = transport_security::plaintext();
    auto srv_r = tcp.create_server(scfg);
    if (srv_r.is_err()) {
        std::fprintf(stderr, "Server error: %s\n", srv_r.error().message.c_str());
        return 1;
    }
    auto srv = std::move(srv_r.value());

    std::mutex mu;
    std::shared_ptr<interfaces::i_session> active_session;
    srv->set_connection_callback([&](std::shared_ptr<interfaces::i_session> s) {
        std::lock_guard<std::mutex> lock(mu);
        active_session = std::move(s);
    });
    srv->set_receive_callback([&](const std::string&, const std::vector<std::uint8_t>& data) {
        std::lock_guard<std::mutex> lock(mu);
        if (active_session) {
            (void)active_session->send(data);
        }
    });

    if (auto r = srv->start(0); r.is_err()) {
        return 1;
    }

    facade::tcp_facade::client_config ccfg{};
    ccfg.host = "127.0.0.1";
    ccfg.port = srv->bound_port();
    ccfg.security = transport_security::plaintext();
    auto cli_r = tcp.create_client(ccfg);
    if (cli_r.is_err()) {
        return 1;
    }
    auto cli = std::move(cli_r.value());

    std::atomic<bool> connected{false};
    cli->set_connected_callback([&]() { connected.store(true); });
    if (auto r = cli->start("127.0.0.1", srv->bound_port()); r.is_err()) {
        return 1;
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (!connected.load() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    const std::string msg = "Hello from kcenon_network!";
    (void)cli->send(std::vector<std::uint8_t>(msg.begin(), msg.end()));

    (void)cli->stop();
    (void)srv->stop();
    return 0;
}
```

> 전체 실행 예제는 [`examples/tcp_echo.cpp`](../../examples/tcp_echo.cpp)에서 확인할 수 있습니다.

## 5. TLS 1.3으로 전환 (`transport_security::tls_strict`)

```cpp
tls_policy_config srv_pol{};
srv_pol.cert_chain_path = "/path/to/server.crt";
srv_pol.private_key_path = "/path/to/server.key";
scfg.security = transport_security::tls_strict(srv_pol);

tls_policy_config cli_pol{};
cli_pol.ca_bundle_path = "/path/to/ca.crt";
ccfg.security = transport_security::tls_strict(cli_pol);
```

> 자체 서명 localhost 인증서를 사용한 전체 예제는 [`examples/tls_echo.cpp`](../../examples/tls_echo.cpp)를 참고하세요.

## 6. 최소 HTTP/1.1 서버 및 요청

```cpp
#include <kcenon/network/core/http_server.h>
#include <kcenon/network/facade/http_facade.h>

using namespace kcenon::network;

core::http_server srv({.server_id = "api", .bind_address = "127.0.0.1", .port = 0});
srv.get("/hello", [](const http::http_request&) {
    http::http_response resp{};
    resp.status_code = 200;
    resp.reason = "OK";
    const std::string body = R"({"status":"ok"})";
    resp.set_header("Content-Type", "application/json");
    resp.body.assign(body.begin(), body.end());
    return resp;
});
```

> 전체 실행 예제는 [`examples/http_server_client.cpp`](../../examples/http_server_client.cpp)에서 확인할 수 있습니다.

## 다음 단계

- [사용 예제](USAGE_EXAMPLES.kr.md) — UDP, WebSocket, `execution_env`, 관측성, 모듈형 CMake 타깃
- [퍼사드 API 가이드](../FACADE_GUIDE.md) — 9개 프로토콜 퍼사드 상세 설명
- [API 레퍼런스](../API_REFERENCE.kr.md) — 53개 공개 헤더 및 인터페이스 요약
- [아키텍처](../ARCHITECTURE.kr.md) — Zero-Asio 이벤트 루프 및 BIO-pair TLS 구조
- [문제 해결 가이드](TROUBLESHOOTING.kr.md) — 빌드, TLS, 런타임 진단 방법
