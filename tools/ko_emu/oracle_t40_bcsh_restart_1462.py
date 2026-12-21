#!/usr/bin/env python3
"""oracle_t40_bcsh_restart_1462.py VENDOR_T40_KO OUR_T40_O BIN... [--n 300] [--seed 1462]

openimp #1462: T40 BCSH across a re-init (streamer restart, day/night refresh), vendor vs ours in Unicorn.
Vendor: tisp_bcsh_main_init(2) / tisp_bcsh_main_ev_update(lo, hi) / tisp_bcsh_main_ct_update(ct); ours:
t40_bcsh_init(2) / t40_bcsh_main_ev_update(e) / t40_bcsh_main_ct_update(ct) (static functions of the
--noinline object).  Each case starts with an init on a tuning bank (day / night bank of each BIN, plus a random
bank) and runs 12 random steps: main EV update (small moves around the 40 threshold, jumps, the same EV again),
main CT update, re-init.  Equal must be, after every step: the inner state (vendor stMainBcshInterOri, ours
t40_bcsh.in, 460 bytes), the outer tables (vendor *stMainBcshOuter, ours t40_bcsh.out, 0x574 bytes), the
system_reg_write log and a clean stop.  The OEM init keeps the EV / CT slots (+0x1b0 / +0x1bc) of the inner
state, so a re-init builds the tables at the stream's EV / CT; the pre-#1462 glue reset them to 400 / 6000.
OUR_T40_O = tx_isp_t40_recovered.o of the tree built with tests/t40_recovered_o.sh --noinline.  Nothing of the
vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("bins", nargs="*")
ap.add_argument("--n", type=int, default=300); ap.add_argument("--seed", type=int, default=1462)
a = ap.parse_args()
IN_BYTES, OUT_BYTES, PAR_OFF, BANK_LEN = 460, 0x574, 0x11e38, 0x18ff4
LOG = []
def vmalloc(e):
    p = e.alloc(e.get_reg(UC_MIPS_REG_A0)); e.write(p, bytes(e.get_reg(UC_MIPS_REG_A0))); return p
HLE = {n: (lambda e: 0) for n in ("isp_printf", "printk")}
HLE.update(vmalloc=vmalloc, REGW=lambda e: LOG.append((e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))) or 0)
V = KoEmu(a.vendor, hle=HLE); O = KoEmu(a.ours, hle=HLE)
for e in (V, O): e.stubname[e.symaddr["system_reg_write"]] = "REGW"
O.write(O.symaddr["regtrace_bcsh_user_full"], b"\0")          # the OEM CSC user-table copy
FN = {V: ("tisp_bcsh_main_init", "tisp_bcsh_main_ev_update", "tisp_bcsh_main_ct_update"),
      O: ("t40_bcsh_init", "t40_bcsh_main_ev_update", "t40_bcsh_main_ct_update")}
banks = []
for b in a.bins:
    d = open(b, "rb").read()
    banks += [d[0x18:0x18 + BANK_LEN], d[0x18 + BANK_LEN:0x18 + 2 * BANK_LEN]]
def inner(e): return e.read(e.symaddr["stMainBcshInterOri" if e is V else "t40_bcsh"], IN_BYTES)
def outer(e):
    if e is O: return e.read(e.symaddr["t40_bcsh"] + ((IN_BYTES + 3) & ~3), OUT_BYTES)
    return e.read(struct.unpack("<I", e.read(e.symaddr["stMainBcshOuter"], 4))[0], OUT_BYTES)
def step(e, op, v):
    fi, fe, fc = FN[e]
    if op == "init": return e.call(fi, 2).stop
    if op == "ev": return (e.call(fe, (v << 10) & 0xffffffff, v >> 22) if e is V else e.call(fe, v)).stop
    return e.call(fc, v).stop
rnd = random.Random(a.seed); bad = 0; ops = {}; restarts_kept = 0
for k in range(a.n):
    seed = rnd.getrandbits(32); rr = random.Random(seed)
    bank = banks[k % len(banks)] if banks and k % 4 else bytes(rr.getrandbits(8) for _ in range(BANK_LEN))
    seq = [("init", 0)]; ev = 400
    for _ in range(12):
        op = rr.choice(("ev", "ev", "ev", "ct", "init"))
        if op == "ev":
            ev = rr.choice((ev, ev + rr.randrange(-45, 46), rr.randrange(0, 20000), rr.randrange(0, 0x400000))) & 0x3fffffff
            seq.append(("ev", ev))
        else:
            seq.append((op, rr.randrange(1500, 15001) if op == "ct" else 0))
    for e in (V, O):
        e.heap_reset(); p = e.alloc(len(bank), bank)
        e.write(e.symaddr["tparamsN"], struct.pack("<I", p))
    for i, (op, v) in enumerate(seq):
        res = []
        for e in (V, O):
            LOG[:] = []; s = step(e, op, v); res.append((s, list(LOG), inner(e), outer(e)))
        ops[op] = ops.get(op, 0) + 1
        (sv, lv, iv, ov), (so, lo, io, oo) = res
        if op == "init" and i and iv[0x1b0:0x1b4] != struct.pack("<I", 400): restarts_kept += 1
        if not (sv is None and so is None and lv == lo and iv == io and ov == oo):
            bad += 1
            if bad <= 6:
                di = next((j for j in range(IN_BYTES) if iv[j] != io[j]), None)
                do = next((j for j in range(OUT_BYTES) if ov[j] != oo[j]), None)
                print("case %d step %d %s(%d): stop %s/%s writes %d/%d inner diff %s outer diff %s" % (
                    k, i, op, v, sv, so, len(lv), len(lo), None if di is None else hex(di), None if do is None else hex(do)))
            break
print("oracle_t40_bcsh_restart_1462: %d mismatches in %d cases (steps %s, %d re-inits on a kept EV != 400, %d bin banks)" % (
    bad, a.n, ops, restarts_kept, len(banks)))
sys.exit(1 if bad else 0)
