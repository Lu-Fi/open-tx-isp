#!/bin/sh
# check_t40_awb_info_2644.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #2644)
# The AWB info of a custom library (0xc0045423) carries the gains of the last register write.  It got the start-up constants
# 1440 / 1638 of the open control plane, which nothing updates while the translated AWB chain runs.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
h=$(cd "$(dirname "$0")" && pwd); d=${1:-$h/../driver/t40}; N=check_t40_awb_info_2644
[ -f "$d/tx_isp_t40_recovered.c" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
run() { # recovered.c, gain.inc
	awk '/^static void t40_awb_info_gains\(/ || /^static int32_t t40_get_awb_algo_handle\(/ || /^int32_t tisp_awb_main_init\([^;]*$/ { p = 1 } p { print } /^}/ { p = 0 }' "$1" > "$T/fn.inc"
	cp "$2" "$T/gain.inc"
	${HOSTCC:-cc} -std=gnu11 -O1 -w -fno-strict-aliasing -fno-pie -no-pie -I"$T" -o "$T/host" "$h/t40_awb_info_2644_host.c" 2> "$T/err" || { head -20 "$T/err"; return 3; }
	timeout 20 "$T/host"
}
C=$d/tx_isp_t40_recovered.c; G=$d/tx_isp_t40_awb_gain.inc
run "$C" "$G" || { echo "$N: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$N: ok"; exit 0; }
k=0
while IFS='|' read -r f m; do
	cp "$C" "$T/c.c"; cp "$G" "$T/g.inc"
	sed -i "$m" "$T/$f"
	cmp -s "$C" "$T/c.c" && cmp -s "$G" "$T/g.inc" && { echo "mutation does not apply: $m"; exit 1; }
	(run "$T/c.c" "$T/g.inc") > "$T/out" 2>&1; rc=$?
	[ $rc = 1 ] || { echo "mutation rc $rc, not killed: $m"; head -3 "$T/out"; exit 1; }
	k=$((k + 1))
done <<'M'
c.c|s/^    if (!READ_ONCE(t40_vawb_live)) {$/    if (1) {/
c.c|s/^    } else if (applied) {$/    } else {/
c.c|s/^        t40_awb_info_gains(&rg, &bg);$//
c.c|/WRITE_ONCE(t40_awb_applied, 0);/d
c.c|s/\*bg = applied & 0xffffU;/*bg = applied >> 16;/
g.inc|s/^		if (!ch)$/		if (1)/
g.inc|s/t40_awb_applied = used;/;/
g.inc|s/(gr < 0xffff ? gr : 0xffff)/(gr \& 0xffff)/
g.inc|s/^	if (!\*T40_AG_P8(119)) {$/	if (1) {/
M
echo "$N: ok ($k mutants killed)"
