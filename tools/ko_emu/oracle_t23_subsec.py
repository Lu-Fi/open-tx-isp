#!/usr/bin/env python3
"""oracle_t23_subsec.py VENDOR_T23_KO OUR_T23_O [--n 2000] [--seed 539] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z5): the vendor subsection (tx-isp-t23.ko 0x2a5fc, 1488 bytes) against our
rewritten LD_subsection (OUR_T23_O = tx_isp_t23_core.o built by check-soc.sh) in Unicorn on the states of
tests/t23_subsec_cases.py.  subsection_map and the fix_point helpers run for real on both sides (vendor code vs our
rewritten / lifted functions).  The bins sit inside a large window filled by ext(k) (the stock does not range-check
its bin indices; ours clamps them, openimp #1391, beyond vendor): states where the vendor reads a bin outside
0..511 are not compared (ours must complete) and go to DIR/t23_subsec_skip.txt instead of the crc file.  Compared: out[0..8] and v0.  Coverage: share of the vendor instructions executed.  --freeze DIR
writes DIR/t23_subsec_vendor.crc.  Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_READ
import t23_subsec_cases as C

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=5_000_000); O = KoEmu(a.ours, max_insns=5_000_000)
for e, fn in ((V, "subsection"), (O, "LD_subsection")):
    if fn not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, fn))
VA = V.symaddr["subsection"]; VEND = VA + 1488; SEEN = set()
def cv_(uc, addr, size, ud): SEEN.add(addr)
V.uc.hook_add(UC_HOOK_CODE, cv_, None, VA, VEND - 1)
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
H = lambda ws: struct.pack("<%dh" % len(ws), *ws)
W = 2 * C.EXT + 512; EXTW = P([C.ext(k) for k in range(W)])
buf = {id(e): (e.alloc(4 * 130), e.alloc(4 * 130), e.alloc(4 * W), e.alloc(64), e.alloc(64)) for e in (V, O)}
OOB = [False]
def oob(uc, acc, addr, size, val, ud): OOB[0] = True
bw0, bb0 = buf[id(V)][2], buf[id(V)][2] + 4 * C.EXT     # vendor reads of the ext window = bin index outside 0..511
V.uc.hook_add(UC_HOOK_MEM_READ, oob, None, bw0, bb0 - 1); V.uc.hook_add(UC_HOOK_MEM_READ, oob, None, bb0 + 2048, bw0 + 4 * W - 1)
bad = 0; cov = {}; clamped = 0
fv = open(os.path.join(a.freeze, "t23_subsec_vendor.crc"), "w") if a.freeze else None
stopped = []
for n, c in C.cases(a.n, a.seed):
    res = []; OOB[0] = False
    for e in (V, O):
        bx, by, bw, cs, ob = buf[id(e)]; bb = bw + 4 * C.EXT
        e.write(bx, H([c["gx"]] + c["kx"])); e.write(by, H([c["gy"]] + c["ky"])); e.write(bw, EXTW); e.write(bb, P(c["bins"]))
        e.write(ob, P([0x5a5a0000 + k for k in range(12)]))
        if struct.unpack("<512I", e.read(bb, 2048)) != tuple(x & 0xffffffff for x in c["bins"]): sys.exit("oracle: input not written")
        st = [bb, c["scale"], c["qs"], c["q"], c["mode"]]
        if e is V: r = e.call("subsection", ob, c["gain"], bx + 2, by + 2, stack_args=st)
        else:
            e.write(cs, P([0] * 4 + st)); r = e.call("LD_subsection", ob, c["gain"], bx + 2, by + 2, stack_args=(cs,))
        res.append((r.stop, r.v0, struct.unpack("<12I", e.read(ob, 48))))
    for k in ("qs%d" % c["qs"], "mode%d" % min(c["mode"], 2), "o4hi" if res[0][2][4] == 4091 else "o4lo"): cov[k] = cov.get(k, 0) + 1
    if OOB[0] or (res[0][0] is not None and "unmapped" in str(res[0][0]).lower()):
        # the stock read a bin outside 0..511 (or outside memory): ours clamps (openimp #1391, beyond vendor);
        # ours must complete; not frozen, listed in the skip file
        if res[1][0] is not None:
            bad += 1; print("case %d: clamped index still stops: %s" % (n, res[1][0]))
        stopped.append(n); clamped += res[0] != res[1]; continue
    if res[0][0] is not None or res[1][0] is not None or res[0] != res[1]:
        bad += 1
        if bad <= 5: print("case %d: vendor %s ours %s" % (n, res[0], res[1]))
    if fv: fv.write("%08x\n" % zlib.crc32((",".join("%x" % x for x in res[0][2]) + "|%x" % res[0][1]).encode()))
if a.freeze: open(os.path.join(a.freeze, "t23_subsec_skip.txt"), "w").write("".join("%d\n" % k for k in stopped))
miss = sorted(set(range(VA, VEND, 4)) - SEEN)
print("oracle_t23_subsec: %d cases (%d with a stock bin index outside 0..511, %d of them differ by the #1391 clamp), %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (a.n, len(stopped), clamped, bad,
      len(SEEN), (VEND - VA) // 4, " ".join("%x" % (x - VA + 0x2a5fc) for x in miss[:10]) or "-",
      " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
