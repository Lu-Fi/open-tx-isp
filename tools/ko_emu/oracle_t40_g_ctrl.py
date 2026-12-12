#!/usr/bin/env python3
"""oracle_t40_g_ctrl.py A.ko|A.o B.ko|B.o [--n 30] [--seed 539] [--ids all|vendor] [--unsafe]

openimp #539 (de-lift worker W3): T40 tx_isp_core_ops_g_ctrl, module A vs module B in Unicorn (vendor tx-isp-t40.ko
or our tx_isp_t40_recovered.o built with Kbuild flags plus -fno-inline and no IPA propagation), every control id of
the OEM switch plus unknown ids, channel 0 and 1, --n cases per id.  World: tuning block (word 0 = core device,
word vin*8+8 = 0x8000071 answer), core (+0x10c sensor table), sensor table (+0x170 attribute block, +0x178..+0x180
video words), user buffer, all random; thread_info addr_limit 0x80000000 (inline copy_to/from_user).
Every callee is trapped and logged with its arguments; getters fill all or part of their output block with random bytes
(same sequence in both modules); private_copy_to_user / private_copy_from_user / __copy_user copy or fail (random);
private_vmalloc allocates on the emulator heap.  Equal must be: return value, call log (copied bytes included),
every heap byte.  The stack is filled with 0xa5 before each call.  Accepted betterment: a failed 0x8000022 getter frees
its vmalloc block (the OEM leaks it).
--ids vendor skips the ids where the open driver deliberately differs (open getters, see the function comment);
--unsafe sets t40_csc_unsafe=1 in our module(s) so 0x8000080 / 0x8000096 take the OEM path.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, HEAP, HEAP_SZ, STACK_TOP, BASE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_V1

ap = argparse.ArgumentParser(); ap.add_argument("a"); ap.add_argument("b")
ap.add_argument("--n", type=int, default=30); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--ids", default="all"); ap.add_argument("--unsafe", action="store_true")
ap.add_argument("--verbose", action="store_true"); ap.add_argument("--only", type=lambda x: int(x, 0))
a = ap.parse_args()
IDS = [0x8000000, 0x8000010, 0x8000011, 0x8000012, 0x8000013, 0x8000014, 0x8000021, 0x8000022, 0x8000023, 0x8000024,
       0x8000025, 0x8000026, 0x8000031, 0x8000032, 0x8000033, 0x8000034, 0x8000035, 0x8000054, 0x8000070, 0x8000071,
       0x8000072, 0x8000074, 0x8000077, 0x8000080, 0x8000091, 0x8000096, 0x8000097, 0x8000099, 0x800009a, 0x800009b,
       0x80000a0, 0x80000a1, 0x80000a2, 0x80000a4,
       0x8000001, 0x8000015, 0x8000027, 0x8000036, 0x8000055, 0x8000073, 0x8000075, 0x8000078, 0x8000092, 0x8000098,
       0x800009c, 0x80000a3, 0x80000a5, 0x18000022, 0x7ffffff, 0]
# open getters (T40-G-CTRL pre-dispatch, T40-AE-API, T40-AF-STATS, AWB statistics, WDR output mode, AutoZoom)
OPEN_ONLY = {0x8000000, 0x8000010, 0x8000011, 0x8000012, 0x8000014, 0x8000021, 0x8000023, 0x8000024, 0x8000025,
             0x8000031, 0x8000032, 0x8000034, 0x8000035, 0x8000054, 0x8000070, 0x8000077, 0x800009a, 0x800009b, 0x80000a4}
if a.only is not None: IDS = [a.only]
if a.ids == "vendor": IDS = [i for i in IDS if i not in OPEN_ONLY]
if not a.unsafe and a.ids == "vendor": IDS = [i for i in IDS if i not in (0x8000080, 0x8000096)]
LOG = []; W = {}
def norm(e, v):
    v &= 0xffffffff
    if STACK_TOP - 0x2000 <= v < STACK_TOP: return "stk"
    if v == W.get("wire1"): return "wire1"
    if HEAP <= v < HEAP + 0x100000: return ("heap", v - HEAP)
    if BASE <= v < e.end:
        try:
            s = e.read(v, 80); s = s[:s.index(b"\0")] if b"\0" in s else s
            if s and all(32 <= c < 127 or c in (9, 10) for c in s): return ("str", s)
        except Exception: pass
        return ("mod", e.where(v).split("+")[0])
    return v
# the open isra getters that take the user pointer itself (OEM: &wire[1], the isra loads it)
BYVAL = {"tx_isp_mask_g_attr_isra_35", "tx_isp_ae_g_explist_isra_56"}
ARITY = {"isp_frame_done_wait": 4}
# getter output block: (argument index, bytes) - filled with random bytes
OUT = {"tisp_g_awb_global_statis_attr": (1, 16), "tisp_g_ae_statis_attr": (1, 0x78e), "tisp_g_antiflick": (1, 8),
       "tisp_g_module_control": (1, 4), "tisp_g_hldc_attr": (1, 10), "tisp_get_csc_attr": (1, 0x5c),
       "isp_frame_done_wait": (2, 8), "tisp_g_af_statis_attr": (1, 0x1518), "tisp_g_af_metric_attr": (1, 0x14),
       "tisp_g_coefft_wb": (1, 6), "tisp_g_ae_step": (1, 4), "tisp_ae_face_get": (1, 0x18),
       "tisp_awb_face_get": (1, 0x18), "tisp_get_wdr_output_mode": (1, 4), "tisp_g_awb_statis_attr": (1, 0xa8c)}
def rec(name):
    def f(e):
        sp = e.get_reg(UC_MIPS_REG_SP); st = struct.unpack("<3I", e.read(sp + 16, 12))
        args = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)] + list(st)
        if name in ("isp_printf", "printk"):
            fmt = norm(e, args[1 if name == "isp_printf" else 0]); n = (1 if name == "isp_printf" else 0) + 1
            n += fmt[1].count(b"%") if isinstance(fmt, tuple) and fmt[0] == "str" else 0
        else:
            n = ARITY.get(name, 2)
        lg = [norm(e, x) for x in args[:n]]
        if name in BYVAL and lg[1] == "wire1": lg[1] = norm(e, struct.unpack("<I", e.read(W["wire1"], 4))[0])
        LOG.append((name,) + tuple(lg))
        if name in OUT:
            i, sz = OUT[name]; sz = W["rnd"].choice((sz, sz, sz // 2, 1))   # partial fills expose missing memsets
            e.write(args[i], bytes(W["rnd"].getrandbits(8) for _ in range(sz)))
        return W["ret"](name)
    return f
def okrange(p, n): return (HEAP <= p and p + n <= HEAP + HEAP_SZ) or (STACK_TOP - 0x2000 <= p and p + n <= STACK_TOP)
def cu(e, kind):
    dst, src, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2))
    fail = W["fail"] or not (okrange(src, n) and okrange(dst, n))
    data = b"" if fail else e.read(src, n)
    if not fail: e.write(dst, data)
    LOG.append((kind, norm(e, dst), norm(e, src), n, fail, data))
    left = n if fail else 0
    if kind == "__copy_user":   # asm call of the inline copy: bytes left in a2, v0/v1 preserved
        e.set_reg(UC_MIPS_REG_A2, left)
        return (e.get_reg(UC_MIPS_REG_V0), e.get_reg(UC_MIPS_REG_V1))
    return left
def memset(e):
    d, c, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)); e.write(d, bytes([c & 0xff]) * n); return d
def memcpy(e):
    d, s, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)); e.write(d, e.read(s, n)); return d
def vmalloc(e):
    n = e.get_reg(UC_MIPS_REG_A0); LOG.append(("vmalloc", n))
    return e.alloc(n) if 0 < n < 0x10000 else 0
def vfree(e): LOG.append(("vfree", norm(e, e.get_reg(UC_MIPS_REG_A0)))); return 0
def kptr(e): p = e.get_reg(UC_MIPS_REG_A0); return 1 if HEAP <= p < HEAP + HEAP_SZ else 0
SKIP_LOG = {"_raw_spin_lock_irqsave": 0, "_raw_spin_unlock_irqrestore": 0, "mutex_lock": 0, "mutex_unlock": 0}
SPECIAL = {"private_copy_to_user": lambda e: cu(e, "ctu"), "private_copy_from_user": lambda e: cu(e, "cfu"),
           "__copy_user": lambda e: cu(e, "__copy_user"), "memset": memset, "memcpy": memcpy,
           "private_vmalloc": vmalloc, "private_vfree": vfree, "regtrace_is_kernel_ptr": kptr}
CALLEES = {n.replace(".", "_") for n in """tx_isp_gamma_g_attr.isra.32 tisp_g_af_statis_attr tisp_g_ae_statis_attr
 tisp_g_coefft_wb tx_isp_awb_weight_g_attr.isra.40 tx_isp_ae_scence_g_attr.isra.44 tx_isp_autozoom_g_attr.isra.34
 tisp_g_af_metric_attr tx_isp_awb_attr_g_attr.isra.41 tisp_g_module_control tisp_g_antiflick tx_isp_mask_g_attr.isra.35
 tisp_get_csc_attr tx_isp_draw_g_attr.isra.38 tx_isp_osd_g_attr.isra.36 isp_frame_done_wait tisp_g_hldc_attr
 tx_isp_ae_weight_g_attr.isra.48 tisp_g_awb_global_statis_attr tiziano_isp_ccm_attr_g_ctrl.isra.31
 tx_isp_ae_g_explist.isra.56 tisp_ae_face_get tx_isp_module_ratio_g_attr.isra.50 tx_isp_statis_config_g_attr.isra.49
 tisp_get_wdr_output_mode tisp_g_ae_step tx_isp_ae_expoinfo_g_attr.isra.45 tisp_g_awb_statis_attr tisp_awb_face_get
 tx_isp_af_weight_g_attr.isra.39 tx_isp_single_osd_g_attr.isra.37 isp_printf
 t40_faceawb_get t40_az_get t40_csc_attr_get_user t40_ccm_attr_get_user regtrace_t40_g_attr_copy
 regtrace_t40_tuning_copy_awb_stats""".split()}
def mods(path):
    hle = dict(SPECIAL); hle.update({k: (lambda e, v=v: v) for k, v in SKIP_LOG.items()})
    e = KoEmu(path, hle=hle); e.path = path; hle = e.hle
    for nm in list(e.stubs): hle.setdefault(nm, rec(nm))
    for nm in ("isp_printf", "printk"): hle[nm] = rec(nm)
    fn = e.symaddr["tx_isp_core_ops_g_ctrl"]
    for name, addr in list(e.symaddr.items()):
        if "@" in name or addr == fn: continue
        n2 = name.replace(".", "_")
        if (n2 in CALLEES or n2 in SPECIAL) and addr not in e.stubname:
            e.stubname[addr] = n2; hle[n2] = SPECIAL.get(n2) or rec(n2)
    if a.unsafe and "t40_csc_unsafe" in e.symaddr: e.write(e.symaddr["t40_csc_unsafe"], struct.pack("<I", 1))
    return e
A = mods(a.a); B = mods(a.b)
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
bad = 0; total = 0; per = {}
rnd = random.Random(a.seed)
for cid in IDS:
    for k in range(a.n):
        seed = rnd.getrandbits(32); res = []
        for e in (A, B):
            rr = random.Random(seed); e.heap_reset()
            ti = e.alloc(0x40, b"\0" * 24 + P([0x80000000]) + b"\0" * 36); e.gp = ti
            sens = e.alloc(0x400, bytes(rr.getrandbits(8) for _ in range(0x400)))
            vin = rr.choice((0, 1))
            attr = e.alloc(0x100, bytes(rr.getrandbits(8) for _ in range(0x100)))
            sw = list(struct.unpack("<256I", e.read(sens, 0x400)))
            sw[(0x60 * vin + 0x170) // 4] = attr
            e.write(sens, P(sw))
            core = e.alloc(0x200, bytes(rr.getrandbits(8) for _ in range(0x200)))
            e.write(core + 0x10c, P([sens]))
            tun = e.alloc(0x80, bytes(rr.getrandbits(8) for _ in range(0x80))); e.write(tun, P([core]))
            usr = e.alloc(0x2000, bytes(rr.choice((0, 1, 2, 3, 9, rr.getrandbits(8))) for _ in range(0x2000)))
            val = usr if rr.random() < 0.9 else rr.choice((25, 0, 0x7ffffff0, 0x80000000))
            ctl = e.alloc(8, P([cid, val])); W["wire1"] = ctl + 4
            W["fail"] = rr.random() < 0.15
            rets = random.Random(seed ^ 0x5a5a)
            W["ret"] = lambda name, rets=rets: rets.choice((0, 0, 0, 0, 1, 0xffffffff)); W["rnd"] = rets
            e.write(STACK_TOP - 0x2000, b"\xa5" * 0x2000)   # same garbage both sides: a missing memset shows
            LOG[:] = []
            r = e.call("tx_isp_core_ops_g_ctrl", vin, tun, ctl, 0)
            res.append((r.stop, r.v0, list(LOG), e.read(HEAP, e.heap_ptr - HEAP)))
        total += 1
        if a.verbose: print("id %#x case %d calls %s" % (cid, k, [c[0] for c in res[0][2]]))
        (sa, va, la, ha), (sb, vb, lb, hb) = res
        # better than the OEM: a failed 0x8000022 getter frees its vmalloc block (the OEM leaks it)
        if cid == 0x8000022 and lb[-1:] and lb[-1][0] == "vfree" and not any(c[0] == "vfree" for c in la) \
                and la and la[-1][0] == "isp_printf" and b"get control failed" in la[-1][2][1]:
            lb = lb[:-1]
        if not (sa is None and sb is None and va == vb and la == lb and ha == hb):
            bad += 1; per[cid] = per.get(cid, 0) + 1
            if a.verbose or per[cid] <= 1:
                diff = [i for i in range(0, min(len(ha), len(hb)), 4) if ha[i:i + 4] != hb[i:i + 4]]
                fd = next(((x, y) for x, y in zip(la, lb) if x != y), (la[len(lb):len(lb) + 1], lb[len(la):len(la) + 1]))
                print("id %#x case %d: stop %s/%s v0 %#x/%#x calls %d/%d first diff %s heap words differ %d %s" % (
                    cid, k, sa, sb, va, vb, len(la), len(lb), str(fd)[:300], len(diff), [hex(x) for x in diff[:3]]))
print("oracle_t40_g_ctrl: %d mismatches in %d cases (%d ids); per id: %s" % (
    bad, total, len(IDS), " ".join("%#x:%d" % kv for kv in sorted(per.items()))))
sys.exit(1 if bad else 0)
