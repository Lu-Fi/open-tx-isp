#!/usr/bin/env python3
"""oracle_t23_mdns_ratio.py VENDOR_T23_KO OUR_T23_O [--n 600] [--show N]

openimp #539: T23 tisp_s_mdns_ratio (vendor tx-isp-t23.ko 0x61644) against ours in Unicorn.  Per case: a ratio (edges
0 1 127 128 129 200 255 256 2^31 2^32-1, then random), the five MDNS Y source lists of the tuning block (tparams +
0x202b8 + 0x70 / 0x148 / 0xdc / 0x190 / 0x354, 9 words each: edges 0 199 200 201 2^32-1 or random) and gain_old;
the five *_now pointers name heap arrays.  tisp_mdns_all_reg_refresh / tisp_mdns_reg_trigger are logged stand-ins.
Compared: v0, the call log, the five destination arrays, the stored ratio.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_PC, UC_MIPS_REG_RA, UC_MIPS_REG_V0
ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=600); ap.add_argument("--show", type=int, default=5)
ap.add_argument("--max-insns", type=int, default=200000); a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=a.max_insns); O = KoEmu(a.ours, max_insns=a.max_insns)
NOW = ["mdns_y_sad_ave_thres_array_now", "mdns_y_sta_ave_thres_array_now", "mdns_y_sad_ass_thres_array_now",
       "mdns_y_sta_ass_thres_array_now", "mdns_y_ref_wei_b_min_array_now"]
SRC = [0x70, 0x148, 0xdc, 0x190, 0x354]; BLK = 0x202b8
# vendor locals by address (the module has more than one local 'gain_old'): .data 0x34a70 mdns_ratio, 0x34940 gain_old
vdata = V.secbase[[i for i, sct in enumerate(V.elf.iter_sections()) if sct.name == ".data"][0]]
ADDR = {id(V): {"ratio": vdata + 0x34a70, "gain": vdata + 0x34940},
        id(O): {"ratio": O.symaddr["regtrace_t23_mdns_ratio"], "gain": O.symaddr["regtrace_t23_source_mdns_gain_old"]}}
LOG = {id(V): [], id(O): []}
for e in (V, O):
    for nm, ret in (("tisp_mdns_all_reg_refresh", 0), ("tisp_mdns_reg_trigger", 0x5a)):
        def h(uc, ad, sz, ud, e=e, nm=nm, ret=ret):
            LOG[id(e)].append("%s(%x)" % (nm, e.get_reg(UC_MIPS_REG_A0)) if "refresh" in nm else nm)
            e.set_reg(UC_MIPS_REG_V0, ret); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
        ad = e.symaddr.get(nm)
        if ad is None: sys.exit("%s: no symbol %s" % ("vendor" if e is V else "ours", nm))
        e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
HEAP0 = {id(e): e.heap_ptr for e in (V, O)}
R = random.Random(1222)
RATIOS = [0, 1, 127, 128, 129, 200, 255, 256, 0x80000000, 0xffffffff]
EDGE = [0, 199, 200, 201, 0xffffffff, 1, 0x7fffffff]
bad = 0
for n in range(a.n):
    ratio = RATIOS[n] if n < len(RATIOS) else (R.randrange(0, 300) if n % 3 else R.getrandbits(32))
    mode = n % 4
    src = [[(R.choice(EDGE) if mode == 0 else R.randrange(0, 256) if mode == 1 else R.randrange(0, 4096) if mode == 2 else R.getrandbits(32))
            for _ in range(9)] for _ in range(5)]
    gain = R.getrandbits(32)
    res = []
    for e in (V, O):
        e.heap_ptr = HEAP0[id(e)]; LOG[id(e)] = []
        tp = e.symaddr["tparams"]
        for l in range(5): e.write(tp + BLK + SRC[l], struct.pack("<9I", *src[l]))
        dst = [e.alloc(64, bytes([0xcc]) * 64) for _ in range(5)]
        for l in range(5): e.write(e.symaddr[NOW[l]], struct.pack("<I", dst[l]))
        e.write(ADDR[id(e)]["gain"], struct.pack("<I", gain))
        r = e.call("tisp_s_mdns_ratio", ratio)
        if r.stop is None and r.insns >= a.max_insns: r = r._replace(stop="max_insns")   # count limit ends silently
        res.append((r.stop, r.v0, list(LOG[id(e)]), [e.read(d, 64) for d in dst], e.read(ADDR[id(e)]["ratio"], 4)))
    if res[0][0] is not None or res[0] != res[1]:
        bad += 1
        if bad <= a.show:
            print("case %d ratio %#x: stop %s/%s v0 %x/%x log %s | %s; dst differ %s; ratio %s/%s" % (n, ratio, res[0][0], res[1][0], res[0][1], res[1][1],
                  res[0][2], res[1][2], [l for l in range(5) if res[0][3][l] != res[1][3][l]], res[0][4].hex(), res[1][4].hex()))
print("oracle_t23_mdns_ratio: %d cases, %d mismatches" % (a.n, bad))
sys.exit(1 if bad else 0)
