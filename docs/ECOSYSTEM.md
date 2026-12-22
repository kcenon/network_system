---
doc_id: "NET-PROJ-008"
doc_title: "Ecosystem Integration"
doc_version: "1.0.0"
doc_date: "2026-12-22"
doc_status: "Released"
project: "network_system"
category: "PROJ"
---

# Ecosystem Integration

> **Language:** **English** | [한국어](ECOSYSTEM.kr.md)

## Position in kcenon Ecosystem

- **Tier:** 4 (Networking)
- **Lifecycle Status:** `active`
- **Role:** Zero-Asio C++20 asynchronous networking library built on native OS event multiplexing (`kqueue`, `epoll`, `IOCP`) and OpenSSL 3.5 LTS / 4.x supporting TCP/TLS/mTLS, UDP/DTLS, QUIC, HTTP/1-3, WebSocket, and gRPC.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="./assets/diagrams/ecosystem-self-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="./assets/diagrams/ecosystem-self.svg">
  <img src="./assets/diagrams/ecosystem-self.svg" alt="kcenon 14-repository ecosystem topology highlighting network_system">
</picture>

## Dependencies

| System | Requirement | Purpose |
|--------|-------------|---------|
| [common_system](https://github.com/kcenon/common_system) | Required (`KCENON_NETWORK_STRICT_DEPS=ON`) | `Result<T>`, `VoidResult`, `error_info`, and shared foundation interfaces |
| [thread_system](https://github.com/kcenon/thread_system) | Required (`KCENON_NETWORK_STRICT_DEPS=ON`) | Thread pools and asynchronous task execution via `execution_env` |

> **Note:** As of the v1.0.0 Zero-Asio architecture, `network_system` has no optional ecosystem dependencies (`container_system`, `logger_system`, `monitoring_system`) and does **not** depend on Asio, `nghttp2`, `grpc++`, `msquic`, `protobuf`, `zlib`, or `LZ4`.

## Dependent Systems

| System | Relationship | How It Uses `network_system` |
|--------|--------------|------------------------------|
| [file_trans_system](https://github.com/kcenon/file_trans_system) | Required | TCP/TLS transport layer for chunked file transfer |
| [pacs_system](https://github.com/kcenon/pacs_system) | Required | DICOM DIMSE and DICOMweb networking |
| [pacs_bridge](https://github.com/kcenon/pacs_bridge) | Required (integrated mode) | HL7 v2 MLLP and FHIR R4 network transport |
| [dicom_viewer](https://github.com/kcenon/dicom_viewer) | Transitive (`pacs_system`) | PACS network connectivity via `pacs_system` |
| [monitoring_system](https://github.com/kcenon/monitoring_system) | Optional | Network telemetry export and remote endpoints |
| [messaging_system](https://github.com/kcenon/messaging_system) | Optional (default ON) | `http_transport` and `websocket_transport` (`KCENON_WITH_NETWORK_SYSTEM`) |

## All Ecosystem Systems

| Tier | System | Status | Description | Repository |
|------|--------|--------|-------------|------------|
| 0 | common_system | `active` | C++20: Result<T>, IExecutor, ILogger, IMonitor, DI, EventBus | [Repo](https://github.com/kcenon/common_system) |
| 1 | thread_system | `active` | C++20: Thread pools, DAG scheduler, MPMC lock-free queues | [Repo](https://github.com/kcenon/thread_system) |
| 1 | container_system | `active` | C++20: Value containers, Binary/JSON/XML/MsgPack codecs | [Repo](https://github.com/kcenon/container_system) |
| 2 | logger_system | `active` | C++20: Async logging, encrypted rotating sinks, OTLP | [Repo](https://github.com/kcenon/logger_system) |
| 3 | monitoring_system | `active` | C++20: metric_factory, TLS buffers, tracing, health alerts | [Repo](https://github.com/kcenon/monitoring_system) |
| 3 | database_system | `active` | C++20: Unified DAL (PostgreSQL/SQLite/Mongo/Redis), pool | [Repo](https://github.com/kcenon/database_system) |
| 4 | **network_system** *(Current)* | `active` | C++20: Zero-Asio I/O, OpenSSL 3.5+ TLS, HTTP1-3/QUIC/gRPC | [Repo](https://github.com/kcenon/network_system) |
| 5 | messaging_system | `experimental` | C++20: Pub/sub, task queues, topic routing (ILogger DI) | [Repo](https://github.com/kcenon/messaging_system) |
| 5 | file_trans_system | `active` | C++20: Chunked transfer, LZ4, AES-256-GCM, sliding window | [Repo](https://github.com/kcenon/file_trans_system) |
| 5 | pacs_system | `active` | C++20: DICOM DIMSE, DICOMweb, codecs, WAL storage, XDS | [Repo](https://github.com/kcenon/pacs_system) |
| 6 | pacs_bridge | `active` | C++23: HL7 v2 MLLP / FHIR R4 (Subscription) to MWL/MPPS | [Repo](https://github.com/kcenon/pacs_bridge) |
| 6 | dicom_viewer | `active` | C++23: Crow REST/WS + React 18 viewer, RenderSessionManager | [Repo](https://github.com/kcenon/dicom_viewer) |
| Infra | vcpkg-registry | `active` | C++20: Public custom registry for Core 8 kcenon ports | [Repo](https://github.com/kcenon/vcpkg-registry) |
| Infra | dcmtk-docker | `active` | C++17: Debian trixie + DCMTK 3.6.9 5-service PACS peer | [Repo](https://github.com/kcenon/dcmtk-docker) |

## Ecosystem Overview

See [ECOSYSTEM_OVERVIEW.md](https://github.com/kcenon/common_system/blob/main/docs/ECOSYSTEM_OVERVIEW.md) in `common_system` for the complete dependency graph, version compatibility matrix, and vcpkg baseline guide.
