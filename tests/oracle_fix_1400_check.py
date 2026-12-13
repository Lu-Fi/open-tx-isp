#!/usr/bin/env python3
"""Guards for the 2026-12-13 binary-oracle fixes (openimp #1400, #1401, #1402, #1396).

Each check reads one function body and requires the vendor-equal form
(stock tx-isp-t30.ko / tx-isp-t21.ko, addresses in the comments).  The
binary oracle (tools/ko_emu/oracle_auto.py) proved the functions against
the vendor ko; this guard keeps the source from sliding back without the
vendor ko and the MIPS compiler.
--mutate: each check is re-run on a copy with the old (lifted) code and
must fail.
"""
import os, re, sys

D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'driver')
T30 = os.path.join(D, 't30', 'tx_isp_t30_recovered.c')
T21 = os.path.join(D, 't21', 'tx_isp_t21_recovered.c')


def body(src, head):
    """Body of the function whose definition line starts with head."""
    m = re.search(r'^' + re.escape(head) + r'[^;{]*\n?[^;{]*\{\n', src, re.M)
    if not m:
        return ''
    e = src.find('\n}\n', m.end())
    return src[m.start():e]


def has(b, *pats):
    return bool(b) and all(re.search(p, b) for p in pats)


def lacks(b, *pats):
    return bool(b) and not any(re.search(p, b) for p in pats)


