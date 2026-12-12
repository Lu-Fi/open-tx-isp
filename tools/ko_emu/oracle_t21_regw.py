#!/usr/bin/env python3
"""oracle_t21_regw.py VENDOR_T21_KO OUR_T21_O SPEC VENDOR_FN OUR_FN [--n 1000] [--seed 539] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z): a T21 register-writer function of the vendor tx-isp-t21.ko against ours
(OUR_T21_O = tx_isp_t21_recovered.o built by check-soc.sh; OUR_FN may be an OEM-layer L_* entry, called with the
OEM-layer csp) in Unicorn.  The blocks of tests/t21_regw_cases.py SPEC are filled with the same random words on both
sides, system_reg_write is recorded.  Compared: return value, the blocks after the call and the register writes.
--freeze DIR writes DIR/t21_<SPEC>_vendor.crc (crc32 of 'v0|blocks|writes' per case).  Nothing of the vendor module
is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA
from t21_regw_cases import cases as gen_cases, SPECS

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("spec")
ap.add_argument("vfn"); ap.add_argument("ofn")
ap.add_argument("--n", type=int, default=1000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None)
a = ap.parse_args(); BLK = SPECS[a.spec]
V = KoEmu(a.vendor, max_insns=200_000); O = KoEmu(a.ours, max_insns=200_000)
LOG = {id(V): [], id(O): []}
def mk(e):
    def hook(uc, addr, size, ud):
        LOG[id(e)].append((e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1)))
        e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return hook
for e, fn in ((V, a.vfn), (O, a.ofn)):
    for k in [n for n, _ in BLK] + ["system_reg_write", fn]:
        if k not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, k))
    ad = e.addr("system_reg_write"); e.uc.hook_add(UC_HOOK_CODE, mk(e), None, ad, ad)
stk = O.alloc(64, bytes(64)); bad = 0
fv = open(os.path.join(a.freeze, "t21_%s_vendor.crc" % a.spec), "w") if a.freeze else None
for n, st in enumerate(gen_cases(a.spec, a.n, a.seed)):
    res = []
    for e in (V, O):
        for k, l in BLK: e.write(e.addr(k), struct.pack("<%dI" % l, *st[k]))
        del LOG[id(e)][:]
        r = e.call(a.vfn) if e is V else e.call(a.ofn, 0, 0, 0, 0, stack_args=(stk,))
        res.append((r.stop, r.v0, tuple(struct.unpack("<%dI" % l, e.read(e.addr(k), 4 * l)) for k, l in BLK), tuple(LOG[id(e)])))
    if res[0][0] is not None or res[1][0] is not None or res[0] != res[1]:
        bad += 1
        if bad <= 5:
            x, y = res
            d = [i for i in range(len(x[3])) if i >= len(y[3]) or x[3][i] != y[3][i]][:3]
            print("case %d: stop %s/%s v0 %s/%s writes %d/%d first diff %s" % (n, x[0], y[0], x[1], y[1], len(x[3]), len(y[3]),
                  [(x[3][i], y[3][i] if i < len(y[3]) else None) for i in d]))
    if fv:
        r = res[0]
        fv.write("%08x\n" % zlib.crc32(("%u|%s|%s" % (r[1], ";".join(",".join(map(str, b)) for b in r[2]),
                                                       ";".join("%u:%u" % w for w in r[3]))).encode()))
print("oracle_t21_regw %s: %d cases, %d mismatches, %d register writes per call" % (a.spec, a.n, bad, len(res[0][3])))
sys.exit(1 if bad else 0)
