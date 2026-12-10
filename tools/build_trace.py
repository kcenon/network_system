#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Traceability matrix generator for the network_system plan bundle.

Usage: python3 -I tools/build_trace.py            (from the plan root)
       python3 -I /abs/path/tools/build_trace.py  (from anywhere)
Output: overwrites docs/design/plan/execution/traceability.md (Table 1 Requirements,
Table 2 Security Controls, Table 3 Pre-Verification & Assumptions,
Table 4 Effort by Phase, Table 5 Critical Path). Warnings are emitted to stderr
and appended to the end of the output document.
Uses only the Python standard library. Does not modify input documents.

Inputs and parsing rules:
  1. Requirements & levels: docs/design/plan/requirements/index.md §6 index tables
     ("| `REQ-..` | Level | Requirement (...) | Level Condition |").
     Assumptions: "### Assumptions" table in the same section.
  2. Requirement -> Decision:
     (Sat)  Requirement rows in an ADR "## Satisfied Requirements and Remaining Tensions"
            table whose judgment cell starts with "Satisfied".
     (Tens) Requirement rows in the same table whose judgment does not start with
            "Satisfied" or "N/A" (Tension, Deferred, Partial, etc.).
     (N/A)  Requirement rows in the same table whose judgment starts with "N/A".
            Counted as a decision because the ADR explicitly addressed the requirement.
     (Asgn) ADR listed in the Decision column of a single-requirement row in a design
            document requirement trace section (runtime-architecture.md §11,
            tls-and-protocols.md §13, api-compatibility.md §20). If no ADR is listed
            and only "§n.n" appears, that section is recorded as the decision location.
     (Rng)  Decision column of a range row grouping multiple requirements in the same
            sections. Counted separately because it cannot be verified that the same
            decision applies equally to every requirement in the range.
     Any row containing "Out of Scope" in any cell is NOT counted as a decision (V2-C-02).
     (Mention) Requirement ID appearing only in other sections of an ADR body. Not counted
            as a decision; listed only in the Mentions-only reference column.
     Decision Kind (one per mandatory requirement, precedence order; Decision J10, V2-C-03):
       Satisfied = has (Sat).
       Process Requirement = requirement block in docs/design/plan/requirements has attribute
         bullet "- Kind: Process Requirement" (Decision J12, Convention §7 exception).
         Takes precedence right after Satisfied.
       Deferred = ADR judgment cell or single-requirement design row mentions a decision
         point (J-n, Decision Point, Pre-Decision, Deferred) or all linked test items
         are Deferred.
       Assigned = has (Asgn) or a section reference from a single-requirement row.
       Range/Tension/N/A Only = has only (Rng), (Tens), or (N/A).
       Out of Scope Only = has only "Out of Scope" rows.
       Empty = nothing.
     Decision gap (loose) = Empty and Out of Scope Only.
     Decision gap (strict) = anything other than Satisfied, Process Requirement,
       Deferred, or Assigned.
  3. Requirement -> Test: "Target REQ" column in docs/design/plan/test/test-items.md tables.
     Appends (Audit) if State starts with "Audit", or (Deferred) if "Deferred".
     Audit and Deferred items still count as linked tests (per Test Plan §2.3, §2.4).
     Summary counts Enabled, Audit Only, Deferred Only, Deferred/Audit Only, and Empty.
     Not-run tests: warns if an Enabled test item does not appear (either individually
     or via its whole layer) in any "Layers Run" cell of the test-plan.md §4.2 CI matrix
     (V2-C-01). Cells naming a layer (e.g. "INT (excluding T items)", "UNIT core items")
     are treated as covering the whole layer, making this check intentionally permissive.
  4. Requirement -> Task: "Related IDs" column in docs/design/plan/execution/wbs.md tables.
     IDs appearing in other columns are not counted.
     Cycle detection: reads WBS IDs from both "Predecessors" and "Details" columns as
     dependencies (Decision J10, V2-E-01). PV IDs in Details are mapped to the task that
     owns that PV (task name starting with "PV-nn"). Forward references written as
     "(Follow-up WBS-x)" inside Details are excluded from dependencies.
     No-successor tasks: lists tasks that do not appear in any task's Predecessors (V2-E-06).
  5. Control -> Requirement: all REQ IDs across rows of control tables in
     docs/design/plan/security/security-plan.md §2 that have a "TH" column header.
     Control -> Test: union of the §2 machine-readable table ("Tests/Checks" column) and
     test-items.md ("Control" column).
  6. Pre-Verification -> Decision: "Target Decision" (or "ADR") column in design document
     PV tables (runtime-architecture.md §13, tls-and-protocols.md §12,
     api-compatibility.md §18), cross-checked against PV IDs in ADR "## Pre-Verification"
     sections. Mismatches are reported.
  7. Assumption -> Verification Task: ASM IDs in wbs.md "Related IDs" column. ASM IDs
     appearing in design document PV tables are listed for reference.

