#!/usr/bin/env python3
"""Move driver files into subfolders and rewrite the paths (no code changes).
usage: layout_move.py <repo> moves   <map.tsv>...   git mv every line (old<TAB>new)
       layout_move.py <repo> rewrite <map.tsv>...   fix #include paths and file-name tokens (tracked text files)
Run both with the same maps; commit 'moves' alone first (git shows renames), then 'rewrite'.
Rules of rewrite:
 - #include "path": resolved against the OLD directory of the including file; if it names a moved file or an
   unmoved file whose relative path changed (the includer moved), the path is rebuilt from the NEW directory.
 - other text: tx_isp_<soc>_<name>.<c|h|o> -> <folder>/<name>.<c|h|o> (the path before the token stays).
 - CHANGELOG.md, driver/*/audit and *.json/*.csv are history and stay as they are."""
import os, re, subprocess, sys
repo, mode = sys.argv[1], sys.argv[2]
moves = {}
for mp in sys.argv[3:]:
    for l in open(mp):
        if l.startswith('#') or not l.strip(): continue
        o, n = l.rstrip('\n').split('\t')[:2]
        moves[o] = n
new2old = {v: k for k, v in moves.items()}
if mode == 'moves':
    for o, n in moves.items():
        os.makedirs(os.path.dirname(os.path.join(repo, n)), exist_ok=True)
        subprocess.check_call(['git', '-C', repo, 'mv', o, n])
    sys.exit(0)
# rewrite: the tree is already moved; "old file list" = current names mapped back
cur = subprocess.check_output(['git', '-C', repo, 'ls-files'], text=True).split('\n')
cur = [c for c in cur if c]
old_of = {c: new2old.get(c, c) for c in cur}
cur_of = {o: c for c, o in old_of.items()}
tok = {}  # (soc, 'ae.c') -> 'algo/ae.c'
for o, n in moves.items():
    m = re.fullmatch(r'driver/(t\d+)/tx_isp_(t\d+)_(.+)', o)
    if m and m.group(1) == m.group(2):
        rel = n[len('driver/%s/' % m.group(1)):]
        tok[(m.group(1), m.group(3))] = rel
        if rel.endswith('.c'): tok[(m.group(1), m.group(3)[:-2] + '.o')] = rel[:-2] + '.o'
tokre = re.compile(r'\btx_isp_(t\d+)_([a-z_0-9]+\.[cho])\b')
incre = re.compile(r'^(\s*#\s*include\s+")([^"]+)(")')
skip = re.compile(r'(^CHANGELOG\.md$|^driver/t\d+/audit/|\.(json|csv|ko|bin|png|o)$|^external/|^\.)')
def tokfix(line):
    def r(m):
        v = tok.get((m.group(1), m.group(2)))
        return v if v else m.group(0)
    return tokre.sub(r, line)
changed = 0
for c in cur:
    if skip.search(c): continue
    p = os.path.join(repo, c)
    try: data = open(p, encoding='utf-8').read()
    except Exception: continue
    od, nd = os.path.dirname(old_of[c]), os.path.dirname(c)
    out = []
    for line in data.split('\n'):
        m = incre.match(line)
        if m:
            tgt = os.path.normpath(os.path.join(od, m.group(2)))
            if tgt in cur_of:
                newp = os.path.relpath(cur_of[tgt], nd)
                if newp != m.group(2):
                    line = m.group(1) + newp + m.group(3) + line[m.end():]
                out.append(line); continue
        out.append(tokfix(line))
    nd_ = '\n'.join(out)
    if nd_ != data:
        open(p, 'w', encoding='utf-8').write(nd_); changed += 1
print('rewrote', changed, 'files')
