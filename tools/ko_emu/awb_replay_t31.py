#!/usr/bin/env python3
"""awb_replay_t31.py VENDOR_T31_KO OUR_TUNING_O BIN [--rec awbrec.txt] [--modes ...] [--out DIR]

AWB study 2026-12-02 (#1133): host replay of AWB zone statistics through the stock T31 AWB (vendor tx-isp-t31.ko) and
through ours (a mipsel build of driver/t31/tx_isp_tuning.c linked -r with tx_isp_t31_awb_gwfb.o, see
tools/awb_replay_t31.sh) with every AWB study mode, in Unicorn, frame by frame.  Reports the WB gain / CT trajectory
of each mode next to the vendor one: the expected light-box result before the box runs.

Inputs: --rec = an awbrec recording (audit/awb1202/recorder, "S ... ev <6 words> ... zr/zg/zb <225 x %02x>" lines;
zone means -> sums with a fixed pixel count, EV = ev word --ev-word, scaled by --ev-mul); without --rec the synthetic
scenario set runs:
  ctstep   grey at ~3000 K, step to ~5000 K, back                    (awb.ct_switch.settle_s)
  evsweep  grey, AWB EV swept across _awb_mode[0] / [1] and back      (awb.ev_threshold.jump)
  card     grey, then a saturated card over 80 % of the zones, back   (awb.colour_card.dE00_grey)
  allsat   grey, then every zone one saturated colour, back           (detector failure, item A)
Greys are found on the bin: the raw R/G, B/G grid point whose stock one-frame CT is closest to 3000 / 5000 K.
Modes (symbol = value in our object; every mode starts from tiziano_awb_init on fresh emulators):
  stock (all 0; must equal the vendor frame by frame = the switch-off proof), gw1, gw2, gw3 (awb_gw_fallback),
  evb (awb_ev_blend 1), sat1, sat2 (awb_sat_weight), all (gw3 + evb + sat1).
Output: DIR/<scenario>.csv (frame, ev, vendor r/b gain + CT, per mode r/b gain + CT) and DIR/summary.json + a text table:
max per-frame gain step %, total excursion %, settle frames (2 %) after each stimulus change, final gains vs vendor.
Exit 1 when the stock mode differs from the vendor in any frame.
Nothing of the vendor module is stored here: point it at your own copy.
"""
import argparse, json, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3

MODES = {"stock": {}, "gw1": {"awb_gw_fallback": 1}, "gw2": {"awb_gw_fallback": 2}, "gw3": {"awb_gw_fallback": 3},
         "evb": {"awb_ev_blend": 1}, "sat1": {"awb_sat_weight": 1}, "sat2": {"awb_sat_weight": 2},
         "all": {"awb_gw_fallback": 3, "awb_ev_blend": 1, "awb_sat_weight": 1}}
SWITCHES = ("awb_gw_fallback", "awb_ev_blend", "awb_sat_weight")
T1X_CNT = 4 * (3 + 4 + 2 + 4 + 2 + 225 + 225 + 2 + 2 + 1 + 225)   # offset of blend_frames in tx_isp_awb_t1x_state
ap = argparse.ArgumentParser()
ap.add_argument("oem"); ap.add_argument("our"); ap.add_argument("bin")
ap.add_argument("--rec"); ap.add_argument("--ev-word", type=int, default=0); ap.add_argument("--ev-mul", type=float, default=1.0)
ap.add_argument("--pix", type=int, default=1000); ap.add_argument("--modes", default=",".join(MODES))
ap.add_argument("--scenarios", default="ctstep,evsweep,card,allsat"); ap.add_argument("--out", default="awb_replay_out")
ap.add_argument("--hold", type=int, default=12, help="frames per synthetic stimulus phase")
a = ap.parse_args()
A = lambda e, r: e.get_reg(r)
NOP = ("printk", "isp_printf", "private_complete", "complete", "schedule_work", "tisp_event_push", "tisp_event_push.isra.0",
       "system_irq_func_set", "tisp_event_set_cb", "tisp_rdns_awb_gain_updata", "private_dma_cache_sync", "__might_sleep",
       "arch_local_irq_save", "arch_local_irq_restore", "mutex_lock", "mutex_unlock", "_raw_spin_lock_irqsave",
       "_raw_spin_unlock_irqrestore", "queue_work_on", "queue_work", "__wake_up", "complete_all")


