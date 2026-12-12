#!/usr/bin/env python3
"""t40_bcsh_ev_1383_check.py [--mutate] [SRC]: openimp #1383 - T40 tisp_bcsh_ev_update / tisp_bcsh_ev_set_parameter keep
their vendor tail calls (OEM 0x69cbc / 0x69810 in e64d88e9).  Source guard on driver/t40/tx_isp_t40_recovered.c: the
EV update ends with TransitParam + "return tisp_bcsh_ev_set_parameter(...)", the set-parameter function ends with the
register +0x70 write as its result, and neither body has lift text (loop guards, asm comments, register locals).
--mutate: each mutation must fail.  Unicorn proof (vendor vs ours): tools/ko_emu/oracle_t40_bcsh_ev_update.py."""
import re, sys

RULES = {
    "tisp_bcsh_ev_update": (["regtrace_loopguard", "uintptr_t s0", "t9 = "],
                            ["tisp_bcsh_ev_update_TransitParam(ctx_addr, vinum);",
                             "return tisp_bcsh_ev_set_parameter(ctx_addr, (uint32_t)vinum);",
                             "if (ev <= node[0] || ev >= node[8]) {", "*ctx->out_c = ctx->list_c[k];"]),
    "tisp_bcsh_ev_set_parameter": (["goto ", "uintptr_t s0", "local_"],
                                   ["uint32_t base = vinum ? 0x11100U : 0x11000U;",
                                    "return system_reg_write(base + 0x70, v[22]);",
                                    "v[19] = t40_bcsh_pack(ctx->w48[1], ctx->w48[0] << 3 | ctx->we4[0]);"]),
}
MUTATIONS = [
    ("    return tisp_bcsh_ev_set_parameter(ctx_addr, (uint32_t)vinum);\n", "    return 0;\n"),
    ("    return system_reg_write(base + 0x70, v[22]);\n", "    system_reg_write(base + 0x70, v[22]);\n    goto again;\n"),
    ("v[19] = t40_bcsh_pack(ctx->w48[1], ctx->w48[0] << 3 | ctx->we4[0]);", "v[19] = t40_bcsh_pack(ctx->w48[1], ctx->we4[0]);"),
    ("if (ev <= node[0] || ev >= node[8]) {", "if (ev < node[0] || ev > node[8]) {"),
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
    for fn, (forbid, req) in RULES.items():
        b = body(src, fn)
        if b is None: err.append("%s: definition not found" % fn); continue
        code = re.sub(r'//[^\n]*', '', re.sub(r'/\*.*?\*/', '', b, flags=re.S))
        err += ["%s: lift text back: %s" % (fn, f) for f in forbid if f in code]
        err += ["%s: vendor text missing: %s" % (fn, r) for r in req if r not in code]
    return err


args = [x for x in sys.argv[1:] if x != "--mutate"]
src = open(args[0] if args else "../driver/t40/tx_isp_t40_recovered.c").read()
err = check(src)
if err:
    print("\n".join(err)); print("t40_bcsh_ev_1383: FAIL"); sys.exit(1)
if "--mutate" in sys.argv:
    for old, new in MUTATIONS:
        assert src.count(old) >= 1, "mutation anchor missing: %s" % old
        if not check(src.replace(old, new, 1)):
            print("t40_bcsh_ev_1383: mutation NOT detected: %s" % old); sys.exit(1)
    print("t40_bcsh_ev_1383: mutations detected (%d)" % len(MUTATIONS))
print("t40_bcsh_ev_1383: ok")
