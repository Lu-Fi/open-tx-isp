#!/usr/bin/env python3
"""split_units.py <driver dir> <soc> <file.c> <map.tsv> [--themes a,b,..] [--only-list]

Cut one big driver file into compile units, one per theme.  Moves text only: a function body is never changed.
  tx_isp_<soc>_<theme>.c  functions of the theme, the variables it owns, types / macros / headers only it uses
  tx_isp_<soc>_int.h      what more than one unit uses: headers, types, macros, prototypes, extern variables
A function or variable that another unit uses loses its `static`, nothing is renamed.  Themes that are not in --themes
stay in the big file.  The map is `theme<TAB>function`.
A variable belongs to the unit with the most functions that use it."""
import sys, os, re, argparse
from collections import defaultdict, OrderedDict
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import csplit
ID = csplit.ID
a = argparse.ArgumentParser(); a.add_argument('base'); a.add_argument('soc'); a.add_argument('file'); a.add_argument('map')
a.add_argument('--themes', default=''); a.add_argument('--desc', default=''); a.add_argument('--inline-max', type=int, default=0, help='a longer inline function with one caller becomes a normal one'); a.add_argument('--only-in', default='', help='header=theme: a header that defines data, for one unit only'); a.add_argument('--shared', default='', help='macro in front of a once static function that another unit uses: static when all units are one compile unit, else extern'); a.add_argument('--top', default='', help='theme=file: text that stands before int.h in this unit'); a = a.parse_args()
soc, REST = a.soc, os.path.basename(a.file); INT = f'tx_isp_{soc}_int.h'; d = os.path.dirname(a.file)
tgt = {}
for l in open(a.map):
    if l.strip() and l[0] != '#': th, fnn = l.rstrip('\n').split('\t'); tgt[fnn] = th