# (name, file key, head, predicate, old text, new text) - old/new: mutation that restores the lift
CHECKS = [
    # #1400 apical status codes (stock dvi_output 0x2165c, sd_capture_* 0x21c20/0x21c28: li v0,2)
    ('dvi_output', 't30', 'int32_t dvi_output(void)', lambda b: has(b, r'return 2;'),
     'return 2;\t/* OEM: NOT_SUPPORTED (openimp #1400) */\n}\n\n/* WHOLE_DRIVER_CANDIDATE fn_0000000000021664',
     'return 0;\n}\n\n/* WHOLE_DRIVER_CANDIDATE fn_0000000000021664'),
    ('sd_capture_frames', 't30', 'int32_t sd_capture_frames(void)', lambda b: has(b, r'return 2;'),
     'int32_t sd_capture_frames(void)\n{\n    return 2;', 'int32_t sd_capture_frames(void)\n{\n    return 0;'),
    ('sd_capture_run', 't30', 'int32_t sd_capture_run(void)', lambda b: has(b, r'return 2;'),
     'int32_t sd_capture_run(void)\n{\n    return 2;', 'int32_t sd_capture_run(void)\n{\n    return 0;'),
    # stock wdr_mode 0x21350: SET 14 -> sb zero, SET 15 -> sb 1 (+5415), bad value/dir li v0,5
    ('wdr_mode', 't30', 'int32_t wdr_mode(void *ctx, int32_t value, char direction, int32_t *result)',
     lambda b: has(b, r'wdr_mode_request = value == 15;', r'return 5;'),
     'mgr->general.wdr_mode_request = value == 15;', 'mgr->general.wdr_mode_request = 1;'),
    ('histogram_lum', 't30', 'int32_t histogram_lum(', lambda b: has(b, r'!= 1\)\n\s*return 1;'),
     'return 1;\t/* OEM li v0,1 (openimp #1400) */', 'return 0;'),
    ('ae_roi', 't30', 'int32_t ae_roi(void *ctx, int32_t roi, char direction, int32_t *result)',
     lambda b: has(b, r'return ae_roi_part_1\(', r'return 2;'),
     'return ae_roi_part_1(ctx, roi, result);', 'ae_roi_part_1(ctx, roi, result);'),
    ('awb_red_gain', 't30', 'int32_t awb_red_gain(void *ctx, int32_t value, char direction, int32_t *result)',
     lambda b: has(b, r'return 2;\t/\* OEM 0x21b74', r'return 2;\t/\* OEM: out of range'),
     'return 2;\t/* OEM: out of range or AWB not manual */', 'return 0;'),
    ('get_calibration_description', 't30', 'int32_t get_calibration_description(int32_t calibration_id)',
     lambda b: has(b, r'\(uint32_t\)calibration_id >= 0x115'),
     'if ((uint32_t)calibration_id >= 0x115)', 'if (calibration_id >= 0x115)'),
    # #1402 result word cleared in the delay slot for every direction
    ('ae_compensation', 't30', 'int32_t ae_compensation(',
     lambda b: has(b, r'\*result = 0;\t/\* OEM: delay slot[^\n]*\n\s*if \(dir != 0\)'),
     '    *result = 0;\t/* OEM: delay slot, every direction (openimp #1402) */\n    if (dir != 0) {\n        if (dir == 1) {\n            *result = (int32_t)state->b53;',
     '    if (dir != 0) {\n        if (dir == 1) {\n            *result = (int32_t)state->b53;'),
    ('saturation_strength', 't30', 'int32_t saturation_strength(',
     lambda b: has(b, r'\*result = 0;\t/\* OEM: delay slot[^\n]*\n\s*if \(mode == 0\)'),
     '    *result = 0;\t/* OEM: delay slot, every direction (openimp #1402) */\n    if (mode == 0) {\n',
     '    if (mode == 0) {\n'),
    # #1400 stock cmos_calc_target_gain 0x25eac: slti/movn clamp of a negative target
    ('cmos_calc_target_gain', 't30', 'int32_t cmos_calc_target_gain(void *ctx)',
     lambda b: has(b, r'if \(result < 0\)\n\s*result = 0;\n\s*prev_gain'),
     '\tif (result < 0)\n\t\tresult = 0;\n\tprev_gain', '\tprev_gain'),
    # #1401 stock 0x25cf4: sltu clamp to [min, limit], below min -> min
    ('get_quantised_long_integration_time', 't30', 'int32_t get_quantised_long_integration_time(int32_t *cmos_words, int32_t time,\n',
     lambda b: has(b, r'if \(value < min_time\)\n\s*value = min_time;', r'uint32_t min_time'),
     '\tif (value < min_time)\n\t\tvalue = min_time;\n\telse if',
     '\tif (value < min_time)\n\t\tvalue = value;\n\telse if'),
    # #1401 stock cmos_update_exposure_partitioning_lut 0x24ce4: sltu max of lines and the sensor minimum
    ('cmos_update_exposure_partitioning_lut', 't30', 'int32_t cmos_update_exposure_partitioning_lut(int32_t *cmos_words)',
     lambda b: has(b, r'uint32_t min_lines', r'\buint32_t lines'),
     '\t\t\tuint32_t min_lines = (uint32_t)\n', '\t\t\tint32_t min_lines = (int32_t)\n'),
    # #1402 stock 0x204d4: lhu date << 8 | lbu sensor_no << 24
    ('selftest_calibration_revision', 't30', 'int32_t selftest_calibration_revision(',
     lambda b: has(b, r'\*\(volatile uint8_t \*\)sensor_no << 24') and lacks(b, r'\(uintptr_t\)sensor_no'),
     '((uint32_t)*(volatile uint8_t *)sensor_no << 24)', '((int32_t)(uintptr_t)sensor_no << 24)'),
    # #1401 stock 0x21490: empty window -> result 1, status 5
    ('af_roi', 't30', 'int32_t af_roi(uint32_t ctx_addr,',
     lambda b: has(b, r'\*\(uint32_t \*\)ret_addr = 1;\n\treturn 5;'),
     '*(uint32_t *)ret_addr = 1;\n\treturn 5;', '*(uint32_t *)ret_addr = 1;\n\treturn 0;'),
    # #1401 stock 0x176a0: no clamp of the count
    ('__vb2_queue_free', 't30', 'void *__vb2_queue_free(void *ctx, int32_t value)',
     lambda b: has(b, r'queue->num_buffers -= \(unsigned int\)value;') and lacks(b, r'> queue->num_buffers', r'IS_ERR_OR_NULL'),
     '\tqueue->num_buffers -= (unsigned int)value;',
     '\tif ((unsigned int)value > queue->num_buffers)\n\t\tvalue = queue->num_buffers;\n\tqueue->num_buffers -= (unsigned int)value;'),
    # #1402 stock _update_ds 0x28550..: divu of the shifted width/height
    ('_update_ds', 't30', 'uint32_t _update_ds(struct t20_fsm_crop *fsm)',
     lambda b: len(re.findall(r'\(\(uint32_t\)(width|height) << 0x1[24]\)', b)) == 4,
     'h_ratio = ((uint32_t)width << 0x14) / scaled_width;\t/* OEM divu', 'h_ratio = (width << 0x14) / scaled_width;\t/* OEM divu'),
    # stock _update_ds 0x283a8 / 0x28668: slt on the zero-extended halfwords (no 16-bit wrap of x + w, 3 * w)
    ('_update_ds-compare', 't30', 'uint32_t _update_ds(struct t20_fsm_crop *fsm)',
     lambda b: lacks(b, r'\(int16_t\)(width|height)') and len(re.findall(r'\(int32_t\)(width|height) [<>]=? \(int32_t\)', b)) == 4,
     'if ((int32_t)width >= (int32_t)x + win->width)', 'if ((int16_t)width >= (int16_t)(x + win->width))'),
    # #1402 stock matrix_yuv_recompute passes the gain byte zero-extended (lbu)
    ('compute_transfrom_matrix', 't30', 'uint32_t compute_transfrom_matrix(void *obj, void *val,',
     lambda b: has(b, r'uint8_t dir\)'),
     'uint32_t compute_transfrom_matrix(void *obj, void *val, uint8_t dir)',
     'uint32_t compute_transfrom_matrix(void *obj, void *val, char dir)'),
    # #1402 stock 0x329b0 reads _GET_LEN(226) before the window test
    ('mesh_AWB_getKnownSourceLight_weight_LUT', 't30', 'int32_t mesh_AWB_getKnownSourceLight_weight_LUT(int32_t unused,',
     lambda b: b.find('_GET_LEN(226)') != -1 and b.find('_GET_LEN(226)') < b.find('return 0;'),
     '    uint32_t len = (uint32_t)_GET_LEN(226);\t/* OEM reads it before the window test */\n    uint32_t step;\n',
     '    uint32_t len;\n    uint32_t step;\n'),
    # #1396 stock tx-isp-t21.ko tisp_dpc_d_par_cfg 0x23304: sra of 31 * m2 gain
    ('tisp_dpc_d_par_cfg', 't21', 'int32_t tisp_dpc_d_par_cfg(void)',
     lambda b: has(b, r'\(int32_t\)\(31 \* m2_gain\) >> 4'),
     '(uint32_t *)(uintptr_t)((int32_t)(31 * m2_gain) >> 4);', '(uint32_t *)((uintptr_t)(31 * m2_gain) >> 4);'),
]


def run(srcs):
    bad = []
    for name, key, head, pred, _old, _new in CHECKS:
        if not pred(body(srcs[key], head)):
            bad.append(name)
    return bad


def main():
    srcs = {'t30': open(T30).read(), 't21': open(T21).read()}
    bad = run(srcs)
    if bad:
        print('oracle_fix_1400: FAIL', ' '.join(bad)); return 1
    print('oracle_fix_1400: ok (%d functions)' % len(CHECKS))
    if '--mutate' in sys.argv:
        for name, key, head, _p, old, new in CHECKS:
            if srcs[key].count(old) != 1:
                print('oracle_fix_1400: mutation %s: anchor not unique' % name); return 1
            m = dict(srcs); m[key] = srcs[key].replace(old, new, 1)
            if name not in run(m):
                print('oracle_fix_1400: mutation %s NOT detected' % name); return 1
        print('oracle_fix_1400: --mutate ok (%d mutations detected)' % len(CHECKS))
    return 0


if __name__ == '__main__':
    sys.exit(main())
