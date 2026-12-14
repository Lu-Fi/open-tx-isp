#!/usr/bin/env python3
"""oracle_fncache.py: per-function result cache of oracle_auto.py (openimp #1291, 2026-12-13).

A unit (driver/<soc>/<unit>.c) that changed is re-proven only for the functions whose KEY changed.  The key of a
function is a hash of
  - its own normalised definition (comments dropped, whitespace collapsed, the number of '/* asm:' comments kept: the
    #1294 lost-asm guard reads them),
  - every top-level item of the unit it reaches transitively by name: the functions it calls or takes the address of,
    the globals/tables it reads (with their initialisers, whose names are followed too), the macros, types and enums of
    the unit it uses (#define lines inside function bodies included),
  - every other preprocessor line of the unit in order (#include, #if/#else/#endif ...: they can change what compiles),
  - its start line when the body names __LINE__/WARN*/BUG* (line numbers are compiled in),
  - BASE: tools/ko_emu, driver/common, the non-.c files of driver/<soc> (headers, .inc), the vendor ko, the object
    flags of this run and the oracle options (see base_key in oracle_auto.py).
A unit the splitter cannot parse (unbalanced braces) gives no keys: everything is re-run.
"""
import hashlib, re

KEYWORDS = set('''auto break case char const continue default do double else enum extern float for goto if inline int long
register restrict return short signed sizeof static struct switch typedef union unsigned void volatile while _Bool
__attribute__ __inline __inline__ __volatile__ asm __asm__ typeof __typeof__ noinline notrace'''.split())
STORAGE = {'static', 'extern', 'const', 'inline', 'volatile', '__inline', '__inline__', 'register', 'noinline', 'notrace'}
ID = re.compile(r'\b[A-Za-z_]\w*\b')
# parameter types of file-scope macro statements (module_param(x, uint, 0644)): not names the statement defines
TYPEWORDS = set('uint ulong ushort bool invbool charp byte short long int u8 u16 u32 u64 s8 s16 s32 s64 hexint'.split())
# tokens of the normalised text: literals keep their spaces, everything else is whitespace-insensitive
TOK = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|\w+|[^\s\w]')
TYPELIKE = re.compile(r'^(?:\w+_t|__[us]\d+|[us]\d+)$')     # int32_t, size_t, __u32 ... passed to a macro statement
LINEDEP = re.compile(r'__LINE__|\bWARN|\bBUG')


def h(s):
    return hashlib.sha1(s.encode('utf-8', 'replace')).hexdigest()


def scrub(text):
    """(nocom, blank): same length as TEXT; nocom = comments replaced by spaces (newlines kept), blank = also the
    contents of string and char literals blanked (for structure and identifier scans)"""
    nc, bl = list(text), list(text); i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c == '/' and i + 1 < n and text[i + 1] in '/*':
            j = text.find('\n', i) if text[i + 1] == '/' else text.find('*/', i + 2)
            j = n if j < 0 else (j if text[i + 1] == '/' else j + 2)
            for k in range(i, j):
                if text[k] != '\n':
                    nc[k] = bl[k] = ' '
            i = j
        elif c in '"\'':
            j = i + 1
            while j < n and text[j] != c and text[j] != '\n':
                j += 2 if text[j] == '\\' else 1
            for k in range(i + 1, min(j, n)):
                bl[k] = ' '
            i = j + 1
        else:
            i += 1
    return ''.join(nc), ''.join(bl)


def _header_name(hdr):
    """function name of a definition header (blank text before its body brace)"""
    hdr = re.sub(r'__attribute__\s*\(\(.*?\)\)', ' ', hdr, flags=re.S)
    depth = 0
    for m in re.finditer(r'[()]|[A-Za-z_]\w*', hdr):
        t = m.group(0)
        if t == '(':
            depth += 1
        elif t == ')':
            depth -= 1
        elif depth == 0:
            nxt = hdr[m.end():].lstrip()
            if nxt.startswith('(') and t not in KEYWORDS:
                return t
    return None


def _strip_groups(s, o, c):
    out, d = [], 0
    for ch in s:
        if ch == o:
            d += 1
        elif ch == c:
            d = max(0, d - 1)
        elif d == 0:
            out.append(ch)
    return ''.join(out)


