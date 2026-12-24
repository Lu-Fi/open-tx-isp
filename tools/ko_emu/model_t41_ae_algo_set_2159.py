#!/usr/bin/env python3
"""model_t41_ae_algo_set_2159.py OUR_T41_NOINL_O [--n 600] [--seed 2159]

Own-model check (beyond vendor, openimp #2159; stock tisp_ae_algo_handle loads ae_info[ch] +4 without a check):
the custom-AE set ioctl (t41_ae_algo_set -> t41_ae_algo_hw_set) on our object in Unicorn.
State per case: a registered library (t41_ae_algo_info) or none, vae_ta_custom_en[0] 0 / 1, ae_info[0] NULL / an
info block whose state word (+4) is NULL / valid, the user block (channel u[1] 0 / 1 / 2 / random).
Expected: no library -> -EINVAL; channel >= 1 -> -EINVAL; custom AE off -> -EINVAL; ae_info[0] or its state NULL
(after tisp_ae_deinit) -> -EINVAL without a fault; else vae_tisp_ae_algo_handle(0, user copy, ...) runs (trapped,
answers 0) and the result is 0.  Every case must end without a fault.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

M = 0xffffffff; KVA = 0x81000000; KSZ = 0x4000; INFO, AEI, STATE, USER = 0, 0x400, 0x800, 0x3000; EINVAL = -22 & M
TRAP = ("vae_tisp_ae_algo_handle", "mutex_lock", "mutex_unlock", "private_copy_from_user", "isp_printf", "printk")


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=200_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in TRAP:
            if n in e.symaddr: e.uc.hook_add(UC_HOOK_CODE, (lambda c: lambda uc, ad, sz, ud: self.ret(self.trap(c)))(n), None, e.symaddr[n], e.symaddr[n])
            e.hle[n] = (lambda c: lambda e_: self.trap(c))(n)
    def ret(self, v):
        e = self.e; e.set_reg(UC_MIPS_REG_V0, (v or 0) & M); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    def trap(self, name):
        e = self.e; a0, a1, a2 = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2))
        if name == "private_copy_from_user": e.write(a0, e.read(a1, a2)); return 0
        if name == "vae_tisp_ae_algo_handle": self.handled.append((a0, e.read(a1, 8))); return 0
        return 0
    def run(self, c):
        e = self.e; self.handled = []; w = lambda sym, v: e.write(e.symaddr[sym], struct.pack("<I", v & M))
        e.write(KVA, c["mem"]); w("t41_ae_algo_info", c["info"]); w("vae_ta_custom_en", c["en"]); w("ae_info", c["aei"])
        r = e.call("t41_ae_algo_set", KVA + USER)
        return r.stop, e.get_reg(UC_MIPS_REG_V0), tuple(self.handled)


def gen(rnd):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    aei = ch([0, KVA + AEI, KVA + AEI]); w(AEI, KVA + STATE); w(AEI + 4, ch([0, KVA + STATE, KVA + STATE]))
    chan = ch([0, 0, 0, 1, 2, rnd.getrandbits(32)]); w(USER + 4, chan)
    return {"mem": bytes(mem), "info": ch([0, KVA + INFO, KVA + INFO]), "en": ch([0, 1, 1]), "aei": aei, "chan": chan}


def want(c):
    st = struct.unpack("<I", c["mem"][AEI + 4:AEI + 8])[0]
    if c["chan"] >= 1 or not c["info"] or not c["en"] or not c["aei"] or not st: return (None, EINVAL, ())
    return (None, 0, ((0, c["mem"][USER:USER + 8]),))


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=2159); ap.add_argument("--show", type=int, default=4)
    a = ap.parse_args(); rnd = random.Random(a.seed); O = Side(a.ours); bad = 0; kinds = {}
    for n in range(a.n):
        c = gen(rnd); r = O.run(c); x = want(c)
        k = "fault" if r[0] else ("handled" if x[2] else "refused")
        kinds[k] = kinds.get(k, 0) + 1
        if r[0] is not None: O = Side(a.ours)                              # #1825: fresh CPU state after a fault
        if r != x:
            bad += 1
            if bad <= a.show: print("case %d: info %#x en %u ae_info %#x chan %#x: got %s want %s" % (n, c["info"], c["en"], c["aei"], c["chan"], r[:2], x[:2]))
    print("model_t41_ae_algo_set_2159: %d cases, %d mismatches (%s)" % (a.n, bad, " ".join("%s:%d" % kv for kv in sorted(kinds.items()))))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
