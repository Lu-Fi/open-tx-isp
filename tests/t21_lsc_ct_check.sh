#!/bin/sh
# openimp #539 (de-lift worker Z): the rewritten T21 jz_isp_lsc_ct (L_jz_isp_lsc_ct in
# driver/t21/tx_isp_t21_adr_oem.inc) matches the vendor tx-isp-t21.ko 0x17708 on the states of t21_lsc_ct_cases.py
# (CT zones with ties on every point, the 300 K blend gate, gain-change gate, all mesh_scale values, LUT sizes
# 0..31, gain unpacking and register packing).  t21_lsc_ct_vendor.crc = frozen vendor results
# (tools/ko_emu/oracle_t21_lsc_ct.py --freeze, which also proves the compiled MIPS object against the vendor in
# Unicorn).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t21_lsc_ct_cases.py 3000 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t21_lsc_ct.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
a = s.index('/*\n * OEM jz_isp_lsc_ct (vendor')
open(sys.argv[2], 'w').write(s[a:s.index('\n}\n', s.index('static noinline uint64_t L_jz_isp_lsc_ct(', a)) + 3])
PY
	gcc -O1 -w -no-pie -I$T -o $T/h t21_lsc_ct_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t21_lsc_ct_vendor.crc || { echo "FAIL: T21 jz_isp_lsc_ct differs from the vendor ($(diff $T/got.txt t21_lsc_ct_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t21_lsc_ct: PASS ($(wc -l < t21_lsc_ct_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	while read -r m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
	done <<'EOM'
s/now_ct - last : last - now_ct) < 300 \&\& gain_no_change/now_ct - last : last - now_ct) <= 300 \&\& gain_no_change/
s/\telse if (now_ct > pt\[1\])/\telse if (now_ct >= pt[1])/
s/\t\t\tstep = 64;/\t\t\tstep = 32;/
s/L_jz_isp_lsc_interpolate, now_ct, pt\[3\], pt\[2\],/L_jz_isp_lsc_interpolate, now_ct, pt[2], pt[3],/
s/system_reg_write(((i \/ 3) + 3072) \* 8 + 4,/system_reg_write(((i \/ 3) + 3073) * 8 + 4,/
s/g\[2 \* k + 1\] = (w\[k\] >> 8) \& 0xff;/g[2 * k + 1] = (w[k] >> 7) \& 0xff;/
s/} else if (lsc_change_flag_last == zone \&\& gain_no_change) {/} else if (lsc_change_flag_last == zone) {/
s/\t\t\tisp_printf(2, t21_lsc_mesh_scale_msg);/\t\t\tbreak;/
EOM
	echo "t21_lsc_ct: 8/8 mutations killed"
else
	check $SRC
fi