def div64(e):
    n = A(e, UC_MIPS_REG_A0) | A(e, UC_MIPS_REG_A1) << 32; d = A(e, UC_MIPS_REG_A2) | A(e, UC_MIPS_REG_A3) << 32
    q = n // d if d else 0
    return (q & 0xffffffff, q >> 32)


def mkemu(path, defined_as_stub):
    rec = []
    hle = {"system_reg_write_awb": lambda e: rec.append((A(e, UC_MIPS_REG_A1), A(e, UC_MIPS_REG_A2))) or 0,
           "system_reg_write": lambda e: rec.append((A(e, UC_MIPS_REG_A0), A(e, UC_MIPS_REG_A1))) or 0,
           "system_reg_read": lambda e: 0, "div64_u64": div64,
           "tisp_ae_mean_update": lambda e: (e.write(A(e, UC_MIPS_REG_A0), struct.pack("<I", 128)),
                                             e.write(A(e, UC_MIPS_REG_A1), struct.pack("<I", 0x400)), 0)[2],
           "tisp_ae_get_y_zone_sum": lambda e: (e.write(A(e, UC_MIPS_REG_A0), struct.pack("<Q", 128 * 225)),
                                                e.write(A(e, UC_MIPS_REG_A1), struct.pack("<I", 225)), 0)[2]}
    for n in NOP:
        hle.setdefault(n, lambda e: 0)
    e = KoEmu(path, hle=hle, max_insns=50_000_000)
    for n in defined_as_stub:
        if n in e.symaddr:
            e.stubname[e.symaddr[n]] = n
    e.rec = rec; e.last = {}
    return e


def w32(e, sym, vals): e.write(e.addr(sym), struct.pack("<%dI" % len(vals), *vals))
def r32(e, sym, n): return list(struct.unpack("<%dI" % n, e.read(e.addr(sym), 4 * n)))


DAY = open(a.bin, "rb").read()[0x18:0x18 + 0x137f0]


def setup_v():
    V = mkemu(a.oem, ["system_reg_write_awb", "system_reg_write", "system_reg_read", "tisp_event_push", "private_complete",
                      "system_irq_func_set", "tisp_event_set_cb", "isp_printf", "tisp_rdns_awb_gain_updata",
                      "tisp_ae_mean_update"])
    V.write(V.addr("tparams") + 0x111c0, DAY)   # day block = tparams + 0x111c0 (any T31 ko, #1638)
    V.call("tiziano_awb_init", 1440, 2560); V.rec.clear()
    return V


def setup_o(mode):
    O = mkemu(a.our, ["tisp_event_push.isra.0", "tisp_event_push"])
    w32(O, "tparams_day", [O.alloc(len(DAY), DAY)]); w32(O, "tuning_bin_loaded", [1])
    for s in SWITCHES:
        if s in O.symaddr:
            w32(O, s, [MODES[mode].get(s, 0)])
        elif MODES[mode].get(s):
            sys.exit("our object has no %s (build with tools/awb_replay_t31.sh)" % s)
    O.call("tiziano_awb_init", 1440, 2560); O.rec.clear()
    return O


def jitter(seq):
    """0.4 % per-zone noise per frame (seeded): identical statistics hit the stock 'scene unchanged' skip"""
    rnd = random.Random(11); out = []
    for st, ev, l in seq:
        out.append(([[max(0, int(x * (1 + rnd.gauss(0, 0.004)))) for x in arr] for arr in st[:3]] + [st[3]], ev, l))
    return out


def frame(e, st, ev):
    for sym, arr in zip(("awb_array_r", "awb_array_g", "awb_array_b", "awb_array_p"), st):
        w32(e, sym, arr)
    e.call("tisp_awb_ev_update", ev)
    r = e.call("JZ_Isp_Awb")
    if r.stop or e.unmapped:
        sys.exit("JZ_Isp_Awb stopped: %s %s" % (r.stop, e.unmapped))
    for reg, v in e.rec:
        if 0x1800 <= reg <= 0x1810:
            e.last[reg] = v
    e.rec.clear()
    # 0x1804 / 0x1808 = 0x04000000 | gain << 2 (JZ_Isp_Awb_Awbg2reg): report the R / B gain (0x100 = 1.0)
    return ((e.last.get(0x1804, 0) & 0xffff) >> 2, (e.last.get(0x1808, 0) & 0xffff) >> 2, r32(e, "_awb_ct", 1)[0])


def grey(rg, bg, pix):
    return [[int(64 * rg * pix)] * 225, [64 * pix] * 225, [int(64 * bg * pix)] * 225, [pix] * 225]


