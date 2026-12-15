#!/usr/bin/env python3
"""crc_cmp_1435.py GOT VENDOR EXCEPTIONS NAME   (openimp #1435, beyond vendor, user OK 2026-12-15)

Compares a host run against frozen vendor results line by line.  EXCEPTIONS lists "<line> <our result>" for the
states where the vendor knot search read knot[-1] (the word in front of the knot table) and ours clamps to knot 0:
there ours must give the listed (defined) result and the vendor line must differ; every other line must equal the
vendor.  Prints "FAIL: NAME differs from the vendor (N states)" on a mismatch (exit 1).
"""
import sys
got, ven = open(sys.argv[1]).read().split('\n'), open(sys.argv[2]).read().split('\n')
exc = {}
for l in open(sys.argv[3]):
    if l.strip() and not l.startswith('#'):
        n, v = l.rstrip('\n').split(' ', 1); exc[int(n)] = v
bad = 0
if len(got) != len(ven): bad += abs(len(got) - len(ven)) or 1
for i, (g, v) in enumerate(zip(got, ven), 1):
    if i in exc:
        bad += g != exc[i] or v == exc[i]
    else:
        bad += g != v
if bad:
    print('FAIL: %s differs from the vendor (%d states)' % (sys.argv[4], bad)); sys.exit(1)
print('%s: %d states vendor-equal, %d knot-0 states (#1435) defined' % (sys.argv[4], len(ven) - len(exc) - 1, len(exc)))
