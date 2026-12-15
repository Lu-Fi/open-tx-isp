#!/usr/bin/env python3
"""check_adr_knot0_1435.py [driver] [--mutate]   (Lu-Fi/openimp#1435, beyond vendor, user OK 2026-12-15)

The vendor T21 / T23 ADR knot searches interpolate between knot[i - 1] and knot[i] for the first knot above the
value, also when that is knot 0: they read the word in front of the knot table.  Ours clamps to knot 0 instead.
 - host: t21_adr_curve_inverse (T21 subsection) and t23_ld_inv (T23 subsection) are compiled from the driver
   source with counting stubs; a value below knot 0 must return knot 0 without any interpolation call and
   without touching the poisoned word in front of the table; a value above knot 0 must still interpolate;
 - source: the forward maps L_subsection_map (T21) / LD_subsection_map (T23) take knot_y[0] for i == 0 before
   they read knot[i - 1].
--mutate: copies without the i == 0 branches must fail (every site).
"""
import os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
args = [a for a in sys.argv[1:] if not a.startswith('--')]
D = args[0] if args else os.path.join(HERE, '..', 'driver')
T21 = 't21/tx_isp_t21_adr_oem.inc'
T23 = 't23/tx_isp_t23_adr_oem.inc'


def body(s, head):     # the definition, not a prototype
    a = re.search(re.escape(head) + r'[^;{]*\)\n\{', s).start()
    return s[a:s.index('\n}\n', a) + 3]


HOST = r'''
#include <stdint.h>
#include <stdio.h>
#define __always_inline inline __attribute__((always_inline))
static int calls;
static int32_t t21_fp_div(uint32_t q, int32_t a, int32_t b) { calls++; return b ? (int32_t)(((int64_t)a << q) / b) : 0; }
static int32_t t21_fp_mul(uint32_t q, int32_t a, int32_t b) { calls++; return (int32_t)(((int64_t)a * b) >> q); }
static int32_t t21_fp_asr(uint32_t x, uint32_t q) { return (int32_t)x >> q; }
static int32_t t23_ld_div(uint32_t q, uint32_t a, uint32_t b) { calls++; return b ? (int32_t)((((uint64_t)a) << q) / b) : 0; }
static int32_t t23_ld_rnd(uint32_t x, uint32_t qs) { return (int32_t)(x + 512) >> qs; }
static uint64_t LD_fix_point_mult2_32(uint32_t q, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { calls++; return ((uint64_t)a * b) >> q; }
%s
%s
static struct { int32_t poison; int32_t x[129]; int32_t poison2; int32_t y[129]; } k21;
static struct { int16_t poison; int16_t x[129]; int16_t poison2; int16_t y[129]; } k23;
int main(void)
{
	int bad = 0, i, r;
	k21.poison = k21.poison2 = 0x7654321; k23.poison = k23.poison2 = -30000;
	for (i = 0; i < 129; i++) { k21.x[i] = 100 + 30 * i; k21.y[i] = 50 + 25 * i; k23.x[i] = 100 + 30 * i; k23.y[i] = 50 + 25 * i; }
	calls = 0; r = t21_adr_curve_inverse(k21.x, k21.y, 10, 10, -1);
	if (r != k21.x[0] || calls) { printf("t21 inverse below knot 0: %%d (want %%d), %%d calls\n", r, k21.x[0], calls); bad++; }
	calls = 0; r = t21_adr_curve_inverse(k21.x, k21.y, 90, 10, -1);
	if (!calls) { printf("t21 inverse above knot 0 no longer interpolates\n"); bad++; }
	calls = 0; r = t23_ld_inv(k23.x, k23.y, 10, 10);
	if (r != k23.y[0] || calls) { printf("t23 inverse below knot 0: %%d (want %%d), %%d calls\n", r, k23.y[0], calls); bad++; }
	calls = 0; r = t23_ld_inv(k23.x, k23.y, 140, 10);
	if (!calls) { printf("t23 inverse above knot 0 no longer interpolates\n"); bad++; }
	printf("adr_knot0 host: %%d failures\n", bad);
	return bad != 0;
}
'''


def check(d):
    bad = []
    s21 = open(os.path.join(d, T21)).read(); s23 = open(os.path.join(d, T23)).read()
    inv21 = body(s21, 'static __always_inline int32_t t21_adr_curve_inverse(')
    inv23 = body(s23, 'static int32_t t23_ld_inv(')
    with tempfile.TemporaryDirectory() as t:
        src = os.path.join(t, 'k.c'); exe = os.path.join(t, 'k')
        open(src, 'w').write(HOST % (inv21, inv23))
        r = subprocess.run(['cc', '-O1', '-w', '-o', exe, src], capture_output=True, text=True)
        if r.returncode:
            bad.append('host compile: ' + r.stderr[:300])
        else:
            r = subprocess.run([exe], capture_output=True, text=True)
            if r.returncode: bad.append(r.stdout.strip().replace('\n', '; '))
    for nm, s, head in (('T21 L_subsection_map', s21, 'static noinline uint64_t L_subsection_map('),
                        ('T23 LD_subsection_map', s23, 'static noinline uint64_t LD_subsection_map(')):
        f = body(s, head)
        if not re.search(r'if \(pos < knot_x\[i\]\) \{\n(\t+ ?/?\*.*\n)*\t+if \(i == 0\) \{\n\t+mapped = knot_y\[0\];\n\t+break;', f):
            bad.append(nm + ': no knot-0 clamp before knot[i - 1]')
    return bad


if '--mutate' in sys.argv:
    if check(D):
        sys.exit('check_adr_knot0_1435 --mutate: the unmodified source must pass first')
    k = 0
    muts = ((T21, 'if (i == 0) {\n\t\t\t\tmapped = knot_y[0];', 'if (0) {\n\t\t\t\tmapped = knot_y[0];'),
            (T21, 'if (i == 0)\n\t\t\t\treturn knot_x[0];', 'if (0)\n\t\t\t\treturn knot_x[0];'),
            (T23, 'if (i == 0)\n\t\t\t\treturn y[0];', 'if (0)\n\t\t\t\treturn y[0];'),
            (T23, 'if (i == 0) {\n\t\t\t\tmapped = knot_y[0];', 'if (0) {\n\t\t\t\tmapped = knot_y[0];'))
    for f, a, b in muts:
        with tempfile.TemporaryDirectory() as t:
            for g in (T21, T23):
                os.makedirs(os.path.join(t, os.path.dirname(g)), exist_ok=True)
                s = open(os.path.join(D, g)).read()
                if g == f:
                    assert s.count(a) == 1, 'mutation not applied: %s %r' % (f, a)
                    s = s.replace(a, b)
                open(os.path.join(t, g), 'w').write(s)
            if not check(t):
                sys.exit('check_adr_knot0_1435 --mutate: FAIL (mutant survived: %s %r)' % (f, a))
            k += 1
    print('check_adr_knot0_1435 --mutate: ok (%d mutants killed)' % k)
    sys.exit(0)
bad = check(D)
for b in bad: print('check_adr_knot0_1435: ' + b)
print('check_adr_knot0_1435: %s' % ('FAIL' if bad else 'PASS'))
sys.exit(1 if bad else 0)
