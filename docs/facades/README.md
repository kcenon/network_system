---
doc_id: "NET-GUID-013"
doc_title: "Network System Facade API"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Network System Facade API

> **SSOT**: Quick summary of the 9 v1.0.0 Zero-Asio facades. For full configuration tables and code examples, see [FACADE_GUIDE.md](../FACADE_GUIDE.md) and [API_REFERENCE.md](../API_REFERENCE.md).

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/diagrams/nine-protocol-facades-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="../assets/diagrams/nine-protocol-facades.svg">
  <img src="../assets/diagrams/nine-protocol-facades.svg" alt="Nine protocol facades connecting to unified interfaces, typed core components, transport_security, and execution_env">
</picture>

## The 9 Facades

| Facade | Header | CMake Target |
|---|---|---|
| `tcp_facade` | `<kcenon/network/facade/tcp_facade.h>` | `kcenon::network_facade` |
| `udp_facade` | `<kcenon/network/facade/udp_facade.h>` | `kcenon::network_facade` |
| `http_facade` | `<kcenon/network/facade/http_facade.h>` | `kcenon::network_facade` |
| `websocket_facade` | `<kcenon/network/facade/websocket_facade.h>` | `kcenon::network_facade` |
| `http2_facade` | `<kcenon/network/facade/http2_facade.h>` | `kcenon::network_http2` |
| `grpc_facade` | `<kcenon/network/facade/grpc_facade.h>` | `kcenon::network_grpc` |
| `quic_facade` | `<kcenon/network/facade/quic_facade.h>` | `kcenon::network_quic` |
| `http3_facade` | `<kcenon/network/facade/http3_facade.h>` | `kcenon::network_http3` |
| `dtls_facade` | `<kcenon/network/facade/dtls_facade.h>` | `kcenon::network_dtls` |

## Minimal TCP Example

```cpp
#include <kcenon/network/facade/tcp_facade.h>

using namespace kcenon::network;

int main() {
    facade::tcp_facade tcp;

    auto srv = tcp.create_server({
        .bind_address = "127.0.0.1",
        .port = 8080,
        .security = transport_security::plaintext(),
    });
    if (srv.is_err()) return 1;

    if (auto r = srv.value()->start(8080); r.is_err()) return 1;

    auto cli = tcp.create_client({
        .host = "127.0.0.1",
        .port = 8080,
        .security = transport_security::plaintext(),
    });
    if (cli.is_err()) return 1;

    (void)cli.value()->stop();
    (void)srv.value()->stop();
    return 0;
}
```

## Common Patterns Across Facades

- **Error handling**: All factories return `result<T>` / `void_result` (`kcenon::common::Result<T>`), never throw.
- **Explicit TLS**: Pass `transport_security::tls_strict(tls_policy_config)` or `transport_security::plaintext()`; `http2_facade`, `grpc_facade`, `quic_facade`, `http3_facade`, and `dtls_facade` enforce TLS by design.
- **Shared runtime**: Optionally pass an external `execution_env*`, `runtime_metrics*`, and `rate_limited_logger*` to any facade factory or core server/client constructor.
- **Zero-downtime cert rotation**: Call `server->reload_tls(new_policy)` on active TLS servers.
