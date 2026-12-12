#!/usr/bin/env python3
"""oracle_t21_ae_refresh.py VENDOR_T21_KO OUR_T21_O [--n 300] [--seed 539] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z): the vendor tiziano_ae_params_refresh (tx-isp-t21.ko 0x2c398) against
our rewritten L_tiziano_ae_params_refresh (OUR_T21_O = tx_isp_t21_recovered.o built by check-soc.sh) in Unicorn:
random AE section of tparams (offsets 26256..29668) and destination blocks, ae_dn_refresh_flag 0 / set.
memcpy runs as HLE on both sides.  Compared: all 21 destination blocks, the flag, the return value.
--freeze DIR writes DIR/t21_ae_refresh_vendor.crc.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=300); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None)
a = ap.parse_args()
BLK = [("_ae_parameter", 152), ("ae_switch_night_mode", 16), ("_AePointPos", 8), ("_exp_parameter", 44), ("ae_ev_step", 20),
       ("ae_stable_tol", 16), ("_ev_list", 40), ("_lum_list", 24), ("_at_list", 40), ("_deflicker_para", 12), ("_flicker_t", 24),
       ("_scene_para", 44), ("ae_scene_mode_th", 16), ("_log2_lut", 80), ("_weight_lut", 80), ("_ae_zone_weight", 900),
       ("_scene_roui_weight", 900), ("_scene_roi_weight", 900), ("_ae_result", 16), ("_ae_stat", 20), ("_ae_wm_q", 60)]
V = KoEmu(a.vendor, max_insns=2_000_000); O = KoEmu(a.ours, max_insns=2_000_000)
FN = {id(V): "tiziano_ae_params_refresh", id(O): "L_tiziano_ae_params_refresh"}
for e in (V, O):
    for k in [n for n, _ in BLK] + ["tparams", "ae_dn_refresh_flag", FN[id(e)]]:
        if k not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, k))
stk = O.alloc(64, bytes(64))
rnd = random.Random(a.seed); bad = 0; cov = {}
fv = open(os.path.join(a.freeze, "t21_ae_refresh_vendor.crc"), "w") if a.freeze else None
for n in range(a.n):
    src = bytes(rnd.getrandbits(8) for _ in range(29668 - 26256))
    pre = {k: bytes(rnd.getrandbits(8) for _ in range(l)) for k, l in BLK}
    flag = rnd.choice([0, 0, 1, 5])
    res = []
    for e in (V, O):
        e.write(e.addr("tparams") + 26256, src)
        for k, l in BLK: e.write(e.addr(k), pre[k])
        e.write(e.addr("ae_dn_refresh_flag"), struct.pack("<I", flag))
        r = e.call(FN[id(e)]) if e is V else e.call(FN[id(e)], 0, 0, 0, 0, stack_args=(stk,))
        res.append((r.stop, r.v0, struct.unpack("<I", e.read(e.addr("ae_dn_refresh_flag"), 4))[0],
                    tuple(e.read(e.addr(k), l) for k, l in BLK)))
    k = "flag%d" % (flag != 0); cov[k] = cov.get(k, 0) + 1
    if res[0][0] is not None or res[1][0] is not None or res[0] != res[1]:
        bad += 1
        if bad <= 5: print("case %d: vendor stop %s ours stop %s, blocks differ: %s" % (n, res[0][0], res[1][0],
                           [BLK[i][0] for i in range(len(BLK)) if res[0][3][i] != res[1][3][i]]))
    if fv: fv.write("%08x\n" % zlib.crc32(repr(res[0][1:]).encode()))
print("oracle_t21_ae_refresh: %d cases, %d mismatches; coverage %s" % (a.n, bad, " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
