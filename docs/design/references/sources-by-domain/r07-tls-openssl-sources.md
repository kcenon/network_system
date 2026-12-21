---
doc_id: "NET-GUID-067"
doc_title: "R7. TLS and OpenSSL 3.5/4.0/4.1 Integration Sources"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# R7. TLS and OpenSSL 3.5/4.0/4.1 Integration Sources

> **Source Research Document**: [`research/r07-tls-integration.md`](../../research/r07-tls-integration.md)  
> **First Cross-Verification**: [`reviews/v1-research/v1-r07.md`](../../reviews/v1-research/v1-r07.md)  
> **Scope**: 92 unique source IDs (`S-01` ~ `S-106`), 90 external URLs  
> **Canonical Notice**: This file is a catalog extracted verbatim from the `Sources` section of the source research document. Source IDs (`S-nn`) are numbered independently per research document ([`meta/namespaces.md`](../../meta/namespaces.md) Table 2).

---

## 5. Sources

All URLs were opened on 2026-12-06.

### OpenSSL Documentation (docs.openssl.org, Publisher: OpenSSL Project)
- [S-01] SSL_read(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_read/
- [S-02] SSL_write(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_write/
- [S-03] SSL_get_error(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_get_error/
- [S-04] SSL_shutdown(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_shutdown/
- [S-05] SSL_CTX_set_mode(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_set_mode/
- [S-06] SSL_pending(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_pending/
- [S-07] SSL_CTX_set_options(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_set_options/
- [S-08] openssl-threads(7), 3.5 — https://docs.openssl.org/3.5/man7/openssl-threads/
- [S-09] SSL_CTX_new(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_new/
- [S-10] ossl-guide-libraries-introduction(7), 3.5 — https://docs.openssl.org/3.5/man7/ossl-guide-libraries-introduction/
- [S-11] openssl-quic(7), 3.5 — https://docs.openssl.org/3.5/man7/openssl-quic/
- [S-12] ERR_clear_error(3), 3.5 — https://docs.openssl.org/3.5/man3/ERR_clear_error/
- [S-13] SSL_set1_host(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_set1_host/
- [S-14] SSL_CTX_set_verify(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_set_verify/
- [S-15] SSL_get_verify_result(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_get_verify_result/
- [S-16] SSL_CTX_set_tlsext_servername_callback(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_set_tlsext_servername_callback/
- [S-17] SSL_CTX_set_alpn_select_cb(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_set_alpn_select_cb/
- [S-18] SSL_CTX_load_verify_locations(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_load_verify_locations/
- [S-19] OSSL_STORE-winstore(7), 3.5 — https://docs.openssl.org/3.5/man7/OSSL_STORE-winstore/
- [S-20] SSL_CTX_set_tlsext_status_cb(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_set_tlsext_status_cb/
- [S-21] X509_VERIFY_PARAM_set_flags(3), 3.5 — https://docs.openssl.org/3.5/man3/X509_VERIFY_PARAM_set_flags/
- [S-22] SSL_CTX_set_security_level(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_set_security_level/
- [S-23] SSL_CTX_set_min_proto_version(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_set_min_proto_version/
- [S-24] SSL_read_early_data(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_read_early_data/
- [S-25] SSL_key_update(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_key_update/
- [S-26] SSL_CTX_set_tlsext_ticket_key_cb(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_set_tlsext_ticket_key_cb/
- [S-27] SSL_CTX_set_num_tickets(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_set_num_tickets/
- [S-28] SSL_CTX_set1_curves(3) (groups), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_set1_curves/
- [S-29] DTLSv1_listen(3), 3.5 — https://docs.openssl.org/3.5/man3/DTLSv1_listen/
- [S-30] DTLSv1_handle_timeout(3), 3.5 — https://docs.openssl.org/3.5/man3/DTLSv1_handle_timeout/
- [S-31] DTLSv1_get_timeout(3), 3.5 — https://docs.openssl.org/3.5/man3/DTLSv1_get_timeout/
- [S-32] DTLS_set_timer_cb(3), 3.5 — https://docs.openssl.org/3.5/man3/DTLS_set_timer_cb/
- [S-33] DTLS_get_data_mtu(3), 3.5 — https://docs.openssl.org/3.5/man3/DTLS_get_data_mtu/
- [S-34] SSL_CTX_set_stateless_cookie_generate_cb(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_set_stateless_cookie_generate_cb/
- [S-35] ossl-guide-dtlsv13(7), 4.1 — https://docs.openssl.org/4.1/man7/ossl-guide-dtlsv13/
- [S-38] SSL_set_quic_tls_cbs(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_set_quic_tls_cbs/
- [S-39] openssl-quic-concurrency(7), 3.5 — https://docs.openssl.org/3.5/man7/openssl-quic-concurrency/
- [S-40] SSL_new_listener(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_new_listener/
- [S-41] BIO_s_bio(3), 3.5 — https://docs.openssl.org/3.5/man3/BIO_s_bio/
- [S-42] BIO_s_mem(3), 3.5 — https://docs.openssl.org/3.5/man3/BIO_s_mem/
- [S-44] SSL_CTX_set_read_ahead(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_set_read_ahead/
- [S-45] SSL_CTX_set_split_send_fragment(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_set_split_send_fragment/
- [S-46] SSL_CTX_set_keylog_callback(3), 3.5 — https://docs.openssl.org/3.5/man3/SSL_CTX_set_keylog_callback/
- [S-47] OPENSSL_malloc(3) (includes OPENSSL_cleanse), 3.5 — https://docs.openssl.org/3.5/man3/OPENSSL_malloc/
- [S-48] fips_module(7), 3.5 — https://docs.openssl.org/3.5/man7/fips_module/
- [S-50] ossl-guide-tls-client-non-block(7), 3.5 — https://docs.openssl.org/3.5/man7/ossl-guide-tls-client-non-block/

### OpenSSL Project Materials
- [S-36] NEWS.md, tag `openssl-4.1.1` — https://raw.githubusercontent.com/openssl/openssl/openssl-4.1.1/NEWS.md (Publisher: OpenSSL Project)
- [S-37] Release Strategy (marked last modified 2026-05-07) — https://openssl-library.org/policies/releasestrat/ (Publisher: OpenSSL Library)
- [S-95] OpenSSL GitHub releases API (release dates for 4.1.1, 4.0.4, 3.5.10) — https://api.github.com/repos/openssl/openssl/releases?per_page=30 (Publisher: GitHub)

### asio (Repository chriskohlhoff/asio, commit 18358e8d8161f7f998f8c495b1c32976f035bc81)
- [S-51] `include/asio/ssl/detail/impl/engine.ipp`, `engine.hpp`, `io.hpp` — https://raw.githubusercontent.com/chriskohlhoff/asio/18358e8d8161f7f998f8c495b1c32976f035bc81/include/asio/ssl/detail/impl/engine.ipp (`detail/io.hpp`, `detail/engine.hpp` from the same commit)
- [S-52] `include/asio/ssl/detail/stream_core.hpp` — same commit
- [S-53] `include/asio/ssl/impl/context.ipp` — same commit
- [S-54] `include/asio/ssl/host_name_verification.hpp`, `include/asio/ssl/impl/host_name_verification.ipp` — same commit

### IETF, NIST, and Mozilla
- [S-60] RFC 9325 (BCP 195), 2022-11 — https://www.rfc-editor.org/rfc/rfc9325.txt, info: https://www.rfc-editor.org/info/rfc9325 (Publisher: IETF/RFC Editor)
- [S-61] RFC 8996 — https://www.rfc-editor.org/rfc/rfc8996.txt (Publisher: IETF/RFC Editor)
- [S-62] RFC 9846, TLS 1.3, 2026-07 — https://www.rfc-editor.org/rfc/rfc9846.txt (Publisher: IETF/RFC Editor)
- [S-64] RFC 9147 (DTLS 1.3), info page — https://www.rfc-editor.org/info/rfc9147 (Publisher: IETF/RFC Editor)
- [S-65] RFC 9852 — https://www.rfc-editor.org/rfc/rfc9852.txt (Publisher: IETF/RFC Editor)
- [S-66] RFC 10015 — https://www.rfc-editor.org/rfc/rfc10015.txt (Publisher: IETF/RFC Editor)
- [S-67] RFC 9850 (SSLKEYLOGFILE) — https://www.rfc-editor.org/rfc/rfc9850.txt (Publisher: IETF/RFC Editor)
- [S-70] NIST SP 800-52 Rev. 2 CSRC page — https://csrc.nist.gov/pubs/sp/800/52/r2/final (Publisher: NIST)
- [S-71] Mozilla Server Side TLS Guidelines JSON (version 6.0) — https://ssl-config.mozilla.org/guidelines/latest.json (Publisher: Mozilla-affiliated ssl-config service)
- [S-72] MozillaWiki Security/Server_Side_TLS (legacy notice) — https://wiki.mozilla.org/Security/Server_Side_TLS (Publisher: Mozilla)
- [S-73] TLSRef Docs — https://docs.tlsref.org/ (Publisher: TLSRef Community Working Group)

### Kernel, Academic, and Other Libraries
- [S-74] Kernel TLS, Linux kernel documentation — https://docs.kernel.org/networking/tls.html (Publisher: Linux kernel project)
- [S-75] Georgiev et al., "The most dangerous code in the world: validating SSL certificates in non-browser software" abstract page — https://crypto.stanford.edu/~dabo/pubs/abstracts/ssl-client-bugs.html (Publisher: Stanford, Boneh Lab)
- [S-80] BoringSSL README — https://raw.githubusercontent.com/google/boringssl/main/README.md (Publisher: Google)
- [S-81] BoringSSL LICENSE — https://raw.githubusercontent.com/google/boringssl/main/LICENSE (Publisher: Google)
- [S-82] LibreSSL portable README — https://raw.githubusercontent.com/libressl/portable/master/README.md (Publisher: LibreSSL/OpenBSD)
- [S-83] LibreSSL portable COPYING — https://raw.githubusercontent.com/libressl/portable/master/COPYING (Publisher: LibreSSL/OpenBSD)
- [S-84] wolfSSL README — https://raw.githubusercontent.com/wolfSSL/wolfssl/master/README.md (Publisher: wolfSSL Inc.)
- [S-85] wolfSSL LICENSING — https://raw.githubusercontent.com/wolfSSL/wolfssl/master/LICENSING (Publisher: wolfSSL Inc.)
- [S-86] Mbed TLS README — https://raw.githubusercontent.com/Mbed-TLS/mbedtls/development/README.md (Publisher: Mbed TLS Project)
- [S-87] Mbed TLS LICENSE — https://raw.githubusercontent.com/Mbed-TLS/mbedtls/development/LICENSE (Publisher: Mbed TLS Project)
- [S-88] s2n-tls README — https://raw.githubusercontent.com/aws/s2n-tls/main/README.md (Publisher: AWS)
- [S-89] s2n-tls LICENSE — https://raw.githubusercontent.com/aws/s2n-tls/main/LICENSE (Publisher: AWS)
- [S-90] curl `lib/vtls/vtls_int.h` — https://raw.githubusercontent.com/curl/curl/master/lib/vtls/vtls_int.h (Publisher: curl project)
- [S-91] curl `docs/INSTALL.md` — https://raw.githubusercontent.com/curl/curl/master/docs/INSTALL.md (Publisher: curl project)
- [S-92] Protocols in TLS/SSL (Schannel SSP) — https://learn.microsoft.com/en-us/windows/win32/secauthn/protocols-in-tls-ssl--schannel-ssp- (Publisher: Microsoft)
- [S-93] Secure Transport (Apple developer documentation, `.md` edition) — https://developer.apple.com/documentation/security/secure-transport.md (Publisher: Apple)
- [S-94] TLS Options (Network framework, `.md` edition) — https://developer.apple.com/documentation/network/tls-options.md (Publisher: Apple)


### Sources Added from Cross-Verification Review (verified 2026-12-06)
- [S-96] OpenSSL `INSTALL.md`, tag `openssl-4.1.1` — https://raw.githubusercontent.com/openssl/openssl/openssl-4.1.1/INSTALL.md (Publisher: OpenSSL Project)
- [S-97] OpenSSL `INSTALL.md`, tag `openssl-3.5.10` — https://raw.githubusercontent.com/openssl/openssl/openssl-3.5.10/INSTALL.md (Publisher: OpenSSL Project)
- [S-98] OpenSSL `CHANGES.md`, tag `openssl-4.1.1` — https://raw.githubusercontent.com/openssl/openssl/openssl-4.1.1/CHANGES.md (Publisher: OpenSSL Project)
- [S-99] SSL_get_error(3), 4.1 — https://docs.openssl.org/4.1/man3/SSL_get_error/
- [S-100] SSL_set1_host(3), 4.1 — https://docs.openssl.org/4.1/man3/SSL_set1_host/
- [S-101] DTLSv1_listen(3), 4.1 — https://docs.openssl.org/4.1/man3/DTLSv1_listen/
- [S-102] openssl-threads(7), 4.1 — https://docs.openssl.org/4.1/man7/openssl-threads/
- [S-103] SSL_get_verify_result(3), 4.1 — https://docs.openssl.org/4.1/man3/SSL_get_verify_result/
- [S-104] SSL_shutdown(3), 4.1 — https://docs.openssl.org/4.1/man3/SSL_shutdown/
- [S-105] RFC 8446 (for section comparison with RFC 9846; local copy `refs/rfc/rfc8446.txt` is a copy of https://www.rfc-editor.org/rfc/rfc8446.txt) (Publisher: IETF/RFC Editor)
- [S-106] OpenSSL source `ssl/ssl_lib.c`, tag `openssl-3.5.10`: https://raw.githubusercontent.com/openssl/openssl/openssl-3.5.10/ssl/ssl_lib.c (Publisher: OpenSSL Project, accessed 2026-12-06)
