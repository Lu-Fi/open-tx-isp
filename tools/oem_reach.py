#!/usr/bin/env python3
"""oem_reach.py INC OUT.tsv OTHER_SRC...: source-level call graph of a lifted OEM .inc (openimp #539; PFX=L|LA|LD).
Edges F->G: G named (call or &G) in the body of F, or a stock address constant (hi + offset) inside G in the vamap.  The dispatcher body and the vamap do not count
(they name every entry).  Roots: L_ names in OTHER_SRC and in inc text outside function bodies
(except lift_vamap / L_dispatch).  Prints dead list."""
import re, sys, os
P = os.environ.get('PFX', 'L')
inc, out = sys.argv[1:3]; other = sys.argv[3:]
CM = re.compile(r'/\*.*?\*/|//[^\n]*', re.S)
src = open(inc, errors='replace').read()
lines = src.split('\n')
defre = re.compile(r'^(?:static\s+)?(?:noinline\s+|__maybe_unused\s+|__attribute__\(\([^)]*\)\)\s+)*(?:uint64_t|uint32_t|void|int|u32|s32)\s+\**(' + P + r'_\w+)\s*\([^;]*$')
bodies = {}; outside = []; i = 0; n = len(lines)
while i < n:
    m = defre.match(lines[i])
    if m and not lines[i].rstrip().endswith(';'):
        name = m.group(1); depth = 0; started = False; body = []
        while i < n:
            l = lines[i]; body.append(l)
            depth += l.count('{') - l.count('}')
            if '{' in l: started = True
            i += 1
            if started and depth <= 0: break
        bodies[name] = '\n'.join(body)
        continue
    outside.append(lines[i]); i += 1
# drop lift_vamap table from outside text
ot = CM.sub('', '\n'.join(outside))
ot = re.sub(r'lift\w*_vamap\[\]\s*=\s*\{.*?\n\};', '', ot, flags=re.S)
ot = re.sub(r'^static [^\n]*\b' + P + r'_\w+\([^\n]*\);\s*$', '', ot, flags=re.M)  # prototypes
names = set(bodies)
vam = []
for m in re.finditer(r'\{ (0x[0-9a-f]+)u, (\d+)u, [^\n]*?&(' + P + r'_\w+) ', src): vam.append((int(m.group(1), 16), int(m.group(2)), m.group(3)))
def varefs(b):
    his = {int(h, 16) for h in re.findall(r'\((0x[0-9a-f]{3,4}0000)u\)', b)} | {0}
    offs = {int(o) for o in re.findall(r'LIFT_XLATE\(r_\w+ \+ \(uint32_t\)(-?\d+)\)', b)}
    offs |= {int(o) for o in re.findall(r'\(r_\w+ \+ \(uint32_t\)(-?\d+)\)', b)}
    raw = {int(h, 16) for h in re.findall(r'(0x2[0-9a-f]{6})u', b)}
    cand = {(h + o) & 0xffffffff for h in his for o in offs} | raw
    return {n for va, sz, n in vam if va in cand}
ref = {f: (set(re.findall(r'\b' + P + r'_\w+\b', b)) | varefs(b)) & names - {f} for f, b in bodies.items() if f != P + '_dispatch'}
roots = set(re.findall(r'\b' + P + r'_\w+\b', ot)) & names
words = set()
for f in other: words |= set(re.findall(r'\b' + P + r'_\w+\b', CM.sub('', open(f, errors='replace').read())))
roots |= words & names
roots.discard(P + '_dispatch')
seen = set(); stk = list(roots)
while stk:
    f = stk.pop()
    if f in seen: continue
    seen.add(f); stk.extend(ref.get(f, ()))
with open(out, 'w') as o:
    for f in sorted(names):
        o.write('%s\t%d\t%d\t%s\n' % (f, bodies[f].count('\n') + 1, f in seen, 'root' if f in roots else ''))
dead = sorted(names - seen - {P + '_dispatch'})
print('%d fns, %d roots, %d live, %d dead (%d lines)' % (len(names), len(roots), len(seen), len(dead), sum(bodies[f].count('\n') + 1 for f in dead)))
print('roots:', ' '.join(sorted(roots)))
print('dead:', ' '.join(dead))
if os.environ.get('WHY'):
    for w in os.environ['WHY'].split(','):
        print(w, '<-', ' '.join(sorted(f for f, r in ref.items() if w in r and f in seen)), '(root)' if w in roots else '',
              '[va]' if any(w in varefs(bodies[f]) and w not in set(re.findall(r'\b' + P + r'_\w+\b', bodies[f])) for f in ref if w in ref[f]) else '')
