#!/usr/bin/env python3
"""oracle_t23_submap.py VENDOR_T23_KO OUR_T23_O [--n 2000] [--seed 539] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z5): the vendor subsection_map (tx-isp-t23.ko 0x2a390, 620 bytes) against our
rewritten LD_subsection_map (OUR_T23_O = tx_isp_t23_core.o built by check-soc.sh) in Unicorn: same tables (int16
knot_x / knot_y with a guard halfword in front, 512 int32 bins) and arguments; vendor stack arguments at sp+16, ours
through the OEM-layer csp.  fix_point_div_32 / fix_point_mult2_32 run for real (vendor code vs our lifted helpers).
Compared: the result.  Coverage: share of the vendor instructions executed.  --freeze DIR writes
DIR/t23_submap_vendor.crc (cases from tests/t23_submap_cases.py).  Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from t23_submap_cases import cases as gen_cases

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=2_000_000); O = KoEmu(a.ours, max_insns=2_000_000)
for e, fn in ((V, "subsection_map"), (O, "LD_subsection_map")):
    if fn not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, fn))
VA = V.symaddr["subsection_map"]; VEND = VA + 620; SEEN = set()
def cv_(uc, addr, size, ud): SEEN.add(addr)
V.uc.hook_add(UC_HOOK_CODE, cv_, None, VA, VEND - 1)
buf = {id(e): (e.alloc(4 * 130), e.alloc(4 * 130), e.alloc(4 * 512), e.alloc(64)) for e in (V, O)}
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
H = lambda ws: struct.pack("<%dh" % len(ws), *ws)
bad = 0; cov = {}
fv = open(os.path.join(a.freeze, "t23_submap_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed)):
    res = []
    for e in (V, O):
        bx, by, bb, cs = buf[id(e)]
        e.write(bx, H([c["gx"]] + c["kx"])); e.write(by, H([c["gy"]] + c["ky"])); e.write(bb, P(c["bins"]))
        if struct.unpack("<129h", e.read(bx + 2, 258)) != tuple(c["kx"]): sys.exit("oracle: input not written")
        st = [by + 2, bb, c["scale"], c["out_q"], c["q"], c["mode"]]
        if e is V:
            r = e.call("subsection_map", c["value"], c["base"], c["gain"], bx + 2, stack_args=st)
        else:
            e.write(cs, P([0] * 4 + st))
            r = e.call("LD_subsection_map", c["value"], c["base"], c["gain"], bx + 2, stack_args=(cs,))
        res.append((r.stop, r.v0))
    for k in ("q%d" % c["q"], "mode%d" % min(c["mode"], 2)): cov[k] = cov.get(k, 0) + 1
    if res[0][0] is not None or res[1][0] is not None or res[0] != res[1]:
        bad += 1
        if bad <= 5: print("case %d: vendor %s ours %s" % (n, res[0], res[1]))
    if fv: fv.write("%08x\n" % zlib.crc32(("%u" % res[0][1]).encode()))
miss = sorted(set(range(VA, VEND, 4)) - SEEN)
print("oracle_t23_submap: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (a.n, bad,
      len(SEEN), (VEND - VA) // 4, " ".join("%x" % (x - VA + 0x2a390) for x in miss[:10]) or "-",
      " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
