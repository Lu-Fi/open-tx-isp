#!/usr/bin/env python3
"""oracle_t21_awb.py VENDOR_T21_KO OUR_T21_O [--n 3000] [--seed 539] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z): the vendor JZ_Isp_Awb (tx-isp-t21.ko 0xfeb0) against our rewritten
L_JZ_Isp_Awb (OUR_T21_O = tx_isp_t21_recovered.o built by check-soc.sh) in Unicorn on the same random state.
Tiziano_awb_fpga is trapped on both sides: its four register words and the 21 o32 stack words (the two blocks
passed by value; ours through the OEM-layer csp) are recorded, pointers by object symbol + offset.  system_reg_write
and tisp_event_push (event id word 2, argument words 4 and 5; the vendor leaves the other words as stack garbage)
are recorded.  Compared: IspAwbCtDetectParam, IspAwbFpgaParam (symbolised), _awb_ct_last, the low-light flag
and the call sequence.  States: AWB EV on and around the three _awb_mode bounds (<< 10), low-light flag 0/1/other,
AWB freeze on/off.  --freeze DIR writes DIR/t21_awb_vendor.crc (cases from tests/t21_awb_cases.py).
Nothing of the vendor module is stored here.
"""
import argparse, bisect, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA
from t21_awb_cases import cases as gen_cases

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=200_000); O = KoEmu(a.ours, max_insns=200_000)
VN = dict(ev="_ev@41d3c", mode="_awb_mode", par="_awb_parameter", ct="_awb_ct", ct_last="_awb_ct_last", srcnum="_light_src_num",
          pix="_pixel_cnt_th", low="_awb_lowlight_rg_th", flag="ModeFlag.18824", frz="awb_frz", ctd="IspAwbCtDetectParam",
          fpga="IspAwbFpgaParam", fn="JZ_Isp_Awb", awbf="Tiziano_awb_fpga")
ON = dict(VN, ev="awb_ev", flag="oem_ModeFlag_18824", fn="L_JZ_Isp_Awb", awbf="L_Tiziano_awb_fpga")
def objs(e):
    L = []
    for sec in e.elf.iter_sections():
        if sec.name != ".symtab": continue
        for y in sec.iter_symbols():
            if y["st_info"]["type"] == "STT_OBJECT" and isinstance(y["st_shndx"], int) and y["st_shndx"] in e.secbase:
                L.append((e.secbase[y["st_shndx"]] + y["st_value"], max(y["st_size"], 1), y.name.split(".")[0].replace("oem_", "")))
    L.sort(); return L, [x[0] for x in L]
OBJ = {id(V): objs(V), id(O): objs(O)}
def sym(e, x):
    L, K = OBJ[id(e)]; i = bisect.bisect_right(K, x) - 1
    if i >= 0 and x < L[i][0] + L[i][1]: return "%s+%d" % (L[i][2], x - L[i][0])
    return x
for e, nm in ((V, VN), (O, ON)):
    for k in list(nm.values()) + ["system_reg_write", "tisp_event_push"]:
        if k not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, k))
LOG = {id(V): [], id(O): []}
def r32(e, ad): return struct.unpack("<I", e.read(ad, 4))[0]
def mk(e, tag):
    def hook(uc, addr, size, ud):
        g = e.get_reg; a0, a1, a2, a3, sp = g(UC_MIPS_REG_A0), g(UC_MIPS_REG_A1), g(UC_MIPS_REG_A2), g(UC_MIPS_REG_A3), g(UC_MIPS_REG_SP)
        if tag == "awbf":
            base = sp if e is V else r32(e, sp + 16)
            LOG[id(e)].append(("awbf",) + tuple(sym(e, x) for x in [a0, a1, a2, a3] + [r32(e, base + 16 + 4 * k) for k in range(21)]))
        elif tag == "reg": LOG[id(e)].append(("reg", a0, a1))
        else: LOG[id(e)].append(("event", r32(e, a0 + 8), r32(e, a0 + 16), r32(e, a0 + 20)))
        e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return hook
for e, nm in ((V, VN), (O, ON)):
    for tag, fn in (("awbf", nm["awbf"]), ("reg", "system_reg_write"), ("event", "tisp_event_push")):
        ad = e.addr(fn); e.uc.hook_add(UC_HOOK_CODE, mk(e, tag), None, ad, ad)
stk = O.alloc(64, bytes(64))
def W(e, ad, ws): e.write(ad, struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws]))
def run(e, nm, c):
    ad = lambda k: e.addr(nm[k])
    W(e, ad("ev"), [c["ev"]]); W(e, ad("mode"), c["mode"]); W(e, ad("par"), c["par"]); W(e, ad("ct"), [c["ct"]])
    W(e, ad("ct_last"), [c["ct_last"]]); W(e, ad("srcnum"), [c["srcnum"]]); W(e, ad("pix"), [c["pix"]]); W(e, ad("low"), c["low"])
    W(e, ad("flag"), [c["flag"]]); W(e, ad("frz"), [c["frz"]]); W(e, ad("ctd"), c["ctd0"]); W(e, ad("fpga"), c["fpga0"])
    del LOG[id(e)][:]
    r = e.call(nm["fn"]) if e is V else e.call(nm["fn"], 0, 0, 0, 0, stack_args=(stk,))
    blk = lambda k, n: tuple(sym(e, x) for x in struct.unpack("<%dI" % n, e.read(ad(k), 4 * n)))
    return (r.stop, r.v0, blk("ctd", 15), blk("fpga", 10), r32(e, ad("ct_last")), r32(e, ad("flag")), tuple(LOG[id(e)]))
bad = 0; cov = {}
fv = open(os.path.join(a.freeze, "t21_awb_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed)):
    rv = run(V, VN, c); ro = run(O, ON, c)
    k = "%s/%s" % (rv[2][2] if isinstance(rv[2][2], str) else "?", "reg" if any(x[0] == "reg" for x in rv[6]) else "-")
    cov[k] = cov.get(k, 0) + 1
    if rv[0] is not None or ro[0] is not None:
        bad += 1
        if bad <= 5: print("case %d: emulation stopped: vendor %s ours %s" % (n, rv[0], ro[0]))
    elif rv != ro:
        bad += 1
        if bad <= 5: print("case %d (%s): vendor %s\n          ours   %s" % (n, k, str(rv[1:])[:600], str(ro[1:])[:600]))
    if fv: fv.write("%08x\n" % zlib.crc32(repr(rv[1:]).encode()))
print("oracle_t21_awb: %d cases, %d mismatches; coverage %s" % (a.n, bad, " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
