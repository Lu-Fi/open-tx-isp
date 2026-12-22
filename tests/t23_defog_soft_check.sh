#!/bin/sh
# openimp #539: the readable T23 tisp_defog_soft_process (LD_tisp_defog_soft_process in
# driver/t23/tx_isp_t23_adr_oem.inc, the defog block statistics step, with tisp_defog_max_filter3 and
# tisp_defog_img_filter5) gives the vendor's output arrays (tx-isp-t23.ko 0x359f8) on the states of
# t23_defog_soft_cases.py.  t23_defog_soft_vendor.crc = frozen vendor results (tools/ko_emu/oracle_t23_defog_soft.py
# --freeze, which also proves the compiled MIPS object against the vendor in Unicorn); "skip" lines = states where
# the vendor result is undefined (division by zero).  --mutate: every source mutation must be reported.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
N=$(wc -l < t23_defog_soft_vendor.crc)
python3 t23_defog_soft_cases.py "$N" 539 > $T/cases.txt
check() {
	python3 - "$1" ../driver/t23/tx_isp_t23_ae_oem.inc $T/t23_defog_soft.inc <<'PY'
import sys
s = open(sys.argv[1]).read(); ae = open(sys.argv[2]).read()
def cut(start, fn=None):
    a = s.index(start); return s[a:s.index('\n}\n', s.index(fn, a) if fn else a) + 3]
a = ae.index('static const uint8_t oem_rodata[')
open(sys.argv[3], 'w').write('\n'.join([
    ae[a:ae.index('\n', a) + 1],
    cut('#define T23_DEFOG_COLS', 'static noinline uint64_t LD_tisp_defog_soft_process(uint32_t r_a0'),
    cut('static noinline uint64_t LD_tisp_defog_max_filter3(uint32_t r_a0'),
    cut('static noinline uint64_t LD_tisp_defog_img_filter5(uint32_t r_a0')]))
PY
	gcc -O1 -fwrapv -w -no-pie -I$T -o $T/h t23_defog_soft_host.c -lz
	$T/h t23_defog_soft_vendor.crc < $T/cases.txt > $T/got.txt || { echo "FAIL: T23 tisp_defog_soft_process host run failed (differs from the vendor guard)"; return 1; }
	bad=$(paste $T/got.txt t23_defog_soft_vendor.crc | awk '$1 != $2' | wc -l)
	[ "$(wc -l < $T/got.txt)" = "$N" ] && [ "$bad" = 0 ] ||
		{ echo "FAIL: T23 tisp_defog_soft_process differs from the vendor ($bad states)"; return 1; }
	echo "t23_defog_soft: PASS ($(grep -vc skip t23_defog_soft_vendor.crc) states vendor-equal, $(grep -c skip t23_defog_soft_vendor.crc) undefined vendor states skipped)"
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
	done < t23_defog_soft_mutants.txt
	echo "t23_defog_soft: $k/$k mutations killed"
else
	check $SRC
fi
