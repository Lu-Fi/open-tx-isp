#!/usr/bin/env python3
"""oracle_t21_subsec.py VENDOR_T21_KO OUR_T21_O [--n 1000] [--seed 539] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z): the vendor subsection (tx-isp-t21.ko 0x12d44) against our rewritten
L_subsection (OUR_T21_O = tx_isp_t21_recovered.o built by check-soc.sh) in Unicorn: subsection_map and the
fixed-point helpers run for real on both sides (vendor code vs ours).  Same tables (guard word in front of each
knot table), stack arguments at sp+16 (vendor) / through the OEM-layer csp (ours); all registers start at 0, so the
stock's uninitialised fallback register is 0 like ours.  Compared: return value and out[0..8].
--freeze DIR writes DIR/t21_subsec_vendor.crc (cases from tests/t21_subsec_cases.py).  Nothing of the vendor module
is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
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
bad = 0; cov = {}
fv = open(os.path.join(a.freeze, "t21_subsec_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed)):
    res = []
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
    if res[0][0] is not None or res[1][0] is not None or res[0] != res[1]:
        bad += 1
        if bad <= 5: print("case %d: vendor %s\n  ours %s" % (n, res[0], res[1]))
    if fv: fv.write("%08x\n" % zlib.crc32(("%u|%s" % (res[0][1], ",".join(map(str, res[0][2])))).encode()))
print("oracle_t21_subsec: %d cases, %d mismatches; coverage %s" % (a.n, bad, " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
