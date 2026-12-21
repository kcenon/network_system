---
doc_id: "NET-PROJ-008"
doc_title: "Ecosystem Integration"
doc_version: "1.0.0"
doc_date: "2026-12-21"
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
| 0 | common_system | `active` | Foundation interfaces, `Result<T>`, DI, resilience | [Repo](https://github.com/kcenon/common_system) |
| 1 | thread_system | `active` | Thread pools, DAG scheduling, lock-free queues | [Repo](https://github.com/kcenon/thread_system) |
| 1 | container_system | `active` | Type-safe containers and serialization | [Repo](https://github.com/kcenon/container_system) |
| 2 | logger_system | `active` | Async logging, pluggable writers, encryption | [Repo](https://github.com/kcenon/logger_system) |
| 3 | monitoring_system | `active` | Metrics, distributed tracing, health monitoring | [Repo](https://github.com/kcenon/monitoring_system) |
| 3 | database_system | `active` | Multi-backend DAL (PostgreSQL, MySQL, SQLite, MongoDB, Redis) | [Repo](https://github.com/kcenon/database_system) |
| 4 | **network_system** *(Current)* | `active` | Zero-Asio C++20 networking (TCP/TLS, UDP/DTLS, QUIC, HTTP/1-3, WebSocket, gRPC) | [Repo](https://github.com/kcenon/network_system) |
| 5 | messaging_system | `experimental` | Pub/sub, request/reply, event streaming, pipelines | [Repo](https://github.com/kcenon/messaging_system) |
| 5 | file_trans_system | `active` | Chunk-based streaming file transfer with LZ4 & AES-256-GCM | [Repo](https://github.com/kcenon/file_trans_system) |
| 5 | pacs_system | `active` | Native C++20 DICOM PACS (DIMSE, DICOMweb, codecs, IHE) | [Repo](https://github.com/kcenon/pacs_system) |
| 6 | pacs_bridge | `active` | HIS/RIS HL7 v2 / FHIR R4 gateway for PACS | [Repo](https://github.com/kcenon/pacs_bridge) |
| 6 | dicom_viewer | `active` | Headless DICOM server + web viewer (3D/MPR, PACS integration) | [Repo](https://github.com/kcenon/dicom_viewer) |
| Infra | vcpkg-registry | `active` | Public vcpkg custom registry for Core 8 packages | [Repo](https://github.com/kcenon/vcpkg-registry) |
| Infra | dcmtk-docker | `active` | Dockerized DCMTK PACS integration test environment | [Repo](https://github.com/kcenon/dcmtk-docker) |

## Ecosystem Overview

See [ECOSYSTEM_OVERVIEW.md](https://github.com/kcenon/common_system/blob/main/docs/ECOSYSTEM_OVERVIEW.md) in `common_system` for the complete dependency graph, version compatibility matrix, and vcpkg baseline guide.
