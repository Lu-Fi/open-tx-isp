#!/usr/bin/env python3
"""oracle_t40_data_info_539.py VENDOR_T40_KO OUR_T40_O [--n 400] [--seed 40]

T40 tisp_data_info_get (statistics block of the tuning node, get id 0x19): the vendor tx-isp-t40.ko 0x17da0
against ours (OUR_T40_O from tests/t40_recovered_o.sh --noinline) in Unicorn (openimp #539, #1771).
Random sensor word, type 0 (AE, 1934 bytes), 1 (AWB, 2700), 2 (AF, 5400) and unknown types, random statistics
content written by the tisp_g_*_statis_attr stand-ins.
Compared: return value, the ordered log of private_vmalloc (size), tisp_g_ae/awb/af_statis_attr (sensor, buffer is
the allocation), private_vfree (the allocation), the length word and - for AE / AWB - the destination bytes.
Coverage: every vendor instruction runs.  Nothing of the vendor module is stored here.

Differences on purpose (ours, openimp #1771, docs/BEYOND_VENDOR.md):
  - AF (type 2): stock passes sp + 16 (the stack slot that holds the buffer address) as the memcpy source, so 5400
    bytes of kernel stack go to the tool.  Checked here: stock really does that (source != allocation) and ours
    delivers the 5400 statistics bytes; the rest of the call (log, length, return) is compared as usual.
  - a failed allocation ("nomem" cases, ours only): no statistics call, no copy, length word untouched, return 0.
    Stock has no check and writes through NULL.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0, UC_MIPS_REG_V1

M = 0xffffffff; FN = "tisp_data_info_get"; SIZES = {0: 1934, 1: 2700, 2: 5400}
u32 = lambda *v: struct.pack("<%dI" % len(v), *[x & M for x in v])


class Side:
    def __init__(self, path, ours):
        self.e = e = KoEmu(path, max_insns=400_000); self.ours = ours
        def put(name, h):
            e.hle[name] = h
            if name in e.symaddr: e.stubname[e.symaddr[name]] = name
        a = lambda n: e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)[n]); v1 = lambda: e.get_reg(UC_MIPS_REG_V1)
        def vmalloc(_):
            self.log.append(("private_vmalloc", a(0)))
            self.buf = 0 if self.c["nomem"] else e.alloc(8192)
            return (self.buf, v1())
        def vfree(_): self.log.append(("private_vfree", a(0) == self.buf and self.buf != 0)); return (0x3333, v1())
        def stat(name):
            def h(_):
                self.log.append((name, a(0), a(1) == self.buf and self.buf != 0))
                if a(1): e.write(a(1), self.c["stat"])
                return (0x4444, v1())
            return h
        def memcpy(_):
            self.copy_from_buf = a(1) == self.buf
            if self.copy_from_buf or a(2) <= 4096: e.write(a(0), e.read(a(1), a(2)))
            return (a(0), v1())
        put("private_vmalloc", vmalloc); put("private_vfree", vfree); put("memcpy", memcpy)
        for name in ("tisp_g_ae_statis_attr", "tisp_g_awb_statis_attr", "tisp_g_af_statis_attr"): put(name, stat(name))
        for name in ("printk", "t40_printk", "isp_printf"): put(name, lambda _: (0, v1()))
    def run(self, c):
        e = self.e; e.heap_reset(); self.c = c; self.log = []; self.buf = 0; self.copy_from_buf = None
        dst = e.alloc(8192, c["dst"]); lenp = e.alloc(16, u32(0x5a5a5a5a))
        r = e.call(FN, c["sensor"], c["type"], dst, lenp)
        v0 = e.get_reg(UC_MIPS_REG_V0) if r.stop is None else None
        return (r.stop, v0, tuple(self.log), struct.unpack("<I", e.read(lenp, 4))[0]), e.read(dst, 8192), self.copy_from_buf


def gen(rnd):
    ch = rnd.choice; t = ch([0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 4, 255, M, rnd.randrange(3, 1 << 32)])
    return {"sensor": ch([0, 1, 2, M, rnd.randrange(1 << 32)]), "type": t, "stat": rnd.randbytes(5400), "dst": rnd.randbytes(8192),
            "nomem": 1 if t in SIZES and ch([0] * 9 + [1]) else 0}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=40)
    a = ap.parse_args(); V = Side(a.vendor, 0); O = Side(a.ours, 1)
    VA = V.e.symaddr[FN]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    rnd = random.Random(a.seed); bad = 0; nomem = 0; af = 0; af_stack = 0
    def miss(k, c, what):
        nonlocal bad
        bad += 1
        if bad <= 4: print("MISMATCH case %d (type %#x sensor %#x nomem %d): %s" % (k, c["type"], c["sensor"], c["nomem"], what))
    for k in range(a.n):
        c = gen(rnd); t = c["type"]
        if c["nomem"]:
            nomem += 1; ro, do, _ = O.run(c)
            if ro != (None, 0, (("private_vmalloc", SIZES[t]),), 0x5a5a5a5a) or do != c["dst"]: miss(k, c, "failed allocation gave %s" % (ro,))
            continue
        (rv, dv, fv), (ro, do, fo) = V.run(c), O.run(c)
        if rv != ro: miss(k, c, "vendor %s ours %s" % (rv, ro)); continue
        if t == 2:
            af += 1; af_stack += fv is False
            if fo is not True or do != c["stat"][:5400] + c["dst"][5400:]: miss(k, c, "AF bytes are not the statistics block")
        elif dv != do: miss(k, c, "destination bytes differ")
        elif t in SIZES and do != c["stat"][:SIZES[t]] + c["dst"][SIZES[t]:]: miss(k, c, "destination is not the statistics block")
    n = size // 4; cov = len(seen)
    if cov != n: print("vendor instructions not run: %s" % " ".join("%#x" % (x - VA) for x in range(VA, VA + size, 4) if x not in seen))
    print("tisp_data_info_get: %d cases (%d failed allocations ours only; %d AF, stock copied its stack in %d of them), %d mismatches, vendor instructions run %d/%d"
          % (a.n, nomem, af, af_stack, bad, cov, n))
    ok = bad == 0 and cov == n and a.n >= 300 and nomem > 0 and af > 0 and af_stack == af
    print("RESULT: %s" % ("PASS" if ok else "FAIL")); sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
