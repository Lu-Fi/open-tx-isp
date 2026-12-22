#!/usr/bin/env python3
"""oracle_t41_init_clks_539x.py VENDOR_T41_KO OUR_T41_O [--n 600] [--seed 41] [--show K] [--mutate K]

The vendor isp_subdev_init_clks (tx-isp-t41.ko 0x132f8: a subdev gets its clocks by name and sets their rates) against ours
(tx_isp_t41_recovered.o built with the Kbuild flags plus -fno-inline) in Unicorn (openimp #539).
State per case: a subdev with its device (+4) and clock count (+0xf8, 0..5), a clock table of {name, rate} pairs
(rate 0xffff = leave it), and the answers of the kernel helpers: the allocation (a buffer or NULL), clk_get (a
clock or an error pointer) and clk_set_rate (0 or an error).  private_kmalloc, private_devm_clk_get,
private_clk_set_rate, private_devm_clk_put and private_kfree are trapped on both sides, logged with their arguments
and answered alike.
Known difference, handled by the harness: when clk_set_rate refuses a rate, the vendor releases the clocks before
that one and keeps the refused clock itself (stock 0x132f8, same release loop as for a failed clk_get); ours
releases that clock too
(beyond the vendor: no clock reference is left behind).  That one extra private_devm_clk_put is counted, not logged.
Compared: the return value, the ordered call log, and every byte of the data region (subdev, table, clock array)
after the call.  Not generated: a NULL subdev or a NULL table with a clock count (ours refuses them with -EINVAL,
the vendor dereferences them).
Coverage: all vendor instructions of the function must have run.
--mutate K (1..4): OUR side gets a changed input or helper answer; every mutant must show mismatches.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_V1

FN = "isp_subdev_init_clks"; KVA = 0x81000000; KSZ = 0x1000; M = 0xffffffff; SD, TAB, BUF = 0, 0x400, 0x800
HELP = ("private_kmalloc", "private_devm_clk_get", "private_clk_set_rate", "private_devm_clk_put", "private_kfree")


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []; self.vendor = vendor
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in HELP + ("isp_printf", "printk"):
            e.hle[n] = (lambda c: lambda e_: (self.trap(c), e_.get_reg(UC_MIPS_REG_V1)))(n)
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        self.extra = 0; self.va = e.symaddr[FN]; self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def trap(self, name):
        e = self.e; c = self.c; a0, a1 = e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1)
        if name in ("isp_printf", "printk"): return 0
        if name == "private_kmalloc": self.log.append((name, a0, a1)); return KVA + BUF if c["alloc"] else 0
        if name == "private_devm_clk_get": k = self.gets; self.gets += 1; self.log.append((name, a0, a1)); return c["get"][k % len(c["get"])]
        if name == "private_clk_set_rate":
            k = self.sets; self.sets += 1; self.log.append((name, a0, a1)); r = c["set"][k % len(c["set"])]; self.refused = a0 if r else None; return r
        if name == "private_devm_clk_put" and not self.vendor and a1 == self.refused: self.refused = None; self.extra += 1; return 0   # see the docstring
        self.log.append((name, a0, a1) if name == "private_devm_clk_put" else (name, a0)); return 0
    def run(self, c, mem=None, over=None):
        e = self.e; self.c = dict(c, **(over or {})); self.log = []; self.gets = self.sets = 0; self.refused = None; e.write(KVA, mem or c["mem"])
        r = e.call(FN, KVA + SD, KVA + TAB)
        return (r.stop, e.get_reg(UC_MIPS_REG_V0), tuple(self.log), e.read(KVA, KSZ))


def gen(rnd, n):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    w(SD + 4, 0x81700000); w(SD + 0xf8, ch([0, 1, 2, 3, 4, 5]))
    for i in range(5): w(TAB + 8 * i, 0x81600000 + 0x10 * i); w(TAB + 8 * i + 4, ch([0xffff, 0xffff, 24000000, 100000000, 0, rnd.getrandbits(32)]))
    clk = lambda k: 0x81800000 + 0x100 * k; err = ch([-2 & M, -517 & M, -4095 & M, 0xfffff000, 0])
    get = ch([[clk(0), clk(1), clk(2), clk(3), clk(4)]] * 4 + [[clk(0), err], [err], [clk(0), clk(1), clk(2), err]])
    st = ch([[0]] * 4 + [[-22 & M], [0, -22 & M], [0, 0, 5]])
    return {"mem": bytes(mem), "alloc": rnd.random() < 0.9, "get": get, "set": st}


def mutated(c, k):
    m = bytearray(c["mem"]); num = struct.unpack("<I", m[SD + 0xf8:SD + 0xfc])[0]
    if k == 1 and num: m[SD + 0xf8] = num - 1; return bytes(m), None                 # one clock fewer
    if k == 2 and num and c["alloc"]: return None, {"alloc": False}                  # the allocation fails
    if k == 3 and num and c["alloc"] and c["set"] == [0]: return None, {"set": [-22 & M]}   # a rate is refused
    if k == 4 and num and c["alloc"]: m[TAB + 4:TAB + 8] = struct.pack("<I", 0xffff if m[TAB + 4:TAB + 8] != b"\xff\xff\0\0" else 1000); return bytes(m), None
    return None


def delta(before, after):
    """The bytes a call changed: a mutant is judged by what the function did, not by its changed input."""
    return tuple((i, after[i]) for i in range(len(after)) if after[i] != before[i])


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; ran = 0
    for n in range(a.n):
        c = gen(rnd, n); mem = over = None
        if a.mutate:
            mu = mutated(c, a.mutate)
            if mu is None: continue
            mem, over = mu
        rv = V.run(c); ro = O.run(c, mem, over); ran += 1
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if a.mutate: rv = rv[:-1] + (delta(c["mem"], rv[-1]),); ro = ro[:-1] + (delta(mem or c["mem"], ro[-1]),)
        if rv != ro:
            bad += 1
            if bad <= a.show and not a.mutate:
                k = next((k for k in range(min(len(rv[2]), len(ro[2]))) if rv[2][k] != ro[2][k]), min(len(rv[2]), len(ro[2])))
                offs = sorted({i & ~3 for i in range(KSZ) if rv[3][i] != ro[3][i]})
                print("case %d alloc %s get %s set %s: stop %s return vendor %#x ours %#x; call %d of %d/%d: vendor %s ours %s; %d words differ%s" % (n, c["alloc"],
                      [hex(x) for x in c["get"]], [hex(x) for x in c["set"]], ro[0], rv[1], ro[1], k, len(rv[2]), len(ro[2]), rv[2][k:k + 1], ro[2][k:k + 1], len(offs),
                      (", first +%#x" % offs[0]) if offs else ""))
    if a.mutate:
        print("oracle_t41_init_clks_539x: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    miss = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_init_clks_539x: %d cases, %d mismatches; %d extra puts of a refused clock; vendor insns run %d/%d; never run: %s" % (a.n, bad, O.extra, len(V.seen), V.size // 4,
          " ".join("+%x" % x for x in miss[:24]) or "-"))
    sys.exit(1 if bad or miss else 0)


if __name__ == "__main__":
    main()
