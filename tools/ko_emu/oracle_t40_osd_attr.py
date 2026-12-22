#!/usr/bin/env python3
"""oracle_t40_osd_attr.py VENDOR_T40_KO OUR_T40_O [--n 600] [--seed 40]

The six vendor OSD / mask / draw attribute wrappers of tx_isp_core_ops_s_ctrl / g_ctrl (tx-isp-t40.ko:
tx_isp_mask_s_attr.isra.9, tx_isp_osd_s_attr.isra.10, tx_isp_draw_s_attr.isra.12, tx_isp_osd_g_attr.isra.36,
tx_isp_single_osd_g_attr.isra.37, tx_isp_draw_g_attr.isra.38) against ours (OUR_T40_O = tx_isp_t40_recovered.o built
with the Kbuild flags and -fno-inline, tests/t40_recovered_o.sh --noinline) in Unicorn.
Logged stubs on both sides: private_copy_from_user (fills the buffer with the case data, returns 0 or a rest count),
private_copy_to_user (destination, bytes, result), the tisp_s_* setters (sensor, attribute bytes), the tisp_g_*
getters (fill the buffer, result 0 or an error) and isp_printf (format + arguments).  memset runs as a builtin.
Setters get a sub-device whose word +268 points to a core block with the per-sensor update counters (+656, +668,
+680, step 4 per sensor); our kernel-pointer test is answered with 1 (the emulator heap is not in kseg0).
Compared: stop reason, return value, the log and the core block after the call.  Coverage: share of the vendor
instructions of each function.  Nothing of the vendor module is stored here.
"""
import argparse, copy, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff; CORESZ = 0x400; USER = 0x5a000000
CONV = re.compile(rb"%[-0-9.l]*([a-zA-Z])")
# name, attribute bytes, setter?, the user pointer is passed by reference?, callee
FNS = (("tx_isp_mask_s_attr.isra.9", 288, True, False, "tisp_s_mscaler_mask_attr"), ("tx_isp_osd_s_attr.isra.10", 408, True, True, "tisp_s_osd_attr"),
       ("tx_isp_draw_s_attr.isra.12", 896, True, True, "tisp_s_draw_attr"), ("tx_isp_osd_g_attr.isra.36", 408, False, True, "tisp_g_osd_attr"),
       ("tx_isp_single_osd_g_attr.isra.37", 44, False, True, "tisp_g_osd_single_attr"), ("tx_isp_draw_g_attr.isra.38", 896, False, True, "tisp_g_draw_attr"))


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=400_000); self.log = []; self.c = None
        self.ours = "tx_isp_mask_s_attr_isra_9" in e.symaddr
        if self.ours and "regtrace_is_kernel_ptr" not in e.symaddr: sys.exit("%s: helpers inlined - build with tests/t40_recovered_o.sh --noinline" % path)
        self.name = {f[0]: (f[0].replace(".", "_") if self.ours else f[0]) for f in FNS}
        hl = [("isp_printf", self.h_print), ("private_copy_from_user", self.h_cfu), ("private_copy_to_user", self.h_ctu),
              ("regtrace_is_kernel_ptr", lambda _: self.r(1))]
        hl += [(f[4], (lambda _, f=f: self.h_set(f)) if f[2] else (lambda _, f=f: self.h_get(f))) for f in FNS]
        for n, f in hl:
            e.hle[n] = f
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        for f in FNS:
            if self.name[f[0]] not in e.symaddr: sys.exit("%s: no symbol %s" % (path, self.name[f[0]]))
    def g(self, r): return self.e.get_reg(r)
    def r(self, v): return (v & M, self.g(UC_MIPS_REG_V1))
    def cstr(self, a):
        d = self.e.read(a, 80); return bytes(d[:d.index(b"\0")]) if b"\0" in d else bytes(d)
    def h_print(self, _):
        sp = self.g(UC_MIPS_REG_SP); f = self.cstr(self.g(UC_MIPS_REG_A1))
        raw = [self.g(UC_MIPS_REG_A2), self.g(UC_MIPS_REG_A3)] + list(struct.unpack("<6I", self.e.read(sp + 16, 24)))
        self.log.append(("print", self.g(UC_MIPS_REG_A0), f, tuple(self.cstr(v) if t == b"s" else v for t, v in zip(CONV.findall(f), raw)))); return self.r(0)
    def h_cfu(self, _):
        n = self.g(UC_MIPS_REG_A2); self.log.append(("from_user", self.g(UC_MIPS_REG_A1), n))
        self.e.write(self.g(UC_MIPS_REG_A0), self.c["data"][:n]); return self.r(self.c["cfu"])
    def h_ctu(self, _):
        n = self.g(UC_MIPS_REG_A2); self.log.append(("to_user", self.g(UC_MIPS_REG_A0), n, bytes(self.e.read(self.g(UC_MIPS_REG_A1), min(n, 2048))))); return self.r(self.c["ctu"])
    def h_set(self, f):
        self.log.append((f[4], self.g(UC_MIPS_REG_A0), bytes(self.e.read(self.g(UC_MIPS_REG_A1), f[1])))); return self.r(self.c["sret"])
    def h_get(self, f):
        self.log.append((f[4], self.g(UC_MIPS_REG_A0), bytes(self.e.read(self.g(UC_MIPS_REG_A1), f[1]))))     # buffer as handed in (stock: zeroed)
        self.e.write(self.g(UC_MIPS_REG_A1), self.c["data"][:f[1]]); return self.r(self.c["gret"])

    def run(self, f, c):
        e = self.e; e.heap_reset(); self.log = []; self.c = c
        sd = e.alloc(0x200, bytes(c["sd"])); core = e.alloc(CORESZ, bytes(c["core"])); ref = e.alloc(16, struct.pack("<4I", USER, 0, 0, 0))
        e.write(sd + 268, struct.pack("<I", core))
        user = ref if f[3] else USER
        r = e.call(self.name[f[0]], c["vinum"], sd, user) if f[2] else e.call(self.name[f[0]], c["vinum"], ref)
        return (r.stop, self.g(UC_MIPS_REG_V0) if r.stop is None else None, tuple(self.log), bytes(e.read(core, CORESZ)))


