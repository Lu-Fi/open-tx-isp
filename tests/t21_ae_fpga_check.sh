#!/bin/sh
# openimp #539 (de-lift worker Z2): the rewritten T21 ae_weight_mean2 and Tiziano_ae_fpga (L_ae_weight_mean2,
# L_Tiziano_ae_fpga in driver/t21/tx_isp_t21_adr_oem.inc) match the vendor tx-isp-t21.ko 0x2a164 / 0x2baf0 on the
# states of t21_ae_fpga_cases.py (zone grids and sizes, band counts, ROI / zone weights, pixel-weight mode on / off,
# split points around 255, every band-weight mode, histogram tails, highlight lift).  t21_ae_fpga_vendor.crc =
# frozen vendor results (tools/ko_emu/oracle_t21_ae_fpga.py --freeze, which also proves the compiled MIPS object
# against the vendor in Unicorn).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t21_ae_fpga_cases.py 2000 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t21_ae_fpga.inc <<'PY'
import sys
s = open(sys.argv[1]).read(); out = []
for f in ("L_ae_weight_mean2", "L_Tiziano_ae_fpga"):
    d = s.index('static uint64_t %s(uint32_t r_a0, uint32_t r_a1, uint32_t r_a2, uint32_t r_a3, uint32_t csp)\n{' % f)
    out.append(s[d:s.index('\n}\n', d) + 3])
open(sys.argv[2], 'w').write("\n".join(out))
PY
	gcc -O1 -w -no-pie -I$T -o $T/h t21_ae_fpga_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t21_ae_fpga_vendor.crc || { echo "FAIL: T21 ae_weight_mean2 / Tiziano_ae_fpga differ from the vendor ($(diff $T/got.txt t21_ae_fpga_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t21_ae_fpga: PASS ($(wc -l < t21_ae_fpga_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	n=0
	while read -r m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differ from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
		n=$((n + 1))
	done <<'EOM'
s/uint32_t bsum = w_hi \* hi\[z\] + w_lo \* lo\[z\] + mid\[z\];/uint32_t bsum = w_lo * hi[z] + w_hi * lo[z] + mid[z];/
s/if (pw_attr\[9\] != 0 \&\& pw_mode\[1\] != 1) {/if (pw_attr[9] != 0) {/
s/(uint32_t)L_AePweightCalculate(qp, c_mid, cnt, split_hi - 1 - split_lo, T21_VA(pw_frame)) +/(uint32_t)L_AePweightCalculate(qp, c_mid, cnt, split_hi - split_lo, T21_VA(pw_frame)) +/
s/pw = (((uint32_t)L_fix_point_mult2_32(qp, p, p, 0, 0) >> q) >> 2) + 1;/pw = (((uint32_t)L_fix_point_mult2_32(qp, p, p, 0, 0) >> q) >> 1) + 1;/
s/^\t\*wmean = mean ? mean : 1;/\t*wmean = mean;/
s/roi0_area += area \* roi0_w\[z\];/roi0_area += area * roi1_w[z];/
s/out_ratio\[0\] = (uint32_t)L_fix_point_div_32(qp, hi_w << q, total << q, 0, 0);/out_ratio[0] = (uint32_t)L_fix_point_div_32(qp, lo_w << q, total << q, 0, 0);/
s/yz\[15 \* i + j\] = mean;/yz[cols * i + j] = mean;/
s/} else if (p\[0\] == 1 || mode\[3\] == 2) {/} else if (p[0] == 1 || mode[3] == 3) {/
s/for (k = p\[1\]; k < 256; k++)/for (k = p[1]; k < 255; k++)/
s/^\t\tif (split < 255)$/\t\tif (split <= 255)/
s/uint32_t ramp = p\[6\] == 0 ? 1 : p\[6\] < 33 ? p\[6\] : 32;/uint32_t ramp = p[6] == 0 ? 1 : p[6] < 34 ? p[6] : 32;/
s/wmean = (acc + area) \* wmean \/ area;/wmean = acc * wmean \/ area;/
s/tn_stk\[21\] = tail_lo;/tn_stk[21] = tail_hi;/
EOM
	echo "t21_ae_fpga: $n/$n mutations killed"
else
	check $SRC
fi
