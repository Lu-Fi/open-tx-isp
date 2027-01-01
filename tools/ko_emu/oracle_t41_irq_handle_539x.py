#!/usr/bin/env python3
"""oracle_t41_irq_handle_539x.py VENDOR_T41_KO OUR_T41_O [--n 600] [--seed 41] [--show K] [--mutate K]

The vendor isp_irq_handle and isp_irq_thread_handle (tx-isp-t41.ko 0xd600 / 0xd6dc: the module interrupt handed to
the owner subdev and its 16 child widgets) against ours (tx_isp_t41_recovered.o built with the Kbuild flags plus
-fno-inline) in Unicorn (openimp #539).
State per case: the interrupt info inside the owner subdev (+0x84), the owner's and the children's ops tables with
missing levels (no core ops, no handler), an interrupt number, and the handlers' answers (0, 1, 2 = wake the
thread, others).  The handlers are trapped on both sides, logged with their arguments and answered alike.
Compared: the return value, the ordered call log, and every byte of the data region after the call.
Not generated (ours has guards the vendor does not have): pointers outside kernel memory, a NULL ops table (the
vendor dereferences it).  Ours writes notes for its first 16 calls (not logged).
Beyond vendor (openimp #2747, docs/BEYOND_VENDOR.md): no handler reported a source (every answer 0, or none called):
stock says 1 (handled), ours must say 0 (not ours).  Only isp_irq_handle, only the return value; counted.
Coverage: all vendor instructions of both functions must have run.
--mutate K (1..4): OUR side gets a changed input or handler answer; every mutant must show mismatches.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0, UC_MIPS_REG_V1

FNS = ("isp_irq_handle", "isp_irq_thread_handle"); KVA = 0x81000000; KSZ = 0x3000; CBVA = 0x82000000; M = 0xffffffff
OWN, CHILD = 0, 0x1000


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); e.uc.mem_map(CBVA & 0x1fffffff, 0x1000)
        for k in range(34):
            e.stubname[CBVA + 0x10 * k] = "cb%d" % k; e.hle["cb%d" % k] = (lambda i: lambda e_: (self.trap(i), e_.get_reg(UC_MIPS_REG_V1)))(k)
        for n in ("printk", "t41_note", "isp_printf"):
            e.hle[n] = lambda e_: (0, e_.get_reg(UC_MIPS_REG_V1))
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        self.va = {}; self.size = {}; self.seen = set()
        for s in e.elf.get_section_by_name(".symtab").iter_symbols():
            if s.name in FNS: self.va[s.name] = e.symaddr[s.name]; self.size[s.name] = s["st_size"]
        for fn in FNS: e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va[fn], self.va[fn] + self.size[fn] - 1)
    def trap(self, i):
        e = self.e; k = len(self.log)
        self.log.append((i, e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1), e.get_reg(UC_MIPS_REG_A2) if self.c["fn"] == FNS[0] else 0))
        r = self.c["rets"]; self.ans.append(r[k % len(r)] & M); return r[k % len(r)]
    def run(self, c, mem=None, rets=None):
        e = self.e; self.c = dict(c, rets=rets or c["rets"]); self.log = []; self.ans = []
        e.write(KVA, mem or c["mem"])
        r = e.call(c["fn"], c["irq"], KVA + OWN + 0x84)
        return (r.stop, e.get_reg(UC_MIPS_REG_V0), tuple(self.log), e.read(KVA, KSZ))


def gen(rnd, n):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    def sub(base, idx):
        kind = ch([0, 0, 0, 0, 1, 2]); w(base + 0xfc, KVA + base + 0x200); w(base + 0x200, 0 if kind == 1 else KVA + base + 0x240)
        w(base + 0x240 + 0x24, 0 if kind == 2 else CBVA + 0x10 * idx); w(base + 0x240 + 0x28, 0 if kind == 2 else CBVA + 0x10 * (17 + idx))
    sub(OWN, 0)
    for k in range(16):
        c0 = CHILD + k * 0x200 if k < 8 else CHILD + 0x1000 + (k - 8) * 0x200
        present = rnd.random() < 0.5; w(OWN + 0x3c + 4 * k, KVA + c0 if present else 0)
        w(c0 + 0xfc, KVA + c0 + 0x100); kind = ch([0, 0, 0, 1, 2]); w(c0 + 0x100, 0 if kind == 1 else KVA + c0 + 0x140)
        w(c0 + 0x140 + 0x24, 0 if kind == 2 else CBVA + 0x10 * (k + 1)); w(c0 + 0x140 + 0x28, 0 if kind == 2 else CBVA + 0x10 * (18 + k))
    rets = ch([[0], [1], [2], [1, 2, 1], [1, 1, 1, 2], [2, 1], [0, 3, 2], [rnd.getrandbits(32)], [1, 0xffffffff]])
    return {"fn": FNS[n & 1], "irq": ch([37, 38, 0, rnd.getrandbits(32)]), "mem": bytes(mem), "rets": rets}


def mutated(c, k):
    m = bytearray(c["mem"]); r = c["rets"]; rd = lambda off: struct.unpack("<I", m[off:off + 4])[0]
    wr = lambda off, v: m.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    if k == 1 and rd(OWN + 0x200): wr(OWN + 0x200, 0)                               # the owner loses its core ops
    elif k == 2 and c["fn"] == FNS[0] and r == [1]: r = [2]                         # a handler asks for the thread
    elif k == 3 and rd(OWN + 0x3c + 4 * 15): wr(OWN + 0x3c + 4 * 15, 0)             # the last child slot is emptied
    elif k == 4 and rd(OWN + 0x3c): wr(OWN + 0x3c, 0)                               # the first child slot is emptied
    else: return None
    return bytes(m), r


def delta(before, after):
    """The bytes a call changed: a mutant is judged by what the function did, not by its changed input."""
    return tuple((i, after[i]) for i in range(len(after)) if after[i] != before[i])


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; ran = 0; nosrc = 0
    for n in range(a.n):
        c = gen(rnd, n); mem = rets = None
        if a.mutate:
            mu = mutated(c, a.mutate)
            if mu is None: continue
            mem, rets = mu
        rv = V.run(c); ro = O.run(c, mem, rets); ran += 1
        if a.mutate: rv = rv[:-1] + (delta(c["mem"], rv[-1]),); ro = ro[:-1] + (delta(mem or c["mem"], ro[-1]),)
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if c["fn"] == FNS[0] and not any(V.ans) and rv[1] == 1:
            nosrc += 1; rv = (rv[0], 0) + rv[2:]                                          # no source: IRQ_NONE on purpose
        if rv != ro:
            bad += 1
            if bad <= a.show and not a.mutate:
                print("case %d %s rets %s: stop %s return vendor %#x ours %#x, calls %d/%d, memory %s" % (n, c["fn"], [hex(x) for x in c["rets"]], ro[0], rv[1], ro[1],
                      len(rv[2]), len(ro[2]), "equal" if rv[3] == ro[3] else "differs"))
    if a.mutate:
        print("oracle_t41_irq_handle_539x: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    tot = sum(V.size[f] // 4 for f in FNS); left = []
    for f in FNS:
        for x in range(V.va[f], V.va[f] + V.size[f], 4):
            if x not in V.seen: left.append("%s+%x" % (f, x - V.va[f]))
    print("oracle_t41_irq_handle_539x: %d cases, %d mismatches; without a source (ours 0, stock 1) %d; vendor insns run %d/%d; never run: %s" % (a.n, bad, nosrc, len(V.seen), tot,
          " ".join(left[:24]) or "-"))
    sys.exit(1 if bad or left or not nosrc else 0)


if __name__ == "__main__":
    main()
