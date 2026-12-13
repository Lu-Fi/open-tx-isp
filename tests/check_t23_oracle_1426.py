#!/usr/bin/env python3
"""check_t23_oracle_1426.py [--mutate] [driver dir]: source guard for the T23 vendor-flow fixes of openimp #1426 /
#1397 / #1398 / #1399 (driver/t23/tx_isp_t23_core.c), each checked inside its own function body:
apical_isp_autozoom_s_attr (0x5e48: one 100-byte control block, bnel window loop, copy status returned),
ivdc_core_ops_init (0xc3f0: beqzl NULL / IS_ERR of ctx and ctx+212, a1 kept), tisp_s_draw_block_attr (0x67e98 bnezl),
tisp_dpc_s_par_cfg (0x28140 signed slti / slt), tisp_lsc_lut_valid_judge (0x21230: -1, u16 counts, no stride check),
tiziano_bcsh_Toffset_RGBYUV (0x25508: fix_point_mult2_32(16, |m|, |rgb| << 6)), tisp_s_wb_mode (0x205f4 jump table,
awb_moa on every path), tisp_channel_main_stop (0x16804: byte +12).  The Unicorn proofs vs the vendor are
tests/t23_bl_1426_oracle.sh and tests/t23_oracle_1397_oracle.sh.  --mutate: every old-code mutation must fail."""
import os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
args = [a for a in sys.argv[1:] if not a.startswith('--')]
SRC = os.path.join(args[0] if args else os.path.join(HERE, '..', 'driver'), 't23', 'tx_isp_t23_core.c')


def body(s, head):
    i = s.find(head)
    if i < 0:
        return None
    j = s.find('\n}\n', i)
    return s[i:j + 3]


# (function head, [required snippets], [forbidden snippets])
RULES = [
    ('static int32_t apical_isp_autozoom_s_attr_isra_28(uintptr_t ctx)\n{',
     ['uint32_t zoom[25];', 'memset(zoom, 0, sizeof(zoom));', 'if (attr[0] != i) {', 'e[10] = 0;', 'zoom[0] = attr[0];',
      'return ret;', '(0, (uintptr_t)zoom);'], ['&loc_10', 'val0 = val0 + 4;']),
    ('uint32_t ivdc_core_ops_init(uintptr_t ctx, uint32_t value, uint32_t direction)\n{',
     ['if (ctx != 0 && ctx < (uintptr_t)-4095) {', 'if (sv0 != 0 && (uintptr_t)sv0 < (uintptr_t)-4095) {',
      '*(uint32_t *)((char *)((char *)&t23_ivdc_direct_mode));'],
     ['value = (uint32_t *)"The parameter is invalid!\\n";', '&direct_mode']),
    ('int32_t tisp_s_draw_block_attr(uint32_t ctx, uintptr_t value)\n{',
     ['        if (direction != 0)\n            goto tisp_s_draw_block_attr0x1c0;'], []),
    ('int32_t tisp_dpc_s_par_cfg(void)\n{',
     ['if ((int32_t)cfg[4] >= 10)', '(int32_t)i < (int32_t)cfg[4]'], ['cfg[4] >= 10U', 'i < cfg[4];']),
    ('int32_t tisp_lsc_lut_valid_judge(uint32_t height, uint32_t width,\n                                 uint32_t cell_height, uint32_t cell_width,\n                                 uint32_t lut_stride)\n{',
     ['return -1;', '((rows * stride) & 0xffffU) >= 1153U', '((height / mesh_height) & 0xffffU)',
      'if ((!height_valid && !width_valid) || !mesh_height || !mesh_width) {'],
     ['return -EINVAL;', '!stride']),
    ('int32_t tiziano_bcsh_Toffset_RGBYUV(int32_t *out, int32_t *matrix, int32_t *rgb)\n{',
     ['fix_point_mult2_32(16, matrix_sign_mag[(base + 0) * 2 + 1],\n\t\t\t\t\t   (int32_t)((uint32_t)rgb_sign_mag[1] << 6))',
      'fix_point_mult2_32(16, matrix_sign_mag[(base + 1) * 2 + 1],\n\t\t\t\t\t   (int32_t)((uint32_t)rgb_sign_mag[3] << 6))',
      'fix_point_mult2_32(16, matrix_sign_mag[(base + 2) * 2 + 1],\n\t\t\t\t\t   (int32_t)((uint32_t)rgb_sign_mag[5] << 6))'],
     ['regtrace_t23_bcsh_fixmul(']),
    ('int32_t tisp_s_wb_mode(uint32_t mode, uint32_t gain_gr, uint32_t gain_gb)\n{',
     ['        wb[0] = mode;\n        if (mode == 1U || mode == 9U) {', '        } else if (mode >= 2U) {',
      '    }\n    ACCESS_ONCE(awb_moa) = 1U;\n'], ['memcpy(tisp_wb_attr', 'return 0;\n    }']),
    ('static int32_t tisp_channel_main_stop(int32_t channel)\n{',
     ['*(uint8_t *)(mscaler + channel * T23_MSCALER_CH_STRIDE + T23_MSCALER_CH_RUN_OFF) = 0;'], ['*(int32_t *)(offset']),
]

