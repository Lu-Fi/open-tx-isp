#!/bin/sh
# openimp #1435 (beyond vendor, user OK 2026-12-15): states where the vendor read knot[-1] are listed with our knot-0 result in t21_submap_1435.txt (crc_cmp_1435.py).
# openimp #539 (de-lift worker Z): the rewritten T21 subsection_map (L_subsection_map in
# driver/t21/tx_isp_t21_adr_oem.inc) matches the vendor tx-isp-t21.ko 0x12af0 on the states of t21_submap_cases.py
# (nearest-bin mean index incl. ties and all-far bins, the 129-knot curve incl. the index below knot 0, gain blend,
# Q formats 0..16).  t21_submap_vendor.crc = frozen vendor results (tools/ko_emu/oracle_t21_submap.py --freeze, which
# also proves the compiled MIPS object against the vendor in Unicorn).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t21_submap_cases.py 2000 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t21_submap.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
def cut(start, fn=None):
    a = s.index(start); return s[a:s.index('\n}\n', s.index(fn, a) if fn else a) + 3]
open(sys.argv[2], 'w').write('\n'.join([
    cut('static __always_inline uint32_t t21_lift_call5('),
    cut('static __attribute__((optimize("O2"))) noinline uint64_t L_fix_point_div_32(uint32_t, uint32_t'),
    cut('static __attribute__((optimize("O2"))) uint64_t L_fix_point_mult2_32('),
    cut('/* Q-format helpers of the stock math library (lifted), q = fraction bits. */', 'static noinline uint64_t L_subsection_map(')]))
PY
	gcc -O1 -w -no-pie -I$T -o $T/h t21_submap_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	python3 crc_cmp_1435.py $T/got.txt t21_submap_vendor.crc t21_submap_1435.txt "T21 subsection_map" || return 1
	echo "t21_submap: PASS ($(wc -l < t21_submap_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	while read -r m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
	done <<'EOM'
s/best = 10000, count = 0/best = 9999, count = 0/
s/\t\t\tsum += (int32_t)i;/\t\t\tsum += (int32_t)i + 1;/
s/\tfor (i = 0; i < 129; i++) {/\tfor (i = 0; i < 128; i++) {/
s/ \* gain + base \* 100), 100),/ * gain + base * 99), 100),/
s/\* (uint32_t)scale - 1);/* (uint32_t)scale - 2);/
s/(int32_t)((uint32_t)knot_x\[i\] - (uint32_t)knot_x\[(int32_t)i - 1\]));/(int32_t)((uint32_t)knot_x[i] - (uint32_t)knot_x[(int32_t)i - 1] + 1));/
EOM
	echo "t21_submap: 6/6 mutations killed"
else
	check $SRC
fi
