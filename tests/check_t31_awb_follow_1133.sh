#!/bin/sh
# check_t31_awb_follow_1133.sh [sensor file]: awb_gw_fallback 4 (hold and follow) against the stock T31 detector in scenes
# without white, plus mutants that must be noticed and the wiring of the switch.  Synthetic calibration unless a T31
# sensor file is given (or T31_BIN is set).
BIN=${1:-${T31_BIN:-}}; [ -z "$BIN" ] || BIN=$(realpath "$BIN")
cd "$(dirname "$0")" || exit 2
CC=${CC:-cc}; W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; fail=0
mkdir -p "$W/tests"; cp t31_awb_simd_host_test.c t31_awb_follow_1133_host.c "$W/tests/"
run() {  # $1 = driver directory
	ln -sfn "$1" "$W/driver"
	for i in t31_awb_defs.inc t31_awb_region.inc; do rm -f "$W/tests/$i"; done
	sed -n '/T31_AWB_HOST_DEFS_BEGIN/,/T31_AWB_HOST_DEFS_END/p' "$1/t31/tx_isp_tuning.c" > "$W/tests/t31_awb_defs.inc"
	{ sed -n '/^static uint32_t ISPAWBInterpolation1/,/^static uint32_t __maybe_unused awb_ratio_u8/p' "$1/t31/tx_isp_tuning.c" | sed '$d'
	  sed -n '/^\/\* OEM func_zone_ct_weight/,/T31_AWB_HOST_END/p' "$1/t31/tx_isp_tuning.c"; } > "$W/tests/t31_awb_region.inc"
	$CC -O2 -Wall -Wextra -Werror -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable \
		-Wno-unused-parameter -Wno-sign-compare -o "$W/t" "$W/tests/t31_awb_follow_1133_host.c" || return 2
	"$W/t" ${2:+"$2"} > "$W/out" 2>&1
}
run "$(pwd)/../driver"; r=$?; tail -5 "$W/out"; [ $r = 0 ] || fail=1
[ -z "$BIN" ] || { run "$(pwd)/../driver" "$BIN"; r=$?; tail -5 "$W/out"; [ $r = 0 ] || fail=1; }
n=0
while IFS='|' read -r name expr; do
	n=$((n + 1)); mkdir -p "$W/m$n"; cp -a ../driver/common ../driver/t31 ../driver/include "$W/m$n/" 2>/dev/null
	sed -i "$expr" "$W/m$n/common/tx_isp_awb_follow.h"
	cmp -s ../driver/common/tx_isp_awb_follow.h "$W/m$n/common/tx_isp_awb_follow.h" && { echo "mutant $name did not apply"; fail=1; continue; }
	run "$W/m$n"; r=$?; [ $r = 1 ] && echo "mutant $name noticed" || { echo "mutant $name NOT noticed (rc $r)"; fail=1; }
done <<'M'
no-follow|s/r \* 4 >= n \* 3 \&\& b \* 4 >= m \* 3/0/
weak-off|s/FOLLOW_ENTER\t8U/FOLLOW_ENTER\t0U/;s/^	if (!failed \&\& e >=/	if (!failed || e >=/
always-hold|s/FOLLOW_LEAVE\t16U/FOLLOW_LEAVE\t300U/
newest-point|s/below <= st->ring_n \/ 2 \&\& below + same > st->ring_n \/ 2/i == st->ring_n - 1/
M
g() { grep -q -- "$2" "../$1" || { echo "missing in $1: $2"; fail=1; }; }
g driver/t31/tx_isp_t31_awb_gwfb.h 'if (awb_gw_fallback == 4) {'
g driver/t31/tx_isp_t31_awb_gwfb.h 'awb_zone_rg, awb_zone_bg, awb_zone_pix_cnt,'
g driver/t31/tx_isp_t31_awb_gwfb.c '^unsigned int awb_gw_fallback;'
g driver/t31/tx_isp_tuning.c 'tx_isp_awb_follow_reset(&t31_awb_follow_st);'
[ $fail = 0 ] && echo "check_t31_awb_follow_1133: PASS" || { echo "check_t31_awb_follow_1133: FAIL"; exit 1; }
