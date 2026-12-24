#!/usr/bin/env python3
"""model_t41_ratio_base_2157.py OUR_T41_NOINL_O [--n 300] [--seed 2157]

Own-model check (openimp #2157) on our object in Unicorn: the DPC ratio base must follow the parameter set.
Stock tisp_s_dpc_ratio (0x4ed58) scales on every call from the pristine bank of the current mode; ours snapshots
the live block once (t41_dpc_base) and must drop it with t41_param_bases_invalidate (called where the parameter set
is (re)loaded or switched: tisp_init, tisp_core_switch_bin, the day/night bank worker, SwitchBin, tisp_deinit).
Per case: bank A, t41_dpc_ratio_apply(r1) (r1 != 128), the live block replaced by a pristine bank B (the switch),
t41_param_bases_invalidate(), t41_dpc_ratio_apply(r2).  Expected: the block equals t41_dpc_ratio_apply(r2) on a
fresh driver state with bank B (base flags 0), i.e. scaled from B, and the helper clears the gamma, DPC and DRC
base flags.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

M = 0xffffffff; KVA = 0x81000000; KSZ = 0x2000; INFO, PAR = 0, 0x100; NB = 0x5a2
TRAP = ("mutex_lock", "mutex_unlock", "t41_note", "printk", "isp_printf")


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=2_000_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in TRAP:
            if n in e.symaddr: e.uc.hook_add(UC_HOOK_CODE, (lambda uc, ad, sz, ud: self.ret()), None, e.symaddr[n], e.symaddr[n])
            e.hle[n] = lambda e_: 0
    def ret(self):
        e = self.e; e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    def flags(self, v=None):
        e = self.e; names = ("t41_gamma_base_valid", "t41_dpc_base_valid", "t41_drc_base_valid")
        if v is not None:
            for n in names: e.write(e.symaddr[n], bytes([v]))
        return tuple(e.read(e.symaddr[n], 1)[0] for n in names)
    def setup(self, bank):
        e = self.e; e.write(KVA + INFO, struct.pack("<I", KVA + PAR)); e.write(KVA + PAR, bank)
        e.write(e.symaddr["dpc_info"], struct.pack("<I", KVA + INFO))
    def apply(self, r):
        res = self.e.call("t41_dpc_ratio_apply", r); return res.stop, self.e.get_reg(UC_MIPS_REG_V0)
    def block(self): return self.e.read(KVA + PAR, NB)


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=300); ap.add_argument("--seed", type=int, default=2157); ap.add_argument("--show", type=int, default=4)
    a = ap.parse_args(); rnd = random.Random(a.seed); O = Side(a.ours); R = Side(a.ours); bad = 0
    for n in range(a.n):
        A_, B_ = rnd.randbytes(NB), rnd.randbytes(NB)
        r1 = rnd.choice([0, 64, 200, 255, rnd.randrange(256)]); r1 = 129 if r1 == 128 else r1
        r2 = rnd.choice([128, 128, 0, 64, 200, 255, rnd.randrange(256)])
        O.flags(0); O.setup(A_); s1 = O.apply(r1)
        O.e.write(KVA + PAR, B_)                                   # the switch: pristine bank B is live
        O.flags(1) if rnd.random() < 0.3 else None                  # gamma / DRC flags set as well sometimes
        r = O.e.call("t41_param_bases_invalidate"); fl = O.flags(); s2 = O.apply(r2); got = O.block()
        R.flags(0); R.setup(B_); s3 = R.apply(r2); want = R.block()
        ok = s1[0] is None and r.stop is None and s2 == s3 and got == want and fl == (0, 0, 0)
        if not ok:
            bad += 1
            if bad <= a.show:
                d = sum(1 for i in range(NB) if got[i] != want[i])
                print("case %d r1 %d r2 %d: ret %s/%s, %d bytes differ, flags after invalidate %s" % (n, r1, r2, s2, s3, d, fl))
    print("model_t41_ratio_base_2157: %d cases, %d mismatches" % (a.n, bad))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
