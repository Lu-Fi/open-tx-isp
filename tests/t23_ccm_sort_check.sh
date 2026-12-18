#!/bin/sh
# openimp #1531: the T23 tisp_ccm_sort_ct_list (driver/t23/tx_isp_t23_core.c) matches the vendor tx-isp-t23.ko
# function on the states of t23_ccm_sort_cases.py (unsigned sort of the four CT points with the 16-bit cut of the
# displaced value, the 1024 * (k + 1) floors, the 400 K neighbour distance) and writes nothing outside the four words.
# The old lift indexed ct_list[4 * j], ran the floor loop up to an address and scaled the last +400 by four.
# t23_ccm_sort_vendor.crc = frozen vendor results (tools/ko_emu/oracle_t23_ccm_sort.py --freeze, which also proves the
# compiled MIPS object against the vendor in Unicorn with every vendor instruction run).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_core.c
T=$(mktemp -d); trap 'rm -rf $T' EXIT
check() {
	python3 - "$1" $T/t23_ccm_sort.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
d = s.index('\nint32_t tisp_ccm_sort_ct_list(int32_t *ct_list)\n{') + 1
open(sys.argv[2], 'w').write(s[d:s.index('\n}\n', d) + 3])
PY
	gcc -O1 -w -I$T -o $T/h t23_ccm_sort_host.c -lz || { echo "FAIL: T23 tisp_ccm_sort_ct_list differs from the vendor (does not build on the host)"; return 1; }
	python3 t23_ccm_sort_cases.py 2000 1531 | timeout 60 $T/h > $T/got.txt || { echo "FAIL: T23 tisp_ccm_sort_ct_list differs from the vendor (crash or endless loop)"; return 1; }
	cmp -s $T/got.txt t23_ccm_sort_vendor.crc || { echo "FAIL: T23 tisp_ccm_sort_ct_list differs from the vendor ($(diff $T/got.txt t23_ccm_sort_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t23_ccm_sort: PASS ($(wc -l < t23_ccm_sort_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	# the unmutated source must pass first: a crashing harness "kills" every mutant
	check $SRC > $T/base.log 2>&1 || { echo "FAIL: unmutated source does not pass"; cat $T/base.log; exit 1; }
	n=0
	while read -r m; do
		sed "$m" $SRC > $T/m.c
		cmp -s $SRC $T/m.c && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.c > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not run: $m"; cat $T/mut.log; exit 1; }
		n=$((n + 1))
	done < t23_ccm_sort_mutations.txt
	echo "t23_ccm_sort: $n/$n mutations killed"
else
	check $SRC
fi
