#!/bin/sh
# check_t40_rows_1458.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #1458 #1460 #1527)
# Source guard for the T40 binary-oracle rows fixed vendor-equal: isp_core_tuning_deinit frees any non-NULL object
# (stock 0xcefc), tisp_bcsh_para2reg cuts only negative words to 14 bits (stock 0x6a56c bgez), tisp_gib_interp_by_ir
# returns 1 for mode 0 / unchanged ir before its table NULL check (stock 0x35d84), tisp_wdr_get_data unpacks the
# WDR statistics like stock 0x419dc (not an empty stub).
# --mutate: each check must also fail on a one-line mutation of the source.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
run() { # $1 = source file
	python3 - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read()
bad = 0
def body(name):
    m = re.search(r'^[^\n;]*\b' + name + r'\([^;{]*\)[^\n;{]*\n\{\n(.*?)\n\}\n', s, re.S | re.M)
    return m.group(1) if m else None
def need(name, pat, why):
    global bad
    b = body(name)
    if b is None or not re.search(pat, b, re.S):
        print('check_t40_rows_1458: %s: %s' % (name, why)); bad = 1
need('isp_core_tuning_deinit', r'if \(tuning_addr\)\n\s*private_kfree\(', '#1460: kfree every non-NULL object (stock 0xcefc)')
need('tisp_bcsh_para2reg', r'value = \*para;\n\s*if \(value < 0\)[^\n]*\n\s*value &= 0x3fff;', '#1460: only negative words are cut (stock bgez)')
need('tisp_gib_interp_by_ir', r'return 1;[^\n]*\n.*?if \(!t \|\| !r\)\n\s*return -1;', '#1458: mode / unchanged-ir returns come before the table check')
b = body('tisp_gib_interp_by_ir')
if b is not None and b.find('if (!t || !r)') < b.find('t40_gib_ir_mode[i] == 0'):
    print('check_t40_rows_1458: tisp_gib_interp_by_ir: table check before the mode return'); bad = 1
need('tisp_wdr_get_data', r'stat_en\[arg2\] = \*\(uint8_t \*\)\(main_wdr_tool_para \+ 0x522\);', '#1527: stat_en from tool byte 0x522')
need('tisp_wdr_get_data', r'if \(\(\(i / 15\) & 1\) == 0\)', '#1527: long/short split by (i / 15) & 1')
need('tisp_wdr_get_data', r'return \(int32_t\)\(uintptr_t\)memcpy\(used \+ 0x2bc8, hs, 640\);', '#1527: hist_short copy is the stock tail call')
need('tisp_wdr_get_data', r'ms\[k\] = \(ms\[k\] \+ msl\[k\]\) / 2;', '#1527: frame average of the max values')
# #1458 beyond vendor (user OK 2026-12-18): own cond per leg, vinum >= 2 refused
need('isp_frame_done_wait', r'if \(bank >= 2\)\n\s*return -EINVAL;', '#1458: vinum >= 2 -> -EINVAL (beyond vendor, kept)')
need('isp_frame_done_wait', r'cnt = vic_frame_done_cnt;\n.*?start = READ_ONCE\(\*\(uint32_t \*\)&cnt\[bank\]\);.*?READ_ONCE\(\*\(uint32_t \*\)&cnt\[bank\]\) != start', '#1458 / #2717: the VIC leg waits for a VIC count above its own start (beyond vendor, kept)')
sys.exit(bad)
PY
}
fail=0
run "$f" || fail=1
if [ $mut = 1 ] && [ $fail = 0 ]; then
	t=$(mktemp)
	for m in 's/^    if (tuning_addr)$/    if (tuning_addr > 16)/' 's/        if (value < 0)  /        if (value > 0)  /' \
		's/stat_en\[arg2\] = \*(uint8_t \*)(main_wdr_tool_para + 0x522);/stat_en[arg2] = *(uint8_t *)(main_wdr_tool_para + 0x521);/' \
		's/if (((i \/ 15) \& 1) == 0)/if (((i \/ 16) \& 1) == 0)/' 's/memcpy(used + 0x2bc8, hs, 640)/memcpy(used + 0x2bc8, hs, 600)/' \
		's/ms\[k\] = (ms\[k\] + msl\[k\]) \/ 2;/ms[k] = ms[k];/' \
		's/^	if (bank >= 2)$/	if (bank >= 3)/' 's/^		cnt = vic_frame_done_cnt;$/		cnt = frame_done_cnt;/' 's/\&cnt\[bank\]) != start, (long)timeout/\&cnt[bank]) == 1, (long)timeout/' \
		'/^	d = old < ir ? ir - old : old - ir;$/i\	if (!t || !r)\n\t\treturn -1;'; do
		sed "$m" "$f" > "$t"
		if cmp -s "$f" "$t"; then echo "check_t40_rows_1458: mutation did not apply: $m"; fail=1
		elif run "$t" >/dev/null 2>&1; then echo "check_t40_rows_1458: mutant survived: $m"; fail=1; fi
	done
	rm -f "$t"
fi
[ $fail = 0 ] && echo "check_t40_rows_1458: OK"
exit $fail
