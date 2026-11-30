#!/usr/bin/env python3
"""oracle_book.py SOC AUTO_DIR TESTS_DIR OUT_DIR: book vendor-proven functions (openimp #539).
Reads AUTO_DIR/*.result.tsv (oracle_auto.py: only verdict PROVEN = non-empty compare, >= 1 mutant dead, coverage
counted) and the PROVES= lists of tests/<soc>_binoracle/*.conf; writes OUT_DIR/proven.tsv (function<TAB>token) and
OUT_DIR/evidence_<soc>.tsv (same, fed to delift_all.py --evidence-extra through run_all.sh)."""
import glob, os, re, sys
soc, auto, tests, out = sys.argv[1:5]
rows = {}
for f in sorted(glob.glob(auto + '/*.result.tsv')):
    unit = os.path.basename(f).split('.')[0]
    for ln in open(f):
        c = ln.rstrip('\n').split('\t')
        if c[1] == 'PROVEN':
            rows[c[0]] = 'oracle-auto:%s:cov=%s/%s:mut=%s' % (unit, c[4], c[3], c[6])
for f in sorted(glob.glob('%s/%s_binoracle/*.conf' % (tests, soc))):
    m = re.search(r"^PROVES='([^']*)'", open(f).read(), re.M)
    for fn in (m.group(1).split() if m else []):
        rows.setdefault(fn, 'oracle-block:' + os.path.basename(f)[:-5])
with open(out + '/proven.tsv', 'w') as p, open('%s/evidence_%s.tsv' % (out, soc), 'w') as e:
    for fn, tok in sorted(rows.items()):
        p.write('%s\t%s\n' % (fn, tok)); e.write('%s\trefc:%s\n' % (fn, tok.split(':')[0] + ':' + tok.split(':')[1]))
print(len(rows), 'functions booked')
