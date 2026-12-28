#!/bin/sh
# openimp #539 (de-lift worker Z4): the rewritten T23 ae0_tune2 (LA_ae0_tune2 and the t23_fp_* 64-bit helper wrappers
# in driver/t23/tx_isp_t23_ae_oem.inc) matches the vendor tx-isp-t23.ko 0x457e0 on the states of
# t23_ae0_tune2_cases.py (list scaling, luma history, stable / unstable / other stat[1], rise and fall steps, minimum
# step, auto split with and without anti-flicker steps, the seven manual it / ag / dg combinations and invalid control
# words, 64-bit EV, scene modes, saturation count).  t23_ae0_tune2_vendor.crc = frozen vendor results
# (tools/ko_emu/oracle_t23_ae0_tune2.py --freeze, which also proves the compiled MIPS object against the vendor in
# Unicorn with every vendor instruction run).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_ae_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t23_ae0_tune2_cases.py 2000 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t23_ae0_tune2.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
d = s.index('/* o32 calls of the 64-bit fixed-point helpers: q in a0, x in a2:a3, y (and z) on the stack (openimp #539) */')
e = s.index('static noinline uint64_t LA_ae0_tune2(uint32_t r_a0, uint32_t r_a1, uint32_t r_a2, uint32_t r_a3, uint32_t csp)\n{', d)
open(sys.argv[2], 'w').write(s[d:s.index('\n}\n', e) + 3])
PY
	gcc -O1 -w -no-pie -I$T -I../driver/t23 -o $T/h t23_ae0_tune2_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t23_ae0_tune2_vendor.crc || { echo "FAIL: T23 ae0_tune2 differs from the vendor ($(diff $T/got.txt t23_ae0_tune2_vendor.crc | grep -c '^<') states)"; return 1; }
	# openimp #1389 (beyond vendor): _nodes_num read through the clamp, clamp 1..119 for the 120-word _deflick_lut
	grep -q 'uint32_t nodes = t23_ae_dfk_nodes(\*(const uint32_t \*)(uintptr_t)arg\[17\]);' $T/t23_ae0_tune2.inc &&
		grep -q 'static uint8_t oem__deflick_lut\[480\]' ../driver/t23/tx_isp_t23_ae_oem.inc ||
		{ echo "FAIL: T23 ae0_tune2 differs from the vendor guard: _nodes_num not clamped (#1389)"; return 1; }
	printf '#include <stdint.h>\n#include <stdio.h>\n#define T23_AE_DFK_LUT_WORDS 120u\n' > $T/n.c
	sed -n '/^static uint32_t t23_ae_dfk_nodes(uint32_t nodes)$/,/^}$/p' $T/t23_ae0_tune2.inc >> $T/n.c
	printf 'int main(void) { printf("%%u %%u %%u %%u %%u\\n", t23_ae_dfk_nodes(0), t23_ae_dfk_nodes(1), t23_ae_dfk_nodes(119), t23_ae_dfk_nodes(120), t23_ae_dfk_nodes(0xffffffffu)); return 0; }\n' >> $T/n.c
	gcc -w -o $T/n $T/n.c && [ "$($T/n)" = "1 1 119 119 119" ] ||
		{ echo "FAIL: T23 ae0_tune2 differs from the vendor guard: _nodes_num clamp wrong (#1389)"; return 1; }
	echo "t23_ae0_tune2: PASS ($(wc -l < t23_ae0_tune2_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	n=0
	while read -r m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
		n=$((n + 1))
	done < t23_ae0_tune2_mutations.txt
	echo "t23_ae0_tune2: $n/$n mutations killed"
else
	check $SRC
fi
