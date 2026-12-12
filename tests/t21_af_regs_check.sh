#!/bin/sh
# openimp #539 (de-lift worker Z): the T21 OEM-layer L_tiziano_af_set_regs runs the C tiziano_af_set_regs of
# driver/t21/tx_isp_t21_recovered.c, and that body matches the vendor tx-isp-t21.ko 0x2e8f8 on the states of
# t21_af_regs_cases.py (zone step even-rounding and fill, 41 register words).  t21_af_regs_vendor.crc = frozen vendor
# results (tools/ko_emu/oracle_t21_af_regs.py --freeze, which also proves our compiled object in Unicorn).
# --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_recovered.c
OEM=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t21_af_regs_cases.py 1000 539 > $T/cases.txt
check() {
	python3 - "$1" "$2" $T/t21_af_regs.inc <<'PY'
import re, sys
s = open(sys.argv[1]).read(); o = open(sys.argv[2]).read()
a = o.index('static noinline uint64_t L_tiziano_af_set_regs('); body = o[a:o.index('\n}\n', a)]
if 'return (uint32_t)tiziano_af_set_regs();' not in body: sys.exit('FAIL: L_tiziano_af_set_regs does not run tiziano_af_set_regs()')
a = s.index('int32_t tiziano_af_set_regs(void)\n{')
open(sys.argv[3], 'w').write(s[a:s.index('\n}\n', a) + 3])
PY
	gcc -O1 -w -no-pie -I$T -o $T/h t21_af_regs_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t21_af_regs_vendor.crc || { echo "FAIL: T21 tiziano_af_set_regs differs from the vendor ($(diff $T/got.txt t21_af_regs_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t21_af_regs: PASS ($(wc -l < t21_af_regs_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	for m in 's/    uint32_t q1 = (p\[12\] - 15) \/ cnt1;/    uint32_t q1 = (p[12] - 14) \/ cnt1;/' \
		's/    if (q2 \& 1)$/    if (q2 \& 2)/' \
		's/    for (i = 0; i < cnt2; i++)$/    for (i = 0; i + 1 < cnt2; i++)/'; do
		sed "$m" $SRC > $T/m.c
		cmp -s $SRC $T/m.c && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.c $OEM > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
	done
	echo "t21_af_regs: 3/3 mutations killed"
else
	check $SRC $OEM
fi
