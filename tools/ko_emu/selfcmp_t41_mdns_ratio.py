#!/usr/bin/env python3
"""selfcmp_t41_mdns_ratio.py OLD_T41_O NEW_T41_O [--n 3000] [--seed 41]

Self-oracle for a clean-up that changed the generated code of tisp_s_mdns_ratio without changing its source
semantics (openimp #539: the unreachable machine-lifted tail behind the hand-written body was deleted; same size,
other registers and operand order).  Both objects are our own tx_isp_t41_recovered.o builds (Kbuild flags), before
and after; each runs the function in Unicorn on the same state:
  mdns_info -> info block (parameter pointer, second pointer, gain, WDR flag, day/night select), m_bin -> bin
  manager (payload pointer + length), tparams_day / tparams_night -> a bank inside or outside the payload,
  tisp_tattr -> tuning block (strength enable +192, strength +196); pointers are valid kernel addresses, NULL,
  user-range or just outside the allowed range; tisp_mdns_refresh is trapped (arguments recorded, result from the
  case).
Compared: return value, the tisp_mdns_refresh call, every byte of the kernel data region after the call.
Coverage: every instruction of the function in both objects must have run.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0

FN = "tisp_s_mdns_ratio"; KVA = 0x81000000; KSZ = 0x40000; NEED = 0x17406 + 0x48e
INFO, MGR, TUN, DST, PAY = 0, 0x100, 0x200, 0x1000, 0x8000      # offsets inside the kernel data region
GLOBALS = ("mdns_info", "m_bin", "tparams_day_storage", "tparams_night_storage", "tisp_tattr")


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []
        for n in GLOBALS + (FN, "tisp_mdns_refresh"):
            if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        e.stubname[e.symaddr["tisp_mdns_refresh"]] = "tisp_mdns_refresh"; e.hle["tisp_mdns_refresh"] = self.h_refresh
        self.va = e.symaddr[FN]; self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def h_refresh(self, e): self.log.append((e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))); return self.c["rv"]
    def run(self, c):
        e = self.e; self.c = c; self.log = []
        e.write(KVA, c["mem"])
        for n, v in zip(GLOBALS, c["glob"]): e.write(e.symaddr[n], struct.pack("<I", v))
        r = e.call(FN, c["ch"])
        return (r.stop, None if r.stop else e.get_reg(UC_MIPS_REG_V0), tuple(self.log), e.read(KVA, KSZ))


def ptr(rnd, good, p=0.12):
    return good if rnd.random() > p else rnd.choice([0, 0x7fff0000, good & 0x7fffffff, 0xfffff001, 0xffffffff, 0x80000000 - 4])


def gen(rnd):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & 0xffffffff))
    paylen = ch([NEED, NEED + 1, NEED - 1, 0x20000, 0x30000, rnd.randrange(0x38000)])
    slack = paylen - NEED
    orig = KVA + PAY + ch([0, 0, max(slack, 0), slack + 1, slack - 1 if slack > 0 else 0, rnd.randrange(max(slack, 1)), -4, paylen, paylen + 4])
    w(INFO, ptr(rnd, KVA + DST)); w(INFO + 4, ptr(rnd, KVA + DST + 0x800)); w(INFO + 8, ch([0, 0x10000, 16 << 16, (16 << 16) + 1, rnd.getrandbits(32), rnd.getrandbits(20)]))
    w(INFO + 16, ch([0, 0, 1, 1, 2, rnd.getrandbits(32)])); w(INFO + 28, ch([0, 0, 1, rnd.getrandbits(32)]))
    w(MGR + 64, ptr(rnd, KVA + PAY, 0.06)); w(MGR + 68, ch([paylen] * 6 + [0xfffffff0, 0xffffffff - PAY]))
    w(TUN + 192, ch([0, 1, 1, rnd.getrandbits(32)])); mem[TUN + 196] = ch([0, 1, 127, 128, 129, 200, 255, rnd.randrange(256)])
    # strength inputs: plenty of 0, the open-interval ends (127, 128, 179, 180, 254, 255) and random bytes
    for base in (0x17406, 0x17406 + 0x39c):
        for k in range(0xf2):
            o = PAY + base + k
            if o < KSZ and rnd.random() < 0.5: mem[o] = ch([0, 1, 127, 128, 129, 179, 180, 181, 254, 255])
    day = ptr(rnd, orig, 0.06); night = ptr(rnd, orig, 0.06) if rnd.random() < 0.7 else KVA + PAY
    return {"ch": ch([0] * 9 + [1, 2]), "mem": bytes(mem), "rv": ch([0, 0, 0xffffffea, 1, rnd.getrandbits(32)]),
            "glob": (ptr(rnd, KVA + INFO, 0.06), ptr(rnd, KVA + MGR, 0.06), day, night, ptr(rnd, KVA + TUN, 0.06))}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("old"); ap.add_argument("new")
    ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=41)
    a = ap.parse_args(); rnd = random.Random(a.seed); A = Side(a.old); B = Side(a.new); bad = 0; paths = {}
    for n in range(a.n):
        c = gen(rnd); ra = A.run(c); rb = B.run(c)
        if ra[0] is not None: sys.exit("selfcmp: the old function stopped in case %d: %s" % (n, ra[0]))
        k = ra[1] if ra[1] in (0xffffffed, 0xffffffea) and not ra[2] else "refresh"; paths[k] = paths.get(k, 0) + 1
        if ra != rb:
            bad += 1
            if bad <= 4:
                d = [("stop", "ret", "refresh", "memory")[i] for i in range(4) if ra[i] != rb[i]]
                x = " first byte +%#x" % next(i for i in range(KSZ) if ra[3][i] != rb[3][i]) if "memory" in d else ""
                print("case %d differs: %s%s (ret old %s new %s, refresh old %s new %s)" % (n, ",".join(d), x, ra[1], rb[1], ra[2], rb[2]))
    cov = ["%s %d/%d" % (t, len(s.seen), s.size // 4) for t, s in (("old", A), ("new", B))]
    full = all(len(s.seen) == s.size // 4 for s in (A, B))
    print("selfcmp_t41_mdns_ratio: %d cases, %d mismatches; insns run %s; results: %s" % (a.n, bad, ", ".join(cov),
          " ".join("%s:%d" % ("%#x" % k if isinstance(k, int) else k, v) for k, v in sorted(paths.items(), key=str))))
    sys.exit(1 if bad or not full else 0)


if __name__ == "__main__":
    main()
