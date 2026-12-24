#!/usr/bin/env python3
"""oracle_t41_clm_csc_2153.py VENDOR_T41_KO OUR_T41_NOINL_O [--n 400] [--seed 2153]

tisp_clm_refresh_by_csc (vendor tx-isp-t41.ko 0x652dc: tisp_csc_api_get(ch, clm_info[ch] + 4), then
tisp_clm_write_csc_para 0x646ac) against ours (tisp_csc_api_get + the translated vae_tisp_clm_write_csc_para) in
Unicorn (openimp #2153).  Channel 0 (ours keeps one CLM state).
State per case: the CLM state block (random words), the CSC block the trapped tisp_csc_api_get hands out (92 bytes:
version + RGB->YUV / YUV->RGB Q16 matrices and offsets, random or preset-like values).
Trapped on both sides: tisp_csc_api_get (logs channel, target offset in the block; writes the case CSC there),
system_reg_write (logs register, value), mutex lock / unlock (ours).  Compared: return value, the ordered
csc_api_get / register write log, the CLM block bytes afterwards.  Coverage: every vendor instruction of both
functions.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

M = 0xffffffff; KVA = 0x81000000; KSZ = 0x1000; BLK = 0x100; CSZ = 92
FNS = ("tisp_clm_refresh_by_csc", "tisp_clm_write_csc_para")


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []; self.vendor = vendor
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in ("tisp_csc_api_get", "system_reg_write", "mutex_lock", "mutex_unlock", "t41_note", "printk"):
            if n in e.symaddr: e.uc.hook_add(UC_HOOK_CODE, (lambda c: lambda uc, ad, sz, ud: self.ret(self.trap(c)))(n), None, e.symaddr[n], e.symaddr[n])
            e.hle[n] = (lambda c: lambda e_: self.trap(c))(n)
        self.seen = set(); self.rng = []
        if vendor:
            for f in FNS:
                va = e.symaddr[f]; sz = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == f][0]
                self.rng.append((va, sz)); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, s_, ud: self.seen.add(ad), None, va, va + sz - 1)
    def ret(self, v):
        e = self.e; e.set_reg(UC_MIPS_REG_V0, (v or 0) & M); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    def trap(self, name):
        e = self.e; a0, a1 = e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1)
        if name == "tisp_csc_api_get":
            self.log.append(("csc_get", a0, a1 - (KVA + BLK))); e.write(a1, self.c["csc"]); return 0
        if name == "system_reg_write": self.log.append(("reg", a0, a1)); return 0
        return 0
    def run(self, c):
        e = self.e; self.c = c; self.log = []
        e.write(KVA, c["mem"]); e.write(e.symaddr["clm_info"] if self.vendor else e.symaddr["blc_info"] + 4, struct.pack("<I", KVA + BLK))   # ours: clm_info = blc_info[1]
        r = e.call("tisp_clm_refresh_by_csc", 0)
        return r.stop, e.get_reg(UC_MIPS_REG_V0), tuple(self.log), e.read(KVA, KSZ)


def gen(rnd):
    mem = rnd.randbytes(KSZ)
    if rnd.random() < 0.5:
        csc = rnd.randbytes(CSZ)
    else:   # preset-like: version, Q16 coefficients in -2..2, small offsets
        w = [rnd.randrange(7)] + [rnd.randrange(-0x20000, 0x20000) & M for _ in range(9)]
        csc = struct.pack("<10I", *w) + struct.pack("<2H", rnd.randrange(256), rnd.randrange(256)) + \
              struct.pack("<9I", *[rnd.randrange(-0x20000, 0x20000) & M for _ in range(9)]) + struct.pack("<2H", rnd.randrange(256), rnd.randrange(256))
        csc = csc[:CSZ].ljust(CSZ, b"\0")
    return {"mem": mem, "csc": csc}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=2153); ap.add_argument("--show", type=int, default=4)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0
    for n in range(a.n):
        c = gen(rnd); rv, ro = V.run(c), O.run(c)
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if ro[0] is not None: O = Side(a.ours, False)                   # #1825: fresh CPU state after a fault
        if rv != ro:
            bad += 1
            if bad <= a.show:
                j = next((j for j in range(min(len(rv[2]), len(ro[2]))) if rv[2][j] != ro[2][j]), min(len(rv[2]), len(ro[2])))
                print("case %d: stop %s/%s ret %#x/%#x log entry %d of %d/%d vendor %s ours %s; block %s" % (n, rv[0], ro[0], rv[1], ro[1], j,
                      len(rv[2]), len(ro[2]), rv[2][j:j + 1], ro[2][j:j + 1], "same" if rv[3] == ro[3] else "differs"))
    left = []
    for va, sz in V.rng: left += ["%x" % (x - V.rng[0][0]) for x in range(va, va + sz, 4) if x not in V.seen]
    print("oracle_t41_clm_csc_2153: %d cases, %d mismatches; vendor insns run %d; never run: %s" % (
        a.n, bad, len(V.seen), " ".join(left[:24]) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
