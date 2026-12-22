#!/usr/bin/env python3
"""oracle_t41_ae_scene_539x.py VENDOR_T41_KO OUR_T41_O [--n 800] [--seed 41] [--show K] [--mutate K]

The vendor tisp_ae_api_set_scene_par (tx-isp-t41.ko 0x2b87c: HLC / BLC / target compensation / AE start of
IMP_ISP_Tuning_SetAeScenceAttr) against ours (tx_isp_t41_recovered.o built with the Kbuild flags plus -fno-inline,
linked with tx_isp_t41_math.o) in Unicorn (openimp #539, #1172).
State per case: ae_info[0] -> {parameter bank, AE state, -, WDR flag}, ae_cache[0] -> a cache block, all random, and
the eight attribute words (modes in and outside their ranges).  fix_point_div_32 runs as real code on each side;
tisp_event_push is trapped and logged with the channel and the words 2, 4, 5 of its record (the vendor leaves the
other words of the record unset).
Compared: the event log and every byte of the bank, state, info, cache and attribute after the call.
Not compared / not generated:
- the return value: the vendor function leaves the cache pointer in v0 (it has no result; tisp_s_ae_scence_attr
  drops it), ours returns 0;
- a zero divisor (bank +1222 == 0) for the start-EV ratio: the vendor's fix_point_div_32 divides by it (MIPS divu
  without a trap, result unpredictable), ours takes the fallback ratio 1.
Coverage: all vendor instructions of the function must have run.
--mutate K (1..5): OUR side gets one changed input; every mutant must show mismatches.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_V1

FN = "tisp_ae_api_set_scene_par"; KVA = 0x81000000; KSZ = 0x5000; M = 0xffffffff
INFO, ATTR, BANK, STATE, CACHE = 0, 0x100, 0x1000, 0x2000, 0x4800


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in ("isp_printf", "printk", "t41_note"):
            e.hle[n] = lambda e_: (0, e_.get_reg(UC_MIPS_REG_V1))
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        e.stubname[e.symaddr["tisp_event_push"]] = "tisp_event_push"; e.hle["tisp_event_push"] = lambda e_: (self.push(), e_.get_reg(UC_MIPS_REG_V1))
        self.info = e.symaddr["ae_info"]; self.cache = e.symaddr["ae_cache"]
        self.va = e.symaddr[FN]; self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def push(self):
        e = self.e; w = struct.unpack("<12I", e.read(e.get_reg(UC_MIPS_REG_A1), 48)); self.log.append((e.get_reg(UC_MIPS_REG_A0), w[2], w[4], w[5])); return 0
    def run(self, c, mem=None):
        e = self.e; self.log = []; e.write(KVA, mem or c["mem"])
        e.write(self.info, struct.pack("<I", KVA + INFO)); e.write(self.cache, struct.pack("<I", KVA + CACHE))
        r = e.call(FN, 0, KVA + ATTR)
        return (r.stop, 0, tuple(self.log), e.read(KVA, KSZ))


def gen(rnd, n):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    w(INFO, KVA + BANK); w(INFO + 4, KVA + STATE); w(INFO + 12, ch([0, 1, 1, 2, rnd.getrandbits(32)]))
    mode = lambda: ch([0, 1, 2, 3, 4, rnd.getrandbits(32)])
    for i in (0, 2, 4): w(ATTR + 4 * i, mode())
    w(ATTR + 24, ch([1, 1, 0, 2, 3, rnd.getrandbits(32)])); w(ATTR + 28, ch([0, 1, 1000, rnd.getrandbits(22), rnd.getrandbits(32)]))
    w(BANK + 360, ch([0, 1, 5000, rnd.getrandbits(20), rnd.getrandbits(32)]))
    if mem[BANK + 1222:BANK + 1224] == bytes(2): mem[BANK + 1222] = 1               # no divisor 0
    return {"mem": bytes(mem)}


def mutated(c, k):
    m = bytearray(c["mem"]); rd = lambda off: struct.unpack("<I", m[off:off + 4])[0]
    wr = lambda off, v: m.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    if k == 1: wr(ATTR, 1 if rd(ATTR) != 1 else 2)                                  # HLC mode
    elif k == 2: wr(ATTR + 8, 3 if rd(ATTR + 8) != 3 else 1); m[ATTR + 12] ^= 0x5a  # BLC mode / strength
    elif k == 3: wr(ATTR + 16, 2 if rd(ATTR + 16) not in (2, 3) else 1)             # target compensation mode
    elif k == 4: wr(ATTR + 24, 1 if rd(ATTR + 24) != 1 else 0)                      # AE start mode
    elif k == 5 and rd(ATTR + 24) != 1: wr(INFO + 12, 0 if rd(INFO + 12) == 1 else 1)   # WDR flag
    else: return None
    return bytes(m)


def delta(before, after):
    """The bytes a call changed: a mutant is judged by what the function did, not by its changed input."""
    return tuple((i, after[i]) for i in range(len(after)) if after[i] != before[i])


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=800); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor); O = Side(a.ours); bad = 0; ran = 0; ev = 0
    for n in range(a.n):
        c = gen(rnd, n); mem = None
        if a.mutate:
            mem = mutated(c, a.mutate)
            if mem is None: continue
        rv = V.run(c); ro = O.run(c, mem); ran += 1; ev += len(rv[2])
        if a.mutate: rv = rv[:-1] + (delta(c["mem"], rv[-1]),); ro = ro[:-1] + (delta(mem or c["mem"], ro[-1]),)
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if rv != ro:
            bad += 1
            if bad <= a.show and not a.mutate:
                offs = sorted({i & ~1 for i in range(KSZ) if rv[3][i] != ro[3][i]})
                print("case %d: stop %s return vendor %#x ours %#x, events vendor %s ours %s, %d halfwords differ%s" % (n, ro[0], rv[1], ro[1], rv[2], ro[2], len(offs),
                      (", first +%#x" % offs[0]) if offs else ""))
    if a.mutate:
        print("oracle_t41_ae_scene_539x: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    miss = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_ae_scene_539x: %d cases, %d mismatches; %d events; vendor insns run %d/%d; never run: %s" % (a.n, bad, ev, len(V.seen), V.size // 4,
          " ".join("+%x" % x for x in miss[:24]) or "-"))
    sys.exit(1 if bad or miss else 0)


if __name__ == "__main__":
    main()
