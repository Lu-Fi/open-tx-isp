#!/usr/bin/env python3
"""oracle_t21_ae_proc.py VENDOR_T21_KO OUR_T21_O [--n 2000] [--seed 539] [--native] [--freeze DIR] [--dump K]

openimp #539 (de-lift by rewrite, worker Z2): the vendor tisp_ae_process_impl (tx-isp-t21.ko 0x2c8e4) against our
rewritten L_tisp_ae_process_impl (OUR_T21_O = tx_isp_t21_recovered.o built by check-soc.sh) in Unicorn on the same
random state.  Trapped on both sides and logged (pointers by object name): Tiziano_ae_fpga (35 argument words),
tisp_set_ag_func (17), tisp_set_sensor_integration_time (returns 0 like the vendor function always does),
system_reg_write_ae, tisp_event_push (words 2, 4, 5), isp_printf; fix_point_mult2_32 / fix_point_mult3_32 /
JZ_Isp_Ae_Dg2reg / tisp_log2_fixed_to_fixed return the models of tests/t21_ae_proc_cases.py (--native: they run
their real code, vendor function vs our lift).  Compared: return value, IspAeWmeanParam, IspAeTuneParam, the
EV / AD / AG / DG caches, EffectFrame / EffectCount, expt_first_frame, _ae_result, tisp_ae_ctrls, total / analog
gain old / new and the call log.  --freeze DIR writes DIR/t21_ae_proc_vendor.crc.  Nothing of the vendor module is
stored here.
"""
import argparse, bisect, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_PC, UC_MIPS_REG_RA
from t21_ae_proc_cases import cases as gen_cases, mult2, mult3, log2, dg2reg

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--native", action="store_true"); ap.add_argument("--freeze", default=None); ap.add_argument("--dump", type=int, default=-1)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=2_000_000); O = KoEmu(a.ours, max_insns=2_000_000)
for e in (V, O): e.gp = e.alloc(8192, bytes(8192), align=8192)
OBJ = dict(wm="IspAeWmeanParam", tune="IspAeTuneParam", reg="_ae_reg", res="_ae_result", ctrls="tisp_ae_ctrls", exp="_exp_parameter",
           pp="_AePointPos", tgo="total_gain_old", tgn="total_gain_new", ago="again_old", agn="again_new", fn="tisp_ae_process_impl")
VN = dict(OBJ, ev="ev_cache", ad="ad_cache", ag="ag_cache", dg="dg_cache", frame="EffectFrame", cnt="EffectCount", first="expt_first_frame")
ON = dict(OBJ, ev="oem_ev_cache", ad="oem_ad_cache", ag="oem_ag_cache", dg="oem_dg_cache", frame="oem_EffectFrame", cnt="oem_EffectCount",
          first="oem_expt_first_frame", fn="L_tisp_ae_process_impl")
TRV = dict(fpga="Tiziano_ae_fpga", agf="tisp_set_ag_func", it="tisp_set_sensor_integration_time", srw="system_reg_write_ae",
           ev="tisp_event_push", pf="isp_printf", m2="fix_point_mult2_32", m3="fix_point_mult3_32", dg="JZ_Isp_Ae_Dg2reg", lg="tisp_log2_fixed_to_fixed")
TRO = dict(fpga="L_Tiziano_ae_fpga", agf="L_tisp_set_ag_func", it="L_tisp_set_sensor_integration_time", srw="L_system_reg_write_ae",
           ev="tisp_event_push", pf="isp_printf", m2="L_fix_point_mult2_32.constprop.0", m3="L_fix_point_mult3_32", dg="L_JZ_Isp_Ae_Dg2reg",
           lg="L_tisp_log2_fixed_to_fixed")
for e, nm in ((V, VN), (O, ON)):
    for k in nm.values():
        if k not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, k))
for e, tr in ((V, TRV), (O, TRO)):
    for k in tr.values():
        if k not in e.symaddr and k not in e.stubs: sys.exit("%s: no symbol %s" % (e.f.name, k))
def objs(e):
    L = []
    for sec in e.elf.iter_sections():
        if sec.name != ".symtab": continue
        for y in sec.iter_symbols():
            if y["st_info"]["type"] == "STT_OBJECT" and isinstance(y["st_shndx"], int) and y["st_shndx"] in e.secbase:
                L.append((e.secbase[y["st_shndx"]] + y["st_value"], max(y["st_size"], 1), y.name.split(".")[0].replace("oem_", "")))
    L.sort(); return L, [x[0] for x in L]
OBJS = {id(V): objs(V), id(O): objs(O)}
def sym(e, x):
    L, K = OBJS[id(e)]; i = bisect.bisect_right(K, x) - 1
    if i >= 0 and x < L[i][0] + L[i][1]: return "%s+%d" % (L[i][2], x - L[i][0])
    return x
