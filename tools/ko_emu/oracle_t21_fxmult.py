#!/usr/bin/env python3
"""oracle_t21_fxmult.py VENDOR_T21_KO OUR_T21_O [--n 20000] [--seed 539]

openimp #539 (de-lift translator tr-t21b-1222): the vendor fix_point_mult2_64, fix_point_mult3_64, tisp_math_exp2 and
JZ_Isp_Ae_Dg2reg (tx-isp-t21.ko 0xbf14 / 0xc0b0 / 0xb940 / 0x29760) against our readable OEM-layer L_* versions
(OUR_T21_O = tx_isp_t21_recovered.o built by check-soc.sh) in Unicorn.
- mult2/mult3: q in a0, x in a2:a3, y (z) in the o32 stack words 4 / 5 (6 / 7); 64-bit results compared, plus a
  Python model ((x_int*y_int) << q) + x_int*y_frac + x_frac*y_int + ((x_frac*y_frac) >> q) mod 2^64.
- tisp_math_exp2: (x, q, out_shift) -> v0; v1 compared only on the interpolation path (else it is the table address).
- JZ_Isp_Ae_Dg2reg: (q, reg, dg, gain) -> both register words (fix_point_mult2_32 runs as code on both sides).
__lshrdi3 / __ashldi3 are the ko_emu HLE (shift & 63).  All vendor instructions of the four functions must run.
Nothing of the vendor module is stored here.
"""
import argparse, os, random, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=20000); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
M64 = (1 << 64) - 1; M32 = (1 << 32) - 1
V = KoEmu(a.vendor, max_insns=100_000); O = KoEmu(a.ours, max_insns=100_000)
ostk = O.alloc(64, bytes(64))
vbuf = V.alloc(32, bytes(32)); obuf = O.alloc(32, bytes(32))
SIZES = {"fix_point_mult2_64": 0x19c, "fix_point_mult3_64": 0x74, "tisp_math_exp2": 0xe4, "JZ_Isp_Ae_Dg2reg": 0xa0}
cov = {}
for nm, sz in SIZES.items():
    ad = V.addr(nm); s = set(); cov[nm] = s
    V.uc.hook_add(UC_HOOK_CODE, lambda uc, p, z, ud, s=s: s.add(p), None, ad, ad + sz - 4)

def model2(q, x, y):
    sh = q & 63; m = M64 >> ((64 - q) & 63)
    xi, xf, yi, yf = x >> sh, x & m, y >> sh, y & m
    return (((xi * yi) & M64) << sh) + xi * yf + xf * yi + (((xf * yf) & M64) >> sh) & M64

def w32(*v): return b"".join((x & M32).to_bytes(4, "little") for x in v)

def mag(rnd): return rnd.getrandbits(rnd.choice((1, 4, 8, 12, 16, 20, 24, 31, 32, 33, 40, 48, 56, 63, 64)))

rnd = random.Random(a.seed); bad = model_bad = 0; ncase = 0
def mism(tag, args, v, o):
    global bad
    bad += 1
    if bad <= 8: print("%s %s: vendor %s ours %s" % (tag, args, v, o))

for n in range(a.n):
    q = rnd.choice(list(range(8, 25)) * 3 + list(range(0, 64)) + [64, 65, 255])
    x, y, z = mag(rnd), mag(rnd), mag(rnd)
    # mult2
    rv = V.call("fix_point_mult2_64", q, 0, x & M32, x >> 32, stack_args=(y & M32, y >> 32))
    O.write(ostk + 16, w32(y, y >> 32))
    ro = O.call("L_fix_point_mult2_64", q, 0, x & M32, x >> 32, stack_args=(ostk,))
    v, o = (rv.stop, rv.v1 << 32 | rv.v0), (ro.stop, ro.v1 << 32 | ro.v0)
    if v[1] != model2(q, x, y): model_bad += 1
    if v != o: mism("mult2", (q, hex(x), hex(y)), v, o)
    # mult3
    rv = V.call("fix_point_mult3_64", q, 0, x & M32, x >> 32, stack_args=(y & M32, y >> 32, z & M32, z >> 32))
    O.write(ostk + 16, w32(y, y >> 32, z, z >> 32))
    ro = O.call("L_fix_point_mult3_64", q, 0, x & M32, x >> 32, stack_args=(ostk,))
    v, o = (rv.stop, rv.v1 << 32 | rv.v0), (ro.stop, ro.v1 << 32 | ro.v0)
    if v[1] != model2(q, model2(q, x, y), z): model_bad += 1
    if v != o: mism("mult3", (q, hex(x), hex(y), hex(z)), v, o)
    # exp2: x = int part << q | frac; keep the table index in range like the callers (q <= 31, int part small)
    eq = rnd.choice(list(range(0, 6)) * 3 + list(range(6, 32)) + [16] * 10)
    if eq & 0xff >= 32: eq = 16
    ip = rnd.randrange(0, 31); xs = rnd.randrange(0, 31)
    ex = ((ip << eq) | rnd.getrandbits(max(eq, 1)) & ((1 << eq) - 1)) & M32
    hiq = rnd.choice((0, 0, 0, 0x100, 0xabcd00))      # the callee masks q and out_shift to 8 bits
    rv = V.call("tisp_math_exp2", ex, eq | hiq, xs | hiq, rnd.getrandbits(32))
    ro = O.call("L_tisp_math_exp2", ex, eq | hiq, xs | hiq, rnd.getrandbits(32), stack_args=(ostk,))
    v, o = (rv.stop, rv.v0, rv.v1 if eq >= 6 else 0), (ro.stop, ro.v0, ro.v1 if eq >= 6 else 0)
    if v != o: mism("exp2", (hex(ex), eq, xs), v, o)
    # Dg2reg
    dq = rnd.choice(list(range(0, 32)) + [10] * 10)
    g0, g1, dg = rnd.getrandbits(rnd.choice((8, 12, 16, 32))), rnd.getrandbits(rnd.choice((8, 12, 16, 32))), rnd.getrandbits(rnd.choice((8, 12, 16, 32)))
    V.write(vbuf, w32(0xdeadbeef, 0xdeadbeef, g0, g1)); O.write(obuf, w32(0xdeadbeef, 0xdeadbeef, g0, g1))
    rv = V.call("JZ_Isp_Ae_Dg2reg", dq, vbuf, dg, vbuf + 8)
    ro = O.call("L_JZ_Isp_Ae_Dg2reg", dq, obuf, dg, obuf + 8, stack_args=(ostk,))
    v, o = (rv.stop, rv.v0, rv.v1, V.read(vbuf, 16)), (ro.stop, ro.v0, ro.v1, O.read(obuf, 16))
    if v != o: mism("dg2reg", (dq, hex(g0), hex(g1), hex(dg)), v, o)
    ncase += 4
ins = ", ".join("%s %d/%d" % (k, len(s), SIZES[k] // 4) for k, s in cov.items())
print("oracle_t21_fxmult: %d cases, %d mismatches; model mismatches %d; vendor insns run %s" % (ncase, bad, model_bad, ins))
sys.exit(1 if bad or model_bad else 0)
