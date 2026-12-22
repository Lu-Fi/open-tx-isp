#!/usr/bin/env python3
"""oracle_t21_aeleaf.py VENDOR_T21_KO OUR_T21_O [--n 4000] [--seed 539]

openimp #539 (de-lift translator tr-t21b-1222): the vendor tisp_set_sensor_analog_gain / tisp_set_sensor_digital_gain
(tx-isp-t21.ko 0x29520 / 0x295a4) against our readable L_* versions (OUR_T21_O = tx_isp_t21_recovered.o) in Unicorn.
The four sensor_ctrl callbacks (+80 / +84 alloc, +104 / +108 set) are trapped stubs on both sides: alloc records
a0 and writes a random register word to *a1, returns a random log2 step; set records (a0, a1) and returns
random v0 / v1 (a2 / a3 are don't-care: the vendor's log2 / exp2 calls clobber them).  Compared: v0, v1, the callback trace.  tisp_log2_fixed_to_fixed / tisp_math_exp2 run as code.
Also tiziano_ae_s_max_again (0x2c610: isp_printf trapped, its level/format text/arguments compared; the old cap at
tisp_ae_ctrls +20 starts at 0, so our beyond-vendor clamp of a LOWERED cap, #775, is not entered), tisp_s_Hilightdepress
(0x30208: tisp_ae_param_array_set trapped, its id / 44-byte block / size word compared, plus the tparams +0x681c block)
AePweightCalculate (0x2a0bc, pure: q, count, total, n) and awb_interrupt_static (0xf454: system_reg_read,
dma_cache_sync, JZ_Isp_Get_Awb_Statistics and tisp_event_push trapped; slot address, sync args, parser args, event type)
tisp_ae_tune (0x2a640: range, integration time, gain, factor, stack q / limit; both stores and v0) and the weight
table getters / setters tisp_g_aeroi/aezone/af_weight, tisp_s_aezone/af_weight (0x304ec / 0x305b4 / 0x3067c / 0x30554 /
0x3061c: the AE / AF param_array_get / _set trapped, ids, length words, the tparams block, the warning).
All vendor instructions of the twelve functions must run.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=4000); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
M32 = (1 << 32) - 1
st = {"pset": 0}  # per-call scripted callback results
def mk(e, tr):
    def alloc(em):
        a0, a1, a2 = em.get_reg(UC_MIPS_REG_A0), em.get_reg(UC_MIPS_REG_A1), em.get_reg(UC_MIPS_REG_A2)
        tr.append(("alloc", a0)); em.write(a1, struct.pack("<I", st["word"])); return st["step"]
    def setg(em):
        tr.append(("set", em.get_reg(UC_MIPS_REG_A0), em.get_reg(UC_MIPS_REG_A1)))
        return (st["sv0"], st["sv1"])
    return {"cb_alloc": alloc, "cb_set": setg}
VT, OT = [], []
V = KoEmu(a.vendor, max_insns=200_000); O = KoEmu(a.ours, max_insns=200_000)
for e, tr in ((V, VT), (O, OT)):
    e.hle.update(mk(e, tr))
    sc = e.addr("sensor_ctrl"); ca, cs = e._stub("cb_alloc"), e._stub("cb_set")   # the stub page (mapped at load) has free slots
    for off, fn in ((80, ca), (84, ca), (104, cs), (108, cs)): e.write(sc + off, struct.pack("<I", fn))
ostk = O.alloc(64, bytes(64))
TB = (V.alloc(32, bytes(32)), O.alloc(32, bytes(32)))   # tisp_ae_tune range / it / gain words
TW = (V.alloc(912, bytes(912)), O.alloc(912, bytes(912)))   # weight table buffers
from unicorn.mips_const import UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_PC, UC_MIPS_REG_RA
def trap(e, name, fn):
    ad = e.addr(name)
    def h(uc, p, z, ud):
        # v1 is left alone: GCC's IPA-RA keeps values in v1 across calls of same-unit functions (LESSONS)
        r = fn(e); e.set_reg(UC_MIPS_REG_V0, r & M32); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
def cstr(e, a): b = e.read(a, 96); return b[:b.index(0)] if 0 in b else b
for e, tr in ((V, VT), (O, OT)):
    def pf(em, tr=tr):     # a "%s" first argument is compared as text (the string addresses differ)
        fmt = cstr(em, em.get_reg(UC_MIPS_REG_A1)); a2 = em.get_reg(UC_MIPS_REG_A2)
        tr.append(("printf", em.get_reg(UC_MIPS_REG_A0), fmt, cstr(em, a2) if fmt.startswith(b"%s") else a2, em.get_reg(UC_MIPS_REG_A3)))
        return 0
    trap(e, "isp_printf", pf)
    trap(e, "tisp_ae_param_array_set" if e is V else "L_tisp_ae_param_array_set",
         lambda em, tr=tr: tr.append(("pset", em.get_reg(UC_MIPS_REG_A0), em.read(em.get_reg(UC_MIPS_REG_A1), 44),
                                      em.read(em.get_reg(UC_MIPS_REG_A2), 4))) or st["pset"])
    trap(e, "system_reg_read", lambda em, tr=tr: tr.append(("rd", em.get_reg(UC_MIPS_REG_A0))) or st["rd"])
    trap(e, "JZ_Isp_Get_Awb_Statistics" if e is V else "L_JZ_Isp_Get_Awb_Statistics",
         lambda em, tr=tr: tr.append(("awbst", em.get_reg(UC_MIPS_REG_A0), em.get_reg(UC_MIPS_REG_A1))) or 0)
    trap(e, "tisp_event_push", lambda em, tr=tr: tr.append(("ev", struct.unpack("<I", em.read(em.get_reg(UC_MIPS_REG_A0) + 8, 4))[0])) or 0)
    e.hle["dma_cache_sync"] = lambda em, tr=tr: tr.append(("sync", em.get_reg(UC_MIPS_REG_A1), em.get_reg(UC_MIPS_REG_A2),
                                                          em.get_reg(UC_MIPS_REG_A3))) or 0
    for k in ("ae", "af"):
        trap(e, ("tisp_%s_param_array_get" if e is V else "L_tisp_%s_param_array_get") % k,
             lambda em, tr=tr, k=k: (tr.append(("pget", k, em.get_reg(UC_MIPS_REG_A0), em.get_reg(UC_MIPS_REG_A1))),
                                     em.write(em.get_reg(UC_MIPS_REG_A2), struct.pack("<I", st["glen"])))[0] or 0)
    trap(e, "tisp_af_param_array_set" if e is V else "L_tisp_af_param_array_set",
         lambda em, tr=tr: tr.append(("afset", em.get_reg(UC_MIPS_REG_A0), em.read(em.get_reg(UC_MIPS_REG_A1), 44),
                                      em.read(em.get_reg(UC_MIPS_REG_A2), 4))) or st["pset"])
st["rd"] = 0; st["glen"] = 900
SZ = {"tisp_set_sensor_analog_gain": 0x84, "tisp_set_sensor_digital_gain": 0x84, "tiziano_ae_s_max_again": 0x6c,
      "tisp_s_Hilightdepress": 0x90, "AePweightCalculate": 0xa8, "awb_interrupt_static": 0x98, "tisp_ae_tune": 0x110,
      "tisp_g_aeroi_weight": 0x68, "tisp_g_aezone_weight": 0x68, "tisp_g_af_weight": 0x68, "tisp_s_aezone_weight": 0x60,
      "tisp_s_af_weight": 0x60}
cov = {}
for nm, sz in SZ.items():
    ad = V.addr(nm); s = set(); cov[nm] = s
    V.uc.hook_add(UC_HOOK_CODE, lambda uc, p, z, ud, s=s: s.add(p), None, ad, ad + sz - 4)
rnd = random.Random(a.seed); bad = 0
for n in range(a.n):
    g = rnd.choice((1024, 1025, 2048, 4096, 65535, 1 << 20)) if rnd.random() < 0.1 else rnd.randrange(1, 1 << rnd.choice((10, 12, 16, 20, 24)))
    st.update(word=rnd.getrandbits(32), step=rnd.randrange(0, 31 << 16), sv0=rnd.getrandbits(32), sv1=rnd.getrandbits(32))
    a3 = rnd.getrandbits(32)
    for vn in ("tisp_set_sensor_analog_gain", "tisp_set_sensor_digital_gain"):
        del VT[:], OT[:]
        rv = V.call(vn, g, rnd.getrandbits(32), rnd.getrandbits(32), a3)
        ro = O.call("L_" + vn, g, 0, 0, a3, stack_args=(ostk,))
        v, o = (rv.stop, rv.v0, rv.v1, list(VT)), (ro.stop, ro.v0, ro.v1, list(OT))
        if v != o:
            bad += 1
            if bad <= 6: print("case %d %s g=%#x: vendor %s ours %s" % (n, vn, g, v, o))
    # tiziano_ae_s_max_again
    mx = rnd.getrandbits(rnd.choice((4, 8, 12, 16, 21)))
    cap = rnd.choice((mx << 11, (mx << 11) + 1, max((mx << 11) - 1, 0))) if rnd.random() < 0.3 else rnd.randrange(0, 1 << rnd.choice((8, 10, 12, 16, 24)))
    res = []
    for e, tr, nm in ((V, VT, "tiziano_ae_s_max_again"), (O, OT, "L_tiziano_ae_s_max_again")):
        del tr[:]
        e.write(e.addr("sensor_ctrl") + 24, struct.pack("<I", mx)); e.write(e.addr("tisp_ae_ctrls"), bytes(64))
        r = e.call(nm, cap, 0, 0, 0, stack_args=(ostk,) if e is O else ())
        res.append((r.stop, r.v0, r.v1 if r.v0 else 0, list(tr), e.read(e.addr("tisp_ae_ctrls"), 64)))
    if res[0] != res[1]:
        bad += 1
        if bad <= 6: print("s_max_again cap=%#x max=%#x: vendor %s ours %s" % (cap, mx, res[0][:4], res[1][:4]))
    # tisp_s_Hilightdepress
    blk = bytes(rnd.getrandbits(8) for _ in range(44)); stren = rnd.getrandbits(32); st["pset"] = rnd.choice((0, 0xffffffff))
    res = []
    for e, tr, nm in ((V, VT, "tisp_s_Hilightdepress"), (O, OT, "L_tisp_s_Hilightdepress")):
        del tr[:]
        ad = e.addr("tparams") + 0x681c; e.write(ad, blk)
        r = e.call(nm, stren, 0, 0, 0, stack_args=(ostk,) if e is O else ())
        res.append((r.stop, r.v0, list(tr), e.read(ad, 44)))
    if res[0] != res[1]:
        bad += 1
        if bad <= 6: print("s_Hilightdepress s=%#x: vendor %s ours %s" % (stren, res[0], res[1]))
    # AePweightCalculate
    q = rnd.choice((8, 10, 12, 16, 16, 16, 20))
    cnt = 0 if rnd.random() < 0.05 else rnd.randrange(1, 1 << rnd.choice((4, 8, 12, 16)))
    tot = rnd.randrange(max(cnt, 1), max(cnt, 1) * rnd.choice((1, 2, 16, 256)) + 1); nn = rnd.randrange(1, 257)
    if (tot << q) & M32 == 0 or ((cnt << q) & M32 == 0 and cnt): tot, cnt = 1000, 10
    rv = V.call("AePweightCalculate", q, cnt, tot, nn)
    ro = O.call("L_AePweightCalculate", q, cnt, tot, nn, stack_args=(ostk,))
    if (rv.stop, rv.v0) != (ro.stop, ro.v0):
        bad += 1
        if bad <= 6: print("AePweight q=%d c=%d t=%d n=%d: vendor %s ours %s" % (q, cnt, tot, nn, (rv.stop, rv.v0), (ro.stop, ro.v0)))
    # awb_interrupt_static
    st["rd"] = rnd.choice((0, 1, 2, 3, rnd.getrandbits(32))); base = rnd.getrandbits(32) & ~0xfff
    res = []
    for e, tr, nm in ((V, VT, "awb_interrupt_static"), (O, OT, "L_awb_interrupt_static")):
        del tr[:]
        e.write(e.addr("tispinfo") + 36, struct.pack("<I", base))
        r = e.call(nm, 0, 0, 0, 0, stack_args=(ostk,) if e is O else ())
        res.append((r.stop, r.v0, list(tr)))
    if res[0] != res[1]:
        bad += 1
        if bad <= 6: print("awb_interrupt_static rd=%#x: vendor %s ours %s" % (st["rd"], res[0], res[1]))
    # tisp_ae_tune
    q = rnd.choice((8, 10, 10, 12, 16))
    lim = rnd.getrandbits(rnd.choice((8, 12, 16, 20)))
    itv, gv = rnd.randrange(0, lim + 2), rnd.randrange(0, lim + 2)
    r0, r1 = rnd.randrange(0, 1 << rnd.choice((4, 8, 12))), rnd.randrange(0, 1 << rnd.choice((4, 8, 12)))
    fac = rnd.randrange(0, 1 << rnd.choice((4, 8, 10)))
    res = []
    for e, nm in ((V, "tisp_ae_tune"), (O, "L_tisp_ae_tune")):
        b = TB[e is O]; e.write(b, struct.pack("<4I", r0, r1, itv, gv))
        if e is V: r = e.call(nm, b, b + 8, b + 12, fac, stack_args=(q, lim))
        else:
            e.write(ostk + 16, struct.pack("<2I", q, lim)); r = e.call(nm, b, b + 8, b + 12, fac, stack_args=(ostk,))
        res.append((r.stop, r.v0, e.read(b, 16)))
    if res[0] != res[1]:
        bad += 1
        if bad <= 6: print("ae_tune q=%d lim=%d it=%d g=%d r=%d,%d f=%d: vendor %s ours %s" % (q, lim, itv, gv, r0, r1, fac, res[0], res[1]))
    # weight tables (the getter's dst is compared as "is the caller's buffer")
    st["glen"] = rnd.choice((900, 900, 0, 899, 901, rnd.getrandbits(32))); st["pset"] = rnd.choice((0, 0xffffffff))
    tab = bytes(rnd.getrandbits(8) for _ in range(900))
    for nm, off in (("tisp_g_aeroi_weight", None), ("tisp_g_aezone_weight", None), ("tisp_g_af_weight", None),
                    ("tisp_s_aezone_weight", 26872), ("tisp_s_af_weight", 86012)):
        res = []
        for e, tr, en in ((V, VT, nm), (O, OT, "L_" + nm)):
            del tr[:]
            buf = TW[e is O]; e.write(buf, tab)
            if off: e.write(e.addr("tparams") + off, bytes(900))
            r = e.call(en, buf, 0, 0, 0, stack_args=(ostk,) if e is O else ())
            t2 = [(t[0], t[1], t[2], t[3] == buf) if t[0] == "pget" else t for t in tr]
            res.append((r.stop, r.v0, t2, e.read(e.addr("tparams") + off, 900) if off else b""))
        if res[0] != res[1]:
            bad += 1
            if bad <= 6: print("%s glen=%d: vendor %s ours %s" % (nm, st["glen"], str(res[0])[:300], str(res[1])[:300]))
ins = ", ".join("%s %d/%d" % (k, len(s), SZ[k] // 4) for k, s in cov.items())
print("oracle_t21_aeleaf: %d cases, %d mismatches; vendor insns run %s" % (a.n * 12, bad, ins))
sys.exit(1 if bad else 0)
