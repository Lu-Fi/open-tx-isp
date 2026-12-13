#!/usr/bin/env python3
"""Self-test of the spec generator capabilities added for openimp #1291 (2026-12-12):

  ONOP      an ours-only void diagnostic hook (tools/ko_emu/specgen_ours_nop.txt) is a silent NOP on our side
  math64    kernel do_div()/div64_u64 back ends (__div64_32, div64_u64, div_u64) run as exact HLE models on either side

A tiny "vendor" object and our object are compiled with the MIPS kernel compiler (T40_CC / T33_CC / T10_CC /
ORACLE_GEN_CC, else SKIP).  specgen gen must write a spec, the binary oracle must find vendor == ours, and every planted
wrong function (mutant) must make the oracle report a mismatch (a capability whose model hides a wrong function would
give fake proofs).  A hook that is NOT in the list must still stop the generator (CALLEE_NOT_IN_VENDOR).
"""
import os, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
KO = os.path.join(HERE, '..', 'tools', 'ko_emu')

VENDOR = r'''
unsigned f_div(unsigned hi, unsigned lo, unsigned d, unsigned *rem)
{
	unsigned long long n = ((unsigned long long)hi << 32) | lo;
	if (!d)
		return 0;
	*rem = (unsigned)(n % d);
	return (unsigned)(n / d);
}
int f_hook(int x)
{
	return x * 2 + 1;
}
int f_q64(unsigned hi, unsigned lo, unsigned d)
{
	unsigned long long n = ((unsigned long long)hi << 32) | lo;
	return d ? (int)(n / d >> 3) : -1;
}
__attribute__((noinline)) int v5(int x) { return x ^ 0x55; }
__attribute__((noinline)) int v4(int x) { return v5(x) + 4; }
__attribute__((noinline)) int v3(int x) { return v4(x) * 3; }
__attribute__((noinline)) int v2(int x) { return v3(x) - 2; }
__attribute__((noinline)) int v1(int x) { return v2(x) | 1; }
int f_deep(int x)
{
	return v1(x) + 7;
}
'''

OURS = r'''
typedef unsigned long long u64;
extern unsigned __div64_32(u64 *n, unsigned base);
extern u64 div64_u64(u64 a, u64 b);
extern void t41_heapwatch_mark(const char *step);
extern void HOOK2(const char *step);
unsigned f_div(unsigned hi, unsigned lo, unsigned d, unsigned *rem)
{
	u64 n = ((u64)hi << 32) | lo;
	if (!d)
		return 0;
	*rem = __div64_32(&n, d) MUT_REM;
	return (unsigned)n MUT_Q;
}
int f_hook(int x)
{
	HOOK("f_hook");
	return x * 2 MUT_HOOK;
}
int f_q64(unsigned hi, unsigned lo, unsigned d)
{
	u64 n = ((u64)hi << 32) | lo;
	return d ? (int)(div64_u64(n, d MUT_D) >> 3) : -1;
}
int f_deep(int x)
{
	return ((((((x ^ 0x55) + 4) * 3) - 2) | 1) MUT_DEEP) + 7;
}
'''

GOOD = {'MUT_REM': '', 'MUT_Q': '', 'MUT_HOOK': '+ 1', 'MUT_D': '', 'MUT_DEEP': '', 'HOOK': 't41_heapwatch_mark'}
MUTANTS = [('f_div', {'MUT_REM': '+ 1'}), ('f_div', {'MUT_Q': '^ 1'}), ('f_hook', {'MUT_HOOK': '+ 2'}),
           ('f_q64', {'MUT_D': '+ 1'}), ('f_deep', {'MUT_DEEP': '^ 8'})]
FUNCS = ('f_div', 'f_hook', 'f_q64', 'f_deep')


def booking_rules():
    """oracle_auto booking: --machine row selection and the lifted PROVEN bar (planted weak rows must not pass)"""
    sys.path.insert(0, KO)
    from oracle_auto import select_rows, weak_lifted
    bad = 0
    inv = [{'function': 'a', 'status': 'machine'}, {'function': 'b', 'status': 'readable'}, {'function': 'c', 'status': 'proven_readable'}]
    for mach, all_, want in ((False, True, ['b', 'c']), (True, True, ['a', 'b', 'c']), (False, False, ['b']), (True, False, ['b'])):
        got = [r['function'] for r in select_rows(inv, mach, all_, set())]
        if got != want:
            print('FAIL select_rows machine=%s all=%s: %s != %s' % (mach, all_, got, want)); bad += 1
    # row: fn, verdict, cases, directions, seen, both, mutants dead/run, note
    planted = [(['f', 'PROVEN', '150', '28', '1', '0', '1/3', ''], 'coverage'),
               (['f', 'PROVEN', '150', '10', '8', '0', '4/4', 'faults=122'], 'faults'),
               (['f', 'PROVEN', '150', '10', '8', '0', '1/4', ''], 'mutants'),
               (['f', 'PROVEN', '150', '6', '6', '0', '4/4', ''], None),
               (['f', 'PROVEN', '150', '0', '0', '0', '2/4', 'faults=20'], None)]
    for r, want in planted:
        w = weak_lifted(r); got = w.split()[0] if w else None
        if got != want:
            print('FAIL weak_lifted %s: %s, expected %s' % (r, w, want)); bad += 1
    print('%s booking rules (select_rows, lifted PROVEN bar)' % ('ok  ' if not bad else 'FAIL'))
    return bad


