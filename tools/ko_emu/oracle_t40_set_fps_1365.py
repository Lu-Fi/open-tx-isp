#!/usr/bin/env python3
"""oracle_t40_set_fps_1365.py VENDOR_T40_KO OUR_T40_O [--n 400] [--seed 1365]

openimp #1365: T40 tisp_set_fps, vendor vs ours in Unicorn on the same inputs.  The sensor fps_control callback
(sensor_ctrl_main slot +404) and tisp_ae_long_deflicker_tune are trapped: the callback records its rate argument
and the channel word of the state block; isp_printf is trapped (level, format, name, line), fills the block with random words and returns a random value (also
negative); the trap of tisp_ae_long_deflicker_tune records its five arguments.  Equal must be: callback argument and
channel, tisp_par_info (480 bytes), the deflicker call (or none) and v0.
OUR_T40_O = tx_isp_t40_recovered.o of the tree (Kbuild flags).  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=1365)
a = ap.parse_args()
LOG = []
CASE = {}


def fps_cb(e):
    st = e.get_reg(UC_MIPS_REG_A1)
    LOG.append(("cb", e.get_reg(UC_MIPS_REG_A0), struct.unpack("<I", e.read(st + 12, 4))[0]))
    e.write(st, CASE["block"])          # 0x60-byte sensor mode state, channel word kept
    e.write(st + 12, struct.pack("<I", LOG[-1][2]))
    return CASE["ret"]


def defl(e):
    sp = e.get_reg(UC_MIPS_REG_SP)
    LOG.append(("defl",) + tuple(e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3))
               + struct.unpack("<I", e.read(sp + 16, 4)))
    return 0


HLE = {n: (lambda e: 0) for n in ("isp_printf", "printk")}
HLE.update(FPSCB=fps_cb, DEFL=defl,
           PRINTF=lambda e: LOG.append(("printf", e.get_reg(UC_MIPS_REG_A0), e.read_str(e.get_reg(UC_MIPS_REG_A1)),
                                        e.read_str(e.get_reg(UC_MIPS_REG_A2)), e.get_reg(UC_MIPS_REG_A3))) or 0)
V = KoEmu(a.vendor, hle=HLE); O = KoEmu(a.ours, hle=HLE)


def read_str(e, ad):
    return e.read(ad, 64).split(b"\0")[0]


KoEmu.read_str = read_str


def sym(e, *names):
    for n in names:
        if n in e.symaddr: return e.symaddr[n]
    sys.exit("%s: none of %s" % (e.f.name, names))


for e in (V, O):
    e.stubname[sym(e, "tisp_ae_long_deflicker_tune")] = "DEFL"
    e.stubname[sym(e, "isp_printf")] = "PRINTF"        # module function in both: format, function name, line
    cb = sym(e, "tisp_set_brightness")          # any code address: the trap answers before it runs
    e.stubname[cb] = "FPSCB"
    e.write(sym(e, "sensor_ctrl_main_storage", "sensor_ctrl_main") + 404, struct.pack("<I", cb))

rnd = random.Random(a.seed); bad = 0; ndefl = nerr = 0
for k in range(a.n):
    ch = k & 1
    den = rnd.choice((1, 1, 2, 3, 1000, 1001, rnd.randrange(1, 0x10000)))
    num = rnd.choice((rnd.randrange(1, 121) * den, rnd.randrange(1, 0x8000), rnd.randrange(0x8000, 0x10000)))
    fps = ((num & 0xffff) << 16) | den
    CASE["block"] = bytes(rnd.getrandbits(8) for _ in range(0x60))
    CASE["ret"] = rnd.choice((rnd.randrange(0, 1 << 31), rnd.randrange(0, 1 << 31), -1, -22, 0))
    freq = rnd.choice((0, 0, 50, 60, rnd.randrange(256)))
    par0 = bytes(rnd.getrandbits(8) for _ in range(480))
    res = []
    for e in (V, O):
        e.heap_reset(); tattr = e.alloc(3388)
        e.write(tattr + 3208 + 8 * ch, bytes([freq]))
        e.write(sym(e, "tisp_tattr"), struct.pack("<I", tattr))
        e.write(sym(e, "tisp_par_info"), par0)
        del LOG[:]
        r = e.call("tisp_set_fps", ch, fps)
        res.append((r.stop, r.v0, list(LOG), e.read(sym(e, "tisp_par_info"), 480)))
    (sv, vv, lv, pv), (so, vo, lo, po) = res
    ndefl += any(x[0] == "defl" for x in lv); nerr += CASE["ret"] < 0
    if not (sv is None and so is None and vv == vo and lv == lo and pv == po):
        bad += 1
        if bad <= 8:
            print("case %d ch %d fps %#x ret %d freq %d: stop %s/%s v0 %#x/%#x calls %s / %s par %s" % (
                k, ch, fps, CASE["ret"], freq, sv, so, vv, vo, lv, lo, "same" if pv == po else "DIFF"))
print("oracle_t40_set_fps_1365: %d mismatches in %d cases (%d deflicker calls, %d callback errors)" % (bad, a.n, ndefl, nerr))
sys.exit(1 if bad else 0)
