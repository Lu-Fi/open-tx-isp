#!/usr/bin/env python3
"""t40_oob_1375b_check.py [--mutate] [SRC]: openimp #1375 part 2 - the live T40 functions whose lift stored outside
their objects (flowscan, audit/oob-t21) keep their vendor targets.  Source guard on driver/t40/tx_isp_t40_recovered.c:
per function body, the wrong bases of the lift must be gone (forbidden text) and the vendor objects must be used
(required text).  --mutate: putting one old pattern back / dropping one vendor target per function must fail.
Unicorn proof (vendor vs ours, store containment): tools/ko_emu/oracle_t40_oob_1375.py (t40_oob_1375_oracle)."""
import re, sys

RULES = {
    # function: (forbidden substrings, required substrings)
    "lsc_remove": (["_bss_start", "isp_memopt", "__builtin_memset"],
                   ["lsc_frm_num_saved[1] = 0;", "t40_writer_lsc_clear_state();"]),
    "t40_writer_lsc_clear_state": ([], ["t40_writer_lsc_saved[sensor] = 0;", "t40_writer_lsc_times[sensor] = 0;",
                                        "memset(p->part[T40_WRITER_LSC_STATE], 0, 8);"]),
    "tisp_slake_all": (["v0 = v0 + 6816;", "v0 = v0 + 6808;"],
                       ["wdr_init_storage[1] = 0;", "adr_init_storage[1] = 0;"]),
    "tisp_gamma_deinit": (["data_a8690", "17184"],
                          ["ctx = (uint32_t *)(uintptr_t)t40_gamma_ctx_tab[channel];", "private_kfree(ctx);",
                           "t40_gamma_ctx_tab[channel] = 0;"]),
    "tisp_lce_top_change_state": (["17288", "T40_LCE_REFRESH_STATE_WORDS", "goto "],
                                  ["&lce_data_refresh_flag_storage[channel];", "return tisp_lce_curve_init_default(channel);",
                                   "*flag = 3;", "*flag = 4;"]),
    "tisp_set_csc_version": (["isp_memopt", "t40_c2_stray"], ["*(uint32_t *)t40_csc_state[vinum] = standard;"]),
    "tiziano_adr_stat_calc": (["_bss_start", "isp_memopt", "0x487"],
                              ["(arg1 ? adr_sec_stat_info : adr_main_stat_info)",
                               "width_adr_storage[arg1] * height_adr_storage[arg1]", "s[ADR_S_BLKN / 4 + 14 * b + i]"]),
    "tiziano_adr_ev_func": (["isp_memopt", "v1 = v1 + 17892;", "v0 = v0 + 17936;"],
                            ["t5 = adr_ev_top[a0];", "t7 = (uintptr_t)adr_ev;", "adr_ev[a0] = t5;",
                             "(uint16_t *)(void *)&adr_ev_changed + a0",
                             "ispint_adr_32)(t6, *(uint32_t *)((char *)((uintptr_t)t4) + 20), *(uint32_t *)((char *)((uintptr_t)t4) + 120), 11);"]),
}
MUTATIONS = [   # (function, old text, mutated text)
    ("lsc_remove", "    lsc_frm_num_saved[1] = 0;\n", "    lsc_frm_num_saved[1] = 0;\n    *(_bss_start + 16892) = 0;\n"),
    ("t40_writer_lsc_clear_state", "memset(p->part[T40_WRITER_LSC_STATE], 0, 8);", "(void)p;"),
    ("tisp_slake_all", "wdr_init_storage[1] = 0;", "wdr_init_storage[0] = 0;"),
    ("tisp_gamma_deinit", "ctx = (uint32_t *)(uintptr_t)t40_gamma_ctx_tab[channel];",
     "ctx = (uint32_t *)((uintptr_t *)&data_a8690 + 17184 + channel);"),
    ("tisp_lce_top_change_state", "&lce_data_refresh_flag_storage[channel];", "&lce_data_refresh_flag_storage[channel] + 17288;"),
    ("tisp_set_csc_version", "*(uint32_t *)t40_csc_state[vinum] = standard;", "*((uint32_t *)&isp_memopt + 21344) = standard;"),
    ("tiziano_adr_stat_calc", "(arg1 ? adr_sec_stat_info : adr_main_stat_info)", "(_bss_start + 17820)"),
    ("tiziano_adr_ev_func", "t5 = adr_ev_top[a0];", "t5 = *((uintptr_t *)&isp_memopt + 17936 + a0);"),
]


def body(src, fn):
    m = None
    for m in re.finditer(r'^[A-Za-z_][\w \*]*\b%s\([^;{]*\)\s*\{' % re.escape(fn), src, re.M):
        pass                                              # last definition (prototypes end with ';')
    if not m: return None
    i = m.end(); depth = 1
    while depth and i < len(src):
        depth += {'{': 1, '}': -1}.get(src[i], 0); i += 1
    return src[m.start():i]


def nocomment(t):
    return re.sub(r'//[^\n]*', '', re.sub(r'/\*.*?\*/', '', t, flags=re.S))


def check(src):
    src = nocomment(src); bad = []
    for fn, (forbid, need) in RULES.items():
        b = body(src, fn)
        if b is None: bad.append("%s: definition not found" % fn); continue
        bad += ["%s: lift pattern back: %r" % (fn, t) for t in forbid if t in b]
        bad += ["%s: vendor target missing: %r" % (fn, t) for t in need if t not in b]
    if re.search(r'\bt40_c2_stray\b', src): bad.append("t40_c2_stray (stray csc store switch) is back")
    if re.search(r'^static unsigned char data_a8690\[', src, re.M): bad.append("data_a8690 (16 KB, only the wrong gamma base) is back")
    return bad


def main():
    args = [x for x in sys.argv[1:] if x != '--mutate']
    path = args[0] if args else __file__.rsplit('/', 2)[0] + '/driver/t40/tx_isp_t40_recovered.c'
    src = open(path).read(); bad = check(src)
    for b in bad: print("t40_oob_1375b: " + b)
    if bad: return 1
    if '--mutate' in sys.argv:
        for fn, old, new in MUTATIONS:
            b = body(src, fn)
            if old not in b: print("t40_oob_1375b: mutation text not found in %s: %r" % (fn, old)); return 1
            mut = src.replace(b, b.replace(old, new, 1), 1)
            if not check(mut): print("t40_oob_1375b: mutation NOT detected (%s)" % fn); return 1
        print("t40_oob_1375b: mutations detected (%d)" % len(MUTATIONS))
    print("t40_oob_1375b: ok (%d functions on their vendor objects)" % len(RULES)); return 0


sys.exit(main())
