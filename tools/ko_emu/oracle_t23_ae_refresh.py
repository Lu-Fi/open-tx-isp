#!/usr/bin/env python3
"""oracle_t23_ae_refresh.py VENDOR_T23_KO OUR_T23_O [--n 2000] [--seed 539] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z5): the vendor tiziano_ae_params_refresh (tx-isp-t23.ko 0x487bc, 1028 bytes)
against our rewritten LA_tiziano_ae_params_refresh (OUR_T23_O = tx_isp_t23_core.o built by check-soc.sh; destinations
are the oem_* copies) in Unicorn on the states of tests/t23_ae_refresh_cases.py: AE section of tparams, pre-filled
destination blocks, IspAeFlag (day/night refresh pending or not), sensor width / height.  memcpy runs as HLE on both
sides.  Compared: all 34 destination blocks, IspAeFlag, v0.  Coverage: share of the vendor instructions executed.
--freeze DIR writes DIR/t23_ae_refresh_vendor.crc.  Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
import t23_ae_refresh_cases as C

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=2_000_000); O = KoEmu(a.ours, max_insns=2_000_000)
for e in (V, O): e.gp = e.alloc(8192, bytes(8192), align=8192)
FN = {id(V): "tiziano_ae_params_refresh", id(O): "LA_tiziano_ae_params_refresh"}
PRE = {id(V): "", id(O): "oem_"}
for e in (V, O):
    for k in [PRE[id(e)] + n for n, _, _ in C.BLK] + ["tparams", PRE[id(e)] + "IspAeFlag", PRE[id(e)] + "sensor_info", FN[id(e)]]:
        if k not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, k))
def W(e, ad, ws): e.write(ad, struct.pack("<%dI" % len(ws), *[x & 0xffffffff for x in ws]))
def rd(e, ad, n): return list(struct.unpack("<%dI" % n, e.read(ad, 4 * n)))
VA = V.symaddr[FN[id(V)]]; VEND = VA + 1028; SEEN = set()
def cov(uc, addr, size, ud): SEEN.add(addr)
V.uc.hook_add(UC_HOOK_CODE, cov, None, VA, VEND - 1)
stk = O.alloc(64, bytes(64))
bad = 0; cv = {}
fv = open(os.path.join(a.freeze, "t23_ae_refresh_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(C.cases(a.n, a.seed)):
    res = []
    for e in (V, O):
        p = PRE[id(e)]
        W(e, e.addr("tparams") + C.SEC, c["src"])
        for (k, _, l), ws in zip(C.BLK, c["pre"]): W(e, e.addr(p + k), ws)
        W(e, e.addr(p + "IspAeFlag"), c["flag"]); W(e, e.addr(p + "sensor_info"), c["si"])
        if rd(e, e.addr("tparams") + C.SEC, C.SECW) != c["src"]: sys.exit("oracle: input not written")    # read-back guard
        r = e.call(FN[id(e)]) if e is V else e.call(FN[id(e)], 0, 0, 0, 0, stack_args=(stk,))
        res.append((r.stop, [rd(e, e.addr(p + k), l // 4) for k, _, l in C.BLK], rd(e, e.addr(p + "IspAeFlag"), 11), r.v0))
    ks = ["flag%d" % (c["flag"][2] != 0), "cols%s" % ("0" if c["src"][3] == 0 else "+"), "rows%s" % ("0" if c["src"][1] == 0 else "+"),
          "neg" if (c["si"][0] | c["si"][1]) & 0x80000000 else "pos"]
    for x in ks: cv[x] = cv.get(x, 0) + 1
    if res[0][0] is not None or res[1][0] is not None or res[0] != res[1]:
        bad += 1
        if bad <= 5: print("case %d: vendor stop %s ours stop %s; differ: %s" % (n, res[0][0], res[1][0],
                           [C.BLK[i][0] for i in range(len(C.BLK)) if res[0][1][i] != res[1][1][i]] + (["flag"] if res[0][2] != res[1][2] else []) + (["v0"] if res[0][3] != res[1][3] else [])))
    if fv: fv.write("%08x\n" % zlib.crc32(C.txt(res[0][1], res[0][2], res[0][3]).encode()))
miss = sorted(set(range(VA, VEND, 4)) - SEEN)
print("oracle_t23_ae_refresh: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (
      a.n, bad, len(SEEN), (VEND - VA) // 4, " ".join("%x" % (x - VA + 0x487bc) for x in miss[:10]) or "-",
      " ".join("%s:%d" % kv for kv in sorted(cv.items()))))
sys.exit(1 if bad else 0)