def cc_path():
    for k in ('ORACLE_GEN_CC', 'T40_CC', 'T33_CC', 'T10_CC'):
        if os.environ.get(k) and os.access(os.environ[k], os.X_OK):
            return os.environ[k]
    return None


def build(cc, src, out, defs):
    c = out[:-2] + '.c'
    open(c, 'w').write(''.join('#define %s %s\n' % kv for kv in defs.items()) + src)
    subprocess.run([cc, '-O2', '-G0', '-fno-pic', '-mno-abicalls', '-mlong-calls', '-ffunction-sections', '-fno-inline', '-c', '-o', out, c],
                   check=True, capture_output=True)
    return c


def gen(ko, obj, src, fn, spec):
    line = next(i + 1 for i, l in enumerate(open(src).read().split('\n')) if l.startswith(('unsigned %s(' % fn, 'int %s(' % fn)))
    p = subprocess.run([sys.executable, os.path.join(KO, 'specgen.py'), 'gen', '--ko', ko, '--obj', obj, '--src', src,
                        '--func', fn, '--line', str(line), '--out', spec], capture_output=True, text=True, timeout=300)
    return p.returncode, p.stdout.strip()


def oracle(ko, obj, spec):
    p = subprocess.run([sys.executable, os.path.join(KO, 't33_binoracle.py'), ko, obj, spec, '--n', '80', '--max-insns', '20000'],
                       capture_output=True, text=True, timeout=300)
    return p.returncode, (p.stdout + p.stderr).strip().split('\n')[-1]


def main():
    cc = cc_path()
    if not cc:
        b = booking_rules()
        print('oracle_gen2_check: SKIP (set T40_CC, T33_CC, T10_CC or ORACLE_GEN_CC) for the emulator part'); return 1 if b else 0
    bad = booking_rules()
    with tempfile.TemporaryDirectory() as td:
        ko = os.path.join(td, 'vendor.o'); build(cc, VENDOR, ko, {})
        obj = os.path.join(td, 'ours.o'); src = build(cc, OURS, obj, GOOD)
        specs = {}
        for fn in FUNCS:
            sp = os.path.join(td, fn + '.spec'); rc, out = gen(ko, obj, src, fn, sp)
            if rc:
                print('FAIL %s: generator gave up: %s' % (fn, out)); bad += 1; continue
            specs[fn] = sp; txt = open(sp).read()
            if fn == 'f_hook' and 'ONOP t41_heapwatch_mark' not in txt:
                print('FAIL f_hook: no ONOP line in the spec'); bad += 1
            if fn == 'f_deep' and 'RUN-VENDOR' not in txt:
                print('FAIL f_deep: vendor chain not run natively: %s' % txt.strip()); bad += 1
            if fn != 'f_hook' and 'CALLS' in txt:
                print('FAIL %s: math64 import trapped as a call: %s' % (fn, txt.strip())); bad += 1
            rc, out = oracle(ko, obj, sp)
            print('%s %s: vendor vs ours rc=%d %s' % ('ok  ' if rc == 0 else 'FAIL', fn, rc, out)); bad += rc != 0
        for i, (fn, mut) in enumerate(MUTANTS):
            if fn not in specs:
                continue
            mo = os.path.join(td, 'mut%d.o' % i); build(cc, OURS, mo, dict(GOOD, **mut))
            rc, out = oracle(ko, mo, specs[fn])
            print('%s mutant %s %s: rc=%d' % ('ok  ' if rc == 1 else 'FAIL', fn, mut, rc)); bad += rc != 1
        # the depth limit is real: with the old depth 3 the vendor chain v1..v5 is out of reach
        os.environ['SPECGEN_RUN_DEPTH'] = '3'
        rc, out = gen(ko, obj, src, 'f_deep', os.path.join(td, 'd3.spec')); del os.environ['SPECGEN_RUN_DEPTH']
        ok = rc != 0 and out.startswith('VENDOR_ONLY_CALLEE')
        print('%s depth 3 stops the deep vendor chain: %s' % ('ok  ' if ok else 'FAIL', out)); bad += not ok
        # the list is the gate: an unlisted ours-only hook stops the generator
        uo = os.path.join(td, 'unlisted.o'); us = build(cc, OURS, uo, dict(GOOD, HOOK='HOOK2'))
        rc, out = gen(ko, uo, us, 'f_hook', os.path.join(td, 'u.spec'))
        ok = rc != 0 and out.startswith('CALLEE_NOT_IN_VENDOR')
        print('%s unlisted hook stops the generator: %s' % ('ok  ' if ok else 'FAIL', out)); bad += not ok
    print('oracle_gen2_check: %s' % ('PASS' if not bad else '%d FAILED' % bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
