#!/bin/sh
# openimp #539 (de-lift worker Z2): the rewritten T21 Tiziano_awb_fpga (L_Tiziano_awb_fpga in
# driver/t21/tx_isp_t21_adr_oem.inc) matches the vendor tx-isp-t21.ko 0xf4ec on the states of t21_awb_fpga_cases.py
# (zone grids, zero red / blue sums, pixel threshold on the edge, scene-change gate on the edge, first frame, CT
# result equal to the last one, all five mf paths with the gain distance on the threshold, manual / scene modes,
# AWB freeze).  t21_awb_fpga_vendor.crc = frozen vendor results (tools/ko_emu/oracle_t21_awb_fpga.py --freeze, which
# also proves the compiled MIPS object against the vendor in Unicorn; 'skip' = zero gain divisor).  --mutate: the
# guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t21_awb_fpga_cases.py 3000 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t21_awb_fpga.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
a = s.index('static __always_inline uint32_t t21_awb_absdiff(')
d = s.index('uint64_t L_Tiziano_awb_fpga(uint32_t r_va, uint32_t g_va, uint32_t b_va, uint32_t pix_va, uint32_t stack_va)\n{', a)
open(sys.argv[2], 'w').write(s[a:s.index('\n}\n', d) + 3])
PY
	gcc -O1 -w -no-pie -I$T -o $T/h t21_awb_fpga_host.c -lz
	$T/h t21_awb_fpga_vendor.crc < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t21_awb_fpga_vendor.crc || { echo "FAIL: T21 Tiziano_awb_fpga differs from the vendor ($(diff $T/got.txt t21_awb_fpga_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t21_awb_fpga: PASS ($(grep -vc skip t21_awb_fpga_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	n=0
	while read -r m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
		n=$((n + 1))
	done <<'EOM'
s/) \/ n < T21_WORDS(_AwbPointPos)\[1\] \&\&/) \/ n <= T21_WORDS(_AwbPointPos)[1] \&\&/
s/if (pix\[z\] <= pix_th) {/if (pix[z] < pix_th) {/
s/mf\[4\] = mf_cur_rg + (uint32_t)((int32_t)(gain_rg - mf_cur_rg) \/ (int32_t)window);/mf[4] = mf_cur_rg + (uint32_t)((int32_t)(gain_rg - mf_rg) \/ (int32_t)window);/
s/^\t\tif (thr < delta \&\& ct_flag != 1) {/\t\tif (thr <= delta \&\& ct_flag != 1) {/
s/gains\[0\] = ((wb_attr\[1\] + 64) \* gains\[0\]) >> 6;/gains[0] = ((wb_attr[1] + 64) * gains[0]) >> 5;/
s/if (wb_attr\[0\] - 1 < 8) {/if (wb_attr[0] - 1 < 9) {/
s/system_reg_write(1544, regs\[1\]);/system_reg_write(1544, regs[0]);/
s/if (mf_step + 1 == window || window == 1) {/if (mf_step + 1 == window) {/
s/^\t\twindow = 1;/\t\twindow = 2;/
s/^\tawb_moa = 0;$/\t;/
s/t21_awb_global_ratio(qp, sum_rg, wb_static\[0\]);/t21_awb_global_ratio(qp, sum_rg, wb_static[1]);/
s/ct_stk\[18\] = T21_VA(\&ct_flag);/ct_stk[18] = T21_VA(\&ct_out[1]);/
EOM
	echo "t21_awb_fpga: $n/$n mutations killed"
else
	check $SRC
fi
