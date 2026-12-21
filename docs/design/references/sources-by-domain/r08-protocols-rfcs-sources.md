---
doc_id: "NET-GUID-068"
doc_title: "R8. Protocol Standards (RFCs) and Attack Surface Sources"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# R8. Protocol Standards (RFCs) and Attack Surface Sources

> **Source Research Document**: [`research/r08-protocol-attack-surface.md`](../../research/r08-protocol-attack-surface.md)  
> **First Cross-Verification**: [`reviews/v1-research/v1-r08.md`](../../reviews/v1-research/v1-r08.md)  
> **Scope**: 28 unique source IDs (`S-01` ~ `S-28`), 28 external URLs  
> **Canonical Notice**: This file is a catalog extracted verbatim from the `Sources` section of the source research document. Source IDs (`S-nn`) are numbered independently per research document ([`meta/namespaces.md`](../../meta/namespaces.md) Table 2).

---

## 5. Sources

Verified on 2026-12-06. RFCs were cross-checked against local copies in `scratchpad/refs/rfc/rfcNNNN.txt` (original text from rfc-editor.org).

- [S-01] RFC 9112, HTTP/1.1. https://www.rfc-editor.org/rfc/rfc9112.html. IETF.
- [S-02] RFC 9110, HTTP Semantics. https://www.rfc-editor.org/rfc/rfc9110.html. IETF.
- [S-03] RFC 9113, HTTP/2. https://www.rfc-editor.org/rfc/rfc9113.html. IETF.
- [S-04] RFC 7541, HPACK. https://www.rfc-editor.org/rfc/rfc7541.html. IETF.
- [S-05] RFC 6455, The WebSocket Protocol. https://www.rfc-editor.org/rfc/rfc6455.html. IETF.
- [S-06] RFC 7692, Compression Extensions for WebSocket. https://www.rfc-editor.org/rfc/rfc7692.html. IETF.
- [S-07] RFC 9000, QUIC. https://www.rfc-editor.org/rfc/rfc9000.html. IETF.
- [S-08] RFC 9001, Using TLS to Secure QUIC. https://www.rfc-editor.org/rfc/rfc9001.html. IETF.
- [S-09] RFC 9002, QUIC Loss Detection and Congestion Control. https://www.rfc-editor.org/rfc/rfc9002.html. IETF.
- [S-10] RFC 6347, DTLS 1.2. https://www.rfc-editor.org/rfc/rfc6347.html. IETF.
- [S-11] RFC 9147, DTLS 1.3. https://www.rfc-editor.org/rfc/rfc9147.html. IETF.
- [S-12] RFC 8085, UDP Usage Guidelines. https://www.rfc-editor.org/rfc/rfc8085.html. IETF.
- [S-13] RFC 2827, Network Ingress Filtering (BCP 38). https://www.rfc-editor.org/rfc/rfc2827.html. IETF.
- [S-14] CISA TA14-017A, UDP-Based Amplification Attacks (last revised 2019-12-18, Archived Content). https://www.cisa.gov/news-events/alerts/2014/01/17/udp-based-amplification-attacks. CISA. Accessed directly.
- [S-15] CERT/CC VU#421644, "HTTP/2 CONTINUATION frames can be utilized for DoS attacks". https://kb.cert.org/vuls/id/421644. CERT/CC. Accessed directly.
- [S-16] CERT/CC VU#605641, "HTTP/2 implementations do not robustly handle abnormal traffic and resource exhaustion" (initial 2019-08-13, last modified 2019-11-19). https://kb.cert.org/vuls/id/605641. CERT/CC. Accessed directly.
- [S-17] Netflix NFLX-2019-002. https://github.com/Netflix/security-bulletins/blob/master/advisories/third-party/2019-002.md. Netflix. Accessed directly.
- [S-18] CERT/CC VU#767506, MadeYouReset. https://kb.cert.org/vuls/id/767506. CERT/CC. Accessed directly.
- [S-19] CVE Record (cve.org), CVE Services API `https://cveawg.mitre.org/api/cve/<CVE-ID>`. All CVE numbers cited in this document were queried in the same format. MITRE/CVE Program.
- [S-20] gRPC keepalive.md. https://github.com/grpc/grpc/blob/master/doc/keepalive.md (fetched from raw.githubusercontent.com). gRPC Project.
- [S-21] gRPC PROTOCOL-HTTP2.md. https://github.com/grpc/grpc/blob/master/doc/PROTOCOL-HTTP2.md. gRPC Project.
- [S-22] gRPC channel_arg_names.h. https://github.com/grpc/grpc/blob/master/include/grpc/impl/channel_arg_names.h. gRPC Project.
- [S-23] gRPC compression.md. https://github.com/grpc/grpc/blob/master/doc/compression.md. gRPC Project.
- [S-24] 14 CWE definition pages. https://cwe.mitre.org/data/definitions/190.html etc. (191, 680, 789, 770, 400, 409, 444, 113, 130, 1284, 125, 787, 416). MITRE.
- [S-25] LZ4 lz4.h (dev branch, version 1.12.0). https://github.com/lz4/lz4/blob/dev/lib/lz4.h. LZ4 Project.
- [S-26] LZ4 Block format. https://github.com/lz4/lz4/blob/dev/doc/lz4_Block_format.md. LZ4 Project.
- [S-27] RFC 1951, DEFLATE. https://www.rfc-editor.org/rfc/rfc1951.html. IETF. (RFC 1950 was also searched, with no maximum compression ratio statement found.)
- [S-28] zlib Technical Details. https://zlib.net/zlib_tech.html. zlib Project. Accessed directly. Also fetched and searched zlib_how.html, zlib_faq.html, and manual.html from the same site.
