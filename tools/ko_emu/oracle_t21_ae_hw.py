#!/usr/bin/env python3
"""oracle_t21_ae_hw.py VENDOR_T21_KO OUR_T21_O [--n 2000] [--seed 539] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z): the vendor tiziano_ae_set_hardware_param (tx-isp-t21.ko 0x2cfdc)
against our rewritten L_tiziano_ae_set_hardware_param (OUR_T21_O = tx_isp_t21_recovered.o built by check-soc.sh) in
Unicorn on the same random _ae_parameter / ae_first state.  system_reg_write and system_reg_write_ae (ours: the
lifted L_system_reg_write_ae) are trapped and recorded.  Compared: return value, ae_first, the register writes.
Word 35 on and around the 255 threshold.  --freeze DIR writes DIR/t21_ae_hw_vendor.crc (cases from
tests/t21_ae_hw_cases.py).  Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA
from t21_ae_hw_cases import cases as gen_cases

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=100_000); O = KoEmu(a.ours, max_insns=100_000)
VN = dict(par="_ae_parameter", first="ae_first", fn="tiziano_ae_set_hardware_param", ae="system_reg_write_ae")
ON = dict(VN, fn="L_tiziano_ae_set_hardware_param", ae="L_system_reg_write_ae")
LOG = {id(V): [], id(O): []}
def mk(e, tag):
    def hook(uc, addr, size, ud):
        g = e.get_reg
        LOG[id(e)].append((tag, g(UC_MIPS_REG_A0), g(UC_MIPS_REG_A1)) + ((g(UC_MIPS_REG_A2),) if tag == "ae" else ()))
        e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return hook
for e, nm in ((V, VN), (O, ON)):
    for k in list(nm.values()) + ["system_reg_write"]:
        if k not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, k))
    for tag, fn in (("reg", "system_reg_write"), ("ae", nm["ae"])):
        ad = e.addr(fn); e.uc.hook_add(UC_HOOK_CODE, mk(e, tag), None, ad, ad)
stk = O.alloc(64, bytes(64))
def run(e, nm, c):
    e.write(e.addr(nm["par"]), struct.pack("<38I", *c["par"])); e.write(e.addr(nm["first"]), struct.pack("<I", c["first"]))
    del LOG[id(e)][:]
    r = e.call(nm["fn"]) if e is V else e.call(nm["fn"], 0, 0, 0, 0, stack_args=(stk,))
    return (r.stop, r.v0, struct.unpack("<I", e.read(e.addr(nm["first"]), 4))[0], tuple(LOG[id(e)]))
bad = 0; cov = {}
fv = open(os.path.join(a.freeze, "t21_ae_hw_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed)):
    rv = run(V, VN, c); ro = run(O, ON, c)
    k = "%s/%s" % ("init" if len(rv[3]) > 1 else "ctl", "scaled" if c["par"][35] < 255 else "raw"); cov[k] = cov.get(k, 0) + 1
    if rv[0] is not None or ro[0] is not None:
        bad += 1
        if bad <= 5: print("case %d: emulation stopped: vendor %s ours %s" % (n, rv[0], ro[0]))
    elif rv != ro:
        bad += 1
        if bad <= 5: print("case %d (%s): vendor %s\n          ours   %s" % (n, k, rv[1:], ro[1:]))
    if fv: fv.write("%08x\n" % zlib.crc32(repr(rv[1:]).encode()))
print("oracle_t21_ae_hw: %d cases, %d mismatches; coverage %s" % (a.n, bad, " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
