#!/usr/bin/env python3
"""check_binoracle_onesided_1562.py: selftest of the t33_binoracle rule "random u32 arguments never point into memory
mapped on only one side" (openimp #1562, user OK 2026-12-19).  No vendor input needed.
  - one_sided(): mapped on one side only -> True; both / neither -> False
  - Gen.value('u32'): never yields a one-sided address, still yields both-sided and unmapped values, edge values stay
  - mutants of the rule (no resampling / inverted test) must fail"""
import os, random, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ko_emu'))
import t33_binoracle as B

V = [(0x10000000, 0x100bb000), (0x7effe000, 0x7f000000)]   # vendor image (T40 b311092b in KoEmu) + stack
O = [(0x10000000, 0x1013d000), (0x7effe000, 0x7f000000)]   # ours: bigger image


def check(one_sided, use_rule=True):
    bad = []
    if not one_sided(0x100c0000, V, O): bad.append('0x100c0000 (ours only) not one-sided')
    if one_sided(0x10001000, V, O): bad.append('0x10001000 (both) one-sided')
    if one_sided(0x20000000, V, O): bad.append('0x20000000 (neither) one-sided')
    B.Gen.ranges = (V, O) if use_rule else None
    B.Gen.pool = [0x100bffff, 0x100c0000, 0x100c0001, 0x10001000, 5]
    g = B.Gen(random.Random(7)); seen = {'one': 0, 'both': 0, 'none': 0}
    for case in range(3000):
        v = g.value('u32', case) & 0xffffffff
        k = 'one' if one_sided(v, V, O) else 'both' if any(lo <= v < hi for lo, hi in V) else 'none'
        seen[k] += 1
    if seen['one']: bad.append('%d one-sided values generated' % seen['one'])
    if not seen['both'] or not seen['none']: bad.append('rule too strict: %s' % seen)
    g2 = B.Gen(random.Random(1))
    if [g2.value('u32', c) for c in range(len(B.EDGE32))] != list(B.EDGE32): bad.append('edge values changed')
    B.Gen.ranges = None
    return bad


bad = check(B.one_sided)
if bad:
    print('check_binoracle_onesided_1562: FAIL ' + '; '.join(bad)); sys.exit(1)
mut = [('no resampling', lambda: check(B.one_sided, use_rule=False)),
       ('inverted test', lambda: check(lambda v, a, b: not B.one_sided(v, a, b)))]
for name, f in mut:
    if not f():
        print('check_binoracle_onesided_1562: mutant survived: ' + name); sys.exit(1)
print('check_binoracle_onesided_1562: ok (%d mutants killed)' % len(mut))
