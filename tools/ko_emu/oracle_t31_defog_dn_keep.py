#!/usr/bin/env python3
"""oracle_t31_defog_dn_keep.py STOCK_T31_KO OUR_T31_TUNING_O [--n 40] [--seed 1906]

Day / night switch of the T31 defog block: the air light and transmission of the last picture stay.
Both sides start from the same random block values (180 each, bytes), run tiziano_defog_dn_params_refresh() and must leave
the same values in the four arrays and write the same 180 words to 0x58000..0x582cf.  Also: the load values are equal.
Stock: tx-isp-t31.ko 0x45640 (params_refresh 0x450a0 does not touch the arrays, their .data holds 0xc8 / 0xe6).
OUR_T31_TUNING_O = tx_isp_tuning.o built with -fkeep-static-functions.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, UC_MIPS_REG_A0, UC_MIPS_REG_A1
ap = argparse.ArgumentParser(); ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=40); ap.add_argument("--seed", type=int, default=1906)
a = ap.parse_args(); rnd = random.Random(a.seed)
ARR = ["defog_block_air_light_" + c for c in "rgb"] + ["defog_block_transmit_t"]; NB = 180
FN = "tiziano_defog_dn_params_refresh"
def side(path):
    regs = {}
    def wr(e): regs[e.get_reg(UC_MIPS_REG_A0)] = e.get_reg(UC_MIPS_REG_A1); return 0
    e = KoEmu(path, hle={"system_reg_write": wr, "printk": lambda e: 0, "isp_printf": lambda e: 0})
    if "system_reg_write" in e.symaddr: e.stubname[e.symaddr["system_reg_write"]] = "system_reg_write"
    for n in ARR + [FN]:
        if n not in e.symaddr: sys.exit("oracle_t31_defog_dn_keep: %s missing in %s" % (n, path))
    return e, regs
S = [side(a.stock), side(a.ours)]
arrays = lambda e: [e.read(e.symaddr[n], 4 * NB) for n in ARR]
bad = 0
if arrays(S[0][0]) != arrays(S[1][0]): bad += 1; print("load values differ")
for c in range(a.n):
    init = [struct.pack("<%dI" % NB, *[rnd.randrange(256) for _ in range(NB)]) for _ in ARR]; out = []
    for e, regs in S:
        regs.clear()
        for n, d in zip(ARR, init): e.write(e.symaddr[n], d)
        r = e.call(FN)
        if r.stop: sys.exit("oracle_t31_defog_dn_keep: stopped: %s" % r.stop)
        w = {k: v for k, v in regs.items() if 0x58000 <= k < 0x582d0}
        if len(w) != NB: sys.exit("oracle_t31_defog_dn_keep: %d block words written, not %d" % (len(w), NB))
        out.append((w, arrays(e)))
    if out[0] != out[1]:
        bad += 1
        if bad <= 3: k = min(x for x in out[0][0] if out[0][0][x] != out[1][0][x]); print("case %d: %#x stock %#x ours %#x" % (c, k, out[0][0][k], out[1][0][k]))
print("oracle_t31_defog_dn_keep: %d mismatches in %d cases" % (bad, a.n)); sys.exit(1 if bad else 0)
