#!/usr/bin/env python3
"""oracle_t21_submap.py VENDOR_T21_KO OUR_T21_O [--n 2000] [--seed 539] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z): the vendor subsection_map (tx-isp-t21.ko 0x12af0) against our rewritten
L_subsection_map (OUR_T21_O = tx_isp_t21_recovered.o built by check-soc.sh) in Unicorn: same tables (knot_x, knot_y
with a guard word in front, 512 bins) and arguments; vendor stack arguments at sp+16, ours through the OEM-layer csp.
fix_point_div_32 / fix_point_mult2_32 run for real (vendor code vs our lifted helpers).  Compared: the result.
--freeze DIR writes DIR/t21_submap_vendor.crc (cases from tests/t21_submap_cases.py).  Nothing of the vendor module
is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from t21_submap_cases import cases as gen_cases

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=2_000_000); O = KoEmu(a.ours, max_insns=2_000_000)
for e, fn in ((V, "subsection_map"), (O, "L_subsection_map")):
    if fn not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, fn))
buf = {id(e): (e.alloc(4 * 130), e.alloc(4 * 130), e.alloc(4 * 512), e.alloc(64)) for e in (V, O)}
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
bad = 0; cov = {}
fv = open(os.path.join(a.freeze, "t21_submap_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed)):
    res = []
    for e in (V, O):
        bx, by, bb, cs = buf[id(e)]
        e.write(bx, P([c["gx"]] + c["kx"])); e.write(by, P([c["gy"]] + c["ky"])); e.write(bb, P(c["bins"]))
        st = [by + 4, bb, c["scale"], c["out_q"], c["q"]]
        if e is V:
            r = e.call("subsection_map", c["value"], c["base"], c["gain"], bx + 4, stack_args=st)
        else:
            e.write(cs, P([0] * 4 + st))
            r = e.call("L_subsection_map", c["value"], c["base"], c["gain"], bx + 4, stack_args=(cs,))
        res.append((r.stop, r.v0))
    k = "q%d" % c["q"]; cov[k] = cov.get(k, 0) + 1
    if res[0][0] is not None or res[1][0] is not None or res[0] != res[1]:
        bad += 1
        if bad <= 5: print("case %d: vendor %s ours %s" % (n, res[0], res[1]))
    if fv: fv.write("%08x\n" % zlib.crc32(("%u" % res[0][1]).encode()))
print("oracle_t21_submap: %d cases, %d mismatches; coverage %s" % (a.n, bad, " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
