#!/usr/bin/env python3
"""t40_s_ctrl_check.py [--mutate] [SRC]: openimp #539 - T40 tx_isp_core_ops_s_ctrl stays readable and vendor-equal
(OEM 0xba44 in e64d88e9).  Source guard on driver/t40/tx_isp_t40_recovered.c: one switch over the control id, byte
controls through t40_s_ctrl_u8 at their OEM offsets, the OEM error returns of the sensor fps / hvflip / antiflicker /
CCM / face AE / RGB offset paths, and no lift text (frame macro, labels, #line, the 0x18000077 autozoom branch).
--mutate: each mutation must fail.  Unicorn proof: tools/ko_emu/oracle_t40_s_ctrl.py (vendor vs ours, every id)."""
import re, sys

LIFT = ["var_88", "__sframe", "goto ", "label_", "#line", "0x10000000"]
RULES = {
    "tx_isp_core_ops_s_ctrl": [
        "switch (id) {", "return t40_s_ctrl_u8(vin, tuning, user, tisp_set_bcsh_hue, 0x14,",
        "return t40_s_ctrl_u8(vin, tuning, user, tisp_set_brightness, 0x12,",
        "return t40_s_ctrl_u8(vin, tuning, user, tisp_set_sharpness, 0x13,",
        "return t40_s_ctrl_u8(vin, tuning, user, tisp_set_saturation, 0x11,",
        "return t40_s_ctrl_u8(vin, tuning, user, tisp_set_contrast, 0x10,",
        "set ccm attr failed", "set ae face failed", "set rgb offset failed", "set control failed",
        "tisp_s_module_control(vin, mc & 0xffefffff);", "default:\n        return -1;"],
    "t40_s_ctrl_u8": ["uint8_t v = 0;", "T40_TCTL_U8(tuning, vin, off) = v;"],
    "t40_s_ctrl_hvflip": ["return -1;", "tisp_lsc_hvflip(vin, w, h, mode != 4, mode != 5);", "req[1] = mode == 7 ? 2 : 1;",
                          "T40_TCTL_U32(tuning, vin, 0x1c) = 0;"],
    "t40_s_ctrl_fps": ["ret = -ENOIOCTLCMD;", "ret = ioctl(core, 0x200000a, arg);", "if (!ret) {"],
    "t40_s_ctrl_day_night": ["*(uint32_t *)(sens + 4 * (vin + 0xb4)) = 1;", "vin, dn, T40_TCTL_U32(tuning, vin, 0x20));"],
}
MUTATIONS = [
    ("return t40_s_ctrl_u8(vin, tuning, user, tisp_set_bcsh_hue, 0x14,", "return t40_s_ctrl_u8(vin, tuning, user, tisp_set_bcsh_hue, 0x15,"),
    ("tisp_lsc_hvflip(vin, w, h, mode != 4, mode != 5);", "tisp_lsc_hvflip(vin, w, h, mode != 5, mode != 4);"),
    ("        ret = -ENOIOCTLCMD;\n", "        ret = -33;\n"),
    ("*(uint32_t *)(sens + 4 * (vin + 0xb4)) = 1;", "*(uint32_t *)(sens + 4 * (vin + 0xa4)) = 1;"),
    ("    uint8_t v = 0;\n", "    uint8_t v;\n"),
    ("    default:\n        return -1;\n", "    default:\n        return 0;\n"),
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
    print("\n".join(err)); print("t40_s_ctrl: FAIL"); sys.exit(1)
if "--mutate" in sys.argv:
    for old, new in MUTATIONS:
        assert src.count(old) >= 1, "mutation anchor missing: %s" % old
        if not check(src.replace(old, new, 1)):
            print("t40_s_ctrl: mutation NOT detected: %s" % old); sys.exit(1)
    print("t40_s_ctrl: mutations detected (%d)" % len(MUTATIONS))
print("t40_s_ctrl: ok")
