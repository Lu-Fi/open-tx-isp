#!/usr/bin/env python3
"""specgen def_range guard (openimp #1844): a definition whose name starts the line (return type on the line above,
as in driver/include/tx_isp/tx_isp_math.h) must be found, so that `specgen.py mutate` has sites for the shared math
helpers; prototypes, calls and macro invocations in column 0 must still not count.
--mutate: the old pattern (one character required before the name) must fail the check."""
import os, re, sys
H = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(H, '..', 'tools', 'ko_emu'))
import specgen

SRC = '''int one_line(int a);
static inline unsigned int
gnu_style(unsigned int a,
          unsigned int b)
{
	if (a < b)
		return 1;
	return 0;
}
gnu_style(1, 2);
MACRO_DEF(sw, u32, 3)
MACRO_DEF(sh, u16, 1)
int one_line(int a)
{
	return a + 1;
}
'''.split('\n')


def check(dr):
    if dr(SRC, 'gnu_style', 3) != (2, 8): return 'GNU-style definition: %r' % (dr(SRC, 'gnu_style', 3),)
    if dr(SRC, 'one_line', 1) != (12, 15): return 'one-line head / prototype: %r' % (dr(SRC, 'one_line', 1),)
    if dr(SRC, 'MACRO_DEF', 11) is not None: return 'macro invocation taken as a definition'
    m = os.path.join(H, '..', 'driver', 'include', 'tx_isp', 'tx_isp_math.h')
    lines = open(m).read().split('\n')
    for fn in ('tx_isp_fixdiv_oem_u32', 'tx_isp_exp2_u32', 'tx_isp_lerp_pair_u32'):
        rg = dr(lines, fn)
        if rg is None or not lines[rg[0]].startswith(fn + '(') or lines[rg[1]] != '}':
            return 'tx_isp_math.h %s: %r' % (fn, rg)
    return None


def old(lines, func, hint=0):
    rx = re.compile(r'^[A-Za-z_][^;{}()=]*\b%s\s*\(' % re.escape(func))
    return (0, 0) if any(rx.match(l) for l in lines) else None


err = check(specgen.def_range)
if err:
    print('specgen_defrange_check: FAIL ' + err); sys.exit(1)
if '--mutate' in sys.argv and check(old) is None:
    print('specgen_defrange_check: mutant old-pattern survived'); sys.exit(1)
print('specgen_defrange_check: ok')
