#!/bin/sh
# openimp #539 (de-lift worker Z): the rewritten T21 tiziano_ae_set_hardware_param (L_tiziano_ae_set_hardware_param in
# driver/t21/tx_isp_t21_adr_oem.inc) matches the vendor tx-isp-t21.ko 0x2cfdc on the states of t21_ae_hw_cases.py
# (first-call zone/weight registers 0x704..0x724, control word 0x728 with word 35 on and around 255).  t21_ae_hw_vendor.crc = frozen vendor results
# (tools/ko_emu/oracle_t21_ae_hw.py --freeze, which also proves the compiled MIPS object against the vendor in
# Unicorn).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t21_ae_hw_cases.py 2000 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t21_ae_hw.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
a = s.index('/* Four AE parameter words packed into one register word')
open(sys.argv[2], 'w').write(s[a:s.index('\n}\n', s.index('static noinline uint64_t L_tiziano_ae_set_hardware_param(', a)) + 3])
PY
	gcc -O1 -w -no-pie -I$T -o $T/h t21_ae_hw_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t21_ae_hw_vendor.crc || { echo "FAIL: T21 tiziano_ae_set_hardware_param differs from the vendor ($(diff $T/got.txt t21_ae_hw_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t21_ae_hw: PASS ($(wc -l < t21_ae_hw_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	while read -r m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
	done <<'EOM'
s/\tif (thr < 255)$/\tif (thr <= 255)/
s/ctl |= ((thr << 1) \/ 3) << 8;/ctl |= ((thr << 1) \/ 4) << 8;/
s/system_reg_write(0x704, p\[3\] << 28 | p\[2\] << 16 | p\[0\] | p\[1\] << 12);/system_reg_write(0x704, p[3] << 28 | p[2] << 16 | p[0] | p[1] << 8);/
s/\treturn p\[3\] << 24 | p\[2\] << 16 | p\[0\] | p\[1\] << 8;/\treturn p[2] << 24 | p[3] << 16 | p[0] | p[1] << 8;/
EOM
	echo "t21_ae_hw: 4/4 mutations killed"
else
	check $SRC
fi
