#!/usr/bin/env python3
"""oracle_t40_msca_fifo_539.py VENDOR_T40_KO OUR_T40_O [--n 400] [--seed 40]

Three small T40 scaler functions, the vendor tx-isp-t40.ko against ours (OUR_T40_O from tests/t40_recovered_o.sh
--noinline) in Unicorn (openimp #539), random mscaler_s0 / mscaler_s1 state (1860 bytes each):
  Tzn_Msca_addr_fifo_write(group, channel, y, uv)   0x6d59c  compared: the two register writes (address, value)
  Tzn_Msca_addr_fifo_read(group, channel, &y, &uv)  0x6d66c  compared: the two register reads, *y, *uv
  tisp_g_draw_attr(group, out)                      0x74070  compared: return value, the 896-byte block inside 1024
Coverage: every vendor instruction of the three functions runs.  Nothing of the vendor module is stored here.

Differences on purpose (ours only, module defaults = all bring-up switches off):
  - register access goes through regtrace_core_write / regtrace_core_read (logged here like system_reg_write / _read);
  - write: group > 1, channel > 2 or a non-zero address outside DRAM (>= 0x10000000 after untagging) is refused with
    -EINVAL and nothing is written (checked here: "refused" cases); the stock function has no checks;
  - read: the result pointers must be kernel addresses (regtrace_is_kernel_ptr answers 1 here);
  - return values of the two FIFO functions (stock: leftover register, ours 0 / -EINVAL), counters and printk lines.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_V1

M = 0xffffffff; ST = 1860
u32 = lambda *v: struct.pack("<%dI" % len(v), *[x & M for x in v])
FNS = ("Tzn_Msca_addr_fifo_write", "Tzn_Msca_addr_fifo_read", "tisp_g_draw_attr")


class Side:
    def __init__(self, path, ours):
        self.e = e = KoEmu(path, max_insns=400_000); self.ours = ours; self.log = []
        def put(name, h):
            e.hle[name] = h
            if name in e.symaddr: e.stubname[e.symaddr[name]] = name
        v1 = lambda: e.get_reg(UC_MIPS_REG_V1)
        def wr(_): self.log.append(("write", e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))); return (0, v1())
        def rd(_):
            self.log.append(("read", e.get_reg(UC_MIPS_REG_A0))); v = self.vals.pop(0)
            if ours: e.write(e.get_reg(UC_MIPS_REG_A1), u32(v)); return (0, v1())
            return (v, v1())
        if ours:
            put("regtrace_core_write", wr); put("regtrace_core_read", rd); put("regtrace_is_kernel_ptr", lambda _: (1, v1()))
            for name in ("printk", "t40_printk"): put(name, lambda _: (0, v1()))
        else:
            put("system_reg_write", wr); put("system_reg_read", rd)
    def run(self, c):
        e = self.e; e.heap_reset(); self.log = []; self.vals = list(c["vals"])
        e.write(e.symaddr["mscaler_s0"], c["s0"]); e.write(e.symaddr["mscaler_s1"], c["s1"])
        if c["fn"] == FNS[0]:
            r = e.call(c["fn"], c["group"], c["ch"], c["y"], c["uv"]); out = e.get_reg(UC_MIPS_REG_V0) if self.ours else None
        elif c["fn"] == FNS[1]:
            p = e.alloc(64, c["blk"][:64]); r = e.call(c["fn"], c["group"], c["ch"], p + 16, p + 40); out = e.read(p, 64)
        else:
            p = e.alloc(1024, c["blk"]); r = e.call(c["fn"], c["group"], p + 64); out = (e.get_reg(UC_MIPS_REG_V0), e.read(p, 1024))
        return (r.stop, tuple(self.log), out)


def dram(rnd): return rnd.choice([0, rnd.randrange(1, 1 << 28), rnd.randrange(1, 1 << 28) & ~7, 0x80000000 | rnd.randrange(1, 1 << 28)])


def gen(rnd, fn):
    ch = rnd.choice; s = [bytearray(rnd.randbytes(ST)), bytearray(rnd.randbytes(ST))]
    for b in s:
        for k in range(3):
            if ch([0, 1]): b[8 + 616 * k + 608:8 + 616 * k + 610] = b"\0\0"      # crop switch off
        for k in range(2):
            for unit in range(16):
                if ch([0, 0, 1]): continue
                b[616 * k + 24 * unit + 100] = ch([0, 1, 2, 3])                   # draw unit type
    c = {"fn": fn, "s0": bytes(s[0]), "s1": bytes(s[1]), "group": ch([0, 1]), "ch": rnd.randrange(3), "y": dram(rnd), "uv": dram(rnd),
         "vals": [rnd.randrange(1 << 32), rnd.randrange(1 << 32)], "blk": rnd.randbytes(1024), "refused": 0}
    if fn == FNS[0] and ch([0] * 9 + [1]):
        c["refused"] = 1; k = rnd.randrange(4)
        if k == 0: c["group"] = ch([2, 3, M])
        elif k == 1: c["ch"] = ch([3, 4, M])
        elif k == 2: c["y"] = rnd.randrange(1 << 28, 1 << 31)
        else: c["uv"] = rnd.randrange(1 << 28, 1 << 31)
    return c


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=40)
    a = ap.parse_args(); V = Side(a.vendor, 0); O = Side(a.ours, 1); ok = a.n >= 300
    syms = {s.name: s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name in FNS}
    for fn in FNS:
        VA = V.e.symaddr[fn]; seen = set(); h = V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: ud.add(ad), seen, VA, VA + syms[fn] - 1)
        rnd = random.Random(a.seed); bad = 0; refused = 0
        for k in range(a.n):
            c = gen(rnd, fn)
            if c["refused"]:
                refused += 1; ro = O.run(c)
                if ro != (None, (), -22 & M):
                    bad += 1; print("MISMATCH %s case %d: refused call gave %s" % (fn, k, ro))
                continue
            rv = V.run(c); ro = O.run(c)
            if fn == FNS[0]: ro = ro[:2] + (None if ro[2] == 0 else ro[2],)
            if rv != ro:
                bad += 1
                if bad <= 3:
                    print("MISMATCH %s case %d group=%d ch=%d y=%#x uv=%#x" % (fn, k, c["group"], c["ch"], c["y"], c["uv"]))
                    print("  stop vendor %s ours %s\n  log vendor %s\n  log ours   %s" % (rv[0], ro[0], rv[1], ro[1]))
                    if fn != FNS[0] and rv[2] != ro[2]:
                        x, y = (rv[2], ro[2]) if fn == FNS[1] else (rv[2][1], ro[2][1])
                        print("  block bytes differ at %s" % [j for j in range(len(x)) if x[j] != y[j]][:12])
        V.e.uc.hook_del(h); n = syms[fn] // 4
        print("%s: %d cases (%d refused), %d mismatches, vendor instructions run %d/%d" % (fn, a.n, refused, bad, len(seen), n))
        ok = ok and bad == 0 and len(seen) == n
    print("RESULT: %s" % ("PASS" if ok else "FAIL")); sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
