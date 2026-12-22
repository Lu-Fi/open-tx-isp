#!/usr/bin/env python3
"""oracle_t41_dn_539.py STOCK_T41_KO OURS_O [--n 2000] [--seed 539] [--loose]

openimp #539: T41 tisp_day_or_night_event(ch, -, mode_lo, mode_hi), stock (tx-isp-t41.ko a7149dfe 0x6ba10) vs our
compiled driver object, in Unicorn.  Inputs: channel 0 / 1, 64-bit mode (0 = day, 1 = night, other values incl. a
non-zero high word = the error message path), the live bank tparamsP[ch] (TOP bypass bytes 4..35, POS bytes 36..67,
the three kept bytes 0x17fb2..4, POS flag 0x17fe8, CSC bytes 34/35) and random module globals (top_bypass_global,
tisp_par_info BLC mode / day-night words, dnw, global_wdr_en, ...).
Logged: every callee (tisp_params_copy with its stack argument, the 21 *_dn_params_refresh, the CSC-CR mode
functions, system_reg_write, isp_printf texts and line).  Compared: call log, return value, the module globals and
the bank bytes.  Every stock instruction must run.  Exit 0 = all equal.  Nothing of the vendor module is stored here."""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_RA,
                                UC_MIPS_REG_PC, UC_MIPS_REG_V0, UC_MIPS_REG_SP)
M32 = 0xffffffff
BANK, KS0 = 0x02000000, 0x80000000     # two 0x20000-byte banks (tparamsP[0..1]), seen through KSEG0
FN = "tisp_day_or_night_event"
GLOBALS = ("tparamsP", "tparams_day", "tparams_night", "day_night", "tisp_par_info", "global_wdr_en", "dnw",
           "top_bypass_global", "pos_value", "pos_en", "cust_mode")
REFRESH = ("tisp_blc_dn_params_refresh", "tisp_gib_dn_params_refresh", "tisp_top_dn_params_refresh",
           "api_ae_dn_par_refresh", "tisp_awb_dn_params_refresh", "tisp_lsc_dn_params_refresh",
           "tisp_dpc_dn_params_refresh", "tisp_adr_dn_params_refresh", "tisp_dmsc_dn_params_refresh",
           "tisp_gamma_dn_params_refresh", "tisp_ccm_dn_params_refresh", "tisp_clm_dn_params_refresh",
           "tisp_bcsh_dn_params_refresh", "tisp_ysp_dn_params_refresh", "tisp_mdns_dn_params_refresh",
           "tisp_ydns_dn_params_refresh", "tisp_cdns_dn_params_refresh", "tisp_hldc_dn_params_refresh",
           "tisp_lce_dn_params_refresh", "tisp_sdns_dn_params_refresh", "tisp_tmo_dn_params_refresh")
ONEARG = ("tisp_awb_dn_params_refresh", "tisp_top_dn_params_refresh", "api_ae_dn_par_refresh", "tisp_blc_dn_params_refresh", "tisp_sdns_dn_params_refresh")
# ours: one-call wrappers that GCC inlines into tisp_day_or_night_event -> trap the function they call
OURS_INLINED = {"tisp_awb_dn_params_refresh": "t41_native_awb_refresh", "tisp_lsc_dn_params_refresh": "t41_native_lsc_refresh",
                "tisp_adr_dn_params_refresh": "t41_native_adr_refresh", "tisp_dmsc_dn_params_refresh": "tisp_dmsc_all_reg_refresh",
                "tisp_gamma_dn_params_refresh": "tisp_gamma_wdr_en", "tisp_hldc_dn_params_refresh": "tisp_hldc_write_reg",
                "tisp_tmo_dn_params_refresh": "t41_tmo_refresh.constprop.0"}
ONEARG += ("tisp_lsc_dn_params_refresh", "tisp_adr_dn_params_refresh", "tisp_dmsc_dn_params_refresh",
           "tisp_hldc_dn_params_refresh", "tisp_tmo_dn_params_refresh")    # ours ignore a1 (one-argument C functions)
