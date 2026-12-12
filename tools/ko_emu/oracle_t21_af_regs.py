#!/usr/bin/env python3
"""oracle_t21_af_regs.py VENDOR_T21_KO OUR_T21_O [--n 2000] [--seed 539] [--fn L_tiziano_af_set_regs] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z): the vendor tiziano_af_set_regs (tx-isp-t21.ko 0x2e8f8) against our
OEM-layer L_tiziano_af_set_regs, which now runs the C tiziano_af_set_regs of tx_isp_t21_recovered.c (--fn selects
which of ours is called).  Random IspAfStaticParam and AF blocks (zone counts 1..15 / 1..17: the zone step divides
by them and fills the block; zero or larger counts are undefined / overrun in the vendor too), system_reg_write recorded.  Compared: return value,
stAFParam_Zone after the zone-step fill and the 41 register writes.  --freeze DIR writes DIR/t21_af_regs_vendor.crc (crc32 of each vendor result; cases from tests/t21_af_regs_cases.py).
Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--fn", default="L_tiziano_af_set_regs"); ap.add_argument("--freeze", default=None)
a = ap.parse_args()
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from t21_af_regs_cases import cases as gen_cases, BLK
V = KoEmu(a.vendor, max_insns=200_000); O = KoEmu(a.ours, max_insns=200_000)
LOG = {id(V): [], id(O): []}
def mk(e):
    def hook(uc, addr, size, ud):
        LOG[id(e)].append((e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1)))
        e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return hook
for e in (V, O):
    for k in [n for n, _ in BLK] + ["system_reg_write"]:
        if k not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, k))
    ad = e.addr("system_reg_write"); e.uc.hook_add(UC_HOOK_CODE, mk(e), None, ad, ad)
stk = O.alloc(64, bytes(64))
bad = 0; cov = {}
fv = open(os.path.join(a.freeze, "t21_af_regs_vendor.crc"), "w") if a.freeze else None
for n, st in enumerate(gen_cases(a.n, a.seed)):
    z = st["stAFParam_Zone"]; s = st["IspAfStaticParam"]
    res = []
    for e in (V, O):
        for k, l in BLK: e.write(e.addr(k), struct.pack("<%dI" % l, *st[k]))
        del LOG[id(e)][:]
        r = e.call("tiziano_af_set_regs") if e is V else e.call(a.fn, 0, 0, 0, 0, stack_args=(stk,))
        res.append((r.stop, r.v0, struct.unpack("<36I", e.read(e.addr("stAFParam_Zone"), 144)), tuple(LOG[id(e)])))
    k = "q1%s/q2%s" % ("odd" if ((s[12] - 15) & 0xffffffff) // z[3] & 1 else "even", "odd" if ((s[13] - 3) & 0xffffffff) // z[1] & 1 else "even"); cov[k] = cov.get(k, 0) + 1
    if res[0][0] is not None or res[1][0] is not None or res[0] != res[1]:
        bad += 1
        if bad <= 5: print("case %d: vendor %s\n  ours %s" % (n, str(res[0])[:300], str(res[1])[:300]))
    if fv:
        fv.write("%08x\n" % zlib.crc32(("%u|%s|%s" % (res[0][1], ",".join(map(str, res[0][2])), ";".join("%u:%u" % x for x in res[0][3]))).encode()))
print("oracle_t21_af_regs: %d cases, %d mismatches; coverage %s" % (a.n, bad, " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
