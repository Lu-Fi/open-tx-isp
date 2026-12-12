#!/usr/bin/env python3
"""oracle_t40_s_ctrl.py A.ko|A.o B.ko|B.o [--n 40] [--seed 539] [--ids all|vendor] [--unsafe]

openimp #539 (de-lift worker W2): T40 tx_isp_core_ops_s_ctrl, module A vs module B in Unicorn (vendor tx-isp-t40.ko
or our tx_isp_t40_recovered.o, Kbuild flags), every control id of the OEM switch plus unknown ids, channel 0 and 1,
--n cases per id.  World: tuning block (word 0 = core device), core (+0x10c sensor table, +0x80 sensor ioctl stub),
sensor table, user attribute buffer, all random; thread_info addr_limit 0x80000000 (our inline copy_from_user).
Every callee is trapped and logged with its arguments (stack attribute blocks by content, module strings by text,
heap pointers by offset); private_copy_from_user / __copy_user copy from the user buffer or fail (random).
Equal must be: return value, call log, every heap byte.  The stack is zeroed before each call.
--ids vendor skips the ids where the open driver deliberately differs (see the function comment); --unsafe sets
t40_csc_unsafe=1 in our module(s) so 0x8000080 / 0x8000096 take the OEM path.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, HEAP, STACK_TOP, BASE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_V1

ap = argparse.ArgumentParser(); ap.add_argument("a"); ap.add_argument("b")
ap.add_argument("--n", type=int, default=40); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--ids", default="all"); ap.add_argument("--unsafe", action="store_true")
ap.add_argument("--verbose", action="store_true"); ap.add_argument("--only", type=lambda x: int(x, 0))
a = ap.parse_args()
IDS = [0x8000000, 0x8000010, 0x8000012, 0x8000014, 0x8000021, 0x8000023, 0x8000024, 0x8000025, 0x8000026, 0x8000032,
       0x8000035, 0x8000054, 0x8000070, 0x8000071, 0x8000072, 0x8000073, 0x8000074, 0x8000077, 0x8000080, 0x8000081,
       0x8000092, 0x8000093, 0x8000094, 0x8000095, 0x8000096, 0x8000097, 0x8000098, 0x8000099, 0x800009a, 0x800009b,
       0x80000a0, 0x80000a1, 0x80000a2, 0x80000a4, 0x80000a5, 0x80000a6,
       0x8000001, 0x8000075, 0x8000078, 0x800009c, 0x80000a3, 0x80000a7, 0x18000077, 0x7ffffff, 0]
OPEN_ONLY = {0x8000014, 0x8000024, 0x8000035, 0x8000054, 0x8000077, 0x800009a, 0x80000a2}
if a.only is not None: IDS = [a.only]
if a.ids == "vendor": IDS = [i for i in IDS if i not in OPEN_ONLY]
if not a.unsafe and a.ids == "vendor": IDS = [i for i in IDS if i not in (0x8000080, 0x8000096)]
LOG = []; W = {}
def is_o(e): return e.path.endswith(".o")
def norm(e, v):
    v &= 0xffffffff
    if STACK_TOP - 0x2000 <= v < STACK_TOP: return ("stk", e.read(v, W.get("stk", 0)))
    if HEAP <= v < HEAP + 0x100000: return ("heap", v - HEAP)
    if BASE <= v < e.end:
        try:
            s = e.read(v, 80); s = s[:s.index(b"\0")] if b"\0" in s else s
            if s and all(32 <= c < 127 or c in (9, 10) for c in s): return ("str", s)
        except Exception: pass
        return ("mod", e.where(v).split("+")[0])
    return v
ARITY = {"tx_isp_mask_s_attr_isra_9": 3, "tx_isp_osd_s_attr_isra_10": 3, "tx_isp_draw_s_attr_isra_12": 3,
         "tx_isp_switch_bin_isra_22": 3, "tisp_s_antiflick": 3, "sensor_ioctl": 3, "isp_frame_done_wait": 4,
         "tisp_lsc_hvflip": 5, "t40_osd_counter": 3}
# attribute block size per callee (stack block compared by content; output blocks and others by kind only)
STK = {"tisp_s_hldc_attr": 10, "tisp_s_fixed_contrast_attr": 3, "tisp_s_coefft_wb": 6, "tisp_s_ccm_attr": 0x28,
       "tisp_set_csc_attr": 0x5c, "tisp_s_ae_scence_attr": 0x34, "tisp_ae_face_set": 0x18, "tisp_awb_face_set": 0x18,
       "tisp_s_osd_single_attr": 0x2c, "tisp_set_scaler_level_control": 0xc, "tisp_s_antiflick": 8,
       "isp_frame_done_wait": 8, "sensor_ioctl": 8, "tisp_s_autozoom_control": 0x3c, "tisp_s_ae_step": 4,
       "tisp_set_wdr_output_mode": 4}
def rec(name):
    def f(e):
        sp = e.get_reg(UC_MIPS_REG_SP); st = struct.unpack("<3I", e.read(sp + 16, 12))
        args = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)] + list(st)
        if name in ("isp_printf", "printk"):
            fmt = norm(e, args[1 if name == "isp_printf" else 0]); n = (1 if name == "isp_printf" else 0) + 1
            n += fmt[1].count(b"%") if isinstance(fmt, tuple) and fmt[0] == "str" else 0
        else:
            n = ARITY.get(name, 2)
        W["stk"] = STK.get(name, 0)
        LOG.append((name,) + tuple(norm(e, x) for x in args[:n])); W["stk"] = 0
        if name == "tisp_g_module_control":         # output word
            e.write(args[1], struct.pack("<I", W["rnd"].getrandbits(32)))
        return W["ret"](name)
    return f
def cfu_any(e, inline):
    dst, src, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2))
    fail = W["fail"] or not (HEAP <= src and src + n <= e.heap_ptr)
    if not fail: e.write(dst, e.read(src, n))
    LOG.append(("cfu", "stk" if STACK_TOP - 0x2000 <= dst < STACK_TOP else norm(e, dst), src - HEAP, n, fail))
    left = n if fail else 0
    if inline:      # __copy_user (asm call of the inline copy_from_user): bytes left in a2, v0/v1 preserved
        e.set_reg(UC_MIPS_REG_A2, left)
        return (e.get_reg(UC_MIPS_REG_V0), e.get_reg(UC_MIPS_REG_V1))
    return left
def memset(e):
    d, c, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)); e.write(d, bytes([c & 0xff]) * n); return d
def memcpy(e):
    d, s, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)); e.write(d, e.read(s, n)); return d
SKIP_LOG = {"_raw_spin_lock_irqsave": 0, "_raw_spin_unlock_irqrestore": 0, "mutex_lock": 0, "mutex_unlock": 0}
def mods(path):
    hle = {"private_copy_from_user": lambda e: cfu_any(e, False), "__copy_user": lambda e: cfu_any(e, True), "memset": memset, "memcpy": memcpy}
    hle.update({k: (lambda e, v=v: v) for k, v in SKIP_LOG.items()})
    e = KoEmu(path, hle=hle); e.path = path; hle = e.hle
    for nm in list(e.stubs): hle.setdefault(nm, rec(nm))
    for nm in ("isp_printf", "printk"): hle[nm] = rec(nm)
    fn = e.symaddr["tx_isp_core_ops_s_ctrl"]
    # trap every function the dispatcher calls (relocations inside its section / range)
    for name, addr in list(e.symaddr.items()):
        if "@" in name or addr == fn: continue
        n2 = name.replace(".", "_")
        if n2 in CALLEES and addr not in e.stubname:
            e.stubname[addr] = n2; hle[n2] = rec(n2)
    hle["SENSOR_IOCTL"] = rec("sensor_ioctl")
    if a.unsafe and "t40_csc_unsafe" in e.symaddr: e.write(e.symaddr["t40_csc_unsafe"], struct.pack("<I", 1))
    return e
CALLEES = {n.replace(".", "_") for n in """tisp_hv_flip_enable tx_isp_awb_attr_s_attr.isra.15 tisp_s_osd_single_attr
 tisp_set_scaler_level_control tisp_set_bcsh_hue tisp_set_sharpness tisp_s_antiflick tx_isp_ae_weight_s_attr.isra.18
 tx_isp_switch_bin.isra.22 tx_isp_mask_s_attr.isra.9 tisp_s_ccm_attr tisp_s_hldc_attr tisp_s_coefft_wb
 tx_isp_af_weight_s_attr.isra.13 tisp_set_brightness tx_isp_draw_s_attr.isra.12 isp_frame_done_wait
 tisp_s_fixed_contrast_attr tx_isp_ae_s_explist.isra.28 tx_isp_module_ratio_s_attr.isra.7 tisp_s_autozoom_control
 tx_isp_awb_weight_s_attr.isra.14 tisp_set_contrast tisp_g_module_control tisp_set_fps tisp_ae_face_set
 tx_isp_ae_expoinfo_s_attr.isra.17 tisp_s_module_control tx_isp_osd_s_attr.isra.10 tx_isp_gamma_s_attr.isra.6
 tisp_set_wdr_output_mode tisp_lsc_hvflip tisp_s_ae_step tisp_s_ae_scence_attr tisp_awb_face_set tisp_set_saturation
 tx_isp_statis_config_s_attr.isra.19 tisp_set_csc_attr isp_printf t40_ccm_attr_set_user t40_csc_attr_set_user
 t40_osd_counter regtrace_t40_frame_3a_target_eff t40_sensor_flip_apply t40_az_set""".split()}
A = mods(a.a); B = mods(a.b)
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
bad = 0; total = 0; per = {}
rnd = random.Random(a.seed)
for cid in IDS:
    for k in range(a.n * (10 if cid == 0x8000073 else 1)):      # hvflip: 9 modes x sensor with / without flip
        seed = rnd.getrandbits(32); res = []
        for e in (A, B):
            rr = random.Random(seed); e.heap_reset()
            ti = e.alloc(0x40, b"\0" * 24 + P([0x80000000]) + b"\0" * 36); e.gp = ti
            sens = e.alloc(0x400, bytes(rr.getrandbits(8) for _ in range(0x400)))
            vin = rr.choice((0, 1))
            sw = list(struct.unpack("<256I", e.read(sens, 0x400)))
            sw[(0x60 * vin + 0x194) // 4] = rr.choice((0, 1, 1, 2))                      # shvflip
            if rr.random() < 0.3: sw[(0x60 * vin + 0x180) // 4] = 25                   # fps unchanged case
            e.write(sens, P(sw))
            core = e.alloc(0x200, bytes(rr.getrandbits(8) for _ in range(0x200)))
            e.write(core + 0x10c, P([sens]))
            e.write(core + 0x80, P([rr.choice((0, e._stub("SENSOR_IOCTL"), e._stub("SENSOR_IOCTL")))]))
            tun = e.alloc(0x80, bytes(rr.getrandbits(8) for _ in range(0x80))); e.write(tun, P([core]))
            usr = e.alloc(0x60, bytes(rr.choice((0, 1, 2, 3, 4, 5, 6, 7, 8, 9, rr.getrandbits(8))) for _ in range(0x60)))
            if rr.random() < (0.95 if cid == 0x8000073 else 0.6): e.write(usr, P([rr.randrange(10)]))   # small first word (modes)
            val = usr if rr.random() < 0.8 else rr.choice((25, 30, 0, 1, 7))
            ctl = e.alloc(8, P([cid, val]))
            W["fail"] = rr.random() < 0.15
            rets = random.Random(seed ^ 0x5a5a)
            W["ret"] = lambda name, rets=rets: rets.choice((0, 0, 0, 1, 0xffffffff, 0xfffffdfd)); W["rnd"] = rets
            e.write(STACK_TOP - 0x2000, b"\0" * 0x2000)
            LOG[:] = []
            r = e.call("tx_isp_core_ops_s_ctrl", vin, tun, ctl, 0)
            e.write(core + 0x80, P([0]))                     # stub addresses differ between modules
            res.append((r.stop, r.v0, list(LOG), e.read(HEAP, e.heap_ptr - HEAP)))
        total += 1
        if a.verbose: print("id %#x case %d calls %s" % (cid, k, [c[0] for c in res[0][2]]))
        (sa, va, la, ha), (sb, vb, lb, hb) = res
        if not (sa is None and sb is None and va == vb and la == lb and ha == hb):
            bad += 1; per[cid] = per.get(cid, 0) + 1
            if a.verbose or per[cid] <= 1:
                diff = [i for i in range(0, min(len(ha), len(hb)), 4) if ha[i:i + 4] != hb[i:i + 4]]
                print("id %#x case %d: stop %s/%s v0 %#x/%#x calls %d/%d first diff %s heap words differ %d %s" % (
                    cid, k, sa, sb, va, vb, len(la), len(lb),
                    next(((x, y) for x, y in zip(la, lb) if x != y), (la[len(lb):len(lb) + 1], lb[len(la):len(la) + 1])),
                    len(diff), [hex(x) for x in diff[:3]]))
print("oracle_t40_s_ctrl: %d mismatches in %d cases (%d ids); per id: %s" % (
    bad, total, len(IDS), " ".join("%#x:%d" % kv for kv in sorted(per.items()))))
sys.exit(1 if bad else 0)