CSC = ("tisp_csccr_range_compress_mode", "tisp_csccr_range_stretch_mode", "tisp_csccr_default_mode")

class Side:
    def __init__(self, path, ours):
        self.e = e = KoEmu(path); self.log = []
        e.uc.mem_map(BANK, 0x40000)
        L = self.log; A = lambda r: e.get_reg(r)
        def cstr(p):
            try: return e.read(p, 48).split(b"\0")[0]
            except Exception: return p
        def stk(i): return struct.unpack("<I", e.read(A(UC_MIPS_REG_SP) + 16 + 4 * i, 4))[0]
        def trap(names, fn):
            for name in (names if isinstance(names, tuple) else (names,)):
                if name in e.stubs:
                    e.hle[name] = lambda emu: (fn() or 0) & M32
                elif name in e.symaddr:
                    ad = e.addr(name)
                    def h(uc, addr, size, ud):
                        r = fn(); uc.reg_write(UC_MIPS_REG_V0, (r or 0) & M32); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
                    e.uc.hook_add(UC_HOOK_CODE, h, begin=ad, end=ad)
                else:
                    continue
                return
            raise SystemExit("oracle_t41_dn_539: %s not found in %s" % (names, path))
        def copy():
            # the copy overwrites the live bank: scribble the three kept bytes (the caller must restore them)
            L.append(("copy", A(UC_MIPS_REG_A0), A(UC_MIPS_REG_A1), A(UC_MIPS_REG_A2), A(UC_MIPS_REG_A3), stk(0)))
            ch = A(UC_MIPS_REG_A0) & 1
            e.write(BANK + 0x20000 * ch + 0x17fb2, bytes(((A(UC_MIPS_REG_A1) >> (8 * i)) ^ 0x5a) & 0xff for i in range(3)))
        trap("tisp_params_copy", copy)
        for n in REFRESH:
            nm = (OURS_INLINED[n], n) if ours and n in OURS_INLINED else n
            trap(nm, lambda n=n: L.append((n, A(UC_MIPS_REG_A0)) if n in ONEARG else (n, A(UC_MIPS_REG_A0), A(UC_MIPS_REG_A1))))
        # (t41_native_awb is the constant 1 in driver/t41: private AWB, driver/t41/README.md)
        trap(("t41_dfg_dn_params_refresh", "tisp_defog_dn_params_refresh"),
             lambda: L.append(("defog", A(UC_MIPS_REG_A0), A(UC_MIPS_REG_A1), A(UC_MIPS_REG_A2), A(UC_MIPS_REG_A3))))
        for n in CSC: trap(n, lambda n=n: L.append((n,)))
        trap("system_reg_write", lambda: L.append(("wr", A(UC_MIPS_REG_A0), A(UC_MIPS_REG_A1))))
        trap("isp_printf", lambda: L.append(("printf", A(UC_MIPS_REG_A0), cstr(A(UC_MIPS_REG_A1)), cstr(A(UC_MIPS_REG_A2)),
                                             A(UC_MIPS_REG_A3), cstr(stk(0)), stk(1))))
        if ours:
            for n in ("t41_heapwatch_mark", "t41_note"):
                if n in e.symaddr or n in e.stubs: trap(n, lambda: 0)
        self.g = {}; syms = {x.name: x for x in e.elf.get_section_by_name(".symtab").iter_symbols()}
        for n in GLOBALS:                       # ours: the lift keeps some as <name>_storage byte arrays
            m = n if n in syms and n in e.symaddr else n + "_storage"
            if m in syms and m in e.symaddr: self.g[n] = (e.addr(m), syms[m]["st_size"])
    def clip(self, v):
        """compare only what both sides have, at the stock size (ours: pos_en is a word, cust_mode may be optimised out)"""
        for n in list(self.g):
            if n not in v.g: print("oracle_t41_dn_539: note %s not in our object, not compared" % n); del self.g[n]
            else: self.g[n] = (self.g[n][0], v.g[n][1])
        for n in list(v.g):
            if n not in self.g: del v.g[n]
    def run(self, args, glob, bank):
        e = self.e; del self.log[:]
        for n, (ad, sz) in self.g.items(): e.write(ad, glob[n][:sz])
        e.write(BANK, bank)
        r = e.call(FN, *args)
        g = tuple(e.read(ad, sz) for n, (ad, sz) in sorted(self.g.items()))
        return (("stop", r.stop) if r.stop else ("ret", r.v0 & M32)), g, e.read(BANK, 0x40000), list(self.log)