def card(rg, bg, pix, share, crg, cbg, seed=3):
    rnd = random.Random(seed); st = grey(rg, bg, pix)
    for z in rnd.sample(range(225), int(225 * share)):
        st[0][z] = int(64 * crg * pix); st[2][z] = int(64 * cbg * pix)
    return st


def find_points(pix, ev):
    """greys = valid detections (our stock object's Ct_Detect failure counter does not move) closest to 3000 / 5000 K;
    sat = a failing (no white zone) colour farthest from both greys; card = a still-valid colour farthest from both
    greys (a coloured object inside the mesh weight: it pulls the estimate, item C)"""
    O = setup_o("stock"); best = {3000: None, 5000: None}; fails = []; valid = []
    for i in range(3, 41, 2):
        for j in range(3, 41, 2):
            O.call("tiziano_awb_init", 1440, 2560); O.rec.clear(); O.last = {}
            f0 = r32(O, "t31_awb_gwfb_stats", 1)[0]; g = frame(O, grey(i / 20, j / 20, pix), ev)
            if r32(O, "t31_awb_gwfb_stats", 1)[0] != f0:
                fails.append((i / 20, j / 20)); continue
            valid.append((i / 20, j / 20, g[2]))
            for k in best:
                if best[k] is None or abs(g[2] - k) < abs(best[k][2] - k):
                    best[k] = (i / 20, j / 20, g[2])
    sat = card_c = None
    far = lambda c: min((c[0] - best[k][0]) ** 2 + (c[1] - best[k][1]) ** 2 for k in best)
    if best[3000] and best[5000] and fails:
        sat = max(fails, key=far)
        card_c = max([v[:2] for v in valid], key=far) if valid else None
    return best, sat, card_c


def parse_rec(path):
    out = []
    for ln in open(path):
        t = ln.split()
        if not t or t[0] != "S" or "zr" not in t:
            continue
        ev = int(int(t[t.index("ev") + 1 + a.ev_word]) * a.ev_mul)
        z = [bytes.fromhex(t[t.index(k) + 1]) for k in ("zr", "zg", "zb")]
        p = a.pix
        out.append(([[v * p for v in z[0]], [v * p for v in z[1]], [v * p for v in z[2]], [p if z[1][q] else 0 for q in range(225)]], ev, ""))
    return out


def indoor_ev(mode3):
    return ((mode3[1] + (mode3[1] - mode3[0])) << 10) if mode3[1] > mode3[0] else 0x40000


