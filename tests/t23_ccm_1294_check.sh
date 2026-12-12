#!/bin/sh
# openimp #1294: jz_isp_ccm (T23) matches the vendor tx-isp-t23.ko 0x230f8 on 4000 generated states (saturation
# interpolation with the divide, EV and CT gates, call order and arguments, state after). t23_ccm_1294_vendor.txt is the
# frozen Unicorn result of the vendor function (t23_ccm_1294_gen.py). --mutate: guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_core.c
T=$(mktemp -d); trap 'rm -rf $T' EXIT
check() {
	python3 - "$1" $T/jz_ccm.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
a = s.index('/*\n * CCM event gate state: the cached EV')
b = s.index('\n}\n', s.index('int32_t jz_isp_ccm(void)\n{')) + 3
open(sys.argv[2], 'w').write(s[a:b])
PY
	grep -q 'int32_t reg_params\[9\];' $T/jz_ccm.inc && grep -q 'int32_t matrix\[9\];' $T/jz_ccm.inc || { echo "FAIL: matrices are not 9 words"; return 1; }
	gcc -O1 -w -I$T -I. -o $T/h t23_ccm_1294_host.c
	$T/h < t23_ccm_1294_cases.txt > $T/got.txt
	cmp -s $T/got.txt t23_ccm_1294_vendor.txt || { echo "FAIL: jz_isp_ccm differs from the vendor"; return 1; }
	echo "t23_ccm_1294: PASS (4000 states)"
}
if [ "$1" = "--mutate" ]; then
	for m in 's/sat = sat_hi < sat_lo ? sat_lo - num \/ den : sat_lo + num \/ den;/sat = sat_hi < sat_lo ? sat_lo - num : sat_lo + num;/' \
		's/> state->ev_threshold) {/>= state->ev_threshold) {/' \
		's/> state->ct_threshold)$/>= state->ct_threshold)/' \
		's/int32_t reg_params\[9\];/int32_t reg_params[1];/' \
		's/\*(volatile uint32_t \*)&ccm_ev >> 10/400/'; do
		sed "$m" $SRC > $T/m.c
		cmp -s $SRC $T/m.c && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.c >/dev/null 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
	done
	echo "t23_ccm_1294: 5/5 mutations killed"
else
	check $SRC
fi