def r32(e, ad): return struct.unpack("<I", e.read(ad, 4))[0]
def W(e, ad, ws): e.write(ad, struct.pack("<%dI" % len(ws), *[x & 0xffffffff for x in ws]))
def rd(e, ad, n): return tuple(struct.unpack("<%dI" % n, e.read(ad, 4 * n)))
LOG = {id(V): [], id(O): []}
NATIVE = ("m2", "m3", "dg", "lg")
def mk(e, tag):
    def hook(uc, addr, size, ud):
        g = e.get_reg; a0, a1, a2, a3, sp = g(UC_MIPS_REG_A0), g(UC_MIPS_REG_A1), g(UC_MIPS_REG_A2), g(UC_MIPS_REG_A3), g(UC_MIPS_REG_SP)
        base = sp if e is V else r32(e, sp + 16)
        v0 = 0; L = LOG[id(e)]
        if tag in ("fpga", "agf"):
            n = 35 if tag == "fpga" else 17
            L.append((tag,) + tuple(sym(e, x) for x in [a0, a1, a2, a3] + [r32(e, base + 4 * k) for k in range(4, n)]))
        elif tag == "it": L.append(("it", a0))
        elif tag == "srw": L.append(("srw", a0, a1, a2))
        elif tag == "ev": L.append(("ev", r32(e, a0 + 8), r32(e, a0 + 16), r32(e, a0 + 20)))
        elif tag == "pf":
            s = bytes(e.read(a1, 64)).split(b"\0")[0].decode(errors="replace"); L.append(("pf", a0, s))
        elif tag == "m2": L.append(("m2", a0, a1, a2)); v0 = mult2(a0, a1, a2)
        elif tag == "m3": L.append(("m3", a0, a1, a2, a3)); v0 = mult3(a0, a1, a2, a3)
        elif tag == "lg": L.append(("lg", a0, a1, a2)); v0 = log2(a0, a1, a2)
        elif tag == "dg":
            u = rd(e, a3, 2); L.append(("dg", a0, a2, u[0], u[1])); W(e, a1, dg2reg(a0, a2, u[0], u[1]))
        e.set_reg(UC_MIPS_REG_V0, v0 & 0xffffffff)
        if tag in ("m2", "m3", "lg", "fpga", "agf", "it", "dg"): e.set_reg(UC_MIPS_REG_V1, 0)   # u64 lifts; others keep v1 (IPA-RA)
        e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return hook
for e, tr in ((V, TRV), (O, TRO)):
    for tag, fn in tr.items():
        if a.native and tag in NATIVE: continue
        ad = e.symaddr.get(fn, e.stubs.get(fn)); e.uc.hook_add(UC_HOOK_CODE, mk(e, tag), None, ad, ad)
def run(e, nm, c):
    ad = lambda k: e.addr(nm[k])
    W(e, ad("pp"), [c["q"]]); W(e, ad("exp") + 40, [c["d"]]); W(e, ad("reg"), c["reg"]); W(e, ad("ctrls"), c["ctrls"])
    for k in ("ev", "ad", "ag", "dg"): W(e, ad(k), c[k])
    W(e, ad("first"), [c["first"]]); W(e, ad("cnt"), [c["cnt0"]]); W(e, ad("frame"), [c["cnt0"] ^ 1]); W(e, ad("res"), c["res0"])
    W(e, ad("tgo"), [c["tgo"]]); W(e, ad("ago"), [c["ago"]]); W(e, ad("tgn"), [c["tgn"]]); W(e, ad("agn"), [c["agn"]])
    W(e, ad("wm"), [0] * 15); W(e, ad("tune"), [0] * 17)
    for k in ("ev", "ad", "ag", "dg", "reg", "ctrls"):        # read-back guard (lesson 2026-12-12: a lost write)
        if list(rd(e, ad(k), len(c[k]))) != [x & 0xffffffff for x in c[k]]: sys.exit("oracle: input %s not written" % k)
    del LOG[id(e)][:]
    r = e.call(nm["fn"]) if e is V else e.call(nm["fn"], 0, 0, 0, 0, stack_args=(0,))
    sy = lambda t: tuple(sym(e, x) for x in t)
    return [(r.stop,), (r.v0,), sy(rd(e, ad("wm"), 15)), sy(rd(e, ad("tune"), 17)), rd(e, ad("ev"), 10), rd(e, ad("ad"), 10),
            rd(e, ad("ag"), 9), rd(e, ad("dg"), 9), rd(e, ad("frame"), 1), rd(e, ad("cnt"), 1), rd(e, ad("first"), 1),
            rd(e, ad("res"), 4), rd(e, ad("ctrls"), 12), rd(e, ad("tgo"), 1), rd(e, ad("tgn"), 1), rd(e, ad("ago"), 1),
            rd(e, ad("agn"), 1), tuple(LOG[id(e)])]
NAMES = "stop ret wm tune ev ad ag dg frame cnt first res ctrls tgo tgn ago agn log".split()
def txt(x):     # canonical text without the stop field, also printed by tests/t21_ae_proc_host.c
    return "|".join(",".join(":".join(map(str, y)) if isinstance(y, tuple) else str(y) for y in f) for f in x[1:])
bad = 0; cov = {}
fv = open(os.path.join(a.freeze, "t21_ae_proc_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed)):
    rv = run(V, VN, c); ro = run(O, ON, c)
    if n == a.dump: print(txt(rv)); print(txt(ro))
    evs = [x[1] for x in rv[17] if x[0] == "ev"]
    ks = ["d%d" % c["d"], "first%d" % c["first"], "ev" + "".join(map(str, evs)), "ctrl%d" % c["ctrl0"]]
    for x in ks: cov[x] = cov.get(x, 0) + 1
    if rv[0][0] is not None or ro[0][0] is not None:
        bad += 1
        if bad <= 5: print("case %d: emulation stopped: vendor %s ours %s" % (n, rv[0], ro[0]))
    elif rv != ro:
        bad += 1
        if bad <= 5:
            d = [NAMES[i] for i in range(len(rv)) if rv[i] != ro[i]]; i = NAMES.index(d[0])
            print("case %d (%s): differ %s; first: vendor %s / ours %s" % (n, "/".join(ks), d, str(rv[i])[:400], str(ro[i])[:400]))
    if fv: fv.write("%08x\n" % zlib.crc32(txt(rv).encode()))
print("oracle_t21_ae_proc: %d cases%s, %d mismatches; coverage %s" % (a.n, " (helpers native)" if a.native else "", bad,
      " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
