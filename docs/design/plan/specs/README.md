---
doc_id: "NET-GUID-056"
doc_title: "Standard Software Engineering Artifacts (`plan/specs/`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Standard Software Engineering Artifacts (`plan/specs/`)

> 2026-12-07. This is a consolidated suite of detailed specifications organizing the research (`research/`), cross-verification reviews (`reviews/`), and canonical planning documents (`plan/charter/`, `requirements/`, `architecture/`, `test/`, `security/`, `execution/`) into standard software engineering specification formats (PRD, SRS, SDS, Unit Test Plan, and Integration & Verification Plan).
> **Canonical Precedence Rule**: The documents in this directory are consolidated specifications for execution and review; the canonical sources for individual requirements, architecture decisions (ADRs), test pass criteria, and numeric figures are the respective source documents and the output of `tools/build_trace.py`. If any discrepancy arises, the canonical source takes precedence.

## Document Index and Reading Order

| Order | Document | Standard Classification | Key Contents | Canonical Source Documents |
|---:|---|---|---|---|
| 1 | [`prd.md`](prd.md) | **PRD** (Product Requirements Document) | Product background and goals, analysis of 4 downstream consumer groups, first-release (MVP) vs. post-decision-gate (`J-1`–`J-4`) vs. removed scope, release gates (`G-1`–`G-11`), open user decisions (`D1`–`D11`, `U-1`–`U-14`) | [`scope.md`](../charter/scope.md), [`r04-downstream-consumers.md`](../../research/r04-downstream-consumers.md), [`roadmap.md`](../execution/roadmap.md) |
| 2 | [`srs.md`](srs.md) | **SRS** (Software Requirements Specification) | Overview of 292 requirements across 12 areas (211 Mandatory / 76 Recommended / 5 Optional), external interfaces (OS, OpenSSL, ecosystem), functional/non-functional requirements, 79 assumptions (`ASM-*`), boundary items (`X-01`–`X-09`) | [`plan/requirements/`](../requirements/index.md), [`gap-analysis.md`](../requirements/gap-analysis.md) |
| 3 | [`sds.md`](sds.md) | **SDS** (Software Design Specification) | 4 build-target layout, core runtime architecture (`ADR-001`–`012`), TLS BIO pair and policy compiler (`ADR-020`–`022`, `027`), I/O-free protocol cores and control effectiveness (`ADR-023`–`026`), API compatibility and packaging (`ADR-040`–`050`), pre-verification items (`PV-01`–`52`) | [`plan/architecture/README.md`](../architecture/README.md), `adr/adr-*.md` (31 ADRs) |
| 4 | [`unit-test-plan.md`](unit-test-plan.md) | **Unit Test Plan** | Deterministic unit testing strategy, test doubles (`fake_clock`, `sim_backend`, `sys_api` injection), cases, pass criteria, and CI cells for all `TST-UNIT-01`–`26` items, adjacent deterministic layers (`CON`/`FLT`/`SIM`), mutation switches `S-1`–`S-19` | [`test-plan.md`](../test/test-plan.md), [`test-items.md`](../test/test-items.md) §§1–4 |
| 5 | [`integration-and-verification-plan.md`](integration-and-verification-plan.md) | **Integration, Security & Acceptance Test Plan** | Integration (`INT`), lifecycle (`LIFE`), fuzzing (`FUZ`), conformance (`CNF`), interoperability (`IOP`), performance (`PERF`), security (`SEC`), API/build (`API`/`BLD`), and audit checks (`CHK`), CI matrix (`K-01`–`K-22`), legacy defect regressions (`X-1`–`X-7`), phase exit criteria, and 5-stage consumer acceptance criteria | [`test-plan.md`](../test/test-plan.md), [`security-plan.md`](../security/security-plan.md), [`migration.md`](../execution/migration.md) |
