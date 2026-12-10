#!/bin/sh
# check_t32_awb_plus_1341.sh [driver] [--mutate]   (Lu-Fi/openimp#1341)
# oimp_awb_plus awb_sat_weight on T32 / T33: default 0 (vendor), the patch word is par word 3438 as both vendor
# sat_weight ports read it, both AWB units patch around the frame and restore, both Kbuilds build the parameter unit.
d=${1:-$(dirname "$0")/../driver}
if [ "$2" = --mutate ] || [ "$1" = --mutate ]; then
	[ "$1" = --mutate ] && d=$(dirname "$0")/../driver
	self=$0; n=0; bad=0
	for m in 's/^unsigned int awb_sat_weight;/unsigned int awb_sat_weight = 1;/' ; do
		t=$(mktemp -d); cp -r "$d" "$t"/driver; sed -i "$m" "$t/driver/t32/tx_isp_t32_awb_plus.c"
		n=$((n + 1)); sh "$self" "$t/driver" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation $n not caught"; bad=1; }; rm -rf "$t"
	done
	for f in t32/tx_isp_t32_awbc.c t33/tx_isp_t33_awbc.c; do
		t=$(mktemp -d); cp -r "$d" "$t"/driver; sed -i '/t32_awb_plus_leave/d' "$t/driver/$f"
		sh "$self" "$t/driver" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation leave $f not caught"; bad=1; }; rm -rf "$t"
	done
	t=$(mktemp -d); cp -r "$d" "$t"/driver; sed -i 's/tx_isp_t33_awb_plus.o/tx_isp_t33_dn_vis.o/' "$t/driver/t33/Kbuild"
	sh "$self" "$t/driver" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation kbuild not caught"; bad=1; }; rm -rf "$t"
	[ $bad -eq 0 ] && echo "check_t32_awb_plus_1341: mutations caught"
	exit $bad
fi
fail=0
no() { echo "check_t32_awb_plus_1341: $1"; fail=1; }
h=$d/t32/tx_isp_t32_awb_plus.h
for f in "$h" "$d/t32/tx_isp_t32_awb_plus.c" "$d/t32/tx_isp_t32_awbc.c" "$d/t33/tx_isp_t33_awbc.c" "$d/t33/tx_isp_t33_awb_plus.c" "$d/t32/Kbuild" "$d/t33/Kbuild" "$d/t32/tx_isp_t32_awb.h" "$d/t32/tx_isp_t33_awbL.h"; do [ -f "$f" ] || { echo "missing $f" >&2; exit 2; }; done
grep -q '^unsigned int awb_sat_weight;$' "$d/t32/tx_isp_t32_awb_plus.c" || no "default is not 0 (vendor)"
grep -q 'T32_AWB_AT(3438, u16 sat_mode)' "$d/t32/tx_isp_t32_awb.h" || no "sat_mode is not par word 3438"
grep -q 't33_aL_r16(par, 3438)' "$d/t32/tx_isp_t33_awbL.h" || no "T33 sat_weight does not read word 3438"
for c in t32/tx_isp_t32_awbc.c t33/tx_isp_t33_awbc.c; do
	grep -q 't32_awb_plus_enter(ai.a.par, ACCESS_ONCE(awb_sat_weight)' "$d/$c" || no "enter missing in $c"
	grep -q 't32_awb_plus_leave(ai.a.par, satw_on, satw_save)' "$d/$c" || no "leave missing in $c"
done
grep -q 'tx_isp_t32_awb_plus.o' "$d/t32/Kbuild" || no "T32 Kbuild"
grep -q 'tx_isp_t33_awb_plus.o' "$d/t33/Kbuild" || no "T33 Kbuild"
[ $fail -eq 0 ] && echo "check_t32_awb_plus_1341: ok"
exit $fail
