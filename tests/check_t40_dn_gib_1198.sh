#!/bin/sh
# check_t40_dn_gib_1198.sh [--mutate] [driver/t40]   (Lu-Fi/openimp#1198, cross-SoC of the T41 fix)
# Source guard: the T40 day/night bank switch must refresh GIB from the new bank like stock
# tisp_day_or_night_s_ctrl (vendor tx-isp-t40.ko 0x70fd8..0x70fec: linear sensor -> 0x71298
# tisp_gib_dn_params_refresh(sensor), after the TOP write, before the AE/AWB refresh).
# --mutate: the check must fail on a copy without the call.
mut=0
[ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
check() {
	body=$(awk '/^static int regtrace_t40_refresh_daynight_pipeline\(void\)$/{p=1} p{print} p&&/^}/{exit}' "$1")
	[ -n "$body" ] || { echo "check_t40_dn_gib_1198: pipeline function not found"; return 1; }
	echo "$body" | grep -q 'REGTRACE_T40_DN_STEP(tisp_gib_dn_params_refresh(0));' || { echo "check_t40_dn_gib_1198: bank switch does not refresh GIB"; return 1; }
	# order: TOP write before GIB, GIB before the AWB refresh (t40_dn_top_write returns when the word is written, check_t40_dn_top_fd_1931.sh)
	t=$(echo "$body" | grep -n 't40_dn_top_write(regtrace_t40_quality_top40_final)' | head -1 | cut -d: -f1)
	g=$(echo "$body" | grep -n 'tisp_gib_dn_params_refresh(0)' | head -1 | cut -d: -f1)
	a=$(echo "$body" | grep -n 'tisp_awb_dn_params_refresh(0)' | head -1 | cut -d: -f1)
	[ -n "$t" ] && [ -n "$a" ] && [ "$t" -lt "$g" ] && [ "$g" -lt "$a" ] || { echo "check_t40_dn_gib_1198: order TOP < GIB < AWB violated ($t/$g/$a)"; return 1; }
	echo "$body" | grep -q 't40_gib_oem_active && regtrace_tisp_main_init_last_wdr != 1U' || { echo "check_t40_dn_gib_1198: GIB step not gated on stock GIB + linear sensor"; return 1; }
	return 0
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	tmp=$(mktemp -d) || exit 2
	sed 's/REGTRACE_T40_DN_STEP(tisp_gib_dn_params_refresh(0));/(void)0;/' "$f" > "$tmp/tx_isp_t40_recovered.c"
	if check "$tmp/tx_isp_t40_recovered.c" >/dev/null; then echo "check_t40_dn_gib_1198: mutation not detected"; rm -rf "$tmp"; exit 1; fi
	rm -rf "$tmp"
fi
echo "check_t40_dn_gib_1198: ok"
