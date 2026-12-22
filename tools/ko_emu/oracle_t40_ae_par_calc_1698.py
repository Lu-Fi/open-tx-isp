#!/usr/bin/env python3
"""oracle_t40_ae_par_calc_1698.py VENDOR_T40_KO OUR_T40_O [--n 2000] [--seed 40] [--show K]

The vendor tisp_ae_par_calc (tx-isp-t40.ko) against ours (OUR_T40_O = tx_isp_t40_recovered.o built with the Kbuild
flags) in Unicorn (openimp #1698, #539).
State per case: channel 0/1; the AE context (a1) with its four pointers (+0 limits block, +4 control block with the
fixed-point shift +0 and the two mode words +6/+8, +316 sensor block, +348 the 15-row exposure table), the
aeShowPar[ch] block and the AE cache block of the channel, all random.  The helpers fix_point_mult2,
fix_point_div_32, fix_point_mult3_32 and tisp_ae_fps_calc_max_exp are trapped on both sides and answered with the
same hash of their arguments (reduced to a few values in part of the cases, so equal neighbours in the EV list
occur); their argument lists are compared.
Vendor: the cache pointer comes from its per-channel .rodata pointer table (offset read from the function's first
.rodata relocation pair, so any build of the vendor module works; the harness writes the table); ours:
regtrace_ae_cache_for_channel is trapped.
Compared: the ordered helper calls with arguments and every byte of the data region.  Not compared: the return
value (the vendor function is void).
Coverage: all vendor instructions of the function must have run.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP

FN = "tisp_ae_par_calc"; KVA = 0x81000000; KSZ = 0x4000; M = 0xffffffff
CTX, P0, P1, P316, TAB, SHOW, CACHE = 0, 0x200, 0x280, 0x300, 0x400, 0x800, 0x1000
HELPERS = ("fix_point_mult2", "fix_point_div_32", "fix_point_mult3_32", "tisp_ae_fps_calc_max_exp")


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []; self.vendor = vendor
        def sym(n):
            for c in (n, n + "_storage"):
                if c in e.symaddr: return e.symaddr[c]
            sys.exit("%s: no symbol %s" % (path, n))
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in HELPERS:
            e.stubname[sym(n)] = n; e.hle[n] = (lambda c: lambda e_: self.trap(c))(n)
        self.show = sym("aeShowPar")
        self.va = sym(FN); self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        if vendor:
            ro = [b for i, b in e.secbase.items() if e.secname[i] == ".rodata"][0]; self.table = ro + self.rodata_off()
        else:
            n = "regtrace_ae_cache_for_channel"; e.stubname[sym(n)] = n; e.hle[n] = lambda e_: KVA + CACHE
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def rodata_off(self):
        """Addend of the first R_MIPS_HI16/LO16 pair against .rodata inside the function (the cache pointer table)."""
        e = self.e; elf = e.elf; symtab = elf.get_section_by_name(".symtab"); text = [b for i, b in e.secbase.items() if e.secname[i] == ".text"][0]
        hi = None
        for r in sorted(elf.get_section_by_name(".rel.text").iter_relocations(), key=lambda r: r["r_offset"]):
            ad = text + r["r_offset"]
            if not self.va <= ad < self.va + self.size: continue
            s = symtab.get_symbol(r["r_info_sym"])
            if s["st_info"]["type"] != "STT_SECTION" or elf.get_section(s["st_shndx"]).name != ".rodata": continue
            insn = struct.unpack("<I", elf.get_section_by_name(".text").data()[r["r_offset"]:r["r_offset"] + 4])[0]
            if r["r_info_type"] == 5: hi = insn & 0xffff
            elif r["r_info_type"] == 6 and hi is not None: return (hi << 16) + ((insn & 0xffff) ^ 0x8000) - 0x8000
        sys.exit("oracle: no .rodata relocation pair in the vendor %s" % FN)
    def trap(self, name):
        e = self.e; a = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]
        if name == "fix_point_mult2":           # (u32 point, u64 first = a2:a3, u64 second = 16(sp):20(sp)); a1 is padding
            a = [a[0], a[2], a[3]] + list(struct.unpack("<2I", e.read(e.get_reg(UC_MIPS_REG_SP) + 16, 8)))
        elif name != "fix_point_mult3_32": a = a[:3]
        self.log.append((name, tuple(a)))
        h = zlib.crc32(repr((name, a)).encode()) & M
        return h % self.c["mod"] if name == "fix_point_mult3_32" else h >> self.c["shr"]
    def run(self, c):
        e = self.e; self.c = c; self.log = []
        e.write(KVA, c["mem"]); e.write(self.show, struct.pack("<2I", KVA + SHOW, KVA + SHOW))
        if self.vendor: e.write(self.table, struct.pack("<2I", KVA + CACHE, KVA + CACHE))
        r = e.call(FN, c["ch"], KVA + CTX)
        return (r.stop, tuple(self.log), e.read(KVA, KSZ))


def gen(rnd):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    w(CTX + 0, KVA + P0); w(CTX + 4, KVA + P1); w(CTX + 316, KVA + P316); w(CTX + 348, KVA + TAB)
    mem[P1:P1 + 2] = struct.pack("<H", ch([0, 6, 8, 10, 10, 16, 16, 31, rnd.randrange(32), rnd.randrange(65536)]))
    mem[P1 + 6:P1 + 8] = struct.pack("<H", ch([0, 0, 0, 1, rnd.randrange(65536)]))
    mem[P1 + 8:P1 + 10] = struct.pack("<H", ch([0, 0, 0, 1, rnd.randrange(65536)]))
    small = rnd.random() < 0.4
    for off in (16, 20, 28, 0, 4, 12): w(P0 + off, rnd.getrandbits(ch([8, 16, 31, 32])) if not small else rnd.randrange(64))
    if rnd.random() < 0.3: w(CACHE + 100, struct.unpack("<I", mem[CACHE + 96:CACHE + 100])[0])
    return {"ch": ch([0, 0, 1]), "mem": bytes(mem), "mod": ch([1 << 32, 1 << 32, 5, 3, 2, 1]), "shr": ch([0, 0, 8, 16, 26] if not small else [26, 27, 28])}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=40); ap.add_argument("--show", type=int, default=4)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; kinds = {}; hist = {}
    for n in range(a.n):
        c = gen(rnd); rv = V.run(c); ro = O.run(c)
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        k = struct.unpack("<I", rv[2][SHOW + 532:SHOW + 536])[0]; hist[k] = hist.get(k, 0) + 1
        if rv != ro:
            bad += 1; d = []
            if ro[0] is not None: d.append("ours stopped: %s" % ro[0])
            if rv[1] != ro[1]:
                k = next((k for k in range(min(len(rv[1]), len(ro[1]))) if rv[1][k] != ro[1][k]), min(len(rv[1]), len(ro[1])))
                d.append("call %d of %d/%d: vendor %s ours %s" % (k, len(rv[1]), len(ro[1]), rv[1][k:k + 1], ro[1][k:k + 1])); kinds["calls"] = kinds.get("calls", 0) + 1
            if rv[2] != ro[2]:
                offs = [i & ~3 for i in range(KSZ) if rv[2][i] != ro[2][i]]; offs = sorted(set(offs))
                for o in offs:
                    nm = "show+%d" % (o - SHOW) if SHOW <= o < CACHE else "cache+%d" % (o - CACHE) if o >= CACHE else "+%#x" % o
                    kinds[nm] = kinds.get(nm, 0) + 1
                o = offs[0]; nm = "show+%d" % (o - SHOW) if SHOW <= o < CACHE else "cache+%d" % (o - CACHE) if o >= CACHE else "+%#x" % o
                d.append("%d words differ, first %s: vendor %#x ours %#x" % (len(offs), nm, struct.unpack("<I", rv[2][o:o + 4])[0], struct.unpack("<I", ro[2][o:o + 4])[0]))
            if bad <= a.show: print("case %d (ch %d mod %d): %s" % (n, c["ch"], c["mod"], "; ".join(d)))
    miss = sorted(set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t40_ae_par_calc_1698: %d cases, %d mismatches (%s); vendor insns run %d/%d; never run: %s" % (a.n, bad,
          " ".join("%s:%d" % kv for kv in sorted(kinds.items())) or "-", len(V.seen), V.size // 4, " ".join("+%x" % (x - V.va) for x in miss[:12]) or "-"))
    print("vendor EV-list length (show+532): %s" % " ".join("%d:%d" % kv for kv in sorted(hist.items())))
    sys.exit(1 if bad or miss else 0)


if __name__ == "__main__":
    main()
