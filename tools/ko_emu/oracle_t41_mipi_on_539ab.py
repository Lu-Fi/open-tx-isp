#!/usr/bin/env python3
"""oracle_t41_mipi_on_539ab.py VENDOR_T41_KO OUR_T41_O [--n 800] [--seed 41] [--show K] [--mutate K]

The vendor mipi_phy_stream_on.constprop.3 (tx-isp-t41.ko 0x7634: CSI receiver and MIPI PHY start for bus types 1,
2 and 6) against our mipi_phy_stream_on_constprop_3 (tx_isp_t41_recovered.o built with the Kbuild flags plus
-fno-inline) in Unicorn (openimp #539, #1745).
State per case: a CSI device (state word of the channel, also negative and below 2; active count 0 or not; the
register windows of the receiver at +0xe8 and of the PHY at +0x190 with random content), the sensor attribute of
the channel (bus type 1 / 2 / 6 / other, lanes, clock, settle control) and the request {enable, vinum 0..2}.
private_mdelay, private_msleep, __private_spin_lock_irqsave, private_spin_unlock_irqrestore and isp_printf are
trapped on both sides; every trap logs its name, its first argument and a digest of both register windows and the
active count at that moment, so the order of the register writes around the delays and the lock is compared.
Compared: the return value, that log, and every byte of the data region after the call.
Ours on purpose, not generated: NULL / non-kernel pointers (ours returns -EINVAL, the vendor dereferences them), a
vinum above 2 (ours -EINVAL).  Our bring-up gate t41_defer_csi_start, if the build has it, is set to 0
(its default since #2684).  Our t41_note trace lines are not compared; of the prints the level is.
A NULL CSI device behind the argument is generated (-EINVAL on both sides).
Coverage: all vendor instructions but the return for an error-pointer argument (+0x10..+0x18: not generated).
--mutate K (1..8): OUR side gets a changed input; every mutant must show mismatches.  A mutant is judged by what
the function did (return, log, bytes it changed), not by its changed input.
"""
import argparse, hashlib, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_V0, UC_MIPS_REG_V1

