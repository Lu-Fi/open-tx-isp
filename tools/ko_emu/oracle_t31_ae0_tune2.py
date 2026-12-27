#!/usr/bin/env python3
"""oracle_t31_ae0_tune2.py VENDOR_T31_KO OUR_O --set pin|split|scene [--n 3000] [--seed 2019] [--quiet]

openimp #2019 / #2017 / #2016 / #2044: the whole stock ae0_tune2 (tx-isp-t31.ko, 47 arguments) against our ae0_tune2
(OUR_O = tests/t31_binoracle/ae0tune.c built by tests/t33_binoracle/build_emu.sh) in Unicorn, ae_speed 0.
  pin    ctrls[13] = 1 (pinned integration time), minimum tuple 1 line / 1.0 / 1.0
  split  ctrls[13] = 0 / 1 / 2, any minimum tuple; compared like pin: IT / AG / DG, the pinned IT, the new EV
  scene  as split, plus the scene mode, the stable flag and counter, the FIFO and the state words
Ours may only differ where the driver guards a zero the stock passes on: IT 0 -> 1 line in the free split, gain 0 -> 1.0.
Every stock instruction of phase H / I (0x50c18..0x512f0) that the set can reach must run.  Exit 1 on a mismatch, a fault
or a stock instruction that never ran.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_PC

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--set", choices=("pin", "split", "scene"), required=True)
ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=2019); ap.add_argument("--quiet", action="store_true")
a = ap.parse_args()
def div64(e):
    a0, a1, a2, a3 = (e.get_reg(UC_MIPS_REG_A0 + k) & 0xffffffff for k in range(4))
    r = (a1 << 32 | a0) // ((a3 << 32 | a2) or 1); return (r & 0xffffffff, r >> 32)
HLE = {"tisp_event_push": lambda e: 0, "printk": lambda e: 0, "arch_local_irq_save": lambda e: 0, "arch_local_irq_restore": lambda e: 0, "div64_u64": div64}
V = KoEmu(a.vendor, hle=HLE); O = KoEmu(a.ours, hle=HLE)
if "tisp_event_push" in V.symaddr: V.write(V.symaddr["tisp_event_push"], struct.pack("<2I", 0x03e00008, 0x00001021))      # the event queue is not part of the test: jr ra; move v0,zero
def r32(e, ad): return struct.unpack("<I", e.read(ad, 4))[0]
def rw(e, ad, n): return list(struct.unpack("<%dI" % n, e.read(ad, 4 * n)))
def ww(e, ad, v): e.write(ad, struct.pack("<%dI" % len(v), *[x & 0xffffffff for x in v]))
FN = V.symaddr["ae0_tune2"]
# the phase H / I part must be the code this oracle was written for (offsets are the same in both known stock builds)
for off, ins in {0xb3c: 0x8c620034, 0xef0: 0x8c64000c, 0xff8: 0x8fa30230, 0x1074: 0x8fa20224}.items():
    if r32(V, FN + off) != ins:
        sys.exit("oracle_t31_ae0_tune2: stock ae0_tune2+%#x is %08x (another module build?)" % (off, r32(V, FN + off)))
FTW = next(k for k in V.symaddr if k.startswith("ftune_wmeans."))
H0, H1 = 0xb10, 0x11ec
ran = set(); V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: ran.add(ad - FN), None, FN + H0, FN + H1)
buf = {k: V.alloc(4 * n) for k, n in dict(exp=11, ev=10, at=10, cur=6, out=8, stat=5, fifo=16, lut=120, defl=3, step=5, th=4, tol=4, q=2,
                                          hist=256, nodes=8, comp=6, sev=10, sat=10, extra=10, lim=8, ratios=2, zero=16).items()}
OP = O.alloc(12)

def vendor(c):
    for k in ("exp", "ev", "at", "cur", "stat", "fifo", "lut", "defl", "step", "th", "tol", "q", "hist", "nodes", "comp", "extra", "ratios"): ww(V, buf[k], c[k])
    ww(V, buf["lim"], c["max"] + c["min"]); ww(V, buf["out"], [0] * 8); ww(V, buf["zero"], [0] * 16)
    ww(V, V.symaddr["tisp_ae_ctrls"], c["ctrls"]); ww(V, V.symaddr["_ae_parameter"], c["par"]); ww(V, V.symaddr["tiziano_gib_config_line"], [0, 0, 0, c["deir"]])
    ww(V, V.symaddr["IspAeFlag"], [c["flag"], 0, 0, 0, 0] + c["state"])
    ww(V, V.symaddr[FTW], [c["ftw"]]); ww(V, V.symaddr["ae_ev_init_en"], [c["init_en"]]); ww(V, V.symaddr["ae_ev_init_strict"], [c["init_ev"]])
    p, z, l = buf, buf["zero"], buf["lim"]
    args = [p["exp"], z, p["ev"], z, p["at"], p["cur"], p["out"], p["stat"], p["fifo"], p["lut"], p["defl"], p["step"], z, p["th"], p["tol"], p["q"],
            p["hist"], p["nodes"], p["comp"], p["sev"], p["sat"], p["extra"], z, l, l + 4, z, l + 8, l + 12, l + 16, z, l + 20] + [z] * 8 + \
           [c["sample"], p["ratios"], c["bright"], c["bright_th"], c["dark"], c["dark_th"], c["mean_a"], c["mean_b"]]
    r = V.call("ae0_tune2", *args[:4], stack_args=args[4:])
    if r.stop: return dict(stop="stock %s at %s" % (r.stop, V.where(V.get_reg(UC_MIPS_REG_PC))))
    s = V.symaddr["IspAeFlag"]
    return dict(tuple=rw(V, p["out"], 3), pin=r32(V, V.symaddr["tisp_ae_ctrls"] + 12), ev=r32(V, V.symaddr["_ae_ev"]), stat=rw(V, p["stat"], 5),
                fifo=rw(V, p["fifo"], 15), state=rw(V, s + 20, 3), ftw=r32(V, V.symaddr[FTW]))

def ours(c):
    S = O.symaddr
    def st(k, v):
        if k in S: ww(O, S[k], v if isinstance(v, list) else [v])
    for k, n in (("exp", "_exp_parameter"), ("ev", "ae0_ev_list"), ("at", "ae_at_list"), ("stat", "_ae_stat"), ("fifo", "ae0_ev_fifo"), ("lut", "_deflick_lut"),
                 ("defl", "_deflicker_para"), ("step", "ae_ev_step"), ("th", "ae_scene_mode_th"), ("tol", "ae_stable_tol"), ("q", "_AePointPos"), ("hist", "ae_hist_bins"),
                 ("nodes", "_nodes_num"), ("comp", "ae_comp_param"), ("extra", "ae_extra_at_list"), ("ratios", "ae0_wm2_ratios"), ("ctrls", "tisp_ae_ctrls"), ("par", "_ae_parameter")):
        if n not in S: sys.exit("oracle_t31_ae0_tune2: no symbol %s in %s" % (n, a.ours))
        st(n, c[k])
    # the running tuple: _ae_reg[0] and the requested gains (docs/BEYOND_VENDOR.md #1473), one storage or the old copies (#1879)
    st("_ae_reg", [c["cur"][0]]); st("ae0_req_ag", c["cur"][1]); st("ae0_req_dg", c["cur"][2]); st("data_c46a8", c["ctrls"][3])
    st("ae_exp_th", [c["max"][0], c["max"][1], 0x400, c["max"][2], c["min"][0], c["min"][1], 0x400, c["min"][2]])
    st("tiziano_gib_config_line", [0, 0, 0, c["deir"]]); st("ae_hist_scale_enable", 1); st("ae_wdr_mode", 0)
    st("IspAeFlag", c["flag"]); st("ftune_wmeans_state", c["ftw"]); st("ae_ev_init_en", c["init_en"]); st("ae_ev_init_strict", c["init_ev"])
    for k, v in zip(("data_a0df4", "data_a0df8", "data_a0dfc"), c["state"]): st(k, v)
    st("ae_hist_bright_sum", c["bright"]); st("ae_hist_dark_sum", c["dark"]); st("ae0_wm2_b_ratio", c["mean_a"]); st("ae0_wm2_r_ratio", c["mean_b"])
    st("_scene_para", [0, 0, c["bright_th"], 0, c["dark_th"]] + [0] * 6); st("s4_2_flag", c["junk"])
    r = O.call("bo_ae0_tune2", c["sample"], 10, c["sample"], OP, stack_args=[OP + 4, OP + 8])
    if r.stop: return dict(stop="ours %s" % r.stop)
    return dict(tuple=rw(O, OP, 3), pin=r32(O, S["data_c46a8"]) if "data_c46a8" in S else r32(O, S["tisp_ae_ctrls"] + 12), ev=r32(O, S["_ae_ev"]), stat=rw(O, S["_ae_stat"], 5),
                fifo=rw(O, S["ae0_ev_fifo"], 15), state=[r32(O, S[k]) for k in ("data_a0df4", "data_a0df8", "data_a0dfc")], ftw=r32(O, S["ftune_wmeans_state"]))

R = random.Random(a.seed); ch = R.choice; rr = R.randrange
def case(i):
    q = 10; one = 1 << q       # the EV nodes stay distinct after the scaling of phases A, B: two equal ones make the stock tisp_ae_target divide by zero
    smp = ch([rr(1, 256), rr(1, 256), rr(1, 60), 41, 40, 255])
    tgt = ch([rr(20, 120), 0x3c, max(1, smp + rr(-6, 7))])
    evl = sorted(R.sample(range(8, 1 << rr(8, 17), 8), 10)); atl = sorted((rr(10, 120) for _ in range(10)), reverse=True)
    mx = [rr(200, 2200), ch([rr(0x400, 0x10000), 0x4000, 0x400]), ch([rr(0x400, 0x4000), 0x400, 0x1000])]
    mn = [1, 0x400, 0x400] if a.set == "pin" else [ch([1, 2, 4, rr(1, 40)]), ch([0x400, 0x400, rr(0x400, 0x900)]), ch([0x400, 0x400, rr(0x400, 0x600)])]
    pin = ch([1, rr(1, 60), rr(1, 2400), mx[0], mx[0] + 1])
    it = ch([pin, rr(1, mx[0] + 1), rr(1, 30)]); cur = [max(1, min(it, mx[0])), ch([0x400, 0x400, rr(0x400, mx[1] + 1)]), ch([0x400, 0x400, rr(0x400, mx[2] + 1)]), 0, 0, 0]
    node = ch([rr(20, 400), 225, 281, rr(1, 20)]); nn = max(1, min(30, mx[0] // node))
    ctrls = [rr(1, 1 << 16) for _ in range(38)]
    ctrls[0] = 0; ctrls[3] = pin; ctrls[5] = mx[1]; ctrls[7] = mx[0]; ctrls[8] = mx[2]; ctrls[30], ctrls[28], ctrls[31] = mn[0], mn[1], mn[2]
    ctrls[13] = 1 if a.set == "pin" else ch([0, 0, 0, 1, 1, 2])
    m1, m2 = ch([rr(0, 256), rr(30, 50), 40, 41]), ch([rr(0, 256), rr(30, 50), 40, 41]); s1, s2 = rr(0, 5000), rr(0, 5000)
    return dict(exp=[rr(1, 4000), ch([1, 2, 3, 5, 10]), rr(0, 17), 0, 0, 0, 0, rr(0, 3), rr(0, 6), 0, rr(1, 5)], ev=evl, at=atl, cur=cur,
                stat=[tgt, ch([0, 0, 0, 1, 1, 2]), rr(0, 256), rr(0, 3), ch([0, 0, 1, 2, 4, 9, 254, 255, 256])], fifo=[max(1, smp + rr(-8, 9)) if R.random() < 0.7 else rr(1, 256) for _ in range(15)] + [0x5a],
                lut=[node * (k + 1) for k in range(nn)] + [0] * (120 - nn), defl=[ch([0, 1, 1, 1, 2]), ch([0, 1, 1, 2]), ch([rr(1, 120), 0x3c])], nodes=[nn - 1] + [0] * 7,
                step=[ch([0x9a, rr(1, 0x400)]), ch([0x33, 0x9a, rr(1, 0x400)]), ch([4, 0, rr(0, 0x40)]), rr(0, 0x800), rr(0, 0x400)],
                th=[ch([rr(0, 0x1000), 0x400, 0x200, 0x800]) for _ in range(4)], tol=[ch([0x500, 0x420]), ch([0x300, 0x3e0]), rr(0, 20), rr(0, 20)], q=[q, 0], hist=[rr(0, 60) for _ in range(256)],
                comp=[ch([0, 0, 1, 2]), 0x80, 0x80, 0, 0, 0], extra=[rr(1, 0x100) for _ in range(10)], ratios=[rr(0, one + 1), rr(0, one + 1)],
                max=mx, min=mn, ctrls=ctrls, par=[0, 15, 0, 15, 8] + [0] * 14 + [8] + [0] * 22, deir=ch([0, 0, 0, 1]), flag=ch([0, 0, 0, 0, 1]), ftw=ch([0, 1]), init_en=ch([0, 0, 0, 1]), init_ev=rr(1, 1 << 20),
                state=[ch([0, 0, 1]), ch([0, 0, 1]), ch([0, 1, 1])], sample=smp, bright=s1, bright_th=ch([s1, rr(0, 5000)]), dark=s2, dark_th=ch([s2, rr(0, 5000)]), mean_a=m1, mean_b=m2, junk=ch([0, 1]))

KEYS = ("tuple", "pin", "ev") if a.set != "scene" else ("tuple", "pin", "ev", "stat", "fifo", "state", "ftw")
bad = 0; kinds = {}
for i in range(a.n):
    c = case(i); v, o = vendor(c), ours(c)
    if "stop" not in v:
        t = v["tuple"]
        if c["ctrls"][13] == 0 and t[0] == 0 and o.get("tuple", [0])[0] == 1: t[0] = 1
        for k in (1, 2): t[k] = t[k] or 1 << c["q"][0]
    d = [k for k in KEYS if v.get(k) != o.get(k)] if "stop" not in v and "stop" not in o else ["fault"]
    if d:
        bad += 1
        for k in d: kinds[k] = kinds.get(k, 0) + 1
        if bad <= 3 and not a.quiet:
            print("MISMATCH case %d split %u flag %u stable %u it %u pin %u max %s min %s defl %s" % (i, c["ctrls"][13], c["flag"], c["stat"][1], c["cur"][0], c["ctrls"][3], c["max"], c["min"], c["defl"]))
            for k in d: print("  %-6s stock %s ours %s" % (k, v.get(k, v.get("stop")), o.get(k, o.get("stop"))))
# not reachable: walk-back below the second node ends at 1 only for long node lists; the pin set never takes the free split
want = set(range(H0, H1, 4)) - {off for off in range(H0, H1, 4) if r32(V, FN + off) == 0}
if a.set == "pin": want -= set(range(0xb50, 0xee8)) | set(range(0xfe0, 0xfec)) | set(range(0x1198, 0x11a4))
miss = sorted(want - ran)
print("oracle_t31_ae0_tune2 %s: %d cases, %d mismatches%s, stock phase H/I instructions run %d/%d%s" % (a.set, a.n, bad, " %s" % kinds if kinds else "", len(want) - len(miss), len(want),
      "" if not miss else " (never run: %s)" % " ".join("+%#x" % x for x in miss[:40])))
sys.exit(1 if bad or miss else 0)
