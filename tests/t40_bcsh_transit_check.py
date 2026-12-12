#!/usr/bin/env python3
"""t40_bcsh_transit_check.py [--mutate] [SRC]: openimp #539 - T40 tisp_bcsh_ev_update_TransitParam and its helpers stay
vendor-equal (OEM 0x69080 / 0x682d0 / 0x68ff0 / 0x68d80 in e64d88e9).  Source guard on driver/t40/tx_isp_t40_recovered.c:
the StrenCal curve keeps its "range * y" term, the contrast branch passes the y3 midpoint to the last point, the RGB2YUV
offset uses a 3-word result and a 9-word vector, the matrix product passes the magnitude to fix_point_mult2_32, and no
body has lift text.  --mutate: each mutation must fail.  Unicorn proof: tools/ko_emu/oracle_t40_bcsh_transit.py."""
import re, sys

LIFT = ["goto ", "uintptr_t s0", "local_", "__asm__", "regtrace_loopguard"]
RULES = {
    "tisp_bcsh_ev_update_TransitParam": [
        "y4 = tisp_bcsh_StrenCal_part_0(con, 0, 128, mid, y4);",
        "y2 = t40_bcsh_strencal_hi(con, 0, 128, 1023, y2);",
        "y4 = tisp_bcsh_StrenCal_part_0(con, 128, 255, y4, 1023);",
        "gain[j] = tisp_bcsh_StrenCal_part_0(sat, 128, 256, gain[j], 6144);",
        "if (curve[0] && con != 128) {",
        "curve[2] = ((uint32_t)t40_bcsh_mjpeg_y_high[ch] << 2) + 3;",
        "ctx->w48[1] = t40_bcsh_absdiff_u32(gain[2], gain[3]) / t40_bcsh_absdiff_u32(rng[1], rng[2]);",
        "*ctx->hi_word[j] = 1024 / (int32_t)(t[2] - t[1]);"],
    "tisp_bcsh_StrenCal_part_0": ["return (range * (uint32_t)y + dx * dy) / range;"],
    "t40_bcsh_strencal_hi": ["return (range * y_end + dx * dy) / range;", "uint32_t dx = x < x_max ? x_max - x : x - x_max;"],
    "tisp_bcsh_Toffset_RGB2YUV": ["int32_t res[3] = { 0, 0, 0 };", "int32_t v[9] = { 0 };", "out[i] = res[i] + 0x400;"],
    "tisp_bcsh_Toffset_RGBYUV": ["fix_point_mult2_32(16, (int32_t)mmag[r * 3 + k], (int32_t)(vmag[k] << 6))",
                                 "(uint32_t)(vsgn[k] * msgn[r * 3 + k])"],
}
MUTATIONS = [
    ("y4 = tisp_bcsh_StrenCal_part_0(con, 0, 128, mid, y4);", "y4 = tisp_bcsh_StrenCal_part_0(con, 0, 128, 0, y4);"),
    ("return (range * (uint32_t)y + dx * dy) / range;", "return (dx * dy) / range;"),
    ("out[i] = res[i] + 0x400;", "out[i] = res[0] + 0x400;"),
    ("int32_t res[3] = { 0, 0, 0 };", "int32_t res[1] = { 0 };"),
    ("fix_point_mult2_32(16, (int32_t)mmag[r * 3 + k], (int32_t)(vmag[k] << 6))",
     "fix_point_mult2_32(16, msgn[r * 3 + k], (int32_t)(vmag[k] << 6))"),
    ("curve[2] = ((uint32_t)t40_bcsh_mjpeg_y_high[ch] << 2) + 3;", "curve[2] = ((uint32_t)t40_bcsh_mjpeg_y_high[ch] << 2) + 2;"),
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
    print("\n".join(err)); print("t40_bcsh_transit: FAIL"); sys.exit(1)
if "--mutate" in sys.argv:
    for old, new in MUTATIONS:
        assert src.count(old) >= 1, "mutation anchor missing: %s" % old
        if not check(src.replace(old, new, 1)):
            print("t40_bcsh_transit: mutation NOT detected: %s" % old); sys.exit(1)
    print("t40_bcsh_transit: mutations detected (%d)" % len(MUTATIONS))
print("t40_bcsh_transit: ok")