ID expansion rules: shorthand numbers after an ID (`REQ-IO-02`, `03`), ranges
(`REQ-TLS-01`~`07`, `SC-01`~`SC-28`), and prefix-omitted lists (`ADR-001, 002`) are
expanded using the preceding ID prefix. Numbers immediately followed by letters or unit
characters are not treated as IDs.
"""
import collections
import hashlib
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
P = lambda *a: os.path.join(ROOT, *a)
REQ_INDEX = P('docs', 'design', 'plan', 'requirements', 'index.md')
ADR_DIR = P('docs', 'design', 'plan', 'architecture', 'adr')
ARCH = P('docs', 'design', 'plan', 'architecture', 'runtime-architecture.md')
TLSD = P('docs', 'design', 'plan', 'architecture', 'tls-and-protocols.md')
APID = P('docs', 'design', 'plan', 'architecture', 'api-compatibility.md')
TESTS = P('docs', 'design', 'plan', 'test', 'test-items.md')
TPLAN = P('docs', 'design', 'plan', 'test', 'test-plan.md')
SECP = P('docs', 'design', 'plan', 'security', 'security-plan.md')
WBS = P('docs', 'design', 'plan', 'execution', 'wbs.md')
RISKS = P('docs', 'design', 'plan', 'execution', 'risks.md')
ROADMAP = P('docs', 'design', 'plan', 'execution', 'roadmap.md')
ISS_DIR = P('docs', 'design', 'plan', 'issues')
OUT = P('docs', 'design', 'plan', 'execution', 'traceability.md')

WARN = []
NOTE = []  # Rows without REQ IDs in ADR requirement tables (non-REQ criteria like perf/ops/consumers); informational only


def warn(src, line, msg):
    WARN.append((os.path.relpath(src, ROOT), line, msg))


# ---------------------------------------------------------------- ID expansion
ID_RE = re.compile(r'(?P<pfx>REQ-[A-Z]+-|TST-[A-Z]+-|SC-|PV-|ASM-|ADR-|RISK-|WBS-(?:\d+|J\d)\.)(?P<num>\d+)')
CONT_RE = re.compile(
    r'`?\s*(?P<sep>~|,|·)\s*`?(?P<pfx2>REQ-[A-Z]+-|TST-[A-Z]+-|SC-|PV-|ASM-|ADR-|RISK-)?(?P<num2>\d+)`?'
    r'(?![\dA-Za-z%.\-])')
WIDTH = {'ADR-': 3}


def norm(pfx, num):
    if pfx.startswith('WBS-'):
        return pfx + str(int(num))
    w = WIDTH.get(pfx, 2)
    return pfx + str(int(num)).zfill(w)


def ids(text, kinds=None):
    """Extract unique IDs from text in order. kinds is a tuple of allowed prefixes."""
    out = []
    seen = set()

    def add(x):
        if kinds and not x.startswith(kinds):
            return
        if x not in seen:
            seen.add(x)
            out.append(x)

    for m in ID_RE.finditer(text):
        pfx, num = m.group('pfx'), int(m.group('num'))
        add(norm(pfx, num))
        pos = m.end()
        last = num
        while True:
            c = CONT_RE.match(text, pos)
            if not c:
                break
            p2 = c.group('pfx2') or pfx
            n2 = int(c.group('num2'))
            if p2 != pfx:
                break  # Different prefix will be matched by the outer loop
            if c.group('sep') == '~' and n2 > last and n2 - last < 200:
                for k in range(last + 1, n2 + 1):
                    add(norm(pfx, k))
            else:
                add(norm(pfx, n2))
            last = n2
            pos = c.end()
    return out


def sort_key(x):
    m = re.match(r'([A-Z]+-(?:[A-Z]+-)?|WBS-[0-9J]+\.)(\d+)$', x)
    if not m:
        return (x, 0)
    pfx = m.group(1)
    if pfx.startswith('WBS-'):
        ph = pfx[4:-1]
        phk = (1, int(ph[1:])) if ph.startswith('J') else (0, int(ph))
        return ('WBS', phk, int(m.group(2)))
    return (pfx, int(m.group(2)))


def ssorted(xs):
    return sorted(set(xs), key=sort_key)


# ---------------------------------------------------------------- Markdown tables
def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read().split('\n')


def split_row(line):
    s = line.strip()
    if not s.startswith('|'):
        return None
    s = s.replace('\\|', '\x00')
    s = s[1:]
    if s.endswith('|'):
        s = s[:-1]
    return [c.replace('\x00', '|').strip() for c in s.split('|')]


def is_sep(cells):
    return cells is not None and all(re.fullmatch(r':?-{2,}:?', c or '---') for c in cells)


def section(lines, head_re):
    """Return (start_line_idx, lines) from the heading matching head_re until the next heading of same or higher level."""
    start = None
    level = None
    for i, l in enumerate(lines):
        m = re.match(r'^(#+)\s', l)
        if start is None:
            if m and re.search(head_re, l):
                start, level = i, len(m.group(1))
            continue
        if m and len(m.group(1)) <= level:
            return start, lines[start:i]
    if start is None:
        return None, []
    return start, lines[start:]


def tables(lines, base=0):
    """Yield (header_cells, row_cells, 1_based_line_number) for every Markdown table row."""
    i = 0
    n = len(lines)
    while i < n:
        h = split_row(lines[i])
        if h is not None and i + 1 < n and is_sep(split_row(lines[i + 1])):
            j = i + 2
            while j < n and split_row(lines[j]) is not None:
                yield h, split_row(lines[j]), base + j + 1
                j += 1
            i = j
        else:
            i += 1


def col(header, *names):
    for k, h in enumerate(header):
        for nm in names:
            if nm in h:
                return k
    return None


# ---------------------------------------------------------------- 1. Requirements & Assumptions
def load_requirements():
    lines = read(REQ_INDEX)
    st, sec = section(lines, r'^## 6\.')
    reqs = collections.OrderedDict()
    asms = collections.OrderedDict()
    if st is None:
        warn(REQ_INDEX, 0, 'Section 6 (Index) not found')
        return reqs, asms
    for h, r, ln in tables(sec, st):
        first = r[0] if r else ''
        if 'ID' in h[0] and col(h, 'Level') is not None:
            got = ids(first, ('REQ-',))
            if len(got) != 1:
                warn(REQ_INDEX, ln, 'Failed to parse requirement row: ' + first[:60])
                continue
            reqs[got[0]] = dict(level=r[1] if len(r) > 1 else '', text=r[2] if len(r) > 2 else '',
                                cond=r[3] if len(r) > 3 else '')
        elif 'ID' in h[0] and col(h, 'Assumption') is not None:
            got = ids(first, ('ASM-',))
            if len(got) != 1:
                warn(REQ_INDEX, ln, 'Failed to parse assumption row: ' + first[:60])
                continue
            asms[got[0]] = dict(text=r[1] if len(r) > 1 else '', doc=r[2] if len(r) > 2 else '')
    return reqs, asms


def load_procedural():
    # Decision J12: attribute line "- Kind: Process Requirement" inside a requirement block (**REQ-...**)
    out = set()
    d = P('docs', 'design', 'plan', 'requirements')
    for fn in sorted(os.listdir(d)):
        if not fn.endswith('.md') or fn in (os.path.basename(REQ_INDEX), 'gap-analysis.md'):
            continue
        cur = None
        for ln in read(os.path.join(d, fn)):
            m = re.match(r'\*\*(REQ-[A-Z]+-\d+)\*\*', ln)
            if m:
                cur = m.group(1)
            elif ln.startswith('#') or not ln.strip():
                pass
            elif cur and re.match(r'-\s*Kind:\s*Process Requirement', ln):
                out.add(cur)
    return out


# ---------------------------------------------------------------- 2. ADRs
def load_adrs():
    adrs = collections.OrderedDict()
    dec = collections.defaultdict(lambda: collections.defaultdict(set))  # req -> kind -> {ADR}
    deferred = collections.defaultdict(set)  # req -> {ADR}: judgment cell defers to a decision point
    mention = collections.defaultdict(set)
    adr2pv = collections.defaultdict(set)
    for fn in sorted(os.listdir(ADR_DIR)):
        if not fn.endswith('.md'):
            continue
        path = os.path.join(ADR_DIR, fn)
        m = re.match(r'(adr-\d{3})', fn, re.I)
        if not m:
            warn(path, 0, 'Could not extract ADR number from filename')
            continue
        a = m.group(1).upper()
        lines = read(path)
        title = lines[0].lstrip('# ').strip() if lines else ''
        status = ''
        for l in lines[:12]:
            if l.strip().startswith('- Status'):
                status = l.split(':', 1)[-1].strip()
                break
        adrs[a] = dict(title=title, status=status, file=fn)
        st, sec = section(lines, r'^## Satisfied Requirements')
        in_table = set()
        if st is None:
            warn(path, 0, 'Missing "## Satisfied Requirements" section')
        for h, r, ln in tables(sec, st or 0):
            if len(r) < 2:
                continue
            rq = ids(r[0], ('REQ-',))
            if not rq:
                NOTE.append((os.path.relpath(path, ROOT), ln, r[0][:50]))
                continue
            v = r[1].lstrip('*').strip()
            kind = 'Sat' if v.startswith('Satisfied') else ('N/A' if v.startswith('N/A') else 'Tens')
            for q in rq:
                dec[q][kind].add(a)
                in_table.add(q)
                if kind != 'Sat' and DEFER_RE.search(v):
                    deferred[q].add(a)
        st2, pvsec = section(lines, r'^## Pre-Verification')
        for l in pvsec:
            for pv in ids(l, ('PV-',)):
                adr2pv[a].add(pv)
        body = '\n'.join(l for l in lines if True)
        for q in ids(body, ('REQ-',)):
            if q not in in_table:
                mention[q].add(a)
    return adrs, dec, mention, adr2pv, deferred


DEFER_RE = re.compile(r'J-\d|Decision Point|Pre-Decision|Deferred|Defer', re.IGNORECASE)


# ---------------------------------------------------------------- 2b. Design document trace tables
def design_mentions():
    out = collections.defaultdict(set)
    for path, short in ((ARCH, 'runtime-architecture.md'), (TLSD, 'tls-and-protocols.md'), (APID, 'api-compatibility.md')):
        for i, l in enumerate(read(path), 1):
            for q in ids(l, ('REQ-',)):
                out[q].add('%s:%d' % (short, i))
    return out


def load_design_trace(dec):
    specs = [(ARCH, r'^## 11\.', ('Decision',), 'runtime-architecture.md'),
             (TLSD, r'^## 13\.', ('Decision',), 'tls-and-protocols.md'),
             (APID, r'^## 20\.', ('Decision', 'Design Location'), 'api-compatibility.md')]
    places = collections.defaultdict(set)    # section locations for single-requirement rows
    places_r = collections.defaultdict(set)  # section locations for range rows
    outscope = collections.defaultdict(set)
    ddefer = collections.defaultdict(set)    # single-requirement rows deferred to a decision point
    for path, head, names, short in specs:
        lines = read(path)
        st, sec = section(lines, head)
        if st is None:
            warn(path, 0, 'Requirement trace section not found: ' + head)
            continue
        for h, r, ln in tables(sec, st):
            k = col(h, *names)
            if k is None or k >= len(r):
                continue
            rq = ids(r[0], ('REQ-',))
            if not rq:
                if not r[0].startswith(('X-', '`X-')):
                    warn(path, ln, 'No requirement ID found in trace table row: ' + r[0][:50])
                continue
            cell = r[k]
            if any('out of scope' in c.lower() for c in r):
                for q in rq:
                    outscope[q].add('%s:%d' % (short, ln))
                continue
            ad = ids(cell, ('ADR-',))
            # Prefix-omitted numbers like "ADR-001, 002" are expanded by ids()
            single = len(rq) == 1
            pl = places if single else places_r
            if single and DEFER_RE.search(' '.join(r[1:])):
                ddefer[rq[0]].add('%s:%d' % (short, ln))
            for q in rq:
                for a in ad:
                    dec[q]['Asgn' if single else 'Rng'].add(a)
                if not ad:
                    secm = re.findall(r'(§\d+(?:\.\d+)?)', cell)
                    if secm:
                        for s in secm:
                            pl[q].add(short + ' ' + s)
                    elif cell.strip() and cell.strip() not in ('None', '-'):
                        pl[q].add(short + ': ' + cell[:30])
    return places, places_r, outscope, ddefer


# ---------------------------------------------------------------- 2c. Pre-Verification tables
def load_pv_tables():
    specs = [(ARCH, r'^## 13\.', 'runtime-architecture.md §13'),
             (TLSD, r'^## 12\.', 'tls-and-protocols.md §12'),
             (APID, r'^## 18\.', 'api-compatibility.md §18')]
    pv = collections.OrderedDict()
    for path, head, short in specs:
        lines = read(path)
        st, sec = section(lines, head)
        if st is None:
            warn(path, 0, 'Pre-Verification section not found: ' + head)
            continue
        for h, r, ln in tables(sec, st):
            got = ids(r[0], ('PV-',))
            if len(got) != 1:
                warn(path, ln, 'Failed to parse Pre-Verification row: ' + r[0][:40])
                continue
            p = got[0]
            k = col(h, 'Target Decision')
            if k is not None and k < len(r):
                ad = set(ids(r[k], ('ADR-',)))
            else:
                k = col(h, 'ADR')
                cell = r[k] if k is not None and k < len(r) else ''
                ad = set('ADR-' + x.zfill(3) for x in re.findall(r'\b(\d{3})\b', cell))
                ad |= set(ids(cell, ('ADR-',)))
            asm = set(ids(' '.join(r), ('ASM-',)))
            if p in pv:
                warn(path, ln, p + ' appears in multiple PV tables')
                pv[p]['adr'] |= ad
                pv[p]['asm'] |= asm
            else:
                pv[p] = dict(src=short, adr=ad, asm=asm)
    return pv


# ---------------------------------------------------------------- 3. Test items
def load_tests():
    lines = read(TESTS)
    req2t = collections.defaultdict(list)
    sc2t = collections.defaultdict(set)
    items = collections.OrderedDict()
    for h, r, ln in tables(lines):
        kq = col(h, 'Target REQ')
        if kq is None:
            continue
        ks, kst = col(h, 'Control'), col(h, 'State')
        got = ids(r[0], ('TST-',))
        if len(got) != 1:
            warn(TESTS, ln, 'Failed to parse test item row: ' + r[0][:40])
            continue
        t = got[0]
        st = r[kst] if kst is not None and kst < len(r) else ''
        tag = '' if st.startswith('Enabled') else ('Audit' if st.startswith('Audit') else ('Deferred' if st.startswith('Deferred') else '?'))
        if tag == '?':
            warn(TESTS, ln, t + ' unrecognized State cell: ' + st[:20])
        items[t] = tag
        rq = ids(r[kq], ('REQ-',)) if kq < len(r) else []
        if not rq and 'No mandatory target REQ' not in r[kq] and 'None' not in r[kq]:
            warn(TESTS, ln, t + ' Target REQ cell is empty (item with no target requirement)')
        for q in rq:
            req2t[q].append(t)
        if ks is not None and ks < len(r):
            for s in ids(r[ks], ('SC-',)):
                sc2t[s].add(t)
    return items, req2t, sc2t


TCATS = ('UNIT', 'CON', 'FLT', 'SIM', 'INT', 'LIFE', 'SEC', 'API', 'BLD', 'FUZ', 'CNF', 'IOP', 'PERF', 'CHK', 'HLD')
TCAT_RE = re.compile(r'(?<![A-Z\-])(%s)(?![A-Za-z])' % '|'.join(TCATS))


def load_matrix():
    """Return (whole_layers, named_items) from the 'Layers Run' column of test-plan.md §4.2."""
    whole, named = set(), set()
    if not os.path.exists(TPLAN):
        warn(TPLAN, 0, 'test-plan.md not found')
        return None
    lines = read(TPLAN)
    st, sec = section(lines, r'^### 4\.2')
    if st is None:
        warn(TPLAN, 0, 'Section 4.2 (CI Matrix) not found')
        return None
    rows = 0
    for h, r, ln in tables(sec, st):
        k = col(h, 'Layers Run')
        if k is None or k >= len(r):
            continue
        rows += 1
        cell = r[k]
        for m in TCAT_RE.finditer(cell):
            if not cell[m.end():m.end() + 1] == '-':
                whole.add(m.group(1))
        conv = re.sub(r'(?<![A-Z\-])(%s)-(?=\d)' % '|'.join(TCATS), r'TST-\1-', cell)
        named |= set(ids(conv, ('TST-',)))
    if not rows:
        warn(TPLAN, st + 1, 'No table with "Layers Run" column found in §4.2')
        return None
    return whole, named


# ---------------------------------------------------------------- 5. Security Controls
def load_controls(sc2t):
    lines = read(SECP)
    st, sec = section(lines, r'^## 2\.')
    scs = collections.OrderedDict()
    if st is None:
        warn(SECP, 0, 'Section 2 not found')
        return scs
    for h, r, ln in tables(sec, st):
        if not h or h[0] != 'SC':
            continue
        got = ids(r[0], ('SC-',))
        if len(got) != 1:
            warn(SECP, ln, 'Failed to parse control row: ' + r[0][:40])
            continue
        s = got[0]
        if 'TH' in h:
            req = ids(' '.join(r[1:]), ('REQ-',))
            # §2.1 / §2.1a limit tables have a header like "Limit (`REQ-SEC-04` row)"; each row maps to REQ-SEC-04.
            req += ids(' '.join(x for x in h if 'Limit' in x), ('REQ-',))
            name = r[1][:40]
            scs.setdefault(s, dict(req=set(), name=name))['req'] |= set(req)
        kt = col(h, 'Tests/Checks')
        if kt is not None and kt < len(r):
            for t in ids(r[kt], ('TST-',)):
                sc2t[s].add(t)
    return scs


# ---------------------------------------------------------------- 4. WBS Tasks
EFF_RE = re.compile(r'(\d+(?:\.\d+)?)\s*(?:[~–-]\s*(\d+(?:\.\d+)?))?')


def load_wbs():
    if not os.path.exists(WBS):
        warn(WBS, 0, 'wbs.md not found')
        return collections.OrderedDict()
    lines = read(WBS)
    out = collections.OrderedDict()
    for h, r, ln in tables(lines):
        kr = col(h, 'Related IDs')
        if kr is None:
            continue
        got = ids(r[0], ('WBS-',))
        if len(got) != 1:
            warn(WBS, ln, 'Failed to parse WBS task row: ' + r[0][:40])
            continue
        w = got[0]
        ke, kb, kn, kp = col(h, 'Effort'), col(h, 'Basis'), col(h, 'New'), col(h, 'Predecessors')
        kc = col(h, 'Details')
        ctext = r[kc] if kc is not None and kc < len(r) else ''
        ctext = re.sub(r'\(Follow-up[^)]*\)', '', ctext)  # IDs inside "(Follow-up WBS-x)" are not dependencies
        eff = r[ke] if ke is not None and ke < len(r) else ''
        m = EFF_RE.search(eff)
        lo = hi = None
        if m:
            lo = float(m.group(1))
            hi = float(m.group(2)) if m.group(2) else lo
        else:
            warn(WBS, ln, w + ' failed to parse Effort cell: ' + eff[:20])
        basis = r[kb] if kb is not None and kb < len(r) else ''
        if w in out:
            warn(WBS, ln, w + ' appears more than once')
        out[w] = dict(rel=set(ids(r[kr])), lo=lo, hi=hi, prov=('No basis' in basis),
                      new=(r[kn].startswith('New') if kn is not None and kn < len(r) else False),
                      pre=set(ids(r[kp], ('WBS-',))) if kp is not None and kp < len(r) else set(),
                      cond=set(ids(ctext, ('WBS-',))) - {w},
                      cpv=set(ids(ctext, ('PV-',))),
                      condl=(r[kp].startswith('Conditional') if kp is not None and kp < len(r) else False),
                      name=r[1] if len(r) > 1 else '', line=ln)
    return out


def cycles(wbs, use_cond):
    """Find strongly connected components of size >= 2 (Tarjan) over Predecessors (and Details IDs if use_cond)."""
    idx, low, onst, st, out = {}, {}, set(), [], []
    cnt = [0]

    def edges(n):
        e = set(wbs[n]['pre'])
        if use_cond:
            e |= wbs[n]['cond']
        return sorted(x for x in e if x in wbs)

    sys.setrecursionlimit(10000)

    def visit(v):
        idx[v] = low[v] = cnt[0]
        cnt[0] += 1
        st.append(v)
        onst.add(v)
        for w in edges(v):
            if w not in idx:
                visit(w)
                low[v] = min(low[v], low[w])
            elif w in onst:
                low[v] = min(low[v], idx[w])
        if low[v] == idx[v]:
            comp = []
            while True:
                w = st.pop()
                onst.discard(w)
                comp.append(w)
                if w == v:
                    break
            if len(comp) > 1:
                out.append(ssorted(comp))
    for n in wbs:
        if n not in idx:
            visit(n)
    return out


def critical_path(wbs, key):
    """Longest effort chain (key: lo or hi) following Predecessors. Warns and returns None on cycle."""
    memo = {}
    onstack = set()

    def L(n):
        if n in memo:
            return memo[n]
        if n in onstack:
            raise ValueError(n)
        onstack.add(n)
        best = (0.0, ())
        for p in sorted(wbs[n]['pre']):
            if p in wbs:
                v = L(p)
                if v[0] > best[0]:
                    best = v
        onstack.discard(n)
        memo[n] = (best[0] + (wbs[n][key] or 0), best[1] + (n,))
        return memo[n]

    try:
        for n in wbs:
            L(n)
    except ValueError as e:
        warn(WBS, 0, 'Cycle detected in Predecessors: %s' % e)
        return None, memo
    if not memo:
        return None, memo
    # Select endpoint excluding conditional tasks (Predecessors starting with "Conditional") and post-decision phases (J)
    cand = [n for n in memo if not wbs[n].get('condl') and not phase_of(n).startswith('J')] or list(memo)
    end = max(cand, key=lambda n: memo[n][0])
    return memo[end], memo


def phase_of(w):
    return w[4:].split('.')[0]


def load_issues():
    """Read ISS-nnn <-> WBS and linked TST-* IDs from docs/design/plan/issues/epic-*.md."""
    issues = collections.OrderedDict()
    if not os.path.isdir(ISS_DIR):
        return issues
    for fn in sorted(os.listdir(ISS_DIR)):
        if not (fn.startswith('epic-') and fn.endswith('.md')):
            continue
        path = os.path.join(ISS_DIR, fn)
        cur = None
        for ln in read(path):
            m = re.match(r'^####\s+(ISS-\d{3})\s+\(`(WBS-(?:\d+|J\d)\.\d+)`\)', ln)
            if m:
                cur = m.group(1)
                issues[cur] = dict(wbs=m.group(2), tests=set(), file=fn)
            elif cur and re.match(r'^-\s+\*\*(?:Direct Tests|Requirement/Control Linked Tests|Predecessor/Phase Gate Tests)\*\*:', ln):
                issues[cur]['tests'] |= set(ids(ln, ('TST-',)))
    return issues


# ---------------------------------------------------------------- Output helpers
def md(cells):
    return '| ' + ' | '.join(c if c else ' ' for c in cells) + ' |'


def join(xs, n=None):
    xs = list(xs)
    if n and len(xs) > n:
        return ', '.join(xs[:n]) + ' (+%d more)' % (len(xs) - n)
    return ', '.join(xs)


def digest(path):
    if not os.path.exists(path):
        return 'Missing'
    with open(path, 'rb') as f:
        b = f.read()
    return '%d lines, sha256 %s' % (b.count(b'\n'), hashlib.sha256(b).hexdigest()[:12])


def main():
    reqs, asms = load_requirements()
    proc = load_procedural()
    adrs, dec, mention, adr2pv, adefer = load_adrs()
    places, places_r, outscope, ddefer = load_design_trace(dec)
    pvt = load_pv_tables()
    dmention = design_mentions()
    items, req2t, sc2t = load_tests()
    mx = load_matrix()
    not_run = []
    if mx is not None:
        whole, named = mx
        for t, tag in items.items():
            cat = t.split('-')[1]
            if tag == '' and cat not in whole and t not in named:
                not_run.append(t)
                warn(TPLAN, 0, 'Not-run test: %s is Enabled but absent from every cell in the §4.2 CI matrix' % t)
    scs = load_controls(sc2t)
    wbs = load_wbs()
    issues = load_issues()
    iss_wbs_set = set(d['wbs'] for d in issues.values())
    wbs_no_iss = [w for w in wbs if w not in iss_wbs_set]
    iss_no_wbs = [i for i, d in issues.items() if d['wbs'] not in wbs]
    iss_no_tst = [i for i, d in issues.items() if not (d['tests'] & set(items))]
    iss_cov_tst = set()
    for d in issues.values():
        iss_cov_tst |= (d['tests'] & set(items))
    for w in wbs_no_iss:
        warn(WBS, 0, 'WBS without matching issue: %s' % w)
    for i in iss_no_wbs:
        warn(ISS_DIR, 0, 'Issue references unknown WBS: %s' % i)
    for i in iss_no_tst:
        warn(ISS_DIR, 0, 'Issue has no linked test: %s' % i)
    # Map PV IDs in Details to their owning task (task name starting with "PV-nn") to detect hidden cycles (V2-E-01)
    pv_owner = {}
    for w, d in wbs.items():
        m = re.match(r'(PV-\d+) ', d['name'])
        if m:
            pv_owner[norm('PV-', int(m.group(1)[3:]))] = w
    for w, d in wbs.items():
        d['cond'] |= set(pv_owner[p] for p in d['cpv'] if p in pv_owner and pv_owner[p] != w)
    cyc_pre = cycles(wbs, False)
    cyc_all = cycles(wbs, True)
    for c in cyc_all:
        if c not in cyc_pre:
            warn(WBS, 0, 'Cycle when including WBS IDs in Details as dependencies: ' + ', '.join(c))
    succ = collections.defaultdict(set)
    for w, d in wbs.items():
        for p in d['pre']:
            succ[p].add(w)
    no_succ = [w for w in wbs if not succ.get(w)]

    rel = collections.defaultdict(set)  # ID -> {WBS}
    for w, d in wbs.items():
        for x in d['rel']:
            rel[x].add(w)
        for p in d['pre']:
            if p not in wbs:
                warn(WBS, d['line'], '%s predecessor %s not found in WBS table' % (w, p))
        for x in d['rel']:
            if x.startswith('REQ-') and x not in reqs:
                warn(WBS, d['line'], '%s related requirement %s not found in index' % (w, x))
            if x.startswith('ASM-') and x not in asms:
                warn(WBS, d['line'], '%s related assumption %s not found in index' % (w, x))
            if x.startswith('PV-') and x not in pvt:
                warn(WBS, d['line'], '%s related pre-verification %s not found in design doc tables' % (w, x))
            if x.startswith('SC-') and x not in scs:
                warn(WBS, d['line'], '%s related control %s not found in security plan' % (w, x))
            if x.startswith('TST-') and x not in items:
                warn(WBS, d['line'], '%s related test %s not found in test items table' % (w, x))
            if x.startswith('ADR-') and x not in adrs:
                warn(WBS, d['line'], '%s related decision %s not found in ADR files' % (w, x))

    # Verify WBS references in risks.md and roadmap.md
    risk_ids = set()
    for path in (RISKS, ROADMAP):
        if not os.path.exists(path):
            continue
        for i, l in enumerate(read(path), 1):
            for x in ids(l, ('WBS-', 'RISK-')):
                if x.startswith('WBS-') and wbs and x not in wbs:
                    warn(path, i, '%s not found in WBS table' % x)
            if path == RISKS:
                c = split_row(l)
                if c and re.fullmatch(r'RISK-\d+', c[0].strip('`')):
                    risk_ids.add(c[0].strip('`'))
    for w, d in wbs.items():
        for x in d['rel']:
            if x.startswith('RISK-') and risk_ids and x not in risk_ids:
                warn(WBS, d['line'], '%s related risk %s not found in risk register' % (w, x))

    for src in (req2t,):
        for q in src:
            if q not in reqs:
                warn(TESTS, 0, 'Test item references requirement %s not found in index' % q)
    for q in dec:
        if q not in reqs:
            warn(ADR_DIR, 0, 'Decision references requirement %s not found in index' % q)

    # ---- Table 1
    must = [q for q, d in reqs.items() if d['level'].startswith('Mandatory')]
    other = [q for q, d in reqs.items() if not d['level'].startswith('Mandatory')]

    def dec_cell(q):
        parts = []
        for kind in ('Sat', 'Asgn', 'Rng', 'Tens', 'N/A'):
            for a in ssorted(dec[q].get(kind, ())):
                parts.append('%s(%s)' % (a, kind))
        for p in sorted(places.get(q, ())):
            parts.append(p)
        for p in sorted(places_r.get(q, ())):
            parts.append(p + '(Rng)')
        for p in sorted(outscope.get(q, ())):
            parts.append(p + '(Out of Scope)')
        return parts

    DKINDS = ('Satisfied', 'Process Requirement', 'Deferred', 'Assigned', 'Range/Tension/N/A Only', 'Out of Scope Only', 'Empty')

    def dec_kind(q):
        d = dec[q]
        tl = req2t.get(q, [])
        if d.get('Sat'):
            return 'Satisfied'
        if q in proc:
            return 'Process Requirement'
        if adefer.get(q) or ddefer.get(q) or (tl and all(items.get(t) == 'Deferred' for t in tl)):
            return 'Deferred'
        if d.get('Asgn') or places.get(q):
            return 'Assigned'
        if d.get('Rng') or d.get('Tens') or d.get('N/A') or places_r.get(q):
            return 'Range/Tension/N/A Only'
        if outscope.get(q):
            return 'Out of Scope Only'
        return 'Empty'

    TKINDS = ('Enabled', 'Audit Only', 'Deferred Only', 'Deferred/Audit Only', 'Empty')

    def test_kind(q):
        tl = req2t.get(q, [])
        if not tl:
            return 'Empty'
        tags = set(items.get(t, '?') for t in tl)
        if '' in tags:
            return 'Enabled'
        if tags == {'Audit'}:
            return 'Audit Only'
        if tags == {'Deferred'}:
            return 'Deferred Only'
        return 'Deferred/Audit Only'

    def test_cell(q):
        return ['%s%s' % (t, '(' + items[t] + ')' if items.get(t) else ('(Not Run)' if t in not_run else ''))
                for t in ssorted(req2t.get(q, ()))]

    gaps = dict(dec=[], tst=[], wbs=[], strict=[])
    dcount = collections.OrderedDict((k, []) for k in DKINDS)
    tcount = collections.OrderedDict((k, []) for k in TKINDS)
    only_held = []
    on_not_run = []  # Mandatory requirements whose Enabled tests are all absent from the CI matrix
    rows1 = []
    for q in must:
        dc, tc, wc = dec_cell(q), test_cell(q), ssorted(rel.get(q, ()))
        dk, tk = dec_kind(q), test_kind(q)
        dcount[dk].append(q)
        tcount[tk].append(q)
        miss = []
        if dk in ('Empty', 'Out of Scope Only'):
            miss.append('Decision')
            gaps['dec'].append(q)
        if dk not in ('Satisfied', 'Process Requirement', 'Deferred', 'Assigned'):
            gaps['strict'].append(q)
            if 'Decision' not in miss:
                miss.append('Decision(strict)')
        if not tc:
            miss.append('Test')
            gaps['tst'].append(q)
        elif all(items.get(t) for t in req2t[q]):
            only_held.append(q)
        else:
            on = [t for t in req2t[q] if not items.get(t)]
            if on and all(t in not_run for t in on):
                on_not_run.append(q)
                miss.append('Test(Not Run)')
        if not wc:
            miss.append('Task')
            gaps['wbs'].append(q)
        cond = reqs[q]['cond'].replace('|', '/')[:40]
        men = (ssorted(mention.get(q, ())) + sorted(dmention.get(q, ()))) if dk in ('Empty', 'Out of Scope Only') else []
        rows1.append(md([q, cond, dk, join(dc), join(men, 6),
                         join(tc, 8), join(wc, 8), ', '.join(miss)]))
    rows1b = []
    for q in other:
        dc, tc, wc = dec_cell(q), test_cell(q), ssorted(rel.get(q, ()))
        rows1b.append(md([q, reqs[q]['level'], join(dc), join(tc, 6), join(wc, 6)]))

    # ---- Table 2
    rows2 = []
    sc_gap = dict(req=[], tst=[], wbs=[])
    for s, d in scs.items():
        rq = ssorted(d['req'])
        ts = ['%s%s' % (t, '(' + items[t] + ')' if items.get(t) else '') for t in ssorted(sc2t.get(s, ()))]
        ws = ssorted(rel.get(s, ()))
        miss = []
        if not rq:
            miss.append('REQ')
            sc_gap['req'].append(s)
        if not ts:
            miss.append('Test')
            sc_gap['tst'].append(s)
        if not ws:
            miss.append('Task')
            sc_gap['wbs'].append(s)
        rows2.append(md([s, d['name'], join(rq, 6), join(ts, 6), join(ws, 6), ', '.join(miss)]))

    # ---- Table 3
    rows3 = []
    pv_gap = []
    pv_mis = []
    adr_pv_rev = collections.defaultdict(set)
    for a, pvs in adr2pv.items():
        for p in pvs:
            adr_pv_rev[p].add(a)
    for p in ssorted(pvt):
        d = pvt[p]
        ws = ssorted(rel.get(p, ()))
        a1, a2 = ssorted(d['adr']), ssorted(adr_pv_rev.get(p, ()))
        mis = ssorted(set(a1) ^ set(a2))
        if not ws:
            pv_gap.append(p)
        if mis:
            pv_mis.append(p)
        rows3.append(md([p, d['src'], join(a1), join(a2), join(mis), join(ssorted(d['asm']), 6), join(ws), '' if ws else 'Task']))
    for p in ssorted(adr_pv_rev):
        if p not in pvt:
            warn(ADR_DIR, 0, '%s appears in ADR Pre-Verification section but not in any design doc PV table' % p)
    rows3b = []
    asm_gap = []
    pv_asm = collections.defaultdict(set)
    for p, d in pvt.items():
        for x in d['asm']:
            pv_asm[x].add(p)
    for x in asms:
        ws = ssorted(rel.get(x, ()))
        if not ws:
            asm_gap.append(x)
        rows3b.append(md([x, asms[x]['doc'].strip('`'), join(ssorted(pv_asm.get(x, ()))), join(ws), '' if ws else 'Task']))

    # ---- Table 4
    ph = collections.OrderedDict()
    order = ['0', '1', '2', '3', '4', '5', '6', 'J1', 'J2', 'J3', 'J4']
    for k in order:
        ph[k] = dict(n=0, lo=0.0, hi=0.0, prov=0, new=0)
    for w, d in wbs.items():
        k = phase_of(w)
        e = ph.setdefault(k, dict(n=0, lo=0.0, hi=0.0, prov=0, new=0))
        e['n'] += 1
        e['lo'] += d['lo'] or 0
        e['hi'] += d['hi'] or 0
        e['prov'] += 1 if d['prov'] else 0
        e['new'] += 1 if d['new'] else 0
    rows4 = []
    tot = dict(n=0, lo=0.0, hi=0.0, prov=0, new=0)
    for k, e in ph.items():
        rows4.append(md(['Phase ' + k, str(e['n']), '%g' % e['lo'], '%g' % e['hi'], str(e['prov']), str(e['new'])]))
        for f in tot:
            tot[f] += e[f]
    rows4.append(md(['Total', str(tot['n']), '%g' % tot['lo'], '%g' % tot['hi'], str(tot['prov']), str(tot['new'])]))
    core = {f: sum(ph[k][f] for k in ['0', '1', '2', '3', '4', '5', '6']) for f in tot}
    rows4.append(md(['Total (Phases 0-6, excl. post-decision)', str(core['n']), '%g' % core['lo'], '%g' % core['hi'],
                     str(core['prov']), str(core['new'])]))

    # ---- Table 5
    cp_lo, memo_lo = critical_path(wbs, 'lo')
    cp_hi, memo_hi = critical_path(wbs, 'hi')

    # ---- Write output
    o = []
    o.append('# Traceability Matrix')
    o.append('')
    o.append('> Generated automatically by `tools/build_trace.py`. Do not edit by hand. Re-run whenever input documents change.')
    o.append('> Run: `python3 -I tools/build_trace.py` from the repository root.')
    o.append('> Convention §7: every mandatory requirement must have at least one decision, test, and task. Empty cells indicate gaps.')
    o.append('')
    o.append('## 0. Inputs and Mapping Rules')
    o.append('')
    o.append('| Input | Status |')
    o.append('|-------|--------|')
    for pth in (REQ_INDEX, ARCH, TLSD, APID, TESTS, TPLAN, SECP, WBS, RISKS, ROADMAP):
        o.append(md(['`' + os.path.relpath(pth, ROOT) + '`', digest(pth)]))
    o.append(md(['`docs/design/plan/architecture/adr/`', '%d ADR files' % len(adrs)]))
    o.append(md(['`docs/design/plan/issues/`', '%d issues (1:1 with WBS)' % len(issues)]))
    o.append('')
    o.append('Mapping rules (matching the script header):')
    o.append('')
    o.append('- Decision cell tags: `(Sat)` judgment starts with "Satisfied" in an ADR "Satisfied Requirements and Remaining Tensions" table. '
             '`(Asgn)` ADR assigned in a single-requirement row of a design doc trace section (runtime-architecture.md §11, tls-and-protocols.md §13, api-compatibility.md §20). '
             '`(Rng)` ADR assigned in a range row grouping multiple requirements in the same sections. '
             '`(Tens)` judgment is Tension/Deferred/Partial in an ADR table. `(N/A)` judgment is "N/A" in an ADR table. `(Out of Scope)` design row containing "Out of Scope" in any cell. '
             'Assignments specifying only a section without an ADR are shown as "doc §n.n".')
    o.append('- Decision kind (Decisions J10, J12): precedence order is Satisfied > Process Requirement ("- Kind: Process Requirement" in requirement doc) > Deferred > Assigned > Range/Tension/N/A Only > Out of Scope Only > Empty. '
             'Deferred applies when an ADR judgment cell or single-requirement design row references a decision point (J-n, Decision Point, Pre-Decision, Deferred) or when all linked test items are Deferred. '
             '"Decision gap" counts Empty and Out of Scope Only. "Decision gap (strict)" counts everything except Satisfied, Process Requirement, Deferred, and Assigned (V2-C-03).')
    o.append('- "Mentions Only" column: requirement IDs appearing in an ADR body or design doc body (`doc:line`) outside the tables above. Populated only when the Decision column is empty; not counted as a decision.')
    o.append('- Control -> Requirement (limits): §2.1 and §2.1a limit tables have "Limit (`REQ-SEC-04` row)" in the header, so each row maps to `REQ-SEC-04`. Other tables use REQ IDs written in the row.')
    o.append('- Test column: `test-items.md` "Target REQ" column. `(Audit)` denotes `TST-CHK`, `(Deferred)` denotes `TST-HLD` activated after a decision point. Both count as linked tests. '
             '`(Not Run)` marks an Enabled item absent from every cell of the `test-plan.md` §4.2 CI matrix (V2-C-01).')
    o.append('- Task cycles: WBS IDs in both "Predecessors" and "Details" columns are treated as dependencies. PV IDs in Details are mapped to the task owning that PV. Only IDs inside "(Follow-up ...)" are excluded.')
    o.append('- Task column: reads only the `wbs.md` "Related IDs" column.')
    o.append('- Control -> Requirement & Test: all rows of §2 control tables with a "TH" column header (Requirements); union of the §2.0a machine-readable table ("Tests/Checks") and `test-items.md` ("Control") (Tests).')
    o.append('- Pre-Verification -> Decision: compares Target Decision in design doc PV tables (left) against PV mentions in ADR "Pre-Verification" sections (right); differences are listed under Mismatch.')
    o.append('')
    o.append('## 1. Summary')
    o.append('')
    o.append('| Target | Count | Gaps / Notes |')
    o.append('|--------|------:|--------------|')
    o.append(md(['Mandatory Requirements', str(len(must)), 'Decision %d (strict %d), Test %d, Task %d' % (len(gaps['dec']), len(gaps['strict']), len(gaps['tst']), len(gaps['wbs']))]))
    o.append(md(['Mandatory Requirement Decision Kinds', str(len(must)), ', '.join('%s %d' % (k, len(v)) for k, v in dcount.items())]))
    o.append(md(['Mandatory Requirement Test Kinds', str(len(must)), ', '.join('%s %d' % (k, len(v)) for k, v in tcount.items())
                 + '. All Enabled tests not run %d' % len(on_not_run)]))
    o.append(md(['Enabled Tests Not Run', str(len(not_run)), join(not_run) or '-']))
    o.append(md(['Recommended / Optional Requirements (non-gating)', str(len(other)), '-']))
    o.append(md(['Security Controls', str(len(scs)), 'REQ %d, Test %d, Task %d' % (len(sc_gap['req']), len(sc_gap['tst']), len(sc_gap['wbs']))]))
    o.append(md(['Pre-Verification (PV)', str(len(pvt)), 'Task %d, Decision mismatch %d' % (len(pv_gap), len(pv_mis))]))
    o.append(md(['Assumptions (ASM)', str(len(asms)), 'Verification task %d' % len(asm_gap)]))
    o.append(md(['Tasks (WBS)', str(len(wbs)), 'Cycles (Predecessors) %d, Cycles (incl. Details) %d, No successors %d (§6.1)' % (len(cyc_pre), len(cyc_all), len(no_succ))]))
    o.append(md(['Development Issues (ISS)', str(len(issues)), 'Unmatched WBS %d, No linked test %d, Unique test coverage %d/%d' % (len(wbs_no_iss) + len(iss_no_wbs), len(iss_no_tst), len(iss_cov_tst), len(items))]))
    o.append(md(['Warnings', str(len(WARN)), '§8']))
    o.append('')
    o.append('## 2. Table 1: Mandatory Requirements — Decisions, Tests, and Tasks')
    o.append('')
    o.append('| Requirement | Level Condition | Decision Kind | Decision | Mentions Only | Tests | Tasks | Gaps |')
    o.append('|-------------|-----------------|---------------|----------|---------------|-------|-------|------|')
    o.extend(rows1)
    o.append('')
    o.append('### 2.1 Gaps')
    o.append('')
    o.append('- Mandatory requirements without a decision (%d): %s' % (len(gaps['dec']), join(gaps['dec']) or 'None'))
    o.append('- Mandatory requirements failing strict decision check (%d; not Satisfied, Process Requirement, Deferred, or Assigned): %s' % (len(gaps['strict']), join(gaps['strict']) or 'None'))
    for k in DKINDS:
        if k in ('Satisfied', 'Empty'):
            continue
        o.append('  - Decision kind "%s" (%d): %s' % (k, len(dcount[k]), join(dcount[k]) or 'None'))
    o.append('- Mandatory requirements without tests (%d): %s' % (len(gaps['tst']), join(gaps['tst']) or 'None'))
    o.append('- Mandatory requirements whose Enabled tests are all absent from CI matrix (%d): %s' % (len(on_not_run), join(on_not_run) or 'None'))
    o.append('- Mandatory requirements without tasks (%d): %s' % (len(gaps['wbs']), join(gaps['wbs']) or 'None'))
    o.append('')
    o.append('Note (not counted as a gap): Mandatory requirements linked only to Deferred/Audit items with no Enabled test (%d): %s' % (len(only_held), join(only_held) or 'None'))
    o.append('')
    o.append('### 2.2 Recommended & Optional Requirements (Reference)')
    o.append('')
    o.append('| Requirement | Level | Decision | Tests | Tasks |')
    o.append('|-------------|-------|----------|-------|-------|')
    o.extend(rows1b)
    o.append('')
    o.append('## 3. Table 2: Security Controls — Requirements, Tests, and Tasks')
    o.append('')
    o.append('| Control | Summary | Requirements | Tests | Tasks | Gaps |')
    o.append('|---------|---------|--------------|-------|-------|------|')
    o.extend(rows2)
    o.append('')
    o.append('- Controls without requirements (%d): %s' % (len(sc_gap['req']), join(sc_gap['req']) or 'None'))
    o.append('- Controls without tests (%d): %s' % (len(sc_gap['tst']), join(sc_gap['tst']) or 'None'))
    o.append('- Controls without tasks (%d): %s' % (len(sc_gap['wbs']), join(sc_gap['wbs']) or 'None'))
    o.append('')
    o.append('## 4. Table 3: Pre-Verification and Assumptions')
    o.append('')
    o.append('### 4.1 Pre-Verification')
    o.append('')
    o.append('| PV | Source | Target Decision (Design Doc) | ADR Pre-Verification Section | Mismatch | Row Assumptions | Tasks | Gaps |')
    o.append('|----|--------|------------------------------|------------------------------|----------|-----------------|-------|------|')
    o.extend(rows3)
    o.append('')
    o.append('- Pre-Verification items without tasks (%d): %s' % (len(pv_gap), join(pv_gap) or 'None'))
    o.append('- Pre-Verification items with design doc vs. ADR mismatch (%d): %s' % (len(pv_mis), join(pv_mis) or 'None'))
    o.append('')
    o.append('### 4.2 Assumptions')
    o.append('')
    o.append('| Assumption | Document | Linked PVs (Design Doc) | Verification Tasks | Gaps |')
    o.append('|------------|----------|-------------------------|--------------------|------|')
    o.extend(rows3b)
    o.append('')
    o.append('- Assumptions without verification tasks (%d): %s' % (len(asm_gap), join(asm_gap) or 'None'))
    o.append('')
    o.append('## 5. Table 4: Task Count and Effort by Phase (Person-Weeks)')
    o.append('')
    o.append('Sums of lower and upper effort bounds from `wbs.md`. Estimation assumptions are documented in `roadmap.md` §9.')
    o.append('')
    o.append('| Phase | Tasks | Effort Min Sum | Effort Max Sum | "No basis (provisional)" Tasks | "New" Tasks |')
    o.append('|-------|------:|---------------:|---------------:|-------------------------------:|------------:|')
    o.extend(rows4)
    o.append('')
    o.append('## 6. Table 5: Critical Path')
    o.append('')
    o.append('Longest effort chain following `wbs.md` "Predecessors". Lower bounds are summed with lower bounds, upper with upper. '
             'Represents minimum elapsed effort assuming one engineer per task and unlimited parallelism across independent branches; external wait times are excluded.')
    o.append('')
    if cp_lo and cp_hi:
        o.append('| Basis | Chain Effort (PW) | Chain |')
        o.append('|-------|------------------:|-------|')
        o.append(md(['Min', '%g' % round(cp_lo[0], 1), ' → '.join(cp_lo[1])]))
        o.append(md(['Max', '%g' % round(cp_hi[0], 1), ' → '.join(cp_hi[1])]))
        o.append('')
        o.append('| Milestone | Min Effort | Max Effort |')
        o.append('|-----------|-----------:|-----------:|')
        for tgt in ('WBS-0.8', 'WBS-1.20', 'WBS-2.9', 'WBS-3.12', 'WBS-4.12', 'WBS-5.16', 'WBS-6.15'):
            if tgt in memo_lo and tgt in memo_hi:
                o.append(md([tgt, '%g' % round(memo_lo[tgt][0], 1), '%g' % round(memo_hi[tgt][0], 1)]))
    else:
        o.append('Could not compute (see §8 Warnings).')
    o.append('')
    o.append('### 6.1 Tasks Without Successors')
    o.append('')
    o.append('Tasks that do not appear in any other task\'s "Predecessors" column. If a confirmation or decision-prep task appears here, no downstream task may be consuming its output (V2-E-06). '
             'Terminal tasks (archiving, decision points, conditional tasks) are expected to appear here.')
    o.append('')
    o.append('| Task | Name |')
    o.append('|------|------|')
    for w in no_succ:
        o.append(md([w, wbs[w]['name'][:50]]))
    o.append('')
    o.append('## 7. ADR List and Status')
    o.append('')
    o.append('| ADR | Title | Status | PVs in Pre-Verification Section |')
    o.append('|-----|-------|--------|---------------------------------|')
    for a, d in adrs.items():
        o.append(md([a, d['title'].replace(a, '').strip()[:50], d['status'][:30], join(ssorted(adr2pv.get(a, ())))]))
    o.append('')
    o.append('## 8. Warnings')
    o.append('')
    if not WARN:
        o.append('None.')
    else:
        o.append('| File | Line | Message |')
        o.append('|------|-----:|---------|')
        for f, l, m in WARN:
            o.append(md(['`' + f + '`', str(l), m.replace('|', '/')]))
    o.append('')
    o.append('## 9. Note: Non-REQ Rows in ADR Requirement Tables')
    o.append('')
    o.append('Rows describing non-requirement criteria (performance, operations, consumer compatibility, etc.). Not an error; excluded from requirement-to-decision mapping.')
    o.append('')
    o.append('| File | Line | First Cell |')
    o.append('|------|-----:|------------|')
    for f, l, m in NOTE:
        o.append(md(['`' + f + '`', str(l), m.replace('|', '/')]))
    o.append('')
    o.append('## 10. Low-Confidence Areas')
    o.append('')
    o.append('- Requirement -> Decision mapping relies strictly on table rows and ID notation. It does not verify whether an ADR body truly satisfies a requirement; '
             '"Satisfied" judgments reflect the ADR author\'s own assessment.')
    o.append('- Range rows grouping multiple requirements in design doc trace tables are counted separately as `(Rng)`. Decision-point notes on range rows cannot be attributed to a specific requirement, '
             'so partially deferred requirements in a range row may remain classified as "Range/Tension/N/A Only" or "Assigned".')
    o.append('- "Deferred" detection relies on keywords (J-n, Decision Point, Pre-Decision, Deferred) and whether all linked tests are Deferred. Alternative phrasing in an ADR judgment cell will be missed.')
    o.append('- Counting "Assigned" (single-requirement design rows) as a decision is a policy choice: it records that a design owner assigned the requirement to a decision slot, not that an ADR verified satisfaction.')
    o.append('- The not-run test check treats layer names in CI matrix cells (e.g. "INT (excluding T items)") as covering the whole layer, so partial omissions such as excluded subsets are not flagged.')
    o.append('- Mapping §2.1 and §2.1a limit table rows to `REQ-SEC-04` relies on header wording.')
    o.append('- The Test column checks linkage only; it does not verify that linked tests cover every edge case of a requirement (Test Plan §13 item 10).')
    o.append('- The Task column reads only `wbs.md` "Related IDs"; authors are responsible for ensuring listed IDs are genuinely related to the task.')
    o.append('- The critical path sums effort, not calendar duration. See `roadmap.md` §13 for confidence levels on effort estimates.')
    o.append('- ID expansion rules (shorthand numbers, `~` ranges) could misinterpret unrelated numeric expressions. Cross-check §8 warnings against source documents if anything looks suspicious.')
    o.append('')
    o.append('## Revision History')
    o.append('')
    o.append('| Date | Summary |')
    o.append('|------|---------|')
    o.append('| 2026-12-06 | Initial script implementation: Tables 1-5, warnings, and reference notes |')
    o.append('| 2026-12-06 | Second-pass review Decision J10: decision kinds (Satisfied, Deferred, Assigned, Range/Tension/N/A Only, Out of Scope Only, Empty) and strict gaps, test kinds (Enabled, Audit Only, Deferred Only), '
             'not-run test check (§4.2 matrix cross-check), row-wide "Out of Scope" detection, cycle check including WBS IDs in Details, and no-successor task list |')
    o.append('| 2026-12-06 | Decision J12: parse "- Kind: Process Requirement" in requirement documents as a separate decision kind excluded from gaps |')
    o.append('| 2026-12-07 | Integrated `docs/design/plan/issues/` (`ISS-nnn`) <-> `WBS` 1:1 mapping and `TST-*` linkage checks into summary and warnings |')
    o.append('')
    with open(OUT, 'w', encoding='utf-8') as fo:
        fo.write('\n'.join(o))
    for f, l, m in WARN:
        sys.stderr.write('WARN: %s:%s: %s\n' % (f, l, m))
    print('Mandatory REQ %d: Decision gaps %d (strict %d), Test gaps %d, Task gaps %d' % (
        len(must), len(gaps['dec']), len(gaps['strict']), len(gaps['tst']), len(gaps['wbs'])))
    print('  Decision: ' + ', '.join('%s %d' % (k, len(v)) for k, v in dcount.items()))
    print('  Test: ' + ', '.join('%s %d' % (k, len(v)) for k, v in tcount.items())
          + ' / REQ with all Enabled tests not run %d, Enabled tests not run %d' % (len(on_not_run), len(not_run)))
    print('Controls %d: REQ gaps %d, Test gaps %d, Task gaps %d' % (len(scs), len(sc_gap['req']), len(sc_gap['tst']), len(sc_gap['wbs'])))
    print('Pre-Verification %d: Task gaps %d, Mismatches %d / Assumptions %d: Verification task gaps %d' % (len(pvt), len(pv_gap), len(pv_mis), len(asms), len(asm_gap)))
    print('Tasks %d, Effort %g~%g PW (excl. post-decision %g~%g), No basis %d, Cycles %d (incl. Details %d), No successors %d, Warnings %d' % (
        tot['n'], tot['lo'], tot['hi'], core['lo'], core['hi'], tot['prov'], len(cyc_pre), len(cyc_all), len(no_succ), len(WARN)))
    print('Issues %d: Unmatched WBS %d, No linked test %d, Unique test coverage %d/%d' % (
        len(issues), len(wbs_no_iss) + len(iss_no_wbs), len(iss_no_tst), len(iss_cov_tst), len(items)))
    if cp_lo and cp_hi:
        print('Critical path %g~%g PW: %s' % (round(cp_lo[0], 1), round(cp_hi[0], 1), ' -> '.join(cp_hi[1])))
    print('Output: ' + os.path.relpath(OUT, ROOT))


if __name__ == '__main__':
    main()
