#!/usr/bin/env python3
"""oracle_t21_subsec.py VENDOR_T21_KO OUR_T21_O [--n 1000] [--seed 539] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z): the vendor subsection (tx-isp-t21.ko 0x12d44) against our rewritten
L_subsection (OUR_T21_O = tx_isp_t21_recovered.o built by check-soc.sh) in Unicorn: subsection_map and the
fixed-point helpers run for real on both sides (vendor code vs ours).  Same tables (guard word in front of each
knot table), stack arguments at sp+16 (vendor) / through the OEM-layer csp (ours); all registers start at 0, so the
stock's uninitialised fallback register is 0 like ours.  Compared: return value and out[0..8].
Vendor reads outside the 512 bins (unchecked index) are not compared: ours clamps the index (openimp #1434, beyond
vendor); ours must complete there, the states go to DIR/t21_subsec_skip.txt.
--freeze DIR writes DIR/t21_subsec_vendor.crc (cases from tests/t21_subsec_cases.py).  Nothing of the vendor module
is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from t21_subsec_cases import cases as gen_cases

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=1000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=5_000_000); O = KoEmu(a.ours, max_insns=5_000_000)
for e, fn in ((V, "subsection"), (O, "L_subsection")):
    if fn not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, fn))
# bins sit in the middle of a zeroed 64 KiB margin on both sides: split points outside 0..4095 make the stock index
# outside the 512 bins, and both sides then read the same zeros (the host guard lays out its memory the same way)
MARGIN = 16384
buf = {id(e): (e.alloc(4 * 130), e.alloc(4 * 130), e.alloc(4 * (512 + 2 * MARGIN), bytes(4 * (512 + 2 * MARGIN))) + 4 * MARGIN, e.alloc(64), e.alloc(64)) for e in (V, O)}
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
OOB = [False]
# the four vendor bin loads (.text 0x12ed0 v0, 0x1300c v0, 0x1316c s8, 0x13170 v0): the address register must point into the 512 bins
from unicorn.mips_const import UC_MIPS_REG_V0, UC_MIPS_REG_FP
VA = V.symaddr["subsection"]; BINS = buf[id(V)][2]
def binld(uc, addr, size, reg):
    a = uc.reg_read(reg)
    if not BINS <= a < BINS + 2048: OOB[0] = True
for off, reg in ((0x12ed0, UC_MIPS_REG_V0), (0x1300c, UC_MIPS_REG_V0), (0x1316c, UC_MIPS_REG_FP), (0x13170, UC_MIPS_REG_V0)):
    V.uc.hook_add(UC_HOOK_CODE, binld, reg, VA + off - 0x12d44, VA + off - 0x12d44)
bad = 0; cov = {}; skipped = []; clamped = 0
fv = open(os.path.join(a.freeze, "t21_subsec_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed)):
    res = []; OOB[0] = False
    for e in (V, O):
        bx, by, bb, ob, cs = buf[id(e)]
        e.write(bx, P([c["gx"]] + c["kx"])); e.write(by, P([c["gy"]] + c["ky"])); e.write(bb, P(c["bins"])); e.write(ob, P(c["out0"]))
        st = [bb, c["scale"], c["q"], c["map_q"]]
        if e is V:
            r = e.call("subsection", ob, c["gain"], bx + 4, by + 4, stack_args=st)
        else:
            e.write(cs, P([0] * 4 + st))
            r = e.call("L_subsection", ob, c["gain"], bx + 4, by + 4, stack_args=(cs,))
        res.append((r.stop, r.v0, struct.unpack("<9I", e.read(ob, 36))))
    k = "clamp" if res[0][2][4] == 4091 else "free"; cov[k] = cov.get(k, 0) + 1
    if OOB[0] or (res[0][0] is not None and "unmapped" in str(res[0][0]).lower()):
        # the stock read a bin outside 0..511: ours clamps (#1434), must complete; not frozen
        if res[1][0] is not None:
            bad += 1; print("case %d: clamped index still stops: %s" % (n, res[1][0]))
        skipped.append(n); clamped += res[0] != res[1]; continue
    if res[0][0] is not None or res[1][0] is not None or res[0] != res[1]:
        bad += 1
        if bad <= 5: print("case %d: vendor %s\n  ours %s" % (n, res[0], res[1]))
    if fv: fv.write("%08x\n" % zlib.crc32(("%u|%s" % (res[0][1], ",".join(map(str, res[0][2])))).encode()))
if a.freeze: open(os.path.join(a.freeze, "t21_subsec_skip.txt"), "w").write("".join("%d\n" % k for k in skipped))
print("oracle_t21_subsec: %d cases (%d with a stock bin index outside 0..511, %d of them differ by the #1434 clamp), %d mismatches; coverage %s" % (a.n, len(skipped), clamped, bad, " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
