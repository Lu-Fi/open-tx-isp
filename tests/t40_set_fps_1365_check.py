#!/usr/bin/env python3
"""t40_set_fps_1365_check.py [--mutate] [SRC]: openimp #1365 - T40 tisp_set_fps stays vendor-equal (OEM ko 0x7206c).
Source guard on driver/t40/tx_isp_t40_recovered.c: the rate argument is (num / den) & 0xff, the callback is the
fps_control slot of the sensor-control ops (sensor_ctrl_main + 0x144 block), the timing words come from the filled
state block, and the lift's zero locals / bare sensor_ctrl_main call are gone.  --mutate: each mutation must fail.
Unicorn proof (vendor vs ours): tools/ko_emu/oracle_t40_set_fps_1365.py (t40_set_fps_1365_oracle)."""
import re, sys

FORBID = ["local_48", "local_74", "(uintptr_t)sensor_ctrl_main)", "a1 >> 16 & 255"]
REQUIRE = ["(((int32_t)fps >> 16) / (int32_t)(fps & 0xffffU)) & 0xffU, &st);",
           "((uintptr_t)&sensor_ctrl_main + 0x144);", "ops->fps_control;", "st.channel = channel;",
           "*(uint32_t *)(par + 44) = (uint32_t)ret;", "*(uint16_t *)(par + 70) = st.total_height;",
           "*(uint16_t *)(par + 84) = (uint16_t)st.max_integration_time_short;",
           "tisp_ae_long_deflicker_tune(channel, freq, (uint32_t)ret, st.total_height, st.total_width);"]
MUTATIONS = [
    ("(((int32_t)fps >> 16) / (int32_t)(fps & 0xffffU)) & 0xffU, &st);", "((int32_t)fps >> 16) & 0xffU, &st);"),
    ("((uintptr_t)&sensor_ctrl_main + 0x144);", "((uintptr_t)&sensor_ctrl_main);"),
    ("*(uint16_t *)(par + 70) = st.total_height;", "*(uint16_t *)(par + 70) = 0;"),
    ("    st.channel = channel;\n", "    uint32_t local_48 = 0;\n"),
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
    b = body(src, "tisp_set_fps")
    if b is None: return ["tisp_set_fps: definition not found"]
    code = re.sub(r'//[^\n]*', '', re.sub(r'/\*.*?\*/', '', b, flags=re.S))
    return (["tisp_set_fps: lift text back: %s" % f for f in FORBID if f in code] +
            ["tisp_set_fps: vendor text missing: %s" % r for r in REQUIRE if r not in code])


args = [x for x in sys.argv[1:] if x != "--mutate"]
src = open(args[0] if args else "../driver/t40/tx_isp_t40_recovered.c").read()
err = check(src)
if err:
    print("\n".join(err)); print("t40_set_fps_1365: FAIL"); sys.exit(1)
if "--mutate" in sys.argv:
    for old, new in MUTATIONS:
        assert src.count(old) >= 1, "mutation anchor missing: %s" % old
        if not check(src.replace(old, new, 1)):
            print("t40_set_fps_1365: mutation NOT detected: %s" % old); sys.exit(1)
    print("t40_set_fps_1365: mutations detected (%d)" % len(MUTATIONS))
print("t40_set_fps_1365: ok")