ap = argparse.ArgumentParser(); ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args(); rnd = random.Random(a.seed)
V, O = Side(a.stock, False), Side(a.ours, True)
O.clip(V)
cov = set(); lo = V.e.addr(FN)
hi = lo + [x for x in V.e.elf.get_section_by_name(".symtab").iter_symbols() if x.name == FN][0]["st_size"]
V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: cov.add(ad), begin=lo, end=hi - 1)
bad = 0; cnt = {}
for k in range(a.n):
    ch = rnd.randrange(2)
    lo_, hi_ = rnd.choice(((0, 0), (0, 0), (1, 0), (1, 0), (2, 0), (0, 1), (1, 1), (rnd.getrandbits(32), 0), (0, rnd.getrandbits(32))))
    glob = {n: bytes(rnd.getrandbits(8) for _ in range(V.g[n][1])) for n in V.g}
    glob["tparamsP"] = struct.pack("<II", KS0 + BANK, KS0 + BANK + 0x20000)
    par = bytearray(glob["tisp_par_info"])
    for c in range(2):                          # BLC mode word (+120) = 1 half of the time
        if 160 * c + 124 <= len(par): struct.pack_into("<I", par, 160 * c + 120, rnd.choice((1, 1, 0, 2, rnd.getrandbits(32))))
    glob["tisp_par_info"] = bytes(par)
    bank = bytearray(0x40000)
    for c in range(2):
        b = 0x20000 * c
        for i in range(4, 68): bank[b + i] = rnd.choice((0, 1, 1, rnd.getrandbits(8)))
        bank[b + 34] = rnd.choice((0, 0, 1, 7)); bank[b + 35] = rnd.choice((0, 0, 1, 9))
        for i in (0x17fb2, 0x17fb3, 0x17fb4): bank[b + i] = rnd.getrandbits(8)
        struct.pack_into("<I", bank, b + 0x17fe8, rnd.choice((1, 1, 0, 2, rnd.getrandbits(32))))
    args = (ch, rnd.getrandbits(32), lo_, hi_)
    v, o = V.run(args, glob, bytes(bank)), O.run(args, glob, bytes(bank))
    key = "day" if (lo_, hi_) == (0, 0) else "night" if (lo_, hi_) == (1, 0) else "bad"
    cnt[key] = cnt.get(key, 0) + 1
    if v != o:
        bad += 1
        if bad <= 3:
            dg = [n for n, x, y in zip(sorted(V.g), v[1], o[1]) if x != y]
            db = [hex(i) for i in range(0x40000) if v[2][i] != o[2][i]][:8]
            dl = [(i, x, y) for i, (x, y) in enumerate(zip(v[3], o[3])) if x != y][:3]
            print("case %d args %s mismatch: ret %s/%s globals %s bank %s calls %d/%d first diff %s" %
                  (k, tuple(hex(x) for x in args), v[0], o[0], dg, db, len(v[3]), len(o[3]), dl))
miss = [V.e.where(x) for x in range(lo, hi, 4) if x not in cov]
print("stock coverage %d/%d instructions%s" % ((hi - lo) // 4 - len(miss), (hi - lo) // 4, (" missing " + " ".join(miss[:8])) if miss else ""))
print("oracle_t41_dn_539: %d cases (%s), %d mismatches" % (a.n, ", ".join("%s %d" % kv for kv in sorted(cnt.items())), bad + len(miss)))
sys.exit(1 if bad or miss else 0)
