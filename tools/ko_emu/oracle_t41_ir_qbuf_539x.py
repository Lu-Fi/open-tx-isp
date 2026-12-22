#!/usr/bin/env python3
"""oracle_t41_ir_qbuf_539x.py VENDOR_T41_KO OUR_T41_O [--n 600] [--seed 41] [--show K] [--mutate K]

The vendor ispcore_frame_channel_ir_qbuf (tx-isp-t41.ko: a buffer of the IR frame channel is marked queued under
the channel lock and its address written to the MSCA IR FIFO) against ours (tx_isp_t41_recovered.o built with the
Kbuild flags plus -fno-inline) in Unicorn (openimp #539).
State per case: the pad argument {+0 owner -> +0x10c core, +0x20 channel}, each present, NULL or an error pointer,
and a buffer (state byte -0x1c, counter -0x18, address +8) or NULL / an error pointer.
__private_spin_lock_irqsave, private_spin_unlock_irqrestore and tisp_msca_addr_ir_fifo_write are trapped on both
sides and logged with their arguments (the lock address counts); isp_printf is trapped, not logged.
Compared: the return value, the ordered call log, and every byte of the data region after the call.
Not generated: a NULL / error-pointer pad argument, and 0xfffff000 as owner or buffer (the last address the
IS_ERR-style checks let through): both sides read through them and fault.  No run may fault: a fault inside a
MIPS delay slot leaves Unicorn in a state that falsifies the next call of the same emulator.
Coverage: all vendor instructions of the function must have run.
--mutate K (1..3): OUR side gets one changed input; every mutant must show mismatches.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_V1

FN = "ispcore_frame_channel_ir_qbuf"; KVA = 0x81000000; KSZ = 0x2000; M = 0xffffffff; PAD, OWN, CHAN, BUF = 0, 0x200, 0x800, 0x1800
LOGGED = ("__private_spin_lock_irqsave", "private_spin_unlock_irqrestore", "tisp_msca_addr_ir_fifo_write")


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in LOGGED + ("isp_printf", "printk"):
            e.hle[n] = (lambda c: lambda e_: (self.trap(c), e_.get_reg(UC_MIPS_REG_V1)))(n)
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        self.va = e.symaddr[FN]; self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def trap(self, name):
        e = self.e
        if name in LOGGED: self.log.append((name, e.get_reg(UC_MIPS_REG_A0)))
        if name == "__private_spin_lock_irqsave": e.write(e.get_reg(UC_MIPS_REG_A1), struct.pack("<I", 0x1f))
        return 0
    def run(self, c, mem=None, buf=None):
        e = self.e; self.log = []; e.write(KVA, mem or c["mem"])
        r = e.call(FN, KVA + PAD, c["buf"] if buf is None else buf)
        return (r.stop, e.get_reg(UC_MIPS_REG_V0), tuple(self.log), e.read(KVA, KSZ))


def gen(rnd, n):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    ptr = lambda good, edge=(): ch([good] * 6 + [0, -22 & M, 0xfffff001] + list(edge))
    w(PAD, ptr(KVA + OWN)); w(OWN + 0x10c, ptr(KVA + 0x400, (0xfffff000,))); w(PAD + 0x20, ptr(KVA + CHAN, (0xfffff000,)))
    return {"mem": bytes(mem), "buf": ptr(KVA + BUF)}


def mutated(c, k):
    m = bytearray(c["mem"])
    if k == 1: m[PAD + 0x20:PAD + 0x24] = struct.pack("<I", 0 if m[PAD + 0x20:PAD + 0x24] != bytes(4) else KVA + CHAN); return bytes(m), None   # channel there or not
    if k == 2: return None, 0 if c["buf"] else KVA + BUF                           # buffer there or not
    if k == 3: m[BUF + 8] ^= 0x5a; return bytes(m), None                           # another buffer address
    return None


def delta(before, after):
    """The bytes a call changed: a mutant is judged by what the function did, not by its changed input."""
    return tuple((i, after[i]) for i in range(len(after)) if after[i] != before[i])


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor); O = Side(a.ours); bad = 0
    for n in range(a.n):
        c = gen(rnd, n); mem = buf = None
        if a.mutate: mem, buf = mutated(c, a.mutate)
        rv = V.run(c); ro = O.run(c, mem, buf)
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if a.mutate: rv = rv[:-1] + (delta(c["mem"], rv[-1]),); ro = ro[:-1] + (delta(mem or c["mem"], ro[-1]),)
        if ro[0] is not None: sys.exit("oracle: our function stopped in case %d: %s" % (n, ro[0]))
        if rv != ro:
            bad += 1
            if bad <= a.show and not a.mutate:
                offs = sorted({i & ~3 for i in range(KSZ) if rv[3][i] != ro[3][i]})
                print("case %d buf %#x: stop %s return vendor %#x ours %#x; calls vendor %s ours %s; %d words differ%s" % (n, c["buf"], ro[0], rv[1], ro[1],
                      [(x[0][-12:], hex(x[1])) for x in rv[2]], [(x[0][-12:], hex(x[1])) for x in ro[2]], len(offs), (", first +%#x" % offs[0]) if offs else ""))
    if a.mutate:
        print("oracle_t41_ir_qbuf_539x: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, a.n, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    miss = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_ir_qbuf_539x: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s" % (a.n, bad, len(V.seen), V.size // 4,
          " ".join("+%x" % x for x in miss[:24]) or "-"))
    sys.exit(1 if bad or miss else 0)


if __name__ == "__main__":
    main()