def scenarios(th, mode3, greys, sat, card_c):
    pix = max(a.pix, th + 1); H = a.hold
    g3, g5 = greys[3000], greys[5000]
    ev_in = indoor_ev(mode3)
    sc = {}
    sc["ctstep"] = [(grey(g3[0], g3[1], pix), ev_in, "3000")] * H + [(grey(g5[0], g5[1], pix), ev_in, "5000")] * (2 * H) + \
                   [(grey(g3[0], g3[1], pix), ev_in, "3000")] * (2 * H)
    lo, hi = mode3[0], mode3[1]; span = max(1, (hi - lo) // 3); top = hi + 2 * span; seq = []
    steps = list(range(max(0, lo - 2 * span), top + 1, max(1, (top - max(0, lo - 2 * span)) // 40)))
    for u in steps + steps[::-1]:
        seq += [(grey(g3[0], g3[1], pix), u << 10, "ev%d" % u)] * 2
    sc["evsweep"] = seq
    sc["card"] = [(grey(g5[0], g5[1], pix), ev_in, "grey")] * H + [(card(g5[0], g5[1], pix, 0.6, card_c[0], card_c[1]), ev_in, "card")] * (2 * H) + \
                 [(grey(g5[0], g5[1], pix), ev_in, "grey")] * (2 * H)
    sc["allsat"] = [(grey(g5[0], g5[1], pix), ev_in, "grey")] * H + [(card(g5[0], g5[1], pix, 1.0, sat[0], sat[1]), ev_in, "sat")] * (2 * H) + \
                   [(grey(g5[0], g5[1], pix), ev_in, "grey")] * (2 * H)
    return {k: jitter(v) for k, v in sc.items() if k in a.scenarios.split(",")}


def metrics(tr, labels):
    def pct(x, y): return 100.0 * abs(x - y) / max(1, y)
    steps = [max(pct(tr[i][0], tr[i - 1][0]), pct(tr[i][1], tr[i - 1][1])) for i in range(1, len(tr))]
    r0, b0 = tr[0][0], tr[0][1]
    exc = max(max(pct(t[0], r0), pct(t[1], b0)) for t in tr)
    settle = []
    starts = [0] + [i for i in range(1, len(labels)) if labels[i] != labels[i - 1]]
    for k, s in enumerate(starts):
        e = starts[k + 1] if k + 1 < len(starts) else len(labels)
        fr, fb = tr[e - 1][0], tr[e - 1][1]; n = None
        for i in range(s, e):
            if all(pct(tr[j][0], fr) <= 2 and pct(tr[j][1], fb) <= 2 for j in range(i, e)):
                n = i - s; break
        settle.append(n)
    return {"max_step_pct": round(max(steps) if steps else 0, 2), "excursion_pct": round(exc, 2),
            "settle_frames": settle, "final": tr[-1]}


os.makedirs(a.out, exist_ok=True)
V0 = setup_v(); th = r32(V0, "_pixel_cnt_th", 1)[0]; mode3 = r32(V0, "_awb_mode", 3)
if a.rec:
    sc = {"rec": parse_rec(a.rec)}
else:
    greys, sat, card_c = find_points(max(a.pix, th + 1), indoor_ev(mode3))
    if not greys[3000] or not greys[5000] or not sat or not card_c:
        sys.exit("no grey / no failing colour found on this bin")
    print("greys (raw R/G, B/G, stock CT): 3000 ~ %s, 5000 ~ %s; failing colour (no white zone) %s; card colour (valid) %s; "
          "_awb_mode %s, _pixel_cnt_th %d" % (greys[3000], greys[5000], sat, card_c, mode3, th))
    summary_pts = {"grey3000": greys[3000], "grey5000": greys[5000], "sat": sat, "card": card_c}
    sc = scenarios(th, mode3, greys, sat, card_c)
modes = [m for m in a.modes.split(",") if m in MODES]
summary = {"bin": os.path.basename(a.bin), "awb_mode": mode3, "points": None if a.rec else summary_pts, "scenarios": {}, "detect_fail": {}}
bad = 0
for name, seq in sc.items():
    V = setup_v(); vt = [frame(V, st, ev) for st, ev, _ in seq]
    rows = {"vendor": vt}; labels = [l for _, _, l in seq]
    for m in modes:
        O = setup_o(m); rows[m] = [frame(O, st, ev) for st, ev, _ in seq]
        summary["detect_fail"].setdefault(name, {})[m] = r32(O, "t31_awb_gwfb_stats", 5)
        if "t31_awb_t1x_state" in O.symaddr:   # blend_frames / satw_frames / restore_skip (struct tx_isp_awb_t1x_state)
            summary.setdefault("t1x", {}).setdefault(name, {})[m] = list(struct.unpack("<3I", O.read(O.addr("t31_awb_t1x_state") + T1X_CNT, 12)))
        if m == "stock":
            d = sum(1 for x, y in zip(vt, rows[m]) if x != y)
            if d:
                bad += d; print("%s: stock mode differs from the vendor in %d frames" % (name, d))
    with open(os.path.join(a.out, name + ".csv"), "w") as f:
        f.write("frame,ev,label," + ",".join("%s_r,%s_b,%s_ct" % (k, k, k) for k in rows) + "\n")
        for i, (st, ev, l) in enumerate(seq):
            f.write("%d,%d,%s,%s\n" % (i, ev, l, ",".join("%d,%d,%d" % rows[k][i] for k in rows)))
    summary["scenarios"][name] = {k: metrics(v, labels) for k, v in rows.items()}
json.dump(summary, open(os.path.join(a.out, "summary.json"), "w"), indent=1)
for name, d in summary["scenarios"].items():
    print("== %s (%d frames)" % (name, len(sc[name])))
    print("  %-7s %9s %9s  %-22s %s" % ("mode", "maxstep%", "excurs%", "settle frames/phase", "final r/b/CT"))
    for k, m in d.items():
        st = m["settle_frames"] if len(m["settle_frames"]) <= 6 else "max %s of %d" % (max(x or 0 for x in m["settle_frames"]), len(m["settle_frames"]))
        print("  %-7s %9.2f %9.2f  %-22s %s" % (k, m["max_step_pct"], m["excursion_pct"], st, m["final"]))
print("t1x counters (blend, satw, restore_skip):", json.dumps(summary.get("t1x", {})))
print("awb_replay_t31: stock-vs-vendor frame mismatches %d" % bad)
sys.exit(1 if bad else 0)