themes = a.themes.split(',') if a.themes else sorted(set(tgt.values()))
unit_of = lambda th: f'tx_isp_{soc}_{th}.c' if th in themes else REST
desc = dict(l.rstrip('\n').split('\t') for l in open(a.desc)) if a.desc else {}
t = open(a.file, encoding='latin-1').read()
STR = re.compile(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"', re.S)
KW = set('char int void long short unsigned signed static const if else for while do return switch case break struct union enum volatile float double sizeof goto inline extern register default'.split())
DECL = re.compile(r'(?:^|[;{}(,]|\bfor\s*\()\s*(?:(?:const|static|volatile|register|unsigned|signed|long|short|struct|union|enum)\s+)*([A-Za-z_]\w*)[\s*]+(?:const\s+)?([A-Za-z_]\w*)\s*(?=[;,=\[)])')
TYPE = re.compile(r'(\w+_t|[us](8|16|32|64)|bool|void|char|short|int|long|unsigned|signed|float|double)$')   # `a * b` in an expression is no declaration
def words(s): return set(ID.findall(re.sub(r'(?:->|\.)\s*[A-Za-z_]\w*', ' ', STR.sub(' ', s)))) - KW
def fwords(it):
    """words of a function without members and local names; a type or macro name counts even if a local has it too"""
    h, b = STR.sub(' ', t[it.s:it.body]), STR.sub(' ', t[it.body:it.e])
    loc = {m.group(2) for x in (h[h.find('('):], b) for m in DECL.finditer(x) if TYPE.match(m.group(1)) or re.search(r'\b(struct|union|enum)\s+\w+[\s*]', m.group(0))}
    return (words(h) | words(b)), loc

cs = csplit.chunks(t); fn = {}; var = defaultdict(list); hdr = []   # hdr: chunks that may go to int.h or to one unit
code = lambda c: t[c.items[0].s:c.e] if c.items else ''
isext = lambda c: 'extern' in code(c).split('=')[0].split()
switch = {}; alt = set(); names = {}   # chunk index -> names it provides (types, macros, headers)
def decls(s):   # what a type definition provides
    s = STR.sub(' ', s); n = set(re.findall(r'\b(?:struct|union|enum)\s+(\w+)\s*[{;]', s)); m = re.match(r'\s*typedef\b', s)
    if m: q = re.search(r'\(\s*\*\s*(\w+)\s*\)', s); n.add(q.group(1) if q and '{' not in s else ID.findall(s)[-1])
    for e in re.finditer(r'\benum\b[^{;]*\{([^}]*)\}', s): n |= set(re.findall(r'(?:^|,)\s*(\w+)', e.group(1)))
    return n
def header_names(f, seen):
    p = next((q for q in (os.path.join(d, f), os.path.join(a.base, 'include', f)) if os.path.exists(q)), None)
    if not p or p in seen: return set()
    seen.add(p); s = open(p, encoding='latin-1').read(); n = set()
    for c in csplit.chunks(s):
        for it in c.items:
            x = s[it.s:it.e]
            if it.kind == 'pp':
                m = re.match(r'[ \t]*#[ \t]*(define|include)[ \t]+(\S+)', x)
                if m and m.group(1) == 'define': n.add(ID.match(m.group(2)).group(0))
                elif m and m.group(2)[0] == '"': n |= header_names(os.path.join(os.path.dirname(p), m.group(2).strip('"')) if os.path.isabs(p) else os.path.relpath(os.path.join(os.path.dirname(p), m.group(2).strip('"')), d), seen)
            elif it.kind == 'type': n |= decls(x)
            elif it.name: n.add(it.name)
    return n
W = {}; loc = {}
for i, c in enumerate(cs):
    W[i] = words(code(c)); loc[i] = set()
    if c.kind in ('func', 'group'):
        fw = [fwords(x) for x in c.items if x.kind == 'func']; W[i] = set().union(*[x[0] for x in fw]); loc[i] = set.intersection(*[x[1] for x in fw])
        for n in c.names: fn[n] = i
    elif c.kind == 'var' and c.name and not isext(c):
        for n in [c.name] + re.findall(r',\s*(\w+)\s*(?=[\[,;])', code(c).split('=')[0] if '{' not in code(c) else ''): var[n].append(i)
    elif c.kind == 'type': names[i] = decls(code(c)); hdr.append(i)
    elif c.kind == 'pp':
        m = re.match(r'[ \t]*#[ \t]*(\w+)[ \t]+(\S+)', code(c))
        if m.group(1) == 'define': names[i] = {ID.match(m.group(2)).group(0)}
        elif m.group(1) == 'include': names[i] = header_names(m.group(2).strip('"'), set())
        else: sys.exit(f'line {c.l0}: #{m.group(1)} not handled')
        hdr.append(i)
    elif c.kind == 'region':
        # a debug switch: `#ifdef X / #define v 0 / #else / static int v; / #endif` is shared, `#ifndef X / module_param(v..) / #endif` owns v
        v = [x.name for x in c.items if x.kind == 'var']; at = [x for x in c.items if x.kind == 'attach']
        oth = [x for x in c.items if x.kind != 'pp' or x.name not in ('if', 'ifdef', 'ifndef', 'else', 'elif', 'endif')]
        if len(v) > 1 and len(set(v)) == 1 and len(oth) == len(v):   # one variable, a form per chip or kernel
            c.kind, c.name = 'var', v[0]; alt.add(i); var[v[0]].append(i)
        elif oth and all(x.kind == 'pp' and x.name == 'error' for x in oth): c.kind = 'glue'   # stays with the function behind it
        elif oth and all(x.kind == 'proto' or x.kind == 'pp' and x.name in ('define', 'include') for x in oth):   # one name, a form per chip or kernel
            c.kind = 'type'; hdr.append(i); names[i] = {x.name for x in oth if x.kind == 'proto'}
            for x in oth:
                m = re.match(r'[ \t]*#[ \t]*(define|include)[ \t]+(\S+)', t[x.s:x.e])
                if m: names[i] |= {ID.match(m.group(2)).group(0)} if m.group(1) == 'define' else header_names(m.group(2).strip('"'), set())
        elif len(v) == 1 and not at: names[i] = {v[0]}; hdr.append(i); switch[v[0]] = [i]
        elif at and at[0].name in switch and not v: switch[at[0].name].append(i); continue
        else: sys.exit(f'line {c.l0}: mixed #if region, not handled')
mac = [n for i in hdr if cs[i].kind == 'pp' and cs[i].items[0].name == 'define' for n in names[i]]
if len(mac) != len(set(mac)): sys.exit('macro defined twice: ' + str({n for n in mac if mac.count(n) > 1}))
if set(tgt) - set(fn): sys.exit('not in the file: ' + ' '.join(sorted(set(tgt) - set(fn))[:9]))
if set(fn) - set(tgt): sys.exit('no theme: ' + ' '.join(sorted(set(fn) - set(tgt))[:9]))
# uses: a macro or type name brings the names of its text along
prov = defaultdict(set)
for i in hdr:
    for n in names[i]: prov[n].add(i)
def closure(s, lc=frozenset()):
    """names used -> with everything the macros and types behind them use; also the header chunks they need"""
    todo = [n for n in s if not (n in lc and n not in prov)]; seen = set(todo); hs = set()
    while todo:
        for i in prov.get(todo.pop(), ()):
            hs.add(i)
            if cs[i].items[0].name == 'include': continue
            for n in W[i] - seen: seen.add(n); todo.append(n)
    return seen, hs
U = {i: closure(W[i], loc[i]) for i, c in enumerate(cs)}
home = {}
for n, i in fn.items(): home[i] = unit_of(tgt[n])
for _ in range(4):
    for n, ix in var.items():
        u = defaultdict(int)
        for j, w in list(home.items()):
            if j not in ix and n in U[j][0]: u[w] += 1
        for i in ix:
            if u: home[i] = max(sorted(u), key=u.get)
lost = [n for n, ix in var.items() if ix[0] not in home]
for n in lost:
    for i in var[n]: home[i] = REST if REST in home.values() else unit_of('module')
for i, c in enumerate(cs):   # module_param() and friends go with their variable
    if c.kind == 'attach':
        x = [home[j] for n in sorted(W[i]) for j in ([fn[n]] if n in fn else var.get(n, []))]
        if not x and cs[i-1].kind != 'attach': sys.exit(f'line {c.l0}: {code(c)[:60]} belongs to nothing')
        home[i] = x[0] if x else home[i-1]   # MODULE_PARM_DESC() of a parameter with a name of its own
for n, (i, j) in switch.items():   # the switch is defined with its parameter, in the unit that uses it most
    u = defaultdict(int)
    for k, w in home.items(): u[w] += i in U[k][1]
    home[j] = max(sorted(u), key=u.get)
for i, c in enumerate(cs):
    if c.kind == 'glue': home[i] = next(home[j] for j in range(i + 1, len(cs)) if cs[j].kind == 'func')
# who needs which name / header chunk
isinl = lambda n: re.search(r'\binline\b|__always_inline', csplit.skeleton(t, cs[fn[n]]))
while True:   # a small inline function that two units use goes into int.h as it is, with what it uses
    m = [fn[n] for n in fn if home[fn[n]] != 'INT' and isinl(n) and (not a.inline_max or t.count('\n', cs[fn[n]].items[0].s, cs[fn[n]].e) <= a.inline_max or sum(n in U[i][0] and i != fn[n] for i in home) > 1) and any(n in U[i][0] and w != home[fn[n]] for i, w in home.items())]
    for i in m: home[i] = 'INT'
    if not m: break
use = defaultdict(set); need = defaultdict(set)
for i, w in home.items():
    for n in U[i][0]: use[n].add(w)
    for h in U[i][1]: need[h].add(w)
other = [i for i, c in enumerate(cs) if c.kind == 'other']
for i in other:   # assertions and macros that define something: with what they name
    own = [x for x in U[i][1] if cs[x].items[0].name != 'include'] if 'assert' in code(cs[i]) else U[i][1]
    h = {home[fn[n]] for n in W[i] if n in fn} or (set().union(*[need[x] for x in own if need[x]]) if own else set())
    home[i] = h.pop() if len(h) == 1 else ('INT' if 'assert' in code(cs[i]) else sys.exit(f'line {cs[i].l0}: {code(cs[i])[:60]} has no owner'))
    for n in U[i][0]: use[n].add(home[i])
    for x in U[i][1]: need[x].add(home[i])
glob = {n for n, i in fn.items() if home[i] != 'INT' and use[n] - {home[i]}}; gvar = {n for n, ix in var.items() if use[n] - {home[ix[0]]}}
# what int.h itself needs: prototypes and extern declarations of shared names
protos = [(i, c) for i, c in enumerate(cs) if c.kind == 'proto' or (c.kind == 'var' and isext(c))]
def pname(c): return c.name
phome = {}
for i, c in protos:
    n = pname(c)
    if n in fn: continue
    u = use.get(n, set()); phome[i] = next(iter(u)) if len(u) == 1 else ('INT' if u else None)
for i, c in enumerate(cs):
    if (c.kind in ('func', 'group') and set(c.names) & glob) or (c.kind == 'var' and c.name in gvar) or phome.get(i) == 'INT':
        s = csplit.skeleton(t, c) if c.kind in ('func', 'group') else code(c).split('=')[0]
        for h in closure(words(s))[1]: need[h].add('INT')
    elif i in phome and phome[i]:
        for h in closure(words(code(c)))[1]: need[h].add(phome[i])
nost = lambda s: re.sub(r'(^|\n)([ \t]*)static\s+(?:inline\s+|(void|int)\s+inline\s+)?', lambda m: m.group(1) + m.group(2) + (m.group(3) + ' ' if m.group(3) else ''), s, count=1)
shd = lambda s, was: re.sub(r'(^|\n)(?=[A-Za-z_][^\n]*\()', lambda m: m.group(1) + a.shared + ' ', s, count=1) if a.shared and was else s
nl = lambda s: s if s.endswith('\n') else s + '\n'
head = []; ext = defaultdict(list); top = defaultdict(list); pro = defaultdict(list); body = OrderedDict(); dropped = []
done = set(); seen_def = defaultdict(set)
firstuse = {}; inline = []
for i in sorted(home):
    for n in W[i]:
        if n in fn and home[i] == home[fn[n]] and i < fn[n]: firstuse[n] = i   # used before its definition: prototype stays
early = defaultdict(set)   # unit -> header chunks its own prototypes need
for i, c in protos:
    n = pname(c); w = phome.get(i) if n not in fn else home[fn[n]] if n not in glob and n in firstuse else None
    if w and w != 'INT': early[w] |= closure(words(code(c)))[1]
for i, c in enumerate(cs):
    s = nl(t[c.s:c.e]).lstrip('\n') if t[c.s:c.e].strip() else ''
    if c.kind in ('func', 'group', 'var') and i in home:
        w = home[i]
        if w == 'INT': inline.append('\n' + s); continue
        b = body.setdefault(w, [])
        if i in alt and c.name in gvar: sys.exit(f'line {c.l0}: shared variable with two forms')
        g = set(c.names) & glob if c.kind != 'var' else {c.name} & gvar
        if c.kind == 'var' and not g and any(i in var[n] and n in gvar for n in var): sys.exit(f'line {c.l0}: shared variable in a list')
        if g and c.kind != 'var':
            if re.search(r'\bstatic\b', csplit.skeleton(t, c)): s = s[:len(s) - len(s.lstrip())] + s.lstrip(); k = s.rfind(code(c)[:40]); s = s[:k] + shd(nost(s[k:]), True)
            p = csplit.skeleton(t, c).lstrip('\n'); was = re.search(r'\bstatic\b', p); p = nost(nl(p))
            ext[w].append((a.shared if a.shared and was else 'extern') + ' ' + re.sub(r'\bnoinline\s+', '', p))   # `extern`: a search for the definition does not stop here
        elif g:
            k = len(t[c.s:c.items[0].s].lstrip('\n')) ; q = nost(code(c)); s = s[:k] + nl(q)
            if re.match(r'\s*(volatile\s+)?(struct|union)\s*\{', q): sys.exit(f'line {c.l0}: shared variable without a type name')
            e, dep = len(q), 0
            for j, ch in enumerate(q):
                dep += ch in '([{'; dep -= ch in ')]}'
                if (ch == '=' or ch == ';') and dep == 0: e = j; break
            x = re.sub(r'\b[A-Z]\w*_BSS\b|__attribute__\(\(section\([^)]*\)\)\)', '', q[:e]); x = re.sub(r'^\s*DEFINE_(SPINLOCK|MUTEX)\((\w+)\)', lambda m: ('spinlock_t ' if m.group(1) == 'SPINLOCK' else 'struct mutex ') + m.group(2), x)
            ext[w].append('extern ' + x.strip() + ';\n')
        b.append(('\n' if c.kind != 'var' and b else '') + s)
    elif c.kind == 'region' and i in home:
        n = next(n for n, x in switch.items() if x[1] == i); r = t[cs[switch[n][0]].s:cs[switch[n][0]].e]
        v = next(nost(r[x.s - cs[switch[n][0]].s:x.e - cs[switch[n][0]].s]) for x in cs[switch[n][0]].items if x.kind == 'var')
        k = t[c.items[0].s:c.items[0].e]; body.setdefault(home[i], []).append(s.replace(k, k.rstrip('\n') + '\n' + v, 1))
    elif c.kind == 'region': head.append(re.sub(r'\bstatic\b', 'extern', s, count=1))
    elif c.kind in ('attach', 'glue'): body.setdefault(home[i], []).append(s)
    elif c.kind == 'other': (head if home[i] == 'INT' else body.setdefault(home[i], [])).append(s)
    elif i in names:
        u = need[i]
        if a.only_in and c.items[0].name == 'include' and a.only_in.split('=')[0] in code(c): u = {unit_of(a.only_in.split('=')[1])}
        if len(u) == 1 and 'INT' not in u:
            w = next(iter(u))   # stays where it was, unless a prototype at the top of the unit needs it
            if c.items[0].name == 'include' or i in early[w]: top[w].append(s)
            else: body.setdefault(w, []).append(('\n' if c.kind == 'type' else '') + s)
        else: head.append(s)
    elif c.kind == 'proto' or c.kind == 'var':
        n = pname(c)
        if n in fn:
            if n not in glob and n in firstuse and n not in done: done.add(n); pro[home[fn[n]]].append(nl(code(c)))
        elif phome[i] is None: dropped.append(code(c).strip())
        elif (n, phome[i]) in done: pass
        else: done.add((n, phome[i])); (ext['~other units'] if phome[i] == 'INT' else pro[phome[i]]).append(nl(code(c)))
    elif s.strip(): sys.exit(f'line {c.l0}: {c.kind} {s[:60]!r} not handled')
for n, i in firstuse.items():
    if n not in glob and n not in done: pro[home[fn[n]]].append(nl(csplit.skeleton(t, cs[fn[n]]).lstrip('\n')))
title = lambda w: desc.get(w[len(f'tx_isp_{soc}_'):-2], 'the rest of the Apical firmware'); what = desc.get('what', 'Apical firmware')
G = f'TX_ISP_{soc.upper()}_INT_H'; out = {}
out[INT] = (f'/* {what} of the {desc.get("chip", soc.upper())}: what more than one tx_isp_{soc}_<theme>.c uses.  Made by tools/driver_split. */\n#ifndef {G}\n#define {G}\n\n' + (f'/* A function that was static in the SDK file: static again when the themes are one compile unit ({a.shared}), see docs/DRIVER_LAYOUT.md */\n#ifdef TX_ISP_ONE_UNIT\n#define {a.shared} static\n#else\n#define {a.shared} extern\n#endif\n\n' if a.shared else '') + ''.join(head)
    + ''.join(f'\n/* {"SDK sources (sdk/), other units" if w[0] == "~" else w} */\n' + ''.join(ext[w]) for w in sorted(ext)) + ''.join(inline) + '\n#endif\n')
for w, b in body.items():
    out[w] = (f'/* {what} of the {desc.get("chip", soc.upper())}: {title(w)} */\n#include "{INT}"\n' + ('\n' + ''.join(top[w]) if top[w] else '') + ('\n' + ''.join(pro[w]) if pro[w] else '') + '\n' + ''.join(b).lstrip('\n'))
os.remove(a.file)
for w, s in out.items(): open(f'{d}/{w}', 'w', encoding='latin-1').write((open(a.top.split('=')[1]).read() + '\n' if a.top and w == unit_of(a.top.split('=')[0]) else '') + s)
print('functions', len(fn), 'now global', len(glob), 'of these static before', sum('static' in csplit.skeleton(t, cs[fn[n]]) for n in glob), '| variables', len(var), 'shared', len(gvar), ' '.join(sorted(gvar)))
print('variables without a user:', ' '.join(lost) or '-')
print(f'dropped (nothing uses it): {len(dropped)}'); [print('  ', x[:140]) for x in dropped]
for w in sorted(out): print(f'  {out[w].count(chr(10)):6} {w}')
