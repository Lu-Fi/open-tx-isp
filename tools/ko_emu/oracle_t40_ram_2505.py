#!/usr/bin/env python3
"""oracle_t40_ram_2505.py STOCK_T40_KO OUR_RECOVERED_NOINL_O [--n 30] [--seed 1] [--verbose]

openimp #2505: the functions whose lifted addresses pointed outside their objects (they relied on the oversized .bss
stand-ins) against the stock module (b311092b) in Unicorn, both sensors:
tisp_ccm_get_attr, tisp_ccm_set_attr, tisp_bcsh_set_attr, tisp_bcsh_csc_attr, tisp_dpc_params_refresh,
tisp_wdr_params_tool_refresh, tisp_wdr_frame_out, tisp_awb_sec_sel_en.
The callees (refresh / update functions, register write, private_vmalloc) are trapped and logged with the arguments the
callee really has; context and object addresses are compared by name.  Compared: return value (where the caller gets
one), call log, control blocks, destination blocks, the pointer slots.  Every stock instruction must run.
The driver has no writer of the second-sensor pointers, so the compiler folds them to NULL: a function that would go
through such a pointer skips that case (counted), an argument that is such a pointer must then be 0 on our side.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0

ap = argparse.ArgumentParser()
ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=30); ap.add_argument("--seed", type=int, default=1)
ap.add_argument("--verbose", action="store_true")
a = ap.parse_args()

BANK = 0x18ff4
# trapped callee -> number of arguments compared
TRAP = {"tisp_ccm_params_refresh": 3, "tisp_ccm_ev_ct_update": 2, "tisp_bcsh_params_refresh": 3, "tisp_bcsh_ev_update": 2,
        "tisp_bcsh_ct_update": 2, "system_reg_write": 2, "private_vmalloc": 1}
FNS = ("tisp_ccm_get_attr", "tisp_ccm_set_attr", "tisp_bcsh_set_attr", "tisp_bcsh_csc_attr", "tisp_dpc_params_refresh",
       "tisp_wdr_params_tool_refresh", "tisp_wdr_frame_out", "tisp_awb_sec_sel_en")
CTX = {"pstMainCcmOri": 104, "pstSecCcmOri": 104, "pstMainBcshOri": 288, "pstSecBcshOri": 288}
CTL = ("ccm_main_ctrl", "ccm_sec_ctrl", "bcsh_main_ctrl", "bcsh_sec_ctrl")
PTR = {"stMainCcmOuter": 64, "stSecCcmOuter": 64, "stMainBcshOuter": 64, "stSecBcshOuter": 64, "main_dpc": 1074, "sec_dpc": 1074,
       "main_wdr_tool_para": 2668, "seco_wdr_tool_para": 2668}
NEED = {4: ("main_dpc", "sec_dpc"), 5: ("main_wdr_tool_para", "seco_wdr_tool_para"), 6: ("main_wdr_tool_para", "seco_wdr_tool_para")}


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, hle={}, max_insns=200000)
        for n in FNS + tuple(TRAP):
            if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
        self.log = []; self.inter = e.alloc(60328)
        for n, k in TRAP.items():
            def hook(uc, ad, sz, ud, n=n, k=k):
                v = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)[:k]]
                self.log.append((n,) + tuple(self.name(x) for x in v))
                e.set_reg(UC_MIPS_REG_V0, self.inter if n == "private_vmalloc" else 0x5a5a)
                e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
            w = e.addr(n); e.uc.hook_add(UC_HOOK_CODE, hook, begin=w, end=w)
        self.sub = e.alloc(1024); self.blk = {n: e.alloc(k) for n, k in PTR.items()}
        self.bank = [e.alloc(BANK), e.alloc(BANK)]; self.attr = e.alloc(64); self.dst = e.alloc(64)
        self.regions = [(self.a(n), k, n) for n, k in CTX.items() if self.a(n)] + \
                       [(self.a(n), 40, n) for n in CTL if self.a(n)] + [(v, PTR[n], n) for n, v in self.blk.items()] + \
                       [(self.bank[0], BANK, "bank0"), (self.bank[1], BANK, "bank1"), (self.attr, 64, "attr"), (self.dst, 64, "dst"),
                        (self.inter, 60328, "inter"), (self.sub, 1024, "sub")]

    def a(self, n):
        for x in (n, n + "_storage"):
            if x in self.e.symaddr: return self.e.symaddr[x]
        return None

    def name(self, v):
        for b, k, n in self.regions:
            if b <= v < b + k: return "%s+%d" % (n, v - b)
        return v

    def run(self, fi, ch, c):
        e = self.e; self.log.clear()
        for i, (n, k) in enumerate(CTX.items()):
            e.write(self.a(n), struct.pack("<%dI" % (k // 4), *[self.sub + (i * 256 + j) % 1024 // 4 * 4 for j in range(k // 4)]))
        # distinct cells: +8 inter, +24 busy, +64/+68/+72 CCM, +108 gamut, +136 matrix, +140/+144 BCSH
        for i, n in enumerate(CTX):
            for o, cell in ((8, 0), (24, 4), (64, 8), (68, 12), (72, 16), (108, 56), (136, 60), (140, 100), (144, 104)):
                if o < CTX[n]: e.write(self.a(n) + o, struct.pack("<I", self.sub + i * 256 + cell))
        e.write(self.sub, c["sub"])
        for i, n in enumerate(CTL):
            if self.a(n): e.write(self.a(n), c["ctl"][40 * i:40 * i + 40])
        for n, p in self.blk.items():
            if self.a(n): e.write(self.a(n), struct.pack("<I", p))
            e.write(p, c["blk"][:PTR[n]] if n.startswith("main") or n.startswith("stMain") else c["blk"][3000:3000 + PTR[n]])
        e.write(self.a("tparamsN"), struct.pack("<2I", *self.bank))
        e.write(self.attr, c["attr"]); e.write(self.dst, b"\xa5" * 64)
        if fi == 7: e.write(self.inter, bytes(60328)); e.write(self.a("stSecAwbInter"), struct.pack("<I", self.inter if c["have"] else 0))
        arg = {0: (ch, self.dst), 1: (ch, self.attr), 2: (ch, self.attr), 3: (ch, self.attr), 7: (c["en"],)}.get(fi, (ch,))
        r = e.call(FNS[fi], *arg)
        if r.stop or e.unmapped:
            u = e.unmapped; e.unmapped = None
            return {"stop": (r.stop, u)}
        out = {"log": list(self.log), "sub": e.read(self.sub, 1024), "dst": e.read(self.dst, 64), "attr": e.read(self.attr, 64)}
        if fi in (0, 6, 7): out["ret"] = self.name(r.v0)
        for n in CTL: out[n] = self.a(n) and e.read(self.a(n), 40)
        for n, p in self.blk.items(): out[n] = e.read(p, PTR[n])
        if fi == 7: out["inter"] = e.read(self.inter, 60328); out["slot"] = self.name(struct.unpack("<I", e.read(self.a("stSecAwbInter"), 4))[0])
        return out


st, ou = Side(a.stock), Side(a.ours)
FOLDED = {n + "+0" for n in ("stSecCcmOuter", "stSecBcshOuter") if not ou.a(n)}
cov = {}; size = {}
for f in FNS:
    b = st.e.addr(f); cov[f] = set()
    st.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud, f=f: cov[f].add(ad), begin=b, end=b + 4 * 200)
rnd = random.Random(a.seed); R = lambda n: rnd.getrandbits(8 * n).to_bytes(n, "little")
bad = {}; total = skipped = 0
banks = [R(BANK), R(BANK)]
for k in range(a.n):
    if k == 0:
        for x in (st, ou): x.e.write(x.bank[0], banks[0]); x.e.write(x.bank[1], banks[1])
    c = {"sub": R(1024), "ctl": R(160), "blk": R(6000), "attr": R(64), "en": rnd.getrandbits(32), "have": k & 1}
    for fi, f in enumerate(FNS):
        for ch in (0, 1):
            total += 1
            rs = st.run(fi, ch, c)
            if "stop" in rs: sys.exit("stock %s(%d) stopped: %s" % (f, ch, rs["stop"]))
            if fi in NEED and not ou.a(NEED[fi][ch]): skipped += 1; continue
            ro = ou.run(fi, ch, c)
            rs["log"] = [tuple(0 if isinstance(x, str) and x in FOLDED else x for x in t) for t in rs["log"]]
            d = [n for n in rs if rs[n] != ro.get(n)]
            if d:
                bad.setdefault(f, 0); bad[f] += 1
                if a.verbose and bad[f] <= 2: print(f, ch, d, [(rs[n], ro.get(n)) for n in d if n in ("log", "ret", "slot")], ro.get("stop"))
# full cover of the stock functions: sizes from the symbol table
from elftools.elf.elffile import ELFFile
with open(a.stock, "rb") as fh:
    for s in ELFFile(fh).get_section_by_name(".symtab").iter_symbols():
        if s.name in cov: size[s.name] = s["st_size"]
miss = {f: sorted(set(range(st.e.addr(f), st.e.addr(f) + size[f], 4)) - cov[f]) for f in FNS}
miss = {f: [hex(x - st.e.addr(f)) for x in m] for f, m in miss.items() if m}
print("oracle_t40_ram_2505: %d cases, %d skipped (folded second-sensor pointer), mismatches %s, stock instructions not run %s"
      % (total, skipped, bad or 0, miss or 0))
sys.exit(1 if bad or miss or skipped > total // 4 else 0)
