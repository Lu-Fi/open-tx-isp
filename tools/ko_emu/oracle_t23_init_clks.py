#!/usr/bin/env python3
"""oracle_t23_init_clks.py VENDOR_T23_KO OUR_T23_O [--n 1500] [--seed 539]

openimp #539: the vendor isp_subdev_init_clks (tx-isp-t23.ko) against ours (OUR_T23_O = tx_isp_t23_core.o built by
check-soc.sh) in Unicorn.  The clock framework is modelled in Python on both sides (clk_get / clk_set_rate / clk_put,
kmalloc / kfree; the vendor's private_* wrappers and isp_printf are trapped at their entry).  One state: the clock
count (0..5), per clock the clk_get result (handle or error pointer), the rate (0xffff = keep) and the clk_set_rate
result, and a failing kmalloc.  Compared: v0, the call log, the clock array and the subdev word +0xbc.  Coverage:
share of the vendor instructions executed.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V1

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=1500); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
FN = "isp_subdev_init_clks"; M = 0xffffffff
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & M for w in ws])

class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=200_000)
        if FN not in e.symaddr: sys.exit("%s: no symbol %s" % (path, FN))
        self.log = []; self.case = None; self.k = 0
        self.sd = e.alloc(0x100); self.tab = e.alloc(8 * 8); self.buf = e.alloc(4 * 8 + 32)
        r = lambda v: (v & M, e.get_reg(UC_MIPS_REG_V1))        # trapped callees keep v1
        a0 = lambda: e.get_reg(UC_MIPS_REG_A0); a1 = lambda: e.get_reg(UC_MIPS_REG_A1)
        def get(_):
            self.log.append(("get", a0(), a1() - self.tab_names)); v = self.case["get"][self.k]; self.k += 1; return r(v)
        def setr(_):
            self.log.append(("set", a0(), a1())); return r(self.case["set"][self.k - 1])
        def put(_): self.log.append(("put", a0())); return r(0)
        def kmalloc(_): self.log.append(("kmalloc", a0())); return r(0 if self.case["nomem"] else self.buf)
        def kfree(_): self.log.append(("kfree", a0() - self.buf)); return r(0)
        for names, f in ((("private_clk_get", "clk_get"), get), (("private_clk_set_rate", "clk_set_rate"), setr),
                         (("private_clk_put", "clk_put"), put), (("private_kmalloc",), kmalloc),
                         (("private_kfree", "kfree"), kfree), (("isp_printf",), lambda _: r(0))):
            for n in names:
                e.hle[n] = f
                if n in e.symaddr: e.stubname[e.symaddr[n]] = n       # defined in the module: trap at its entry
        self.tab_names = e.alloc(64)
    def run(self, c):
        e = self.e; self.case = c; self.k = 0; self.log = []
        e.write(self.sd, P([0x51d00000 + k for k in range(64)])); e.write(self.sd + 4, P([0x1234]))
        e.write(self.sd + 0xc0, P([c["n"]])); e.write(self.buf, P([0xb0f00000 + k for k in range(16)]))
        e.write(self.tab, P(sum(([self.tab_names + 4 * k, c["rate"][k]] for k in range(8)), [])))
        r = e.call(FN, self.sd, self.tab)
        return (r.stop, r.v0, tuple(self.log), struct.unpack("<16I", e.read(self.buf, 64)),
                struct.unpack("<I", e.read(self.sd + 0xbc, 4))[0] - self.buf if not c["nomem"] and c["n"] else struct.unpack("<I", e.read(self.sd + 0xbc, 4))[0])

V = Side(a.vendor); O = Side(a.ours)
VA = V.e.symaddr[FN]; SIZE = 4 * 118; SEEN = set()
V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud: SEEN.add(addr), None, VA, VA + SIZE - 1)
rnd = random.Random(a.seed); bad = 0; cov = {}
for n in range(a.n):
    ch = rnd.choice
    c = {"n": ch([0, 1, 2, 2, 3, 4, 5]), "nomem": rnd.randrange(12) == 0,
         "get": [ch([0x100 + k] * 6 + [0xfffffffe, 0xfffff001, 0xfffffff4]) for k in range(8)],
         "rate": [ch([0xffff, 0xffff, 24000000, 100000000, 0, rnd.randrange(1 << 32)]) for _ in range(8)],
         "set": [ch([0, 0, 0, 0, -22, -5, 1, rnd.randrange(1 << 32)]) & M for _ in range(8)]}
    rv = V.run(c); ro = O.run(c)
    kinds = [x[0] for x in rv[2]]
    k = "nomem" if c["nomem"] and c["n"] else "zero" if c["n"] == 0 else "getfail" if rv[1] >= 0xfffff001 and "put" in kinds + ["put"] and any(g >= 0xfffff001 for g in c["get"][:c["n"]]) and rv[2][-1][0] == "kfree" and rv[2][-2][0] != "set" and not any(x[0] == "set" for x in rv[2][-2:]) else "fail" if rv[2] and rv[2][-1][0] == "kfree" else "ok"
    cov[k] = cov.get(k, 0) + 1
    if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
    if rv != ro:
        bad += 1
        if bad <= 4: print("case %d %s:\n  vendor v0=%x %s\n  ours   v0=%x %s stop=%s" % (n, {k_: c[k_] for k_ in ("n", "nomem")}, rv[1], rv[2][-3:], ro[1], ro[2][-3:], ro[0]))
miss = sorted(set(range(VA, VA + SIZE, 4)) - SEEN)
print("oracle_t23_init_clks: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (a.n, bad, len(SEEN), SIZE // 4,
      " ".join("+%x" % (x - VA) for x in miss[:10]) or "-", " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
