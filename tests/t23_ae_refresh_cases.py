#!/usr/bin/env python3
"""t23_ae_refresh_cases.py: deterministic states for the T23 tiziano_ae_params_refresh oracle (openimp #539, worker Z5;
tools/ko_emu/oracle_t23_ae_refresh.py, tests/t23_ae_refresh_check.sh, tests/t23_ae_refresh_host.c).  xorshift32
streams, generated the same way by the host harness (no case file): the AE section of tparams (0x13180, 3984 bytes)
with the zone rows / columns words 1 / 3 at 0..23 / 0..38 (the stock loops write _ae_parameter[19 + rows - 1] and
[4 + cols - 1]: inside the 42 words), every destination block pre-filled, IspAeFlag (word 2 = day/night refresh
pending: 0 / set), sensor width / height including 0, 1 and negative (signed halves)."""
M = 0xffffffff
# destination (vendor symbol; ours = "oem_" + name), offset in the AE section, bytes; in the stock order
BLK = [("_ae_parameter", 0x0, 168), ("ae_exp_th", 0xa8, 80), ("_AePointPos", 0xf8, 8), ("_exp_parameter", 0x100, 44),
       ("ae_ev_step", 0x12c, 20), ("ae_stable_tol", 0x140, 16), ("ae0_ev_list", 0x150, 40), ("_lum_list", 0x178, 40),
       ("_at_list", 0x1a0, 40), ("_deflicker_para", 0x1c8, 12), ("_flicker_t", 0x1d4, 24), ("_scene_para", 0x1ec, 44),
       ("ae_scene_mode_th", 0x218, 16), ("_log2_lut", 0x228, 80), ("_weight_lut", 0x278, 80),
       ("_ae_zone_weight", 0x2c8, 900), ("_scene_roui_weight", 0x64c, 900), ("_scene_roi_weight", 0x9d0, 900),
       ("ae_comp_param", 0xdbc, 24), ("ae_comp_ev_list", 0xdd4, 40), ("ae_comp_at_list", 0xdfc, 40),
       ("ae_extra_at_list", 0xe24, 40), ("_ae_result", 0xd54, 24), ("_ae_stat", 0xd6c, 20), ("_ae_wm_q", 0xd80, 60),
       ("ae1_ev_list", 0xe4c, 40), ("ae1_comp_ev_list", 0xf68, 40), ("ae0_ev_list_wdr", 0xe74, 40),
       ("_lum_list_wdr", 0xe9c, 40), ("_at_list_wdr", 0xec4, 40), ("_scene_para_wdr", 0xeec, 44),
       ("ae_scene_mode_th_wdr", 0xf18, 16), ("ae_comp_param_wdr", 0xf28, 24), ("ae_extra_at_list_wdr", 0xf40, 40)]
SEC = 0x13180; SECW = 996

class X:
    def __init__(s, seed): s.x = (seed * 2654435761 + 1) & M or 1
    def __call__(s):
        x = s.x; x ^= (x << 13) & M; x ^= x >> 17; x ^= (x << 5) & M; s.x = x; return x
def pick(r, opts):      # opts with a trailing None = one fresh random word; random word drawn first, then the index
    v = r(); o = [v if x is None else x for x in opts]; return o[r() % len(o)]

def cases(n, seed):
    r = X(seed)
    for _ in range(n):
        src = [r() for _ in range(SECW)]
        src[3] = pick(r, [0, 1, 15, 15, 15, 38, None]); src[3] = src[3] % 39
        src[1] = pick(r, [0, 1, 15, 15, 15, 23, None]); src[1] = src[1] % 24
        pre = [[r() for _ in range(l // 4)] for _, _, l in BLK]
        flag = [r() for _ in range(11)]; flag[2] = pick(r, [0, 0, 1, 5, M])
        si = [pick(r, [1920, 2560, 1280, 0, 1, 0x80000001, None]), pick(r, [1080, 1440, 720, 0, 1, M, None])]
        yield dict(src=src, pre=pre, flag=flag, si=si)

def txt(blocks, flag, v0):    # canonical text, also printed by t23_ae_refresh_host.c
    return ",".join("%x" % w for b in blocks for w in b) + "|" + ",".join("%x" % w for w in flag) + "|%x" % v0