def decl_names(bl):
    """names a non-function top-level item defines (blank text); empty = unknown"""
    m = re.match(r'\s*#\s*define\s+([A-Za-z_]\w*)', bl)
    if m:
        return {m.group(1)}
    if bl.lstrip().startswith('#'):
        return set()
    names = {m.group(2) for m in re.finditer(r'\b(struct|union|enum)\s+([A-Za-z_]\w*)\s*\{', bl)}
    for m in re.finditer(r'\benum\b[^{;]*\{([^}]*)\}', bl):
        names |= {x.group(1) for x in (re.match(r'\s*([A-Za-z_]\w*)', p) for p in m.group(1).split(',')) if x}
    t = _strip_groups(re.sub(r'__attribute__\s*\(\(.*?\)\)', ' ', bl, flags=re.S), '{', '}').rstrip().rstrip(';')
    pieces, d, cur = [], 0, ''
    for ch in t:                       # depth-0 commas separate declarators
        d += {'(': 1, ')': -1}.get(ch, 0)
        if ch == ',' and d == 0:
            pieces.append(cur); cur = ''
        else:
            cur += ch
    pieces.append(cur)
    for p in pieces:
        p = p.split('=')[0] if '=' in _strip_groups(p, '(', ')') else p
        p = _strip_groups(p, '[', ']')
        fp = re.match(r'[^(]*\(\s*\*\s*([A-Za-z_]\w*)', p)
        if fp:                          # (*name)(...) / (*name)[..]
            names.add(fp.group(1)); continue
        if '(' in p:
            pre = p[:p.index('(')]
            words = [w for w in ID.findall(pre) if w not in STORAGE]
            if len(words) <= 1:         # a macro statement at file scope (DEFINE_MUTEX(x), EXPORT_SYMBOL(f)): all names
                names |= {w for w in ID.findall(p)[1:] if not TYPELIKE.match(w)} - KEYWORDS - TYPEWORDS; continue
            names.add(words[-1]); continue
        words = [w for w in ID.findall(p) if w not in KEYWORDS]
        if words:
            names.add(words[-1])
    return names - KEYWORDS


INC = re.compile(r'#\s*include\s*["<]([^">]+)[">]')


def resolve(name, cur, incdirs):
    """an #include NAME of file CUR inside the tree (CUR's directory first, then INCDIRS), else None"""
    import os
    for d in ([os.path.dirname(cur)] if cur else []) + list(incdirs):
        p = os.path.normpath(os.path.join(d, name))
        if os.path.isfile(p):
            return p
    return None


def _fragment(path, incdirs, depth=0):
    """text of an #include inside a function body, its own #includes expanded (comments kept for the asm count)"""
    t = open(path, errors='replace').read()
    if depth > 8:
        return t
    return INC.sub(lambda m: (lambda p: _fragment(p, incdirs, depth + 1) if p else m.group(0))(resolve(m.group(1), path, incdirs)), t)


LAST_FAIL = ['']
LAST_FILES = [set()]


def _fail(path, text, pos, why):
    """record why a file does not split (LAST_FAIL[0], printed by oracle_auto) and return None"""
    LAST_FAIL[0] = '%s:%d: %s' % (path or '<text>', text.count('\n', 0, pos) + 1, why)
    return None


def _skip_branch(bl, pos):
    """end of the #endif line that closes the conditional whose #else/#elif line ends at POS (nesting aware), -1 = none"""
    lvl = 0
    for m in re.compile(r'\n[ \t]*#[ \t]*(\w+)[^\n]*').finditer(bl, pos):
        w = m.group(1)
        if w in ('if', 'ifdef', 'ifndef'):
            lvl += 1
        elif w == 'endif':
            if lvl == 0:
                return m.end()
            lvl -= 1
    return -1


