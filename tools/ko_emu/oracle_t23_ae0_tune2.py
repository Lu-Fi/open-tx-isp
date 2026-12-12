#!/usr/bin/env python3
"""oracle_t23_ae0_tune2.py VENDOR_T23_KO OUR_T23_O [--n 2000] [--seed 539] [--native] [--freeze DIR] [--dump K]

openimp #539 (de-lift by rewrite, worker Z4): the vendor ae0_tune2 (tx-isp-t23.ko 0x457e0, 6140 bytes) against our
rewritten LA_ae0_tune2 (OUR_T23_O = tx_isp_t23_core.o built by check-soc.sh) in Unicorn on the same random state
(tests/t23_ae0_tune2_cases.py).  The 47 argument words point into heap blocks filled from the case (unused words carry
markers); the statics IspAeFlag, ftune_wmeans, ae_ev_init_en / _strict, _ae_ev and tisp_ae_ctrls are written by name.
Trapped on both sides and logged: fix_point_mult2_32 / mult3_32 / div_32 / mult2_64 / mult3_64 / div_64,
tisp_ae_target and tisp_ae_tune (models of the cases file; --native: their real code runs, vendor vs our lift).
Compared: v0 / v1, every argument block after the call, the statics and the tisp_ae_target / tisp_ae_tune log (the
pure fixed-point helpers only for --dump: GCC may drop or sink a call whose result is unused).  Coverage: share of the
vendor instructions executed over all cases (and the never-run ranges).
--freeze DIR writes DIR/t23_ae0_tune2_vendor.crc.  Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu, _q, _arg64b, _ret64
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_PC, UC_MIPS_REG_RA
import t23_ae0_tune2_cases as C

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--native", action="store_true"); ap.add_argument("--freeze", default=None); ap.add_argument("--dump", type=int, default=-1)
ap.add_argument("--fn", default="LA_ae0_tune2")
a = ap.parse_args()
# fix_point_div_64 (vendor and our lift) calls the kernel div64_u64 (u64 / u64, a0:a1 / a2:a3; 0 for a zero divisor)
HLE = {"div64_u64": lambda e: _ret64(_q(e) // _arg64b(e) if _arg64b(e) else 0)}
V = KoEmu(a.vendor, max_insns=5_000_000, hle=HLE); O = KoEmu(a.ours, max_insns=5_000_000, hle=HLE)
for e in (V, O): e.gp = e.alloc(8192, bytes(8192), align=8192)
VS = dict(fn="ae0_tune2", flag="IspAeFlag", ftw="ftune_wmeans.36425", init_en="ae_ev_init_en", init_strict="ae_ev_init_strict",
          ae_ev="_ae_ev", ctrls="tisp_ae_ctrls")
OS_ = dict(fn=a.fn, flag="oem_IspAeFlag", ftw="oem_ftune_wmeans_36425", init_en="oem_ae_ev_init_en",
           init_strict="oem_ae_ev_init_strict", ae_ev="oem__ae_ev", ctrls="oem_tisp_ae_ctrls")
TR = dict(m2="fix_point_mult2_32", m3="fix_point_mult3_32", dv="fix_point_div_32", m2l="fix_point_mult2_64",
          m3l="fix_point_mult3_64", dvl="fix_point_div_64", tg="tisp_ae_target", tn="tisp_ae_tune")
TRV = TR
TRO = {k: "LA_" + v for k, v in TR.items()}
for e, nm in ((V, VS), (O, OS_)):
    for k in nm.values():
        if k not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, k))
def r32(e, ad): return struct.unpack("<I", e.read(ad, 4))[0]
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
            nf, nr = C.tune(fall, rise, a3); W(e, a1, [nf]); W(e, a2, [nr]); u64 = False
        e.set_reg(UC_MIPS_REG_V0, v & 0xffffffff)
        if u64: e.set_reg(UC_MIPS_REG_V1, (v >> 32) & 0xffffffff)
        e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return hook
def hook_all(e, name, h):     # each address once (two symbols at one address logged twice, lesson 2026-12-12)
    n = 0; done = set()
    for s, ad in e.symaddr.items():
        if (s == name or s.startswith(name + ".")) and ad not in done:
            e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad); n += 1; done.add(ad)
    if n == 0: sys.exit("%s: no symbol %s" % (e.f.name, name))
for e, tr in ((V, TRV), (O, TRO)):
    for tag, fn in tr.items():
        if a.native and tag in NATIVE:
            if tag in ("dv", "dvl"):        # x / 0 is undefined (MIPS divu, helper code paths differ): case not compared
                def z(uc, addr, size, ud, e=e, tag=tag):
                    g = e.get_reg
                    if tag == "dv": b = g(UC_MIPS_REG_A2)
                    else:
                        base = g(UC_MIPS_REG_SP) if e is V else r32(e, g(UC_MIPS_REG_SP) + 16)
                        b = r32(e, base + 16) | r32(e, base + 20)
                    if b == 0: DIV0[0] = True
                hook_all(e, fn, z)
            continue
        hook_all(e, fn, mk(e, tag))
# vendor instruction coverage
VA = V.symaddr["ae0_tune2"]; VEND = VA + 6140; SEEN = set()
def cov(uc, addr, size, ud): SEEN.add(addr)
V.uc.hook_add(UC_HOOK_CODE, cov, None, VA, VEND - 1)
ARGS = [("exp", 11), ("evl", 10), ("atl", 10), ("res", 3), ("reg", 3), ("stat", 5), ("wmq", 15), ("lut", 32), ("dfk", 3),
        ("step", 5), ("th", 4), ("tol", 4), ("pq", 1), ("pnodes", 1), ("sc", 3), ("evo", 10), ("ato", 10), ("fac", 10),
        ("itM", 1), ("agM", 1), ("dgM", 1), ("itm", 1), ("agm", 1), ("dgm", 1), ("rblk", 4)]
# stack word -> block (None: unused word, marker 0x5eed00<w>)
WORDS = {4: "atl", 5: "res", 6: "reg", 7: "stat", 8: "wmq", 9: "lut", 10: "dfk", 11: "step", 13: "th", 14: "tol",
         15: "pq", 17: "pnodes", 18: "sc", 19: "evo", 20: "ato", 21: "fac", 23: "itM", 24: "agM", 26: "dgM",
         27: "itm", 28: "agm", 30: "dgm", 40: "rblk"}
for e in (V, O):
    BLK[id(e)] = {k: (e.alloc(4 * n + 16, bytes(4 * n + 16), align=16), n) for k, n in ARGS}
    if e is O: BLK[id(e)]["_csp"] = (e.alloc(4 * 48, bytes(192), align=16), 48)
SV = ("ftw", "init_en", "init_strict")
def run(e, nm, c):
    B = BLK[id(e)]; ad = lambda k: e.addr(nm[k])
    lim = c["lim"]
    fill = dict(c, reg=[0xdead0000 + i for i in range(3)], evo=[0xdeee0000 + i for i in range(10)],
                ato=[0xdeef0000 + i for i in range(10)], pq=[c["q"]], pnodes=[c["nodes"]],
                itM=[lim[0]], agM=[lim[1]], dgM=[lim[2]], itm=[lim[3]], agm=[lim[4]], dgm=[lim[5]])
    for k, n in ARGS:
        W(e, B[k][0], fill[k] if isinstance(fill[k], list) else [fill[k]])
    for k in SV:
        W(e, ad(k), [c[k]])
    W(e, ad("flag"), c["flag"]); W(e, ad("ae_ev"), c["ae_ev"]); W(e, ad("ctrls"), c["ctrls"])
    if list(rd(e, B["fac"][0], 10)) != c["fac"] or list(rd(e, ad("ctrls"), 18)) != c["ctrls"]:
        sys.exit("oracle: input not written")          # read-back guard (lesson 2026-12-12)
    st = []
    for w in range(4, 47):
        if w in WORDS: st.append(B[WORDS[w]][0])
        elif w == 39: st.append(c["wmean"])
        elif 41 <= w <= 46: st.append(c[("tail_hi", "p2", "tail_lo", "p4", "roi1", "roi0")[w - 41]])
        else: st.append(0x5eed0000 + w)
    regs = (B["exp"][0], 0x5eed0001, B["evl"][0], 0x5eed0003)
    del LOG[id(e)][:]
    if e is V:
        r = e.call(nm["fn"], *regs, stack_args=tuple(st))
    else:
        W(e, B["_csp"][0] + 16, st); r = e.call(nm["fn"], *regs, stack_args=(B["_csp"][0],))
    out = [(r.stop,), (pname(e, r.v0), r.v1)]
    for k, n in ARGS:
        out.append(rd(e, B[k][0], n))
    for k in SV:
        out.append(rd(e, ad(k), 1))
    out += [rd(e, ad("flag"), 11), rd(e, ad("ae_ev"), 2), rd(e, ad("ctrls"), 18), tuple(x for x in LOG[id(e)] if x[0] in ("tg", "tn"))]
    FULL[id(e)] = tuple(LOG[id(e)])
    return out
NAMES = ["stop", "ret"] + [k for k, n in ARGS] + list(SV) + ["flag", "ae_ev", "ctrls", "log"]
def txt(x):     # canonical text without the stop field, also printed by tests/t23_ae0_tune2_host.c
    return "|".join(",".join(":".join(map(str, y)) if isinstance(y, tuple) else str(y) for y in f) for f in x[1:])
bad = 0; covk = {}; skipped = 0
fv = open(os.path.join(a.freeze, "t23_ae0_tune2_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(C.cases(a.n, a.seed)):
    DIV0[0] = False; CUR[0] = c
    rv = run(V, VS, c); ro = run(O, OS_, c)
    if DIV0[0]:
        skipped += 1; continue
    if n == a.dump: print(txt(rv)); print(txt(ro)); print(FULL[id(V)]); print(FULL[id(O)])
    stat = rv[NAMES.index("stat")]; ct = c["ctrls"]
    ks = ["s1=%d" % min(c["stat"][1], 3), "man=%d%d%d" % tuple(min(x, 2) for x in ct[15:18]), "sat" if stat[4] else "nosat",
          "mode=%d" % min(stat[3], 3), "dfk%d" % min(c["dfk"][0], 2), "evhi" if rv[NAMES.index("ae_ev")][1] else "evlo"]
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
print("oracle_t23_ae0_tune2: %d cases%s (%d with a helper division by zero not compared), %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (
      a.n, " (helpers native)" if a.native else "", skipped, bad, len(SEEN), len(allv),
      " ".join("%x-%x" % (s - VA + 0x457e0, t - VA + 0x457e0) for s, t in rng) or "-", " ".join("%s:%d" % kv for kv in sorted(covk.items()))))
sys.exit(1 if bad else 0)
