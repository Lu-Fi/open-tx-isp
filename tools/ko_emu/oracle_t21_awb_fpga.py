#!/usr/bin/env python3
"""oracle_t21_awb_fpga.py VENDOR_T21_KO OUR_T21_O [--n 3000] [--seed 539] [--zero] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z2): the vendor Tiziano_awb_fpga (tx-isp-t21.ko 0xf4ec; IspAwbFpgaParam
words 0..3 in a0..a3, words 4..9 and IspAwbCtDetectParam in the o32 stack words) against our rewritten
L_Tiziano_awb_fpga (OUR_T21_O = tx_isp_t21_recovered.o built by check-soc.sh; the same stack words behind the
OEM-layer csp) in Unicorn on the same random state.  fix_point_mult2_32 and JZ_Isp_Awb_Awbg2reg run natively on
both sides (ours: the lifted helpers, inlined).  Trapped on both sides: the 64-bit fix_point_div (model
floor(((x << q) mod 2^64) / y), arguments logged), Tiziano_Awb_Ct_Detect (arguments logged, writes the CT pair and flag through
its last two arguments) and system_reg_write (logged); __lshrdi3 is HLE, our t21_awb_ctdet_post (#1133, default off)
is a pass-through.  Compared: zone ratios, zone counts, last-zone copy, tisp_wb_attr, awb_pix_cnt, the global
ratios, awb_gain_original, first_frame, offet_thres, awb_moa, _awb_mf_para and the call log.  The return value is
not compared (stock: register garbage, the only caller ignores it).  --zero: cases with zero divisors (MIPS div by
zero, Unicorn only).  --freeze DIR writes DIR/t21_awb_fpga_vendor.crc: crc32 of txt() of each vendor result, or
'skip' where the vendor divided by zero (the x86 host guard would trap).  Nothing of the vendor module is stored.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_PC, UC_MIPS_REG_RA
from t21_awb_fpga_cases import cases as gen_cases, fpdiv, mult, N_ZONE

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--zero", action="store_true"); ap.add_argument("--dump", type=int, default=-1); ap.add_argument("--freeze", default=None)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=3_000_000)
O = KoEmu(a.ours, max_insns=3_000_000, hle={"t21_awb_ctdet_post": lambda e: (e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))})
OBJ = dict(zone="zone_rgbg", cnt="zone_pix_cnt", last="zone_rgbg_last", wb="tisp_wb_attr", pix="awb_pix_cnt",
           rgg="awb_rg_global", bgg="awb_bg_global", go="awb_gain_original", moa="awb_moa", frz="awb_frz", first="first_frame", pp="_AwbPointPos")
VN = dict(OBJ, thres="offet_thres", fn="Tiziano_awb_fpga", div="fix_point_div", ctd="Tiziano_Awb_Ct_Detect")
ON = dict(OBJ, thres="oem_offet_thres", fn="L_Tiziano_awb_fpga", div="L_fix_point_div", ctd="L_Tiziano_Awb_Ct_Detect")
for e, nm in ((V, VN), (O, ON)):
    for k in list(nm.values()) + ["system_reg_write"]:
        if k not in e.symaddr and k not in e.stubs: sys.exit("%s: no symbol %s" % (e.f.name, k))
def r32(e, ad): return struct.unpack("<I", e.read(ad, 4))[0]
def W(e, ad, ws): e.write(ad, struct.pack("<%dI" % len(ws), *[x & 0xffffffff for x in ws]))
def name(e, x):
    for k in ("zone_rgbg", "zone_pix_cnt"):
        if x == e.addr(k): return k
    return "%#x" % x
LOG = {id(V): [], id(O): []}; CUR = {}
def mk(e, tag):
    def hook(uc, addr, size, ud):
        g = e.get_reg; a0, a1, a2, a3, sp = g(UC_MIPS_REG_A0), g(UC_MIPS_REG_A1), g(UC_MIPS_REG_A2), g(UC_MIPS_REG_A3), g(UC_MIPS_REG_SP)
        v0 = v1 = 0
        if tag == "div":
            base = sp if e is V else r32(e, sp + 16)
            x, y = a2 | a3 << 32, r32(e, base + 16) | r32(e, base + 20) << 32
            LOG[id(e)].append(("div", a0, x, y)); res = fpdiv(a0, x, y); v0, v1 = res & 0xffffffff, res >> 32
        elif tag == "ctd":
            base = sp if e is V else r32(e, sp + 16)
            st = [r32(e, base + 16 + 4 * k) for k in range(15)]
            LOG[id(e)].append(("ctd", name(e, a0), name(e, a1), a2, a3) + tuple(st[:13]))
            W(e, st[13], CUR["ct"]); W(e, st[14], [CUR["ctflag"]])
        else:
            LOG[id(e)].append(("reg", a0, a1))
        e.set_reg(UC_MIPS_REG_V0, v0)
        if tag != "reg": e.set_reg(UC_MIPS_REG_V1, v1)     # our system_reg_write is in the unit: GCC's IPA-RA keeps v1 live across it
        e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return hook
for e, nm in ((V, VN), (O, ON)):
    for tag, fn in (("div", nm["div"]), ("ctd", nm["ctd"]), ("reg", "system_reg_write")):
        ad = e.symaddr.get(fn, e.stubs.get(fn)); e.uc.hook_add(UC_HOOK_CODE, mk(e, tag), None, ad, ad)
def gains_div0(c, rv):
    """True if the run reached the register-gain stage with a zero gain (0x10000 / 0: the x86 host guard would trap).
    Reached = tisp_wb_attr[5] or [6] rewritten (the case starts them with random words).  Also checks the vendor
    result against the mult() model, so the host guard's model is vendor-proven."""
    wb, mf, q = rv[4], rv[12], c["q"]
    if wb[5] == c["wb"][5] and wb[6] == c["wb"][6]: return False
    half = 1 << ((q - 1) & 31); sh = q & 31
    g = [((mult(q, (mf[4] << sh) & 0xffffffff, c["wbs"][0]) + half) & 0xffffffff) >> sh,
         ((mult(q, (mf[5] << sh) & 0xffffffff, c["wbs"][1]) + half) & 0xffffffff) >> sh]
    if 0 in g: return True
    if (0x10000 // g[0], 0x10000 // g[1]) != (wb[5], wb[6]): sys.exit("oracle: mult() model differs from the vendor")
    return False
BUF = {id(e): dict(r=e.alloc(900), g=e.alloc(900), b=e.alloc(900), p=e.alloc(900), geom=e.alloc(16), point=e.alloc(8),
                   cof=e.alloc(8), mf=e.alloc(24), wbs=e.alloc(8), csp=e.alloc(128)) for e in (V, O)}
def run(e, nm, c):
    B = BUF[id(e)]; ad = lambda k: e.addr(nm[k])
    for k in "rgbp": W(e, B[k], c[k])
    W(e, B["geom"], [0, c["rows"], 0, c["cols"]]); W(e, B["point"], [c["q"], c["pt1"] ^ 0x5a5a5])
    W(e, ad("pp"), [c["q"] ^ 0xa5, c["pt1"]])      # threshold from the global, Q bits from f[9]
    W(e, B["cof"], c["cof"]); W(e, B["mf"], c["mf"]); W(e, B["wbs"], c["wbs"])
    W(e, ad("zone"), c["zone0"]); W(e, ad("cnt"), c["cnt0"]); W(e, ad("last"), c["last"]); W(e, ad("wb"), c["wb"])
    W(e, ad("pix"), c["pix0"]); W(e, ad("rgg"), c["glob0"][:1]); W(e, ad("bgg"), c["glob0"][1:]); W(e, ad("go"), c["go"])
    W(e, ad("moa"), [c["moa"]]); W(e, ad("frz"), [c["frz"]]); W(e, ad("first"), [c["first"]]); W(e, ad("thres"), [c["thres0"]])
    # read-back guard: every input buffer holds the case data (a lost write once left cof at 0, 2026-12-12)
    for k, f in (("r", "r"), ("g", "g"), ("b", "b"), ("p", "p"), ("cof", "cof"), ("mf", "mf"), ("wbs", "wbs")):
        if list(struct.unpack("<%dI" % len(c[f]), e.read(B[k], 4 * len(c[f])))) != [x & 0xffffffff for x in c[f]]: sys.exit("oracle: input %s not written" % k)
    stk = [B["cof"], B["mf"], B["geom"], c["pix_th"], B["wbs"], B["point"]] + c["ctd"]
    del LOG[id(e)][:]
    if e is V:
        r = e.call(nm["fn"], B["r"], B["g"], B["b"], B["p"], stack_args=stk)
    else:
        W(e, B["csp"], [0, 0, 0, 0] + stk)
        r = e.call(nm["fn"], B["r"], B["g"], B["b"], B["p"], stack_args=(B["csp"],))
    rd = lambda k, n: tuple(struct.unpack("<%dI" % n, e.read(ad(k), 4 * n)))
    return (r.stop, rd("zone", 2 * N_ZONE), rd("cnt", N_ZONE), rd("last", 2 * N_ZONE), rd("wb", 7), rd("pix", 2), rd("rgg", 1),
            rd("bgg", 1), rd("go", 2), rd("first", 1), rd("thres", 1), rd("moa", 1),
            tuple(struct.unpack("<6I", e.read(B["mf"], 24))), tuple(LOG[id(e)]))
NAMES = "zone cnt last wb pix rgg bgg go first thres moa mf log".split()
def txt(x):     # canonical text, also printed by tests/t21_awb_fpga_host.c
    return "|".join(",".join(":".join(map(str, y)) if isinstance(y, tuple) else str(y) for y in f) for f in x)
bad = 0; cov = {}; skipped = 0
fv = open(os.path.join(a.freeze, "t21_awb_fpga_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed, a.zero)):
    CUR.clear(); CUR.update(c)
    rv = run(V, VN, c); ro = run(O, ON, c); dv = rv[0] is None and gains_div0(c, rv)
    lg = rv[13]; kinds = [x[0] for x in lg]
    if n == a.dump: print(txt(rv[1:])); print(txt(ro[1:]))
    mi, mo = c["mf"], rv[12]; k = ""
    if "ctd" not in kinds: ks = ["gate-return"]
    elif not any(x != y for x, y in zip(rv[4][5:], c["wb"][5:])): ks = ["same-return"]
    else:
        if mi[0] == 0: p = "start" if mo[0] == 1 else "hold"
        else: p = "restart" if mo[1] == 1 and mo[2:4] != tuple(mi[2:4]) else ("step" if mo[0] == 1 else "finish")
        wbm = c["wb"][0]; ks = [p, "wb0" if wbm == 0 else "wb1-8" if wbm <= 8 else "wb9" if wbm == 9 else "wbx", "reg" if "reg" in kinds else "frz"]
    k = "/".join(ks)
    for x in ks + ["first%d" % c["first"]]: cov[x] = cov.get(x, 0) + 1
    if dv: cov["div0"] = cov.get("div0", 0) + 1
    if rv[0] is not None or ro[0] is not None:
        bad += 1
        if bad <= 5: print("case %d: emulation stopped: vendor %s ours %s (pc %#x ra %#x)" % (n, rv[0], ro[0], O.get_reg(UC_MIPS_REG_PC), O.get_reg(UC_MIPS_REG_RA)))
    elif rv != ro:
        bad += 1
        if bad <= 5:
            d = [NAMES[i - 1] for i in range(1, len(rv)) if rv[i] != ro[i]]; i = NAMES.index(d[0]) + 1
            print("case %d (%s): differ %s; first: vendor %s / ours %s" % (n, k, d, str(rv[i])[:300], str(ro[i])[:300]))
    if fv:
        if dv: skipped += 1; fv.write("skip\n")
        else: fv.write("%08x\n" % zlib.crc32(txt(rv[1:]).encode()))
print("oracle_t21_awb_fpga: %d cases%s, %d mismatches; coverage %s%s" % (a.n, " (zero divisors)" if a.zero else "", bad,
      " ".join("%s:%d" % kv for kv in sorted(cov.items())), "; frozen, %d skipped" % skipped if fv else ""))
sys.exit(1 if bad else 0)
