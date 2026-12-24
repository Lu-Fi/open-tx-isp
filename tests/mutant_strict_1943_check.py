#!/usr/bin/env python3
"""strict two-class mutant rule guard (openimp #1943, user 2026-12-24 ~18:40): PROVEN only if every mutant died or each
survivor is listed with a reason in tools/ko_emu/mutant_equivalent.tsv; a pass that needs a tolerance (oracle_auto
d >= 1, mutate_insn 20 % alive) is WEAK.  --mutate: the old tolerant rules must fail the check."""
import os, re, sys, tempfile
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ko_emu'))
import oracle_auto as oa
import mutate_insn as mi

d = tempfile.mkdtemp(); EQ = os.path.join(d, 'eq.tsv')
open(EQ, 'w').write('# header\nt31\tfoo\tx = 1; -> x = 2;\tdead store, overwritten before use\n*\tbar\tif (a) -> if (!a)\t\n'
                    't41\tvin\t+1c\tdelay slot nop\n')
TAB = oa.load_equiv(EQ)


def check(strict_alive, mclass):
    if oa.equiv_reason('t31', 'foo', '40: x = 1; -> x = 2;', TAB) != 'dead store, overwritten before use':
        return 'listed survivor not found (line number must be ignored)'
    if oa.equiv_reason('t23', 'foo', '40: x = 1; -> x = 2;', TAB):
        return 'a survivor listed for t31 counts on t23'
    if oa.equiv_reason('t31', 'bar', '7: if (a) -> if (!a)', TAB):
        return 'a row without a reason counts'
    if strict_alive('x alive:40: a -> b equiv:7: c -> d') != 1 or strict_alive('equiv:7: c -> d') != 0 or strict_alive('') != 0:
        return 'strict_alive counts wrong'
    if strict_alive('via callers f alive:3: p -> q alive:9: r -> s') != 2:
        return 'strict_alive misses a second survivor'
    if not mclass('vin', 4, [], EQ).startswith('PROVEN'): return 'all dead is not PROVEN'
    if not mclass('vin', 4, ['+1c'], EQ).startswith('PROVEN'): return 'listed survivor makes mutate_insn WEAK'
    if not mclass('vin', 9, ['+20'], EQ).startswith('WEAK'): return 'mutate_insn: 1 of 10 alive (tolerated 20 %) is not WEAK'
    if not mclass('vin', 0, [], EQ).startswith('WEAK'): return 'mutate_insn: nothing killed is not WEAK'
    src = open(oa.__file__).read()
    if "if r[1] == 'PROVEN' and strict_alive(r[7]):" not in src: return 'oracle_auto booking does not apply strict_alive'
    if 'if d and not valive.get(h):' not in src: return "oracle_auto 'via callers' booking ignores unlisted survivors"
    if src.count('survivor_tag(a.soc') != 3: return 'a mutant round notes survivors without survivor_tag'
    return None


err = check(oa.strict_alive, mi.mutant_class)
if err:
    print('mutant_strict_1943_check: FAIL ' + err); sys.exit(1)
if '--mutate' in sys.argv:
    old_auto = lambda note: 0                                                    # d >= 1 tolerance: survivors ignored
    old_insn = lambda fn, k, al, p=None: 'PROVEN' if k > 0 and len(al) * 5 <= k + len(al) else 'WEAK'   # 20 % tolerance
    if check(old_auto, mi.mutant_class) is None or check(oa.strict_alive, old_insn) is None:
        print('mutant_strict_1943_check: a tolerant mutant rule survived'); sys.exit(1)
print('mutant_strict_1943_check: ok')
