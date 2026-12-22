#!/usr/bin/env python3
"""specgen_secfn_check.py [--mutate]: guard for specgen relocs() on calls to static functions (b2 triage 2026-12-22,
openimp #539).  gas writes a call to a static function in its own section (-ffunction-sections, as in the unit objects
built with -fkeep-static-functions) as a relocation against the section symbol .text.NAME; specgen must name the
callee NAME, else its callees and state are dropped from the spec (T31 tisp_s_dpc_strength: both sides ran the
whole chain with NULL globals and stopped on unmapped reads).  --mutate: the identity version of _sec_func must fail.
Needs a mipsel gcc (T31_CC / T33_CC / T40_CC / ORACLE_GEN_CC), else SKIP."""
import os, subprocess, sys, tempfile
H = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(H, '..', 'tools', 'ko_emu'))
cc = next((os.environ[k] for k in ('T31_CC', 'T33_CC', 'T40_CC', 'ORACLE_GEN_CC') if os.environ.get(k)), '')
if not cc or not os.access(cc, os.X_OK):
    print('specgen_secfn_check: SKIP (no mipsel gcc)'); sys.exit(0)
from elftools.elf.elffile import ELFFile  # noqa: E402
import specgen  # noqa: E402
SRC = r'''
extern void system_reg_write(unsigned r, unsigned v);
static int st_val;
static __attribute__((noinline)) int helper_inner(int a) { system_reg_write(0x10, a); st_val = a; return a + 1; }
int caller_outer(int a) { return helper_inner(a) * 2; }
'''


def run():
    d = tempfile.mkdtemp(); c = os.path.join(d, 'u.c'); o = os.path.join(d, 'u.o')
    open(c, 'w').write(SRC)
    subprocess.check_call([cc, '-O2', '-G0', '-mno-abicalls', '-fno-pic', '-ffunction-sections', '-fkeep-static-functions',
                           '-c', c, '-o', o])
    e = ELFFile(open(o, 'rb')); specgen._RC.clear()
    names = [s.name for s in specgen.relocs(e, 'caller_outer')]
    sec = [s.name for s in specgen.relocs(e, 'helper_inner')]
    return 'helper_inner' in names and not any(n.startswith('.text') for n in names) and 'system_reg_write' in sec


ok = run()
if not ok:
    print('specgen_secfn_check: FAIL (call to a static function not named)'); sys.exit(1)
if '--mutate' in sys.argv:
    real = specgen._sec_func; specgen._sec_func = lambda e, s: s
    dead = not run(); specgen._sec_func = real
    if not dead:
        print('specgen_secfn_check: FAIL mutant (identity _sec_func) survived'); sys.exit(1)
print('specgen_secfn_check: PASS')