# old code (before the fixes): each must make the guard fail
MUTATIONS = [
    ('if (attr[0] != i) {', 'if (attr[0] == i) {'),
    ('        return ret;\n    }\n\n    /* stock @0x5ef4', '        return 0;\n    }\n\n    /* stock @0x5ef4'),
    ('if (ctx != 0 && ctx < (uintptr_t)-4095) {', 'if (ctx != 0) {'),
    ('if (sv0 != 0 && (uintptr_t)sv0 < (uintptr_t)-4095) {', 'if ((uintptr_t)sv0 < (uintptr_t)-4095) {'),
    ('        if (direction != 0)\n            goto tisp_s_draw_block_attr0x1c0;', '        ctx = *(uint8_t *)((char *)value + 0);'),
    ('if ((int32_t)cfg[4] >= 10)', 'if (cfg[4] >= 10U)'),
    ('(int32_t)i < (int32_t)cfg[4]', 'i < cfg[4]'),
    ('        return -1;\n    }\n\n    /* stock @0x212f4', '        return -EINVAL;\n    }\n\n    /* stock @0x212f4'),
    ('((rows * stride) & 0xffffU) >= 1153U', 'rows * stride >= 1153U'),
    ('fix_point_mult2_32(16, matrix_sign_mag[(base + 1) * 2 + 1],\n\t\t\t\t\t   (int32_t)((uint32_t)rgb_sign_mag[3] << 6))',
     'regtrace_t23_bcsh_fixmul(matrix_sign_mag[(base + 1) * 2 + 1],\n\t\t\t\t\t   rgb_sign_mag[3], 10)'),
    ('        if (mode == 1U || mode == 9U) {', '        if (mode <= 1U || mode == 9U) {'),
    ('    }\n    ACCESS_ONCE(awb_moa) = 1U;\n', '        ACCESS_ONCE(awb_moa) = 1U;\n    }\n'),
    ('+ T23_MSCALER_CH_RUN_OFF) = 0;', ') = 0;'),
    ('if ((!height_valid && !width_valid) || !mesh_height || !mesh_width) {', 'if (!height_valid || !width_valid) {'),
    ('if ((!height_valid && !width_valid) || !mesh_height || !mesh_width) {', 'if (!height_valid && !width_valid) {'),
    ('    direction = *(uint32_t *)((char *)((char *)&t23_ivdc_direct_mode));\n    if (LIFT_LIKELY(val0 != 0)) {',
     '    direction = *(uint32_t *)((char *)((char *)&direct_mode));\n    if (LIFT_LIKELY(val0 != 0)) {'),
]

# host run of tisp_lsc_lut_valid_judge: vendor results (tx-isp-t23.ko 0x21230 in Unicorn) for cells in / not in
# the list, plus the zero-cell guard (beyond vendor, user OK 2026-12-13): -1 instead of a division by zero
LSC_CASES = [  # height, width, cell_h, cell_w, stride, expected
    (0xa16, 0x47e, 0x20, 0x2d, 0xe, 1), (0x44, 0x54, 0x27, 0x10, 0x4, 1), (1080, 1920, 64, 64, 16, 1),
    (1080, 1920, 64, 64, 15, -1), (1080, 1920, 0x11, 0x13, 16, -1), (1080, 1920, 64, 0, 16, -1),
    (1080, 1920, 0, 64, 16, -1), (1080, 1920, 0, 0, 0, -1), (1080, 1920, 16, 16, 61, -1),
]
PRE = '''#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
static int isp_printf(int l, const char *f, ...) { (void)l; (void)f; return 0; }
'''


def lsc_run(s):
    import subprocess, tempfile
    b = body(s, RULES[4][0])
    if b is None:
        return ['lsc: function missing']
    main = 'int main(void){' + ''.join('printf("%%d\\n", tisp_lsc_lut_valid_judge(%du,%du,%du,%du,%du));' % c[:5]
                                       for c in LSC_CASES) + 'return 0;}\n'
    with tempfile.TemporaryDirectory() as d:
        open(d + '/l.c', 'w').write(PRE + b + main)
        r = subprocess.run(['gcc', '-O1', '-w', '-o', d + '/l', d + '/l.c'], capture_output=True, text=True)
        if r.returncode:
            return ['lsc: host build failed: ' + r.stderr[:200]]
        try:
            out = subprocess.run([d + '/l'], capture_output=True, text=True, timeout=10).stdout.split()
        except Exception as e:
            return ['lsc: host run failed: %s' % e]
    if len(out) != len(LSC_CASES):
        return ['lsc: host run crashed after %d cases (zero cell divided?)' % len(out)]
    return ['lsc %r: got %s want %d' % (c[:5], o, c[5]) for c, o in zip(LSC_CASES, out) if int(o) != c[5]]


def check(s):
    bad = []
    for head, need, forbid in RULES:
        b = body(s, head)
        if b is None:
            bad.append('missing function: ' + head.split('(')[0])
            continue
        name = re.search(r'(\w+)\(', head).group(1)
        bad += ['%s: missing %r' % (name, n[:70]) for n in need if n not in b]
        bad += ['%s: old code %r' % (name, f[:70]) for f in forbid if f in b]
    return bad + lsc_run(s)


s = open(SRC).read()
bad = check(s)
if bad:
    print('FAIL: T23 vendor-flow fixes (#1426/#1397/#1398/#1399) lost:\n  ' + '\n  '.join(bad))
    sys.exit(1)
if '--mutate' in sys.argv:
    for old, new in MUTATIONS:
        if s.count(old) != 1:
            print('FAIL: mutation does not apply once: %r' % old[:70]); sys.exit(1)
        if not check(s.replace(old, new)):
            print('FAIL: mutation survived: %r' % old[:70]); sys.exit(1)
    print('check_t23_oracle_1426: %d rules ok, %d/%d mutations killed' % (len(RULES), len(MUTATIONS), len(MUTATIONS)))
else:
    print('check_t23_oracle_1426: %d rules ok' % len(RULES))
