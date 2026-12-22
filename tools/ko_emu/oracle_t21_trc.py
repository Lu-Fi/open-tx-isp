#!/usr/bin/env python3
"""oracle_t21_trc.py VENDOR_T21_KO OUR_T21_O [--n 3000] [--seed 539]

openimp #539 (de-lift translator tr-t21c-1222): seven vendor OEM-layer functions of tx-isp-t21.ko against our
readable L_* versions (eight with para2reg; OUR_T21_O = tx_isp_t21_recovered.o) in Unicorn:
- ISPAWBInterpolation1 / 2 (0x111a0 / 0x11290): (q, x, x0, x1, stack y0 / y1) -> v0, v1; fix_point_mult2_32 /
  fix_point_div_32 run as code on both sides; a zero span (x1 - x0) << q is left out (divide by zero inside
  fix_point_div_32, not part of these functions).
- jz_isp_lsc_interpolate (0x17684): (x, x1, x0, hi, stack lo) -> v0, v1 (x1 == x0 included).
- tiziano_defog_get_data (0x24aa8): random 3208-byte statistics buffer -> the six 800-byte block tables, v0 as an
  offset into defog_variance_block, v1.
- jz_isp_ccm_parameter_convert (0x1a050): random 14-bit register words in tiziano_ccm_a/t/d_linear -> the three
  36-byte signed _ccm_*_parameter tables, v0, v1 (jz_isp_ccm_reg2par runs as code).
- tiziano_ae_dn_params_refresh (0x2db2c): tiziano_ae_params_refresh / tiziano_ae_set_hardware_param trapped (call
  order, random v0 / v1 from the second); ftune, ae_dn_refresh_flag, tisp_ae_ctrls compared.
- tisp_s_ae_attr (0x30d68): 16-word by-value record (a0-a3 + 12 stack words); tisp_ae_manual_set runs as code;
  tisp_ae_ctrls, trig_cal, the home-area spill (record words 0-3), v0, v1 compared.
- jz_isp_ccm_para2reg (0x1a020): (dst, src) nine signed words -> 14-bit register words, v0, v1.
- sensor_get_normal_fps (0x9008, openimp #1696): 16-bit Q8 frame rate from the packed word at g_ispcore + 0x12c (den != 0;
  den == 0 is an undefined divu in the vendor, ours returns 0).
All vendor instructions of the seven functions must run, and the vendor must change every compared output table
(vacuity guard).  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ko_emu
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_PC, UC_MIPS_REG_RA

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
M32 = (1 << 32) - 1
V = KoEmu(a.vendor, max_insns=400_000); O = KoEmu(a.ours, max_insns=400_000)
FN = ("ISPAWBInterpolation1", "ISPAWBInterpolation2", "jz_isp_lsc_interpolate", "tiziano_defog_get_data",
      "jz_isp_ccm_parameter_convert", "tiziano_ae_dn_params_refresh", "tisp_s_ae_attr", "jz_isp_ccm_para2reg")
size = {s.name: s["st_size"] for s in V.elf.get_section_by_name(".symtab").iter_symbols() if s.name in FN}
cov = {}
for nm in FN:
    ad = V.addr(nm); s = set(); cov[nm] = s
    V.uc.hook_add(UC_HOOK_CODE, lambda uc, p, z, ud, s=s: s.add(p), None, ad, ad + size[nm] - 4)
ostk = O.alloc(128, bytes(128))
st = {}
def trap(e, name, tr, tag, rv):
    ad = e.addr(name)
    def h(uc, p, z, ud):
        tr.append(tag)
        if rv: e.set_reg(UC_MIPS_REG_V0, st["hv0"]); e.set_reg(UC_MIPS_REG_V1, st["hv1"])
        e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
VT, OT = [], []
trap(V, "tiziano_ae_params_refresh", VT, "params", False); trap(O, "L_tiziano_ae_params_refresh", OT, "params", False)
trap(V, "tiziano_ae_set_hardware_param", VT, "hw", True); trap(O, "L_tiziano_ae_set_hardware_param", OT, "hw", True)
def w32(*v): return b"".join((x & M32).to_bytes(4, "little") for x in v)
def rd(e, n, k, off=0): return e.read(e.addr(n) + off, k)
def wr(e, n, d): e.write(e.addr(n), d)
rnd = random.Random(a.seed); bad = 0; ncase = 0
seen = set(); cnt = {}
def chk(tag, args, v, o):
    global bad, ncase
    ncase += 1
    if v != o:
        bad += 1; cnt[tag] = cnt.get(tag, 0) + 1
        if bad <= 8 or tag not in seen: print("%s %s:\n  vendor %s\n  ours   %s" % (tag, args, str(v)[:300], str(o)[:300])); seen.add(tag)
LIVE = {}
def live(tag, changed):   # vacuity guard: the vendor must change every compared output (tr-t21c test fault, LESSONS)
    LIVE[tag] = LIVE.get(tag, 0) + (1 if changed else 0)
def mag(): return rnd.getrandbits(rnd.choice((4, 8, 10, 12, 16, 20, 24, 31, 32)))
DB = ("defog_meam_block_b", "defog_meam_block_g", "defog_meam_block_r", "defog_meam_block_y", "defog_detial_block",
      "defog_variance_block")
vbuf = V.alloc(3216, bytes(3216)); obuf = O.alloc(3216, bytes(3216))
vb = V.alloc(72, bytes(72)); ob = O.alloc(72, bytes(72))
for n in range(a.n):
    # interpolation 1 / 2
    q = rnd.choice(list(range(0, 32)) + [8, 10, 12, 16] * 6 + [32, 33, 255])
    x0 = mag(); x1 = rnd.choice((x0 + 1, mag(), x0 + rnd.getrandbits(8))) & M32
    if ((x1 - x0) << (q & 31)) & M32 == 0: x1 = (x0 + 1) & M32   # zero span = fix_point_div_32's divide by zero (its own oracle)
    if ((x1 - x0) << (q & 31)) & M32 == 0: q = 8
    x = rnd.choice((mag(), (x0 << (q & 31)) & M32, (x1 << (q & 31)) & M32))
    y0, y1 = mag(), rnd.choice((mag(), mag(), 0))
    for k, nm in ((1, "ISPAWBInterpolation1"), (2, "ISPAWBInterpolation2")):
        rv = V.call(nm, q, x, x0, x1, stack_args=(y0, y1))
        O.write(ostk + 16, w32(y0, y1))
        ro = O.call("L_" + nm, q, x, x0, x1, stack_args=(ostk,))
        chk("interp%d" % k, (q, hex(x), hex(x0), hex(x1), hex(y0), hex(y1)), (rv.stop, rv.v0, rv.v1), (ro.stop, ro.v0, ro.v1))
    # lsc interpolate
    lo, hi = rnd.getrandbits(rnd.choice((16, 16, 32))), rnd.getrandbits(rnd.choice((16, 16, 32)))
    lx0 = rnd.getrandbits(rnd.choice((4, 8, 16, 32))); lx1 = rnd.choice((lx0, lx0 + rnd.getrandbits(8), rnd.getrandbits(32))) & M32
    lx = rnd.choice((lx0, lx1, rnd.getrandbits(32), lx0 + rnd.getrandbits(6))) & M32
    rv = V.call("jz_isp_lsc_interpolate", lx, lx1, lx0, hi, stack_args=(lo,))
    O.write(ostk + 16, w32(lo)); ro = O.call("L_jz_isp_lsc_interpolate", lx, lx1, lx0, hi, stack_args=(ostk,))
    chk("lsc", (hex(lx), hex(lx1), hex(lx0), hex(hi), hex(lo)), (rv.stop, rv.v0, rv.v1), (ro.stop, ro.v0, ro.v1))
    if n % 10: continue
    # defog statistics
    d = bytes(rnd.getrandbits(8) for _ in range(3208))
    V.write(vbuf, d); O.write(obuf, d)
    for e in (V, O):
        for t in DB: wr(e, t, bytes([0xa5]) * 800)
    rv = V.call("tiziano_defog_get_data", vbuf, rnd.getrandbits(32), rnd.getrandbits(32), rnd.getrandbits(32))
    ro = O.call("L_tiziano_defog_get_data", obuf, rnd.getrandbits(32), rnd.getrandbits(32), rnd.getrandbits(32), stack_args=(ostk,))
    live("defog", all(rd(V, t, 800) != bytes([0xa5]) * 800 for t in DB))
    chk("defog", n, (rv.stop, (rv.v0 - V.addr(DB[5])) & M32, rv.v1, [rd(V, t, 800) for t in DB]),
        (ro.stop, (ro.v0 - O.addr(DB[5])) & M32, ro.v1, [rd(O, t, 800) for t in DB]))
    # ccm parameter convert: jz_isp_ccm_reg2par(dst, src) turns the 14-bit register words of tiziano_ccm_*_linear
    # into the signed _ccm_*_parameter words (>= 8192: -16384); the parameter tables are the outputs
    PA = ("_ccm_a_parameter", "_ccm_t_parameter", "_ccm_d_parameter")
    LN = [w32(*[rnd.choice((rnd.getrandbits(13), 8192 + rnd.getrandbits(13), rnd.getrandbits(32))) for _ in range(9)]) for _ in range(3)]
    for e in (V, O):
        for t, p in zip(("tiziano_ccm_a_linear", "tiziano_ccm_t_linear", "tiziano_ccm_d_linear"), LN): wr(e, t, p)
        for t in PA: wr(e, t, bytes([0x5a]) * 36)
    rv = V.call("jz_isp_ccm_parameter_convert"); ro = O.call("L_jz_isp_ccm_parameter_convert", stack_args=(ostk,))
    vout = [rd(V, t, 36) for t in PA]
    live("ccmconv", all(x != bytes([0x5a]) * 36 for x in vout))
    chk("ccmconv", n, (rv.stop, rv.v0, rv.v1, vout), (ro.stop, ro.v0, ro.v1, [rd(O, t, 36) for t in PA]))
    # para2reg (dst, src): signed parameters -> 14-bit register words
    src = w32(*[rnd.choice((rnd.getrandbits(13), -rnd.getrandbits(13), rnd.getrandbits(32))) for _ in range(9)])
    V.write(vb, bytes([0x5a]) * 36 + src); O.write(ob, bytes([0x5a]) * 36 + src)
    rv = V.call("jz_isp_ccm_para2reg", vb, vb + 36, rnd.getrandbits(32), rnd.getrandbits(32))
    ro = O.call("L_jz_isp_ccm_para2reg", ob, ob + 36, rnd.getrandbits(32), rnd.getrandbits(32), stack_args=(ostk,))
    live("para2reg", V.read(vb, 36) != bytes([0x5a]) * 36)
    chk("para2reg", n, (rv.stop, rv.v0, rv.v1, V.read(vb, 72)), (ro.stop, ro.v0, ro.v1, O.read(ob, 72)))
    # ae day/night refresh
    ctr = bytes(rnd.getrandbits(8) for _ in range(64)); ep = bytes(rnd.getrandbits(8) for _ in range(44))
    st["hv0"], st["hv1"] = 0, rnd.getrandbits(32)   # the vendor set_hardware_param returns v0 = 0 (our IPA may rely on it)
    for e in (V, O):
        wr(e, "tisp_ae_ctrls", ctr); wr(e, "_exp_parameter", ep); wr(e, "ftune", w32(7)); wr(e, "ae_dn_refresh_flag", w32(9))
    del VT[:], OT[:]
    rv = V.call("tiziano_ae_dn_params_refresh"); ro = O.call("L_tiziano_ae_dn_params_refresh", stack_args=(ostk,))
    G = lambda e: [rd(e, "tisp_ae_ctrls", 64), rd(e, "ftune", 4), rd(e, "ae_dn_refresh_flag", 4)]
    live("dnrefresh", G(V)[0] != ctr and G(V)[1] == w32(1) and G(V)[2] == w32(1))
    chk("dnrefresh", n, (rv.stop, rv.v0, rv.v1, list(VT), G(V)), (ro.stop, ro.v0, ro.v1, list(OT), G(O)))
    # s_ae_attr
    rec = [rnd.getrandbits(32) for _ in range(16)]
    for e in (V, O): wr(e, "tisp_ae_ctrls", ctr); wr(e, "trig_cal", w32(rnd.getrandbits(32)))
    wr(O, "trig_cal", rd(V, "trig_cal", 4))
    rv = V.call("tisp_s_ae_attr", *rec[:4], stack_args=rec[4:])
    vhome = V.read(ko_emu.STACK_TOP - 0x1000, 16)
    O.write(ostk, bytes(16) + w32(*rec[4:]))
    ro = O.call("L_tisp_s_ae_attr", *rec[:4], stack_args=(ostk,))
    G = lambda e: [rd(e, "tisp_ae_ctrls", 64), rd(e, "trig_cal", 4)]
    live("aeattr", G(V)[0] != ctr)
    chk("aeattr", n, (rv.stop, rv.v0, rv.v1, vhome, G(V)), (ro.stop, ro.v0, ro.v1, O.read(ostk, 16), G(O)))
def normal_fps(Vk, Ok, tag, cnt_n):
    vc, oc = Vk.alloc(0x200, bytes(0x200)), Ok.alloc(0x200, bytes(0x200))
    Vk.write(Vk.addr("g_ispcore"), w32(vc)); Ok.write(Ok.addr("g_ispcore"), w32(oc))
    for k in range(cnt_n):
        num = rnd.choice((rnd.getrandbits(16), rnd.randrange(1, 121), 0, 0xffff))
        den = rnd.choice((1, 1, 1000, 1001, rnd.randrange(1, 0x10000), 0xffff))
        Vk.write(vc + 0x12c, w32(num << 16 | den)); Ok.write(oc + 0x12c, w32(num << 16 | den))
        rv = Vk.call("sensor_get_normal_fps"); ro = Ok.call("sensor_get_normal_fps")
        chk(tag, (num, den), (rv.stop, rv.v0), (ro.stop, ro.v0))
        if rv.v0 != (((num // den) << 8) + (((num % den) << 8) // den)) & 0xffff:   # andi in the jr delay slot
            chk(tag + "-model", (num, den), rv.v0, None)
normal_fps(V, O, "normal_fps", 2000)
ins = ", ".join("%s %d/%d" % (k, len(s), size[k] // 4) for k, s in cov.items())
full = all(len(s) == size[k] // 4 for k, s in cov.items())
vac = [k for k in ("defog", "ccmconv", "dnrefresh", "aeattr", "para2reg") if LIVE.get(k, 0) < ((a.n + 9) // 10) // 2]
if vac: full = False
print("oracle_t21_trc: %d cases, %d mismatches %s; outputs %s; vendor insns run %s" % (ncase, bad, cnt,
      "VACUOUS %s" % vac if vac else "live", ins))
sys.exit(1 if bad or not full else 0)
