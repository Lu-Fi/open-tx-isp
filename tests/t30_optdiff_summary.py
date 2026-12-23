#!/usr/bin/env python3
# t30_optdiff_summary.py RUN.ALL BASELINE NOCMP_BASELINE: summary of tests/t30_optdiff.sh (openimp #274, #1833); rc 1 on a
# new hit or a new uncompared function.  Selftest: tests/check_t30_optdiff_summary_1833.sh.
import os, re, sys
cur = None; hits = {}; crash = set(); okn = {}
for l in open(sys.argv[1]):
    if not l.startswith(" "):
        cur = l.split()[0] if l.strip() else None
        if cur and "CRASH(emulator)" in l: crash.add(cur)
        m = re.search(r" ok=(\d+) ", l)
        if cur and m: okn[cur] = max(okn.get(cur, 0), int(m.group(1)))
        continue
    m = re.match(r"\s+(UNINIT_A|UNINIT_B|OPT) seed(\d+) ", l)
    if m and cur: hits.setdefault(cur, set()).add(m.group(1))
base = {l.split()[0] for l in open(sys.argv[2]) if l.strip() and not l.startswith("#")}
new = sorted(set(hits) - base)
# #1833: a function that crashed the emulator or had no valid seed (ok=0) was NOT compared: list it; with the
# baseline tests/t30_optdiff_nocmp.txt a NEW uncompared function fails like a new hit
nofn = set(okn) | crash; zero = {f for f in okn if okn[f] == 0} - crash
crash -= {f for f in okn if okn[f] > 0}       # a restarted shard that later compared the function
nocmp = crash | zero
print("t30_optdiff: %d functions, %d compared (>= 1 valid seed), %d emulator crash, %d no valid seed; %d with hits, %d baseline, %d new" % (
    len(nofn), len(nofn - nocmp), len(crash), len(zero), len(hits), len(base & set(hits)), len(new)))
if crash: print("not compared (emulator crash): " + " ".join(sorted(crash)))
if zero: print("not compared (no valid seed): " + " ".join(sorted(zero)))
for f in new: print("NEW %s %s" % (f, ",".join(sorted(hits[f]))))
gone = sorted(base - set(hits))
if gone: print("baseline entries without a hit now (remove after review): " + " ".join(gone))
nb = set()
if os.path.exists(sys.argv[3]): nb = {l.split()[0] for l in open(sys.argv[3]) if l.strip() and not l.startswith("#")}
else: print("t30_optdiff: no baseline %s: every uncompared function counts as NEW" % sys.argv[3])
newnc = sorted(nocmp - nb)
for f in newnc: print("NEW-UNCOMPARED %s" % f)
sys.exit(1 if new or newnc else 0)
