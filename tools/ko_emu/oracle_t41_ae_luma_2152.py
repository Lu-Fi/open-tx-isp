#!/usr/bin/env python3
"""oracle_t41_ae_luma_2152.py VENDOR_T41_KO OUR_T41_NOINL_O [--n 1500] [--seed 2152]

tisp_ae_api_get_luma (vendor tx-isp-t41.ko 0x2b6bc) against ours in Unicorn (openimp #2152): the byte
sum(i * hist[i], i < 256) / (bank +1802 * bank +1806 * state +8700 * state +8730), hist = AE state +0.
State per case: ae_info[0] -> {bank, state}; histogram (random counts, sparse, all in one bin, large counts that
wrap the u32 sum), the four zone dimensions (also 0 = a zero divisor: the vendor divu runs with the XBurst2 result
lo 0, #1501).  Compared: the output byte and the data region.  Coverage: every vendor instruction.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn import mips_const as mc

FN = "tisp_ae_api_get_luma"; M = 0xffffffff; KVA = 0x81000000; KSZ = 0x4000; INFO, BANK, ST, OUT = 0, 0x100, 0x1000, 0x3ff0


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=50_000); e._regions = lambda: []; self.vendor = vendor
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); self.va = e.symaddr[FN]
        self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
        if vendor: e.uc.hook_add(UC_HOOK_CODE, self.divu, None, self.va + 0x5c, self.va + 0x5c)   # 0x2b718 divu
    def divu(self, uc, ad, sz, ud):
        ins = struct.unpack("<I", uc.mem_read(ad, 4))[0]; rs, rt = (ins >> 21) & 31, (ins >> 16) & 31
        rd = lambda r: uc.reg_read(getattr(mc, "UC_MIPS_REG_%d" % r))
        x, y = rd(rs), rd(rt)
        uc.reg_write(mc.UC_MIPS_REG_LO, x // y if y else 0); uc.reg_write(mc.UC_MIPS_REG_HI, x % y if y else x)
        uc.reg_write(mc.UC_MIPS_REG_PC, ad + 4)
    def run(self, c):
        e = self.e; e.write(KVA, c["mem"]); e.write(e.symaddr["ae_info"], struct.pack("<I", KVA + INFO))
        r = e.call(FN, 0, KVA + OUT)
        return r.stop, e.read(KVA, KSZ)


def gen(rnd):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    h = lambda off, v: mem.__setitem__(slice(off, off + 2), struct.pack("<H", v & 0xffff))
    w(INFO, KVA + BANK); w(INFO + 4, KVA + ST)
    kind = ch(["rand", "sparse", "one", "big"]); dims = [ch([0, 1, 2, 15, 16, 17, 32, 64, 255, 0xffff]) for _ in range(4)]
    for i in range(256):
        v = {"rand": rnd.randrange(5000), "sparse": rnd.randrange(5000) if rnd.random() < 0.05 else 0,
             "one": 0, "big": rnd.getrandbits(32)}[kind]
        w(ST + 4 * i, v)
    if kind == "one": w(ST + 4 * rnd.randrange(256), rnd.randrange(1 << 20))
    if rnd.random() < 0.05: dims[rnd.randrange(4)] = 0
    h(BANK + 1802, dims[0]); h(BANK + 1806, dims[1]); h(ST + 8700, dims[2]); h(ST + 8730, dims[3])
    return {"mem": bytes(mem)}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=1500); ap.add_argument("--seed", type=int, default=2152); ap.add_argument("--show", type=int, default=4)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0
    for n in range(a.n):
        c = gen(rnd); rv, ro = V.run(c), O.run(c)
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if ro[0] is not None: O = Side(a.ours, False)
        if rv != ro:
            bad += 1
            if bad <= a.show: print("case %d: vendor out %#x ours %#x (stop %s)" % (n, rv[1][OUT], ro[1][OUT], ro[0]))
    left = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_ae_luma_2152: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s" % (
        a.n, bad, len(V.seen), V.size // 4, " ".join("+%x" % x for x in left) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
