#!/bin/sh
# openimp #539 (de-lift worker Z): the rewritten T21 JZ_Isp_Awb (L_JZ_Isp_Awb in
# driver/t21/tx_isp_t21_adr_oem.inc) matches the vendor tx-isp-t21.ko 0xfeb0 on the states of t21_awb_cases.py
# (AWB EV on and around the three _awb_mode bounds, both parameter blocks, the by-value stack words for
# Tiziano_awb_fpga, low-light register switch with AWB freeze, CT event).  t21_awb_vendor.crc = frozen vendor results
# (tools/ko_emu/oracle_t21_awb.py --freeze, which also proves the compiled MIPS object against the vendor in
# Unicorn).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t21_awb_cases.py 3000 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t21_awb.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
a = s.index('#define T21_WORDS(obj)')
open(sys.argv[2], 'w').write(s[a:s.index('\n}\n', s.index('static noinline uint64_t L_JZ_Isp_Awb(', a)) + 3])
PY
	gcc -O1 -w -no-pie -I$T -o $T/h t21_awb_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t21_awb_vendor.crc || { echo "FAIL: T21 JZ_Isp_Awb differs from the vendor ($(diff $T/got.txt t21_awb_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t21_awb: PASS ($(wc -l < t21_awb_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	while read -r m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
	done <<'EOM'
s/\tif (ev < mode\[0\] << 10) {/\tif (ev <= mode[0] << 10) {/
s/\tctd\[5\] = par\[3\];/\tctd[5] = par[2];/
s/\tmemcpy(\&stk\[10\], ctd, 60);/\tmemcpy(\&stk[10], ctd, 56);/
s/system_reg_write(2088, lowlight\[1\] << 16 | lowlight\[0\]);/system_reg_write(2088, lowlight[0] << 16 | lowlight[1]);/
s/\t} else if (\*lowlight_on == 1) {/\t} else if (*lowlight_on != 0) {/
s/\tevent\[2\] = 8;/\tevent[2] = 9;/
s/\tif ((mode\[2\] << 10) < ev) {/\tif ((mode[2] << 10) <= ev) {/
EOM
	echo "t21_awb: 7/7 mutations killed"
else
	check $SRC
fi
