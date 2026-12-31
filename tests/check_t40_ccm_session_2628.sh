#!/bin/sh
# check_t40_ccm_session_2628.sh [--mutate] [driver/t40]   (openimp #2628)
# Every ISP session writes the luma blend registers 0xb018 / 0xb01c / 0xb020 of the T40 colour matrix block, not only the first
# one after a module load (beyond vendor: stock tisp_ccm_main_init 0x6ffd8 clears its flag byte at 0x7010c for good).
# Host run of the real CCM step of the block init, three sessions with cleared registers.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); d=${1:-$H/../driver/t40}; f=$d/tx_isp_t40_recovered.c; n=check_t40_ccm_session_2628
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
cp "$d/tx_isp_t40_ccm_conv.h" "$d/tx_isp_t40_ccm_chain.h" "$W/" || exit 2
build() {
	{
		awk '/^static const unsigned char .*stMainCcmInterOri_lit\[228\]/{p=1; sub(/const /, "")} p{print} p&&/^};/{exit}' "$1"
		awk '/^int(32|64)_t fix_point_mult2_32\(/&&!/;$/{p=1} p{print} p&&/^}/{exit}' "$1"
	} > "$W/pre.h"
	awk '/^static int32_t (regtrace_ccm_main_init_lit|t40_ccm_dn_params_refresh)\(void\)$/{p=1} p{print} /^}/{p=0}' "$1" > "$W/fn.h"
	# the CCM step of the block init: the "if (regtrace_enable_ccm)" block that prints "isp-block-init ccm"
	awk '/^    if \(regtrace_enable_ccm\) \{$/{p=1; b=""} p{b=b $0 "\n"} p&&/^    }$/{p=0; if (b ~ /isp-block-init ccm/) printf "%s", b}' "$1" > "$W/call.h"
	[ -s "$W/fn.h" ] && [ -s "$W/call.h" ] && ${CC:-cc} -w -O1 -fno-strict-aliasing -no-pie -fno-pie -I"$W" -o "$W/t" "$H/t40_ccm_session_2628_host.c" 2> "$W/err" || { head -3 "$W/err"; return 2; }
}
build "$f" && timeout 60 "$W/t" || { echo "$n: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	k=0
	while IFS= read -r m; do
		sed "$m" "$f" > "$W/m.c"; cmp -s "$f" "$W/m.c" && { echo "$n: mutation did not apply: $m"; exit 1; }
		build "$W/m.c" || { echo "$n: mutant does not build: $m"; exit 1; }
		if timeout 60 "$W/t" > /dev/null 2>&1; then echo "$n: mutant not caught: $m"; exit 1; fi
		k=$((k + 1))
	done <<'M'
s/^            \*(uint8_t \*)(uintptr_t)pstMainCcmOri_lit\[2\] = 1;/            ;/
s/^        if (stMainCcmOuter_lit \&\& pstMainCcmOri_lit\[2\])$/        if (!stMainCcmOuter_lit \&\& pstMainCcmOri_lit[2])/
s/^        \*flag = 0;/        *flag = 1;/
s/^        if (!ccm_ret)$/        if (ccm_ret)/
M
	echo "$n: $k mutants caught"
fi
echo "$n: OK"
