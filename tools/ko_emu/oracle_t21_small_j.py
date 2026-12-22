#!/usr/bin/env python3
"""oracle_t21_small_j.py VENDOR_T21_KO OUR_T21_O [--n 400] [--seed 539] [--only a,b] [--verbose]

openimp #539 (translator tr-fableJ-1222): sixteen small vendor functions of tx-isp-t21.ko against our readable
OEM-layer rewrites (OUR_T21_O = tx_isp_t21_recovered.c built with the Kbuild flags plus the no-inline / no-IPA flags
of tests/t21_g_ctrl_oracle.sh) in Unicorn, same random state on both sides:
  tiziano_deflicker_expt_tune, tisp_set_brightness, tiziano_ae_s_max_isp_dgain, tisp_s_ae_min, jz_isp_lsc_inter_str,
  tisp_ae_manual_set, tisp_s_drc_strength, tisp_g_drc_strength, tisp_g_ae_zone, tisp_g_ae_hist, tisp_defog_process,
  tiziano_ae_compensation_set, tiziano_ae_s_ev_start, tisp_s_max_isp_dgain, tisp_s_max_again, tisp_s_ev_start.
Arguments: four register words and ten stack words (ours: the frame the lifted twin gets).  Each function's callee
is trapped and logged with its four register words and, where they are arguments, its first two stack words (vendor:
sp + 16; ours: the frame handed on) and returns a random word.  Equal must be: v0 (not for the three functions that return nothing in the
stock: tisp_set_brightness, tiziano_ae_s_ev_start, tisp_s_ev_start), the callee log, the globals each one writes
(ae_compensation, trig, force_trig, custom_eff[0..3], tisp_ae_ctrls, trig_cal, ae_ev_init_strict, ae_ev_init_en) and
the four argument slots of the caller's frame.  Ours-only t21_ae_comp_refresh is trapped and not logged.
Every vendor instruction of the sixteen functions must run.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, STACK_TOP
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP
from elftools.elf.elffile import ELFFile

ap = argparse.ArgumentParser(); ap.add_argument("a"); ap.add_argument("b")
ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--only", default=""); ap.add_argument("--verbose", action="store_true")
a = ap.parse_args()
U = lambda b: struct.unpack("<%dI" % (len(b) // 4), b)
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
# function: (callee or None, returns nothing)
CASES = {"tiziano_deflicker_expt_tune": ("tiziano_deflicker_expt", False), "tisp_set_brightness": ("tiziano_ae_compensation_set", True),
         "tiziano_ae_s_max_isp_dgain": ("tisp_math_exp2", False), "tisp_s_ae_min": ("tisp_ae_s_min", False),
         "jz_isp_lsc_inter_str": (None, False), "tisp_ae_manual_set": (None, False),
         "tisp_s_drc_strength": ("tisp_s_adr_str_internal", False), "tisp_g_drc_strength": ("tisp_g_adr_str_internal", False),
         "tisp_g_ae_zone": ("tisp_ae_get_y_zone", False), "tisp_g_ae_hist": ("tisp_ae_get_hist_custome", False),
         "tisp_defog_process": ("tiziano_defog_algorithm", False), "tiziano_ae_compensation_set": (None, False),
         "tiziano_ae_s_ev_start": (None, True), "tisp_s_max_isp_dgain": ("tiziano_ae_s_max_isp_dgain", False),
         "tisp_s_max_again": ("tiziano_ae_s_max_again", False), "tisp_s_ev_start": ("tiziano_ae_s_ev_start", True)}
# the callee's first two stack words are arguments here (built by the function, or the caller's on a jump); in the
# other wrappers they are words of the wrapper's own frame (stock: garbage and the saved ra) and not compared
STACKARGS = {"tiziano_deflicker_expt_tune", "tisp_s_max_isp_dgain", "tisp_s_max_again", "tisp_s_ev_start"}
GLOB = [("ae_compensation", 4), ("trig", 4), ("force_trig", 4), ("custom_eff", 4), ("tisp_ae_ctrls", 64), ("trig_cal", 4),
        ("ae_ev_init_strict", 4), ("ae_ev_init_en", 4), ("_deflick_lut", 0), ("_nodes_num", 0)]
only = [x for x in a.only.split(",") if x] or list(CASES)
LOG = []; W = {}; COV = set()
class Side:
    def __init__(self, path, ours):
        self.e = e = KoEmu(path); self.ours = ours; self.orig = dict(e.stubname); self.size = {}
        e.hle["t21_ae_comp_refresh"] = lambda e: 0
        self.sym = {}
        for g, _ in GLOB:
            n = g if g in e.symaddr else "oem_" + g
            if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, g))
            self.sym[g] = e.symaddr[n]
        with open(path, "rb") as f:
            for s in ELFFile(f).get_section_by_name(".symtab").iter_symbols(): self.size[s.name] = s["st_size"]
        if not ours:
            for fn in CASES: e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: COV.add(ad), begin=e.symaddr[fn], end=e.symaddr[fn] + self.size[fn] - 1)
    def name(self, n): return "L_" + n if self.ours else n
    def where(self, v):
        for g, _ in GLOB:
            if v == self.sym[g]: return g
        return v
    def trap(self, callee):
        e = self.e; e.stubname = dict(self.orig)
        if self.ours and "t21_ae_comp_refresh" in e.symaddr: e.stubname[e.symaddr["t21_ae_comp_refresh"]] = "t21_ae_comp_refresh"
        if callee is None: return
        def f(e):
            sp = e.get_reg(UC_MIPS_REG_SP)
            if self.ours: sp = U(e.read(sp + 16, 4))[0]
            st = tuple(self.where(x) for x in U(e.read(sp + 16, 8))) if W["fn"] in STACKARGS else ()
            LOG.append((callee,) + tuple(e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)) + st)
            return W["rets"].getrandbits(32) if W["rets"].random() < 0.5 else W["rets"].choice((0, 1, 0xffffffff, 0x80000000))
        e.stubname[e.symaddr[self.name(callee)]] = callee; e.hle[callee] = f
    def run(self, fn, seed):
        e = self.e; rr = random.Random(seed); callee, void = CASES[fn]; self.trap(callee)
        args = [rr.getrandbits(32) if rr.random() < 0.6 else rr.choice((0, 1, 0x7f, 0x80, 0xff, 0x100, 0xfff, 0x1000)) for _ in range(4)]
        stk = [rr.getrandbits(32) for _ in range(10)]
        for g, n in GLOB:
            if n: e.write(self.sym[g], bytes(rr.getrandbits(8) for _ in range(n)))
        W["rets"] = random.Random(seed ^ 0x5a5a); W["fn"] = fn; LOG[:] = []
        e.write(STACK_TOP - 0x2000, bytes([0xa5 if self.ours else 0x3c]) * 0x2000)
        if self.ours:
            e.heap_reset(); cs = e.alloc(16 + 40, b"\x3c" * 16 + P(stk)); r = e.call(self.name(fn), *args, stack_args=(cs,)); home = e.read(cs, 16)
        else:
            r = e.call(fn, *args, stack_args=stk); home = e.read(STACK_TOP - 0x1000, 16)
        return (r.stop, None if void else r.v0, list(LOG), tuple(e.read(self.sym[g], n) for g, n in GLOB if n), home)
A = Side(a.a, False); B = Side(a.b, True)
bad = 0; total = 0; rnd = random.Random(a.seed); per = {}
for fn in only:
    for k in range(a.n):
        seed = rnd.getrandbits(32); ra = A.run(fn, seed); rb = B.run(fn, seed); total += 1
        if ra[0] is not None or ra != rb:
            bad += 1; per[fn] = per.get(fn, 0) + 1
            if a.verbose or per[fn] <= 1:
                what = [n for n, x, y in zip(("stop", "v0", "calls", "globals", "home"), ra, rb) if x != y]
                print("%s case %d: differs in %s; stop %s/%s v0 %s/%s calls %s / %s" % (fn, k, what, ra[0], rb[0], ra[1], rb[1], str(ra[2])[:200], str(rb[2])[:200]))
tot = sum(A.size[fn] // 4 for fn in only); miss = [("%s+%#x" % (fn, x - A.e.symaddr[fn])) for fn in only for x in range(A.e.symaddr[fn], A.e.symaddr[fn] + A.size[fn], 4) if x not in COV]
if miss: print("vendor instructions not executed:", " ".join(miss[:40]))
print("oracle_t21_small_j: %d mismatches in %d cases (%d functions); vendor instructions executed %d/%d; per function: %s" % (
    bad, total, len(only), tot - len(miss), tot, " ".join("%s:%d" % kv for kv in sorted(per.items()))))
sys.exit(1 if bad or miss else 0)