def gen(rnd):
    ch = rnd.choice
    return {"vinum": ch([0, 0, 1]), "sd": rnd.randbytes(0x200), "core": rnd.randbytes(CORESZ), "data": rnd.randbytes(896),
            "cfu": ch([0, 0, 0, 1, 288, 0xfffffff2]), "ctu": ch([0, 0, 0, 3, 0xfffffff2]), "sret": rnd.randrange(1 << 32),
            "gret": ch([0, 0, 0, 0xffffffff, 0xffffffea, 7])}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=40)
    a = ap.parse_args(); V = Side(a.vendor); O = Side(a.ours); rnd = random.Random(a.seed); bad = 0; seen = set(); total = 0; rng = []
    for s in V.e.elf.get_section_by_name(".symtab").iter_symbols():
        if s.name in [f[0] for f in FNS]:
            va = V.e.symaddr[s.name]; total += s["st_size"] // 4; rng.append((s.name, va, s["st_size"]))
            V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, va, va + s["st_size"] - 1)
    for n in range(a.n):
        f = FNS[n % len(FNS)]; c = gen(rnd); rv = V.run(f, copy.deepcopy(c)); ro = O.run(f, copy.deepcopy(c))
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if rv != ro:
            bad += 1
            if bad <= 4:
                d = [i for i in range(4) if rv[i] != ro[i]]
                print("case %d %s differs in %s: vendor %s ours %s" % (n, f[0], d, str([rv[i] for i in d if i < 2] + [x[:2] for x in rv[2]])[:260],
                                                                      str([ro[i] for i in d if i < 2] + [x[:2] for x in ro[2]])[:260]))
    miss = ["%s+%x" % (nm, x - va) for nm, va, sz in rng for x in range(va, va + sz, 4) if x not in seen]
    print("oracle_t40_osd_attr: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s" % (a.n, bad, total - len(miss), total, " ".join(miss[:8]) or "-"))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
