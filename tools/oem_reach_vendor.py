#!/usr/bin/env python3
"""oem_reach_vendor.py KO GRAPH.tsv: vendor-exact reachability among the lifted functions (openimp #539; PFX as oem_reach.py).
Edges from vendor relocations (callee/address-taken per vendor function); roots = 'root' rows of GRAPH.tsv
(our live C entries).  Prints L_ functions live in graph.py but unreachable in the vendor graph."""
import sys, bisect, re
from elftools.elf.elffile import ELFFile
from elftools.elf.relocation import RelocationSection
e = ELFFile(open(sys.argv[1], 'rb')); syms = list(e.get_section_by_name('.symtab').iter_symbols()); secs = list(e.iter_sections())
fn = {}
for s in syms:
    if s['st_info']['type'] == 'STT_FUNC' and isinstance(s['st_shndx'], int): fn.setdefault(s['st_shndx'], []).append((s['st_value'], s['st_size'], s.name))
for k in fn: fn[k].sort()
def at(sec, off):
    l = fn.get(sec, []); i = bisect.bisect_right([a for a, _, _ in l], off) - 1
    return l[i][2] if i >= 0 and off < l[i][0] + l[i][1] else None
edges = {}
for rs in secs:
    if not isinstance(rs, RelocationSection): continue
    tsec = rs['sh_info']; data = secs[tsec].data() if secs[tsec]['sh_type'] != 'SHT_NOBITS' else b''; pend = None
    for r in rs.iter_relocations():
        s = syms[r['r_info_sym']]; t = r['r_info_type']; off = r['r_offset']
        if s['st_info']['type'] == 'STT_SECTION':
            if not isinstance(s['st_shndx'], int): continue
            w = int.from_bytes(data[off:off+4], 'little') if data else 0
            if t == 2: add = w
            elif t == 4: add = (w & 0x3ffffff) << 2
            elif t == 5: pend = w & 0xffff; continue
            elif t == 6: add = ((pend or 0) << 16) + ((w & 0xffff) ^ 0x8000) - 0x8000
            else: continue
            name = at(s['st_shndx'], add)
        else: name = s.name
        src = at(tsec, off) if secs[tsec].name.startswith('.text') else None
        if name and src: edges.setdefault(src, set()).add(name)
import os
L = lambda v: os.environ.get('PFX', 'L') + '_' + re.sub(r'\.', '_', v)
rows = [l.rstrip('\n').split('\t') for l in open(sys.argv[2])]
ours = {r[0] for r in rows}; live = {r[0] for r in rows if r[2] == '1'}; roots = {r[0] for r in rows if r[3] == 'root'}
v2l = {}
for sec in fn.values():
    for _, _, n in sec:
        if L(n) in ours: v2l[n] = L(n)
l2v = {b: a for a, b in v2l.items()}
seen = set(); stk = [l2v[r] for r in roots if r in l2v]
while stk:
    f = stk.pop()
    if f in seen: continue
    seen.add(f); stk.extend(x for x in edges.get(f, ()) if x in v2l)
vl = {v2l[x] for x in seen}
print('no vendor name:', ' '.join(sorted(ours - set(l2v))))
print('graph-live but vendor-unreachable:', ' '.join(sorted((live - vl) & set(l2v))))
print('vendor-reachable but graph-dead:', ' '.join(sorted(vl - live)))
