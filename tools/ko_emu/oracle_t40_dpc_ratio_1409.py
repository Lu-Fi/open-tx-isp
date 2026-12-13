#!/usr/bin/env python3
"""oracle_t40_dpc_ratio_1409.py VENDOR_T40_KO OUR_T40_O [--n 2000] [--seed 1409]

openimp #1409: vendor tisp_s_dpc_ratio vs ours t40_dpc_ratio_apply in Unicorn.
Vendor: main_dpc_comb points at a comb block whose words +28/+32/+80/+84 point into a DPC section copy (linear or
WDR table offsets, like tisp_dpc_wdr_en), tparamsN[0] = a random bank, tisp_get_tuning returns a tuning block with
the dpc ratio entry (+856 enable, +860 ratio); the tail call tisp_dpc_refresh is replaced by 'return 0'.
Ours: t40_dpc_ratio_apply(bank, tab4, tab5, tab17, tab18, v) on the same section copy, v = 128 when disabled.
Compared: the whole section copy after the call (the four scaled tables and every other byte).
OUR_T40_O = tx_isp_t40_recovered.o of the tree (Kbuild flags).  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=1409)
a = ap.parse_args()
TUNING = [0]
HLE = {n: (lambda e: 0) for n in ("mutex_lock", "mutex_unlock", "private_mutex_lock", "private_mutex_unlock",
                                   "system_reg_write", "system_reg_read", "isp_printf", "printk")}
HLE["tisp_get_tuning"] = lambda e: TUNING[0]
V = KoEmu(a.vendor, hle=HLE); O = KoEmu(a.ours, hle=HLE)
PAR_OFF, PAR_BYTES = 11960, 1074
LIN = {4: 118, 5: 140, 17: 394, 18: 416}
WDR = {4: 658, 5: 680, 17: 934, 18: 956}
COMB = {4: 28, 5: 32, 17: 80, 18: 84}
# vendor tisp_dpc_refresh (tail call target): jr ra; move v0,zero
V.write(V.addr("tisp_dpc_refresh"), struct.pack("<II", 0x03e00008, 0x00001025))
if "tisp_get_tuning" in V.symaddr:          # a module function on the vendor side: return the tuning block
    TUNE_STUB = V.addr("tisp_get_tuning")
else:
    TUNE_STUB = None
rnd = random.Random(a.seed); bad = 0
VS = [0, 1, 2, 63, 64, 127, 128, 129, 130, 200, 254, 255]
for k in range(a.n):
    wdr = k & 1
    small = k % 3 != 0
    bank = bytes(rnd.getrandbits(8) for _ in range(PAR_OFF + PAR_BYTES + 16))
    if small:   # realistic tables: u16 knots below 2048
        b = bytearray(bank)
        for off in LIN.values():
            for j in range(11):
                struct.pack_into("<H", b, PAR_OFF + off + 2 * j, rnd.randrange(0, 2048))
        bank = bytes(b)
    par = bytes(rnd.getrandbits(8) for _ in range(PAR_BYTES))
    en = rnd.choice((0, 1, 1, 1)); ratio = rnd.choice(VS) if k % 2 else rnd.randrange(256)
    v = ratio if en else 128
    tune = bytearray(rnd.getrandbits(8) for _ in range(1024))
    struct.pack_into("<I", tune, 856, en); tune[860] = ratio
    out = []
    for e in (V, O):
        e.heap_reset()
        pb = e.alloc(len(bank), bank); pp = e.alloc(PAR_BYTES, par)
        offs = WDR if wdr else LIN
        if e is V:
            comb = bytearray(104)
            for t, o in COMB.items():
                struct.pack_into("<I", comb, o, pp + offs[t])
            pc = e.alloc(104, bytes(comb)); pt = e.alloc(1024, bytes(tune)); TUNING[0] = pt
            if TUNE_STUB is not None:       # lui v0,hi; jr ra; ori v0,v0,lo
                e.write(TUNE_STUB, struct.pack("<III", 0x3c020000 | (pt >> 16), 0x03e00008, 0x34420000 | (pt & 0xffff)))
            e.write(e.addr("main_dpc_comb"), struct.pack("<I", pc))
            e.write(e.addr("tparamsN"), struct.pack("<I", pb))
            r = e.call("tisp_s_dpc_ratio", 0)
        else:
            r = e.call("t40_dpc_ratio_apply", pb, pp + offs[4], pp + offs[5], pp + offs[17], stack_args=(pp + offs[18], v))
        out.append((r.stop, e.read(pp, PAR_BYTES)))
    (sv, bv), (so, bo) = out
    ok = sv is None and so is None and bv == bo
    if not ok:
        bad += 1
        if bad <= 8:
            diff = [i for i in range(PAR_BYTES) if bv[i] != bo[i]][:6]
            print("case %d wdr %d en %d ratio %d: stop %s/%s par diff at %s" % (k, wdr, en, ratio, sv, so, diff))
print("oracle_t40_dpc_ratio_1409: %d cases, %d mismatches" % (a.n, bad))
sys.exit(1 if bad else 0)
