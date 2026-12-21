---
doc_id: "NET-GUID-043"
doc_title: "TLS Layer and Multi-Version OpenSSL Cross-Verification Report (`PV-20`~`22`, `PV-25`, `PV-27`, `ISS-127`~`135`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# TLS Layer and Multi-Version OpenSSL Cross-Verification Report (`PV-20`~`22`, `PV-25`, `PV-27`, `ISS-127`~`135`)

> **Measurement Environment**: macOS arm64 (Apple Clang 21.0.0, `-std=c++20 -fsanitize=address,undefined`)  
> **Tested OpenSSL Versions**: OpenSSL 3.5.9 (`openssl@3.5`) and OpenSSL 4.1.0 (`openssl@4`)  
> **Measurement Date**: 2026-12-07

| Item | Target | OpenSSL 3.5.9 | OpenSSL 4.1.0 | Notes |
|---|---|---|---|---|
| `PV-25` / `ISS-127` (`ossl_compat`) | 3.5+ minimum floor and 4.x compatibility | PASS | PASS | Empirically verified and handled `X509_get_subject_name` return type changing to `const X509_NAME*` in 4.x |
| `PV-22` / `ISS-128` (`tls_bio_engine`) | Memory BIO pair TLS 1.3 handshake and ciphertext send/receive | PASS | PASS | Complete separation from socket layer; 0 ASan+UBSan warnings/leaks |
| `PV-20`·`21` / `TST-SIM-24` | Bidirectional `SSL_shutdown` and `SSL_RECEIVED_SHUTDOWN` determination | PASS | PASS | Graceful shutdown detection consistent across versions |
| `U-4` / `ISS-129` | Enforcing TLS 1.3 negotiation in `messaging_tls13` profile | PASS | PASS | Verified `TLS1_3_VERSION` |
| `U-3` / `PV-27` / `TST-SEC-08` | Initialization refusal when `SSLKEYLOGFILE` is set | PASS | PASS | Returns `error_code::tls_policy_rejected` |
| `SC-74` | `insecure_no_verification` usage counter increment | PASS | PASS | `metrics.insecure_no_verification_used == 1` |
| `TST-SEC-10` / `ISS-132` | Explicit zeroization of `secure_buffer` | PASS | PASS | Verified all bytes equal `0` |
