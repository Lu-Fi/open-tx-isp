#!/usr/bin/env python3
"""oracle_t40_ae_set_hw_539.py VENDOR_T40_KO OUR_T40_O [--n 600] [--seed 40]

T40 tisp_ae_set_hardware_param (AE statistics hardware set-up): the vendor tx-isp-t40.ko 0x23838 against ours
(OUR_T40_O from tests/t40_recovered_o.sh --noinline) in Unicorn (openimp #539).  Random AE context pointer table,
random 38-word u16 statistics table (word 35 below / at / above 255), update flags and statistics mode that take
and skip the nine-register block, both channels.
Compared: return value and the ordered log of system_reg_write (register, value) and system_reg_set_ae_trig
(bank, channel).  Coverage: every vendor instruction runs.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_V1

M = 0xffffffff; FN = "tisp_ae_set_hardware_param"
u32 = lambda *v: struct.pack("<%dI" % len(v), *[x & M for x in v])


class Side:
    def __init__(self, path, ours):
        self.e = e = KoEmu(path, max_insns=200_000); self.ours = ours; self.log = []
        def put(name, h):
            e.hle[name] = h
            if name in e.symaddr: e.stubname[e.symaddr[name]] = name
        a = lambda n: e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1)[n]); v1 = lambda: e.get_reg(UC_MIPS_REG_V1)
        def wr(_): self.log.append(("system_reg_write", a(0), a(1))); return (0x1111, v1())
        def trig(_): self.log.append(("system_reg_set_ae_trig", a(0), a(1))); return (0x2222, v1())
        put("system_reg_write", wr); put("system_reg_set_ae_trig", trig)
        for name in ("printk", "t40_printk"): put(name, lambda _: (0, v1()))
    def run(self, c):
        e = self.e; e.heap_reset(); self.log = []
        ctx = e.alloc(512, c["ctx"]); tbl = e.alloc(128, c["tbl"])
        for off, val in ((152, c["upd0"]), (184, c["upd2"]), (64, c["mode"])):
            e.write(ctx + off, u32(e.alloc(16, bytes([val]) + c["pad"])))
        e.write(ctx + 284, u32(tbl))
        if self.ours and "regtrace_t40_ae_diag" in e.symaddr: e.write(e.symaddr["regtrace_t40_ae_diag"], u32(0))
        r = e.call(FN, ctx, c["chan"])
        return (r.stop, e.get_reg(UC_MIPS_REG_V0) if r.stop is None else None, tuple(self.log))


def gen(rnd):
    ch = rnd.choice; tbl = [rnd.randrange(1 << 16) for _ in range(64)]
    for k in range(38):
        if ch([0, 0, 1]): tbl[k] = ch([0, 1, 2, 15, 16, 255, 256, 0xfff, 0x1000, 0xffff])
    tbl[35] = ch([0, 1, 2, 3, 127, 253, 254, 255, 256, 257, 0x7fff, 0x8000, 0xffff, rnd.randrange(255), rnd.randrange(1 << 16)])
    return {"ctx": rnd.randbytes(512), "tbl": struct.pack("<64H", *tbl), "pad": rnd.randbytes(15),
            "upd0": ch([1, 1, 1, 0, 2, 255]), "upd2": ch([1, 1, 1, 0, 2, 255]), "mode": ch([0, 0, 2, 2, 1, 3, 255]),
            "chan": ch([0, 0, 1, 1, 2, M, rnd.randrange(1 << 32)])}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=40)
    a = ap.parse_args(); V = Side(a.vendor, 0); O = Side(a.ours, 1)
    VA = V.e.symaddr[FN]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    rnd = random.Random(a.seed); bad = 0; full = 0
    for k in range(a.n):
        c = gen(rnd); rv = V.run(c); ro = O.run(c); full += len(rv[2]) == 11
        if rv != ro:
            bad += 1
            if bad <= 3:
                print("MISMATCH case %d (chan %#x upd %d/%d mode %d): stop/return vendor %s %s ours %s %s" %
                      (k, c["chan"], c["upd0"], c["upd2"], c["mode"], rv[0], rv[1], ro[0], ro[1]))
                for j in range(max(len(rv[2]), len(ro[2]))):
                    p = rv[2][j] if j < len(rv[2]) else None; q = ro[2][j] if j < len(ro[2]) else None
                    if p != q: print("  log[%d] vendor %s ours %s" % (j, p and (p[0], hex(p[1]), hex(p[2])), q and (q[0], hex(q[1]), hex(q[2])))); break
    n = size // 4; cov = len(seen)
    if cov != n: print("vendor instructions not run: %s" % " ".join("%#x" % (x - VA) for x in range(VA, VA + size, 4) if x not in seen))
    print("tisp_ae_set_hardware_param: %d cases (%d with the full register block), %d mismatches, vendor instructions run %d/%d" % (a.n, full, bad, cov, n))
    ok = bad == 0 and cov == n and a.n >= 300 and 0 < full < a.n
    print("RESULT: %s" % ("PASS" if ok else "FAIL")); sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
