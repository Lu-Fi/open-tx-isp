#!/usr/bin/env python3
"""oracle_t41_wdr_get_data.py STOCK_T41_KO OUR_RECOVERED_O [--n 400] [--seed 1]

openimp #1132: stock tisp_wdr_get_data (tx-isp-t41.ko md5 4bf4e6fb, nm 0x3bf00) against ours (tisp_wdr_get_data of
a mipsel build of driver/t41/tx_isp_t41_recovered.c, the .o: the module link drops the local symbols) in Unicorn.
The function only works on globals: both sides get the same buffers behind their own pointer variables, resolved
by symbol name (stock .bss: stat_en 0x3ed2, wdr_frm_num 0x3ed3, hist_short 0x3f0c .. wdr_hist_R0 0x3f40, wdr_info
0x3f78 = .bss + 16082 .. + 16248): wdr_sum_block, maxvalue_short(_last), rate_long(_last), sum_block_long / _short,
hist_short, wdr_hist_R0/G0/B0/R1/G1/B1, wdr_info[0] -> info (+12 -> stat byte at +1828, +24 -> output block).
Random statistics blocks (1486 words, all bits random), random stat_en byte (1 / 0 / other) and wdr_frm_num, random
old buffer contents.  Compared after every call: every buffer, the output block (0x21d8 bytes) and the stat_en byte.
Exit 0 = all equal.  Nothing of the vendor module is stored here: point it at your own copy.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu

ap = argparse.ArgumentParser()
ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=1)
a = ap.parse_args()

PTRS = (("wdr_sum_block", 1800), ("maxvalue_short_last", 16), ("rate_long_last", 8), ("maxvalue_short", 16),
        ("rate_long", 8), ("sum_block_long", 900), ("sum_block_short", 900), ("hist_short", 640),
        ("wdr_hist_R0", 1024), ("wdr_hist_G0", 1024), ("wdr_hist_B0", 1024), ("wdr_hist_R1", 1024),
        ("wdr_hist_G1", 1024), ("wdr_hist_B1", 1024))
OUT = 0x1f58 + 640
sides = []
for path in (a.stock, a.ours):
    e = KoEmu(path, max_insns=5_000_000)
    for n, _ in PTRS + (("stat_en", 1), ("wdr_frm_num", 1), ("wdr_info", 4)):
        if n not in e.symaddr:
            sys.exit("%s: no symbol %s" % (path, n))
    bufs = {n: e.alloc(sz + 16) for n, sz in PTRS}
    for n, _ in PTRS:
        e.write(e.addr(n), struct.pack("<I", bufs[n]))
    info, stat, out, blk = e.alloc(64), e.alloc(0x800), e.alloc(OUT + 64), e.alloc(1486 * 4 + 64)
    e.write(e.addr("wdr_info"), struct.pack("<I", info))
    e.write(info + 12, struct.pack("<I", stat)); e.write(info + 24, struct.pack("<I", out))
    sides.append((e, bufs, stat, out, blk))

rnd = random.Random(a.seed)
bad = 0
cov = [0, 0, 0]
for k in range(a.n):
    data = bytes(rnd.getrandbits(8) for _ in range(1486 * 4))
    st = rnd.choice([1, 1, 0, 2, 0xff]); fr = rnd.choice([0, 1, 7])
    old = {n: bytes(rnd.getrandbits(8) for _ in range(sz)) for n, sz in PTRS}
    oldout = bytes(rnd.getrandbits(8) for _ in range(OUT))
    res = []
    for e, bufs, stat, out, blk in sides:
        e.write(blk, data)
        for n, sz in PTRS:
            e.write(bufs[n], old[n])
        e.write(out, oldout); e.write(stat + 1828, bytes([st]))
        e.write(e.addr("wdr_frm_num"), bytes([fr])); e.write(e.addr("stat_en"), bytes([rnd.getrandbits(8)]))
        r = e.call("tisp_wdr_get_data", 0, blk)
        if r.stop or e.unmapped:
            sys.exit("tisp_wdr_get_data stopped (%s): %s %s" % ("stock" if e is sides[0][0] else "ours", r.stop, e.unmapped))
        res.append([e.read(bufs[n], sz) for n, sz in PTRS] + [e.read(out, OUT), e.read(e.addr("stat_en"), 1)])
    cov[0] += st == 1; cov[1] += fr != 0; cov[2] += res[0][-2] != oldout
    if res[0] != res[1]:
        bad += 1
        if bad <= 5:
            names = [n for n, _ in PTRS] + ["output block", "stat_en"]
            print("MISMATCH case %d (stat %d frm %d): %s" % (k, st, fr, [names[i] for i in range(len(names)) if res[0][i] != res[1][i]]))
print("oracle_t41_wdr_get_data: %d cases, %d mismatches (stat_en 1: %d, frm_num set: %d, output written: %d)" % (a.n, bad, *cov))
sys.exit(1 if bad else 0)