def split_items(text, path=None, incdirs=(), _seen=None, _ctx=()):
    """top-level items of a C unit: list of dicts kind ('func'|'decl'|'pp'), name(s), start line, norm text, refs.
    None when braces/parens or #if/#endif do not balance (the caller then re-runs everything).
    Every item carries the stack of top-level #if/#ifdef/#elif/#else lines around it (its hash and its names: a changed
    condition re-runs what it encloses, not the whole unit).  #undef X counts as an item of X, #line N as an item of the
    pseudo name __LINE__ (followed by functions that use __LINE__/WARN/BUG).  With PATH the unit's #includes that resolve
    inside the tree (PATH's directory, INCDIRS) join the items: a top-level #include adds the items of that file (once,
    under the conditions around the #include; a file that does not split becomes one item every key depends on), an
    #include inside a function body (.inc fragments) adds the fragment's text to that function.  Only the other
    preprocessor lines (an #include outside the tree, #pragma, #error ...) are 'misc' (in every key)."""
    nc, bl = scrub(text); n = len(text); items = []; i = 0
    import bisect, os
    nls = [m.start() for m in re.finditer('\n', text)]
    seen = _seen if _seen is not None else {os.path.abspath(path)} if path else set()
    tag = os.path.basename(path) if path else ''
    cond = []                       # open #if groups of this file: list of their directive lines so far

    def ctx():
        return tuple(_ctx) + tuple(' | '.join(g) for g in cond)

    def add(s, e, kind, name=None):
        b = bl[s:e]; norm = ' '.join(TOK.findall(nc[s:e])); raw = text[s:e]
        if path and kind != 'pp':
            for m in INC.finditer(nc[s:e]):
                p = resolve(m.group(1), path, incdirs)
                if p:
                    frag = _fragment(p, incdirs); fnc, fbl = scrub(frag)
                    norm += ' @%s: %s' % (m.group(1), ' '.join(TOK.findall(fnc))); b += '\n' + fbl; raw += frag
        asm = raw.count('/* asm:')
        c = ctx()
        it = dict(kind=kind, name=name, line=bisect.bisect_left(nls, s) + 1,
                  norm=norm + (' #asm=%d' % asm if asm else '') + (' ?' + ' ?'.join(c) if c else ''),
                  refs=(set(ID.findall(b)) | {w for x in c for w in ID.findall(x)}) - KEYWORDS, linedep=bool(LINEDEP.search(b)), file=tag)
        if it['linedep']:
            it['refs'].add('__LINE__')
        if kind == 'func':
            it['defines'] = {name} | set(re.findall(r'#\s*define\s+([A-Za-z_]\w*)', b))
        else:
            it['defines'] = decl_names(b)
        items.append(it)
        return it

    def pp(s, e):
        """one top-level preprocessor line: False when the #if/#endif structure breaks"""
        d = ' '.join(TOK.findall(nc[s:e])); m = re.match(r'#\s*(\w+)', d); w = m.group(1) if m else ''
        if w in ('if', 'ifdef', 'ifndef'):
            cond.append([d]); return True
        if w in ('elif', 'else'):
            if not cond:
                return False
            cond[-1].append(d); return True
        if w == 'endif':
            if not cond:
                return False
            cond.pop(); return True
        it = add(s, e, 'pp')
        if w == 'undef':
            it['defines'] = set(ID.findall(d)[1:2])
        elif w == 'line':
            it['defines'] = {'__LINE__'}
        mi = INC.match(nc[s:e].strip()) if w == 'include' and path else None
        if mi:
            p = resolve(mi.group(1), path, incdirs)
            if p:
                it['defines'] = {'__include__'}        # an in-tree header: its items stand for it, the line is no misc
            if p and os.path.abspath(p) not in seen:
                seen.add(os.path.abspath(p)); t2 = open(p, errors='replace').read()
                sub = split_items(t2, p, incdirs, seen, ctx())
                if sub is None:     # an unsplittable header: one item in every key
                    items.append(dict(kind='pp', name=None, line=1, norm='@%s %s' % (mi.group(1), ' '.join(TOK.findall(scrub(t2)[0]))),
                                      refs=set(), linedep=False, file=os.path.basename(p), defines=set()))
                else:
                    items.extend(sub)
        return True
    while i < n:
        while i < n and bl[i].isspace():
            i += 1
        if i >= n:
            break
        s = i
        if bl[i] == '#':
            while True:
                j = bl.find('\n', i)
                j = n if j < 0 else j
                if bl[i:j].rstrip().endswith('\\') and j < n:
                    i = j + 1; continue
                break
            if not pp(s, j):
                return _fail(path, text, s, '#else/#endif without #if')
            i = j; continue
        depth = par = 0; brace0 = None; kind = None; lcond = []
        while i < n:
            c = bl[i]
            if c == '\n':
                k = i + 1           # a conditional around a function header ('#ifdef X / f1(..) / #else / f2(..) / #endif {')
                while k < n and bl[k] in ' \t':
                    k += 1
                if k < n and bl[k] == '#':
                    j = k
                    while True:
                        j2 = bl.find('\n', j); j2 = n if j2 < 0 else j2
                        if bl[j:j2].rstrip().endswith('\\') and j2 < n:
                            j = j2 + 1; continue
                        break
                    d = ' '.join(TOK.findall(nc[k:j2])); w = (re.match(r'#\s*(\w+)', d) or re.match('()', '')).group(1)
                    if depth == 0 and par == 0 and not lcond and w in ('elif', 'else', 'endif'):
                        if not cond:                 # closes a top-level #if opened before the item
                            return _fail(path, text, k, '#%s without #if inside an item' % w)
                        cond.pop() if w == 'endif' else cond[-1].append(d)
                    elif not lcond and w in ('elif', 'else', 'endif'):
                        if not cond:                 # a top-level #if opened before the item, branching inside it
                            return _fail(path, text, k, '#%s without #if inside an item' % w)
                        if w != 'endif':
                            j2 = _skip_branch(bl, j2)
                            if j2 < 0:
                                return _fail(path, text, k, 'unclosed #if inside an item')
                        cond.pop()
                    elif w in ('if', 'ifdef', 'ifndef'):
                        lcond.append(d)
                    elif w in ('elif', 'else') and lcond:
                        j2 = _skip_branch(bl, j2)    # braces of the other branches do not count ('#if A { #else { #endif')
                        if j2 < 0:
                            return _fail(path, text, k, 'unclosed #if inside an item')
                        lcond.pop()
                    elif w == 'endif' and lcond:
                        lcond.pop()
                    i = j2; continue
            if c == '(':
                par += 1
            elif c == ')':
                par -= 1
                if par < 0:
                    return _fail(path, text, i, 'unbalanced )')
            elif c == '{':
                if depth == 0 and brace0 is None:
                    brace0 = i
                depth += 1
            elif c == '}':
                depth -= 1
                if depth < 0:
                    return _fail(path, text, i, 'unbalanced }')
                if depth == 0 and par == 0:
                    hdr = re.sub(r'\n[ \t]*#[^\n]*', '\n', bl[s:brace0])      # without #if lines inside the header
                    if '=' not in _strip_groups(hdr, '(', ')') and not re.search(r'\b(struct|union|enum)\b[^()]*$', hdr) \
                            and re.sub(r'__attribute__\s*\(\(.*?\)\)|\b__\w+\b|\bnotrace\b|\bnoinline\b', '', hdr, flags=re.S).rstrip().endswith(')'):
                        i += 1; kind = 'func'; break
            elif c == ';' and depth == 0 and par == 0:
                i += 1; kind = 'decl'; break
            i += 1
        if kind is None:                    # trailing text without ';' (a macro line at the end)
            if depth or par:
                return _fail(path, text, s, 'unclosed item')
            if bl[s:i].strip():
                add(s, i, 'decl')
            continue
        if kind == 'func':
            it = add(s, i, 'func', _header_name(re.split(r'\n[ \t]*#[^\n]*', bl[s:brace0])[0]))
            alt = {_header_name(seg) for seg in re.split(r'\n[ \t]*#[^\n]*', bl[s:brace0])} - {None}
            it['fnames'] = {it['name']} | alt; it['defines'] |= alt
        else:
            add(s, i, 'decl')
    return _fail(path, text, n, 'unclosed #if: %s' % cond[-1][0][:60]) if cond else items


