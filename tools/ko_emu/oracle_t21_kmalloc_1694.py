#!/usr/bin/env python3
"""oracle_t21_kmalloc_1694.py STOCK_KO OURS_O [--n 400] [--seed 1694]

openimp #1694: T21 private_kmalloc, stock (tx-isp-t21.ko 0x3c0) vs our compiled driver
object, in Unicorn.
__kmalloc answers NULL or a pointer; logged: __kmalloc (size, flags) and printk (format text, %s argument text,
size; ).  Ours ORs __GFP_ZERO (0x8000, kept: tuning getters copy bounce buffers to user space whole), so the stock __kmalloc flags are OR-ed with it before comparing.  Compared: call log and return value.  Exit 0 = all equal.  Nothing of the vendor module is stored here."""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2
M32 = 0xffffffff

class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path); self.log = []; self.ret = 0
        def cstr(p):
            try: return e.read(p, 64).split(b"\0")[0]
            except Exception: return p
        def km(emu):
            self.log.append(("__kmalloc", emu.get_reg(UC_MIPS_REG_A0), emu.get_reg(UC_MIPS_REG_A1))); return self.ret
        def pk(emu):
            self.log.append(("printk", cstr(emu.get_reg(UC_MIPS_REG_A0)), cstr(emu.get_reg(UC_MIPS_REG_A1)),
                             emu.get_reg(UC_MIPS_REG_A2))); return 0
        def vpk(emu):                    # our T40 printk wrapper (t40_printk) ends in vprintk(fmt, va_list)
            ap = emu.get_reg(UC_MIPS_REG_A1); s_, n_ = struct.unpack("<II", e.read(ap, 8))
            self.log.append(("printk", cstr(emu.get_reg(UC_MIPS_REG_A0)), cstr(s_), n_)); return 0
        if "__kmalloc" not in e.stubs or not ("printk" in e.stubs or "vprintk" in e.stubs):
            sys.exit("oracle_t21_kmalloc_1694: __kmalloc / printk are not imports of %s" % path)
        e.hle["__kmalloc"] = km
        for n, f in (("printk", pk), ("vprintk", vpk)):
            if n in e.stubs: e.hle[n] = f
    def run(self, size, flags, ret):
        del self.log[:]; self.ret = ret
        r = self.e.call("private_kmalloc", size, flags)
        return (("stop", r.stop) if r.stop else ("ret", r.v0 & M32)), list(self.log)

ap = argparse.ArgumentParser(); ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=1694)
a = ap.parse_args(); rnd = random.Random(a.seed)
V, O = Side(a.stock), Side(a.ours)
bad = fails = 0
for k in range(a.n):
    size = rnd.choice((0, 1, 162, 512, 1024, 0x10000, rnd.getrandbits(32)))
    flags = rnd.choice((0xd0, 0x20, 0x24000c0, rnd.getrandbits(32)))
    ret = rnd.choice((0, 0, 0x81234560, 0x10, rnd.getrandbits(32) | 0x80000000))
    fails += ret == 0
    v, o = V.run(size, flags, ret), O.run(size, flags, ret)
    v = (v[0], [(x[0], x[1], x[2] | 0x8000) if x[0] == "__kmalloc" else x for x in v[1]])
    if v != o:
        bad += 1
        if bad <= 3: print("case %d private_kmalloc(%#x, %#x) -> %#x mismatch:\n vendor %s\n ours   %s" % (k, size, flags, ret, v, o))
print("oracle_t21_kmalloc_1694: %d cases (%d allocation failures), %d mismatches" % (a.n, fails, bad))
sys.exit(1 if bad else 0)
