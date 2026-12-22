#!/usr/bin/env python3
"""oracle_t41_ct_update.py STOCK_T41_KO OURS_O [--n 2000] [--seed 11]

openimp #539: T41 tisp_ct_update(ch, a1, ct_lo, ct_hi) (event 11), stock (tx-isp-t41.ko a7149dfe 0x1de34) vs our
compiled driver object, in Unicorn.  Inputs: channel 0 / 1, random a1, CT words (zero half of the time),
force_triger 0 / 1 / other, the channel's TOP bypass word (bits 0x200 CCM, 0x2 LSC, 0x8000 BCSH, bit 16 CLM).
Logged: tisp_lsc_ct_update (a0, a2), tisp_bcsh_ct_update (a0, a2, a3); stock leaves a1 stale (ours pass 0), not
compared; the CCM / CLM calls go to our documented neutral stubs (inlined away), not compared.  Compared: call log, return
value.  Every stock instruction must run.  Exit 0 = all equal.  Nothing of the vendor module is stored here."""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0
M32 = 0xffffffff; FN = "tisp_ct_update"
LOGA = {"tisp_ccm_ct_update": (0, 1, 2), "tisp_lsc_ct_update": (0, 2), "tisp_bcsh_ct_update": (0, 2, 3), "tisp_clm_ct_update": (0, 2)}
REGS = (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)

class Side:
    def __init__(self, path, ours):
        self.e = e = KoEmu(path); self.log = []; self.rv = 0
        for n, idx in LOGA.items():
            def h(uc, addr, size, ud, n=n, idx=idx):
                self.log.append((n,) + tuple(e.get_reg(REGS[i]) for i in idx))
                uc.reg_write(UC_MIPS_REG_V0, self.rv); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
            if n in e.stubs: e.hle[n] = lambda emu, n=n, idx=idx: (self.log.append((n,) + tuple(emu.get_reg(REGS[i]) for i in idx)), self.rv)[1]
            else: e.uc.hook_add(UC_HOOK_CODE, h, begin=e.addr(n), end=e.addr(n))
        self.g = (e.addr("top_bypass_global"), e.addr("force_triger"))
    def run(self, args, byp, force, rv):
        e = self.e; del self.log[:]; self.rv = rv
        e.write(self.g[0], struct.pack("<II", *byp)); e.write(self.g[1], bytes([force]))
        r = e.call(FN, *args)
        # ours: tisp_ccm_ct_update / tisp_clm_ct_update are the documented neutral stubs (driver/t41: CCM / CLM
        # follow the CT elsewhere, t41_clm), GCC drops the calls: not compared
        return (("stop", r.stop) if r.stop else ("ret", r.v0 & M32)), [x for x in self.log if x[0] in ("tisp_lsc_ct_update", "tisp_bcsh_ct_update")]

ap = argparse.ArgumentParser(); ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=11)
a = ap.parse_args(); rnd = random.Random(a.seed)
V, O = Side(a.stock, False), Side(a.ours, True)
cov = set(); lo = V.e.addr(FN)
hi = lo + [x for x in V.e.elf.get_section_by_name(".symtab").iter_symbols() if x.name == FN][0]["st_size"]
V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: cov.add(ad), begin=lo, end=hi - 1)
bad = 0
for k in range(a.n):
    ct = rnd.choice(((0, 0), (0, 0), (rnd.getrandbits(13), 0), (0, rnd.getrandbits(32)), (rnd.getrandbits(32), rnd.getrandbits(32))))
    args = (rnd.randrange(2), rnd.getrandbits(32)) + ct
    byp = tuple(rnd.getrandbits(32) & rnd.choice((0, 0x18202, 0xffffffff, rnd.getrandbits(32))) for _ in range(2))
    rv = rnd.choice((0, 1, -1 & M32, 512))
    force = rnd.choice((0, 0, 1, 0x80))
    v, o = V.run(args, byp, force, rv), O.run(args, byp, force, rv)
    if v != o:
        bad += 1
        if bad <= 3: print("case %d args %s byp %s force %d mismatch:\n vendor %s\n ours   %s" % (k, tuple(hex(x) for x in args), tuple(hex(x) for x in byp), force, v, o))
miss = [V.e.where(x) for x in range(lo, hi, 4) if x not in cov]
print("stock coverage %d/%d instructions%s" % ((hi - lo) // 4 - len(miss), (hi - lo) // 4, (" missing " + " ".join(miss[:8])) if miss else ""))
print("oracle_t41_ct_update: %d cases, %d mismatches" % (a.n, bad + len(miss)))
sys.exit(1 if bad or miss else 0)
