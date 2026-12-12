#!/usr/bin/env python3
"""oracle_t23_ae0_wm2.py VENDOR_T23_KO OUR_T23_O [--n 2000] [--seed 539] [--native] [--zdiv] [--freeze DIR] [--dump K]

openimp #539 (de-lift by rewrite, worker Z4): the vendor ae0_weight_mean2 (tx-isp-t23.ko 0x44fe0, 1304 bytes) against
our rewritten LA_ae0_weight_mean2 (OUR_T23_O = tx_isp_t23_core.o built by check-soc.sh) in Unicorn on the same random
state (tests/t23_ae0_wm2_cases.py).  The 25 argument words point into heap blocks filled from the case (unused words
carry markers).  Trapped on both sides: AePweightCalculate (model; --native: its real code, vendor vs our lift),
fix_point_mult2_32 and fix_point_div_32 (models; --native: real); memcpy is HLE.  Compared: v0, every argument block
after the call (zone means, the y_zone_last copy, mean sum, weighted mean, count shares, ROI means) and the
AePweightCalculate call log.  --zdiv adds zero zone sizes / weight sums (MIPS divu by zero, same instruction on both
sides).  Coverage: share of the vendor instructions executed.  --freeze DIR writes DIR/t23_ae0_wm2_vendor.crc.
Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA
import t23_ae0_wm2_cases as C

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--native", action="store_true"); ap.add_argument("--zdiv", action="store_true")
ap.add_argument("--freeze", default=None); ap.add_argument("--dump", type=int, default=-1)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=5_000_000); O = KoEmu(a.ours, max_insns=5_000_000)
for e in (V, O): e.gp = e.alloc(8192, bytes(8192), align=8192)
FN = {id(V): "ae0_weight_mean2", id(O): "LA_ae0_weight_mean2"}
TR = dict(pw="AePweightCalculate", m2="fix_point_mult2_32", dv="fix_point_div_32")
def r32(e, ad): return struct.unpack("<I", e.read(ad, 4))[0]
def W(e, ad, ws): e.write(ad, struct.pack("<%dI" % len(ws), *[x & 0xffffffff for x in ws]))
def rd(e, ad, n): return tuple(struct.unpack("<%dI" % n, e.read(ad, 4 * n)))
LOG = {id(V): [], id(O): []}
NZ = C.NZ
def mk(e, tag):
    def hook(uc, addr, size, ud):
        g = e.get_reg; a0, a1, a2, a3, sp = g(UC_MIPS_REG_A0), g(UC_MIPS_REG_A1), g(UC_MIPS_REG_A2), g(UC_MIPS_REG_A3), g(UC_MIPS_REG_SP)
        base = sp if e is V else r32(e, sp + 16)        # lifted callees: csp = 5th argument word
        if tag == "pw":
            s16, s20 = r32(e, base + 16), r32(e, base + 20)
            LOG[id(e)].append(("pw", a0, a1, a2, a3, s16, s20)); v = C.pweight(a0, a1, a2, a3, s16, s20)
        elif tag == "m2": v = C.mult2(a0, a1, a2)
        else: v = C.div(a0, a1, a2)
        e.set_reg(UC_MIPS_REG_V0, v & 0xffffffff)
        e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return hook
def hook_all(e, name, h):     # each address once
    n = 0; done = set()
    for s, ad in e.symaddr.items():
        if (s == name or s.startswith(name + ".")) and ad not in done:
            e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad); n += 1; done.add(ad)
    if n == 0: sys.exit("%s: no symbol %s" % (e.f.name, name))
for e, pre in ((V, ""), (O, "LA_")):
    for tag, fn in TR.items():
        if a.native: continue
        hook_all(e, pre + fn, mk(e, tag))
VA = V.symaddr["ae0_weight_mean2"]; VEND = VA + 1304; SEEN = set()
def cov(uc, addr, size, ud): SEEN.add(addr)
V.uc.hook_add(UC_HOOK_CODE, cov, None, VA, VEND - 1)
ARGS = [("lo", NZ), ("mid", NZ), ("hi", NZ), ("clo", NZ), ("chi", NZ), ("yz", NZ), ("yzl", NZ), ("geom", 36), ("zw", NZ),
        ("pwa", 10), ("pwm", 2), ("roia", NZ), ("roib", NZ), ("pq", 1), ("wmean", 1), ("ratio", 2), ("msum", 1),
        ("roiB", 1), ("roiA", 1)]
WORDS = {4: "clo", 5: "chi", 7: "yz", 8: "yzl", 9: "geom", 10: "zw", 11: "pwa", 12: "pwm", 13: "roia", 14: "roib",
         17: "pq", 20: "wmean", 21: "ratio", 22: "msum", 23: "roiB", 24: "roiA"}
BLK = {}
for e in (V, O):
    BLK[id(e)] = {k: (e.alloc(4 * n + 16, bytes(4 * n + 16), align=16), n) for k, n in ARGS}
    if e is O: BLK[id(e)]["_csp"] = (e.alloc(4 * 32, bytes(128), align=16), 32)
def pname(e, x):
    for k, (ad, n) in BLK[id(e)].items():
        if ad <= x < ad + 4 * n: return "%s+%d" % (k, x - ad)
    return x
def run(e, c):
    B = BLK[id(e)]
    fill = dict(c, yz=[0xdead0000 + i for i in range(NZ)], yzl=[0xdeee0000 + i for i in range(NZ)], pq=[c["q"]],
                wmean=[0x5a5a0001], ratio=[0x5a5a0002, 0x5a5a0003], msum=[c["msum"]], roiB=[0x5a5a0004], roiA=[0x5a5a0005])
    for k, n in ARGS:
        W(e, B[k][0], fill[k] if isinstance(fill[k], list) else [fill[k]])
    if list(rd(e, B["geom"][0], 36)) != c["geom"]: sys.exit("oracle: input not written")   # read-back guard
    st = []
    for w in range(4, 25):
        if w in WORDS: st.append(B[WORDS[w]][0])
        else: st.append(dict([(15, c["s15"]), (16, c["s16"]), (18, c["wlo"]), (19, c["whi"])]).get(w, 0x5eed0000 + w))
    regs = (B["lo"][0], B["mid"][0], B["hi"][0], 0x5eed0003)
    del LOG[id(e)][:]
    if e is V: r = e.call(FN[id(e)], *regs, stack_args=tuple(st))
    else:
        W(e, B["_csp"][0] + 16, st); r = e.call(FN[id(e)], *regs, stack_args=(B["_csp"][0],))
    out = [(r.stop,), (pname(e, r.v0),)]
    for k, n in ARGS:
        out.append(rd(e, B[k][0], n))
    out.append(tuple(LOG[id(e)]))
    return out
NAMES = ["stop", "ret"] + [k for k, n in ARGS] + ["log"]
def txt(x):     # canonical text without the stop field, also printed by tests/t23_ae0_wm2_host.c
    return "|".join(",".join(":".join(map(str, y)) if isinstance(y, tuple) else str(y) for y in f) for f in x[1:])
bad = 0
fv = open(os.path.join(a.freeze, "t23_ae0_wm2_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(C.cases(a.n, a.seed, a.zdiv)):
    rv = run(V, c); ro = run(O, c)
    if n == a.dump: print(txt(rv)[:3000]); print(txt(ro)[:3000])
    if rv[0][0] is not None or ro[0][0] is not None:
        bad += 1
        if bad <= 5: print("case %d: emulation stopped: vendor %s ours %s" % (n, rv[0], ro[0]))
    elif rv != ro:
        bad += 1
        if bad <= 5:
            d = [NAMES[i] for i in range(len(rv)) if rv[i] != ro[i]]; i = NAMES.index(d[0])
            j = next((j for j in range(min(len(rv[i]), len(ro[i]))) if rv[i][j] != ro[i][j]), min(len(rv[i]), len(ro[i])))
            print("case %d: differ %s; first at %d: vendor %s / ours %s" % (n, d, j, str(rv[i][j:j + 3])[:300], str(ro[i][j:j + 3])[:300]))
    if fv: fv.write("%08x\n" % zlib.crc32(txt(rv).encode()))
allv = set(range(VA, VEND, 4)); miss = sorted(allv - SEEN); rng = []
for x in miss:
    if rng and x == rng[-1][1] + 4: rng[-1][1] = x
    else: rng.append([x, x])
print("oracle_t23_ae0_wm2: %d cases%s%s, %d mismatches; vendor insns run %d/%d; never run: %s" % (
      a.n, " (helpers native)" if a.native else "", " (zero divisors)" if a.zdiv else "", bad, len(SEEN), len(allv),
      " ".join("%x-%x" % (s - VA + 0x44fe0, t - VA + 0x44fe0) for s, t in rng) or "-"))
sys.exit(1 if bad else 0)
