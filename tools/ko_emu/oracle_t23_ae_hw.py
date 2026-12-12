#!/usr/bin/env python3
"""oracle_t23_ae_hw.py VENDOR_T23_KO OUR_T23_O [--n 2000] [--seed 539] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z5): the vendor tiziano_ae_set_hardware_param (tx-isp-t23.ko 0x493b8, 824
bytes) against our rewritten LA_tiziano_ae_set_hardware_param (OUR_T23_O = tx_isp_t23_core.o built by check-soc.sh)
in Unicorn on the states of tests/t23_ae_hw_cases.py (unit a0, skip flag a2, the 38 parameter words behind a1).
system_reg_write (ours: t23_aelift_reg_write) and system_reg_write_ae (ours: the lifted LA_system_reg_write_ae) are
trapped and recorded.  Compared: v0 and the register write log.  Coverage: share of the vendor instructions executed.
--freeze DIR writes DIR/t23_ae_hw_vendor.crc.  Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA
import t23_ae_hw_cases as C

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None)
a = ap.parse_args()
LOG = {}
def rec(tag):
    def f(e):
        g = e.get_reg; LOG[id(e)].append((tag, g(UC_MIPS_REG_A0)) + ((g(UC_MIPS_REG_A1), g(UC_MIPS_REG_A2)) if tag == "ae" else (g(UC_MIPS_REG_A1),)))
        return 0
    return f
V = KoEmu(a.vendor, max_insns=1_000_000, hle={"system_reg_write": rec("w"), "system_reg_write_ae": rec("ae")})
O = KoEmu(a.ours, max_insns=1_000_000)
for e in (V, O): e.gp = e.alloc(8192, bytes(8192), align=8192); LOG[id(e)] = []
FN = {id(V): "tiziano_ae_set_hardware_param", id(O): "LA_tiziano_ae_set_hardware_param"}
def trap(e, name, tag):
    if name not in e.symaddr: return False
    f = rec(tag)
    def hook(uc, addr, size, ud):
        f(e); e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    ad = e.symaddr[name]; e.uc.hook_add(UC_HOOK_CODE, hook, None, ad, ad); return True
trap(V, "system_reg_write", "w"); trap(V, "system_reg_write_ae", "ae")     # defined in the module: trap; else HLE
for name, tag in (("t23_aelift_reg_write", "w"), ("LA_system_reg_write_ae", "ae")):
    if not trap(O, name, tag): sys.exit("%s: no symbol %s" % (O.f.name, name))
VA = V.symaddr[FN[id(V)]]; VEND = VA + 824; SEEN = set()
def cov(uc, addr, size, ud): SEEN.add(addr)
V.uc.hook_add(UC_HOOK_CODE, cov, None, VA, VEND - 1)
PB = {id(e): e.alloc(256, bytes(256)) for e in (V, O)}; stk = O.alloc(64, bytes(64))
def W(e, ad, ws): e.write(ad, struct.pack("<%dI" % len(ws), *[x & 0xffffffff for x in ws]))
def txt(x): return "%x|" % x[1] + ",".join(":".join("%x" % v if not isinstance(v, str) else v for v in t) for t in x[2])
bad = 0; cv = {}
fv = open(os.path.join(a.freeze, "t23_ae_hw_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(C.cases(a.n, a.seed)):
    res = []
    for e in (V, O):
        W(e, PB[id(e)], c[2:])
        if list(struct.unpack("<38I", e.read(PB[id(e)], 152))) != c[2:]: sys.exit("oracle: input not written")
        del LOG[id(e)][:]
        r = e.call(FN[id(e)], c[0], PB[id(e)], c[1], 0) if e is V else e.call(FN[id(e)], c[0], PB[id(e)], c[1], 0, stack_args=(stk,))
        res.append((r.stop, r.v0, tuple(LOG[id(e)])))
    ks = ["unit%d" % min(c[0], 2), "skip" if c[1] else "noskip", "thr<255" if c[37] < 255 else "thr>=255"]
    for x in ks: cv[x] = cv.get(x, 0) + 1
    if res[0][0] is not None or res[1][0] is not None or res[0] != res[1]:
        bad += 1
        if bad <= 5: print("case %d (%s): vendor %s / ours %s" % (n, "/".join(ks), str(res[0])[:300], str(res[1])[:300]))
    if fv: fv.write("%08x\n" % zlib.crc32(txt(res[0]).encode()))
miss = sorted(set(range(VA, VEND, 4)) - SEEN)
print("oracle_t23_ae_hw: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (
      a.n, bad, len(SEEN), (VEND - VA) // 4, " ".join("%x" % (x - VA + 0x493b8) for x in miss[:10]) or "-",
      " ".join("%s:%d" % kv for kv in sorted(cv.items()))))
sys.exit(1 if bad else 0)
