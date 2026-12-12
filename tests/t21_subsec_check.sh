#!/bin/sh
# openimp #539 (de-lift worker Z): the rewritten T21 subsection (L_subsection in
# driver/t21/tx_isp_t21_adr_oem.inc) matches the vendor tx-isp-t21.ko 0x12d44 on the states of t21_subsec_cases.py
# (the four split points via subsection_map and the inverse curve incl. the no-knot fallback, clamp below 4095).  t21_subsec_vendor.crc = frozen vendor results (tools/ko_emu/oracle_t21_subsec.py --freeze, which
# also proves the compiled MIPS object against the vendor in Unicorn).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t21_subsec_cases.py 1000 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t21_subsec.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
def cut(start, fn=None):
    a = s.index(start); return s[a:s.index('\n}\n', s.index(fn, a) if fn else a) + 3]
open(sys.argv[2], 'w').write('\n'.join([
    cut('static __always_inline uint32_t t21_lift_call5('),
    cut('static __attribute__((optimize("O2"))) uint64_t L_fix_point_div_32(uint32_t r_a0'),
    cut('static __attribute__((optimize("O2"))) uint64_t L_fix_point_mult2_32('),
    cut('/* Q-format helpers of the stock math library (lifted), q = fraction bits. */', 'static noinline uint64_t L_subsection_map('),
    cut('/*\n * Inverse of the ADR curve', 'static noinline uint64_t L_subsection(')]))
PY
	gcc -O1 -w -no-pie -I$T -o $T/h t21_subsec_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t21_subsec_vendor.crc || { echo "FAIL: T21 subsection differs from the vendor ($(diff $T/got.txt t21_subsec_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t21_subsec: PASS ($(wc -l < t21_subsec_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	while read -r m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
	done <<'EOM'
s/\tout\[8\] = 4095;/\tout[8] = 4094;/
s/\t\tout\[4\] = 4091;/\t\tout[4] = 4090;/
s/\tm1 = T21_ADR_MAP(5000, /\tm1 = T21_ADR_MAP(5001, /
s/#define T21_ADR_ROUND(v) t21_fp_asr((uint32_t)(v) + 512, q)/#define T21_ADR_ROUND(v) t21_fp_asr((uint32_t)(v) + 511, q)/
s/T21_ADR_ROUND(t21_fp_div(q, (int32_t)((uint32_t)m2 + (uint32_t)m1), 2)));/T21_ADR_ROUND(t21_fp_div(q, (int32_t)((uint32_t)m2 + (uint32_t)m2), 2)));/
s/\t\tif (y < knot_y\[i\]) {/\t\tif (y <= knot_y[i]) {/
s/mapped = (int32_t)out_q;/mapped = 0;/
EOM
	echo "t21_subsec: 7/7 mutations killed"
else
	check $SRC
fi
