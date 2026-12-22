#!/usr/bin/env python3
"""oracle_t21_g_ctrl.py VENDOR_T21_KO OUR_T21_O [--n 40] [--seed 539] [--only ID] [--verbose]

openimp #539: the vendor apical_isp_core_ops_g_ctrl (tx-isp-t21.ko) against our readable
L_apical_isp_core_ops_g_ctrl (OUR_T21_O = tx_isp_t21_recovered.c built with the Kbuild flags plus -fno-inline
-fno-ipa-cp -fno-ipa-sra, so every callee is a call) in Unicorn: every control id of the stock decision tree, its
neighbours and some unknown ids, --n cases per id.  World: tuning state (word 0 = core device, core + 0xd4 = its
own address), control block, user buffer, all random.  Every callee is trapped and logged with its first argument
(ours: the lifted L_<name> twins count as <name>); getters fill their whole output block with random bytes (same
sequence on both sides) and return 0 / 1 / -1; private_copy_to_user copies or fails; private_kmalloc allocates on
the emulator heap or fails.  Equal must be: return value, call log (copied bytes included), every heap byte.
The stack is filled with 0xa5 before each call.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, HEAP, HEAP_SZ, STACK_TOP, BASE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP

ap = argparse.ArgumentParser(); ap.add_argument("a"); ap.add_argument("b")
ap.add_argument("--n", type=int, default=40); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--verbose", action="store_true"); ap.add_argument("--only", type=lambda x: int(x, 0))
a = ap.parse_args()
KNOWN = [0x980900, 0x980901, 0x980902, 0x980914, 0x980915, 0x980918, 0x98091b, 0x98091f, 0x9a091a, 0x8000000, 0x8000001,
         0x8000003, 0x8000004, 0x8000005, 0x8000006, 0x8000008, 0x8000009, 0x8000020, 0x8000023, 0x8000024, 0x8000025,
         0x8000026, 0x8000027, 0x8000028, 0x8000029, 0x800002a, 0x800002b, 0x800002c, 0x800002d, 0x800002e, 0x800002f,
         0x8000030, 0x8000031, 0x8000040, 0x8000041, 0x8000042, 0x8000043, 0x8000044, 0x8000082, 0x8000083, 0x8000084,
         0x80000a0, 0x80000a1, 0x80000a2, 0x80000c0, 0x80000c2, 0x80000e0, 0x80000e1, 0x80000e2, 0x8000120, 0x8000160,
         0x8000162, 0x8000167, 0x8000169]
IDS = sorted(set(KNOWN) | {i + d for i in KNOWN for d in (-1, 1)} | {0, 0x7ffffff, 0x980000, 0x9a0000, 0x8000010, 0x8000038,
                                                                     0x8000060, 0x8000090, 0x80000b0, 0x8000100, 0x8000140, 0x18000022, 0xffffffff})
if a.only is not None: IDS = [a.only]
LOG = []; W = {}
def norm(e, v):
    v &= 0xffffffff
    if STACK_TOP - 0x2000 <= v < STACK_TOP: return "stk"
    if HEAP <= v < HEAP + 0x100000: return ("heap", v - HEAP)
    if BASE <= v < e.end:
        try:
            s = e.read(v, 80); s = s[:s.index(b"\0")] if b"\0" in s else s
            if s and all(32 <= c < 127 or c in (9, 10) for c in s): return ("str", s)
        except Exception: pass
        return ("mod", e.where(v).split("+")[0])
    return v
# getter output block (first argument): bytes filled with random data
OUT = {"tisp_g_ncuinfo": 0x14, "tisp_g_ae_hist": 0x42c, "tisp_g_ae_min": 8, "tisp_g_ae_luma": 1, "tisp_g_af_metric": 4,
       "tisp_g_module_control": 4, "tisp_g_drc_strength": 4, "tisp_g_ev_attr": 0x3c, "tisp_g_Hilightdepress": 4,
       "tisp_g_wb_attr": 0x1c}
def rec(name):
    def f(e):
        args = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]
        if name == "isp_printf":
            fmt = norm(e, args[1]); n = 2 + (fmt[1].count(b"%") if isinstance(fmt, tuple) and fmt[0] == "str" else 0)
        else: n = 1
        LOG.append((name,) + tuple(norm(e, x) for x in args[:n]))
        if name in OUT: e.write(args[0], bytes(W["rnd"].getrandbits(8) for _ in range(OUT[name])))
        return W["ret"](name)
    return f
def okrange(p, n): return (HEAP <= p and p + n <= HEAP + HEAP_SZ) or (STACK_TOP - 0x2000 <= p and p + n <= STACK_TOP)
def ctu(e):
    dst, src, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2))
    fail = W["fail"] or not (okrange(src, n) and okrange(dst, n))
    data = b"" if fail else e.read(src, n)
    if not fail: e.write(dst, data)
    LOG.append(("ctu", norm(e, dst), norm(e, src), n, fail, data)); return n if fail else 0
def kmalloc(e):
    n, fl = e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1); LOG.append(("kmalloc", n, fl))
    return 0 if W["nomem"] or not 0 < n < 0x10000 else e.alloc(n, b"\x5a" * n)
def kfree(e): LOG.append(("kfree", norm(e, e.get_reg(UC_MIPS_REG_A0)))); return 0
def memset(e):
    d, c, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)); e.write(d, bytes([c & 0xff]) * n); return d
def memcpy(e):
    d, s, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)); e.write(d, e.read(s, n)); return d
SPECIAL = {"private_copy_to_user": ctu, "private_kmalloc": kmalloc, "private_kfree": kfree, "memset": memset, "memcpy": memcpy}
CALLEES = set(OUT) | {n.replace(".", "_") for n in """apical_isp_gamma_g_attr.isra.63 apical_isp_wb_g_ctrl.isra.65
 apical_isp_ae_g_roi.isra.64 apical_isp_ev_g_attr.isra.62 apical_isp_max_again_g_ctrl.isra.60
 apical_isp_max_dgain_g_ctrl.isra.61 apical_isp_ae_zone_weight_g_attr.isra.70 apical_isp_ae_zone_g_ctrl.isra.69
 apical_isp_af_hist_g_attr.isra.73 apical_isp_af_weight_g_attr.isra.74 isp_printf""".split()}
def mods(path, fn):
    e = KoEmu(path, hle=dict(SPECIAL)); hle = e.hle
    for nm in list(e.stubs): hle.setdefault(nm, rec(nm))
    hle["isp_printf"] = rec("isp_printf")
    if fn not in e.symaddr: sys.exit("%s: no symbol %s" % (path, fn))
    for name, addr in list(e.symaddr.items()):
        if "@" in name or addr == e.symaddr[fn]: continue
        n2 = name.replace(".", "_"); n2 = n2[2:] if n2.startswith("L_") else n2
        if (n2 in CALLEES or n2 in SPECIAL) and addr not in e.stubname:
            e.stubname[addr] = n2; hle[n2] = SPECIAL.get(n2) or rec(n2)
    return e, fn
A = mods(a.a, "apical_isp_core_ops_g_ctrl"); B = mods(a.b, "L_apical_isp_core_ops_g_ctrl")
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
bad = 0; total = 0; per = {}; seen = set()
rnd = random.Random(a.seed)
for cid in IDS:
    for k in range(a.n):
        seed = rnd.getrandbits(32); res = []
        for e, fn in (A, B):
            rr = random.Random(seed); e.heap_reset()
            ti = e.alloc(0x40, b"\0" * 24 + P([0x80000000]) + b"\0" * 36); e.gp = ti
            core = e.alloc(0x200, bytes(rr.getrandbits(8) for _ in range(0x200))); e.write(core + 0xd4, P([core]))
            tun = e.alloc(0x40d0, bytes(rr.getrandbits(8) for _ in range(0x40d0))); e.write(tun, P([core]))
            usr = e.alloc(0x800, bytes(rr.getrandbits(8) for _ in range(0x800)))
            val = usr if rr.random() < 0.9 else rr.choice((25, 0, 0x7ffffff0, 0x80000000))
            ctl = e.alloc(16, P([cid, val, rr.getrandbits(32), rr.getrandbits(32)]))
            cs = e.alloc(64, bytes(64))
            W["fail"] = rr.random() < 0.15; W["nomem"] = rr.random() < 0.15
            rets = random.Random(seed ^ 0x5a5a)
            W["ret"] = lambda name, rets=rets: rets.choice((0, 0, 0, 0, 1, 0xffffffff)); W["rnd"] = rets
            e.write(STACK_TOP - 0x2000, b"\xa5" * 0x2000)
            LOG[:] = []
            r = e.call(fn, tun, ctl) if e is A[0] else e.call(fn, tun, ctl, 0, 0, stack_args=(cs,))
            res.append((r.stop, r.v0, list(LOG), e.read(HEAP, e.heap_ptr - HEAP - (0 if e is A[0] else 0))))
        total += 1
        (sa, va, la, ha), (sb, vb, lb, hb) = res
        seen |= {c[0] for c in la}
        if a.verbose: print("id %#x case %d v0 %#x calls %s" % (cid, k, va, [c[0] for c in la]))
        if not (sa is None and sb is None and va == vb and la == lb and ha == hb):
            bad += 1; per[cid] = per.get(cid, 0) + 1
            if a.verbose or per[cid] <= 1:
                diff = [i for i in range(0, min(len(ha), len(hb)), 4) if ha[i:i + 4] != hb[i:i + 4]]
                fd = next(((x, y) for x, y in zip(la, lb) if x != y), (la[len(lb):len(lb) + 1], lb[len(la):len(la) + 1]))
                print("id %#x case %d: stop %s/%s v0 %#x/%#x calls %d/%d first diff %s heap words differ %d %s" % (
                    cid, k, sa, sb, va, vb, len(la), len(lb), str(fd)[:300], len(diff), [hex(x) for x in diff[:3]]))
print("oracle_t21_g_ctrl: %d mismatches in %d cases (%d ids); callees seen %d/%d; per id: %s" % (
    bad, total, len(IDS), len(seen & (CALLEES | {"ctu", "kmalloc", "kfree"})), len(CALLEES) + 3, " ".join("%#x:%d" % kv for kv in sorted(per.items()))))
sys.exit(1 if bad else 0)
