#!/usr/bin/env python3
"""oracle_t23_awb_fpga.py VENDOR_T23_KO OUR_T23_O [--n 2000] [--seed 539] [--freeze DIR]

openimp #1377 (worker Z): the vendor Tiziano_awb_fpga (tx-isp-t23.ko 0x1ec9c, its two parameter blocks passed by value)
against our rewritten t23_awb_fpga(fpga block, ct block) (OUR_T23_O = tx_isp_t23_core.o built by check-soc.sh) in
Unicorn on the same random state.  Callees trapped on both sides with the same results: fix_point_mult2_32, the
64-bit fix_point_div (ours t23_awb_fp_div64; exact floor((a << q) / b)), Tiziano_Awb_Ct_Detect (writes the CT pair and
flag through its last two arguments) and Tiziano_awb_set_gain; __lshrdi3 is HLE.  Compared: return value, zone ratios,
zone counts, last-zone copy, zone attribute bytes, tisp_wb_attr, awb_pix_cnt, the global ratios, awb_gain_original,
first_frame, the three 15-entry histories, _awb_ct, _awb_mf_para and the call log (arguments, pointers by object).
--freeze DIR writes DIR/t23_awb_fpga_vendor.crc (crc32 of a canonical text of each vendor result, see txt()).  Nothing of the vendor module is stored here.
"""
import argparse, bisect, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_PC, UC_MIPS_REG_RA
from t23_awb_fpga_cases import cases as gen_cases, ret

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=3_000_000)
# our fix_point_mult2_32 is in another unit (undefined here): same trapped result through the HLE table
O = KoEmu(a.ours, max_insns=3_000_000, hle={"fix_point_mult2_32": lambda e: ret("mul", (e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1), e.get_reg(UC_MIPS_REG_A2)))})
OBJ = dict(zone="zone_rgbg", cnt="zone_pix_cnt", last="zone_rgbg_last", attr="tisp_wb_zone_attr", wb="tisp_wb_attr",
           pix="awb_pix_cnt", rgg="awb_rg_global", bgg="awb_bg_global", go="awb_gain_original", moa="awb_moa",
           cof="_awb_cof", mf="_awb_mf_para", wbs="_wb_static", point="_AwbPointPos", ct="_awb_ct", first="first_frame")
VN = dict(OBJ, rgh="AWBRgI", bgh="AWBBgI", cth="AWBCTI", fn="Tiziano_awb_fpga", div="fix_point_div", ctd="Tiziano_Awb_Ct_Detect",
          gain="Tiziano_awb_set_gain", mul="fix_point_mult2_32")
ON = dict(OBJ, rgh="t23_awb_rg_hist", bgh="t23_awb_bg_hist", cth="t23_awb_ct_hist", fn="t23_awb_fpga", div="t23_awb_fp_div64",
          ctd="Tiziano_Awb_Ct_Detect", gain="Tiziano_awb_set_gain", mul="fix_point_mult2_32")
def where(e, k):       # defined symbol, else the stub of an undefined one (our fix_point_mult2_32 lives in another unit)
    return e.symaddr.get(k, e.stubs.get(k))
for e, nm in ((V, VN), (O, ON)):
    for k in nm.values():
        if where(e, k) is None: sys.exit("%s: no symbol %s" % (e.f.name, k))
def objs(e):
    L = []
    for sec in e.elf.iter_sections():
        if sec.name != ".symtab": continue
        for y in sec.iter_symbols():
            if y["st_info"]["type"] == "STT_OBJECT" and isinstance(y["st_shndx"], int) and y["st_shndx"] in e.secbase:
                L.append((e.secbase[y["st_shndx"]] + y["st_value"], max(y["st_size"], 1), y.name))
    L.sort(); return L, [x[0] for x in L]
OBJS = {id(V): objs(V), id(O): objs(O)}
def sym(e, x):
    L, K = OBJS[id(e)]; i = bisect.bisect_right(K, x) - 1
    if i >= 0 and x < L[i][0] + L[i][1]: return "%s+%d" % (L[i][2], x - L[i][0])
    return x
