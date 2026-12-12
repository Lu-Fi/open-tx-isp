#!/usr/bin/env python3
"""t21_ae_param_cases.py [N] [SEED]: deterministic states for the T21 tisp_ae_param_array_get/_set oracle (openimp
#539, worker Z; tools/ko_emu/oracle_t21_ae_param.py and tests/t21_ae_param_check.sh).  BLK = the vendor AE blocks
by id 1..21.  Printed format, one case per line: op id len trig0 then the hex of buf (1024 bytes) and of the 21 blocks."""
import random, sys
BLK = [("_ae_parameter", 152), ("ae_switch_night_mode", 16), ("_AePointPos", 8), ("_exp_parameter", 44), ("ae_ev_step", 20),
       ("ae_stable_tol", 16), ("_ev_list", 40), ("_lum_list", 24), ("_at_list", 40), ("_deflicker_para", 12), ("_flicker_t", 24),
       ("_scene_para", 44), ("ae_scene_mode_th", 16), ("_log2_lut", 80), ("_weight_lut", 80), ("_ae_zone_weight", 900),
       ("_scene_roui_weight", 900), ("_scene_roi_weight", 900), ("_ae_result", 16), ("_ae_stat", 20), ("_ae_wm_q", 60)]

def mkcase(rnd, n):
    rb = lambda k: bytes(rnd.getrandbits(8) for _ in range(k))
    i = rnd.choice(list(range(0, 24)) + [rnd.getrandbits(32), 0xffffffff, 11, 11])
    want = BLK[i - 1][1] if 1 <= i <= 21 else 0
    return dict(op=rnd.choice(["get", "set", "set"]), id=i, len=rnd.choice([want, want, want, want + 4, 0, rnd.getrandbits(32)]),
                trig0=rnd.choice([0, 0, 7]), buf=rb(1024), pre=[rb(l) for _, l in BLK])

def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k)

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 3000; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 539
    for c in cases(n, seed):
        print(c["op"], c["id"], c["len"], c["trig0"], c["buf"].hex(), " ".join(p.hex() for p in c["pre"]))
