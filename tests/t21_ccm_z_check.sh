#!/bin/sh
# openimp #539 (de-lift worker Z): the rewritten T21 jz_isp_ccm (L_jz_isp_ccm in driver/t21/tx_isp_t21_adr_oem.inc)
# matches the vendor tx-isp-t21.ko 0x1a324 on the jz_isp_ccm states of t21_ccm_z_cases.py (EV saturation interpolation
# with the divide, equal knots, EV and CT gates incl. ties, words read after the parameter conversion, matrix/register
# buffer wiring).  t21_ccm_z_vendor.crc = frozen vendor results (tools/ko_emu/oracle_t21_jz_isp_ccm.py --freeze, which
# also proves the compiled MIPS object against the vendor in Unicorn).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t21_ccm_z_cases.py 4000 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t21_ccm.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
a = s.index('static __always_inline uint32_t t21_ccm_absdiff(')
b = s.index('\n}\n', s.index('static uint64_t L_jz_isp_ccm(uint32_t r_a0')) + 3
open(sys.argv[2], 'w').write(s[a:b])
PY
	grep -q 'int32_t reg_params\[9\];' $T/t21_ccm.inc && grep -q 'int32_t matrix\[9\];' $T/t21_ccm.inc || { echo "FAIL: matrices are not 9 words"; return 1; }
	gcc -O1 -w -I$T -o $T/h t21_ccm_z_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t21_ccm_z_vendor.crc || { echo "FAIL: T21 jz_isp_ccm differs from the vendor ($(diff $T/got.txt t21_ccm_z_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t21_ccm_z: PASS ($(wc -l < t21_ccm_z_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	for m in 's/t21_ccm_absdiff(ev, state->last_ev) > state->ev_threshold/t21_ccm_absdiff(ev, state->last_ev) >= state->ev_threshold/' \
		's/sat_lo + num \/ den;/sat_lo + num \/ (den + 1);/' \
		's/\tuint32_t ct = _ct;/\tuint32_t ct = 0;/' \
		's/L_tiziano_ccm_lut_parameter, T21_CCM_PTR(reg_params)/L_tiziano_ccm_lut_parameter, T21_CCM_PTR(matrix)/' \
		's/\t\tsat = sat_list\[8\];/\t\tsat = sat_list[7];/' \
		's/\tstate->force_update = 0;/\tstate->force_update = 2;/'; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; exit 1; }
	done
	echo "t21_ccm_z: 6/6 mutations killed"
else
	check $SRC
fi
