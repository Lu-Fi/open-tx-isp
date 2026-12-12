#!/usr/bin/env python3
"""t40_g_ctrl_check.py [--mutate] [SRC]: openimp #539 - T40 tx_isp_core_ops_g_ctrl stays readable and vendor-equal
(OEM 0xc934 in e64d88e9).  Source guard on driver/t40/tx_isp_t40_recovered.c: one switch over the control id after the
open pre-dispatch, the OEM vmalloc size of the AE statistics block, the OEM getter-failure and copy-error returns with
the OEM function names and lines, &wire[1] for the CCM / OSD isra getters, and no lift text (frame macro, labels,
#line).  --mutate: each mutation must fail.  Unicorn proof: tools/ko_emu/oracle_t40_g_ctrl.py (vendor vs ours)."""
import re, sys

LIFT = ["__frame", "__p_80", "goto ", "label_", "#line", "a2_str", "\"?\""]
RULES = {
    "tx_isp_core_ops_g_ctrl": [
        "if (!regtrace_t40_g_ctrl_attr(vin, id, (uint32_t)user, &ret))", "switch (id) {",
        "t40_g_ctrl_vblock(vin, user, 0x78e, tisp_g_ae_statis_attr, \"tx_isp_ae_statis_g_attr\", 0x3ea, 0x3f0);",
        "return T40_G_GET_ERR(\"tx_isp_awb_global_statis_g_attr\", 0x37b, ret);",
        "\"tx_isp_flicker_g_attr\", 0x233);", "T40_G_CTU_ERR(\"tx_isp_flicker_g_attr\", 0x239, ret)",
        "wire[1] = tuning[vin * 8 + 8];", "tiziano_isp_ccm_attr_g_ctrl_isra_31(vin, (uintptr_t)&wire[1]);",
        "tx_isp_osd_g_attr_isra_36(vin, (uintptr_t)&wire[1]);", "tx_isp_draw_g_attr_isra_38(vin, (uintptr_t)&wire[1]);",
        "tx_isp_single_osd_g_attr_isra_37(vin, (uintptr_t)&wire[1]);", "T40_G_CTU_ERR(\"tx_isp_csc_g_attr\", 0x1b5, 0);",
        "T40_G_CTU_ERR(\"tx_isp_hldc_g_attr\", 0x4f3, ret)", "T40_G_CTU_ERR(\"tx_isp_module_g_attr\", 0x164, ret)",
        "default:\n        return -1;"],
    "t40_g_ctrl_vblock": ["private_vmalloc)(size);", "memset(blk, 0, size);", "private_vfree)(blk);"],
    "t40_g_ctrl_sensor_attr": ["out[2] = *(uint32_t *)(slot + 0x180);", "out[3] = *(uint32_t *)(slot + 0x178);",
                               "out[4] = *(uint32_t *)(slot + 0x17c);", "\"tx_isp_sensor_g_attr\", 0x14, ret)"],
    "t40_g_ctrl_wait_frame_done": ["(void)isp_frame_done_wait(vin, blk[0], (uintptr_t)&cnt, blk[4]);",
                                   "memcpy(&blk[2], &cnt, sizeof(cnt));", "\"tx_isp_wait_frame_done\", 0x7b, ret);",
                                   "\"tx_isp_wait_frame_done\", 0x86, ret)"],
}
MUTATIONS = [
    ("tisp_g_ae_statis_attr, \"tx_isp_ae_statis_g_attr\", 0x3ea, 0x3f0);", "tisp_g_ae_statis_attr, \"tx_isp_ae_statis_g_attr\", 0x3ea, 0x3f1);"),
    ("wire[1] = tuning[vin * 8 + 8];", "wire[1] = tuning[vin * 8 + 9];"),
    ("tiziano_isp_ccm_attr_g_ctrl_isra_31(vin, (uintptr_t)&wire[1]);", "tiziano_isp_ccm_attr_g_ctrl_isra_31(vin, user);"),
    ("out[3] = *(uint32_t *)(slot + 0x178);", "out[3] = *(uint32_t *)(slot + 0x17c);"),
    ("    default:\n        return -1;\n    }\n}\n#undef T40_G_GET_ERR", "    default:\n        return 0;\n    }\n}\n#undef T40_G_GET_ERR"),
    ("    memset(blk, 0, size);\n", ""),
]


def body(src, fn):
    m = None
    for m in re.finditer(r'^[A-Za-z_][\w \*]*\b%s\([^;{]*\)\s*\{' % re.escape(fn), src, re.M):
        pass
    if not m: return None
    i = m.end(); depth = 1
    while depth and i < len(src):
        depth += {'{': 1, '}': -1}.get(src[i], 0); i += 1
    return src[m.start():i]


def check(src):
    err = []
    for fn, req in RULES.items():
        b = body(src, fn)
        if b is None: err.append("%s: definition not found" % fn); continue
        code = re.sub(r'//[^\n]*', '', re.sub(r'/\*.*?\*/', '', b, flags=re.S))
        err += ["%s: lift text back: %s" % (fn, f) for f in LIFT if f in code]
        err += ["%s: vendor text missing: %s" % (fn, r) for r in req if r not in code]
    return err


args = [x for x in sys.argv[1:] if x != "--mutate"]
src = open(args[0] if args else "../driver/t40/tx_isp_t40_recovered.c").read()
err = check(src)
if err:
    print("\n".join(err)); print("t40_g_ctrl: FAIL"); sys.exit(1)
if "--mutate" in sys.argv:
    for old, new in MUTATIONS:
        assert src.count(old) >= 1, "mutation anchor missing: %s" % old
        if not check(src.replace(old, new, 1)):
            print("t40_g_ctrl: mutation NOT detected: %s" % old); sys.exit(1)
    print("t40_g_ctrl: mutations detected (%d)" % len(MUTATIONS))
print("t40_g_ctrl: ok")