def function_keys(text, base, wanted=None, path=None, incdirs=(), parts=None):
    """{function: key} for every function definition of TEXT (or only WANTED); None when the unit does not parse.
    PATH/INCDIRS: follow the unit's #includes inside the tree (split_items).  PARTS (a dict, openimp #1452): filled with
    {function: 'own:rest'} = the hash of the function's own items and of everything else the key hashes, so a later
    run can tell WHY a key changed (own body or something it reaches)"""
    import os
    seen = {os.path.abspath(path)} if path else set()
    items = split_items(text, path, incdirs, seen)
    LAST_FILES[0] = {os.path.realpath(x) for x in seen}      # files whose items are keyed per function
    if items is None:
        return None
    by_name, misc, funcs = {}, [], {}
    for idx, it in enumerate(items):
        it['h'] = int(h(it['norm']), 16)
        if it['kind'] in ('pp', 'decl') and not it['defines']:
            misc.append('%x' % it['h'])
        for nm in it['defines']:
            by_name.setdefault(nm, []).append(idx)
        if it['kind'] == 'func' and it['name']:
            for nm in it.get('fnames', {it['name']}):
                funcs.setdefault(nm, []).append(idx)
    mh = h(' '.join(misc))
    adj = [sorted({y for r in it['refs'] for y in by_name.get(r, ())}) for it in items]
    reach = _reach(adj)
    keys = {}; tabs = {}

    def tbl(ci):          # sum of the item hashes of every bit pattern of byte CI of a reach mask (openimp #1452: speed)
        t = tabs.get(ci)
        if t is None:
            t = tabs[ci] = [0] * 256
            for v in range(1, 256):
                lb = (v & -v).bit_length() - 1; k = ci * 8 + lb
                t[v] = t[v & (v - 1)] + (items[k]['h'] if k < len(items) else 0)
        return t
    for fn, idxs in funcs.items():
        if wanted is not None and fn not in wanted:
            continue
        m = 0
        for x in idxs:
            m |= reach[x]
        tot, x = 0, 0
        for ci, byte in enumerate(m.to_bytes((m.bit_length() + 7) // 8, 'little')):   # sum (not xor: equal items must not
            tot += tbl(ci)[byte]                                                         # cancel) of the reached item hashes
        extra = ' '.join('L%s:%d' % (items[x]['file'], items[x]['line']) for x in idxs if items[x]['linedep'])
        keys[fn] = h('\n'.join([base, mh, extra, '%x' % tot]))[:20]
        if parts is not None:
            own = sum(items[x]['h'] for x in idxs)
            parts[fn] = '%s:%s' % (h('%x' % own)[:10], h('\n'.join([mh, extra, '%x' % (tot - own)]))[:10])
    return keys


def _reach(adj):
    """bitmask of the items reachable from every item (itself included): iterative Tarjan SCC, condensed in reverse
    topological order"""
    n = len(adj); index = [None] * n; low = [0] * n; onst = [False] * n; st = []; comp = [None] * n; comps = []; c = 0
    for root in range(n):
        if index[root] is not None:
            continue
        work = [(root, 0)]
        while work:
            v, pi = work.pop()
            if pi == 0:
                index[v] = low[v] = c; c += 1; st.append(v); onst[v] = True
            recurse = False
            for k in range(pi, len(adj[v])):
                w = adj[v][k]
                if index[w] is None:
                    work.append((v, k + 1)); work.append((w, 0)); recurse = True; break
                if onst[w]:
                    low[v] = min(low[v], index[w])
            if recurse:
                continue
            if low[v] == index[v]:
                mem = []
                while True:
                    w = st.pop(); onst[w] = False; comp[w] = len(comps); mem.append(w)
                    if w == v:
                        break
                comps.append(mem)
            if work:
                u = work[-1][0]; low[u] = min(low[u], low[v])
    cm = [0] * len(comps)        # Tarjan emits SCCs in reverse topological order: successors first
    for ci, mem in enumerate(comps):
        m = 0
        for v in mem:
            m |= 1 << v
            for w in adj[v]:
                if comp[w] != ci:
                    m |= cm[comp[w]]
        cm[ci] = m
    return [cm[comp[v]] for v in range(n)]


def shift_note(note, delta):
    """move the 'alive:LINE:' site numbers of a reused row by DELTA lines (the function moved in the unit)"""
    if not delta:
        return note
    return re.sub(r'alive:(\d+):', lambda m: 'alive:%d:' % (int(m.group(1)) + delta), note)


def load(path):
    """cache TSV -> {function: (key, line, runo set, row list)}"""
    out = {}
    try:
        fh = open(path)
    except OSError:
        return out
    for ln in fh:
        p = ln.rstrip('\n').split('\t')
        if len(p) < 4 + 8:
            continue
        out[p[0]] = (p[1], int(p[2]), set(filter(None, p[3].split(','))), p[4:])
    return out


def save(path, entries, parts=None):
    """entries: {function: (key, line, runo set, row list)}; written atomically.  PARTS ({function: part string}, openimp
    #1452): written to PATH.parts next to it (function, key, parts) so a later plan can name the reason of a re-run; the
    main file keeps its format (old caches have no .parts file: the reason is then 'no_key')"""
    tmp = path + '.new'
    with open(tmp, 'w') as fh:
        for fn in sorted(entries):
            k, line, runo, row = entries[fn]
            fh.write('\t'.join([fn, k, str(line), ','.join(sorted(runo))] + [str(x) for x in row]) + '\n')
    import os
    os.replace(tmp, path)
    if parts is not None:
        tp = path + '.parts.new'
        with open(tp, 'w') as fh:
            for fn in sorted(entries):
                if fn in parts:
                    fh.write('\t'.join([fn, entries[fn][0], parts[fn]]) + '\n')
        os.replace(tp, path + '.parts')


def load_parts(path):
    """{function: (key, part string)} of PATH.parts; {} when there is none (a cache written before #1452)"""
    out = {}
    try:
        for ln in open(path + '.parts'):
            p = ln.rstrip('\n').split('\t')
            if len(p) >= 3:
                out[p[0]] = (p[1], p[2])
    except OSError:
        pass
    return out


def plan_why(keys, prev, fns, kparts=None, pparts=None, bparts=None, unit_seen=True):
    """{function: reason} of the functions of FNS to re-run (the SAME decision as plan(), which wraps this):
    new | never_run | failed_last | code_changed | callee_changed | base_changed[what] | no_key.
    KPARTS/PPARTS: parts of this run's / the cached keys (function_keys parts, load_parts); BPARTS: named base parts
    {name: hash} of this run (the cached ones follow the '|' of the function's entry in PPARTS as name=hash,...).
    never_run = the unit has no cache at all (UNIT_SEEN false), new = the unit has one but not this function."""
    kparts = kparts or {}; pparts = pparts or {}; why = {}
    for f in fns:
        if keys is None or keys.get(f) is None:
            why[f] = 'no_key'
        elif f not in prev:
            why[f] = 'new' if unit_seen else 'never_run'
        elif 'TIMEOUT' in prev[f][3][7]:
            why[f] = 'failed_last'
        elif prev[f][0] != keys[f]:
            pk = pparts.get(f)
            if not pk or pk[0] != prev[f][0] or f not in kparts:
                why[f] = 'no_key'
                continue
            old, bp = pk[1].split('|', 1) if '|' in pk[1] else (pk[1], '')
            oo = old.split(':'); no = kparts[f].split(':')
            changed = sorted(k for k, v in (bparts or {}).items() if dict(x.split('=', 1) for x in bp.split(',') if '=' in x).get(k) != v)
            if changed:
                why[f] = 'base_changed[%s]' % '/'.join(changed)
            elif oo[0] != no[0] or oo[2:] != no[2:]:       # own body, or the inventory status / hand spec of the row
                why[f] = 'code_changed'
            else:
                why[f] = 'callee_changed'
    rerun = close(set(why), {f: prev[f][2] for f in prev}, fns)
    for f in rerun - set(why):
        why[f] = 'callee_changed'          # pulled in along a RUN-OURS edge of a re-run function
    return why


def plan(keys, prev, fns):
    """functions of FNS to re-run: no key, new, changed key, or a TIMEOUT row; plus, along the previous '# RUN-OURS'
    edges, the helpers that run inside a re-run spec and the callers whose specs ran a re-run helper (a helper's
    verdict comes from its callers' specs), to a fixpoint"""
    return set(plan_why(keys, prev, fns))


def close(rerun, runo, fns):
    rerun = set(rerun); fns = set(fns)
    while True:
        add = set()
        for c, hs in runo.items():
            if c in rerun:
                add |= hs & fns
            elif c in fns and hs & rerun:
                add.add(c)
        if add <= rerun:
            return rerun
        rerun |= add
