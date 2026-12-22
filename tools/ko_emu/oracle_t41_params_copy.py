#!/usr/bin/env python3
"""oracle_t41_params_copy.py VENDOR_T41_KO OUR_T41_O [--n 2000] [--seed 41] [--table] [--mutate]

The vendor tisp_params_copy (tx-isp-t41.ko) against ours (OUR_T41_O = tx_isp_t41_recovered.o built with the Kbuild
flags) in Unicorn.  tisp_params_copy(ch, bank, wdr, split_only, linear) walks the 32 section bits of the first bank
word and copies each selected tuning section from the bin bank into the live block tparamsP[ch].  Each call gets a
random bank (first word = section mask) and a random live block; compared are the live block after the call, the
bank (must stay untouched).  The return value is not compared: the vendor leaves whatever is in v0 (the last
memcpy result or a flag) and none of its three callers reads it; ours returns 0.  The number of cases in which the
vendor v0 is not 0 is printed as information.
Case sets: every single section bit x wdr {0,1,2} x split_only {0,1} x linear {0,1,2}, then random masks.
--mutate: every used field of our section table t41_params_sections (27 rows x 7 words) is changed by 4 in the
emulated object, one at a time; the 18 single-bit cases of that section must then differ (mutant killed).
--table prints the section table (destination, bank offset, length per variant) read from the vendor run.
Coverage: share of the vendor instructions executed.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0

M = 0xffffffff; FN = "tisp_params_copy"; DSTSZ = 0x1c000; SRCSZ = 0x24000


class Side:
    def __init__(self, path, slot):
        self.e = e = KoEmu(path, max_insns=400_000); self.calls = []
        if FN not in e.symaddr: sys.exit("%s: no symbol %s" % (path, FN))
        if slot not in e.symaddr: sys.exit("%s: no symbol %s" % (path, slot))
        self.slot = e.symaddr[slot]; e.hle["memcpy"] = self.h_memcpy
        e._regions = lambda: []     # no write list wanted: the blocks are compared directly (the snapshot diff is slow)
    def h_memcpy(self, e):
        d, s, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2))
        self.calls.append((d - self.dst, s - self.src, n)); e.write(d, e.read(s, n)); return d
    def run(self, c):
        e = self.e; e.heap_reset(); self.calls = []
        self.dst = e.alloc(DSTSZ); self.src = e.alloc(SRCSZ); other = e.alloc(DSTSZ)
        e.write(self.dst, c["dst"]); e.write(other, c["dst"]); e.write(self.src, c["src"])
        ptr = [other, other]; ptr[c["ch"]] = self.dst; e.write(self.slot, struct.pack("<2I", *ptr))
        r = e.call(FN, c["ch"], self.src, c["wdr"], c["split"], stack_args=(c["lin"],))
        self.v0 = e.get_reg(UC_MIPS_REG_V0)
        return (r.stop, None, e.read(self.dst, DSTSZ), e.read(self.src, SRCSZ) == c["src"], e.read(other, DSTSZ) == c["dst"])


def case(rnd, mask, ch, wdr, split, lin):
    src = bytearray(rnd.randbytes(SRCSZ)); src[0:4] = struct.pack("<I", mask)
    return {"ch": ch, "wdr": wdr, "split": split, "lin": lin, "src": bytes(src), "dst": rnd.randbytes(DSTSZ)}


def cases(rnd, n):
    for bit in range(32):
        for wdr in (0, 1, 2):
            for split in (0, 1):
                for lin in (0, 1, 2):
                    yield case(rnd, 1 << bit, bit & 1, wdr, split, lin)
    for _ in range(n):
        yield case(rnd, rnd.choice([rnd.getrandbits(32), M, 0, rnd.getrandbits(32) & rnd.getrandbits(32)]), rnd.randrange(2),
                   rnd.choice([0, 1, 1, 2, 0xffffffff]), rnd.choice([0, 1, 2]), rnd.choice([0, 1, 1, 2, 255]))


def mutate(V, O, rnd):
    if "t41_params_sections" not in O.e.symaddr: sys.exit("ours: no symbol t41_params_sections")
    T = O.e.symaddr["t41_params_sections"]; killed = n = 0; alive = []
    for bit in range(27):
        row = struct.unpack("<7I", O.e.read(T + 28 * bit, 28)); cs = []
        for wdr in (0, 1, 2):
            for split in (0, 1):
                for lin in (0, 1, 2): cs.append(case(rnd, 1 << bit, bit & 1, wdr, split, lin))
        want = [V.run(c) for c in cs]
        if [O.run(c) for c in cs] != want: sys.exit("mutate: the unmodified object differs at bit %d" % bit)
        for f in range(7):
            if row[6] == 0 and f in (3, 4, 5): continue          # no linear / WDR part: these words are not read
            O.e.write(T + 28 * bit + 4 * f, struct.pack("<I", row[f] + 4)); n += 1
            if [O.run(c) for c in cs] != want: killed += 1
            else: alive.append((bit, f))
            O.e.write(T + 28 * bit + 4 * f, struct.pack("<I", row[f]))
    print("oracle_t41_params_copy --mutate: %d/%d table mutants killed%s" % (killed, n, "" if killed == n else "; alive (bit, word): %s" % alive))
    sys.exit(0 if killed == n else 1)


def table(V, rnd):
    print("bit  common(dst,bank,len)        wdr(dst,bank,len)           linear(dst,bank,len)")
    for bit in range(32):
        row = []
        for wdr, split, lin in ((2, 0, 0), (1, 1, 0), (0, 1, 1)):
            V.run(case(rnd, 1 << bit, 0, wdr, split, lin)); row.append(" ".join("(%#x,%#x,%d)" % c for c in V.calls) or "-")
        print("%2d   %-27s %-27s %s" % (bit, *row))


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=41)
    ap.add_argument("--table", action="store_true")
    ap.add_argument("--mutate", action="store_true")
    a = ap.parse_args(); rnd = random.Random(a.seed)
    V = Side(a.vendor, "tparamsP")
    if a.table: table(V, rnd); return
    O = Side(a.ours, "tparamsP_storage")
    if a.mutate: mutate(V, O, rnd)
    VA = V.e.symaddr[FN]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    bad = 0; n = 0; what = {}; vret = 0
    for c in cases(rnd, a.n):
        n += 1; rv = V.run(c); ro = O.run(c); vret += V.v0 != 0
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if rv != ro:
            bad += 1; d = [("stop", "ret", "live", "bank", "other")[i] for i in range(5) if rv[i] != ro[i]]
            for k in d: what[k] = what.get(k, 0) + 1
            if bad <= 4:
                x = ""
                if "live" in d:
                    k = next(i for i in range(DSTSZ) if rv[2][i] != ro[2][i]); x = " first live byte %#x" % k
                print("case %d mask %#x ch %d wdr %#x mode_only %d linear %d differs: %s%s (stop %s)" % (
                    n, struct.unpack("<I", c["src"][:4])[0], c["ch"], c["wdr"], c["split"], c["lin"], ",".join(d), x, ro[0]))
    miss = sorted(set(range(VA, VA + size, 4)) - seen)
    print("oracle_t41_params_copy: %d cases, %d mismatches (%s); vendor insns run %d/%d; never run: %s; vendor v0 != 0 in %d cases (not compared)" % (
          n, bad, " ".join("%s:%d" % kv for kv in sorted(what.items())) or "-", len(seen), size // 4,
          " ".join("+%x" % (x - VA) for x in miss[:12]) or "-", vret))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
