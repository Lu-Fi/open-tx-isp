#!/usr/bin/env python3
"""oracle_t41_subdev_init_539ab.py VENDOR_T41_KO OUR_T41_O [--n 800] [--seed 41] [--show K] [--mutate K]

The vendor tx_isp_subdev_init (tx-isp-t41.ko 0x163c8: module init, IRQ, the "isp-device" register windows, clocks
and the pad arrays of one ISP sub device) against ours (tx_isp_t41_recovered.o built with the Kbuild flags plus
-fno-inline) in Unicorn (openimp #539, #1744).
State per case: a platform device (name, device name, 0..3 memory resources named "isp-device" or not), a
descriptor (type 0..3, clock count, clock table, 0..8 pads of type 1 / 2 and sometimes 0 / 3), random bytes in the
sub device (pad counters +0x100 / +0x102 zero or small) and the answers of the helpers: tx_isp_module_init,
tx_isp_request_irq, private_platform_get_resource, private_request_mem_region, private_ioremap,
isp_subdev_init_clks, private_kmalloc (output pads).  All are trapped on both sides, logged with their arguments
and answered alike.
Compared when both sides return 0: the ordered call log and every byte of the data region.  Compared when the
vendor fails: the return value and the calls made before the cleanup.  NOT compared, ours on purpose (openimp
#1744): the cleanup after a failure (ours: private_kfree of the pad arrays + tx_isp_subdev_deinit; the vendor:
iounmap of the slot address, release of the last region only - a NULL read when none was claimed, for which the
vendor side gets a zero page at address 0 - free_irq, module deinit) and the prints.
Known differences, counted and not compared: a sub device with input pads and no output pad (the vendor tests the
OUTPUT array after allocating the input array, 0x168a8 bnez s4: -ENOMEM; ours builds the input pads).
Not generated: a failed allocation of the input array next to output pads (the vendor memsets NULL), more than
three resources (the vendor writes past the three slots, ours stops at three), a NULL resource name, a NULL pad
table with a pad count.
Coverage: the vendor instructions never run are listed; the cleanup-only ones are expected in that list.
--mutate K (1..8): OUR side gets a changed input or helper answer; every mutant must show mismatches.  A mutant
is judged by what the function did (return, calls, bytes it changed), not by its changed input.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0, UC_MIPS_REG_V1

FN = "tx_isp_subdev_init"; KVA = 0x81000000; KSZ = 0x1000; M = 0xffffffff
PDEV, DESC, PADS, RES, RNAME, CLM, SD, OUT, IN, STR = 0, 0x200, 0x240, 0x280, 0x300, 0x380, 0x400, 0x800, 0xb00, 0x600
OPS = 0x81c00000; CLKTAB = 0x81d00000; IOBASE = 0xb3000000
HELP = ("tx_isp_module_init", "tx_isp_request_irq", "private_platform_get_resource", "private_request_mem_region", "private_ioremap",
        "isp_subdev_init_clks", "private_kmalloc")
CLEAN = ("private_kfree", "tx_isp_subdev_deinit", "isp_subdev_release_clks", "private_iounmap", "private_release_mem_region", "tx_isp_free_irq",
         "tx_isp_module_deinit", "isp_printf", "printk")


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []; self.vendor = vendor
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        if vendor: e.uc.mem_map(0, 0x1000)                         # see the docstring: the vendor cleanup reads NULL + 4
        for n in HELP + CLEAN:
            e.hle[n] = (lambda c: lambda e_: (self.trap(c), e_.get_reg(UC_MIPS_REG_V1)))(n)
            for k, ad in e.symaddr.items():
                if k == n or k.startswith(n + "@"): e.stubname[ad] = n
        self.va = e.symaddr[FN]; self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def cstr(self, a):
        out = b""
        while a and len(out) < 32:
            ch = self.e.read(a + len(out), 1)
            if ch == b"\0": break
            out += ch
        return out
    def trap(self, name):
        e = self.e; c = self.c; a0, a1, a2 = e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1), e.get_reg(UC_MIPS_REG_A2)
        if name in CLEAN: return 0
        if name == "tx_isp_module_init": self.log.append((name, a0, a1)); return c["minit"]
        if name == "tx_isp_request_irq": self.log.append((name, a0, a1)); return c["irq"]
        if name == "private_platform_get_resource": self.log.append((name, a0, a1, a2)); return KVA + RES + 0x20 * a2 if a2 < 4 and c["res"][a2] else 0
        if name == "private_request_mem_region":
            k = self.claims; self.claims += 1; self.log.append((name, a0, a1, self.cstr(a2))); return KVA + CLM + 0x20 * k if c["claim"][k % len(c["claim"])] else 0
        if name == "private_ioremap": k = self.maps; self.maps += 1; self.log.append((name, a0, a1)); return IOBASE + 0x10000 * k if c["map"][k % len(c["map"])] else 0
        if name == "isp_subdev_init_clks": self.log.append((name, a0, a1)); return c["clks"]
        if name == "private_kmalloc":
            k = self.allocs; self.allocs += 1; self.log.append((name, a0, a1)); return (KVA + (OUT, IN)[k & 1]) if c["alloc"] else 0
    def run(self, c, mem=None, over=None):
        e = self.e; self.c = dict(c, **(over or {})); self.log = []; self.claims = self.maps = self.allocs = 0; m = mem or c["mem"]; e.write(KVA, m)
        r = e.call(FN, 0 if self.c["null"] == 1 else KVA + PDEV, 0 if self.c["null"] == 2 else KVA + SD, OPS)
        return (r.stop, e.get_reg(UC_MIPS_REG_V0) if r.stop is None else 0, tuple(self.log), e.read(KVA, KSZ)), m


def gen(rnd, n):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    s = lambda off, t: mem.__setitem__(slice(off, off + 16), t.ljust(16, b"\0"))
    s(STR, b"tx-isp-vic"); s(STR + 0x10, b"isp-w02"); s(STR + 0x20, b"init-name"); s(STR + 0x30, b"sd-name")
    w(PDEV, KVA + STR); w(PDEV + 0x18, KVA + STR + 0x10); w(PDEV + 0x3c, ch([0, 0, KVA + STR + 0x20])); w(PDEV + 0x5c, 0 if rnd.random() < 0.04 else KVA + DESC)
    nres = ch([0, 1, 1, 1, 2, 3]); w(PDEV + 0x178, nres); w(SD + 8, KVA + STR + 0x30)
    for i in range(4):
        st = 0x13300000 + 0x10000 * i; w(RES + 0x20 * i, st); w(RES + 0x20 * i + 4, st + ch([0xfff, 0xffff, 0x7f])); w(RES + 0x20 * i + 8, KVA + RNAME + 0x10 * i)
        s(RNAME + 0x10 * i, ch([b"isp-device"] * 5 + [b"isp-devic", b"isp-device2", b"", b"irq"]))
        cs = 0x13300000 + 0x10000 * i + 0x100; w(CLM + 0x20 * i, cs); w(CLM + 0x20 * i + 4, cs + 0xeff)
    mem[DESC] = ch([1] * 8 + [2, 2, 0, 3]); mem[DESC + 4] = rnd.randrange(0, 5); w(DESC + 8, CLKTAB); npad = ch([0, 1, 2, 2, 3, 4, 8]); mem[DESC + 12] = npad; w(DESC + 16, KVA + PADS)
    kinds = ch([[2], [1, 2], [1, 2], [1, 2], [1], [1, 2, 2, 1, 0, 3]])
    for i in range(8): mem[PADS + 2 * i] = ch(kinds)
    mem[SD + 0x100:SD + 0x104] = bytes(4) if rnd.random() < 0.8 else bytes([rnd.randrange(0, 3), 0, rnd.randrange(0, 3), 0])
    err = lambda: ch([-12 & M, -16 & M, -22 & M, 1, 0x80000000])
    return {"mem": bytes(mem), "minit": 0 if rnd.random() < 0.93 else err(), "irq": 0 if rnd.random() < 0.9 else err(), "res": [rnd.random() < 0.9 for _ in range(4)],
            "claim": ch([[1]] * 8 + [[0], [1, 0]]), "map": ch([[1]] * 8 + [[0], [1, 0]]), "clks": 0 if rnd.random() < 0.88 else err(), "alloc": rnd.random() < 0.93,
            "null": ch([1, 2]) if rnd.random() < 0.02 else 0}


def pads(c, mem=None):
    m = mem or c["mem"]; n = m[DESC + 12]; t = [m[PADS + 2 * i] for i in range(n)]; o0, i0 = struct.unpack("<HH", m[SD + 0x100:SD + 0x104])
    return o0 + sum(x == 2 for x in t), i0 + sum(x != 2 for x in t)


def mutated(c, k):
    m = bytearray(c["mem"]); desc = struct.unpack("<I", m[PDEV + 0x5c:PDEV + 0x60])[0]; nres = struct.unpack("<I", m[PDEV + 0x178:PDEV + 0x17c])[0]
    ok = c["minit"] == 0 and desc and c["irq"] == 0 and not c["null"]; full = ok and c["claim"] == [1] and c["map"] == [1]
    if k == 1 and c["minit"] == 0 and desc and not c["null"]: return None, {"minit": -12 & M}
    if k == 2 and ok: return None, {"irq": -16 & M}
    if k == 3 and ok and nres and c["res"][0] and m[RNAME:RNAME + 11] == b"isp-device\0": m[RNAME + 3] = ord("_"); return bytes(m), None   # the first window is not ours any more
    if k == 4 and full and m[DESC] in (1, 2) and c["clks"] == 0: return None, {"clks": -22 & M}
    if k == 5 and full and m[DESC] == 1 and c["clks"] == 0 and m[DESC + 12]: m[PADS] ^= 3; return bytes(m), None                      # pad 0 changes side
    if k == 6 and full and m[DESC] == 1 and c["clks"] == 0 and m[DESC + 12]: m[PADS + 1] ^= 0x55; return bytes(m), None               # pad 0 link type
    if k == 7 and full and m[DESC] == 1 and c["clks"] == 0 and c["alloc"] and pads(c)[0]: return None, {"alloc": False}
    if k == 8 and full and m[DESC] in (1, 2): m[DESC + 4] ^= 1; return bytes(m), None                                                # clock count
    return None


def delta(before, after):
    return tuple((i, after[i]) for i in range(len(after)) if after[i] != before[i])


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=800); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = known = ran = fails = 0
    for n in range(a.n):
        c = gen(rnd, n); mem = over = None
        if a.mutate:
            mu = mutated(c, a.mutate)
            if mu is None: continue
            mem, over = mu
        (rv, bv), (ro, bo) = V.run(c), O.run(c, mem, over); ran += 1
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if ro[0] is not None: bad += 1; print("case %d: ours stopped: %s" % (n, ro[0])) if bad <= a.show else None; continue
        m = mem or c["mem"]; oc, ic = pads(c, m)
        reached = (c if not over else dict(c, **over)); live = reached["minit"] == 0 and struct.unpack("<I", m[PDEV + 0x5c:PDEV + 0x60])[0] and reached["irq"] == 0
        if not a.mutate and rv[1] == (-12 & M) and ro[1] == 0 and m[DESC] == 1 and oc == 0 and ic and rv[2] == ro[2]: known += 1; continue
        if rv[1] == 0 and ro[1] == 0: kv, ko = (rv[2], delta(bv, rv[3])), (ro[2], delta(bo, ro[3]))
        else: kv, ko = (rv[1], rv[2]), (ro[1], ro[2]); fails += 1
        if not a.mutate and (rv[1] == 0) != (ro[1] == 0): kv, ko = ("ret", rv[1]), ("ret", ro[1])
        if a.mutate and (rv[1] == 0) != (ro[1] == 0): kv, ko = 0, 1
        if kv != ko:
            bad += 1
            if bad <= a.show and not a.mutate:
                k = next((k for k in range(min(len(rv[2]), len(ro[2]))) if rv[2][k] != ro[2][k]), min(len(rv[2]), len(ro[2])))
                offs = sorted({i & ~3 for i in range(KSZ) if rv[3][i] != ro[3][i]})
                print("case %d type %d pads %s out/in %d/%d: return vendor %#x ours %#x; call %d of %d/%d: vendor %s ours %s; %d words differ%s" % (
                      n, m[DESC], [m[PADS + 2 * i] for i in range(m[DESC + 12])], oc, ic, rv[1], ro[1], k, len(rv[2]), len(ro[2]), rv[2][k:k + 1], ro[2][k:k + 1], len(offs),
                      (": " + " ".join("+%#x" % x for x in offs[:6])) if offs else ""))
    if a.mutate:
        print("oracle_t41_subdev_init_539ab: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    miss = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_subdev_init_539ab: %d cases (%d failing), %d mismatches; %d input-only sub devices (known difference); vendor insns run %d/%d" % (
          a.n, fails, bad, known, len(V.seen), V.size // 4))
    if miss: print("never run: " + " ".join("+%x" % x for x in miss))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
