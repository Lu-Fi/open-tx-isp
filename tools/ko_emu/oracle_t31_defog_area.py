#!/usr/bin/env python3
"""oracle_t31_defog_area.py STOCK_T31_KO OUR_T31_TUNING_O [--n 40] [--seed 1906]

T31 defog block mean: tiziano_defog_init(width, height), then one soft process run on random block sums.  Both sides must
leave the same 180 values in defog_block_mean_y_last, for the sizes with a stock table and one size without.
Stock: tx-isp-t31.ko, reciprocals {normal, narrow column, low row, corner} at .data 0x2a0d4.
OUR_T31_TUNING_O = tx_isp_tuning.o built with -fkeep-static-functions.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3
ap = argparse.ArgumentParser(); ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=40); ap.add_argument("--seed", type=int, default=1906)
a = ap.parse_args(); rnd = random.Random(a.seed); NB = 180
SUM = ["defog_sum_block_" + c for c in "rgb"]; OUT = "defog_block_mean_y_last"; RUN = "tiziano_defog_algorithm"
SIZES = [(1280, 720), (1920, 1080), (2304, 1296), (2560, 1440), (2560, 1920), (2592, 1944), (720, 576)]
def side(path):
    nop = lambda e: 0
    def div(e):
        x = e.get_reg(UC_MIPS_REG_A0) | e.get_reg(UC_MIPS_REG_A1) << 32; y = e.get_reg(UC_MIPS_REG_A2) | e.get_reg(UC_MIPS_REG_A3) << 32
        q = x // max(1, y); return (q & 0xffffffff, q >> 32)
    h = {n: nop for n in ("system_reg_write", "printk", "isp_printf", "system_irq_func_set", "tisp_event_set_cb", "kfree", "private_kfree", "vfree", "private_vfree")}
    h["div64_u64"] = div
    def do_div(e):
        p, base = e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1); n = struct.unpack("<Q", e.read(p, 8))[0]
        e.write(p, struct.pack("<Q", n // base)); return n % base
    h["__div64_32"] = do_div
    for n in ("private_kmalloc", "__kmalloc", "vmalloc", "vzalloc", "private_vmalloc"): h[n] = lambda e: e.alloc(e.get_reg(UC_MIPS_REG_A0), align=64)
    h["kmem_cache_alloc"] = lambda e: e.alloc(0x4000, align=64)
    e = KoEmu(path, hle=h, max_insns=200_000_000)
    for n in h:
        if n in e.symaddr: e.stubname[e.symaddr[n]] = n
    for n in SUM + [OUT, RUN, "tiziano_defog_init"]:
        if n not in e.symaddr: sys.exit("oracle_t31_defog_area: %s missing in %s" % (n, path))
    return e
S = [side(a.stock), side(a.ours)]; bad = 0; cases = 0
def call(e, f, *v):
    r = e.call(f, *v)     # the instruction cap ends a call without a stop reason
    if r.stop or r.insns >= e.max_insns: sys.exit("oracle_t31_defog_area: %s stopped: %s after %d" % (f, r.stop, r.insns))
for w, h in SIZES:
    for e in S: call(e, "tiziano_defog_init", w, h)
    px = (w // 36) * (h // 20)
    for c in range(a.n):
        d = [struct.pack("<%dI" % NB, *[rnd.randrange(px * 256) for _ in range(NB)]) for _ in SUM]; out = []
        for e in S:
            e.heap_reset()
            for n, x in zip(SUM, d): e.write(e.symaddr[n], x)
            call(e, RUN); out.append(struct.unpack("<%dI" % NB, e.read(e.symaddr[OUT], 4 * NB)))
        cases += 1
        if max(out[0]) < 32: sys.exit("oracle_t31_defog_area: stock did not work out a mean")
        k = [i for i in range(NB) if out[0][i] != out[1][i]]
        if k:
            bad += 1
            if bad <= 3: print("%dx%d case %d: %d blocks, block %d stock %d ours %d" % (w, h, c, len(k), k[0], out[0][k[0]], out[1][k[0]]))
print("oracle_t31_defog_area: %d mismatches in %d cases" % (bad, cases)); sys.exit(1 if bad else 0)
