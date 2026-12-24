#!/usr/bin/env python3
"""oracle_t41_normal_fps_2145.py VENDOR_T41_KO OUR_T41_NOINL_O [--n 3000] [--seed 2145]

sensor_get_normal_fps (vendor tx-isp-t41.ko 0x12a30) against ours in Unicorn (openimp #2145): the Q8 of the packed
frame-rate word num << 16 | den at g_ispcore + 0x178 + ch * 0x60 (two divu, andi 0xffff).
State per case: the state block (channel index +12), g_ispcore (random core address, also with a non-zero low
byte), the fps word (fixed list: 25/1, 25/2, 30000/1001, 15/1, den 0, num 0, 0xffff/1, ... plus random words).
A zero divisor: Unicorn's divu has no fixed result, the XBurst2 gives lo 0 / hi num (#1501); the vendor side runs
with that result (hook on the two divu), so stock answers 0 there.
Compared: return value.  Coverage: every vendor instruction.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_V0

FN = "sensor_get_normal_fps"; M = 0xffffffff; KVA = 0x81000000; KSZ = 0x4000; ST = 0x3f00
FIXED = [0x00190001, 0x00190002, 0x753003e9, 0x000f0001, 0x00190000, 0x00000001, 0xffff0001, 0x00010003, 0x001e0007,
         0x00000000, 0xffffffff, 0x003c0001, 0x0019ffff]


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=10_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); self.va = e.symaddr[FN]
        self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
        if vendor:   # the two divu (0x12a54, 0x12a68): XBurst2 result for a zero divisor (lo 0, hi = dividend)
            for off in (0x24, 0x38):
                e.uc.hook_add(UC_HOOK_CODE, self.divu, None, self.va + off, self.va + off)
    def divu(self, uc, ad, sz, ud):
        from unicorn.mips_const import UC_MIPS_REG_HI, UC_MIPS_REG_LO, UC_MIPS_REG_PC
        ins = struct.unpack("<I", uc.mem_read(ad, 4))[0]; rs, rt = (ins >> 21) & 31, (ins >> 16) & 31
        x, y = self.reg(uc, rs), self.reg(uc, rt)
        if y == 0: uc.reg_write(UC_MIPS_REG_LO, 0); uc.reg_write(UC_MIPS_REG_HI, x)
        else: uc.reg_write(UC_MIPS_REG_LO, x // y); uc.reg_write(UC_MIPS_REG_HI, x % y)
        uc.reg_write(UC_MIPS_REG_PC, ad + 4)
    @staticmethod
    def reg(uc, r):
        from unicorn import mips_const as mc
        return uc.reg_read(getattr(mc, "UC_MIPS_REG_%d" % r))
    def run(self, c):
        e = self.e; e.write(KVA, c["mem"]); e.write(e.symaddr["g_ispcore"], struct.pack("<I", c["core"]))
        r = e.call(FN, KVA + ST)
        return r.stop, e.get_reg(UC_MIPS_REG_V0)


def gen(rnd):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); idx = ch([0, 0, 1, 2]); core = KVA + ch([0, 0x40, 0x10, 0x44, 0x8c])
    fps = ch(FIXED) if rnd.random() < 0.6 else rnd.getrandbits(32)
    off = core - KVA + 0x178 + idx * 0x60; mem[off:off + 4] = struct.pack("<I", fps)
    mem[ST + 12:ST + 16] = struct.pack("<I", idx)
    return {"mem": bytes(mem), "core": core, "fps": fps}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=2145); ap.add_argument("--show", type=int, default=4)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0
    for n in range(a.n):
        c = gen(rnd); rv, ro = V.run(c), O.run(c)
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if rv != ro:
            bad += 1
            if bad <= a.show: print("case %d: fps %#010x core %#x: vendor %s ours %s" % (n, c["fps"], c["core"], rv, ro))
    left = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_normal_fps_2145: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s" % (
        a.n, bad, len(V.seen), V.size // 4, " ".join("+%x" % x for x in left) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
