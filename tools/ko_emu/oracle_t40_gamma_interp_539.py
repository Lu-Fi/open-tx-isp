#!/usr/bin/env python3
"""oracle_t40_gamma_interp_539.py VENDOR_T40_KO OUR_T40_O [--n 3000] [--seed 539]

openimp #539: vendor tisp_gamma_interp_by_ev vs ours (readable rewrite) in Unicorn.  The gamma context of the vinum
(vendor table from its lui/addiu, ours t40_gamma_ctx_tab) points into a KSEG0 window (ours checks kernel pointers):
ctx word 1 -> {ev_tab, -, weight}, word 2 -> current weight, word 4 -> last EV.  Compared: return value, current
weight, last EV and the whole window.  Cases: random / equal / edge EV knots, EV on and around the knots, manual
0/1/other, force byte 0/1/0x100 (only the low byte counts), current weight equal / not equal to the result.
OUR_T40_O = tx_isp_t40_recovered.o of the tree (Kbuild flags).  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
PH, SZ = 0x08000000, 0x1000; K = 0x80000000 | PH

def setup(path, vendor):
    e = KoEmu(path)
    e.uc.mem_map(PH, SZ)
    if vendor:
        # the ctx table address from the relocated 'lui v0,hi; addiu v0,v0,lo' at the function start (ko-independent)
        w0, w1 = struct.unpack("<II", e.read(e.addr("tisp_gamma_interp_by_ev"), 8))
        assert w0 >> 16 == 0x3c02 and w1 >> 16 == 0x2442, "unexpected vendor prologue"
        lo = w1 & 0xffff; tab = ((w0 & 0xffff) << 16) + (lo - 0x10000 if lo & 0x8000 else lo)
    else:
        tab = e.addr("t40_gamma_ctx_tab")
    return e, tab

V, VT = setup(a.vendor, True); O, OT = setup(a.ours, False)
rnd = random.Random(a.seed); bad = 0

def knots(k):
    m = k % 5
    if m == 0: return sorted(rnd.randrange(0, 1 << 32) for _ in range(10))
    if m == 1: return sorted(rnd.randrange(0, 4000) for _ in range(10))
    if m == 2:      # repeated knots (division guard)
        b = sorted(rnd.randrange(0, 50) for _ in range(10)); return b
    if m == 3: return [rnd.randrange(0, 1 << 32) for _ in range(10)]      # unsorted
    return [0x100 * (i + 1) for i in range(10)]

for k in range(a.n):
    vinum = k & 1
    kt = knots(k); wt = bytes(rnd.getrandbits(8) for _ in range(10))
    c = rnd.random()
    if c < 0.4: ev = rnd.choice(kt) + rnd.choice((-1, 0, 1))
    elif c < 0.5: ev = rnd.choice((0, 0xffffffff, kt[0] - 1, kt[9], kt[9] - 1))
    else: ev = rnd.randrange(0, (max(kt) + 2) if max(kt) < (1 << 31) else (1 << 32))
    ev &= 0xffffffff
    manual = rnd.choice((0, 0, 0, 1, 2, 0x80000000))
    force = rnd.choice((0, 0, 1, 0x100, 0xff))
    cur = rnd.choice((rnd.getrandbits(8), wt[rnd.randrange(10)], rnd.getrandbits(32)))
    win = bytearray(SZ)
    struct.pack_into("<5I", win, 0, 0x11111111, K + 0x40, K + 0x100, 0x33333333, K + 0x104)
    struct.pack_into("<3I", win, 0x40, K + 0x80, 0x22222222, K + 0xc0)
    struct.pack_into("<10I", win, 0x80, *kt); win[0xc0:0xca] = wt
    struct.pack_into("<2I", win, 0x100, cur, rnd.getrandbits(32))
    out = []
    for e, tab in ((V, VT), (O, OT)):
        e.write(PH, bytes(win)); e.write(tab, struct.pack("<2I", K if vinum == 0 else 0, K if vinum == 1 else 0))
        r = e.call("tisp_gamma_interp_by_ev", vinum, rnd.getrandbits(32) if e is V else 0, ev, manual, stack_args=(force,))
        out.append((r.stop, r.v0, e.read(PH, SZ)))
    if out[0] != out[1] or out[0][0] is not None:
        bad += 1
        if bad <= 6:
            print("case %d ev %#x manual %#x force %#x: vendor stop %s v0 %#x cur %#x / ours stop %s v0 %#x cur %#x" % (
                k, ev, manual, force, out[0][0], out[0][1], struct.unpack_from("<I", out[0][2], 0x100)[0],
                out[1][0], out[1][1], struct.unpack_from("<I", out[1][2], 0x100)[0]))
print("oracle_t40_gamma_interp_539: %d cases, %d mismatches" % (a.n, bad))
sys.exit(1 if bad else 0)
