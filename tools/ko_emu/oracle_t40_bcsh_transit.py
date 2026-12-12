#!/usr/bin/env python3
"""oracle_t40_bcsh_transit.py VENDOR_T40_KO OUR_T40_O [--n 1000] [--seed 539]

openimp #539 (de-lift worker W2): T40 tisp_bcsh_ev_update_TransitParam, vendor vs ours in Unicorn on the same heap.
The BCSH context is a block of 72 pointer words, each to its own 64-byte random buffer (small or full-range words);
the saturation / brightness / contrast bytes (context +0xc0 / +0xb8 / +0xbc) take 0, 127, 128, 129, 255 or random
values, the luma curve enable word (context +0xfc word 0) is 0 or not, and s_bcsh_mjpeg_mode and the channel Y range
bytes are set per case (vendor s_bcsh_mjpeg_y_range_low/high, ours t40_bcsh_mjpeg_y_low/high).
Pass 1 runs the modules' own callees (tisp_bcsh_StrenCal, .part.0, tisp_bcsh_Toffset_RGB2YUV): equal must be every
heap byte and a clean stop.  Pass 2 traps tisp_bcsh_StrenCal.part.0 (5 arguments) and tisp_bcsh_Toffset_RGB2YUV (random return): equal must be
the call log and every heap byte.
OUR_T40_O = tx_isp_t40_recovered.o of the tree (Kbuild flags).  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, HEAP
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=1000); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
LOG = []; RET = [0]
def rec(tag):
    def f(e):
        sp = e.get_reg(UC_MIPS_REG_SP); st = struct.unpack("<2I", e.read(sp + 16, 8))
        LOG.append((tag, e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1), e.get_reg(UC_MIPS_REG_A2),
                    e.get_reg(UC_MIPS_REG_A3)) + {"stren0": st[:1], "stren": st, "toff": ()}[tag])
        RET[0] = (RET[0] * 1103515245 + 12345) & 0xffffffff
        return RET[0] & 0xffff
    return f
HLE = {n: (lambda e: 0) for n in ("isp_printf", "printk")}
HLE.update(STREN0=rec("stren0"), STREN=rec("stren"), TOFF=rec("toff"))
V = KoEmu(a.vendor, hle=HLE); O = KoEmu(a.ours, hle=HLE)
FN = "tisp_bcsh_ev_update_TransitParam"
# trapped in pass 2; the OEM tisp_bcsh_StrenCal(.., 1) calls stay native (ours: the static t40_bcsh_strencal_hi)
CALLEES = (("tisp_bcsh_StrenCal.part.0", "STREN0"), ("tisp_bcsh_Toffset_RGB2YUV", "TOFF"))
def callee(e, n): return e.symaddr.get(n) or e.symaddr[n.replace(".part.0", "_part_0")]
YR = {V: ("s_bcsh_mjpeg_y_range_low", "s_bcsh_mjpeg_y_range_high"), O: ("t40_bcsh_mjpeg_y_low", "t40_bcsh_mjpeg_y_high")}
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
NW, BUF = 72, 64
BYTES = (0, 127, 128, 129, 255, None)
def run(trap):
    rnd = random.Random(a.seed + trap); bad = 0
    for e in (V, O):
        for n, s in CALLEES:
            if trap: e.stubname[callee(e, n)] = s
            else: e.stubname.pop(callee(e, n), None)
    for k in range(a.n):
        seed = rnd.getrandbits(32); res = []
        for e in (V, O):
            rr = random.Random(seed); e.heap_reset(); RET[0] = seed
            ctx = e.alloc(4 * NW); bufs = []
            for i in range(NW):
                small = rr.random() < 0.6
                bufs.append(e.alloc(BUF, b"".join(struct.pack("<I", rr.randrange(0, 0x800) if small else rr.getrandbits(32))
                                                  for _ in range(BUF // 4))))
            e.write(ctx, P(bufs))
            for off in (0xb8, 0xbc, 0xc0):
                b = rr.choice(BYTES); e.write(bufs[off // 4], bytes([rr.randrange(256) if b is None else b]))
            e.write(bufs[0xfc // 4], P([rr.choice((0, 1, rr.getrandbits(32)))]))
            mode = bytes(rr.choice((0, 1, 1, 2)) for _ in range(2))
            e.write(e.symaddr["s_bcsh_mjpeg_mode"], mode)
            for n in YR[e]: e.write(e.symaddr[n], bytes(rr.randrange(256) for _ in range(2)))
            LOG[:] = []
            r = e.call(FN, ctx, rr.choice((0, 1)))
            res.append((r.stop, list(LOG), e.read(HEAP, e.heap_ptr - HEAP)))
        (sv, lv, hv), (so, lo, ho) = res
        if not (sv is None and so is None and lv == lo and hv == ho):
            bad += 1
            if bad <= 6:
                diff = [i for i in range(0, min(len(hv), len(ho)), 4) if hv[i:i + 4] != ho[i:i + 4]]
                print("pass %d case %d: stop %s/%s calls %d/%d first diff %s heap words differ %d (first %s)" % (
                    trap + 1, k, sv, so, len(lv), len(lo), next(((x, y) for x, y in zip(lv, lo) if x != y), None),
                    len(diff), [hex(x) for x in diff[:4]]))
    print("oracle_t40_bcsh_transit: pass %d (%s) %d mismatches in %d cases" % (
        trap + 1, "callees trapped" if trap else "own callees", bad, a.n))
    return bad
sys.exit(1 if run(0) + run(1) else 0)
