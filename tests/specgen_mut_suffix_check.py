#!/usr/bin/env python3
"""specgen literal mutants (a01 2026-12-24, t23 tiziano_dmsc_init WEAK 0/0): integer literals with a U/L suffix are
mutation sites, the mutant keeps the suffix, and an all-ones 32-bit literal mutates down (never widens to 64 bit).
--mutate: the old literal rule (no suffix allowed) must fail the check."""
import os, sys
H = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(H, '..', 'tools', 'ko_emu'))
import specgen
if '--mutate' in sys.argv:
    specgen.MUT[-1] = (r'(?<![\w.])(0x[0-9a-fA-F]+|[1-9]\d*)(?![\w.])', None)
LIT = len(specgen.MUT) - 1
CASES = [('x = 0xffffffffU;', ['0xffffffff']), ('y = a + 1U;', ['1']), ('z = 2UL << q;', ['2']), ('w = 0x10;', ['0x10']),
         ('v = 1.5;', []), ('u = abc1U;', []), ('t = 3u + 0x7fl;', ['3', '0x7f'])]
bad = 0
for line, want in CASES:
    got = [line[s:e] for s, e, i, r in specgen.sites(line) if i == LIT]
    if got != want:
        print('FAIL sites %r: %r, want %r' % (line, got, want)); bad += 1
for old, want in (('0xffffffff', '0xfffffffe'), ('0x10', '0x11'), ('7', '8')):
    if specgen.lit_mutant(old) != want:
        print('FAIL lit_mutant %s: %s, want %s' % (old, specgen.lit_mutant(old), want)); bad += 1
print('specgen_mut_suffix_check: %s (%d cases)' % ('FAIL' if bad else 'ok', len(CASES) + 3))
if '--mutate' in sys.argv:
    sys.exit(0 if bad else 1)     # the old rule must be caught
sys.exit(1 if bad else 0)
