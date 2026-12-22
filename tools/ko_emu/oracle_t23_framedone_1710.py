#!/usr/bin/env python3
"""oracle_t23_framedone_1710.py VENDOR_T23_KO OUR_T23_O [--n 3000] [--seed 1710]

openimp #1710: the vendor vic_framedone_irq_function (tx-isp-t23.ko 0x2bbc) against ours (OUR_T23_O =
tx_isp_t23_core.o, tests/t23_core_o.sh) in Unicorn.  Raw pipe (+0x218) / stream (+0x214) flags, a real circular busy
list at +0x208 (0x20-byte nodes, address +8), VIC registers 0x300 / 0x380, the module globals gpio_switch_state and
gpio_info (u16 [0..9] GPIO, 0xff ends, [10..19] level).  private_gpio_direction_output and isp_printf are logged stubs
(the GPIO stub fails for chosen GPIOs).  Compared: the call log (GPIO, level, printf args), register 0x300, the busy
list, gpio_switch_state and gpio_info.  Coverage: share of the vendor instructions executed.  Nothing of the vendor
module is stored here.
"""
import argparse, copy, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff; FN = "vic_framedone_irq_function"
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & M for w in ws])


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=200_000); self.log = []
        for n, f in (("isp_printf", self.h_print), ("private_gpio_direction_output", self.h_gpio), ("gpio_direction_output", self.h_gpio)):
            e.hle[n] = f
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        for g in ("gpio_switch_state", "gpio_info"):
            if g not in e.symaddr: sys.exit("%s: no symbol %s" % (path, g))

    def g(self, r): return self.e.get_reg(r)
    def r(self, v): return (v & M, self.e.get_reg(UC_MIPS_REG_V1))
    def cstr(self, a):
        d = self.e.read(a, 80); return d[:d.index(b"\0")] if b"\0" in d else d
    def h_print(self, _):
        sp = self.g(UC_MIPS_REG_SP); st = struct.unpack("<3I", self.e.read(sp + 16, 12))
        f = self.cstr(self.g(UC_MIPS_REG_A1)); a2 = self.g(UC_MIPS_REG_A2)
        if b"%s" in f: a2 = self.cstr(a2)
        self.log.append(("print", self.g(UC_MIPS_REG_A0), f, a2, self.g(UC_MIPS_REG_A3), st))
        return self.r(0)
    def h_gpio(self, _):
        gp, lv = self.g(UC_MIPS_REG_A0), self.g(UC_MIPS_REG_A1)
        self.log.append(("gpio", gp, lv))
        return self.r(self.fail.get(gp, 0))
    def w(self, a, *ws): self.e.write(a, P(list(ws)))
    def rd(self, a, n=1): return struct.unpack("<%dI" % n, self.e.read(a, 4 * n))

    def run(self, c):
        e = self.e; e.heap_reset(); self.log = []; self.fail = c["fail"]
        vic = e.alloc(0x300); regs = e.alloc(0x400)
        e.write(vic, b"\0" * 0x300); e.write(regs, P(c["regs"]))
        self.w(vic + 0x218, c["raw"]); self.w(vic + 0x214, c["en"]); self.w(vic + 0xb8, regs)
        head = vic + 0x208; prev = head; self.w(head, head, head); bufs = []
        for k in range(len(c["addr"])):
            b = e.alloc(0x20); bufs.append(b); self.w(b, head, prev, c["addr"][k], 0x5a5a0000 + k, k, 0, 0, 0)
            self.w(prev, b); self.w(head + 4, b); prev = b
        self.w(e.symaddr["gpio_switch_state"], c["sw"])
        e.write(e.symaddr["gpio_info"], struct.pack("<22H", *c["gi"]))
        r = e.call(FN, vic, 0)
        return (r.stop, tuple(self.log), self.rd(regs, 256), tuple(self.rd(b, 8) for b in bufs),
                self.rd(head, 2) == (bufs[0], bufs[-1]) if bufs else self.rd(head, 2) == (head, head),
                self.rd(e.symaddr["gpio_switch_state"])[0], e.read(e.symaddr["gpio_info"], 44))


def gen(rnd):
    ch = rnd.choice; av = [0x1000, 0x2000, 0x3000, 0x4000, 0x5000]
    n = ch([0, 1, 2, 3, 4, 5, 6]); gp = [rnd.randrange(96) for _ in range(10)]
    if rnd.random() < 0.6: gp[rnd.randrange(10)] = 0xff          # list end inside the table
    lv = [ch([0, 1, 1, 0, 2, 0xffff]) for _ in range(10)]
    fail = {x: ch([-1, -22, -16]) for x in gp if x != 0xff and rnd.random() < 0.08}
    return {"raw": ch([0, 0, 1, 2]), "en": ch([1, 1, 0]), "addr": [ch(av) for _ in range(n)],
            "regs": [rnd.randrange(1 << 32) for _ in range(256)][:0xe0] + [ch(av + [0x9000])] + [rnd.randrange(1 << 32) for _ in range(31)],
            "sw": ch([0, 1, 1, 2]), "gi": gp + lv + [rnd.randrange(1 << 16) for _ in range(2)], "fail": fail}


def kind(c, rv):
    k = "raw-off" if c["raw"] and not c["en"] else ("raw" if c["raw"] else "pipe-off")
    if any(x[0] == "print" for x in rv[1]): k += "+gpio-err"
    elif any(x[0] == "gpio" for x in rv[1]): k += "+gpio"
    return k


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=1710)
    a = ap.parse_args()
    V = Side(a.vendor); O = Side(a.ours)
    VA = V.e.symaddr[FN]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    rnd = random.Random(a.seed); bad = 0; cov = {}
    for n in range(a.n):
        c = gen(rnd); rv = V.run(copy.deepcopy(c)); ro = O.run(copy.deepcopy(c))
        k = kind(c, rv); cov[k] = cov.get(k, 0) + 1
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if rv != ro:
            bad += 1
            if bad <= 3:
                d = [i for i in range(len(rv)) if rv[i] != ro[i]]
                print("case %d raw=%s en=%s n=%d sw=%s differs in %s:\n  vendor %s\n  ours   %s" % (n, c["raw"], c["en"], len(c["addr"]), c["sw"], d,
                      [str(rv[i])[:300] for i in d], [str(ro[i])[:300] for i in d]))
    miss = sorted(set(range(VA, VA + size, 4)) - seen)
    print("oracle_t23_framedone_1710: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (a.n, bad, len(seen), size // 4,
          " ".join("+%x" % (x - VA) for x in miss[:12]) or "-", " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
