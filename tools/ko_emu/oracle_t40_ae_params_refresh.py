#!/usr/bin/env python3
"""oracle_t40_ae_params_refresh.py VENDOR_T40_KO OUR_T40_O [--n 1000] [--seed 539]

openimp #539 (de-lift worker W2): T40 tisp_ae_params_refresh, vendor vs ours in Unicorn on the same heap.
World: AE ori pointer table (128 words, each to its own 256-byte random buffer), main and second AE outer blocks
(stMainAeOuter / stSecAeOuter, 4200 bytes each, distinct), tuning bank (4200 random bytes); the pending / mode bytes
(*ctx[39], *ctx[43]) take 0 / 1 / other, the zone table counts (ctx[71] halfwords 1 and 3) 0..20, channel 0 or 1.
memcpy runs natively and is logged (destination block + offset, source block + offset, length) in call order.
Equal must be: the memcpy log, every heap byte, v0 and a clean stop.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, HEAP
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=1000); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
LOG = []; BLK = []
def where(v):
    for name, base, size in BLK:
        if base <= v < base + size: return (name, v - base)
    return v
def memcpy(e):
    d, s, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2))
    LOG.append((where(d), where(s), n)); e.write(d, e.read(s, n)); return d
V = KoEmu(a.vendor, hle={"memcpy": memcpy}); O = KoEmu(a.ours, hle={"memcpy": memcpy})
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
rnd = random.Random(a.seed); bad = 0
for k in range(a.n):
    seed = rnd.getrandbits(32); res = []
    for e in (V, O):
        rr = random.Random(seed); e.heap_reset(); BLK[:] = []
        def blk(name, n, data):
            p = e.alloc(n, data); BLK.append((name, p, n)); return p
        ctx = blk("ctx", 4 * 128, None)
        bufs = [blk("b%d" % i, 256, bytes(rr.getrandbits(8) for _ in range(256))) for i in range(128)]
        e.write(ctx, P(bufs))
        e.write(bufs[39], bytes([rr.choice((0, 0, 1, 7))])); e.write(bufs[43], bytes([rr.choice((1, 1, 0, 2))]))
        roi = list(struct.unpack("<4H", e.read(bufs[71], 8)))
        roi[1] = rr.choice((0, rr.randrange(1, 21))); roi[3] = rr.choice((0, rr.randrange(1, 16)))
        e.write(bufs[71], struct.pack("<4H", *roi))
        mo = blk("main_outer", 4200, bytes(rr.getrandbits(8) for _ in range(4200)))
        so = blk("sec_outer", 4200, bytes(rr.getrandbits(8) for _ in range(4200)))
        bank = blk("bank", 4200, bytes(rr.getrandbits(8) for _ in range(4200)))
        e.write(e.symaddr["stMainAeOuter"], P([mo])); e.write(e.symaddr["stSecAeOuter"], P([so]))
        LOG[:] = []
        r = e.call("tisp_ae_params_refresh", ctx, rr.choice((0, 1)), bank)
        res.append((r.stop, r.v0, list(LOG), e.read(HEAP, e.heap_ptr - HEAP)))
    (sv, vv, lv, hv), (so_, vo, lo, ho) = res
    if not (sv is None and so_ is None and vv == vo and lv == lo and hv == ho):
        bad += 1
        if bad <= 5:
            diff = [i for i in range(0, min(len(hv), len(ho)), 4) if hv[i:i + 4] != ho[i:i + 4]]
            print("case %d: stop %s/%s v0 %#x/%#x memcpy %d/%d first diff %s heap words differ %d (first %s)" % (
                k, sv, so_, vv, vo, len(lv), len(lo), next(((x, y) for x, y in zip(lv, lo) if x != y), None),
                len(diff), [hex(x) for x in diff[:4]]))
print("oracle_t40_ae_params_refresh: %d mismatches in %d cases" % (bad, a.n))
sys.exit(1 if bad else 0)
