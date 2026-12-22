#!/bin/sh
# openimp #539: the readable T21 Tiziano_Awb_Ct_Detect (L_Tiziano_Awb_Ct_Detect in
# driver/t21/tx_isp_t21_adr_oem.inc: AWB white point and colour temperature from the zone statistics) gives the
# vendor's outputs (tx-isp-t21.ko 0x11474: clamped zones, CT, R/G, B/G, status, the four module arrays) on the
# states of t21_awb_ctdet_cases.py.  t21_awb_ctdet_vendor.crc = frozen vendor results
# (tools/ko_emu/oracle_t21_awb_ctdet.py --freeze, which also proves the compiled MIPS object against the vendor in
# Unicorn); "skip" lines = states where the vendor divides by zero.  --mutate: every source mutation must be reported.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
N=$(wc -l < t21_awb_ctdet_vendor.crc)
python3 t21_awb_ctdet_cases.py "$N" 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t21_awb_ctdet.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
def cut(start, fn=None):
    a = s.index(start); return s[a:s.index('\n}\n', s.index(fn, a) if fn else a) + 3]
def line(start):
    a = s.index(start); return s[a:s.index('\n', a) + 1]
open(sys.argv[2], 'w').write('\n'.join([
    cut('static __attribute__((optimize("O2"))) uint64_t L_fix_point_mult3_32('),
    cut('static __attribute__((optimize("O2"))) noinline uint64_t L_fix_point_div_32('),
    cut('static __attribute__((optimize("O2"))) uint64_t L_fix_point_mult2_32('),
    cut('static __always_inline uint64_t t21_awb_interp('),
    cut('static __attribute__((optimize("O2"))) uint64_t L_ISPAWBInterpolation1(uint32_t q, uint32_t x'),
    cut('static __attribute__((optimize("O2"))) uint64_t L_ISPAWBInterpolation2(uint32_t q, uint32_t x'),
    cut('static uint64_t L_func_zone_ct_weight(uint32_t x, uint32_t thresholds'),
    cut('static __always_inline uint32_t t21_awb_absdiff('),
    cut('/* y at x between the knots', 'L_Tiziano_Awb_Ct_Detect(uint32_t r_a0')]))
PY
	gcc -O1 -fwrapv -w -no-pie -I$T -o $T/h t21_awb_ctdet_host.c -lz
	$T/h t21_awb_ctdet_vendor.crc < $T/cases.txt > $T/got.txt || { echo "FAIL: T21 Tiziano_Awb_Ct_Detect host run failed (differs from the vendor guard)"; return 1; }
	bad=$(paste $T/got.txt t21_awb_ctdet_vendor.crc | awk '$1 != $2' | wc -l)
	[ "$(wc -l < $T/got.txt)" = "$N" ] && [ "$bad" = 0 ] ||
		{ echo "FAIL: T21 Tiziano_Awb_Ct_Detect differs from the vendor ($bad states)"; return 1; }
	echo "t21_awb_ctdet: PASS ($(grep -vc skip t21_awb_ctdet_vendor.crc) states vendor-equal, $(grep -c skip t21_awb_ctdet_vendor.crc) undefined vendor states skipped)"
}
if [ "$1" = "--mutate" ]; then
	# the unmutated source must pass first: a crashing harness "kills" every mutant
	check $SRC > $T/base.log 2>&1 || { echo "FAIL: unmutated source does not pass"; cat $T/base.log; exit 1; }
	k=0
	while read -r m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
		k=$((k + 1))
	done < t21_awb_ctdet_mutants.txt
	echo "t21_awb_ctdet: $k/$k mutations killed"
else
	check $SRC
fi
