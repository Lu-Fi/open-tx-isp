#!/usr/bin/env python3
"""oracle_auto no-IPA guard (openimp #1888): a hand spec with a CALLS line (trapped callees) is compared on the no-IPA
unit object, a hand spec without CALLS and a generated spec on the plain object; a trapped-callee hand spec without a
no-IPA object is UNGEN NOIPA (never silently run on the plain object, where GCC folds the branch on the callee result).
--mutate: one() ignoring the no-IPA object must fail the check."""
import os, sys, tempfile, types
H = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(H, '..', 'tools', 'ko_emu'))
sys.argv, args = sys.argv[:1], sys.argv[1:]
import oracle_auto as oa
used = []
oa.run_oracle = lambda a, obj, spec, n: (used.append(obj), (0, 'x: 10 cases, 0 mismatches\ncoverage f: 4/4 branch directions'))[1]
if '--mutate' in args:
    oa.spec_needs_noipa = lambda p: False
d = tempfile.mkdtemp(); hd = d + '/hand'; wd = d + '/wd'; os.makedirs(hd); os.makedirs(wd)
open(hd + '/trapped.spec', 'w').write('FUNC trapped a\nCALLS isp_printf:0 sinit:1=0,-515\n')
open(hd + '/plainhand.spec', 'w').write('FUNC plainhand a\nGLOBAL x 4\n')
a = types.SimpleNamespace(hand=hd, noipa_obj='NOIPA.o', n=10)
bad = 0
for fn, want in (('trapped', 'NOIPA.o'), ('plainhand', 'PLAIN.o')):
    used.clear(); r = oa.one(a, {'function': fn, 'line': '1', 'lines': '3', 'src': 'x.c'}, 'PLAIN.o', wd)
    if used != [want]:
        print('FAIL %s ran on %s, want %s' % (fn, used, want)); bad += 1
a.noipa_obj = None; used.clear(); r = oa.one(a, {'function': 'trapped', 'line': '1', 'lines': '3', 'src': 'x.c'}, 'PLAIN.o', wd)
if used or r[1] != 'UNGEN' or 'NOIPA' not in r[7]:
    print('FAIL trapped spec without no-IPA object: %s on %s' % (r[1], used)); bad += 1
print('oracle_auto_noipa_1888_check: %s' % ('FAIL' if bad else 'ok'))
sys.exit((0 if bad else 1) if '--mutate' in args else (1 if bad else 0))
