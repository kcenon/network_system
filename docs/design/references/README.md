---
doc_id: "NET-GUID-060"
doc_title: "Reference Materials (`references/`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Reference Materials (`references/`)

> 2026-12-07. A centralized evidence directory collecting **395 external standards and official documentation sources (415+ URLs)** cited across the `network_system` plan suite, **pinned commits for 15 baseline repositories**, and **3 raw web-fetch handback logs**.

---

## 1. Directory Structure

| Path | Contents | Volume / Status |
|---|---|---|
| [`baseline-repositories.md`](baseline-repositories.md) | Pinned commit SHAs and reproduction instructions for the provider (`network_system`), ecosystem (`thread_system`, `common_system`), and 12 downstream consumers | 15 baseline repositories (R1, R2, R3, R4 evidence) |
| [`sources-by-domain/r02-existing-system-sources.md`](sources-by-domain/r02-existing-system-sources.md) | R2 external sources for existing APIs, testing, and security | `S-01` ~ `S-03` (3 items, 3 URLs) |
| [`sources-by-domain/r05-os-io-sources.md`](sources-by-domain/r05-os-io-sources.md) | R5 OS asynchronous I/O APIs (Linux `epoll`/`io_uring`, macOS/BSD `kqueue`, Windows `IOCP`/Winsock) | `S-01` ~ `S-80` (80 items, 82 URLs) |
| [`sources-by-domain/r06-prior-art-sources.md`](sources-by-domain/r06-prior-art-sources.md) | R6 prior implementations (Boost.Asio, libuv, Tokio/mio, Netty, Envoy, nginx, curl, etc.) | `S-01` ~ `S-50` (50 items, 59 URLs) |
| [`sources-by-domain/r07-tls-openssl-sources.md`](sources-by-domain/r07-tls-openssl-sources.md) | R7 TLS and OpenSSL 3.5 / 4.0 / 4.1 integration (man pages, BIO pair, `SSL_shutdown`, keylog) | `S-01` ~ `S-106` (92 items, 90 URLs) |
| [`sources-by-domain/r08-protocols-rfcs-sources.md`](sources-by-domain/r08-protocols-rfcs-sources.md) | R8 protocol standards (RFC 9110, 9112, 9113, 6455, 9000, 7692, etc.) and attack surfaces | `S-01` ~ `S-28` (28 items, 28 URLs) |
| [`sources-by-domain/r09-testing-methods-sources.md`](sources-by-domain/r09-testing-methods-sources.md) | R9 asynchronous network testing techniques and tools (ASan/UBSan/TSan/MSan, libFuzzer, Autobahn, tlsfuzzer, etc.) | `S-01` ~ `S-86` (86 items, 89 URLs) |
| [`sources-by-domain/r10-secure-dev-sources.md`](sources-by-domain/r10-secure-dev-sources.md) | R10 secure development, supply chain, and compliance (CISA, SLSA, OpenSSF OSPS, FDA, IEC 62304, SBOM) | `S-01` ~ `S-56` (56 items, 64 URLs) |
| [`raw/`](raw/) | Raw web-fetch subagent report logs (`r08-webfetch-handbacks.md`, `r08-webfetch-handbacks-part2.md`, `r10-webfetch-handbacks.md`) | **Unverified raw data** — do not cite directly as evidence |

---

## 2. Evidence Tiers and Citation Rules

Evidence usage conventions follow [`meta/plan-conventions.md`](../meta/plan-conventions.md) Section 1 and [`meta/research-conventions.md`](../meta/research-conventions.md).

1. **First-Pass Cross-Verification Required**: Planning documents (`plan/`) may cite only **claim IDs (`Rn-Cxx`) from the "Facts" section** of research documents that have passed the first-pass cross-verification ([`reviews/v1-research/summary.md`](../reviews/v1-research/summary.md)).
2. **Source Tiers**:
   - **`[primary]`**: Standards (RFCs), official OS manuals (Linux man-pages, FreeBSD/Apple, Microsoft Learn), official OpenSSL documentation, and target repository source code.
   - **`[secondary]`**: Commentaries, blog posts, and secondary summaries — never used as sole evidence, and must be marked `[secondary]` when cited.
   - **`[unverified]`** and **`raw/`**: Not used as planning evidence. Any required premise must be registered as an assumption (`ASM-nn`) with a corresponding verification task (`WBS`).
3. **Namespace Caution**: `S-nn` source IDs are numbered independently starting from `S-01` in each research document (`R2`, `R5`–`R10`) ([`meta/namespaces.md`](../meta/namespaces.md) Table 2). Always include the document number when citing (e.g., `R7 S-106`).

---

## 3. External Binaries and Copies Excluded from This Repository

- **Reference repository source clones**: Excluded due to size and volatile temporary paths (`/private/tmp/...`). Reproduce them using the commit SHAs in [`baseline-repositories.md`](baseline-repositories.md).
- **Plain-text RFC copies**: Plain-text RFC copies used for `tools/check_quotes.py` verification are excluded. Each standard's URL is listed in [`r08-protocols-rfcs-sources.md`](sources-by-domain/r08-protocols-rfcs-sources.md).
