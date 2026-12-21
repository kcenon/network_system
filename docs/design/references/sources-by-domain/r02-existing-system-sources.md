---
doc_id: "NET-GUID-064"
doc_title: "R2. Existing API, Testing, and Security Sources"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# R2. Existing API, Testing, and Security Sources

> **Source Research Document**: [`research/r02-existing-api-tests-security.md`](../../research/r02-existing-api-tests-security.md)  
> **First-Pass Cross-Verification**: [`reviews/v1-research/v1-r02.md`](../../reviews/v1-research/v1-r02.md)  
> **Volume**: 3 unique source IDs (`S-01` ~ `S-03`), 3 external URLs  
> **Canonical Notice**: This file is a catalog extracted verbatim from the `Sources` section of the source research document. Source IDs (`S-nn`) are numbered independently per research document ([`meta/namespaces.md`](../../meta/namespaces.md) Table 2).

---

## 5. Sources

Before incorporating cross-verification feedback, no external sources were used; during verification, the three external files below were downloaded directly and their referenced lines were inspected. All other evidence comes from local files of `network_system@784f226`, and facts regarding consumer repositories are cited via claim IDs from R4.

- [S-01] asio 1.30.2 `asio/include/asio/ssl/impl/context.ipp`. Title: asio (`chriskohlhoff/asio`) tag `asio-1-30-2`. URL: `https://raw.githubusercontent.com/chriskohlhoff/asio/asio-1-30-2/asio/include/asio/ssl/impl/context.ipp`. Publisher: asio project. Date verified: 2026-12-06. Lines used: `:236-243` (`tlsv12_client`), `:282-288` (`tlsv13_client`), `:532-537,812-817,894-900` (overload without error code calls `throw_error`).
- [S-02] OpenSSL 3.4.1 `ssl/ssl_lib.c`. URL: `https://raw.githubusercontent.com/openssl/openssl/openssl-3.4.1/ssl/ssl_lib.c`. Publisher: OpenSSL project. Date verified: 2026-12-06. Lines used: `:3924` (`ret->verify_mode = SSL_VERIFY_NONE`).
- [S-03] OpenSSL 3.4.1 `doc/man3/SSL_CTX_set_verify.pod`. URL: `https://raw.githubusercontent.com/openssl/openssl/openssl-3.4.1/doc/man3/SSL_CTX_set_verify.pod`. Publisher: OpenSSL project. Date verified: 2026-12-06. Lines used: `:92-95,96-106,108-118`.
