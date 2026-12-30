#!/usr/bin/env python3
"""oracle_t21_oem_small.py VENDOR_T21_KO OUR_T21_O [--n 2000] [--seed 539] [--only a,b]

openimp #539 (de-lift translator tr-fableF-1222): small vendor functions of tx-isp-t21.ko against our readable
OEM-layer rewrites (OUR_T21_O = a build of tx_isp_t21_recovered.c) in Unicorn, same random state on both sides:
  log2     tisp_log2_int_to_fixed (0xc6d4)          L_tisp_log2_int_to_fixed: v0 for (val, precision, out_precision)
  target   tisp_ae_target (0x2a750)                 L_tisp_ae_target with the brightness compensation neutral (128):
                                                    v0 for (ev, 10 EV points, 10 targets, q); once more with a random
                                                    brightness / AeComp: the vendor v0 scaled (beyond vendor)
  adrget   tiziano_adr_get_data (0x26cd8)           L_tiziano_adr_get_data: adr_hist / adr_block_hist / adr_block_y
  adrirq   tiziano_adr_interrupt_static (0x26e20)   L_...: register read, cache sync and event log + the ADR objects
  defogirq tiziano_defog_interrupt_static (0x24bb8) L_...: the same with the six defog statistics objects
  deflick  tiziano_deflicker_expt (0x2c6b0)         L_...: the 120-entry table (+ guard words), *nodes, _flicker_t,
                                                    trig_deflick; fix_point_div_32 / mult3_32 run for real
  setag    tisp_set_ag_func (0x2be88)               L_...: _ae_reg, _ae_result, tisp_ae_ctrls, ag_new, dg_new, ftune and
                                                    the sensor gain calls (trapped: a per-case gain model)
  antiflick tisp_s_antiflick (0x30034)              L_...: v0, flicker_hz, the anti-flicker words of tparams /
                                                    tparams_day / tparams_night and the calls (trapped:
                                                    tiziano_deflicker_expt_tune, tisp_ae_param_array_set, isp_printf)
Trapped on both sides and logged: system_reg_read (returns the case's "filled buffer" word), dma_cache_sync
(buffer offset, length, direction), tisp_event_push (word 2 = the event id; the other words are stack garbage in the
vendor code and not   aeinit   tiziano_ae_init (0x2d2a8)                L_...: v0, the AE objects (histograms, _ae_parameter, _exp_parameter,
                                                    tisp_ae_ctrls, ae_ctrls, ftune, ae_first, min_it, the anti-flicker
                                                    table) and the calls (trapped: tiziano_ae_params_refresh,
                                                    tiziano_ae_set_hardware_param, tisp_set_sensor_integration_time /
                                                    _analog_gain, system_reg_write_ae, system_irq_func_set,
                                                    tisp_event_set_cb, isp_printf; tisp_math_exp2, fix_point_mult3_32
                                                    and tiziano_deflicker_expt run for real)
  div32    fix_point_div_32 (0xc390)                L_fix_point_div_32: v0 and v1 (the 64-bit shifted quotient) for (q, a, b),
                                                    b != 0
  aesmin   tisp_ae_s_min (0x2ba8c), setit tisp_set_sensor_integration_time (0x294c0), regwae system_reg_write_ae
           (0x2c874), lscgain tisp_lsc_gain_update (0x17ce0), ccmlut tiziano_ccm_lut_parameter (0x19f40), ctrlsupd
           tisp_ae_ctrls_update (0x2c020), setfps tisp_set_fps (0x2f8f4), hilight tisp_g_Hilightdepress (0x30298),
           zonect func_zone_ct_weight (0x1136c), awbstat JZ_Isp_Get_Awb_Statistics (0xf334), intp tisp_simple_intp
           (0xc65c): v0, the objects each one writes and its calls (trapped: system_reg_write, jz_isp_lsc_ct,
           tisp_ae_param_array_get, the sensor callbacks behind sensor_ctrl words 23 / 32 = a heap stub)
  sroi / szone / saf / groi / gzone / gaf   apical_isp_{ae_s_roi,ae_zone_weight_s_attr,af_weight_s_attr,ae_g_roi,
           ae_zone_weight_g_attr,af_weight_g_attr}.isra.N (0x3888 .. 0x4e68): v0 and the calls (private_kmalloc with
           an optional failure, private_copy_from_user / _to_user with the bytes, the tisp_[sg]_*_weight call with
           the 225 weight words, private_kfree, isp_printf); ours: the heap copy of the stock frame is not logged
compared).  A fix_point_div_32 call with a zero divisor (vendor divu by zero) is counted as div0 and not compared.
target: a zero EV span is a vendor divu by zero (undefined, counted as div0, not
compared).  Every vendor instruction of the five functions must run, except tisp_ae_target + 0x74 (segment 0 when
no segment holds the EV: unreachable, between ev[0] << q < ev and ev < ev[9] << q one always does) and
tiziano_ae_init + 0x158..0x174 (the "set integration time failed" exit: the vendor tisp_set_sensor_integration_time
always returns 0, and GCC drops the branch from our build for the same reason).  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA, UC_MIPS_REG_SP

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--only", default="")
a = ap.parse_args()
M32 = 0xffffffff
def r32(e, ad): return struct.unpack("<I", e.read(ad, 4))[0]
LOG = {}; RET = {}

def trap(e, name):
    def h(uc, addr, size, ud):
        if name in RET.get("notrap", ()): return        # the function under test runs for real
        g = e.get_reg; x = [g(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]; v = 0
        if name == "system_reg_read": LOG[id(e)].append(("rd", x[0])); v = RET["filled"]
        elif name == "tisp_event_push": LOG[id(e)].append(("ev", struct.unpack("<I", e.read(x[0] + 8, 4))[0]))
        elif name == "again": v = RET["again"](x[0]); LOG[id(e)].append(("again", x[0]))
        elif name == "dgain": v = RET["dgain"](x[0]); LOG[id(e)].append(("dgain", x[0]))
        elif name == "expt_tune": LOG[id(e)].append(("tune",) + tuple(x))
        elif name == "param_set":
            ln = struct.unpack("<I", e.read(x[2], 4))[0]; LOG[id(e)].append(("set", x[0], e.read(x[1], min(ln, 64)), ln))
        elif name in ("refresh", "hwparam"): LOG[id(e)].append((name,))
        elif name == "it": LOG[id(e)].append(("it", x[0])); v = RET["it"]
        elif name == "regw_ae": LOG[id(e)].append(("regw_ae",) + tuple(x[:3]))
        elif name in ("irqset", "evcb"): LOG[id(e)].append((name, x[0], FNAME[id(e)].get(x[1], x[1])))
        elif name == "isp_printf":
            def cs(p):
                try: return e.read(p, 64).split(b"\0")[0]
                except Exception: return None
            npf = (cs(x[1]) or b"").count(b"%")      # arguments after the format
            LOG[id(e)].append(("printf", x[0], cs(x[1]), cs(x[2]) if npf > 0 else 0, x[3] if npf > 1 else 0, struct.unpack("<I", e.read(g(UC_MIPS_REG_SP) + 16, 4))[0] if npf > 2 else 0))
        elif name == "regw": LOG[id(e)].append(("regw", x[0], x[1]))
        elif name == "lsc_ct": LOG[id(e)].append(("lsc_ct", r32(e, e.addr("lsc_gain_old")), r32(e, e.addr("gain_no_change"))))
        elif name == "param_get":
            LOG[id(e)].append(("get", x[0])); e.write(x[1], RET["par"]); e.write(x[2], struct.pack("<I", RET["parlen"]))
        elif name == "sensor_cb": LOG[id(e)].append(("sensor", x[0], x[1] - e.addr("sensor_ctrl") if RET.get("cb_ptr") else x[1])); v = RET.get("cb_ret", 0)
        elif name == "kmalloc":
            if x[0] == 900:
                v = 0 if RET["oom"] else POOL[id(e)]; LOG[id(e)].append(("kmalloc", x[0], x[1], bool(v)))
            else: v = POOL[id(e)] + 0x1000       # ours: lift_frame_alloc (heap copy of the stock frame)
        elif name == "kfree":
            if x[0] != POOL[id(e)] + 0x1000: LOG[id(e)].append(("kfree", x[0] == POOL[id(e)]))
        elif name == "from_user":
            LOG[id(e)].append(("from_user", x[1] - BUF[id(e)], x[2])); e.write(x[0], e.read(x[1], x[2]))
        elif name == "to_user": LOG[id(e)].append(("to_user", x[0] - BUF[id(e)], e.read(x[1], x[2]), x[2]))
        elif name.startswith("wset:"): LOG[id(e)].append((name, x[0] == POOL[id(e)], e.read(x[0], 900))); v = RET["wret"]
        elif name.startswith("wget:"): LOG[id(e)].append((name, x[0] == POOL[id(e)])); e.write(x[0], RET["wdata"]); v = RET["wret"]
        elif name == "div32":
            if x[2] == 0: RET["div0"] = True
            return
        e.set_reg(UC_MIPS_REG_V0, v & M32); e.set_reg(UC_MIPS_REG_PC, g(UC_MIPS_REG_RA))
    return h
def hook(e, name, tag=None):
    ad = e.symaddr.get(name, e.stubs.get(name))
    if ad is None: sys.exit("%s: no symbol %s" % (e.f.name, name))
    e.uc.hook_add(UC_HOOK_CODE, trap(e, tag or name), None, ad, ad)
def sync(e):       # kernel import on both sides: HLE
    g = e.get_reg; LOG[id(e)].append(("sync", g(UC_MIPS_REG_A0), g(UC_MIPS_REG_A1) - BUF[id(e)], g(UC_MIPS_REG_A2), g(UC_MIPS_REG_A3))); return 0
V = KoEmu(a.vendor, max_insns=200_000, hle={"dma_cache_sync": sync}); O = KoEmu(a.ours, max_insns=200_000, hle={"dma_cache_sync": sync})
BUF = {}
for e in (V, O):
    LOG[id(e)] = []; BUF[id(e)] = e.alloc(0x4000, bytes(0x4000), align=0x1000)
    for nm in ("system_reg_read", "tisp_event_push", "isp_printf"): hook(e, nm)
    L = "" if e is V else "L_"
    hook(e, L + "tisp_set_sensor_analog_gain", "again"); hook(e, L + "tisp_set_sensor_digital_gain", "dgain")
    hook(e, L + "tiziano_deflicker_expt_tune", "expt_tune"); hook(e, L + "tisp_ae_param_array_set", "param_set")
    hook(e, L + "tiziano_ae_params_refresh", "refresh"); hook(e, L + "tiziano_ae_set_hardware_param", "hwparam")
    hook(e, L + "tisp_set_sensor_integration_time", "it"); hook(e, L + "system_reg_write_ae", "regw_ae")
    hook(e, "system_irq_func_set", "irqset"); hook(e, "tisp_event_set_cb", "evcb")
    hook(e, "system_reg_write", "regw"); hook(e, L + "jz_isp_lsc_ct", "lsc_ct"); hook(e, L + "tisp_ae_param_array_get", "param_get")
    for nm, tag in (("private_kmalloc", "kmalloc"), ("private_kfree", "kfree"), ("private_copy_from_user", "from_user"), ("private_copy_to_user", "to_user")): hook(e, nm, tag)
    for nm in ("s_aeroi", "s_aezone", "s_af"): hook(e, L + "tisp_%s_weight" % nm, "wset:" + nm)
    for nm in ("g_aeroi", "g_aezone", "g_af"): hook(e, L + "tisp_%s_weight" % nm, "wget:" + nm)
hook(V, "fix_point_div_32", "div32")
POOL = {}; CB = {}
for e in (V, O):
    POOL[id(e)] = e.alloc(0x2000, bytes(0x2000), align=0x1000)
    CB[id(e)] = e.alloc(16, struct.pack("<2I", 0x03e00008, 0))      # sensor callback stub: jr ra; nop
    e.uc.hook_add(UC_HOOK_CODE, trap(e, "sensor_cb"), None, CB[id(e)], CB[id(e)])
FNAME = {id(e): {e.symaddr[n]: n for n in ("ae_interrupt_hist", "ae_interrupt_static", "tisp_ae_process")} for e in (V, O)}
ARG = {id(e): e.alloc(128, bytes(128)) for e in (V, O)}
ADR = (("adr_hist", 2048), ("adr_block_hist", 400), ("adr_block_y", 80))
DEFOG = tuple((n, 800) for n in ("defog_meam_block_r", "defog_meam_block_g", "defog_meam_block_b", "defog_meam_block_y",
                                 "defog_variance_block", "defog_detial_block"))
FN = dict(log2=("tisp_log2_int_to_fixed", 0x104), target=("tisp_ae_target", 0x130), adrget=("tiziano_adr_get_data", 0x148),
          adrirq=("tiziano_adr_interrupt_static", 0x174), defogirq=("tiziano_defog_interrupt_static", 0x174),
          aesmin=("tisp_ae_s_min", 0x64), setit=("tisp_set_sensor_integration_time", 0x60), regwae=("system_reg_write_ae", 0x70),
          lscgain=("tisp_lsc_gain_update", 0x84), ccmlut=("tiziano_ccm_lut_parameter", 0xac), ctrlsupd=("tisp_ae_ctrls_update", 0xc0),
          setfps=("tisp_set_fps", 0xd4), hilight=("tisp_g_Hilightdepress", 0xa4), zonect=("func_zone_ct_weight", 0x108),
          awbstat=("JZ_Isp_Get_Awb_Statistics", 0x120), intp=("tisp_simple_intp", 0x78),
          sroi=("apical_isp_ae_s_roi.isra.45", 0x158), szone=("apical_isp_ae_zone_weight_s_attr.isra.50", 0x158), saf=("apical_isp_af_weight_s_attr.isra.54", 0x158),
          groi=("apical_isp_ae_g_roi.isra.64", 0x134), gzone=("apical_isp_ae_zone_weight_g_attr.isra.70", 0x134), gaf=("apical_isp_af_weight_g_attr.isra.74", 0x134),
          div32=("fix_point_div_32", 0x98), deflick=("tiziano_deflicker_expt", 0x188), aeinit=("tiziano_ae_init", 0x37c), setag=("tisp_set_ag_func", 0x198), antiflick=("tisp_s_antiflick", 0x1d4))
only = [x for x in a.only.split(",") if x] or list(FN)
cov = {}
DEADINSN = dict(target=1, aeinit=8)     # see the docstring
for k in only:
    ad = V.addr(FN[k][0]); s = set(); cov[k] = s
    V.uc.hook_add(UC_HOOK_CODE, lambda uc, p, sz, ud, s=s: s.add(p), None, ad, ad + FN[k][1] - 4)
def words(e, name, ws): e.write(e.addr(name), struct.pack("<%dI" % len(ws), *ws))
def objs(e, lst): return b"".join(e.read(e.addr(n), sz) for n, sz in lst)
def fill(rnd, lst):
    for n, sz in lst:
        d = rnd.randbytes(sz)
        for e in (V, O): e.write(e.addr(n), d)
for nm, v in (("ae_compensation", 128), ("t21_ae_comp_user", 128)): words(O, nm, [v])

def c_log2(rnd, n):
    kb = rnd.randrange(32)
    val = rnd.choice((0, 1, 2, 3, 0xffff, 0x10000, 0x8000, 0x7fffffff, 0x80000000, M32, 1 << kb, 1 << kb, (1 << kb) - 1,
                      1 << kb | rnd.getrandbits(kb), rnd.getrandbits(rnd.randrange(1, 33)), rnd.getrandbits(32), rnd.getrandbits(32)))
    p = rnd.choice((rnd.randrange(0, 17), rnd.randrange(0, 17), rnd.randrange(0, 40), rnd.getrandbits(32)))
    o = rnd.choice((rnd.randrange(0, 16), rnd.randrange(0, 16), rnd.randrange(0, 40), rnd.getrandbits(32)))
    rv = V.call("tisp_log2_int_to_fixed", val, p, o, rnd.getrandbits(32)); ro = O.call("L_tisp_log2_int_to_fixed", val, p, o, 0, stack_args=(ARG[id(O)],))
    return (rv.stop, rv.v0), (ro.stop, ro.v0), "val=%#x p=%#x o=%#x" % (val, p, o)

def comp_scale(target, br, us):
    """beyond vendor: brightness x AeComp / 128 on the vendor target, 128 = the vendor value itself"""
    c = min((br * us + 64) // 128, 255)
    return target if c == 128 or not target else min(max((target * max(c, 16) + 64) // 128, 1), 255)

def c_target(rnd, n):
    q = rnd.choice((0, 8, 10, 10, 10, 16, rnd.randrange(32)))
    k = rnd.randrange(8); bits = rnd.choice((8, 12, 16, 20)) if q < 12 else rnd.choice((4, 8, 12))
    ev = [rnd.getrandbits(bits) for _ in range(10)]
    if k < 4: ev.sort()
    if k == 2: j = rnd.randrange(9); ev[j + 1] = ev[j]         # a zero span
    if k == 1: ev.reverse()
    if k == 7: ev = [rnd.getrandbits(32) for _ in range(10)]
    if k in (5, 6): ev = [rnd.getrandbits(4) for _ in range(10)]            # unsorted with many equal points
    at = [rnd.getrandbits(rnd.choice((8, 8, 16, 32))) for _ in range(10)]
    if rnd.randrange(3) == 0:           # neighbouring targets equal or one apart
        for j in range(1, 10): at[j] = (at[j - 1] + rnd.choice((0, 1, -1, 1, -1, rnd.randrange(-40, 40)))) & M32
    pick = rnd.randrange(8)
    cur = (ev[rnd.randrange(10)] << q) & M32 if pick < 3 else (rnd.randrange(ev[0], ev[9] + 1) << q | rnd.getrandbits(q)) & M32 if pick < 6 and ev[0] <= ev[9] else rnd.getrandbits(32)
    # model of the segment search, only to find the undefined zero-span case
    sh = lambda x: (x << q) & M32
    div0 = False
    if sh(ev[0]) < cur and cur < sh(ev[9]):
        seg = next((i for i in range(9) if sh(ev[i]) <= cur <= sh(ev[i + 1])), 0)
        div0 = ev[seg] == ev[seg + 1]
    if div0: return None
    for e in (V, O): e.write(ARG[id(e)], struct.pack("<20I", *(ev + at)))
    rv = V.call("tisp_ae_target", cur, ARG[id(V)], ARG[id(V)] + 40, q)
    ro = O.call("L_tisp_ae_target", cur, ARG[id(O)], ARG[id(O)] + 40, q, stack_args=(ARG[id(O)] + 96,))
    # the same call with a brightness / AeComp set: ours is the vendor target, scaled (tx_isp_t21_ae_comp.h)
    br, us = rnd.choice(((128, rnd.randrange(256)), (rnd.randrange(256), 128), (rnd.randrange(256), rnd.randrange(256))))
    words(O, "ae_compensation", [br]); words(O, "t21_ae_comp_user", [us])
    rc = O.call("L_tisp_ae_target", cur, ARG[id(O)], ARG[id(O)] + 40, q, stack_args=(ARG[id(O)] + 96,))
    words(O, "ae_compensation", [128]); words(O, "t21_ae_comp_user", [128])
    return (rv.stop, rv.v0, rv.stop, comp_scale(rv.v0, br, us)), (ro.stop, ro.v0, rc.stop, rc.v0), "cur=%#x q=%d ev=%s at=%s comp=%d/%d" % (cur, q, ev, at, br, us)

def stat_case(rnd, lst):
    fill(rnd, lst); d = rnd.randbytes(0x4000)
    if rnd.randrange(8) == 0: d = bytes([rnd.choice((0, 0xff))]) * 0x4000
    for e in (V, O): e.write(BUF[id(e)], d); LOG[id(e)].clear()

def c_adrget(rnd, n):
    stat_case(rnd, ADR); off = rnd.choice((0, 0x1000, 0x2000, 0x3000, 8 * rnd.randrange(0x600)))
    rv = V.call("tiziano_adr_get_data", BUF[id(V)] + off); ro = O.call("L_tiziano_adr_get_data", BUF[id(O)] + off, 0, 0, 0, stack_args=(ARG[id(O)],))
    return (rv.stop, objs(V, ADR)), (ro.stop, objs(O, ADR)), "off=%#x" % off

def irq(rnd, vfn, lst, w):
    stat_case(rnd, lst); phys = rnd.choice((rnd.getrandbits(32) & ~0xfff, rnd.getrandbits(32), 0, 0xfffff000, 0xffffe800))
    k = rnd.randrange(10)
    RET["filled"] = (phys + 0x1000 * k) & M32 if k < 4 else (phys + rnd.choice((0x4000, 0x800, 0xfffff000, 1))) & M32 if k < 8 else rnd.getrandbits(32)
    for e in (V, O):
        ti = bytearray(rnd.randbytes(80) if e is V else V.read(V.addr("tispinfo"), 80))
        ti[4 * w:4 * w + 8] = struct.pack("<2I", BUF[id(e)], phys); e.write(e.addr("tispinfo"), ti)
    rv = V.call(vfn); ro = O.call("L_" + vfn, 0, 0, 0, 0, stack_args=(ARG[id(O)],))
    return (rv.stop, rv.v0, tuple(LOG[id(V)]), objs(V, lst)), (ro.stop, ro.v0, tuple(LOG[id(O)]), objs(O, lst)), "phys=%#x filled=%#x" % (phys, RET["filled"])
def c_adrirq(rnd, n): return irq(rnd, "tiziano_adr_interrupt_static", ADR, 12)
def c_defogirq(rnd, n): return irq(rnd, "tiziano_defog_interrupt_static", DEFOG, 15)

def sym(e, name): return e.addr(name if e is V else ONAME.get(name, name))
ONAME = dict(ag_new="oem_ag_new", dg_new="oem_dg_new", tiziano_linear_value="oem_tiziano_linear_value")
LUT = {id(e): e.alloc(4 * 136, bytes(4 * 136)) for e in (V, O)}

def c_deflick(rnd, n):
    k = rnd.randrange(10)
    hz = rnd.choice((50, 60, 50, 60, 100, 120, 25, 1, rnd.randrange(1, 400))) if k < 8 else rnd.getrandbits(rnd.choice((8, 15, 32)))
    num, den = rnd.choice((25, 30, 15, 20, 12, 10, 5, 1, 60, 120, rnd.randrange(1, 300))), rnd.choice((1, 1, 1, 2, 1000, 200, rnd.randrange(1, 300)))
    fps = num << 16 | den if k != 8 else rnd.getrandbits(32)
    vts = rnd.choice((1125, 1350, 2250, 750, 0xffff, rnd.getrandbits(16), rnd.getrandbits(32)))
    hts = rnd.getrandbits(rnd.choice((16, 32)))
    g = rnd.randbytes(4 * 136); nd = rnd.getrandbits(32); fl = rnd.randbytes(16); RET["div0"] = False; r = []
    for e in (V, O):
        e.write(LUT[id(e)], g); e.write(ARG[id(e)], struct.pack("<8I", 0, 0, 0, 0, LUT[id(e)] + 32, ARG[id(e)] + 64, 0, 0))
        e.write(ARG[id(e)] + 64, struct.pack("<I", nd)); e.write(e.addr("_flicker_t"), fl); e.write(e.addr("trig_deflick"), struct.pack("<I", rnd.getrandbits(2) if e is V else r32(V, V.addr("trig_deflick"))))
    rv = V.call("tiziano_deflicker_expt", hz, fps, vts, hts, stack_args=(LUT[id(V)] + 32, ARG[id(V)] + 64))
    ro = O.call("L_tiziano_deflicker_expt", hz, fps, vts, hts, stack_args=(ARG[id(O)],))
    if RET["div0"]: return None
    for e, x in ((V, rv), (O, ro)): r.append((x.stop, e.read(LUT[id(e)], 4 * 136), r32(e, ARG[id(e)] + 64), e.read(e.addr("_flicker_t"), 16), r32(e, e.addr("trig_deflick"))))
    return r[0], r[1], "hz=%d fps=%#x vts=%#x" % (hz, fps, vts)

def c_setag(rnd, n):
    k = rnd.randrange(12); q = 10 if k < 9 else rnd.randrange(0, 20)
    gain = lambda: rnd.choice((1 << q, rnd.randrange(1 << q, 64 << q) if q else rnd.randrange(1, 64), rnd.getrandbits(rnd.choice((8, 16, 24, 32)))))
    last = [rnd.getrandbits(32) for _ in range(8)]; reg = [rnd.getrandbits(32) for _ in range(8)]
    reg[1], reg[3] = gain(), gain(); same = rnd.randrange(4)
    last[1] = reg[1] if same & 1 else gain(); last[3] = reg[3] if same & 2 else gain()
    ctrls = [rnd.getrandbits(32) for _ in range(16)]; ctrls[0] = rnd.choice((0, 0, 0, 1, rnd.getrandbits(32))); ctrls[1], ctrls[2], ctrls[4] = gain(), gain(), gain()
    expp = [rnd.getrandbits(32) for _ in range(8)]; expp[4] = rnd.choice((1 << q, 4 << q, 32 << q, M32, gain(), 0))
    ft = rnd.choice((0, 0, 1, 1, 2, rnd.getrandbits(32))); an, dn = gain(), gain()
    am, dm = rnd.choice((0, 0x3f, 0xff, 0x3ff, M32)), rnd.choice((0, 0, 0x3f, 0x3ff, M32)); kk = rnd.randrange(4)
    RET["again"] = lambda x: (x & ~am & M32) or 1 if kk else (x + am) & M32
    RET["dgain"] = lambda x: (x & ~dm & M32) or 1 if kk != 1 else 1 << q
    RET["div0"] = False; r = []
    for e in (V, O):
        b = ARG[id(e)]; LOG[id(e)].clear()      # b: stack words 0..15 | +64 exp | +96 last | +128.. via LUT block
        t = LUT[id(e)]
        e.write(t, struct.pack("<8I", *expp) + struct.pack("<8I", *last) + struct.pack("<8I", *reg) + struct.pack("<I", q))
        e.write(sym(e, "tisp_ae_ctrls"), struct.pack("<16I", *ctrls)); e.write(sym(e, "ftune"), struct.pack("<I", ft))
        e.write(sym(e, "ag_new"), struct.pack("<I", an)); e.write(sym(e, "dg_new"), struct.pack("<I", dn))
    sa = lambda e: [LUT[id(e)] + 32, LUT[id(e)] + 64] + [rnd.getrandbits(1) for _ in range(7)] + [LUT[id(e)] + 96] + [0, 0, 0]
    st = rnd.getstate(); rv = V.call("tisp_set_ag_func", LUT[id(V)], 1, 2, 3, stack_args=sa(V)[:13])
    rnd.setstate(st); w = [0, 0, 0, 0] + sa(O); O.write(ARG[id(O)], struct.pack("<%dI" % len(w), *w))
    ro = O.call("L_tisp_set_ag_func", LUT[id(O)], 1, 2, 3, stack_args=(ARG[id(O)],))
    if RET["div0"]: return None
    for e, x in ((V, rv), (O, ro)):
        r.append((x.stop, e.read(LUT[id(e)], 100), e.read(sym(e, "tisp_ae_ctrls"), 64), r32(e, sym(e, "ftune")), r32(e, sym(e, "ag_new")), r32(e, sym(e, "dg_new")), tuple(LOG[id(e)])))
    return r[0], r[1], "q=%d ft=%#x ctrl0=%#x reg=%#x/%#x last=%#x/%#x max=%#x" % (q, ft, ctrls[0], reg[3], reg[1], last[3], last[1], expp[4])

def c_antiflick(rnd, n):
    hz = rnd.choice((0, 50, 60, 50, 60, 0, 49, 51, 59, 61, 100, rnd.getrandbits(8), rnd.getrandbits(32)))
    si = rnd.randbytes(76); fh = rnd.choice((0, 50, 60, rnd.getrandbits(32))); r = []
    blk = [rnd.randbytes(64) for _ in range(3)]
    for e in (V, O):
        LOG[id(e)].clear(); e.write(e.addr("sensor_info"), si); e.write(e.addr("flicker_hz"), struct.pack("<I", fh))
        for nm, d in zip(("tparams", "tparams_day", "tparams_night"), blk): e.write(e.addr(nm) + 26600, d)
    rv = V.call("tisp_s_antiflick", hz); ro = O.call("L_tisp_s_antiflick", hz, 0, 0, 0, stack_args=(ARG[id(O)],))
    for e, x in ((V, rv), (O, ro)):
        r.append((x.stop, x.v0, r32(e, e.addr("flicker_hz")), b"".join(e.read(e.addr(nm) + 26600, 64) for nm in ("tparams", "tparams_day", "tparams_night")), tuple(LOG[id(e)])))
    return r[0], r[1], "hz=%#x" % hz

AEOBJ = (("tisp_ae_hist", 1068), ("tisp_ae_hist_last", 1068), ("ftune", 4), ("ae_first", 4), ("min_it", 4), ("_ae_parameter", 152),
         ("_ae_result", 16), ("tisp_ae_ctrls", 64), ("ae_ctrls", 16), ("_AePointPos", 8), ("_exp_parameter", 44), ("sensor_ctrl", 144),
         ("_deflick_lut", 480), ("_nodes_num", 4), ("_flicker_t", 16), ("trig_deflick", 4))
def c_aeinit(rnd, n):
    fill(rnd, AEOBJ); k = rnd.randrange(10); q = 10 if k else rnd.randrange(0, 20)
    par = [rnd.getrandbits(32) for _ in range(38)]; par[3] = rnd.choice((15, 15, 0, 1, rnd.randrange(16))); par[1] = rnd.choice((15, 15, 0, 1, rnd.randrange(16)))
    res = [rnd.getrandbits(rnd.choice((8, 12, 16, 32))) for _ in range(4)]
    ex = [rnd.getrandbits(32) for _ in range(11)]; sc = [rnd.getrandbits(32) for _ in range(36)]
    sc[9] = rnd.getrandbits(rnd.choice((11, 16, 32))); ex[2] = rnd.choice((0, sc[9], sc[9] + 1, max(sc[9], 1) - 1, rnd.getrandbits(rnd.choice((11, 16, 32)))))
    sc[6] = rnd.choice((rnd.randrange(0, 10 << 16), rnd.getrandbits(32))); sc[7] = rnd.choice((0, rnd.randrange(0, 6 << 16), rnd.getrandbits(32)))
    ex[3] = rnd.choice((0, 1 << 10, rnd.getrandbits(rnd.choice((10, 14, 20, 32)))))
    fl = [rnd.choice((50, 60)), rnd.choice((25, 30, 15, 20)) << 16 | rnd.choice((1, 1, 2)), rnd.choice((1125, 1350, 2250, rnd.getrandbits(16))), rnd.getrandbits(16)]
    if k == 9: fl = [rnd.getrandbits(32) for _ in range(4)]
    O.write(O.addr("irq_func_cb"), bytes(128)); O.write(O.addr("tisp_event_cb_table"), bytes(64))
    for e in (V, O):
        LOG[id(e)].clear()
        for nm, ws in (("_ae_parameter", par), ("_ae_result", res), ("_exp_parameter", ex), ("sensor_ctrl", sc), ("_flicker_t", fl), ("_AePointPos", [q])): words(e, nm, ws)
    RET["it"] = 0; am = rnd.choice((0, 0x3f)); RET["again"] = lambda x: x & ~am & M32
    RET["div0"] = False
    h, w, mi = rnd.choice((1080, 1296, 720, rnd.getrandbits(32))), rnd.choice((1920, 2304, 1280, rnd.getrandbits(32))), rnd.getrandbits(rnd.choice((3, 32)))
    rv = V.call("tiziano_ae_init", h, w, mi, rnd.getrandbits(32)); ro = O.call("L_tiziano_ae_init", h, w, mi, 0, stack_args=(ARG[id(O)],))
    if RET["div0"]: return None
    # ours: GCC inlines system_irq_func_set / tisp_event_set_cb, so the registrations are read back from the tables
    # (vendor order: irq 17, irq 16, event 1, after the register writes)
    irq = [r32(O, O.addr("irq_func_cb") + 4 * i) for i in range(32)]; cb = [r32(O, O.addr("tisp_event_cb_table") + 4 * i) for i in range(16)]
    lo = [t for t in LOG[id(O)] if t[0] not in ("irqset", "evcb")]
    lo += [("irqset", i, FNAME[id(O)].get(irq[i], irq[i])) for i in (17, 16) if irq[i]] + [("evcb", i, FNAME[id(O)].get(cb[i], cb[i])) for i in range(16) if cb[i]]
    if [i for i in range(32) if irq[i] and i not in (16, 17)]: lo.append(("irq table", tuple(irq)))
    LOG[id(O)][:] = lo
    r = [(x.stop, x.v0, objs(e, AEOBJ), tuple(LOG[id(e)])) for e, x in ((V, rv), (O, ro))]
    return r[0], r[1], "h=%#x w=%#x rows=%d cols=%d it=%#x" % (h, w, par[1], par[3], RET["it"])

def simple(vfn, args, objs_=(), stack=(), ofn=None, pre=None, notrap=(), void=False):
    """same call on both sides; compared: stop, v0, the objects and the call log"""
    r = []; RET["notrap"] = notrap
    for e in (V, O):
        LOG[id(e)].clear()
        if pre: pre(e)
        a4 = [x(e) if callable(x) else x for x in args]; st = [x(e) if callable(x) else x for x in stack]
        if e is V: x = e.call(vfn, *a4, stack_args=st)
        else:
            e.write(ARG[id(e)], struct.pack("<%dI" % (4 + len(st)), 0, 0, 0, 0, *st)); x = e.call(ofn or "L_" + vfn, *a4, stack_args=(ARG[id(e)],))
        r.append((x.stop, 0 if void else x.v0, b"".join(e.read(sym(e, n), sz) for n, sz in objs_), tuple(LOG[id(e)])))
    RET["notrap"] = ()
    return r[0], r[1]
def setw(name, ws): return lambda e: e.write(sym(e, name), struct.pack("<%dI" % len(ws), *ws))
def many(*fs): return lambda e: [f(e) for f in fs]

def c_aesmin(rnd, n):
    it, ag = rnd.choice((0, 1, rnd.getrandbits(32))), rnd.choice((0, 1023, 1024, 1025, rnd.getrandbits(32))); w = [rnd.getrandbits(32) for _ in range(3)]
    return simple("tisp_ae_s_min", (it, ag), (("min_it", 4), ("min_ag", 4), ("trig_cal", 4)), pre=many(setw("min_it", w[:1]), setw("min_ag", w[1:2]), setw("trig_cal", w[2:]))) + ("it=%#x ag=%#x" % (it, ag),)
def c_setit(rnd, n):
    ct = [rnd.getrandbits(32) for _ in range(16)]; ct[0] = rnd.choice((0, 0, 1, rnd.getrandbits(32))); ct[13] = rnd.choice((0, 0, 1, rnd.getrandbits(32)))
    sc = [rnd.getrandbits(32) for _ in range(36)]; it = rnd.getrandbits(rnd.choice((11, 16, 32))); RET["cb_ptr"] = False; RET["cb_ret"] = rnd.getrandbits(32)
    pre = lambda e: (e.write(e.addr("tisp_ae_ctrls"), struct.pack("<16I", *ct)), e.write(e.addr("sensor_ctrl"), struct.pack("<36I", *(sc[:23] + [CB[id(e)]] + sc[24:]))))
    return simple("tisp_set_sensor_integration_time", (it, rnd.getrandbits(32)), (("tisp_ae_ctrls", 64),), pre=pre, notrap=("it",)) + ("it=%#x ctrl0=%#x ctrl13=%#x" % (it, ct[0], ct[13]),)
def c_regwae(rnd, n):
    a3 = (rnd.choice((0, 1, 2, 3, rnd.getrandbits(32))), rnd.getrandbits(16), rnd.getrandbits(32))
    return simple("system_reg_write_ae", a3, notrap=("regw_ae",)) + ("%#x %#x %#x" % a3,)
def c_lscgain(rnd, n):
    old = rnd.choice((M32, M32, rnd.getrandbits(32), rnd.getrandbits(16))); gain = rnd.choice((old, (old + rnd.randrange(-600, 600)) & M32, (old + rnd.choice((255, 256, 257, -255, -256, -257))) & M32, rnd.getrandbits(32), M32, 0))
    force = rnd.choice((0, 0, 1, rnd.getrandbits(32))); gnc = rnd.getrandbits(32)
    return simple("tisp_lsc_gain_update", (gain, force), (("lsc_gain_old", 4), ("gain_no_change", 4)), pre=many(setw("lsc_gain_old", [old]), setw("gain_no_change", [gnc]))) + ("old=%#x gain=%#x force=%#x" % (old, gain, force),)
def c_ccmlut(rnd, n):
    ws = [rnd.getrandbits(rnd.choice((12, 16, 32))) for _ in range(12)]; lv = rnd.getrandbits(32)
    pre = lambda e: (e.write(LUT[id(e)], struct.pack("<12I", *ws)), e.write(sym(e, "tiziano_linear_value"), struct.pack("<I", lv)))
    return simple("tiziano_ccm_lut_parameter", (lambda e: LUT[id(e)],), (("tiziano_linear_value", 4),), pre=pre) + ("ccm=%s" % ws[:9],)
def c_ctrlsupd(rnd, n):
    ct = [rnd.getrandbits(32) for _ in range(16)]; ex = [rnd.getrandbits(32) for _ in range(11)]; sc = [rnd.getrandbits(32) for _ in range(36)]
    sc[9] = rnd.getrandbits(rnd.choice((11, 16, 32))); ct[7] = rnd.choice((sc[9], sc[9] + 1, max(sc[9], 1) - 1, rnd.getrandbits(32)))
    sc[6] = rnd.choice((rnd.randrange(0, 10 << 16), rnd.getrandbits(32))); ct[5] = rnd.choice((1 << 10, rnd.getrandbits(rnd.choice((10, 14, 20, 32))))); ct[8] = rnd.choice((ex[4], rnd.getrandbits(32)))
    pre = many(setw("tisp_ae_ctrls", ct), setw("_exp_parameter", ex), setw("sensor_ctrl", sc))
    return simple("tisp_ae_ctrls_update", (rnd.getrandbits(32),), (("tisp_ae_ctrls", 64), ("_exp_parameter", 44), ("sensor_ctrl", 144)), pre=pre) + ("sc9=%#x ct7=%#x sc6=%#x ct5=%#x" % (sc[9], ct[7], sc[6], ct[5]),)
def c_setfps(rnd, n):
    num, den = rnd.choice((25, 30, 15, 120, rnd.getrandbits(15), rnd.getrandbits(16))), rnd.choice((1, 1, 2, 1000, rnd.getrandbits(16) or 1))
    fps = num << 16 | den; sc = rnd.randbytes(144); si = rnd.randbytes(76); ct = rnd.randbytes(64); hz = rnd.choice((0, 0, 50, 60, rnd.getrandbits(32)))
    RET["cb_ptr"] = True; RET["cb_ret"] = rnd.choice((fps, 25 << 16 | 1, 0, 1, M32, 0x80000000, rnd.getrandbits(32)))
    pre = lambda e: (e.write(e.addr("sensor_ctrl"), sc[:128] + struct.pack("<I", CB[id(e)]) + sc[132:]), e.write(e.addr("sensor_info"), si), e.write(e.addr("tisp_ae_ctrls"), ct), e.write(e.addr("flicker_hz"), struct.pack("<I", hz)))
    return simple("tisp_set_fps", (fps, rnd.getrandbits(32)), (("sensor_info", 76), ("tisp_ae_ctrls", 64), ("flicker_hz", 4)), pre=pre) + ("fps=%#x ret=%#x hz=%#x" % (fps, RET["cb_ret"], hz),)
def c_hilight(rnd, n):
    par = [rnd.getrandbits(32) for _ in range(11)]; par[0] = rnd.choice((0, 1, rnd.getrandbits(32))); par[6] = rnd.choice((0, 1, 2, 11, rnd.getrandbits(32)))
    RET["par"] = struct.pack("<11I", *par); RET["parlen"] = rnd.choice((44, 44, 44, 44, 0, 40, 48, rnd.getrandbits(32))); o = rnd.getrandbits(32)
    r = []
    for e in (V, O):
        LOG[id(e)].clear(); e.write(LUT[id(e)], struct.pack("<I", o))
        x = e.call("tisp_g_Hilightdepress", LUT[id(e)]) if e is V else e.call("L_tisp_g_Hilightdepress", LUT[id(e)], 0, 0, 0, stack_args=(ARG[id(e)],))
        r.append((x.stop, x.v0, r32(e, LUT[id(e)]), tuple(LOG[id(e)])))
    return r[0], r[1], "len=%#x par0=%#x par6=%#x" % (RET["parlen"], par[0], par[6])
def c_zonect(rnd, n):
    q = rnd.choice((8, 8, 10, 4, 0, rnd.randrange(0, 20))); th = sorted(rnd.getrandbits(rnd.choice((8, 12, 16))) for _ in range(4))
    if rnd.randrange(3) == 0: th = [rnd.getrandbits(rnd.choice((3, 16))) for _ in range(4)]    # unordered thresholds too
    th = [th[1], th[0], th[2], th[3]] if rnd.randrange(2) else th          # stock order: th[1] < th[0] <= th[2] < th[3]
    x = rnd.choice(th + [t + d for t in th for d in (-1, 1)] + [rnd.randrange(0, max(th) + 2), rnd.getrandbits(32)]) & M32
    base, scale, su, sl = rnd.getrandbits(rnd.choice((4, 8, 16))), rnd.getrandbits(rnd.choice((8, 16, 24))), rnd.getrandbits(rnd.choice((8, 16))), rnd.getrandbits(rnd.choice((8, 16)))
    RET["div0"] = False
    for e in (V, O): e.write(LUT[id(e)], struct.pack("<4I", *th))
    r = simple("func_zone_ct_weight", (x, lambda e: LUT[id(e)], base, q), stack=(scale, su, sl))
    return None if RET["div0"] else r + ("x=%#x th=%s base=%#x q=%d scale=%#x su=%#x sl=%#x" % (x, th, base, q, scale, su, sl),)
AWBARR = tuple(("awb_array_" + c, 900) for c in "rgbp")
def c_awbstat(rnd, n):
    stat_case(rnd, AWBARR); cfg = rnd.getrandbits(32); k = rnd.randrange(4)
    if k == 0: cfg = cfg & ~0xf000f000 | 15 << 28 | 15 << 12
    if k == 1: cfg &= rnd.choice((0x0fffffff, 0xffff0fff))
    return simple("JZ_Isp_Get_Awb_Statistics", (lambda e: BUF[id(e)], cfg), AWBARR, void=True) + ("cfg=%#x" % cfg,)
def c_intp(rnd, n):
    k = rnd.randrange(4); t = [rnd.getrandbits(rnd.choice((8, 12, 16, 31, 32))) for _ in range(12)]
    if k == 0: t = sorted(x & 0xffff for x in t)
    if k == 1: j = rnd.randrange(8); t[j + 1] = t[j]
    idx = rnd.choice((rnd.randrange(8), rnd.randrange(8), 7, 8, 9, rnd.getrandbits(32))); fr = rnd.choice((0, 0x8000, 0xffff, rnd.getrandbits(16), rnd.getrandbits(32)))
    for e in (V, O): e.write(LUT[id(e)], struct.pack("<12I", *t))
    return simple("tisp_simple_intp", (idx, fr, lambda e: LUT[id(e)])) + ("idx=%#x frac=%#x t=%s" % (idx, fr, t[:9]),)
def wmap(key, kind):
    vfn = FN[key][0]; ofn = "L_" + vfn.replace(".", "_")
    def c(rnd, n):
        k = rnd.randrange(12); m = bytearray(rnd.randrange(9) for _ in range(225)) + rnd.randbytes(31)
        if k == 0: m[rnd.randrange(225)] = rnd.randrange(9, 256)
        if k == 1: m = bytearray(rnd.randbytes(256))
        if k == 2: m[224] = 9
        RET["oom"] = k == 3; RET["wret"] = rnd.choice((0, 0, 0, 1, M32, rnd.getrandbits(32))); RET["fn"] = key
        RET["wdata"] = struct.pack("<225I", *[rnd.choice((rnd.randrange(9), rnd.getrandbits(32))) for _ in range(225)])
        user = 0 if k == 4 and kind == "s" else None
        def pre(e):
            e.write(BUF[id(e)], bytes(m)); e.write(POOL[id(e)], rnd_pool); e.write(LUT[id(e)], struct.pack("<2I", idv, BUF[id(e)] if user is None else 0))
        rnd_pool = rnd.randbytes(1024); idv = rnd.getrandbits(32)
        return simple(vfn, (lambda e: LUT[id(e)],), ofn=ofn, pre=pre) + ("%s k=%d ret=%#x" % (key, k, RET["wret"]),)
    return c

def c_div32(rnd, n):
    mag = lambda: rnd.getrandbits(rnd.choice((1, 4, 8, 12, 16, 20, 24, 31, 32)))
    q = rnd.choice(list(range(8, 21)) * 3 + list(range(0, 40)) + [rnd.getrandbits(8)]); x, y = mag(), mag(); k = rnd.randrange(8)
    if k == 0: x = y * rnd.getrandbits(8) & M32
    elif k == 1: x = y
    elif k == 2: y |= 1 << 31
    elif k == 3: y = 1 << rnd.randrange(32)
    elif k == 4: y = 1 << 31 | rnd.getrandbits(31); x = (y - 1 - rnd.getrandbits(rnd.choice((4, 30)))) & M32      # remainder >= 2^31
    if y == 0: return None
    rv = V.call("fix_point_div_32", q, x, y, rnd.getrandbits(32)); ro = O.call("L_fix_point_div_32", q, x, y, 0, stack_args=(ARG[id(O)],))
    return (rv.stop, rv.v0, rv.v1), (ro.stop, ro.v0, ro.v1), "q=%d a=%#x b=%#x" % (q, x, y)

CASE = dict(div32=c_div32, aesmin=c_aesmin, setit=c_setit, regwae=c_regwae, lscgain=c_lscgain, ccmlut=c_ccmlut, ctrlsupd=c_ctrlsupd, setfps=c_setfps,
            hilight=c_hilight, zonect=c_zonect, awbstat=c_awbstat, intp=c_intp, sroi=wmap("sroi", "s"), szone=wmap("szone", "s"), saf=wmap("saf", "s"),
            groi=wmap("groi", "g"), gzone=wmap("gzone", "g"), gaf=wmap("gaf", "g"), aeinit=c_aeinit, deflick=c_deflick, setag=c_setag, antiflick=c_antiflick, log2=c_log2, target=c_target, adrget=c_adrget, adrirq=c_adrirq, defogirq=c_defogirq)
bad = div0 = stops = 0; out = []
for k in only:
    rnd = random.Random("%d-%s" % (a.seed, k)); kb = 0
    for n in range(max(a.n // 4, 50) if k in ("adrget", "adrirq", "defogirq", "awbstat") else a.n):
        r = CASE[k](rnd, n)
        if r is None: div0 += 1; continue
        v, o, txt = r
        if v[0] is not None: stops += 1
        if v != o:
            kb += 1
            if kb <= 3:
                d = [i for i, (x, y) in enumerate(zip(v, o)) if x != y]
                print("%s case %d %s: differs in field %s: vendor %s ours %s" % (k, n, txt, d, [v[i] if not isinstance(v[i], bytes) else "<obj>" for i in d][:3], [o[i] if not isinstance(o[i], bytes) else "<obj>" for i in d][:3]))
    bad += kb
    out.append("%s %d/%d" % (k, len(cov[k]), FN[k][1] // 4 - DEADINSN.get(k, 0)))
if os.environ.get("COVMAP"):
    for k in only: print(k, "never run:", ["%#x" % (p - V.addr(FN[k][0])) for p in range(V.addr(FN[k][0]), V.addr(FN[k][0]) + FN[k][1], 4) if p not in cov[k]])
full = all(len(cov[k]) == FN[k][1] // 4 - DEADINSN.get(k, 0) for k in only)
print("oracle_t21_oem_small: n %d, %d mismatches; vendor stops %d; div0 %d; vendor insns run %s%s" % (a.n, bad, stops, div0, ", ".join(out), "" if full else " (INCOMPLETE)"))
sys.exit(1 if bad or stops or not full else 0)
