#!/bin/sh
# check_dn_vis_1162.sh [repo]   (Lu-Fi/openimp#1162, oimp_dn_plus)
# The visible-light figure must stay an observer that is off by default: dn_vis has no initialiser, the only call
# sits behind the dn_vis gate after the stock zone loop (stats read-only), the core never writes its inputs, and
# the state lives in its own sections (check-soc t31: only Tiziano_awb_fpga changes).
R=${1:-$(dirname "$0")/..}; fail=0
chk() { grep -q -- "$2" "$R/$1" || { echo "FAIL $1: missing: $2"; fail=1; }; }
nochk() { ! grep -q -- "$2" "$R/$1" || { echo "FAIL $1: must not contain: $2"; fail=1; }; }
T31=driver/t31/tx_isp_tuning.c; H=driver/common/tx_isp_dn_vis.h
chk $T31 'static unsigned int dn_vis OIMP_DNV_BSS;'
nochk $T31 'dn_vis\( OIMP_DNV_BSS\)\? = [1-9]'
chk $T31 '	if (unlikely(ACCESS_ONCE(dn_vis)))	/\* #1162 oimp_dn_plus observer'
[ "$(grep -c 't31_dn_vis_frame(stats_r' "$R/$T31")" = 1 ] || { echo "FAIL $T31: t31_dn_vis_frame must have exactly one call site"; fail=1; }
chk $H 'const unsigned int \*r, const unsigned int \*g, const unsigned int \*b, const unsigned int \*pix,'
gcc -O1 -Wall -Wextra -Werror -fsyntax-only -x c "$R/$H" || fail=1
[ $fail = 0 ] && echo "check_dn_vis_1162: PASS" || { echo "check_dn_vis_1162: FAIL"; exit 1; }