VFN, OFN = "mipi_phy_stream_on.constprop.3", "mipi_phy_stream_on_constprop_3"; KVA = 0x81000000; KSZ = 0x3000; M = 0xffffffff
ARG, REQ, CSI, ATTR, CREG, PHY = 0, 0x200, 0x400, 0x800, 0x1000, 0x2000
HELP = ("private_mdelay", "private_msleep", "__private_spin_lock_irqsave", "private_spin_unlock_irqrestore", "isp_printf")
QUIET = ("t41_note", "printk")
NOTRUN = {0x10, 0x14, 0x18}


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []; self.vendor = vendor; self.fn = VFN if vendor else OFN
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in HELP + QUIET:
            e.hle[n] = (lambda c: lambda e_: (self.trap(c), e_.get_reg(UC_MIPS_REG_V1)))(n)
            for k, ad in e.symaddr.items():
                if k == n or k.startswith(n + "@"): e.stubname[ad] = n
        self.va = e.symaddr[self.fn]; self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == self.fn][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
        if "t41_defer_csi_start" in e.symaddr: e.write(e.symaddr["t41_defer_csi_start"], bytes(4))
    def trap(self, name):
        e = self.e
        if name in QUIET: return 0
        d = hashlib.md5(e.read(KVA + CREG, 0x200) + e.read(KVA + PHY, 0x1000) + e.read(KVA + CSI + 0x19c, 4)).hexdigest()[:12]
        self.log.append((name, e.get_reg(UC_MIPS_REG_A0), d)); return 0
    def run(self, c, mem=None):
        e = self.e; self.log = []; m = mem or c["mem"]; e.write(KVA, m)
        r = e.call(self.fn, KVA + ARG, KVA + REQ)
        return (r.stop, e.get_reg(UC_MIPS_REG_V0) if r.stop is None else 0, tuple(self.log), e.read(KVA, KSZ)), m


def gen(rnd, n):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    w(ARG + 0x10c, 0 if rnd.random() < 0.02 else KVA + CSI); vinum = rnd.randrange(3); w(REQ, ch([1, 1, 1, 1, 0, 2, M])); w(REQ + 4, vinum)
    w(CSI + 0xe8, KVA + CREG); w(CSI + 0x190, KVA + PHY); w(CSI + 0x19c, ch([0, 0, 0, 1, 2, M]))
    for v in range(3):
        w(CSI + (v + 0x5c) * 4 + 4, ch([2, 2, 3, 4, 4, 1, 0, M, 0x80000002, 0x7fffffff])); w(CSI + v * 0x60 + 0x148, KVA + ATTR + 0x80 * v); a = ATTR + 0x80 * v
        w(a + 0x14, ch([1, 1, 1, 1, 2, 2, 6, 6, 0, 3, 5])); mem[a + 0x29] = ch([1, 2, 2, 4, 0, 255])
        w(a + 0x1c, ch([0, 400, 800, 1500, 2000, 4380, 4381, 9000, 0xffffffff, rnd.getrandbits(32), rnd.getrandbits(16)])); w(a + 0x40, ch([0, 0, 0, 1, 7]))
    return {"mem": bytes(mem), "vinum": vinum}


def mutated(c, k):
    m = bytearray(c["mem"]); u = lambda off: struct.unpack("<I", m[off:off + 4])[0]; w = lambda off, v: m.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    v = c["vinum"]; a = ATTR + 0x80 * v; st = u(CSI + (v + 0x5c) * 4 + 4); on = u(ARG + 0x10c) != 0 and u(REQ) != 0 and 2 <= st < 0x80000000; dbus = u(a + 0x14)
    if k == 1 and on and dbus == 1: w(a + 0x14, 2); return bytes(m)
    if k == 2 and on and dbus in (1, 2) and u(CSI + 0x19c) == 0: w(CSI + 0x19c, 1); return bytes(m)
    if k == 3 and on and dbus == 1 and u(CSI + 0x19c) == 0: m[a + 0x29] = (m[a + 0x29] + 1) & 255; return bytes(m)
    if k == 4 and on and dbus == 1 and u(a + 0x40) == 0: w(a + 0x1c, u(a + 0x1c) ^ 0x800); return bytes(m)
    if k == 5 and on and dbus == 1: w(a + 0x40, 0 if u(a + 0x40) else 1); return bytes(m)
    if k == 6 and on and dbus in (1, 2, 6): w(REQ, 0); return bytes(m)
    if k == 7 and on and dbus in (1, 2, 6): w(CSI + (v + 0x5c) * 4 + 4, 1); return bytes(m)
    if k == 8 and on and dbus == 6: w(a + 0x14, 1); return bytes(m)
    return None


def delta(before, after):
    return tuple((i, after[i]) for i in range(len(after)) if after[i] != before[i])


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=800); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = ran = 0
    for n in range(a.n):
        c = gen(rnd, n); mem = None
        if a.mutate:
            mem = mutated(c, a.mutate)
            if mem is None: continue
        (rv, bv), (ro, bo) = V.run(c), O.run(c, mem); ran += 1
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if a.mutate: rv = rv[:-1] + (delta(bv, rv[-1]),); ro = ro[:-1] + (delta(bo, ro[-1]),)
        if rv != ro:
            bad += 1
            if bad <= a.show and not a.mutate:
                m = c["mem"]; v = c["vinum"]; u = lambda off: struct.unpack("<I", m[off:off + 4])[0]
                k = next((k for k in range(min(len(rv[2]), len(ro[2]))) if rv[2][k] != ro[2][k]), min(len(rv[2]), len(ro[2])))
                offs = sorted({i & ~3 for i in range(KSZ) if rv[3][i] != ro[3][i]})
                print("case %d enable %#x state %#x dbus %d count %#x: stop %s return vendor %#x ours %#x; trap %d of %d/%d: vendor %s ours %s; %d words differ%s" % (
                      n, u(REQ), u(CSI + (v + 0x5c) * 4 + 4), u(ATTR + 0x80 * v + 0x14), u(CSI + 0x19c), ro[0], rv[1], ro[1], k, len(rv[2]), len(ro[2]),
                      rv[2][k:k + 1], ro[2][k:k + 1], len(offs), (": " + " ".join("+%#x" % x for x in offs[:6])) if offs else ""))
    if a.mutate:
        print("oracle_t41_mipi_on_539ab: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    miss = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen); miss = [x for x in miss if x not in NOTRUN]
    print("oracle_t41_mipi_on_539ab: %d cases, %d mismatches; vendor insns run %d/%d; never run beyond the error-pointer returns: %s" % (a.n, bad, len(V.seen), V.size // 4,
          " ".join("+%x" % x for x in miss[:24]) or "-"))
    sys.exit(1 if bad or miss else 0)


if __name__ == "__main__":
    main()
