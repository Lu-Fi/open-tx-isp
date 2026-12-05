#!/usr/bin/env python3
"""Guards for the 2026-12-05 binary-oracle fixes (openimp #1201, #1204).

#1201: T31/T21 tuning parameter id range checks must be unsigned like the
vendor (tx-isp-t31.ko e.g. tisp_rdns_param_array_get .text 0x596dc:
addiu v1,a0,-1074; sltiu a1,v1,21): `(param_id - BASE) >= N` on a signed
int lets ids below BASE index the tables with a negative offset.
#1204: T21 tparams built-in defaults 0x4000..0x663f + the 153 relocated
directory pointers per object, as in the vendor .data (tx-isp-t21.ko md5
61a560d5...); digests recorded from the vendor by gen1204.py.
--mutate: re-run each check on a mutated copy and require a failure.
"""
import hashlib, re, sys, os

D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'driver')
T31 = os.path.join(D, 't31', 'tx_isp_tuning.c')
T21 = os.path.join(D, 't21', 'tx_isp_t21_recovered.c')
MID_SHA = '02d8175aa904db877c6e5eee66cb47a7a0e5bde470e7ee70c954363d5591586a'
PATCH_SHA = 'aadeb718ff70244b2427abfea0bc419c697f0b02939aabc7605f8eb2c5ce991c'

SIGNED = re.compile(r'\bif \(\(?param_id - (?:0x[0-9a-fA-F]+|\d+)\)? *(?:>=|<) ')


def check_1201(t31, t21):
    bad = [l.strip() for l in (t31 + t21).split('\n') if SIGNED.search(l)]
    ok = len(re.findall(r'\(u32\)\(param_id - 0x[0-9a-f]+\) >= ', t31)) >= 14 and \
        len(re.findall(r'\(u32\)\(param_id - (?:0x[0-9a-f]+|1)\) < ', t31)) >= 40
    return (not bad and ok), bad[:3]


def mid_digest(t21):
    m = re.search(r'tparams_prefix_init\[0x6640\] __initconst = \{(.*?)\};', t21, re.S)
    if not m:
        return None, None
    b = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})\b', m.group(1)))
    if len(b) != 0x6640:
        return None, None
    pat = []
    for n in ('tparams', 'tparams_day', 'tparams_night'):
        for o, a in re.findall(r'\(char \*\)%s \+ (0x[0-9a-f]+)\) = \(const void \*\)\(\(char \*\)\(\(char \*\)&%s \+ (0x[0-9a-f]+)\)\);' % (n, n), t21):
            if int(o, 16) >= 0x4000:
                pat.append('%s+%s=%s' % (n, o, a))
    return hashlib.sha256(b[0x4000:]).hexdigest(), hashlib.sha256('\n'.join(pat).encode()).hexdigest()


def flip_mid_byte(t21):
    a = t21.index('tparams_prefix_init[0x6640] __initconst = {')
    for k, mm in enumerate(re.finditer(r'0x([0-9a-fA-F]{2})\b', t21[a:])):
        if k == 0x4000 + 0x200 + 1:          # +1: the [0x6640] size token
            p = a + mm.start(1)
            return t21[:p] + '%02x' % (int(mm.group(1), 16) ^ 1) + t21[p + 2:]


def check_1204(t21):
    m, p = mid_digest(t21)
    return m == MID_SHA and p == PATCH_SHA, (m, p)


def main():
    t31 = open(T31).read(); t21 = open(T21).read()
    if '--print' in sys.argv:
        print(mid_digest(t21)); return 0
    r1, e1 = check_1201(t31, t21); r2, e2 = check_1204(t21)
    print('oracle_fix_1205: #1201 unsigned id checks %s %s; #1204 tparams defaults %s %s' % ('ok' if r1 else 'FAIL', e1 if not r1 else '', 'ok' if r2 else 'FAIL', e2 if not r2 else ''))
    if not (r1 and r2):
        return 1
    if '--mutate' in sys.argv:
        muts = [
            ('1201', lambda: check_1201(t31.replace('(u32)(param_id - 0x432) >= 0x15', '(param_id - 0x432) >= 0x15', 1), t21)[0]),
            ('1201-dispatch', lambda: check_1201(t31.replace('if ((u32)(param_id - 0x3ff) < 0x33)', 'if (param_id - 0x3ff < 0x33)', 1), t21)[0]),
            ('1204-byte', lambda: check_1204(flip_mid_byte(t21))[0]),
            ('1204-patch', lambda: check_1204(t21.replace('(char *)tparams_day + 0x403c)', '(char *)tparams_day + 0x4040)', 1))[0]),
        ]
        for n, f in muts:
            if f():
                print('oracle_fix_1205: mutation %s NOT detected' % n); return 1
        print('oracle_fix_1205: --mutate ok (%d mutations detected)' % len(muts))
    return 0


if __name__ == '__main__':
    sys.exit(main())
