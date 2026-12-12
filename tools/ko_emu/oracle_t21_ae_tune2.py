#!/usr/bin/env python3
"""oracle_t21_ae_tune2.py VENDOR_T21_KO OUR_T21_O [--n 2000] [--seed 539] [--native] [--freeze DIR] [--dump K]

openimp #539 (de-lift by rewrite, worker Z3): the vendor ae_tune2 (tx-isp-t21.ko 0x2a880) against our rewritten
L_ae_tune2 (OUR_T21_O = tx_isp_t21_recovered.o built by check-soc.sh) in Unicorn on the same random state
(tests/t21_ae_tune2_cases.py).  The 26 arguments point into heap blocks filled from the case; the statics (min_it,
min_ag, min_dg, ftune, ftune_wmeans, ae_switch_night_mode, ae_ev_init_en / _strict, trig_cal, force_trig,
trig_deflick, _ae_ev, tisp_ae_ctrls, tiziano_gib_config_line, _flicker_t, _ae_parameter) are written by name.
Trapped on both sides and logged: fix_point_mult2_32 / mult3_32 / div_32 / mult2_64 / mult3_64 / div_64,
tisp_ae_target, tisp_ae_tune (models of the cases file; --native: their real code runs, vendor vs our lift) and
tisp_event_push (words 2, 4, 5).  Compared: return value, every argument block after the call, the statics and the
call log.  Coverage: share of the vendor instructions executed over all cases (and the never-run ranges).
--freeze DIR writes DIR/t21_ae_tune2_vendor.crc.  Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu, _q, _arg64b, _ret64
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_PC, UC_MIPS_REG_RA
import t21_ae_tune2_cases as C

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--native", action="store_true"); ap.add_argument("--freeze", default=None); ap.add_argument("--dump", type=int, default=-1)
a = ap.parse_args()
# fix_point_div (vendor and our lift) calls the kernel div64_u64 (u64 / u64, a0:a1 / a2:a3; 0 for a zero divisor)
HLE = {"div64_u64": lambda e: _ret64(_q(e) // _arg64b(e) if _arg64b(e) else 0)}
V = KoEmu(a.vendor, max_insns=5_000_000, hle=HLE); O = KoEmu(a.ours, max_insns=5_000_000, hle=HLE)
for e in (V, O): e.gp = e.alloc(8192, bytes(8192), align=8192)
ST = dict(min_it="min_it", min_ag="min_ag", flk="_flicker_t", night="ae_switch_night_mode", ftune="ftune",
          init_en="ae_ev_init_en", trig_cal="trig_cal", force_trig="force_trig", trig_deflick="trig_deflick", ae_ev="_ae_ev",
          ctrls="tisp_ae_ctrls", gib="tiziano_gib_config_line", ap="_ae_parameter")
VS = dict(ST, fn="ae_tune2", min_dg="min_dg", ftw="ftune_wmeans.30316", init_strict="ae_ev_init_strict")
OS_ = dict(ST, fn="L_ae_tune2", min_dg="oem_min_dg", ftw="oem_ftune_wmeans_30316", init_strict="oem_ae_ev_init_strict")
TR = dict(m2="fix_point_mult2_32", m3="fix_point_mult3_32", dv="fix_point_div_32", m2l="fix_point_mult2_64",
          m3l="fix_point_mult3_64", dvl="fix_point_div_64", tg="tisp_ae_target", tn="tisp_ae_tune")
TRV = dict(TR, ev="tisp_event_push")
TRO = dict({k: "L_" + v for k, v in TR.items()}, ev="tisp_event_push")
for e, nm in ((V, VS), (O, OS_)):
    for k in nm.values():
        if k not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, k))
def r32(e, ad): return struct.unpack("<I", e.read(ad, 4))[0]
def r64(e, ad): return struct.unpack("<Q", e.read(ad, 8))[0]
def W(e, ad, ws): e.write(ad, struct.pack("<%dI" % len(ws), *[x & 0xffffffff for x in ws]))
def rd(e, ad, n): return tuple(struct.unpack("<%dI" % n, e.read(ad, 4 * n)))
LOG = {id(V): [], id(O): []}
FULL = {}
DIV0 = [False]
CUR = [None]
BLK = {}        # id(e) -> {name: (addr, words)}
NATIVE = ("m2", "m3", "dv", "m2l", "m3l", "dvl", "tg", "tn")
def pname(e, x):
    for k, (ad, n) in BLK[id(e)].items():
        if ad <= x < ad + 4 * n: return "%s+%d" % (k, x - ad)
    return x
def mk(e, tag):
    def hook(uc, addr, size, ud):
        g = e.get_reg; a0, a1, a2, a3, sp = g(UC_MIPS_REG_A0), g(UC_MIPS_REG_A1), g(UC_MIPS_REG_A2), g(UC_MIPS_REG_A3), g(UC_MIPS_REG_SP)
        base = sp if e is V else r32(e, sp + 16)        # lifted callees: csp = 5th argument word
        L = LOG[id(e)]; v = 0; u64 = True
        if tag == "m2": L.append(("m2", a0, a1, a2)); v = C.mult2(a0, a1, a2)
        elif tag == "m3": L.append(("m3", a0, a1, a2, a3)); v = C.mult3(a0, a1, a2, a3)
        elif tag == "dv": L.append(("dv", a0, a1, a2)); v = C.div(a0, a1, a2)
        elif tag in ("m2l", "dvl"):
            x = a2 | a3 << 32; y = r32(e, base + 16) | r32(e, base + 20) << 32
            L.append((tag, a0, x, y)); v = C.mult2_64(a0, x, y) if tag == "m2l" else C.div_64(a0, x, y)
        elif tag == "m3l":
            x = a2 | a3 << 32; y = r32(e, base + 16) | r32(e, base + 20) << 32; z = r32(e, base + 24) | r32(e, base + 28) << 32
            L.append(("m3l", a0, x, y, z)); v = C.mult3_64(a0, x, y, z)
        elif tag == "tg":
            evl, atl = rd(e, a1, 10), rd(e, a2, 10); L.append(("tg", a0, a3) + evl + atl); v = C.target(a0, evl, atl, a3, CUR[0]["tgv"])
        elif tag == "tn":
            fall, rise = r32(e, a1), r32(e, a2); qq, one = r32(e, base + 16), r32(e, base + 20)
            L.append(("tn", pname(e, a0), fall, rise, a3, qq, one) + rd(e, a0, 4))
            nf, nr = C.tune(fall, rise, a3); W(e, a1, [nf]); W(e, a2, [nr])
        elif tag == "ev":
            L.append(("ev", r32(e, a0 + 8), r32(e, a0 + 16), r32(e, a0 + 20))); u64 = False
        e.set_reg(UC_MIPS_REG_V0, v & 0xffffffff)
        if u64: e.set_reg(UC_MIPS_REG_V1, (v >> 32) & 0xffffffff)
        e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return hook
def hook_all(e, name, h):
    n = 0; done = set()
    for s, ad in e.symaddr.items():
        if (s == name or s.startswith(name + ".")) and ad not in done:
            e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad); n += 1; done.add(ad)
    if n == 0 and name in e.stubs:
        e.uc.hook_add(UC_HOOK_CODE, h, None, e.stubs[name], e.stubs[name]); n = 1
    if n == 0: sys.exit("%s: no symbol %s" % (e.f.name, name))
for e, tr in ((V, TRV), (O, TRO)):
    for tag, fn in tr.items():
        if a.native and tag in NATIVE:
            if tag in ("dv", "dvl"):        # x / 0 is undefined (MIPS divu, helper code paths differ): case not compared
                def z(uc, addr, size, ud, e=e, tag=tag):
                    g = e.get_reg; b = g(UC_MIPS_REG_A2) if tag == "dv" else r32(e, (g(UC_MIPS_REG_SP) if e is V else r32(e, g(UC_MIPS_REG_SP) + 16)) + 16) | r32(e, (g(UC_MIPS_REG_SP) if e is V else r32(e, g(UC_MIPS_REG_SP) + 16)) + 20)
                    if b == 0: DIV0[0] = True
                hook_all(e, fn, z)
            continue
        hook_all(e, fn, mk(e, tag))
# vendor instruction coverage
VA = V.symaddr["ae_tune2"]; VEND = VA + 4588; SEEN = set()
def cov(uc, addr, size, ud): SEEN.add(addr)
V.uc.hook_add(UC_HOOK_CODE, cov, None, VA, VEND - 1)
ARGS = [("exp", 11), ("evl", 10), ("lum", 10), ("atl", 10), ("res", 4), ("reg", 4), ("stat", 5), ("wmq", 15), ("lut", 32),
        ("dfk", 3), ("step", 5), ("th", 4), ("tol", 4), ("pp", 1), ("hist", 256), ("nodes", 1), ("comp", 1)]
for e in (V, O):
    BLK[id(e)] = {k: (e.alloc(4 * n + 16, bytes(4 * n + 16), align=16), n) for k, n in ARGS + [("rblk", 4)]}
    if e is O: BLK[id(e)]["_csp"] = (e.alloc(4 * 32, bytes(128), align=16), 32)
def run(e, nm, c):
    B = BLK[id(e)]; ad = lambda k: e.addr(nm[k])
    fill = dict(c, lum=[0x55aa0000 + i for i in range(10)], reg=[0xdead0000 + i for i in range(4)], pp=[c["q"]],
                nodes=[c["nodes"]], comp=[c["comp"]])
    for k, n in ARGS + [("rblk", 4)]:
        W(e, B[k][0], fill[k] if isinstance(fill[k], list) else [fill[k]])
    for k in ("min_it", "min_ag", "ftune", "init_en", "trig_cal", "force_trig", "trig_deflick", "ae_ev", "min_dg", "ftw", "init_strict"):
        W(e, ad(k), [c[k]])
    W(e, ad("flk") + 20, [c["flk5"]]); W(e, ad("night"), [c["night"]]); W(e, ad("ctrls"), c["ctrls"])
    W(e, ad("gib") + 12, [c["gib3"]]); W(e, ad("ap"), c["ap"])
    if list(rd(e, B["hist"][0], 256)) != c["hist"] or list(rd(e, ad("ctrls"), 16)) != c["ctrls"]:
        sys.exit("oracle: input not written")          # read-back guard (lesson 2026-12-12)
    st = [B["res"][0], B["reg"][0], B["stat"][0], B["wmq"][0], B["lut"][0], B["dfk"][0], B["step"][0], B["th"][0],
          B["tol"][0], B["pp"][0], B["hist"][0], B["nodes"][0], B["comp"][0], c["wmean"], B["rblk"][0], c["tail_hi"],
          c["p2"], c["tail_lo"], c["p4"], c["roi1"], c["roi0"], 0x5eed0000]
    regs = (B["exp"][0], B["evl"][0], B["lum"][0], B["atl"][0])
    del LOG[id(e)][:]
    if e is V:
        r = e.call(nm["fn"], *regs, stack_args=tuple(st))
    else:
        W(e, B["_csp"][0] + 16, st); r = e.call(nm["fn"], *regs, stack_args=(B["_csp"][0],))
    out = [(r.stop,), (pname(e, r.v0),)]
    for k, n in ARGS + [("rblk", 4)]:
        w = rd(e, B[k][0], n)
        out.append((zlib.crc32(struct.pack("<%dI" % n, *w)),) if k == "hist" else w)
    for k in ("min_it", "min_ag", "ftune", "init_en", "trig_cal", "force_trig", "trig_deflick", "ae_ev", "min_dg", "ftw", "init_strict"):
        out.append(rd(e, ad(k), 1))
    # the pure fixed-point helpers are logged for --dump only: GCC may drop or sink a call whose result is unused
    out += [rd(e, ad("night"), 1), rd(e, ad("ctrls"), 16), tuple(x for x in LOG[id(e)] if x[0] in ("tg", "tn", "ev"))]
    FULL[id(e)] = tuple(LOG[id(e)])
    return out
NAMES = ["stop", "ret"] + [k for k, n in ARGS + [("rblk", 4)]] + ["min_it", "min_ag", "ftune", "init_en", "trig_cal",
         "force_trig", "trig_deflick", "ae_ev", "min_dg", "ftw", "init_strict", "night", "ctrls", "log"]
def txt(x):     # canonical text without the stop field, also printed by tests/t21_ae_tune2_host.c
    return "|".join(",".join(":".join(map(str, y)) if isinstance(y, tuple) else str(y) for y in f) for f in x[1:])
bad = 0; covk = {}; skipped = 0
fv = open(os.path.join(a.freeze, "t21_ae_tune2_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(C.cases(a.n, a.seed)):
    DIV0[0] = False; CUR[0] = c
    rv = run(V, VS, c); ro = run(O, OS_, c)
    if DIV0[0]:
        skipped += 1; continue
    if n == a.dump: print(txt(rv)); print(txt(ro))
    stat = rv[NAMES.index("stat")]; reg = rv[NAMES.index("reg")]
    ks = ["s1=%d" % min(c["stat"][1], 3), "c13=%d" % c["ctrls"][13], "st=%d" % min(stat[1], 2), "mode=%d" % min(stat[3], 3),
          "dfk%d" % c["dfk"][0], "unch" if reg[1:] == tuple(c["res"][1:4]) else "chg"]
    for x in ks: covk[x] = covk.get(x, 0) + 1
    if rv[0][0] is not None or ro[0][0] is not None:
        bad += 1
        if bad <= 5: print("case %d: emulation stopped: vendor %s ours %s" % (n, rv[0], ro[0]))
    elif rv != ro:
        bad += 1
        if bad <= 5:
            d = [NAMES[i] for i in range(len(rv)) if rv[i] != ro[i]]; i = NAMES.index(d[0])
            j = next((j for j in range(min(len(rv[i]), len(ro[i]))) if rv[i][j] != ro[i][j]), min(len(rv[i]), len(ro[i])))
            print("case %d (%s): differ %s; first at %d: vendor %s / ours %s" % (n, "/".join(ks), d, j, str(rv[i][j:j + 3])[:400], str(ro[i][j:j + 3])[:400]))
            fl = FULL[id(V)], FULL[id(O)]; j = next((j for j in range(min(map(len, fl))) if fl[0][j] != fl[1][j]), -1)
            print("   full log first diff %d: vendor %s / ours %s" % (j, str(fl[0][j:j + 2])[:300], str(fl[1][j:j + 2])[:300]))
    if fv: fv.write("%08x\n" % zlib.crc32(txt(rv).encode()))
allv = set(range(VA, VEND, 4)); miss = sorted(allv - SEEN); rng = []
for x in miss:
    if rng and x == rng[-1][1] + 4: rng[-1][1] = x
    else: rng.append([x, x])
print("oracle_t21_ae_tune2: %d cases%s (%d with a helper division by zero not compared), %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (
      a.n, " (helpers native)" if a.native else "", skipped, bad, len(SEEN), len(allv),
      " ".join("%x-%x" % (s - VA + 0x2a880, t - VA + 0x2a880) for s, t in rng) or "-", " ".join("%s:%d" % kv for kv in sorted(covk.items()))))
sys.exit(1 if bad else 0)
