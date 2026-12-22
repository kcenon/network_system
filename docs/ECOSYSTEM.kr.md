---
doc_id: "NET-INTR-001"
doc_title: "생태계 통합 (Ecosystem Integration)"
doc_version: "1.0.0"
doc_date: "2026-12-22"
doc_status: "Released"
project: "network_system"
category: "INTR"
---

# 생태계 통합 (Ecosystem Integration)

> **언어:** [English](ECOSYSTEM.md) | **한국어**

## kcenon 생태계 내 위치

- **계층 (Tier):** 4 (네트워킹)
- **수명 주기 상태:** `active`
- **역할:** 네이티브 OS 이벤트 멀티플렉싱(`kqueue`, `epoll`, `IOCP`)과 OpenSSL 3.5 LTS / 4.x 기반의 Zero-Asio C++20 비동기 네트워킹 라이브러리 (TCP/TLS/mTLS, UDP/DTLS, QUIC, HTTP/1-3, WebSocket, gRPC 지원).

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="./assets/diagrams/ecosystem-self-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="./assets/diagrams/ecosystem-self.svg">
  <img src="./assets/diagrams/ecosystem-self.svg" alt="network_system을 강조한 kcenon 14개 저장소 생태계 토폴로지">
</picture>

## 의존성

| 시스템 | 요구 수준 | 용도 |
|--------|----------|------|
| [common_system](https://github.com/kcenon/common_system) | 필수 (`KCENON_NETWORK_STRICT_DEPS=ON`) | `Result<T>`, `VoidResult`, `error_info` 및 공유 기반 인터페이스 |
| [thread_system](https://github.com/kcenon/thread_system) | 필수 (`KCENON_NETWORK_STRICT_DEPS=ON`) | `execution_env`를 통한 스레드 풀 및 비동기 작업 실행 |

> **참고:** v1.0.0 Zero-Asio 아키텍처부터 `network_system`에는 선택적 생태계 의존성(`container_system`, `logger_system`, `monitoring_system`)이 없으며, Asio, `nghttp2`, `grpc++`, `msquic`, `protobuf`, `zlib`, `LZ4`에도 의존하지 않습니다.

## 하위 소비 시스템

| 시스템 | 관계 | `network_system` 활용 방식 |
|--------|------|-----------------------------|
| [file_trans_system](https://github.com/kcenon/file_trans_system) | 필수 | 청크 기반 파일 전송을 위한 TCP/TLS 전송 계층 |
| [pacs_system](https://github.com/kcenon/pacs_system) | 필수 | DICOM DIMSE 및 DICOMweb 네트워킹 |
| [pacs_bridge](https://github.com/kcenon/pacs_bridge) | 필수 (통합 모드) | HL7 v2 MLLP 및 FHIR R4 네트워크 전송 |
| [dicom_viewer](https://github.com/kcenon/dicom_viewer) | 전이 의존 (`pacs_system`) | `pacs_system`을 통한 PACS 네트워크 연결 |
| [monitoring_system](https://github.com/kcenon/monitoring_system) | 선택 | 네트워크 텔레메트리 내보내기 및 원격 엔드포인트 |
| [messaging_system](https://github.com/kcenon/messaging_system) | 선택 (기본 ON) | `http_transport` 및 `websocket_transport` (`KCENON_WITH_NETWORK_SYSTEM`) |

## 전체 생태계 시스템

| Tier | 시스템 | 상태 | 설명 | 저장소 |
|------|--------|------|------|--------|
| 0 | common_system | `active` | 기반 인터페이스, `Result<T>`, DI, 복원력 | [Repo](https://github.com/kcenon/common_system) |
| 1 | thread_system | `active` | 스레드 풀, DAG 스케줄링, 락-프리 큐 | [Repo](https://github.com/kcenon/thread_system) |
| 1 | container_system | `active` | 타입 안전 컨테이너 및 직렬화 | [Repo](https://github.com/kcenon/container_system) |
| 2 | logger_system | `active` | 비동기 로깅, 플러거블 라이터, 암호화 | [Repo](https://github.com/kcenon/logger_system) |
| 3 | monitoring_system | `active` | 메트릭, 분산 추적, 헬스 모니터링 | [Repo](https://github.com/kcenon/monitoring_system) |
| 3 | database_system | `active` | 다중 백엔드 DAL (PostgreSQL, SQLite, MongoDB, Redis), 연결 풀 | [Repo](https://github.com/kcenon/database_system) |
| 4 | **network_system** *(현재)* | `active` | Zero-Asio C++20 네트워킹 (TCP/TLS, UDP/DTLS, QUIC, HTTP/1-3, WebSocket, gRPC) | [Repo](https://github.com/kcenon/network_system) |
| 5 | messaging_system | `experimental` | Pub/sub, 요청/응답, 이벤트 스트리밍, 파이프라인 | [Repo](https://github.com/kcenon/messaging_system) |
| 5 | file_trans_system | `active` | LZ4 및 AES-256-GCM 기반 청크 스트리밍 파일 전송 | [Repo](https://github.com/kcenon/file_trans_system) |
| 5 | pacs_system | `active` | 네이티브 C++20 DICOM PACS (DIMSE, DICOMweb, 코덱, IHE) | [Repo](https://github.com/kcenon/pacs_system) |
| 6 | pacs_bridge | `active` | C++23 PACS용 HIS/RIS HL7 v2 / FHIR R4 게이트웨이 | [Repo](https://github.com/kcenon/pacs_bridge) |
| 6 | dicom_viewer | `active` | C++23 헤드리스 DICOM 서버 + 웹 뷰어 (3D/MPR, PACS 통합) | [Repo](https://github.com/kcenon/dicom_viewer) |
| Infra | vcpkg-registry | `active` | Core 8 패키지용 공개 vcpkg 커스텀 레지스트리 | [Repo](https://github.com/kcenon/vcpkg-registry) |
| Infra | dcmtk-docker | `active` | 도커 기반 DCMTK PACS 통합 테스트 환경 | [Repo](https://github.com/kcenon/dcmtk-docker) |

## 생태계 개요

전체 의존성 그래프, 버전 호환성 매트릭스 및 vcpkg 기준선 가이드는 `common_system`의 [ECOSYSTEM_OVERVIEW.md](https://github.com/kcenon/common_system/blob/main/docs/ECOSYSTEM_OVERVIEW.md)를 참고하세요.
