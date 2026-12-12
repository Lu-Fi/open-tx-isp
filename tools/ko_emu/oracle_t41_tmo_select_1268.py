#!/usr/bin/env python3
"""oracle_t41_tmo_select_1268.py STOCK_T41_KO SHIM_SO [--n 400] [--seed 1]

openimp #1268: the kernel selection of stock tisp_tmo_fpga (tx-isp-t41.ko md5 4bf4e6fb, nm 0x68990) against
t41_tmo_select_kernels() of driver/t41/tx_isp_t41_tmo_map.h (built for the host as SHIM_SO, exporting
sel(p, shift, sums, counts)).  The stock function runs in Unicorn from its entry up to the first MXU3 word
(0x69030, the filter part starts there and is covered by the t41_tmo_map oracles); tisp_tmo_interplate runs as
stock code.  Inputs: tmo_info[0] -> {params, -, -, geometry}, statYNum / statYSum -> tile-major u32 counts / sums.
Compared: the whole parameter block (6044 bytes) after the call.  Tables are monotonic (stock leaves a
non-monotonic table and x1 == x0 undefined) and every histogram total is non-zero.  Exit 0 = all equal.
Nothing of the vendor module is stored here.
"""
import argparse, ctypes, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE

ap = argparse.ArgumentParser()
ap.add_argument("stock"); ap.add_argument("shim")
ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=1)
a = ap.parse_args()

PB, TILES, BINS = 6044, 375, 10
STOP = 0x69030 - 0x68990            # first MXU3 word of tisp_tmo_fpga (stock 4bf4e6fb)
e = KoEmu(a.stock, max_insns=5_000_000)
for n in ("tisp_tmo_fpga", "tmo_info", "statYNum", "statYSum"):
    if n not in e.symaddr:
        sys.exit("%s: no symbol %s" % (a.stock, n))
fn = e.addr("tisp_tmo_fpga")
e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: uc.emu_stop(), begin=fn + STOP, end=fn + STOP)
info, par, geo = e.alloc(64), e.alloc(PB), e.alloc(64)
cnt, sm = e.alloc(TILES * BINS * 4), e.alloc(TILES * BINS * 4)
e.write(info, struct.pack("<IIII", par, 0, 0, geo))
e.write(e.addr("tmo_info"), struct.pack("<I", info))
e.write(e.addr("statYNum"), struct.pack("<I", cnt))
e.write(e.addr("statYSum"), struct.pack("<I", sm))
lib = ctypes.CDLL(os.path.abspath(a.shim))

def mono(rnd, k, hi):
    v = sorted(rnd.randrange(hi) for _ in range(k))
    for i in range(1, k):                 # strictly increasing: stock leaves x1 == x0 undefined
        if v[i] <= v[i - 1]:
            v[i] = v[i - 1] + 1
    return v

rnd = random.Random(a.seed)
bad = 0; cov = {"mode2": 0, "mode1": 0, "other": 0}
for k in range(a.n):
    p = bytearray(rnd.getrandbits(8) for _ in range(PB))
    mode = rnd.choice([2, 2, 2, 2, 1, 0, 3])
    p[0x1739] = mode
    cov["mode2" if mode == 2 else "mode1" if mode == 1 else "other"] += 1
    p[0x1717:0x171a] = bytes(mono(rnd, 3, 110)); p[0x171a:0x171d] = bytes(mono(rnd, 3, 110))
    p[0x1723:0x1726] = bytes(mono(rnd, 3, 12)); p[0x1733:0x1736] = bytes(mono(rnd, 3, 253))
    xs = mono(rnd, 8, rnd.choice([400, 4000, 30000]))
    for i, x in enumerate(xs):
        p[0x1508 + 2 * i:0x150a + 2 * i] = struct.pack("<H", x)
    shift = rnd.randrange(10)
    g = bytearray(64); g[22] = shift
    lim = rnd.choice([256, 4096, 65536])
    counts = [rnd.randrange(lim) for _ in range(TILES * BINS)]
    for t in range(TILES):                # non-zero u16 histogram total per tile
        if sum(counts[t * BINS:(t + 1) * BINS]) & 0xffff == 0:
            counts[t * BINS] = 1
    sums = [rnd.randrange(65536) for _ in range(TILES * BINS)]
    cb = struct.pack("<%dI" % (TILES * BINS), *counts); sb = struct.pack("<%dI" % (TILES * BINS), *sums)
    e.write(par, p); e.write(geo, g); e.write(cnt, cb); e.write(sm, sb)
    r = e.call("tisp_tmo_fpga", 0)
    if r.stop and not r.stop.startswith("max"):
        pass
    stock = e.read(par, PB)
    ours = (ctypes.c_ubyte * PB).from_buffer_copy(p)
    lib.sel(ours, ctypes.c_uint(shift), (ctypes.c_uint * (TILES * BINS))(*sums), (ctypes.c_uint * (TILES * BINS))(*counts))
    ours = bytes(ours)
    if stock != ours:
        bad += 1
        if bad <= 5:
            d = [i for i in range(PB) if stock[i] != ours[i]]
            print("case %d mode %d shift %d: %d bytes differ, first %#x stock %d ours %d" %
                  (k, mode, shift, len(d), d[0], stock[d[0]], ours[d[0]]))
print("oracle_t41_tmo_select_1268: %d cases, %d mismatches (%s)" % (a.n, bad, ", ".join("%s %d" % kv for kv in cov.items())))
sys.exit(1 if bad else 0)
