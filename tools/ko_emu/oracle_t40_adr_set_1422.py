#!/usr/bin/env python3
"""oracle_t40_adr_set_1422.py VENDOR_T40_KO OUR_T40_NOINL_O [--n 2000] [--seed 1422] [--mutate]

openimp #1422: the T40 ADR tuning set (/dev/tisp id 6), vendor vs ours in Unicorn.
Vendor: main_adr_paras / main_adr_gamma and the five pointer tables (adr_main_wal/top/soft/hard_para/hard_base,
kmalloc'ed by tisp_adr_main_init) on the heap, tparamsN[0] = a random bank; tiziano_adr_params_refresh(0) and the
wal/top/soft/hard/hard_base refreshes set them up like tisp_adr_dn_params_refresh, then
tisp_adr_param_array_set(0, IN) (memcpy, adr_ev_changed/adr_tgain_changed, wal refresh, tiziano_adr_hardpars_ctl,
func_adr_reg_write_sometimes, func_gauss_local).
Ours: t40_adr = a heap context, t40_adr_refresh(ctx) from the same bank, then tisp_adr_param_array_set(0, IN)
(t40_adr_param_set: t40_adr_hardpars_ctl, t40_adr_write_ctl, t40_adr_gauss_local).
IN = random block with the mode word top[49][0] (0/1/2/other), the curve switch top[49][1], the knot positions
top[49][2..5] (small, sorted or not, negative), the knot values and the strengths top[48][0..3] around the clamp.
Equal must be: the 5108-byte block after the set, the register write log (address, value), the 24 Gauss weights,
the first 8 bytes of the Gauss history, the three update flags, a clean stop.
OUR_T40_NOINL_O = tx_isp_t40_recovered.o of the tree built with tests/t40_recovered_o.sh --noinline (the static
C ADR functions stay callable).  Prints the coverage of the vendor tiziano_adr_hardpars_ctl instructions (the
vinum != 0 head is not reachable with sensor 0).  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=1422)
a = ap.parse_args()
PAR, GAM, PAR_OFF, GAM_OFF, BANK = 5108, 516, 0xd978, 0x106ec, 0x10a00
REGS = []
def regw(e):
    REGS.append((e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))); return 0
HLE = {n: (lambda e: 0) for n in ("isp_printf", "printk", "mutex_lock", "mutex_unlock", "private_mutex_lock",
                                   "private_mutex_unlock", "mutex_lock_nested")}
HLE["system_reg_write"] = regw
HLE["REGW"] = regw
V = KoEmu(a.vendor, hle=HLE); O = KoEmu(a.ours, hle=HLE)
for e in (V, O):    # both modules define system_reg_write: trap it, log (address, value)
    if "system_reg_write" in e.symaddr: e.stubname[e.symaddr["system_reg_write"]] = "REGW"
P = lambda *ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
u32 = lambda e, ad: struct.unpack("<I", e.read(ad, 4))[0]
from unicorn import UC_HOOK_CODE
def fsize(e, n):
    for x in e.elf.get_section_by_name(".symtab").iter_symbols():
        if x.name == n: return x["st_size"]
HP0 = V.symaddr["tiziano_adr_hardpars_ctl"]; HPN = fsize(V, "tiziano_adr_hardpars_ctl"); SEEN = set()
V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: SEEN.add(ad), begin=HP0, end=HP0 + HPN - 1)
NREG = [0]
for e, names in ((V, ("tisp_adr_param_array_set", "tiziano_adr_params_refresh", "tiziano_adr_hard_para_refresh",
                      "main_adr_paras", "adr_gauss_local", "adr_ev_changed")),
                 (O, ("tisp_adr_param_array_set", "t40_adr_refresh", "t40_adr", "t40_adr_gauss_w"))):
    miss = [n for n in names if n not in e.symaddr]
    if miss: sys.exit("oracle_t40_adr_set_1422: %s: missing %s (OUR object must be the --noinline build)" % (e.f.name, miss))


def s16(rr):
    return rr.choice((0, 1, -1, 2, 127, 128, 129, -129, 1024, 0x7fff, -0x8000, rr.randrange(-0x8000, 0x8000),
                      rr.randrange(-40, 300)))


def setup(e, bank):
    """heap layout + refresh from the bank; returns the address of the 5108-byte block"""
    e.heap_reset()
    b = e.alloc(BANK, bank)
    e.write(e.symaddr["tparamsN"], P(b))
    if e is V:
        par, gam = e.alloc(PAR + 64), e.alloc(GAM + 64)
        e.write(e.symaddr["main_adr_paras"], P(par)); e.write(e.symaddr["main_adr_gamma"], P(gam))
        for t in ("wal_para", "top_para", "soft_para", "hard_para", "hard_base"):
            e.write(e.symaddr["adr_main_" + t], P(e.alloc(4 * 128)))
        e.write(e.symaddr["wdr_en_adr"], bytes(8))
        r = e.call("tiziano_adr_params_refresh", 0)
        for f in ("wal_para", "top_para", "soft_para", "hard_para", "hard_base"):
            r2 = e.call("tiziano_adr_" + f + "_refresh", 0)
            assert r2.stop is None, (f, r2.stop)
        assert r.stop is None, r.stop
        top = u32(e, e.symaddr["adr_main_top_para"])
        return par, [u32(e, top + 4 * i) - par for i in (48, 49)]
    ctx = e.alloc(0x10000)
    e.write(e.symaddr["t40_adr"], P(ctx)); e.write(e.symaddr["regtrace_t40_adr_active"], b"\1")
    e.write(e.symaddr["t40_adr_wdr"], bytes(4))
    r = e.call("t40_adr_refresh", ctx); assert r.stop is None, r.stop
    return ctx, None


def state(e, par):
    if e is V:
        g, h = e.read(e.symaddr["adr_gauss_local"], 96), e.read(e.symaddr["adr_gauss_old"], 8)
        fl = [e.read(e.symaddr[n], 2) for n in ("adr_ev_changed", "adr_tgain_changed", "adr_ctc1_y_change")]
    else:
        g, h = e.read(e.symaddr["t40_adr_gauss_w"], 96), e.read(e.symaddr["t40_adr_gauss_old"], 8)
        fl = [e.read(e.symaddr[n], 2) for n in ("t40_adr_ev_changed", "t40_adr_tgain_changed", "t40_adr_ctc1_changed")]
    return e.read(par, PAR), g, h, fl


def run(O, label):
    rnd = random.Random(a.seed); bad = 0; modes = {}; setup_bad = 0
    for k in range(a.n):
        seed = rnd.getrandbits(32); rr = random.Random(seed)
        bank = bytearray(rr.getrandbits(8) for _ in range(BANK))
        hist = bytes(rr.getrandbits(8) for _ in range(8))
        out = []
        for e in (V, O):
            par, offs = setup(e, bytes(bank))
            if e is V: o48, o49 = offs
            out.append((e, par))
        # setup equal?
        if V.read(out[0][1], PAR) != O.read(out[1][1], PAR): setup_bad += 1
        inb = bytearray(rr.getrandbits(8) for _ in range(PAR))
        x = [rr.choice((0, 1, 2, 3, rr.randrange(-0x8000, 0x8000)))] + [rr.choice((1, 1, 1, 0, 2))]
        kn = sorted(rr.randrange(-3, 22) for _ in range(4)) if rr.random() < 0.7 else [rr.randrange(-5, 25) for _ in range(4)]
        x += kn + [s16(rr) for _ in range(4)]
        if o49 + 20 <= PAR: inb[o49:o49 + 20] = struct.pack("<10h", *x)
        if o48 + 8 <= PAR: inb[o48:o48 + 8] = struct.pack("<4h", *[s16(rr) for _ in range(4)])
        modes[x[0] if x[0] in (0, 1, 2) else 9] = modes.get(x[0] if x[0] in (0, 1, 2) else 9, 0) + 1
        res = []
        for e, par in out:
            src = e.alloc(PAR + 16, bytes(inb))
            e.write(e.symaddr["adr_gauss_old" if e is V else "t40_adr_gauss_old"], hist)
            for n in (("adr_ev_changed", "adr_tgain_changed", "adr_ctc1_y_change") if e is V else
                      ("t40_adr_ev_changed", "t40_adr_tgain_changed", "t40_adr_ctc1_changed")):
                e.write(e.symaddr[n], bytes(2))
            REGS[:] = []
            r = e.call("tisp_adr_param_array_set", 0, src)
            res.append((r.stop, r.v0, list(REGS)) + state(e, par))
            NREG[0] += len(REGS)
        if res[0] != res[1]:
            bad += 1
            if bad <= 5:
                (sv, vv, rv, pv, gv, hv, fv), (so, vo, ro, po, go, ho, fo) = res
                d = [i for i in range(PAR) if pv[i] != po[i]]
                print("%s case %d mode %d sw %d knots %s: stop %s/%s v0 %#x/%#x regs %s par bytes differ %d (first %s) "
                      "gauss %s hist %s flags %s/%s" % (label, k, x[0], x[1], kn, sv, so, vv, vo,
                      "same" if rv == ro else "%d/%d first %s" % (len(rv), len(ro), next(((p, q) for p, q in zip(rv, ro) if p != q), None)),
                      len(d), [hex(i) for i in d[:6]], gv == go, hv == ho, fv, fo))
    print("oracle_t40_adr_set_1422 %s: %d mismatches in %d cases (setup diffs %d, modes %s, top48/49 at +%#x/+%#x, "
          "%.1f register writes per case, vendor tiziano_adr_hardpars_ctl %d of %d instructions run)" % (
        label, bad, a.n, setup_bad, dict(sorted(modes.items())), o48, o49, NREG[0] / 2.0 / max(a.n, 1), len(SEEN), HPN // 4))
    return bad, setup_bad


bad, sb = run(O, "ours")
if bad or sb: sys.exit(1)
sys.exit(0)
