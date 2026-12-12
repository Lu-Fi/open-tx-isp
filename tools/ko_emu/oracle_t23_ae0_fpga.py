#!/usr/bin/env python3
"""oracle_t23_ae0_fpga.py VENDOR_T23_KO OUR_T23_O [--n 2000] [--seed 539] [--model] [--zdiv] [--freeze DIR] [--dump K]

openimp #539 (de-lift by rewrite, worker Z5): the vendor Tiziano_ae0_fpga (tx-isp-t23.ko 0x47124, 964 bytes) against
our rewritten LA_Tiziano_ae0_fpga (OUR_T23_O = tx_isp_t23_core.o built by check-soc.sh; the o32 stack words behind the
OEM-layer csp) in Unicorn on the same random state (tests/t23_ae0_fpga_cases.py).  ae0_weight_mean2 and ae0_tune2 (both
oracle-proven on their own) are trapped: every register and stack word they get is logged (pointers by name at the
pointer positions), the weight-mean trap logs the initial result words and writes the case results, the tune trap
returns a model v0 / v1.  fix_point_div_32 / fix_point_mult2_32 run their real code (vendor vs our lift); --model
traps them with the models of tests/t23_ae0_wm2_cases.py instead.  Compared: v0 / v1 and both call logs.  --zdiv adds
zero zone dimensions (MIPS divu by zero, same instruction on both sides).  Coverage: share of the vendor instructions
executed.  --freeze DIR writes DIR/t23_ae0_fpga_vendor.crc.  Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_PC, UC_MIPS_REG_RA
import t23_ae0_fpga_cases as C
import t23_ae0_wm2_cases as WM

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--model", action="store_true"); ap.add_argument("--zdiv", action="store_true")
ap.add_argument("--freeze", default=None); ap.add_argument("--dump", type=int, default=-1)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=5_000_000); O = KoEmu(a.ours, max_insns=5_000_000)
for e in (V, O): e.gp = e.alloc(8192, bytes(8192), align=8192)
FN = {id(V): "Tiziano_ae0_fpga", id(O): "LA_Tiziano_ae0_fpga"}
def r32(e, ad): return struct.unpack("<I", e.read(ad, 4))[0]
def W(e, ad, ws): e.write(ad, struct.pack("<%dI" % len(ws), *[x & 0xffffffff for x in ws]))
def rd(e, ad, n): return tuple(struct.unpack("<%dI" % n, e.read(ad, 4 * n)))
LOG = {id(V): [], id(O): []}; LOC = {id(V): {}, id(O): {}}; CUR = {}
BUFN = ("hist", "geom", "mode", "p")
BUF = {id(e): {k: e.alloc(4 * 256 + 16, bytes(4 * 256 + 16), align=16) for k in BUFN + ("_csp",)} for e in (V, O)}
def bname(e, x):
    for k in BUFN:
        if BUF[id(e)][k] == x: return k
    return LOC[id(e)].get(x, "?%x" % x if x else "0")
WM_PTR = {6: 1, 9: 1, 20: "wmean", 21: "ratio", 22: "msum", 23: "roiB", 24: "roiA"}
TN_PTR = {7: 1, 12: 1, 40: 1}
def mk(e, tag):
    def hook(uc, addr, size, ud):
        g = e.get_reg; a0, a1, a2, a3, sp = g(UC_MIPS_REG_A0), g(UC_MIPS_REG_A1), g(UC_MIPS_REG_A2), g(UC_MIPS_REG_A3), g(UC_MIPS_REG_SP)
        base = sp if e is V else r32(e, sp + 16)        # lifted callees: csp = 5th argument word
        c = CUR[id(e)]; v1 = 0
        if tag == "wm":
            st = [r32(e, base + 4 * k) for k in range(4, 25)]
            for k, nm in WM_PTR.items():
                if nm != 1: LOC[id(e)][st[k - 4]] = nm
            init = rd(e, st[16], 1) + rd(e, st[17], 2) + rd(e, st[18], 1)      # wmean, ratio, msum (roi words: written)
            LOG[id(e)].append(("wm", a0, a1, a2, a3) + tuple(bname(e, x) if k + 4 in WM_PTR else x for k, x in enumerate(st)) + init)
            w = c["wm"]; W(e, st[16], [w[0]]); W(e, st[17], w[1:3]); W(e, st[18], [init[3] + w[3]]); W(e, st[19], [w[4]]); W(e, st[20], [w[5]])
            v, v1 = w[6], w[7]
        elif tag == "tn":
            st = [r32(e, base + 4 * k) for k in range(4, 47)]
            LOG[id(e)].append(("tn", a0, a1, a2, a3) + tuple(bname(e, x) if k + 4 in TN_PTR else x for k, x in enumerate(st)))
            v = (a0 ^ st[35] * 3 ^ st[37] * 5 ^ st[39] * 7 ^ st[42]) & 0xffffffff; v1 = (st[38] + st[40] + st[41] + st[37] * 9) & 0xffffffff
        elif tag == "m2": v = WM.mult2(a0, a1, a2)
        else: v = WM.div(a0, a1, a2)
        e.set_reg(UC_MIPS_REG_V0, v & 0xffffffff)
        if tag in ("wm", "tn"): e.set_reg(UC_MIPS_REG_V1, v1 & 0xffffffff)   # 64-bit returns only (IPA-RA lesson)
        e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return hook
def hook_all(e, name, h):     # each address once
    n = 0; done = set()
    for s, ad in e.symaddr.items():
        if (s == name or s.startswith(name + ".")) and ad not in done:
            e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad); n += 1; done.add(ad)
    if n == 0: sys.exit("%s: no symbol %s" % (e.f.name, name))
TR = dict(wm="ae0_weight_mean2", tn="ae0_tune2")
if a.model: TR.update(m2="fix_point_mult2_32", dv="fix_point_div_32")
for e, pre in ((V, ""), (O, "LA_")):
    for tag, fn in TR.items(): hook_all(e, pre + fn, mk(e, tag))
VA = V.symaddr["Tiziano_ae0_fpga"]; VEND = VA + 964; SEEN = set()
def cov(uc, addr, size, ud): SEEN.add(addr)
V.uc.hook_add(UC_HOOK_CODE, cov, None, VA, VEND - 1)
def run(e, c):
    B = BUF[id(e)]; CUR[id(e)] = c; LOC[id(e)].clear(); del LOG[id(e)][:]
    for k in BUFN: W(e, B[k], c[k])
    for k in BUFN:     # read-back guard (lesson 2026-12-12: a lost write)
        if list(rd(e, B[k], len(c[k]))) != [x & 0xffffffff for x in c[k]]: sys.exit("oracle: input %s not written" % k)
    st = list(c["arg"])
    for k, nm in C.PTR.items(): st[k] = B[nm]
    if e is V: r = e.call(FN[id(e)], *c["regs"], stack_args=tuple(st[4:]))
    else:
        W(e, B["_csp"], st); r = e.call(FN[id(e)], *c["regs"], stack_args=(B["_csp"],))
    return [(r.stop,), (r.v0, e.get_reg(UC_MIPS_REG_V1)), tuple(LOG[id(e)])]
NAMES = ["stop", "ret", "log"]
def txt(x):     # canonical text without the stop field, also printed by tests/t23_ae0_fpga_host.c
    return "|".join(",".join(":".join(map(str, y)) if isinstance(y, tuple) else str(y) for y in f) for f in x[1:])
bad = 0; cv = {}
fv = open(os.path.join(a.freeze, "t23_ae0_fpga_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(C.cases(a.n, a.seed, a.zdiv)):
    rv = run(V, c); ro = run(O, c)
    if n == a.dump: print(txt(rv)[:3000]); print(txt(ro)[:3000])
    p = c["p"]; ks = ["P0=%d" % min(p[0], 2), "mode%d" % min(c["mode"][3], 3), "ramp%s" % ("0" if p[6] == 0 else "<33" if p[6] < 33 else ">=33")]
    if p[0] == 1: ks.append("split<255" if c["geom"][35] < 255 else "split>=255")
    for x in ks: cv[x] = cv.get(x, 0) + 1
    if rv[0][0] is not None or ro[0][0] is not None:
        bad += 1
        if bad <= 5: print("case %d: emulation stopped: vendor %s ours %s" % (n, rv[0], ro[0]))
    elif rv != ro:
        bad += 1
        if bad <= 5:
            d = [NAMES[i] for i in range(len(rv)) if rv[i] != ro[i]]; i = NAMES.index(d[0])
            j = next((j for j in range(min(len(rv[i]), len(ro[i]))) if rv[i][j] != ro[i][j]), min(len(rv[i]), len(ro[i])))
            print("case %d (%s): differ %s; first at %d: vendor %s / ours %s" % (n, "/".join(ks), d, j, str(rv[i][j:j + 1])[:400], str(ro[i][j:j + 1])[:400]))
    if fv: fv.write("%08x\n" % zlib.crc32(txt(rv).encode()))
allv = set(range(VA, VEND, 4)); miss = sorted(allv - SEEN); rng = []
for x in miss:
    if rng and x == rng[-1][1] + 4: rng[-1][1] = x
    else: rng.append([x, x])
print("oracle_t23_ae0_fpga: %d cases%s%s, %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (
      a.n, " (helpers modelled)" if a.model else "", " (zero divisors)" if a.zdiv else "", bad, len(SEEN), len(allv),
      " ".join("%x-%x" % (s - VA + 0x47124, t - VA + 0x47124) for s, t in rng) or "-",
      " ".join("%s:%d" % kv for kv in sorted(cv.items()))))
sys.exit(1 if bad else 0)
