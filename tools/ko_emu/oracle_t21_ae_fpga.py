#!/usr/bin/env python3
"""oracle_t21_ae_fpga.py VENDOR_T21_KO OUR_T21_O [--n 2000] [--seed 539] [--zero] [--native] [--freeze DIR] [--dump K]

openimp #539 (de-lift by rewrite, worker Z2): the vendor ae_weight_mean2 (tx-isp-t21.ko 0x2a164) and Tiziano_ae_fpga
(0x2baf0; its AE statistics block, the ae_tune2 block and three pointers in a0..a3 / o32 stack words) against our
rewritten L_ae_weight_mean2 / L_Tiziano_ae_fpga (OUR_T21_O = tx_isp_t21_recovered.o built by check-soc.sh; the same
stack words behind the OEM-layer csp) in Unicorn on the same random state.  Per case ae_weight_mean2 runs directly
and inside Tiziano_ae_fpga.  fix_point_mult2_32 / fix_point_div_32 run natively (ours: the lifted helpers);
AePweightCalculate is trapped with pw_model() (logged) unless --native (then both run their real code: the vendor
function and our lift); ae_tune2 is trapped (all 26 argument words logged, the result pointer by its two words, the
parameter pointer by name; returns a model value).  Spin lock / irq helpers are HLE.  Compared: return values,
y_zone, y_zone_last, the five result words of ae_weight_mean2 and the call logs.  --freeze DIR writes
DIR/t21_ae_fpga_vendor.crc (crc32 of txt() per vendor result).  Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_PC, UC_MIPS_REG_RA
from t21_ae_fpga_cases import cases as gen_cases, pw_model, NZ

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--zero", action="store_true"); ap.add_argument("--native", action="store_true")
ap.add_argument("--freeze", default=None); ap.add_argument("--dump", type=int, default=-1)
a = ap.parse_args()
Z = lambda e: 0
V = KoEmu(a.vendor, max_insns=5_000_000, hle={"__private_spin_lock_irqsave": Z, "private_spin_unlock_irqrestore": Z, "arch_local_irq_save": Z, "arch_local_irq_restore": Z, "preempt_schedule": Z})
O = KoEmu(a.ours, max_insns=5_000_000, hle={"arch_local_irq_save": Z, "arch_local_irq_restore": Z, "preempt_schedule": Z})
for e in (V, O): e.gp = e.alloc(8192, bytes(8192), align=8192)     # kernel $28 = thread_info (preempt_count of the spin lock)
VN = dict(yz="y_zone", yzl="y_zone_last", wm="ae_weight_mean2", fpga="Tiziano_ae_fpga", pw="AePweightCalculate", tune="ae_tune2")
ON = dict(yz="y_zone", yzl="y_zone_last", wm="L_ae_weight_mean2", fpga="L_Tiziano_ae_fpga", pw="L_AePweightCalculate", tune="L_ae_tune2")
for e, nm in ((V, VN), (O, ON)):
    for k in nm.values():
        if k not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, k))
def r32(e, ad): return struct.unpack("<I", e.read(ad, 4))[0]
def W(e, ad, ws): e.write(ad, struct.pack("<%dI" % len(ws), *[x & 0xffffffff for x in ws]))
def rd(e, ad, n): return tuple(struct.unpack("<%dI" % n, e.read(ad, 4 * n)))
LOG = {id(V): [], id(O): []}; PB = {}
def mk(e, tag):
    def hook(uc, addr, size, ud):
        g = e.get_reg; a0, a1, a2, a3, sp = g(UC_MIPS_REG_A0), g(UC_MIPS_REG_A1), g(UC_MIPS_REG_A2), g(UC_MIPS_REG_A3), g(UC_MIPS_REG_SP)
        base = sp if e is V else r32(e, sp + 16)
        if tag == "pw":
            s16, s20 = r32(e, base + 16), r32(e, base + 20)
            LOG[id(e)].append(("pw", a0, a1, a2, a3, s16, s20)); v0 = pw_model(a0, a1, a2, a3, s16, s20)
        else:
            st = [r32(e, base + 4 * k) for k in range(4, 26)]
            st[14] = "%d:%d" % rd(e, st[14], 2)                  # arg 18: ae_weight_mean2 hi / lo share
            st[21] = "P" if st[21] == PB[id(e)] else st[21]     # arg 25: the parameter block
            LOG[id(e)].append(("tune", a0, a1, a2, a3) + tuple(st)); v0 = (a0 ^ a3 ^ r32(e, base + 16 + 4 * 13)) & 0xffff
        e.set_reg(UC_MIPS_REG_V0, v0); e.set_reg(UC_MIPS_REG_V1, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return hook
for e, nm in ((V, VN), (O, ON)):
    for tag in (("tune",) if a.native else ("pw", "tune")):
        ad = e.addr(nm[tag]); e.uc.hook_add(UC_HOOK_CODE, mk(e, tag), None, ad, ad)
def nop(e):     # the vendor module carries its own spin-lock wrappers: no lock state in the emulator
    def hook(uc, addr, size, ud): e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return hook
for fn in ("__private_spin_lock_irqsave", "private_spin_unlock_irqrestore"):
    if fn in V.symaddr: V.uc.hook_add(UC_HOOK_CODE, nop(V), None, V.addr(fn), V.addr(fn))
BUF = {id(e): {k: e.alloc(4 * n) for k, n in (("lo", NZ), ("mid", NZ), ("hi", NZ), ("clo", NZ), ("chi", NZ), ("zw", NZ),
           ("r0w", NZ), ("r1w", NZ), ("geom", 36), ("pwa", 12), ("pwm", 4), ("q", 1), ("P", 11), ("mode", 4), ("hist", 256),
           ("res", 8), ("csp", 160))} for e in (V, O)}
def run(e, nm, c):
    B = BUF[id(e)]; ad = lambda k: e.addr(nm[k]); PB[id(e)] = B["P"]
    for k in ("lo", "mid", "hi", "clo", "chi", "zw", "r0w", "r1w", "geom", "P", "hist"): W(e, B[k], c[k])
    W(e, B["pwa"], [0] * 9 + [c["pw9"], 0, 0]); W(e, B["pwm"], [0, c["pwm1"], 0, 0]); W(e, B["q"], [c["q"]])
    W(e, B["mode"], [0, 0, 0, c["mode3"]])
    for k in ("lo", "zw", "geom", "P", "hist"):      # read-back guard (lesson 2026-12-12: a lost write)
        if list(rd(e, B[k], len(c[k]))) != [x & 0xffffffff for x in c[k]]: sys.exit("oracle: input %s not written" % k)
    blk = [B["lo"], B["mid"], B["hi"], 0, B["clo"], B["chi"], B["geom"], B["zw"], B["pwa"], B["pwm"], B["r0w"], B["r1w"],
           c["a12"], c["a13"], B["q"]]
    res = B["res"]; outp = [res, res + 4, res + 12, res + 16, res + 20]     # wmean, ratio[2], mean_sum, roi1, roi0
    out = []
    # 1) ae_weight_mean2 directly
    W(e, ad("yz"), c["yz0"]); W(e, ad("yzl"), c["yzl0"]); W(e, res, [0, 0, 0, c["msum0"], 0, 0]); del LOG[id(e)][:]
    stk = blk[4:] + [c["w_lo"], c["w_hi"]] + outp
    if e is V: r = e.call(nm["wm"], *blk[:4], stack_args=stk)
    else: W(e, B["csp"], [0, 0, 0, 0] + stk); r = e.call(nm["wm"], *blk[:4], stack_args=(B["csp"],))
    out += [(r.stop,), (r.v0,), rd(e, ad("yz"), NZ), rd(e, ad("yzl"), NZ), rd(e, res, 6), tuple(LOG[id(e)])]
    # 2) Tiziano_ae_fpga
    W(e, ad("yz"), c["yz0"]); W(e, ad("yzl"), c["yzl0"]); del LOG[id(e)][:]
    stk = blk[4:] + c["tune"] + [B["mode"], B["hist"], B["P"]]
    if e is V: r = e.call(nm["fpga"], *blk[:4], stack_args=stk)
    else: W(e, B["csp"], [0, 0, 0, 0] + stk); r = e.call(nm["fpga"], *blk[:4], stack_args=(B["csp"],))
    out += [(r.stop,), (r.v0,), rd(e, ad("yz"), NZ), rd(e, ad("yzl"), NZ), tuple(LOG[id(e)])]
    return out
NAMES = "stop1 ret1 yz1 yzl1 res1 log1 stop2 ret2 yz2 yzl2 log2".split()
def txt(x):     # canonical text without the stop fields, also printed by tests/t21_ae_fpga_host.c
    return "|".join(",".join(":".join(map(str, y)) if isinstance(y, tuple) else str(y) for y in f) for i, f in enumerate(x) if i not in (0, 6))
bad = 0; cov = {}
fv = open(os.path.join(a.freeze, "t21_ae_fpga_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed, a.zero)):
    rv = run(V, VN, c); ro = run(O, ON, c)
    if n == a.dump: print(txt(rv)); print(txt(ro))
    ks = ["P0=%d" % min(c["P"][0], 2), "pw" if any(x[0] == "pw" for x in rv[5]) else "nopw", "mode%d" % min(c["mode3"], 3)]
    if c["P"][0] == 1: ks.append("split<255" if c["geom"][35] < 255 else "split>=255")
    for x in ks: cov[x] = cov.get(x, 0) + 1
    if rv[0][0] is not None or ro[0][0] is not None or rv[6][0] is not None or ro[6][0] is not None:
        bad += 1
        if bad <= 5: print("case %d: emulation stopped: vendor %s %s ours %s %s" % (n, rv[0], rv[6], ro[0], ro[6]))
    elif rv != ro:
        bad += 1
        if bad <= 5:
            d = [NAMES[i] for i in range(len(rv)) if rv[i] != ro[i]]; i = NAMES.index(d[0])
            print("case %d (%s): differ %s; first: vendor %s / ours %s" % (n, "/".join(ks), d, str(rv[i])[:300], str(ro[i])[:300]))
    if fv: fv.write("%08x\n" % zlib.crc32(txt(rv).encode()))
print("oracle_t21_ae_fpga: %d cases%s%s, %d mismatches; coverage %s" % (a.n, " (zero divisors)" if a.zero else "",
      " (AePweightCalculate native)" if a.native else "", bad, " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
