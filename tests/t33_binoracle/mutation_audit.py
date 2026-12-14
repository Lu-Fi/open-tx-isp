#!/usr/bin/env python3
"""Static guard (openimp #1447): every mutation text of a t33_binoracle block must occur in its driver/t32 header,
and its first occurrence must not sit in a comment (the mutation would silently change nothing, or run.sh would fail
with 'text not found' only when the nightly oracle reaches that block).  No vendor module needed.
usage: mutation_audit.py [--check]"""
import glob, os, re, sys

H = os.path.dirname(os.path.abspath(__file__)); DRV = os.path.join(H, '..', '..', 'driver', 't32')
bad = 0; n = 0


def entries():
    for c in sorted(glob.glob(os.path.join(H, '*.conf'))):
        m = re.search(r"^MUTATIONS='(.*?)'", open(c).read(), re.S | re.M)
        if m:
            for i, l in enumerate([x for x in m.group(1).split('\n') if x.strip()], 1):
                f, a, _ = l.split('|', 2); yield os.path.basename(c), i, f, a
    for c in sorted(glob.glob(os.path.join(H, '*.sh'))):
        m = re.search(r"<<'M'\n(.*?)\nM\n", open(c).read(), re.S)
        if not m:
            continue
        for i, l in enumerate([x for x in m.group(1).split('\n') if x.strip()], 1):
            p = l.split('@')
            if len(p) > 3 and not p[0].endswith('.h'):
                p = p[1:]               # lceev.sh: <mode>@<header>@<from>@<to>
            yield os.path.basename(c), i, p[0], p[1].replace('\\n', '\n')


for blk, i, f, a in entries():
    n += 1; p = os.path.join(DRV, f)
    if not os.path.exists(p):
        print('%s mutation %d: header %s missing' % (blk, i, f)); bad += 1; continue
    t = open(p).read(); k = t.find(a)
    if k < 0:
        print('%s mutation %d: text not found in %s: %r' % (blk, i, f, a[:70])); bad += 1; continue
    ls = t.rfind('\n', 0, k) + 1; line = t[ls:t.find('\n', k)].lstrip()
    if line.startswith(('/*', '//', '* ')) or line == '*':
        print('%s mutation %d: first occurrence is in a comment of %s: %r' % (blk, i, f, line[:70])); bad += 1
print('t33 mutation_audit: %d mutations, %d bad' % (n, bad))
sys.exit(1 if bad else 0)
