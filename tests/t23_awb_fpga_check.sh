#!/bin/sh
# openimp #1377 (worker Z): the rewritten T23 Tiziano_awb_fpga (t23_awb_fpga in driver/t23/tx_isp_t23_core.c) matches
# the vendor tx-isp-t23.ko 0x1ec9c on the states of t23_awb_fpga_cases.py (zone ratios, globals, zone attribute bytes,
# pixel-threshold mask, scene-change gate, CT history and the gain step update).  t23_awb_fpga_vendor.crc = frozen
# vendor results (tools/ko_emu/oracle_t23_awb_fpga.py --freeze, which also proves the compiled MIPS object).  Also:
# no store of the AWB path goes through the .bss placeholder ivdc_threshold_line any more.  --mutate: must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_core.c
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t23_awb_fpga_cases.py 2000 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t23_awb_fpga.inc <<'PY'
import re, sys
s = open(sys.argv[1]).read()
a = s.index('static __always_inline uint32_t t23_awb_absdiff(')
b = s.index('\n}\n', s.index('int32_t t23_awb_fpga(const uint32_t *f, const uint32_t *c)', a)) + 3
body = s[a:b]
if 'ivdc_threshold_line' in re.sub(r'/\*.*?\*/', '', body, flags=re.S): sys.exit('FAIL: t23_awb_fpga uses ivdc_threshold_line')
if 'Tiziano_awb_fpga)(' in s: sys.exit('FAIL: the lifted Tiziano_awb_fpga call is back')
open(sys.argv[2], 'w').write(body)
PY
	gcc -O1 -w -no-pie -I$T -o $T/h t23_awb_fpga_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t23_awb_fpga_vendor.crc || { echo "FAIL: T23 Tiziano_awb_fpga differs from the vendor ($(diff $T/got.txt t23_awb_fpga_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t23_awb_fpga: PASS ($(wc -l < t23_awb_fpga_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	n=0
	while read -r m; do
		sed "$m" $SRC > $T/m.c
		cmp -s $SRC $T/m.c && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.c > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
		n=$((n + 1))
	done <<'EOM'
s/\t\tif (pix\[z\] <= pix_th) {/\t\tif (pix[z] < pix_th) {/
s/\t\t\tw = k + 1;/\t\t\tw = k + 2;/
s/\tthr = tol_en ? tol_th : tol_default;/\tthr = tol_en ? tol_default : tol_th;/
s/\t\t\tzone_attr\[225 + a\] = (uint8_t)(g\[z\] \/ pix\[z\]);/\t\t\tzone_attr[225 + a] = (uint8_t)(r[z] \/ pix[z]);/
s/\t\tif (window == mf_step + 1 || window == 1) {/\t\tif (window == mf_step + 1) {/
s/(uint32_t)awb_rg_global, wb_static\[0\]) >> (q \& 63));/(uint32_t)awb_rg_global, wb_static[0]) >> ((q + 1) \& 63));/
s/\/ n < ((const uint32_t \*)(void \*)_AwbPointPos)\[1\] \&\&/\/ n <= ((const uint32_t *)(void *)_AwbPointPos)[1] \&\&/
EOM
	echo "t23_awb_fpga: $n/$n mutations killed"
else
	check $SRC
fi
