#!/bin/sh
# openimp #539 (de-lift worker Z3): the rewritten T21 ae_tune2 (L_ae_tune2 and the t21_fp_* 64-bit helper wrappers
# in driver/t21/tx_isp_t21_adr_oem.inc) matches the vendor tx-isp-t21.ko 0x2a880 on the states of
# t21_ae_tune2_cases.py (stable / unstable / other stat[1], rise and fall steps, minimum step, auto / manual / off
# exposure split, anti-flicker modes, scene modes, saturation count).  t21_ae_tune2_vendor.crc = frozen vendor
# results (tools/ko_emu/oracle_t21_ae_tune2.py --freeze, which also proves the compiled MIPS object against the
# vendor in Unicorn with every vendor instruction run).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t21_ae_tune2_cases.py 2000 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t21_ae_tune2.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
d = s.index('/* o32 calls of the 64-bit fixed-point helpers')
e = s.index('static uint64_t L_ae_tune2(uint32_t exp_va, uint32_t ev_list_va, uint32_t unused, uint32_t at_list_va, uint32_t stack_va)\n{', d)
open(sys.argv[2], 'w').write(s[d:s.index('\n}\n', e) + 3])
PY
	gcc -O1 -w -no-pie -I$T -I../driver/t21 -o $T/h t21_ae_tune2_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t21_ae_tune2_vendor.crc || { echo "FAIL: T21 ae_tune2 differs from the vendor ($(diff $T/got.txt t21_ae_tune2_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t21_ae_tune2: PASS ($(wc -l < t21_ae_tune2_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	n=0
	while read -r m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
		n=$((n + 1))
	done < t21_ae_tune2_mutations.txt
	echo "t21_ae_tune2: $n/$n mutations killed"
else
	check $SRC
fi
