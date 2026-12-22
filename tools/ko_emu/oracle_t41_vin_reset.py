#!/usr/bin/env python3
"""oracle_t41_vin_reset.py STOCK_T41_KO OURS_O [--n 2000] [--seed 52]

openimp #539: T41 tx_isp_vin_reset(vin, arg), stock (tx-isp-t41.ko a7149dfe 0x627c) vs our compiled driver object,
in Unicorn with KSEG0 pointers.  Inputs: sensor index arg+4 (0..3), the sensor slot NULL / live, its ops core table
NULL / live, the reset op NULL / live returning 0, -515, an error or a random value.  Logged: isp_printf (level,
text, a2, a3), the reset op (a0, a1).  Compared: call log, return value ($v0), memory.  Every stock instruction
must run.  Exit 0 = all equal.  Nothing of the vendor module is stored here."""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0
M32 = 0xffffffff; FN = "tx_isp_vin_reset"; LOW, KS0 = 0x01000000, 0x81000000; OP = 0xf000

class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path); self.log = []; self.rv = 0
        e.uc.mem_map(LOW, 0x10000)
        A = lambda r: e.get_reg(r)
        def cstr(p):
            try: return e.read(p, 64).split(b"\0")[0]
            except Exception: return p
        def pf(): self.log.append(("printf", A(UC_MIPS_REG_A0), cstr(A(UC_MIPS_REG_A1)), A(UC_MIPS_REG_A2), A(UC_MIPS_REG_A3)))
        if "isp_printf" in e.stubs: e.hle["isp_printf"] = lambda emu: (pf(), 0)[1]
        else:
            def h(uc, addr, size, ud): pf(); uc.reg_write(UC_MIPS_REG_V0, 0); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
            e.uc.hook_add(UC_HOOK_CODE, h, begin=e.addr("isp_printf"), end=e.addr("isp_printf"))
        def op(uc, addr, size, ud):
            self.log.append(("reset", A(UC_MIPS_REG_A0), A(UC_MIPS_REG_A1)))
            uc.reg_write(UC_MIPS_REG_V0, self.rv & M32); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
        e.uc.hook_add(UC_HOOK_CODE, op, begin=KS0 + OP, end=KS0 + OP)
    def run(self, mem, args, rv):
        e = self.e; del self.log[:]; self.rv = rv; e.write(LOW, mem)
        r = e.call(FN, *args)
        return (("stop", r.stop) if r.stop else ("ret", r.v0 & M32)), e.read(LOW, 0x10000), list(self.log)

ap = argparse.ArgumentParser(); ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=52)
a = ap.parse_args(); rnd = random.Random(a.seed)
V, O = Side(a.stock), Side(a.ours)
cov = set(); lo = V.e.addr(FN)
hi = lo + [x for x in V.e.elf.get_section_by_name(".symtab").iter_symbols() if x.name == FN][0]["st_size"]
V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: cov.add(ad), begin=lo, end=hi - 1)
bad = 0
for k in range(a.n):
    mem = bytearray(rnd.getrandbits(8) for _ in range(0x10000))
    vin, arg, sd, ops, core = 0x100, 0x800, 0x1000, 0x1400, 0x1800
    idx = rnd.randrange(4)
    struct.pack_into("<I", mem, arg + 4, idx)
    struct.pack_into("<I", mem, vin + 4 + (idx + 70) * 4, rnd.choice((0, KS0 + sd, KS0 + sd, KS0 + sd)))
    struct.pack_into("<I", mem, sd + 252, KS0 + ops)
    struct.pack_into("<I", mem, ops, rnd.choice((0, KS0 + core, KS0 + core)))
    struct.pack_into("<I", mem, core + 8, rnd.choice((0, KS0 + OP, KS0 + OP)))
    rv = rnd.choice((0, -515, -515, -22, 1, rnd.getrandbits(32)))
    args = (KS0 + vin, KS0 + arg)
    v, o = V.run(bytes(mem), args, rv), O.run(bytes(mem), args, rv)
    if v != o:
        bad += 1
        if bad <= 3: print("case %d mismatch:\n vendor %s %s\n ours   %s %s" % (k, v[0], v[2], o[0], o[2]))
miss = [V.e.where(x) for x in range(lo, hi, 4) if x not in cov]
print("stock coverage %d/%d instructions%s" % ((hi - lo) // 4 - len(miss), (hi - lo) // 4, (" missing " + " ".join(miss[:8])) if miss else ""))
print("oracle_t41_vin_reset: %d cases, %d mismatches" % (a.n, bad + len(miss)))
sys.exit(1 if bad or miss else 0)
