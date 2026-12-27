#!/usr/bin/env python3
"""diff_t31_awb_fpga.py OEM.ko OUR_TUNING.o BIN [BIN ...] [--n 40] [--frames 16] [--seed 1]

T31 AWB frame chain (openimp #1125): run the stock JZ_Isp_Awb of the vendor tx-isp-t31.ko and ours (JZ_Isp_Awb of a
mipsel build of driver/t31/tx_isp_tuning.c, i.e. tx_isp_tuning.o) in Unicorn on the same tuning bin and the same AWB
zone statistics, frame by frame, and compare after every frame:
  - the AWB register writes (WB gains 0x1804..0x1810, AWB statistics thresholds 0xb0xx) in order,
  - the WB gains in effect (last written 0x1804 / 0x1808),
  - _awb_ct and _awb_mf_para (ramp state).
Both sides start with tiziano_awb_init(1440, 2560) on the bin's day block.  Scenes: random zone statistics around a
random grey (R/G, B/G), coloured zones, zones without green and with pixels around _pixel_cnt_th, all EV branches
(outdoor lux high / low, indoor, low light), per-frame jitter (scene skip path), WB mode switches (tisp_s_wb_attr
0 / 1 / 2..8 / 9, awb_moa), "no white zone" frames (all zones empty), day/night refreshes (first_frame) and AWB
algorithm switches (tisp_s_awb_algo 1 / 0 / 2 / 3: the global CT-detect mesh, openimp #2018; the stock keeps the
flag in the last word of _light_src, so a refresh reloads it from the bin).
--cluster 1 turns the cluster mode on (_awb_cluster[0]) and clears the vendor's four scratch arrays before every frame:
ours works frame-local, the stock lets histogram, seeds and counts of older frames in (openimp #2028, docs/BEYOND_VENDOR.md).
The AE mean of the 0xb038 luminance threshold is stubbed on both sides (statistics are injected); the ISP digital gain it
is normalised with changes per scene (openimp #2037).
Exit 0 = every frame equal, 1 = a mismatch (first ones printed).
Nothing of the vendor module is stored here: point it at your own copy.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3

ap = argparse.ArgumentParser()
ap.add_argument("oem"); ap.add_argument("our"); ap.add_argument("bins", nargs="+")
ap.add_argument("--n", type=int, default=40); ap.add_argument("--frames", type=int, default=16)
ap.add_argument("--seed", type=int, default=1); ap.add_argument("--cluster", type=int, default=0, help="1: cluster mode on, vendor scratch cleared per frame; 2: not cleared")
ap.add_argument("--impl", type=int, default=0, help="our t31_awb_impl (0 reference C, 1 fast C)")
a = ap.parse_args()
A = lambda e, r: e.get_reg(r)
NOP = ("printk", "isp_printf", "private_complete", "complete", "schedule_work", "tisp_event_push", "tisp_event_push.isra.0",
       "system_irq_func_set", "tisp_event_set_cb", "tisp_rdns_awb_gain_updata", "private_dma_cache_sync", "__might_sleep",
       "arch_local_irq_save", "arch_local_irq_restore", "mutex_lock", "mutex_unlock", "_raw_spin_lock_irqsave",
       "_raw_spin_unlock_irqrestore")


DG = [0x400]          # ISP digital gain of the scene (10 bit)


def div64(e):
    n = A(e, UC_MIPS_REG_A0) | A(e, UC_MIPS_REG_A1) << 32; d = A(e, UC_MIPS_REG_A2) | A(e, UC_MIPS_REG_A3) << 32
    q = n // d if d else 0
    return (q & 0xffffffff, q >> 32)


def mkemu(path, defined_as_stub):
    rec = []
    hle = {"system_reg_write_awb": lambda e: rec.append((A(e, UC_MIPS_REG_A1), A(e, UC_MIPS_REG_A2))) or 0,
           "system_reg_write": lambda e: rec.append((A(e, UC_MIPS_REG_A0), A(e, UC_MIPS_REG_A1))) or 0,
           "system_reg_read": lambda e: 0, "div64_u64": div64,
           # AE mean of the 0xb038 threshold: zone mean 128, ISP digital gain DG[0] (ours reads it from _ae_reg[2])
           "tisp_ae_mean_update": lambda e: (e.write(A(e, UC_MIPS_REG_A0), struct.pack("<I", (128 << 10) // DG[0])),
                                             e.write(A(e, UC_MIPS_REG_A1), struct.pack("<I", DG[0])), 0)[2],
           "tisp_ae_get_y_zone_sum": lambda e: (e.write(A(e, UC_MIPS_REG_A0), struct.pack("<Q", 128 * 225)),
                                                e.write(A(e, UC_MIPS_REG_A1), struct.pack("<I", 225)), 0)[2]}
    for n in NOP:
        hle.setdefault(n, lambda e: 0)
    e = KoEmu(path, hle=hle, max_insns=50_000_000)
    for n in defined_as_stub:        # defined in the module but MMIO / kernel state: run as HLE stubs
        if n in e.symaddr:
            e.stubname[e.symaddr[n]] = n
    e.rec = rec; e.last = {}
    return e


def w32(e, sym, vals): e.write(e.addr(sym), struct.pack("<%dI" % len(vals), *vals))
def r32(e, sym, n): return list(struct.unpack("<%dI" % n, e.read(e.addr(sym), 4 * n)))


T31_DAY_OFF = 0x111c0     # bin day block (bin + 0x18) relative to the stock tparams array


def setup(binpath):
    day = open(binpath, "rb").read()[0x18:0x18 + 0x137f0]
    V = mkemu(a.oem, ["system_reg_write_awb", "system_reg_write", "system_reg_read", "tisp_event_push", "private_complete",
                      "system_irq_func_set", "tisp_event_set_cb", "isp_printf", "tisp_rdns_awb_gain_updata",
                      "tisp_ae_mean_update"])
    O = mkemu(a.our, ["tisp_event_push.isra.0", "tisp_event_push"])
    # stock tiziano_awb_params_refresh copies _awb_parameter from tparams + 0x121d0 (= bin day block + 0x1010), so the day
    # block sits at tparams + 0x111c0 (.data + 0x11e60 in tx-isp-t31.ko 86b9235f, + 0x11e70 in b5ba5fa8; #1638: a fixed
    # .data offset fed the wrong bytes to other kos)
    V.write(V.addr("tparams") + T31_DAY_OFF, day)
    w32(O, "tparams_day", [O.alloc(len(day), day)]); w32(O, "tuning_bin_loaded", [1])
    if "t31_awb_impl" in O.symaddr:
        w32(O, "t31_awb_impl", [a.impl])
    for e in (V, O):
        r = e.call("tiziano_awb_init", 1440, 2560)
        if r.stop or e.unmapped:
            sys.exit("init stopped: %s %s" % (r.stop, e.unmapped))
        e.rec.clear()
    return V, O


def run_frame(e, st, ev):
    for sym, arr in zip(("awb_array_r", "awb_array_g", "awb_array_b", "awb_array_p"), st):
        w32(e, sym, arr)
    e.call("tisp_awb_ev_update", ev)
    r = e.call("JZ_Isp_Awb")
    if r.stop or e.unmapped:
        return "stopped %s %s" % (r.stop, e.unmapped)
    w = [x for x in e.rec if 0x1800 <= x[0] <= 0x1810 or 0xb000 <= x[0] <= 0xb0ff]
    for reg, v in w:
        e.last[reg] = v
    e.rec.clear()
    return (tuple(w), e.last.get(0x1804), e.last.get(0x1808), r32(e, "_awb_ct", 1)[0], tuple(r32(e, "_awb_mf_para", 6)))


CLUSTER = (("Cluster_rgbg_index_num", 196), ("Cluster_rgbg_index_max", 36), ("Cluster_rgbg_value1", 180), ("Cluster_rgbg_value2", 240))


def cluster_on(V, O):
    w = [1] + r32(V, "_awb_cluster", 10)[1:]
    w32(V, "_awb_cluster", w); w32(O, "_awb_cluster_head", w[:3]); w32(O, "_awb_cluster_tail", w[3:])


def scene(rnd, th, rg, bg, empty=False):
    R, G, B, P = [], [], [], []
    for _ in range(225):
        if empty:
            R.append(0); G.append(0); B.append(0); P.append(0); continue
        if rnd.random() < 0.25:
            r_, b_ = rg * rnd.uniform(0.3, 2.5), bg * rnd.uniform(0.3, 2.5)
        else:
            r_, b_ = rg * (1 + rnd.gauss(0, 0.03)), bg * (1 + rnd.gauss(0, 0.03))
        k = rnd.random()
        p = 0 if k < 0.05 else rnd.choice([th - 1, th, th + 1, rnd.randint(1, 2 * th + 2)]) if k < 0.2 else rnd.randint(th, 4000)
        gm = rnd.uniform(20, 200); g = 0 if rnd.random() < 0.03 else int(gm * p)
        G.append(g); R.append(min(0x1fffff, int(gm * r_ * p))); B.append(min(0x1fffff, int(gm * b_ * p))); P.append(p)
    return [R, G, B, P]


bad = frames = 0
for binpath in a.bins:
    V, O = setup(binpath); rnd = random.Random(a.seed)
    th = r32(O, "_pixel_cnt_th", 1)[0]; mode = r32(O, "_awb_mode", 3)
    evs = [max(1, (mode[0] << 10) - 1), mode[0] << 10, ((mode[0] + mode[1]) // 2) << 10, mode[1] << 10, (mode[2] << 10) + 1, 0x40000]
    for n in range(a.n):
        rg, bg = rnd.uniform(0.4, 1.6), rnd.uniform(0.3, 1.5); ev = rnd.choice(evs)
        st = scene(rnd, th, rg, bg, empty=(n % 9 == 8))
        DG[0] = (0x400, 0x5a0, 0x1000, 0x3fff)[n % 4]; w32(O, "_ae_reg", r32(O, "_ae_reg", 2) + [DG[0]])   # openimp #2037
        if n % 4 == 2 or n % 4 == 3:                         # AWB algorithm: global (1) for a scene, then back (0 / 2), 3 = refused
            alg = 1 if n % 4 == 2 else rnd.choice([0, 2, 3])
            ra = [e.call("tisp_s_awb_algo", alg).v0 for e in (V, O)]
            if os.environ.get("DEBUG"):
                print("scene %d: AWB algorithm %d" % (n, alg))
            if ra[0] != ra[1]:
                bad += 1; print("MISMATCH %s scene %d: tisp_s_awb_algo(%d) returns %#x / %#x" % (os.path.basename(binpath), n, alg, ra[0], ra[1]))
        for f in range(a.frames):
            if f and rnd.random() < 0.5:                      # jitter: small changes hit the "scene unchanged" skip
                st = [[max(0, int(x * (1 + rnd.gauss(0, 0.004)))) for x in arr] for arr in st]
            if f == a.frames // 2 and n % 3 == 1:            # WB mode switch (presets, manual, custom, back to auto)
                m = rnd.choice([0, 1, 2, 5, 6, 8, 9]); gr, gb = rnd.randint(0x80, 0x300), rnd.randint(0x80, 0x300)
                if os.environ.get("DEBUG"):
                    print("scene %d frame %d: WB mode %d gains %#x %#x" % (n, f, m, gr, gb))
                for e in (V, O):
                    e.call("tisp_s_wb_attr", m, gr, gb, 0, 0, 0)
            if f == a.frames // 2 and n % 5 == 3:            # day/night parameter refresh (stock: first_frame = 1)
                for e in (V, O):
                    e.call("tiziano_awb_dn_params_refresh"); e.rec.clear()
            if a.cluster:
                cluster_on(V, O)
                for sym, k in CLUSTER if a.cluster == 1 else ():
                    w32(V, sym, [0] * k)
            rv, ro = run_frame(V, st, ev), run_frame(O, st, ev); frames += 1
            if rv != ro:
                bad += 1
                if bad <= 8:
                    print("MISMATCH %s scene %d frame %d ev %#x:\n  vendor %s\n  ours   %s" % (os.path.basename(binpath), n, f, ev, rv, ro))
    print("%s: checked %d scenes x %d frames" % (os.path.basename(binpath), a.n, a.frames))
print("frames %d mismatches %d" % (frames, bad))
sys.exit(1 if bad else 0)
