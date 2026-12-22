#!/usr/bin/env python3
"""oracle_t40_statis_cfg_539.py VENDOR_T40_KO OUR_T40_NOINL_O [--n 1000] [--seed 539]

openimp #539 / #1785: vendor tisp_s_statis_config_attr vs ours (readable rewrite) in Unicorn.  tisp_tattr points
to a 2048-byte random table on both sides; the attribute is 124 random bytes with enable words 0 / 1 / other.
tisp_ae_set_hist_bin, tisp_gsm_set_hist_bin, tisp_awb_set_statis_localtion and tisp_af_set_attr are patched to
'jr ra; li v0,0' and recorded (channel, argument relative to the attribute; for AF the 76-byte block it gets).
The OEM leaves bytes 0..7 and the padding of the AF block as stack garbage: only the bytes it writes are
compared, and ours must have 0 in the others.  Also compared: the tattr table and the return value.
OUR_T40_NOINL_O = tests/t40_recovered_o.sh --noinline.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=1000); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
LOG = []; CUR = {}; RET = struct.pack("<II", 0x03e00008, 0x24020000)
DEF = set([8, 9] + list(range(10, 18)) + [18, 19, 20, 21] + list(range(22, 35)) + [36, 37, 38] + list(range(40, 47)) +
          [48, 49, 50] + list(range(52, 59)) + [60, 61, 62] + list(range(64, 71)) + [72, 73, 74])

def setup(path, vendor):
    e = KoEmu(path)
    for n in ("tisp_ae_set_hist_bin", "tisp_gsm_set_hist_bin", "tisp_awb_set_statis_localtion", "tisp_af_set_attr"):
        ad = e.addr(n); e.write(ad, RET)
        def f(uc, addr, size, ud, n=n):
            a1 = e.get_reg(UC_MIPS_REG_A1)
            if n == "tisp_af_set_attr":
                blk = e.read(a1, 76)
                LOG.append((n, e.get_reg(UC_MIPS_REG_A0), bytes(blk[i] for i in sorted(DEF))))
                if not vendor and any(blk[i] for i in range(76) if i not in DEF): LOG.append("ours: padding not 0")
            else:
                LOG.append((n, e.get_reg(UC_MIPS_REG_A0), a1 - CUR["attr"]))
        e.uc.hook_add(UC_HOOK_CODE, f, begin=ad, end=ad)
    return e

V = setup(a.vendor, True); O = setup(a.ours, False)
F = V.addr("tisp_s_statis_config_attr"); FNL = 0x7505c - 0x74d84; COV = set()   # stock 0x74d84..0x75058
V.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud: COV.add(addr), begin=F, end=F + FNL - 1)
rnd = random.Random(a.seed); bad = 0
for k in range(a.n):
    ch = rnd.choice((0, 1, 1, 0))
    attr = bytearray(rnd.getrandbits(8) for _ in range(124))
    for w in (0, 6, 11):
        struct.pack_into("<I", attr, 4 * w, rnd.choice((1, 1, 0, 2, 0x101, rnd.getrandbits(32))))
    tab = bytes(rnd.getrandbits(8) for _ in range(2048))   # channel copies at +1216..+1464
    out = []
    for e in (V, O):
        e.heap_reset(); t = e.alloc(2048, tab); p = e.alloc(128, bytes(attr)); CUR["attr"] = p
        e.write(e.addr("tisp_tattr"), struct.pack("<I", t))
        e.write(0x7f000000 - 0x2000, b"\xa5" * 0x1800)   # dirty stack around the call frame (sp = top - 0x1000)
        LOG.clear(); r = e.call("tisp_s_statis_config_attr", ch, p)
        out.append((r.stop, list(LOG), e.read(t, 2048), r.v0 if r.stop is None else None))
    if out[0] != out[1]:
        bad += 1
        if bad <= 3:
            print("MISMATCH case %d ch %d enables %s:\n  vendor %s\n  ours   %s" % (k, ch, struct.unpack_from("<I", attr, 0) + struct.unpack_from("<I", attr, 24) + struct.unpack_from("<I", attr, 44), (out[0][0], out[0][1], out[0][3]), (out[1][0], out[1][1], out[1][3])))
print("oracle_t40_statis_cfg_539: %d cases, %d mismatches" % (a.n, bad))
print("vendor instructions executed: %d / %d" % (len(COV), FNL // 4))
bad += len(COV) != FNL // 4
print("RESULT: %s" % ("FAIL" if bad else "PASS"))
sys.exit(1 if bad else 0)
