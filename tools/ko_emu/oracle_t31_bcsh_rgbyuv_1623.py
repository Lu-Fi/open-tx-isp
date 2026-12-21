#!/usr/bin/env python3
"""oracle_t31_bcsh_rgbyuv_1623.py VENDOR_T31_KO OUR_T31_TUNING_O [--n 3000] [--seed 1623]

Cross-SoC check of openimp #1623 / #1624 on T31: tiziano_bcsh_Tccm_RGBYUV(out, M, CCM, Minv), vendor vs ours in Unicorn.
The vendor (0x28a48) reads the hue byte bcsh_hue, interpolates CosValue / SinValue over HueIndex (entries 0..1 below
60, 1..2 above) and multiplies with fix_point_mult2_32(16, |a|, |b|) (the CCM stage with |ccm| << 6).  Ours reads
bcsh_hue_scaled.  Each case: random hue (mostly the reachable 0..120, some 121..255), M / Minv the module tables or
random, CCM small (14-bit register range), mid or full 32-bit random.  Equal must be the nine output words and a clean stop.
OUR_T31_TUNING_O = tx_isp_tuning.o built with -fkeep-static-functions (the function is static).
Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=1623)
a = ap.parse_args()
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3
def div64_s64(e):                               # kernel div64_s64: C division (toward zero), 64-bit result in v0:v1
    s64 = lambda x: x - (1 << 64) if x >> 63 else x
    n = s64(e.get_reg(UC_MIPS_REG_A0) | e.get_reg(UC_MIPS_REG_A1) << 32)
    d = s64(e.get_reg(UC_MIPS_REG_A2) | e.get_reg(UC_MIPS_REG_A3) << 32)
    q = (abs(n) // abs(d)) * (1 if (n < 0) == (d < 0) else -1) if d else 0
    q &= (1 << 64) - 1
    return (q & 0xffffffff, q >> 32)
V, O = KoEmu(a.vendor), KoEmu(a.ours, hle={"div64_s64": div64_s64})
FN = "tiziano_bcsh_Tccm_RGBYUV"
for e, h in ((V, "bcsh_hue"), (O, "bcsh_hue_scaled")):
    if FN not in e.symaddr or h not in e.symaddr:
        sys.exit("oracle_t31_bcsh_rgbyuv_1623: %s or %s missing (build ours with -fkeep-static-functions)" % (FN, h))
rd = lambda e, ad: list(struct.unpack("<9i", e.read(ad, 36)))
MM = (rd(V, V.symaddr["MMatrix"]), rd(V, V.symaddr["MinvMatrix"]))
for e, n in ((O, "tiziano_MMatrix"), (O, "tiziano_MinvMatrix")):
    if n in e.symaddr and rd(e, e.symaddr[n]) != MM[n == "tiziano_MinvMatrix"]:
        sys.exit("oracle_t31_bcsh_rgbyuv_1623: %s differs from the vendor table" % n)
rnd = random.Random(a.seed)
def mat(kind):
    if kind == 0: return [rnd.randint(-8192, 8191) for _ in range(9)]
    if kind == 1: return [rnd.randint(-(1 << 22), 1 << 22) for _ in range(9)]
    return [rnd.randint(-(1 << 31), (1 << 31) - 1) for _ in range(9)]
bad = 0; hues = set()
for c in range(a.n):
    hue = rnd.randint(0, 120) if c % 8 else rnd.randint(0, 255)
    if c < 121: hue = c                                  # every reachable hue once
    hues.add(hue)
    m = MM[0] if c % 3 else mat(rnd.choice((0, 1)))
    minv = MM[1] if c % 3 else mat(rnd.choice((0, 1)))
    ccm = mat(0 if c % 4 else rnd.choice((1, 2)))
    outs = []
    for e, h in ((V, "bcsh_hue"), (O, "bcsh_hue_scaled")):
        e.heap_reset(); e.write(e.symaddr[h], bytes([hue]))
        po = e.alloc(36, b"\0" * 36)
        pm, pc, pi = (e.alloc(36, struct.pack("<9i", *x)) for x in (m, ccm, minv))
        r = e.call(FN, po, pm, pc, pi)
        outs.append((rd(e, po), r.stop))
    if outs[0] != outs[1]:
        bad += 1
        if bad <= 5: print("case %d hue %d ccm %s\n  vendor %s\n  ours   %s" % (c, hue, ccm, outs[0], outs[1]))
print("oracle_t31_bcsh_rgbyuv_1623: %d mismatches in %d cases (%d distinct hues)" % (bad, a.n, len(hues)))
sys.exit(1 if bad else 0)
