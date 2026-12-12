#!/bin/sh
# openimp #539 (de-lift worker Z5): the rewritten T23 Tiziano_ae0_fpga (LA_Tiziano_ae0_fpga in
# driver/t23/tx_isp_t23_ae_oem.inc) matches the vendor tx-isp-t23.ko 0x47124 on the states of t23_ae0_fpga_cases.py
# (band-weight selection by p[0] / mode word, histogram tails, highlight lift with ramp and split point, the words
# handed to ae0_weight_mean2 and ae0_tune2).  t23_ae0_fpga_vendor.crc = frozen vendor results
# (tools/ko_emu/oracle_t23_ae0_fpga.py --freeze, which also proves the compiled MIPS object against the vendor in
# Unicorn with every vendor instruction run).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_ae_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t23_ae0_fpga_cases.py 2000 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t23_ae0_fpga.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
d = s.index('/*\n * OEM Tiziano_ae0_fpga (vendor tx-isp-t23.ko 0x47124')
e = s.index('static noinline uint64_t LA_Tiziano_ae0_fpga(uint32_t r_a0, uint32_t r_a1, uint32_t r_a2, uint32_t r_a3, uint32_t csp)\n{', d)
open(sys.argv[2], 'w').write(s[d:s.index('\n}\n', e) + 3])
PY
	gcc -O1 -w -no-pie -I$T -o $T/h t23_ae0_fpga_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t23_ae0_fpga_vendor.crc || { echo "FAIL: T23 Tiziano_ae0_fpga differs from the vendor ($(diff $T/got.txt t23_ae0_fpga_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t23_ae0_fpga: PASS ($(wc -l < t23_ae0_fpga_vendor.crc) states)"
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
	done < t23_ae0_fpga_mutations.txt
	echo "t23_ae0_fpga: $n/$n mutations killed"
else
	check $SRC
fi
