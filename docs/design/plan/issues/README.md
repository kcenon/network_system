---
doc_id: "NET-GUID-082"
doc_title: "Detailed Development Issue Backlog (`docs/design/plan/issues/`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Detailed Development Issue Backlog (`docs/design/plan/issues/`)

> **Auto-generated**: `python3 -I tools/build_issues.py`  
> **Canonical Sources**: [`wbs.md`](../execution/wbs.md) (220 tasks), [`test-items.md`](../test/test-items.md) (229 test items), [`test-plan.md`](../test/test-plan.md) (CI matrix `K-01`~`K-22` and §14 extended testing), [`traceability.md`](../execution/traceability.md).

## 1. Issue-to-Test Linkage Statistics

| Metric | Value |
|---|---:|
| Total detailed development issues (`ISS-001` ~ `ISS-220`) | **220** (1:1 mapping to 220 WBS tasks) |
| Issues linked to tests (coverage rate) | **220 (100.0%)** — 0 unlinked |
| └ Direct linkage (`TST-*` explicitly named in WBS) | 94 |
| └ Requirement/control transitive linkage (`REQ-*`/`SC-*` → `TST-*`) | 27 |
| └ Predecessor/phase gate linkage (decision/PV/process task → gate `TST-*`) | 99 |
| Unique test items linked to issues | **229 / 229** |

## 2. Issue List by Epic

| Epic | Document | Issue Range | Count |
|---|---|---|---:|
| Epic 0 (Phase 0: Prep & Pre-Verification) | [`epic-00-prep-and-pv.md`](epic-00-prep-and-pv.md) | `ISS-001` ~ `ISS-103` | 103 |
| Epic 1 (Phase 1: Runtime Core) | [`epic-01-runtime-core.md`](epic-01-runtime-core.md) | `ISS-104` ~ `ISS-126` | 23 |
| Epic 2 (Phase 2: TLS) | [`epic-02-tls-layer.md`](epic-02-tls-layer.md) | `ISS-127` ~ `ISS-135` | 9 |
| Epic 3 (Phase 3: Protocols) | [`epic-03-protocol-cores.md`](epic-03-protocol-cores.md) | `ISS-136` ~ `ISS-147` | 12 |
| Epic 4 (Phase 4: Compatibility & Public API) | [`epic-04-api-compat.md`](epic-04-api-compat.md) | `ISS-148` ~ `ISS-162` | 15 |
| Epic 5 (Phase 5: Release Readiness) | [`epic-05-release-readiness.md`](epic-05-release-readiness.md) | `ISS-163` ~ `ISS-187` | 25 |
| Epic 6 (Phase 6: Migration) | [`epic-06-migration.md`](epic-06-migration.md) | `ISS-188` ~ `ISS-204` | 17 |
| Epic J (Phase J1~J4: Post-Decision-Point) | [`epic-j-deferred-protocols.md`](epic-j-deferred-protocols.md) | `ISS-205` ~ `ISS-220` | 16 |

## 3. Issue-to-Test Linkage Rules

1. **1:1 WBS Mapping**: Every development issue (`ISS-001`~`ISS-220`) maps 1:1 to a single `WBS-*` task in canonical `wbs.md`, and predecessor tasks are cross-linked by `ISS-nnn`.
2. **Three-Tier Automatic Test Binding**:
   - **Direct Tests**: `TST-*` items explicitly referenced in the WBS Definition of Done or Related IDs.
   - **Requirement/Control Linked Tests**: All `TST-*` items in `test-items.md` that verify the `REQ-*` or `SC-*` IDs covered by the issue.
   - **Predecessor/Phase Gate Tests**: Downstream gate tests (`TST-*`) that verify the outcome of pre-implementation tasks such as Phase 0 decisions, research, or PVs.
3. **CI Cells and Extended Testing Tags**: Each issue lists the `test-plan.md` §4.2 CI cells (`K-01`~`K-22`) where its linked tests run and applicable §14 extended testing techniques (differential, property-based, network degradation, automated mutation, concurrency model checking, etc.).
4. **Regeneration**: Whenever `wbs.md` or `test-items.md` changes, re-run `python3 -I tools/build_issues.py` to synchronize all epic documents.
