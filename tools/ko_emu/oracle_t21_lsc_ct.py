#!/usr/bin/env python3
"""oracle_t21_lsc_ct.py VENDOR_T21_KO OUR_T21_O [--n 3000] [--seed 539] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z): the vendor jz_isp_lsc_ct (tx-isp-t21.ko 0x17708) against our rewritten
L_jz_isp_lsc_ct (OUR_T21_O = tx_isp_t21_recovered.o built by check-soc.sh), both in Unicorn on the same random state.
Callees are trapped at their entry on both sides and return the same value derived from their arguments:
tisp_simple_intp, jz_isp_lsc_interpolate (5th argument from the o32 stack slot; ours through the OEM-layer csp),
jz_isp_lsc_inter_str; system_reg_write and isp_printf are recorded.  Compared: return value, lsc_change_flag,
lsc_change_flag_last and the callee sequence with arguments (pointer arguments by symbol).  States: CT on and
around every zone point, |ct - ct_last| at the 300 K gate, all mesh_scale values incl. invalid, LUT sizes 0..31.
--freeze DIR writes DIR/t21_lsc_ct_vendor.crc (crc32 of each vendor result line; cases from tests/t21_lsc_ct_cases.py).
Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA
from t21_lsc_ct_cases import cases as gen_cases, callee_ret

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=400_000); O = KoEmu(a.ours, max_insns=400_000)
DATA = ("lut", "pts", "gain_old", "ct", "ct_last", "flag", "flag_last", "no_change", "mesh_scale", "d", "t", "a", "str")
VN = dict(lut="lut_num", pts="tiziano_lsc_ct_points", gain_old="lsc_gain_old", ct="ct", ct_last="ct_last", flag="lsc_change_flag",
          flag_last="lsc_change_flag_last", no_change="gain_no_change", mesh_scale="mesh_scale", d="d_linear", t="t_linear", a="a_linear",
          str="mesh_lsc_str", fn="jz_isp_lsc_ct", intp="tisp_simple_intp", li="jz_isp_lsc_interpolate", ls="jz_isp_lsc_inter_str")
ON = dict(VN, lut="lsc_lut_num", fn="L_jz_isp_lsc_ct", intp="L_tisp_simple_intp", li="L_jz_isp_lsc_interpolate", ls="L_jz_isp_lsc_inter_str")
for e, nm in ((V, VN), (O, ON)):
    for k in list(nm.values()) + ["system_reg_write", "isp_printf"]:
        if k not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, k))
LOG = {id(V): [], id(O): []}
def r32(e, ad): return struct.unpack("<I", e.read(ad, 4))[0]
def mk(e, nm, tag):
    names = {e.addr(nm[k]): k for k in DATA}
    def sym(x): return names.get(x, "%#x" % x if not (x >> 28 == 0x7) else "stack")
    def hook(uc, addr, size, ud):
        g = lambda r: e.get_reg(r)
        a0, a1, a2, a3 = g(UC_MIPS_REG_A0), g(UC_MIPS_REG_A1), g(UC_MIPS_REG_A2), g(UC_MIPS_REG_A3)
        sp = g(UC_MIPS_REG_SP)
        if tag == "li":
            a4 = r32(e, sp + 16) if e is V else r32(e, r32(e, sp + 16) + 16)
            args = (a0, a1, a2, a3, a4)
        elif tag == "intp": args = (a0, a1, sym(a2))
        elif tag == "printf": args = (a0,)
        elif tag == "reg": args = (a0, a1)
        else: args = (a0, a1, a2)
        LOG[id(e)].append((tag,) + args)
        e.set_reg(UC_MIPS_REG_V0, callee_ret(tag, args) if tag in ("li", "ls", "intp") else 0)
        e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return hook
for e, nm in ((V, VN), (O, ON)):
    for tag, fn in (("intp", nm["intp"]), ("li", nm["li"]), ("ls", nm["ls"]), ("reg", "system_reg_write"), ("printf", "isp_printf")):
        ad = e.addr(fn); e.uc.hook_add(UC_HOOK_CODE, mk(e, nm, tag), None, ad, ad)
stk = O.alloc(64, bytes(64))
def W(e, ad, ws): e.write(ad, struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws]))
def run(e, nm, c):
    ad = lambda k: e.addr(nm[k])
    W(e, ad("lut"), [c["lut"]]); W(e, ad("pts"), c["pts"]); W(e, ad("gain_old"), [c["gain_old"]]); W(e, ad("ct"), [c["ct"]])
    W(e, ad("ct_last"), [c["ct_last"]]); W(e, ad("flag"), [c["flag0"]]); W(e, ad("flag_last"), [c["flag_last"]])
    W(e, ad("no_change"), [c["no_change"]]); W(e, ad("mesh_scale"), [c["mesh_scale"]])
    for k in "dta": W(e, ad(k), c[k])
    del LOG[id(e)][:]
    r = e.call(nm["fn"]) if e is V else e.call(nm["fn"], 0, 0, 0, 0, stack_args=(stk,))
    return (r.stop, r.v0, r32(e, ad("flag")), r32(e, ad("flag_last")), tuple(LOG[id(e)]))
bad = 0; cov = {}
fv = open(os.path.join(a.freeze, "t21_lsc_ct_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed)):
    rv = run(V, VN, c); ro = run(O, ON, c)
    k = "zone%d/%s%s" % (rv[2], "upd" if any(x[0] == "reg" for x in rv[4]) else "skip", "/printf" if any(x[0] == "printf" for x in rv[4]) else "")
    cov[k] = cov.get(k, 0) + 1
    if rv[0] is not None or ro[0] is not None:
        bad += 1
        if bad <= 5: print("case %d: emulation stopped: vendor %s ours %s" % (n, rv[0], ro[0]))
    elif rv != ro:
        bad += 1
        if bad <= 5: print("case %d (%s): vendor %s\n          ours   %s" % (n, k, str(rv[1:])[:400], str(ro[1:])[:400]))
    if fv: fv.write("%08x\n" % zlib.crc32(repr(rv[1:]).encode()))
print("oracle_t21_lsc_ct: %d cases, %d mismatches; coverage %s" % (a.n, bad, " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
