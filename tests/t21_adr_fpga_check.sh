#!/bin/sh
# openimp #539: the readable T21 Tiziano_adr_fpga (L_Tiziano_adr_fpga in driver/t21/tx_isp_t21_adr_oem.inc, the ADR
# tone-curve computation) gives the vendor's output arrays (tx-isp-t21.ko 0x132e0) on the states of
# t21_adr_fpga_cases.py.  t21_adr_fpga_vendor.crc = frozen vendor results (tools/ko_emu/oracle_t21_adr_fpga.py
# --freeze, which also proves the compiled MIPS object against the vendor in Unicorn); "skip" lines = states where
# the vendor result is undefined (division by zero, subsection bin index outside the bins, knot[-1]).
# --mutate: every source mutation must be reported.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
N=$(wc -l < t21_adr_fpga_vendor.crc)
python3 t21_adr_fpga_cases.py "$N" 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t21_adr_fpga.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
def cut(start, fn=None):
    a = s.index(start); return s[a:s.index('\n}\n', s.index(fn, a) if fn else a) + 3]
def line(start):
    a = s.index(start); return s[a:s.index('\n', a) + 1]
open(sys.argv[2], 'w').write('\n'.join([
    line('static const uint8_t oem_rodata['),
    cut('static __always_inline uint32_t t21_lift_call5('),
    cut('static uint64_t L_tisp_math_exp2(uint32_t x, uint32_t q_in'),
    cut('static __attribute__((optimize("O2"))) uint64_t L_fix_point_div_32(uint32_t r_a0'),
    cut('static __attribute__((optimize("O2"))) uint64_t L_fix_point_mult2_32('),
    cut('/* Q-format helpers of the stock math library (lifted), q = fraction bits. */', 'static noinline uint64_t L_subsection_map('),
    cut('/*\n * Inverse of the ADR curve', 'static noinline uint64_t L_subsection('),
    cut('static inline int32_t t21_adr_div(', 'static uint64_t L_Tiziano_adr_fpga(')]))
PY
	gcc -O1 -fwrapv -w -no-pie -I$T -o $T/h t21_adr_fpga_host.c -lz
	$T/h t21_adr_fpga_vendor.crc < $T/cases.txt > $T/got.txt || { echo "FAIL: T21 Tiziano_adr_fpga host run failed (differs from the vendor guard)"; return 1; }
	bad=$(paste $T/got.txt t21_adr_fpga_vendor.crc | awk '$1 != $2' | wc -l)
	[ "$(wc -l < $T/got.txt)" = "$N" ] && [ "$bad" = 0 ] ||
		{ echo "FAIL: T21 Tiziano_adr_fpga differs from the vendor ($bad states)"; return 1; }
	echo "t21_adr_fpga: PASS ($(grep -vc skip t21_adr_fpga_vendor.crc) states vendor-equal, $(grep -c skip t21_adr_fpga_vendor.crc) undefined vendor states skipped)"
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
	done < t21_adr_fpga_mutants.txt
	echo "t21_adr_fpga: $k/$k mutations killed"
else
	check $SRC
fi
