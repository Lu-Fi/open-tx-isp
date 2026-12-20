#!/usr/bin/env python3
"""t40_obj_size_1375_check.py [--mutate] [SRC]: openimp #1375 - lifted T40 objects that the code (incl. the ISR every
frame) accesses at vendor offsets must have at least the vendor object size (vendor tx-isp-t40.ko nm -S).  Source
guard: parses the declaration of each object in driver/t40/tx_isp_t40_recovered.c (scalar -> NAME_storage[k] of the
element type, arrays -> element count) and compares the byte size.  --mutate: shrinking one object must fail."""
import re, sys
VENDOR = {
    "adr_cut_base_up": 44,
    "adr_init": 8,
    "adr_static_tmp": 8,
    "aeShowPar": 8,
    "ae_hist_tmp": 8,
    "ae_static_tmp": 8,
    "awb_static_tmp": 8,
    "bcsh_main_ctrl": 40,
    "bcsh_sec_ctrl": 40,
    "ccm_main_ctrl": 40,
    "clm_wlut_flag": 8,
    "count_adr_test": 8,
    "csc_switch": 8,
    "day_night": 8,
    "defog_frmnum": 8,
    "defog_static_tmp": 8,
    "defog_wdr_en": 8,
    "deir_en": 8,
    "event_busy": 8,
    "fs_channel_ops": 108,
    "gamma_wlut_flag": 8,
    "height_adr": 8,
    "irq_func_cb": 336,
    "isp_ch0_frm_done": 12,
    "ispmem": 432,
    "lce_data_refresh_flag": 8,
    "lce_frm_num": 8,
    "lce_lines": 64,
    "lce_static_tmp": 8,
    "lce_wdr_en": 8,
    "lsc_wlut_flag": 8,
    "pstMainAfOri": 168,
    "pstSecBcshOri": 288,
    "pstSecCcmOri": 104,
    "tispPollValue": 4,
    "tisp_gsm_main_hist": 1052,
    "tisp_gsm_sec_hist": 1052,
    "tiziano_enable": 12,
    "tparams_day": 8,
    "tparams_night": 8,
    "tparams_status": 8,
    "tsbin": 8,
    "wdr_init": 8,
    "width_adr": 8,
}
ES = {'uintptr_t': 4, 'uint32_t': 4, 'int32_t': 4, 'int': 4, 'uint16_t': 2, 'uint8_t': 1, 'char': 1, 'unsigned char': 1}
def sizes(src):
    out = {}
    for m in re.finditer(r'^static ((?:unsigned )?\w+) (?:__attribute__\(\(aligned\(\d\)\)\) )?(\w+?)(_storage)?\[(\w+)\]', src, re.M):
        T, n, _, cnt = m.groups()
        if T not in ES: continue
        k = int(cnt, 0) if re.match(r'^(0x)?[0-9a-fA-F]+$', cnt) else None
        if k is None:
            d = re.search(r'#define %s (\d+)' % cnt, src); k = int(d.group(1)) if d else 0
        out[n] = ES[T] * k
    return out
def check(src):
    s = sizes(src); bad = [(n, s.get(n), v) for n, v in VENDOR.items() if s.get(n, 0) < v]
    return bad
def main():
    args = [a for a in sys.argv[1:] if a != '--mutate']
    path = args[0] if args else __file__.rsplit('/', 2)[0] + '/driver/t40/tx_isp_t40_recovered.c'
    src = open(path).read(); bad = check(src)
    for n, have, want in bad: print('t40_obj_size_1375: %s is %s bytes, vendor %d' % (n, have, want))
    if bad: return 1
    if '--mutate' in sys.argv:
        for n, rep in (('ae_static_tmp', 1), ('tisp_gsm_sec_hist', 1), ('irq_func_cb', 80)):
            mut = re.sub(r'(%s(?:_storage)?\[)(\w+)(\])' % n, lambda m: m.group(1) + str(rep) + m.group(3), src, count=1)
            if mut == src or not check(mut): print('t40_obj_size_1375: mutation NOT detected (%s)' % n); return 1
        print('t40_obj_size_1375: mutations detected (3)')
    print('t40_obj_size_1375: ok (%d objects at vendor size)' % len(VENDOR)); return 0
sys.exit(main())
