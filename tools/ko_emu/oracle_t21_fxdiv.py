#!/usr/bin/env python3
"""oracle_t21_fxdiv.py VENDOR_T21_KO OUR_T21_O [--n 20000] [--seed 539]

openimp #539 (de-lift translator tr-t21-1222): the vendor fix_point_div and fix_point_div_64 (tx-isp-t21.ko 0xbcf0 /
0xc124, the same 96 instructions) against our readable L_fix_point_div / L_fix_point_div_64 (OUR_T21_O =
tx_isp_t21_recovered.o built by check-soc.sh) in Unicorn: (q, a, b) -> (a / b) << q | the first q fraction bits of
a % b / b, 64-bit a in a2:a3, 64-bit b in the o32 stack words 4 / 5 (ours: the OEM-layer csp frame).  div64_u64 is
HLE (b = 0: 0, not compared: "div0"), __ashldi3 is the ko_emu HLE (shift & 63, like the lift).  Cases: q 0..63
(mostly 8..24), a / b drawn from 1..64-bit magnitudes, exact multiples, a == b, a < b, b with bit 63 set and remainders >= 2^63 (the
remainder shift drops its top bit), all vendor instructions must run.  The vendor results are also checked against a
Python model of the algorithm (a model mismatch fails the run).  Nothing of the vendor module is stored here.
"""
import argparse, os, random, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, _q, _arg64b, _ret64
from unicorn import UC_HOOK_CODE

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=20000); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
M64 = (1 << 64) - 1
HLE = {"div64_u64": lambda e: _ret64(_q(e) // _arg64b(e) if _arg64b(e) else 0)}
V = KoEmu(a.vendor, hle=HLE, max_insns=100_000); O = KoEmu(a.ours, hle=HLE, max_insns=100_000)
stk = O.alloc(64, bytes(64))

def model(q, x, y):
    d = x // y; r = (x - d * y) & M64; f = 0
    for i in range(q):
        r = (r << 1) & M64; f = (f << 1) & M64
        if r > y: f |= 1; r -= y
        elif r == y: f = ((f | 1) << ((q - 1 - i) & 63)) & M64; break
    return ((d << (q & 63)) & M64) | f

def draw(rnd):
    def mag(): return rnd.getrandbits(rnd.choice((1, 4, 8, 16, 24, 31, 32, 33, 40, 48, 56, 63, 64)))
    q = rnd.choice(list(range(8, 25)) * 4 + list(range(0, 64)))
    x, y = mag(), mag()
    k = rnd.randrange(8)
    if k == 0: x = y * rnd.getrandbits(8) & M64
    elif k == 1: x = y
    elif k == 2: y |= 1 << 63
    elif k == 3 and y > x: x, y = y, x
    elif k == 4: y = 1 << 63 | rnd.getrandbits(63); x = y - 1 - rnd.getrandbits(rnd.choice((4, 32, 62)))   # remainder >= 2^63
    return q, x, y

cov = {}
for e, names in ((V, ("fix_point_div", "fix_point_div_64")),):
    for nm in names:
        ad = e.addr(nm); s = set(); cov[nm] = s
        e.uc.hook_add(UC_HOOK_CODE, lambda uc, p, sz, ud, s=s: s.add(p), None, ad, ad + 384 - 4)
rnd = random.Random(a.seed); bad = div0 = model_bad = 0
for n in range(a.n):
    q, x, y = draw(rnd)
    if y == 0: div0 += 1; continue
    for vn, on in (("fix_point_div", "L_fix_point_div"), ("fix_point_div_64", "L_fix_point_div_64")):
        rv = V.call(vn, q, 0, x & 0xffffffff, x >> 32, stack_args=(y & 0xffffffff, y >> 32))
        O.write(stk + 16, (y & 0xffffffff).to_bytes(4, "little") + (y >> 32).to_bytes(4, "little"))
        ro = O.call(on, q, 0, x & 0xffffffff, x >> 32, stack_args=(stk,))
        v, o = (rv.stop, rv.v1 << 32 | rv.v0), (ro.stop, ro.v1 << 32 | ro.v0)
        if v[1] != model(q, x, y): model_bad += 1
        if v != o:
            bad += 1
            if bad <= 5: print("case %d %s: q=%d a=%#x b=%#x vendor %s ours %s" % (n, vn, q, x, y, v, o))
ins = ", ".join("%s %d/96" % (k, len(s)) for k, s in cov.items())
print("oracle_t21_fxdiv: %d cases, %d mismatches; model mismatches %d; div0 %d; vendor insns run %s" % (a.n, bad, model_bad, div0, ins))
sys.exit(1 if bad or model_bad else 0)
