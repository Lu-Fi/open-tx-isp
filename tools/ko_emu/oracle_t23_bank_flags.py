#!/usr/bin/env python3
"""oracle_t23_bank_flags.py STOCK_T23_KO OUR_T23_KO_O [--n 150] [--seed 1906]

T23 register 0xc (block switches) and the zone sizes of the white balance statistics, openimp #2686, #2687, #2688.
 night / custom switch: stock tisp_day_or_night_s_ctrl(0, 1) against regtrace_t23_source_mode_flags_apply
 stream restart with the night bank: the same stock value against core_bypass_value + bypass_overrides
 AWB grid: tiziano_awb_init(height, width), 0xb008..0xb024, against regtrace_t23_source_awb_write_stats_startup
OUR_T23_KO_O = tx-isp-t23.o built with -fkeep-static-functions.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0
ap = argparse.ArgumentParser(); ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=150); ap.add_argument("--seed", type=int, default=1906)
a = ap.parse_args(); rnd = random.Random(a.seed); NM = "oracle_t23_bank_flags"; BANK = 0x15844
SIZES = [(1280, 720), (1920, 1080), (2304, 1296), (640, 360), (1600, 1200), (2560, 1440), (1296, 736), (720, 576)]
def side(path, extra, need):
    regs = {}
    def wr(e): regs[e.get_reg(UC_MIPS_REG_A0)] = e.get_reg(UC_MIPS_REG_A1); return 0
    # gcc knows which registers our small functions leave alone (ipa-ra): a trapped one keeps v0
    h = {n: (lambda e: e.get_reg(UC_MIPS_REG_V0)) for n in ["printk", "isp_printf", "__wake_up", "system_irq_func_set", "tisp_event_set_cb"] + extra}
    h["system_reg_write"] = wr; h["system_reg_read"] = lambda e: regs.get(e.get_reg(UC_MIPS_REG_A0), 0)
    e = KoEmu(path, hle=h, max_insns=20_000_000)
    for n in need + ["system_reg_write"]:
        if n not in e.symaddr: sys.exit("%s: %s missing in %s" % (NM, n, path))
    for n in h:
        if n in e.symaddr: e.stubname[e.symaddr[n]] = n
    return e, regs
def call(e, f, *v):
    r = e.call(f, *v)     # the instruction cap ends a call without a stop reason
    if r.stop or r.insns >= e.max_insns: sys.exit("%s: %s stopped: %s after %d" % (NM, f, r.stop, r.insns))
    return r.v0 & 0xffffffff
DN = ["tiziano_%s_dn_params_refresh" % b for b in "defog ae awb dmsc sharpen mdns sdns gib lsc ccm clm gamma adr dpc af bcsh ydns".split()]
V, vr = side(a.stock, DN + ["tiziano_awb_params_refresh", "Tiziano_awb_set_gain", "system_reg_write_awb", "tiziano_awb_set_lum_th_freq"],
             DN + ["tisp_day_or_night_s_ctrl", "tparams_night", "tiziano_awb_init", "_awb_parameter"])
P = "regtrace_t23_source_"
O, rg = side(a.ours, ["t23x_awb_set_hardware_param", P + "awb_hlil_reset", "strlen", "strcmp", "strncmp"],
             [P + x for x in ("mode_flags_apply", "core_bypass_value", "bypass_overrides", "active_bank", "core_tuning_path", "awb_write_stats_startup", "sensor_width", "sensor_height")])
w32 = lambda e, p, *v: e.write(p, struct.pack("<%dI" % len(v), *[x & 0xffffffff for x in v]))
fobj = O.alloc(256)
FILE = {"private_filp_open": lambda e: fobj, "private_vfs_read": lambda e: (e.write(e.get_reg(UC_MIPS_REG_A1), bytes(128)), 128)[1]}
FILE.update({n[8:]: f for n, f in FILE.items()}); FILE["filp_close"] = lambda e: 0
bad = {"switch": 0, "restart": 0, "grid": 0}
def cmp(k, what, x, y):
    if x != y:
        bad[k] += 1
        if bad[k] <= 2: print("%s %s: stock %s ours %s" % (k, what, x, y))
hx = lambda v: "%#x" % v
bv = V.alloc(BANK); bo = O.alloc(BANK); out = O.alloc(16); w32(V, V.symaddr["tparams_night"], bv); w32(O, O.symaddr[P + "active_bank"], bo)
w32(O, O.symaddr[P + "core_tuning_path"], O.alloc(16, b"/bin\0"))   # a read of the day flags from the file gives none
O.gp = O.alloc(256)
O.stubname.update({O.symaddr[n]: n for n in FILE if n in O.symaddr}); O.hle.update(FILE)
masks = [0, 0xffffffff] + [1 << i for i in range(32)] + [0xffffffff ^ 1 << i for i in range(32)] + [rnd.getrandbits(32) for _ in range(a.n)]
seen = set()
for m in masks:
    f = [m >> i & 1 for i in range(32)]; w32(V, bv, *f); w32(O, bo, *f)
    vr.clear(); vr[0xc] = rnd.getrandbits(32); call(V, "tisp_day_or_night_s_ctrl", 0, 1); s = vr[0xc]; seen.add(s)
    rg.clear(); call(O, P + "mode_flags_apply", bo)
    if 0xc not in rg: sys.exit("%s: ours wrote no 0xc" % NM)
    cmp("switch", hx(m), hx(s), hx(rg[0xc]))
    if call(O, P + "core_bypass_value", out): sys.exit("%s: core_bypass_value failed" % NM)
    cmp("restart", hx(m), hx(s), hx(call(O, P + "bypass_overrides", struct.unpack("<I", O.read(out, 4))[0])))
if len(seen) < 60: sys.exit("%s: stock gave only %d values" % (NM, len(seen)))
G = range(0xb008, 0xb028, 4)
for w, h in SIZES:
    w32(V, V.symaddr["_awb_parameter"], 1, 15, 1, 15)
    vr.clear(); call(V, "tiziano_awb_init", h, w)   # height first
    w32(O, O.symaddr[P + "sensor_width"], w); w32(O, O.symaddr[P + "sensor_height"], h); rg.clear(); call(O, P + "awb_write_stats_startup")
    if any(r not in x for r in G for x in (vr, rg)): sys.exit("%s: grid not written" % NM)
    cmp("grid", "%dx%d" % (w, h), [hx(vr[r]) for r in G], [hx(rg[r]) for r in G])
print("%s: %d switches, %d sizes, mismatches %s" % (NM, len(masks), len(SIZES), bad)); sys.exit(1 if any(bad.values()) else 0)
