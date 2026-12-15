#!/usr/bin/env python3
"""lift_xlate_const_host.py [driver]   (Lu-Fi/openimp#1481, #1482)

Host proof that lift_xlate_const() (driver/include/tx_isp/tx_isp_lift_xlate.h, the compile-time path of
LIFT_XLATE) returns what the runtime lift_xlate() returns, for the real lift_vamap[] tables of
driver/t23/tx_isp_t23_ae_oem.inc and driver/t21/tx_isp_t21_adr_oem.inc: every byte address inside each
object and 96 bytes around it, plus the first / last table address +- 4 KiB.  The table rows and the
lift_xlate() body are copied verbatim from the lifted file; our object addresses become distinct fake
32-bit bases.  Unmapped addresses take the lift_xlate() fallback in both paths (counted, not a failure).
--mutate: a copy of the header with the "next object within 64 bytes" rule widened to 96 must fail.
"""
import os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
args = [a for a in sys.argv[1:] if not a.startswith('--')]
D = args[0] if args else os.path.join(HERE, '..', 'driver')
HDR = os.path.join(D, 'include', 'tx_isp', 'tx_isp_lift_xlate.h')
INCS = (('t23', os.path.join(D, 't23', 'tx_isp_t23_ae_oem.inc')),
        ('t21', os.path.join(D, 't21', 'tx_isp_t21_adr_oem.inc')))
ROW = re.compile(r'^\t\{ (0x[0-9a-f]+)u, (\d+)u, \(uintptr_t\)[(\w)]*?&?(\w+)( \+ (-?\d+))?\)*\s*\},?$')


def gen(name, inc, hdr):
    s = open(inc).read()
    a = s.index('static const struct lift_va { uint32_t va, size; uintptr_t ours; } lift_vamap[] = {')
    b = s.index('\n};\n', a)
    rows = []
    for ln in s[a:b].split('\n')[1:]:
        m = ROW.match(ln)
        if not m:
            sys.exit('%s: table row not understood: %s' % (name, ln[:100]))
        rows.append((int(m.group(1), 16), int(m.group(2)), m.group(3), int(m.group(5) or 0)))
    syms = sorted(set(r[2] for r in rows))
    base = {n: 0x40000000 + 0x100000 * i for i, n in enumerate(syms)}
    x0 = s.index('static uint32_t lift_xlate(uint32_t va)', b)
    pre = s[b + 4:x0]            # cache / scratch declarations between the table and lift_xlate (T21)
    x1 = s.index('#define LIFT_XLATE(va) lift_xlate((uint32_t)(va))', x0)
    c = ['#include <stdint.h>', '#include <stdio.h>', '#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))',
         '#define __always_inline inline __attribute__((always_inline))', '#define __aligned(x) __attribute__((aligned(x)))',
         '#define ACCESS_ONCE(x) (*(volatile __typeof__(x) *)&(x))', 'static int warned;',
         '#define WARN_ONCE(c, ...) (warned++)',
         'static const struct lift_va { uint32_t va, size; uintptr_t ours; } lift_vamap[] = {']
    c += ['\t{ 0x%xu, %du, (uintptr_t)0x%xu + (%d) },' % (va, sz, base[sy], off) for va, sz, sy, off in rows]
    c += ['};', '\n'.join(l for l in pre.split('\n') if l.startswith('static ')), s[x0:x1],
          '#define LIFT_XLATE(va) lift_xlate((uint32_t)(va))', '#include "%s"' % hdr,
          'static int chk(uint32_t va, unsigned *n, unsigned *um) {',
          '\tint w = warned; uint32_t r = lift_xlate(va), k;',
          '\tif (warned != w) (*um)++;',
          '\tk = lift_xlate_const(va); (*n)++;',
          '\tif (k != r) { printf("DIFF va %#x runtime %#x const %#x\\n", va, r, k); return 1; }',
          '\treturn 0; }',
          'int main(void) { unsigned n = 0, um = 0, i; int bad = 0; uint32_t v;',
          '\tfor (i = 0; i < ARRAY_SIZE(lift_vamap); i++)',
          '\t\tfor (v = lift_vamap[i].va - 96; v != lift_vamap[i].va + lift_vamap[i].size + 97; v++) bad += chk(v, &n, &um);',
          '\tfor (v = lift_vamap[0].va - 4096; v != lift_vamap[0].va; v++) bad += chk(v, &n, &um);',
          '\tfor (i = ARRAY_SIZE(lift_vamap) - 1, v = lift_vamap[i].va; v != lift_vamap[i].va + 4096; v++) bad += chk(v, &n, &um);',
          '\tprintf("%%s: %%u objects, %%u addresses, %%u unmapped (fallback), %%d diffs\\n", "%s", (unsigned)ARRAY_SIZE(lift_vamap), n, um, bad);' % name,
          '\treturn bad != 0; }']
    return '\n'.join(c) + '\n'


def run(hdr):
    bad = 0
    with tempfile.TemporaryDirectory() as t:
        for name, inc in INCS:
            src = os.path.join(t, name + '.c'); exe = os.path.join(t, name)
            open(src, 'w').write(gen(name, inc, hdr))
            r = subprocess.run(['cc', '-O1', '-w', '-o', exe, src], capture_output=True, text=True)
            if r.returncode:
                print('%s: compile failed: %s' % (name, r.stderr[:400])); bad += 1; continue
            r = subprocess.run([exe], capture_output=True, text=True)
            print(r.stdout.strip().split('\n')[-1]); bad += r.returncode != 0
    return bad


if '--mutate' in sys.argv:
    with tempfile.TemporaryDirectory() as t:
        h = open(HDR).read(); m = h.replace('lift_vamap[i + 1].va - va <= 64', 'lift_vamap[i + 1].va - va <= 96')
        assert m != h, 'mutation not applied'
        p = os.path.join(t, 'm.h'); open(p, 'w').write(m)
        if run(p) == 0:
            sys.exit('lift_xlate_const_host --mutate: FAIL (mutant survived)')
    print('lift_xlate_const_host --mutate: ok (mutant killed)')
    sys.exit(0)
sys.exit(1 if run(os.path.abspath(HDR)) else 0)
