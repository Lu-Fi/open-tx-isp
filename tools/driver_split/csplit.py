#!/usr/bin/env python3
"""csplit.py: cut a C file into top-level chunks (comment + item), no compiler needed.
Chunk: kind(func|group|var|type|proto|pp|region|other) name line0 line1 text body_at.
group = #if region that only holds functions; region = #if region with other things in it."""
import re, sys
TOK = re.compile(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|\n|[{}();=\[\]]|[A-Za-z_]\w*|[^\s\w]|\d\w*|[ \t\r\f]+', re.S)
PP = re.compile(r'[ \t]*#[ \t]*(\w+)(?:\\\n|/\*.*?\*/|[^\n])*', re.S)
ATTR = {'__init','__exit','__maybe_unused','__used','__attribute__','__always_inline','noinline','__must_check'}

class Item:  # one top-level item inside a chunk
    __slots__ = 'kind name s e body params'.split()

def scan(t):
    """yield (kind,start,end,tok) for tokens, pp directives as one token"""
    i, bol, n = 0, True, len(t)
    while i < n:
        if bol:
            m = PP.match(t, i)
            if m:
                yield 'pp', i, m.end(), m.group(1)
                i = m.end(); bol = False; continue
        m = TOK.match(t, i)
        if not m:
            yield 'x', i, i+1, t[i]; i += 1; bol = False; continue
        s = m.group(0); i = m.end()
        if s == '\n': bol = True; yield 'nl', m.start(), i, s; continue
        if s[0] in ' \t\r\f': continue
        if s.startswith(('/*', '//')): yield 'com', m.start(), i, s; continue
        bol = False
        yield 'tok', m.start(), i, s

def items(t, a=0, b=None):
    """top-level items of t[a:b] -> list of Item; pp directives are items of their own. Comments skipped."""
    out = []; depth = par = 0; cur = None; cond = []
    head = []; eq = False; body = None; isf = False
    def fin(e):
        nonlocal cur, head, eq, body, isf
        it = Item(); it.s = cur; it.e = e; it.body = body; it.params = None
        it.kind, it.name = kind_of(head, eq, body is not None, isf)
        out.append(it); cur = None; head = []; eq = False; body = None; isf = False
    for k, s, e, tok in scan(t[a:b]):
        s += a; e += a
        if k in ('nl', 'com'): continue
        if k == 'pp':
            if tok in ('if', 'ifdef', 'ifndef'): cond.append((depth, par))
            elif tok in ('else', 'elif') and cond: 
                if cur is not None: depth, par = cond[-1]
            elif tok == 'endif' and cond: cond.pop()
            if cur is None:
                it = Item(); it.kind = 'pp'; it.name = tok; it.s = s; it.e = e; it.body = None; it.params = None; out.append(it)
            continue
        if cur is None:
            if tok == ';': 
                if out: out[-1].e = e   # stray semicolon belongs to the item before
                continue
            cur = s
        if tok == '{':
            if depth == 0 and par == 0 and body is None: body = s; isf = is_func(head, eq)
            depth += 1
        elif tok == '}':
            depth -= 1
            if depth == 0 and par == 0 and body is not None and isf: fin(e); continue
        elif tok == '(' : par += 1
        elif tok == ')' : par -= 1
        elif tok == ';' and depth == 0 and par == 0: fin(e); continue
        elif tok == '=' and depth == 0 and par == 0: eq = True
        if depth == 0 or (body is None): head.append(tok)
        if depth == 0 and par == 0 and body is None and tok == ')' and len(head) > 2 and head[1] == '(' and re.match(r'\s*\n', t[e:e+40]) and re.match(r'(module_\w+|[A-Z][A-Z0-9_]+)$', head[0]) and not re.match(r'\s*;', t[e:e+40]): fin(e)
    if cur is not None: fin(b if b is not None else len(t))
    return out

def is_func(head, eq):
    if eq or not head: return False
    h = head[:]
    while h and h[-1] in ATTR: h.pop()
    return bool(h) and h[-1] == ')' and h[0] not in ('typedef',)

def name_before_paren(h):
    d = 0
    # skip __attribute__((...)), take the identifier before the LAST depth-0 '(' group that is a parameter list
    i = 0; cand = None
    while i < len(h):
        if h[i] == '__attribute__' or h[i] in ('__aligned', '__section'):
            i += 1; d = 0
            while i < len(h):
                d += (h[i] == '(') - (h[i] == ')'); i += 1
                if d == 0: break
            continue
        if h[i] == '(' :
            if i + 2 < len(h) and h[i+1] == '*': cand = next((x for x in h[i+2:] if re.match(r'[A-Za-z_]', x)), None)
            elif i and re.match(r'[A-Za-z_]\w*$', h[i-1]): cand = h[i-1]
            return cand
        i += 1
    return cand

def strip_attr(h):
    o = []; i = 0
    while i < len(h):
        if h[i] == '__attribute__' and i + 1 < len(h) and h[i+1] == '(':
            d = 0; i += 1
            while i < len(h):
                d += (h[i] == '(') - (h[i] == ')'); i += 1
                if d == 0: break
            continue
        o.append(h[i]); i += 1
    return o

def last(h):
    while len(h) > 2 and re.match(r'[A-Z][A-Z0-9_]+$', h[-1]) and h[-2] not in ('char', 'int', 'short', 'long', 'unsigned', 'u8', 'u16', 'u32', 's32', 'uint8_t', 'uint16_t', 'uint32_t', 'int32_t'): h = h[:-1]   # section / attribute macro behind the name
    return h[-1] if h else ''

def kind_of(head, eq, hasbody, isf=False):
    if not isf: head = strip_attr(head)
    ids = [x for x in head if re.match(r'[A-Za-z_]', x)]
    if not ids: return 'other', ''
    if isf: return 'func', name_before_paren(head)
    if head[0] == 'typedef': return 'type', ids[-1]
    if re.match(r'(module_|MODULE_|EXPORT_|early_param|core_param)', head[0]):
        return 'attach', ids[1] if len(ids) > 1 else ids[0]
    if re.match(r'(DEFINE_|DECLARE_|LIST_HEAD|static_assert|_Static_assert|BUILD_BUG)', head[0]) or (len(ids) > 1 and re.match(r'(DEFINE_|DECLARE_|LIST_HEAD)', ids[1])):
        m = [x for x in ids if not re.match(r'(static|DEFINE_|DECLARE_|LIST_HEAD|static_assert|_Static_assert)', x)]
        return ('var' if 'assert' not in head[0] else 'other'), (m[0] if m else '')
    st = [x for x in head if x not in '*{}']
    if '__attribute__' in st: st = st[:st.index('__attribute__')]
    if not eq and ids[0] in ('struct', 'union', 'enum') and len([x for x in st if x not in (';',)]) <= 2: return 'type', ids[1] if len(ids) > 1 else ''
    if eq or hasbody:   # variable with initialiser / struct with declarator
        h = head[:head.index('=')] if '=' in head else head
        if '(' in h and '*' in h[h.index('('):h.index('(')+2]: return 'var', name_before_paren(h)
        if '[' in h: h = h[:h.index('[')]
        h = [x for x in h if re.match(r'[A-Za-z_]', x) and x not in ATTR]
        return 'var', last(h)
    h = head
    if '(' in h and '[' not in h[:h.index('(')]:
        k = h.index('(')
        if k and h[k-1] == '__attribute__' and '(' not in h[:k-1]:
            x = [y for y in h[:k-1] if re.match(r'[A-Za-z_]', y)]; return 'var', x[-1] if x else ''
        if k + 1 < len(h) and h[k+1] == '*': return 'var', name_before_paren(h)
        if k == 1 and h[0].isupper(): return 'other', h[0]   # macro invocation
        return 'proto', name_before_paren(h)
    if h[0] == 'extern': return 'proto', [x for x in (h[:h.index('[')] if '[' in h else h) if re.match(r'[A-Za-z_]', x)][-1]
    if '[' in h: h = h[:h.index('[')]
    h = [x for x in h if re.match(r'[A-Za-z_]', x) and x not in ATTR]
    return 'var', last(h)

class Chunk:
    __slots__ = 'kind name names s e l0 l1 items'.split()

ID = re.compile(r'[A-Za-z_]\w*')
TRUE = set()  # macros the Kbuild always defines: their #if regions are not atomic (the lines themselves stay)

def chunks(t):
    """cover t completely: chunk = leading white space/comments + item (or whole depth-0 #if region)"""
    its = items(t); out = []; pos = 0; i = 0; line = 1
    def add(kind, name, names, e, sub):
        nonlocal pos, line
        # trailing comment on the same line belongs to the item
        m = re.compile(r'[ \t]*(/\*[^\n]*?\*/|//[^\n]*)?[ \t]*(\n|$)').match(t, e)
        if m: e = m.end()
        c = Chunk(); c.kind, c.name, c.names, c.s, c.e, c.items = kind, name, names, pos, e, sub
        c.l0 = line; line += t.count('\n', pos, e); c.l1 = line - 1 if t[e-1:e] == '\n' else line
        pos = e; out.append(c)
    while i < len(its):
        it = its[i]
        if it.kind == 'pp' and it.name == 'ifdef' and t[it.s:it.e].split()[-1] in TRUE: add('pp', it.name, [], it.e, [it]); i += 1; continue
        if it.kind == 'pp' and it.name in ('if', 'ifdef', 'ifndef'):
            d = 0; j = i
            while j < len(its):
                if its[j].kind == 'pp':
                    d += its[j].name in ('if', 'ifdef', 'ifndef'); d -= its[j].name == 'endif'
                if d == 0: break
                j += 1
            sub = its[i:j+1]; fn = [x.name for x in sub if x.kind == 'func']
            oth = [x for x in sub if x.kind not in ('func', 'attach') and not (x.kind == 'pp' and x.name in ('if', 'ifdef', 'ifndef', 'else', 'elif', 'endif'))]
            add('group' if fn and not oth else 'region', fn[0] if fn else '', fn, sub[-1].e, sub); i = j + 1; continue
        add(it.kind, it.name, [it.name] if it.kind == 'func' else [], it.e, [it]); i += 1
    if pos < len(t): add('tail', '', [], len(t), [])
    assert ''.join(t[c.s:c.e] for c in out) == t
    return out

def skeleton(t, c):
    """chunk text with every function body replaced by ';' (leading comment dropped)"""
    o = []; p = c.items[0].s
    for it in c.items:
        if it.kind == 'func': o.append(t[p:it.body].rstrip() + ';'); p = it.e
    o.append(t[p:c.e])
    return ''.join(o)

if __name__ == '__main__':
    t = open(sys.argv[1], encoding='latin-1').read(); from collections import Counter
    cs = chunks(t); print(Counter(c.kind for c in cs))
    for c in cs:
        if c.kind in ('region', 'other', 'group') and c.l1 - c.l0 > 3 or '-v' in sys.argv: print(c.kind, c.name, c.l0, c.l1, len(c.names))
