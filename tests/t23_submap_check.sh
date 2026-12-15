#!/bin/sh
# openimp #1435 (beyond vendor, user OK 2026-12-15): states where the vendor read knot[-1] are listed with our knot-0 result in t23_submap_1435.txt (crc_cmp_1435.py).
# openimp #539 (de-lift worker Z5): the rewritten T23 subsection_map (LD_subsection_map in
# driver/t23/tx_isp_t23_adr_oem.inc) matches the vendor tx-isp-t23.ko 0x2a390 on the states of t23_submap_cases.py
# (nearest-bin mean index, int16 knot curve incl. below the first / above the last knot, gain blend, mode word).
# t23_submap_vendor.crc = frozen vendor results (tools/ko_emu/oracle_t23_submap.py --freeze, which also proves the
# compiled MIPS object against the vendor in Unicorn with every vendor instruction run).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
check() {
	python3 - "$1" $T/t23_submap.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
d = s.index('/*\n * OEM subsection_map (vendor tx-isp-t23.ko 0x2a390')
e = s.index('static noinline uint64_t LD_subsection_map(uint32_t value, uint32_t base, uint32_t gain, uint32_t knot_x_addr, uint32_t csp)\n{', d)
open(sys.argv[2], 'w').write(s[d:s.index('\n}\n', e) + 3])
PY
	gcc -O1 -w -fwrapv -no-pie -I$T -o $T/h t23_submap_host.c -lz
	python3 t23_submap_cases.py 2000 539 | $T/h > $T/got.txt
	python3 crc_cmp_1435.py $T/got.txt t23_submap_vendor.crc t23_submap_1435.txt "T23 subsection_map" || return 1
	echo "t23_submap: PASS ($(wc -l < t23_submap_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	# the unmutated source must pass first: a crashing harness "kills" every mutant (Z5 2026-12-12)
	check $SRC > $T/base.log 2>&1 || { echo "FAIL: unmutated source does not pass"; cat $T/base.log; exit 1; }
	n=0
	while read -r m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
		n=$((n + 1))
	done < t23_submap_mutations.txt
	echo "t23_submap: $n/$n mutations killed"
else
	check $SRC
fi
