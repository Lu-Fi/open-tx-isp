#!/usr/bin/env python3
"""oracle_t21_jz_isp_ccm.py VENDOR_T21_KO OUR_T21_O [--n 4000] [--seed 539] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z): the vendor jz_isp_ccm (tx-isp-t21.ko 0x1a324) and its two callers
tisp_ccm_ev_update / tisp_ccm_ct_update against our rewritten L_jz_isp_ccm and the lifted L_tisp_ccm_ev_update /
L_tisp_ccm_ct_update (OUR_T21_O = tx_isp_t21_recovered.o built by check-soc.sh), both in Unicorn on the same
random state.  The five callees are trapped at their entry on both sides and behave identically: the parameter
conversion may rewrite the gate words and _ct (proves which words are read after the call), cm_control writes a
random matrix, para2reg reads it and writes random register words, the LUT step reads them.  Compared: return
value, ccm_real, _ev, _ct after the call, and the callee sequence with arguments and buffer contents.
--freeze DIR writes DIR/t21_ccm_z_vendor.crc: crc32 of the vendor result line of every jz_isp_ccm case (frozen oracle of
tests/t21_ccm_z_check.sh; the cases come from tests/t21_ccm_z_cases.py).
Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_PC, UC_MIPS_REG_RA

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=4000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None)
a = ap.parse_args()
CALLEES = ("jz_isp_ccm_parameter_convert", "tiziano_ct_ccm_interpolation", "cm_control", "jz_isp_ccm_para2reg",
           "tiziano_ccm_lut_parameter")
V = KoEmu(a.vendor, max_insns=200_000); O = KoEmu(a.ours, max_insns=200_000)
VN = {"ccm": "ccm_real", "evl": "cm_ev_list", "satl": "cm_sat_list", "ev": "_ev@41fd0", "ct": "_ct", "par": "ccm_parameter",
      "fn": "jz_isp_ccm", "evu": "tisp_ccm_ev_update", "ctu": "tisp_ccm_ct_update"}
ON = {"ccm": "ccm_real", "evl": "cm_ev_list", "satl": "cm_sat_list", "ev": "_ev", "ct": "_ct", "par": "ccm_parameter",
      "fn": "L_jz_isp_ccm", "evu": "L_tisp_ccm_ev_update", "ctu": "L_tisp_ccm_ct_update"}
for e, nm, pre in ((V, VN, ""), (O, ON, "L_")):
    for k in list(nm.values()) + [pre + c for c in CALLEES]:
        if k not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, k))
cur = {}     # per case: the stub script (same for both sides)
def r32(e, ad): return struct.unpack("<I", e.read(ad, 4))[0]
def w32(e, ad, v): e.write(ad, struct.pack("<I", v & 0xffffffff))
def words(e, ad, n=9): return list(struct.unpack("<%dI" % n, e.read(ad, 4 * n)))
def mk_stub(e, nm, cname, log):
    def hook(uc, addr, size, ud):
        a0, a1, a2 = e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1), e.get_reg(UC_MIPS_REG_A2)
        if cname == "jz_isp_ccm_parameter_convert":
            log.append("C")
            m = cur["conv"]
            if m:       # the conversion rewrites gate words and _ct
                for off, v in m["ccm"]: w32(e, e.addr(nm["ccm"]) + off, v)
                if "ct" in m: w32(e, e.addr(nm["ct"]), m["ct"])
        elif cname == "tiziano_ct_ccm_interpolation":
            log.append("I(%d,%d)" % (a0, a1))
        elif cname == "cm_control":
            log.append("M(%s,%d)" % ("par" if a0 == e.addr(nm["par"]) else "%#x" % a0, a1))
            e.write(a2, struct.pack("<9I", *cur["matrix"])); cur[id(e), "mat"] = a2
        elif cname == "jz_isp_ccm_para2reg":
            log.append("P(%s,%s)" % ("mat" if a1 == cur.get((id(e), "mat")) else "?", ",".join(map(str, words(e, a1)))))
            e.write(a0, struct.pack("<9I", *cur["regs"])); cur[id(e), "reg"] = a0
        elif cname == "tiziano_ccm_lut_parameter":
            log.append("L(%s,%s)" % ("reg" if a0 == cur.get((id(e), "reg")) else "?", ",".join(map(str, words(e, a0)))))
        e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return hook
LOG = {id(V): [], id(O): []}
for e, nm, pre in ((V, VN, ""), (O, ON, "L_")):
    for c in CALLEES:
        ad = e.addr(pre + c); e.uc.hook_add(UC_HOOK_CODE, mk_stub(e, nm, c, LOG[id(e)]), None, ad, ad)
stk = {id(V): V.alloc(64, bytes(64)), id(O): O.alloc(64, bytes(64))}

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from t21_ccm_z_cases import cases as gen_cases
def run(e, nm, c):
    ad = lambda k: e.addr(nm[k])
    e.write(ad("ccm"), struct.pack("<6I", *c["ccm"])); e.write(ad("evl"), struct.pack("<9I", *c["evl"]))
    e.write(ad("satl"), struct.pack("<9I", *c["satl"])); w32(e, ad("ev"), c["ev"]); w32(e, ad("ct"), c["ct"])
    del LOG[id(e)][:]
    if nm is VN: r = e.call(nm[c["entry"]], c["arg"])
    else: r = e.call(nm[c["entry"]], c["arg"], 0, 0, 0, stack_args=(stk[id(e)],))
    return (r.v0, r.stop, words(e, ad("ccm"), 6), r32(e, ad("ev")), r32(e, ad("ct")), tuple(LOG[id(e)]))
bad = 0; cov = {}
fc = fv = None
if a.freeze:
    fc = True; fv = open(os.path.join(a.freeze, "t21_ccm_z_vendor.crc"), "w")
for n, c in enumerate(gen_cases(a.n, a.seed)):
    cur.clear(); cur.update(c)
    rv = run(V, VN, c); ro = run(O, ON, c)
    k = (c["entry"], "sat" if any(x.startswith("M") for x in rv[5]) else "-", "I" if any(x.startswith("I") for x in rv[5]) else "-",
         "upd" if rv[2][5] != c["ccm"][5] else "keep")
    cov[k] = cov.get(k, 0) + 1
    if rv[1] is not None or ro[1] is not None:
        bad += 1
        if bad <= 5: print("case %d: emulation stopped: vendor %s ours %s" % (n, rv[1], ro[1]))
    elif rv != ro:
        bad += 1
        if bad <= 5: print("case %d (%s): vendor %s\n          ours   %s" % (n, c["entry"], rv, ro))
    if fc and c["entry"] == "fn":
        cv = c["conv"] or {"ccm": []}
        fv.write("%08x\n" % (zlib.crc32(("%d %s %d %s" % (rv[0], ",".join(map(str, rv[2])), rv[4], ";".join(rv[5]))).encode())))
print("oracle_t21_jz_isp_ccm: %d cases, %d mismatches; coverage %s" % (a.n, bad, " ".join("%s:%d" % ("/".join(k), v) for k, v in sorted(cov.items()))))
sys.exit(1 if bad else 0)
