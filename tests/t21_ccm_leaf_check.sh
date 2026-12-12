#!/bin/sh
# openimp #539 (de-lift worker Z): the rewritten T21 tiziano_ct_ccm_interpolation and cm_control
# (driver/t21/tx_isp_t21_adr_oem.inc) match the vendor tx-isp-t21.ko 0x1a0b0 / 0x15810 on the states of
# t21_ccm_leaf_cases.py (CT zones with ties on every bound, skip/copy of pure zones, both blends; saturation
# matrix, sign/magnitude words, Q16 product, rounding of negative results).  t21_ccm_leaf_vendor.crc = frozen
# vendor results (tools/ko_emu/oracle_t21_ccm_leaf.py --freeze, which also proves the compiled MIPS object
# against the vendor in Unicorn).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t21_ccm_leaf_cases.py 3000 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t21_ccm_leaf.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
def cut(start, fn):
    a = s.index(start); return s[a:s.index('\n}\n', s.index(fn, a)) + 3]
open(sys.argv[2], 'w').write('\n'.join([
    cut('static __attribute__((optimize("O2"))) uint64_t L_fix_point_mult2_32(', 'L_fix_point_mult2_32('),
    cut('static __always_inline void t21_ccm_blend(', 'static noinline uint64_t L_tiziano_ct_ccm_interpolation('),
    cut('/* fix_point_mult2_32 in Q16 (stock helper, lifted) */', 'static noinline uint64_t L_cm_control(')]))
PY
	gcc -O1 -w -no-pie -I$T -o $T/h t21_ccm_leaf_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t21_ccm_leaf_vendor.crc || { echo "FAIL: T21 ct_ccm_interpolation/cm_control differ from the vendor ($(diff $T/got.txt t21_ccm_leaf_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t21_ccm_leaf: PASS ($(wc -l < t21_ccm_leaf_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	for m in 's/\telse if (ct > bound\[2\])/\telse if (ct >= bound[2])/' \
		's/(zone \& 1) == 0 \&\& \*zone_last == zone/zone == 0 \&\& *zone_last == zone/' \
		's/out\[i\] = (int32_t)(b + (o - b) \* num \/ den);/out[i] = (int32_t)(b + (o - b) * num \/ (den + 1));/' \
		's/\t\tt21_ccm_blend(out, a, t, /\t\tt21_ccm_blend(out, t, a, /' \
		's/s\[4\] = (int32_t)(38470 + ((sat \* 27066) >> 8));/s[4] = (int32_t)(38470 + ((sat * 27067) >> 8));/' \
		's/\tpair\[0\] = v < 0 ? -1 : 1;/\tpair[0] = v <= 0 ? -1 : 1;/' \
		's/ : v >> 6;/ : v >> 5;/'; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differ from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
	done
	echo "t21_ccm_leaf: 7/7 mutations killed"
else
	check $SRC
fi
