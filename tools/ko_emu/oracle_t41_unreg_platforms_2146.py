#!/usr/bin/env python3
"""oracle_t41_unreg_platforms_2146.py VENDOR_T41_KO OUR_T41_NOINL_O [--n 1000] [--seed 2146]

tx_isp_unregister_platforms (vendor tx-isp-t41.ko 0x135b0) against ours in Unicorn (openimp #2146): stock walks all
16 {platform device, driver} slots (128 bytes): driver -> driver->remove (+4)(pdev), then pdev ->
platform_device_unregister(pdev).  Ours used the count word at list - 4, which tx_isp_probe writes only after its
register loop (a failure in the loop left the registered devices behind).
State per case: the 16 slots (pdev / driver NULL or set, drivers with a trapped remove), the count word (random,
also 0 = the probe failure case).  Compared: the ordered remove / unregister log and the data region.
Coverage: every vendor instruction.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

FN = "tx_isp_unregister_platforms"; M = 0xffffffff; KVA = 0x81000000; KSZ = 0x1000; LIST, DRV, REM = 0x84, 0x400, 0xf00


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=100_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); self.va = e.symaddr[FN]
        self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
        n = "private_platform_device_unregister"
        if n in e.symaddr: e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.ret(self.unreg()), None, e.symaddr[n], e.symaddr[n])
        e.hle[n] = lambda e_: self.unreg()
        for k in range(4): e.uc.hook_add(UC_HOOK_CODE, (lambda k: lambda uc, ad, sz, ud: self.ret(self.remove(k)))(k), None, KVA + REM + 16 * k, KVA + REM + 16 * k)
    def ret(self, v):
        e = self.e; e.set_reg(UC_MIPS_REG_V0, (v or 0) & M); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    def unreg(self): self.log.append(("unreg", self.e.get_reg(UC_MIPS_REG_A0))); return 0
    def remove(self, k): self.log.append(("remove", k, self.e.get_reg(UC_MIPS_REG_A0))); return 0
    def run(self, c):
        e = self.e; self.log = []; e.write(KVA, c["mem"]); r = e.call(FN, KVA + LIST + 4)
        return r.stop, tuple(self.log), e.read(KVA, KSZ)


def gen(rnd):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    for k in range(4): w(DRV + 0x40 * k + 4, KVA + REM + 16 * k)
    used = ch([0, 1, 3, 5, 8, 16])
    for i in range(16):
        live = i < used or rnd.random() < 0.1
        w(LIST + 4 + 8 * i, ch([0, 0x82000000 + 0x100 * i, 0x82000000 + 0x100 * i]) if live else 0)
        w(LIST + 8 + 8 * i, ch([0, KVA + DRV + 0x40 * rnd.randrange(4)]) if live else 0)
    w(LIST, ch([0, used, rnd.randrange(17), rnd.getrandbits(32)]))
    return {"mem": bytes(mem)}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=1000); ap.add_argument("--seed", type=int, default=2146); ap.add_argument("--show", type=int, default=4)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0
    for n in range(a.n):
        c = gen(rnd); rv, ro = V.run(c), O.run(c)
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if ro[0] is not None: O = Side(a.ours, False)
        if rv != ro:
            bad += 1
            if bad <= a.show: print("case %d: vendor %d calls ours %d calls (stop %s)" % (n, len(rv[1]), len(ro[1]), ro[0]))
    left = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_unreg_platforms_2146: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s" % (
        a.n, bad, len(V.seen), V.size // 4, " ".join("+%x" % x for x in left) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
