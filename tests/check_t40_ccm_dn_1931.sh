#!/bin/sh
# check_t40_ccm_dn_1931.sh [--mutate] [driver/t40]   (openimp #1931)
# A T40 day/night switch gives the colour matrix block the values of the new bank like stock tisp_ccm_dn_params_refresh
# (tx-isp-t40.ko 0x704e0): matrix, saturation and the luma blend registers 0xb018 / 0xb01c / 0xb020.  Host run of the real
# functions against the frozen register writes of the stock function (tools/ko_emu/oracle_t40_ccm_dn_1931.py, 40 cases).
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); d=${1:-$H/../driver/t40}; f=$d/tx_isp_t40_recovered.c; n=check_t40_ccm_dn_1931
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
cp "$d/tx_isp_t40_ccm_conv.h" "$d/tx_isp_t40_ccm_chain.h" "$W/" || exit 2
check() {
	{
		awk '/^static const unsigned char .*stMainCcmInterOri_lit\[228\]/{p=1; sub(/const /, "")} p{print} p&&/^};/{exit}' "$1"
		awk '/^int(32|64)_t fix_point_mult2_32\(/&&!/;$/{p=1} p{print} p&&/^}/{exit}' "$1"
	} > "$W/pre.h"
	awk '/^static int32_t (regtrace_ccm_main_init_lit|t40_ccm_dn_params_refresh)\(void\)$/{p=1} p{print} /^}/{p=0}' "$1" > "$W/fn.h"
	# the call the day/night function makes for this block
	awk '/^static int regtrace_t40_refresh_daynight_pipeline\(void\)$/{p=1} p&&/^    if \(regtrace_enable_ccm\)/{b=1} b&&/DN_STEP/{sub(/.*DN_STEP\(/, ""); sub(/\);$/, ";"); print; exit}' "$1" > "$W/call.h"
	[ -s "$W/fn.h" ] && [ -s "$W/call.h" ] && ${CC:-cc} -w -O1 -fno-strict-aliasing -static -no-pie -fno-pie -I"$W" -o "$W/t" "$H/t40_ccm_dn_1931_host.c" 2> "$W/err" || { head -3 "$W/err"; return 1; }
	timeout 60 "$W/t" "$H/t40_ccm_dn_1931_vendor.txt"
}
check "$f" || { echo "$n: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	k=0
	while IFS= read -r m; do
		sed "$m" "$f" > "$W/m.c"; cmp -s "$f" "$W/m.c" && { echo "$n: mutation did not apply: $m"; exit 1; }
		if check "$W/m.c" > /dev/null 2>&1; then echo "$n: mutant not caught: $m"; exit 1; fi
		k=$((k + 1))
	done <<'M'
s/REGTRACE_T40_DN_STEP(t40_ccm_dn_params_refresh())/REGTRACE_T40_DN_STEP(regtrace_ccm_main_init_lit())/
s/^\( *\*(uint8_t \*)(uintptr_t)pstMainCcmOri_lit\[2\] = \)1;/\10;/
s/if (stMainCcmOuter_lit && pstMainCcmOri_lit\[2\])/if (!stMainCcmOuter_lit \&\& pstMainCcmOri_lit[2])/
s/^        \*flag = 0;/        *flag = 1;/
s/nbuf + 0x10528U);/nbuf + 0x1052cU);/
M
	echo "$n: $k mutants caught"
fi
echo "$n: OK"
