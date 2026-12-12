#!/usr/bin/env python3
"""t40_ae_refresh_check.py [--mutate] [SRC]: openimp #539 - T40 tisp_ae_params_refresh stays readable and vendor-equal
(OEM 0x2357c in e64d88e9).  Source guard on driver/t40/tx_isp_t40_recovered.c: the bank -> AE outer copy table in the
OEM order, the once-only blocks behind the pending/mode bytes, the zone step spread and the two tail copies; no lift
text.  --mutate: each mutation must fail.  Unicorn proof: tools/ko_emu/oracle_t40_ae_params_refresh.py."""
import re, sys

LIFT = ["goto ", "local_", "regtrace_loopguard", "uintptr_t s0", "__lg"]
RULES = {
    "tisp_ae_params_refresh": [
        "if (*(uint8_t *)(uintptr_t)ctx[39] == 0 && *(uint8_t *)(uintptr_t)ctx[43] == 1)",
        "*(uint8_t *)(uintptr_t)ctx[39] = 0;", "span = ((int32_t)size[0] - y0 + 1) / 2;", "span = (w - x0 + 1) / 2;",
        "((uint16_t *)(uintptr_t)ctx[71])[4 + i] = span / ny;", "((uint16_t *)(uintptr_t)ctx[71])[19 + i] = span / nx;",
        "memcpy((void *)(uintptr_t)ctx[17], (const void *)(uintptr_t)ctx[84], 225);",
        "*(uint32_t *)((uint8_t *)(uintptr_t)ctx[18] + 40) = *(const uint32_t *)(uintptr_t)ctx[80];"],
}
TABLE = ("{ 368, 80 }, { 448, 40 }, { 488, 40 }, { 528, 40 }, { 568, 40 }, { 608, 40 }, { 0, 84 },",
         "{ 2664, 20 }, { 2684, 225 }, { 2909, 225 }, { 3134, 225 }, { 3360, 400 }, { 3760, 400 },",
         "t40_ae_refresh_head[][2] = { { 168, 80 }, { 248, 22 } };",
         "t40_ae_refresh_once[][2] = { { 272, 24 }, { 296, 10 }, { 308, 60 } };")
MUTATIONS = [
    ("{ 308, 60 } };", "{ 308, 59 } };"),
    ("if (*(uint8_t *)(uintptr_t)ctx[39] == 0 && *(uint8_t *)(uintptr_t)ctx[43] == 1)", "if (*(uint8_t *)(uintptr_t)ctx[39] == 0)"),
    ("span = (w - x0 + 1) / 2;", "span = (w - x0) / 2;"),
    ("{ 3360, 400 }, { 3760, 400 },", "{ 3360, 400 },"),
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
    err += ["copy table changed: %s" % r for r in TABLE if r not in src]
    return err


args = [x for x in sys.argv[1:] if x != "--mutate"]
src = open(args[0] if args else "../driver/t40/tx_isp_t40_recovered.c").read()
err = check(src)
if err:
    print("\n".join(err)); print("t40_ae_refresh: FAIL"); sys.exit(1)
if "--mutate" in sys.argv:
    for old, new in MUTATIONS:
        assert src.count(old) >= 1, "mutation anchor missing: %s" % old
        if not check(src.replace(old, new, 1)):
            print("t40_ae_refresh: mutation NOT detected: %s" % old); sys.exit(1)
    print("t40_ae_refresh: mutations detected (%d)" % len(MUTATIONS))
print("t40_ae_refresh: ok")
