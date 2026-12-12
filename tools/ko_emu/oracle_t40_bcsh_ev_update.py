#!/usr/bin/env python3
"""oracle_t40_bcsh_ev_update.py VENDOR_T40_KO OUR_T40_O [--n 600] [--seed 539]

openimp #539 (de-lift worker W): T40 tisp_bcsh_ev_update and tisp_bcsh_ev_set_parameter, vendor vs ours in Unicorn on the same heap layout.
The BCSH context is a block of 72 pointer words, each to its own 64-byte random buffer; the EV node table
(context +0xe8, 9 words) is ascending, sometimes with equal or out-of-order nodes, and the EV (word behind
context +0x98) falls below, on, between and above the nodes.  tisp_bcsh_ev_update_TransitParam and
tisp_bcsh_ev_set_parameter are trapped (arguments recorded): equal must be every heap byte, the call log and v0.
Second part: tisp_bcsh_ev_set_parameter itself on the same kind of context, system_reg_write trapped (register,
value and order recorded, returns a random value): equal must be the write log and v0.
OUR_T40_O = tx_isp_t40_recovered.o of the tree (Kbuild flags).  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, HEAP
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--with-transit", action="store_true", help="run the modules' own TransitParam (not trapped)")
ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
LOG = []
rec = lambda tag: (lambda e: LOG.append((tag, e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))) or 0)
HLE = {n: (lambda e: 0) for n in ("isp_printf", "printk")}
REGRET = [0]
HLE.update(TRANSIT=rec("transit"), SETPAR=rec("set_parameter"),
           REGW=lambda e: LOG.append(("w", e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))) or REGRET[0])
V = KoEmu(a.vendor, hle=HLE); O = KoEmu(a.ours, hle=HLE)
for e in (V, O):
    if not a.with_transit: e.stubname[e.symaddr["tisp_bcsh_ev_update_TransitParam"]] = "TRANSIT"
    e.stubname[e.symaddr["tisp_bcsh_ev_set_parameter"]] = "SETPAR"
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
NW, BUF = 72, 64
rnd = random.Random(a.seed); bad = 0; kinds = {}
for k in range(a.n):
    seed = rnd.getrandbits(32); res = []
    for e in (V, O):
        rr = random.Random(seed); e.heap_reset()
        ctx = e.alloc(4 * NW); bufs = []
        for i in range(NW):
            small = rr.random() < 0.5
            bufs.append(e.alloc(BUF, b"".join(struct.pack("<I", rr.randrange(0, 0x10000) if small else rr.getrandbits(32))
                                              for _ in range(BUF // 4))))
        e.write(ctx, P(bufs))
        step = rr.choice((1, 16, 256, 4096, 1 << 20))
        nodes = sorted(rr.randrange(0, 9 * step + 1) for _ in range(9))
        if rr.random() < 0.15: nodes[rr.randrange(8)] = nodes[rr.randrange(9)]          # equal / out-of-order node
        e.write(bufs[0xe8 // 4], P(nodes))
        mode = rr.randrange(5)
        ev = (nodes[0] - rr.randrange(0, 3), nodes[8] + rr.randrange(0, 3), rr.choice(nodes),
              rr.randrange(nodes[0], nodes[8] + 1), rr.getrandbits(32))[mode] & 0xffffffff
        e.write(bufs[0x98 // 4], P([ev]))
        LOG[:] = []
        r = e.call("tisp_bcsh_ev_update", ctx, seed & 1)
        res.append((r.stop, r.v0, list(LOG), e.read(HEAP, e.heap_ptr - HEAP)))
        kind = mode
    kinds[kind] = kinds.get(kind, 0) + 1
    (sv, vv, lv, hv), (so, vo, lo, ho) = res
    if not (sv is None and so is None and vv == vo and lv == lo and hv == ho):
        bad += 1
        if bad <= 6:
            diff = [i for i in range(0, min(len(hv), len(ho)), 4) if hv[i:i + 4] != ho[i:i + 4]]
            print("case %d mode %d: stop %s/%s v0 %#x/%#x calls %s / %s heap words differ %d (first %s)" % (
                k, kind, sv, so, vv, vo, lv, lo, len(diff), [hex(x) for x in diff[:4]]))
print("oracle_t40_bcsh_ev_update: tisp_bcsh_ev_update %d mismatches in %d cases (EV modes %s)" % (bad, a.n, kinds))
bad1 = bad
for e in (V, O):
    del e.stubname[e.symaddr["tisp_bcsh_ev_set_parameter"]]
    e.stubname[e.symaddr["system_reg_write"]] = "REGW"
for k in range(a.n):
    seed = rnd.getrandbits(32); res = []; REGRET[0] = rnd.choice((0, 0, 0xffffffed, rnd.getrandbits(32)))
    for e in (V, O):
        rr = random.Random(seed); e.heap_reset()
        ctx = e.alloc(4 * NW)
        e.write(ctx, P([e.alloc(BUF, bytes(rr.getrandbits(8) for _ in range(BUF))) for _ in range(NW)]))
        LOG[:] = []
        r = e.call("tisp_bcsh_ev_set_parameter", ctx, rr.choice((0, 1, 2, 0x80000000)))
        res.append((r.stop, r.v0, list(LOG)))
    (sv, vv, lv), (so, vo, lo) = res
    if not (sv is None and so is None and vv == vo and lv == lo):
        bad += 1
        if bad - bad1 <= 4:
            print("set_parameter case %d: stop %s/%s v0 %#x/%#x writes %d/%d first diff %s" % (
                k, sv, so, vv, vo, len(lv), len(lo), next(((x, y) for x, y in zip(lv, lo) if x != y), None)))
print("oracle_t40_bcsh_ev_update: tisp_bcsh_ev_set_parameter %d mismatches in %d cases" % (bad - bad1, a.n))
sys.exit(1 if bad else 0)