def r32(e, ad): return struct.unpack("<I", e.read(ad, 4))[0]
def W(e, ad, ws): e.write(ad, struct.pack("<%dI" % len(ws), *[x & 0xffffffff for x in ws]))
LOG = {id(V): [], id(O): []}; CUR = {}
def mk(e, nm, tag):
    def hook(uc, addr, size, ud):
        g = e.get_reg; a0, a1, a2, a3, sp = g(UC_MIPS_REG_A0), g(UC_MIPS_REG_A1), g(UC_MIPS_REG_A2), g(UC_MIPS_REG_A3), g(UC_MIPS_REG_SP)
        v1 = 0
        if tag == "mul":
            v0 = ret("mul", (a0, a1, a2))
        elif tag == "div":
            if e is V: q, x, y = a0, a2 | a3 << 32, r32(e, sp + 16) | r32(e, sp + 20) << 32
            else: q, x, y = a0, a1, a2
            res = ((x << (q & 31)) // y) & (2 ** 64 - 1) if y else 0
            LOG[id(e)].append(("div", q, x, y)); v0, v1 = res & 0xffffffff, res >> 32
        elif tag == "ctd":
            st = [r32(e, sp + 16 + 4 * k) for k in range(16)]
            LOG[id(e)].append(("ctd", sym(e, a0), sym(e, a1), a2, a3) + tuple(st[:14]))
            W(e, st[14], CUR["ct"]); W(e, st[15], [CUR["ctflag"]]); v0 = 0
        else:
            mfv = tuple(struct.unpack("<6I", e.read(a0, 24)))
            LOG[id(e)].append(("gain", sym(e, a0), mfv, a1, sym(e, a2))); v0 = ret("gain", mfv + (a1,))
        e.set_reg(UC_MIPS_REG_V0, v0 & 0xffffffff); e.set_reg(UC_MIPS_REG_V1, v1 & 0xffffffff)
        e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return hook
for e, nm in ((V, VN), (O, ON)):
    for tag in ("mul", "div", "ctd", "gain"):
        if tag == "mul" and nm[tag] not in e.symaddr: continue
        ad = where(e, nm[tag]); e.uc.hook_add(UC_HOOK_CODE, mk(e, nm, tag), None, ad, ad)
BUF = {id(e): dict(r=e.alloc(900), g=e.alloc(900), b=e.alloc(900), p=e.alloc(900), geom=e.alloc(16), qw=e.alloc(16),
                   cl=e.alloc(40), f=e.alloc(44), c=e.alloc(64)) for e in (V, O)}
def run(e, nm, c):
    B = BUF[id(e)]; ad = lambda k: e.addr(nm[k])
    for k in "rgbp": W(e, B[k], c[k])
    W(e, B["geom"], [0, c["rows"], 0, c["cols"]]); W(e, B["qw"], [c["q"]]); W(e, B["cl"], c["cluster"])
    W(e, ad("cof"), c["cof"]); W(e, ad("mf"), c["mf"]); W(e, ad("wbs"), c["wbs"]); W(e, ad("point"), c["point"])
    W(e, ad("first"), [c["first"]]); W(e, ad("moa"), [c["moa"]]); W(e, ad("wb"), [c["wb0"], 0, 0, 0, 0, 0, 0])
    W(e, ad("last"), c["last"]); W(e, ad("zone"), c["zone0"]); W(e, ad("cnt"), c["cnt0"]); e.write(ad("attr"), bytes(c["attr0"]))
    W(e, ad("rgh"), c["rg_h"]); W(e, ad("bgh"), c["bg_h"]); W(e, ad("cth"), c["ct_h"]); W(e, ad("ct"), [c["awb_ct"]])
    W(e, ad("go"), c["gain_orig"]); W(e, ad("pix"), [0, 0]); W(e, ad("rgg"), [0]); W(e, ad("bgg"), [0])
    f = [B["r"], B["g"], B["b"], B["p"], ad("cof"), ad("mf"), B["geom"], c["pix_th"], ad("wbs"), B["qw"], B["cl"]]
    del LOG[id(e)][:]
    if e is V:
        r = e.call(nm["fn"], *f[:4], stack_args=f[4:] + c["c"])
    else:
        W(e, B["f"], f); W(e, B["c"], c["c"])
        r = e.call(nm["fn"], B["f"], B["c"])
    rd = lambda k, n: tuple(struct.unpack("<%dI" % n, e.read(ad(k), 4 * n)))
    return (r.stop, r.v0, rd("zone", 450), rd("cnt", 225), rd("last", 450), e.read(ad("attr"), 675), rd("wb", 7), rd("pix", 2),
            rd("rgg", 1), rd("bgg", 1), rd("go", 2), rd("first", 1), rd("rgh", 15), rd("bgh", 15), rd("cth", 15), rd("ct", 1),
            rd("mf", 6), tuple(LOG[id(e)]))
NAMES = "v0 zone cnt last attr wb pix rgg bgg go first rgh bgh cth ct mf log".split()
bad = 0; cov = {}
fv = open(os.path.join(a.freeze, "t23_awb_fpga_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed)):
    CUR.clear(); CUR.update(c)
    rv = run(V, VN, c); ro = run(O, ON, c)
    k = "first%d/%s" % (c["first"], "gain" if any(x[0] == "gain" for x in rv[17]) else "early"); cov[k] = cov.get(k, 0) + 1
    if rv[0] is not None or ro[0] is not None:
        bad += 1
        if bad <= 5: print("case %d: emulation stopped: vendor %s ours %s" % (n, rv[0], ro[0]))
    elif rv != ro:
        bad += 1
        if bad <= 5:
            d = [NAMES[i - 1] for i in range(1, len(rv)) if rv[i] != ro[i]]
            i = NAMES.index(d[0]) + 1
            print("case %d (%s): differ %s; first: vendor %s / ours %s" % (n, k, d, str(rv[i])[:300], str(ro[i])[:300]))
    if fv:
        def txt(x):
            if isinstance(x, (bytes, bytearray)): return x.hex()
            if isinstance(x, tuple): return ",".join(":".join(map(str, y)) if isinstance(y, tuple) else str(y) for y in x)
            return str(x)
        fv.write("%08x\n" % zlib.crc32("|".join(txt(x) for x in rv[1:]).encode()))
print("oracle_t23_awb_fpga: %d cases, %d mismatches; coverage %s" % (a.n, bad, " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
