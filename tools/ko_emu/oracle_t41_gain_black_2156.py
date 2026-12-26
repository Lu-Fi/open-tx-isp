#!/usr/bin/env python3
"""oracle_t41_gain_black_2156.py VENDOR_T41_KO OUR_T41_NOINL_O [--n 1200] [--seed 2156]

Black level over the total gain (openimp #2156), vendor tx-isp-t41.ko against ours in Unicorn: tisp_gib_a_gain_update
(0x334d0: interpolate the five black levels, CFA order, registers) and tisp_blc_again_update (0x36610).  Per case a
random parameter block and state (gain threshold, CFA code, manual gate) and five gain steps; ours gets (channel,
gain, 0), stock (channel, unused, gain) for GIB, CFA codes 0..19 (all the driver sets).  Compared after every step: the register writes in order and the
whole state block.  Coverage: every vendor instruction of the two functions, both early returns included.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0

KVA = 0x81000000; KSZ = 0x14000; ST, WK, PAR = 0, 0x400, 0x800   # state, GIB workspace, tuning bank
GIBP = 0x119f8; BLCT = 7260
FNS = ("tisp_gib_a_gain_update", "tisp_blc_again_update")


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=200_000); e._regions = lambda: []; self.vendor = vendor; self.log = []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); self.seen = {f: set() for f in FNS}; self.size = {}
        def h(uc, ad, sz, ud):
            self.log.append((e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1)))
            uc.reg_write(UC_MIPS_REG_V0, 0); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
        ad = e.symaddr["system_reg_write"]; e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
        for f in FNS:
            va = e.symaddr[f]; self.size[f] = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == f][0]
            e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud, f=f, va=va: self.seen[f].add(ad - va), None, va, va + self.size[f] - 1)
    def run(self, c):
        e = self.e; e.write(KVA, c["mem"]); out = []
        for n in ("gib_info", "blc_info"): e.write(e.symaddr[n], struct.pack("<I", KVA + ST))
        e.write(e.symaddr["tparamsP" if "tparamsP" in e.symaddr else "tparamsP_storage"], struct.pack("<I", KVA + PAR))
        for g, force in c["steps"]:
            self.log = []
            if c["fn"] == 0: r = e.call(FNS[0], 0, *((0, g) if self.vendor else (g, 0)))   # stock never forces here
            else: r = e.call(FNS[1], 0, force, g)
            out.append((r.stop, list(self.log), e.read(KVA + ST, 0x100)))
            if r.stop is not None: break
        return out


def gen(rnd):
    ch = rnd.choice; mem = bytearray(KSZ); mem[:PAR] = rnd.randbytes(PAR); fn = rnd.randrange(2)
    w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & 0xffffffff))
    for base, rows in ((PAR + GIBP, 5), (PAR + BLCT, 8)):
        for i in range(rows * 11): struct.pack_into("<H", mem, base + 2 * i, rnd.randrange(4096))
    if fn == 0:
        w(ST, KVA + PAR + GIBP); w(ST + 4, KVA + WK); w(ST + 8, rnd.randrange(10 << 16)); w(ST + 12, ch([0, 1, 0x100, 0x4000, 0x10000]))
        mem[ST + 40] = rnd.randrange(20); mem[ST + 41] = 0; mem[ST + 42] = rnd.random() < 0.1
    else:
        w(ST, KVA + PAR + BLCT); w(ST + 4, KVA + PAR + BLCT + 88); mem[ST + 72] = rnd.randrange(4); mem[ST + 73] = rnd.random() < 0.1
    steps = [(ch([0, 0xffff, 0x10000, 9 << 16, rnd.randrange(10 << 16), rnd.randrange(10 << 16)]), rnd.randrange(2)) for _ in range(5)]
    return {"fn": fn, "mem": bytes(mem), "steps": steps}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=1200); ap.add_argument("--seed", type=int, default=2156); ap.add_argument("--show", type=int, default=3)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = writes = 0
    for n in range(a.n):
        c = gen(rnd); rv, ro = V.run(c), O.run(c); writes += sum(len(x[1]) for x in rv)
        if any(x[0] is not None for x in rv): sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[-1][0]))
        if any(x[0] is not None for x in ro): O = Side(a.ours, False)
        if rv != ro:
            bad += 1
            if bad <= a.show:
                k = next(i for i in range(5) if i >= len(ro) or rv[i] != ro[i]); v, o = rv[k], ro[min(k, len(ro) - 1)]
                print("case %d %s step %d stop %s\n v %s\n o %s\n state diff %s" % (n, FNS[c["fn"]], k, o[0], v[1][:9], o[1][:9],
                      [(hex(i), v[2][i:i + 4].hex(), o[2][i:i + 4].hex()) for i in range(0, 256, 4) if v[2][i:i + 4] != o[2][i:i + 4]][:6]))
    left = ["%s+%x" % (f, x) for f in FNS for x in sorted(set(range(0, V.size[f], 4)) - V.seen[f])]
    print("oracle_t41_gain_black_2156: %d cases, %d register writes, %d mismatches; never run: %s" % (a.n, writes, bad, " ".join(left) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
