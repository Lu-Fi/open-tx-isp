#!/bin/sh
# openimp #1298 #1530: the mbus-code -> raw-pattern name of the live T23 /proc/jz/isp/isp-m0 (regtrace_t23_raw_pattern,
# driver/t23/tx_isp_t23_core.c) selects the same string as the vendor tx-isp-t23.ko isp_info_show.isra.1 switch
# (0x6922c..0x695b4) for every code 0..65535. t23_info_show_1298_vendor.txt = the vendor result (Unicorn run of the
# vendor switch with the $LC relocations patched to 0x80000000+n: $LC9..$LC26 = BGGR GBRG GRBG RGGB BIGR GRBI GBRI
# IRBG IBRG RGGI BGGI GRIG GBIG GIRG SGIBG IGGR IGGB, RGB/YUV422 line; all codes not listed give $LC26). The vendor
# compares the whole 32-bit word (lw +244, li/sltiu tree), so codes above 0xffff give $LC26 too.
# (Until #1530 this checked the lifted isp_info_show_isra_1, which is in no build.)  --mutate: guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_core.c
T=$(mktemp -d); trap 'rm -rf $T' EXIT
check() {
	python3 t23_info_show_1298_cut.py "$1" $T/h.c || return 1
	gcc -O0 -w -o $T/h $T/h.c || return 1
	$T/h > $T/all.txt || return 1
	head -n 65536 $T/all.txt | awk '$2!=26' > $T/got.txt
	cmp -s $T/got.txt t23_info_show_1298_vendor.txt || { echo "FAIL: names differ from the vendor"; return 1; }
	[ "$(tail -n 5 $T/all.txt | awk '$2!=26' | wc -l)" = 0 ] || { echo "FAIL: a code above 0xffff gets a pattern"; return 1; }
	echo "t23_info_show_1298: PASS (65536 + 5 codes, live regtrace_t23_raw_pattern)"
}
mut() {
	python3 - "$SRC" $T/m.c "$2" "$3" <<'PY'
import sys
s = open(sys.argv[1]).read(); a = s.index('static const char *regtrace_t23_raw_pattern(uint32_t mbus_code)\n{')
e = s.index('\n}\n', a); f = s[a:e]
if sys.argv[3] not in f: sys.exit('mutant does not apply')
open(sys.argv[2], 'w').write(s[:a] + f.replace(sys.argv[3], sys.argv[4], 1) + s[e:])
PY
	if check $T/m.c >/dev/null 2>&1; then echo "FAIL: mutation $1 survived"; exit 1; fi
	echo "mutation $1 killed"
}
if [ "$1" = "--mutate" ]; then
	mut drop_case 'case 0x3008U:' ''
	mut dpcm_back 'case 0x3001U:' 'case 0x3001U: case 0x300bU:'
	mut ir_range 'hi <= 0x33U' 'hi <= 0x34U'
	mut ir_lo 'lo < 16U' 'lo < 15U'
	mut ir_name '"SGIBG"' '"GIBG"'
	mut swap '"BGGR";' '"GBRG";'
	mut hi_bits 'hi = mbus_code >> 8' 'hi = (mbus_code >> 8) \& 0xffU'
	python3 - "$SRC" $T/o.c <<'PY'
import re, sys
s = open(sys.argv[1]).read(); a = s.index('static const char *regtrace_t23_raw_pattern(uint32_t mbus_code)\n{'); e = s.index('\n}\n', a) + 3
old = '''static const char *regtrace_t23_raw_pattern(uint32_t mbus_code)
{
    static const char *const names[] = { "RGGB", "BGGR", "GRBG", "GBRG" };
    uint32_t bayer;

    if (regtrace_t23_bayer_from_mbus(mbus_code, &bayer) || bayer > 3U)
        return "The format of isp input is RGB or YUV422";
    return names[bayer];
}
'''
open(sys.argv[2], 'w').write(s[:a] + old + s[e:])
PY
	check $T/o.c > $T/o.log 2>&1 && { echo "FAIL: the pre-#1530 live code passed"; exit 1; }
	grep -q 'names differ from the vendor' $T/o.log || { echo "FAIL: pre-#1530 run broke: $(head -3 $T/o.log)"; exit 1; }
	echo "pre-#1530 live code rejected"
	echo "t23_info_show_1298: 7/7 mutations killed"
else
	check $SRC
fi
