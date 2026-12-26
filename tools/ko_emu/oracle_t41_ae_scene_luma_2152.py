#!/usr/bin/env python3
"""oracle_t41_ae_scene_luma_2152.py VENDOR_T41_KO OUR_T41_NOINL_O [--n 1500] [--seed 2152]

tisp_ae_api_get_scene_luma (vendor tx-isp-t41.ko 0x2ba88) against ours in Unicorn (openimp #2152): AE histogram and zone
dimensions as in oracle_t41_ae_luma_2152.py (never a zero divisor: the vendor result
is then whatever divu leaves), fixed-point position 0..16,
sensor delay 0..8, the total-gain line and the 15-word history of the cache random or small.  Compared: the output word
and the whole data region (the history moves on by one with every call).  Coverage: every vendor instruction.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn import mips_const as mc

FN = "tisp_ae_api_get_scene_luma"; M = 0xffffffff; KVA = 0x81000000; KSZ = 0x5000; INFO, BANK, ST, OUT, CACHE = 0, 0x100, 0x1000, 0x3ff0, 0x4000


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=50_000); e._regions = lambda: []; self.vendor = vendor
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); self.va = e.symaddr[FN]
        self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def run(self, c):
        e = self.e; e.write(KVA, c["mem"]); e.write(e.symaddr["ae_info"], struct.pack("<I", KVA + INFO))
        e.write(e.symaddr["ae_cache"], struct.pack("<I", KVA + CACHE))
        r = e.call(FN, 0, KVA + OUT)
        return r.stop, e.read(KVA, KSZ)


def gen(rnd):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    h = lambda off, v: mem.__setitem__(slice(off, off + 2), struct.pack("<H", v & 0xffff))
    w(INFO, KVA + BANK); w(INFO + 4, KVA + ST)
    kind = ch(["rand", "sparse", "one", "big"]); dims = [ch([1, 2, 15, 16, 17, 32, 64]) for _ in range(4)]
    for i in range(256):
        v = {"rand": rnd.randrange(5000), "sparse": rnd.randrange(5000) if rnd.random() < 0.05 else 0,
             "one": 0, "big": rnd.getrandbits(32)}[kind]
        w(ST + 4 * i, v)
    if kind == "one": w(ST + 4 * rnd.randrange(256), rnd.randrange(1 << 20))
    h(BANK + 1802, dims[0]); h(BANK + 1806, dims[1]); h(ST + 8700, dims[2]); h(ST + 8730, dims[3])
    pos = rnd.choice([0, 4, 10, 10, 10, 16])
    if not (dims[0] * dims[1] * dims[2] * dims[3] << pos) & M: pos = 4   # wraps to a zero divisor
    delay = rnd.randrange(9); h(BANK + 1728, pos); w(BANK + 1648, delay)
    w(CACHE + (delay + 1) * 8, ch([0, 1, 1024, rnd.randrange(1 << 14), rnd.getrandbits(22), rnd.getrandbits(32)]))
    if ch([0, 1]):
        for i in range(15): w(CACHE + 1200 + 4 * i, rnd.randrange(4096))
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
            if bad <= a.show: print("case %d: vendor out %s ours %s (stop %s)" % (n, rv[1][OUT:OUT + 4].hex(), ro[1][OUT:OUT + 4].hex(), ro[0]))
    left = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_ae_scene_luma_2152: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s" % (
        a.n, bad, len(V.seen), V.size // 4, " ".join("+%x" % x for x in left) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
