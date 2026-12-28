#!/bin/sh
# check_t40_dn_top_fd_1931.sh [--mutate] [driver/t40]   (openimp #1931)
# A T40 day/night switch writes the TOP bypass word at frame done like stock (tx-isp-t40.ko ispcore_irqstatus_func 0x798c4 ->
# isp_core_tuning_event 0xcdf0 -> tisp_day_or_night_s_ctrl 0x719dc), not in the middle of a frame.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); d=$(cd "${1:-$H/../driver/t40}" && pwd) || exit 2; n=check_t40_dn_top_fd_1931
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	{ grep -E '^static (uint32_t t40_top_fd_(val|req)|bool t40_dn_top_fd( = true)?);' "$1"; fn "$1" 'static void t40_top_fd_irq('; fn "$1" 'static int t40_dn_top_write('; } > "$W/fn.h"
	${CC:-cc} -w -O1 -I"$W" -o "$W/t" "$H/t40_dn_top_fd_1931_host.c" 2> "$W/err" || { head -3 "$W/err"; return 1; }
	timeout 60 "$W/t" || return 1
	fn "$1" 'static int regtrace_t40_refresh_daynight_pipeline(void)' > "$W/dn"
	[ "$(grep -c 't40_dn_top_write(regtrace_t40_quality_top40_final)' "$W/dn")" = 2 ] && ! grep -q 'system_reg_write(0x40U' "$W/dn" || { echo "$n: the switch writes TOP itself"; return 1; }
	fn "$1" 'int32_t ispcore_irqstatus_func(' | grep -q '^    t40_top_fd_irq();' || { echo "$n: the frame-done handler does not write TOP"; return 1; }
}
check "$d/tx_isp_t40_recovered.c" || { echo "$n: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	k=0
	while IFS= read -r m; do
		sed "$m" "$d/tx_isp_t40_recovered.c" > "$W/m.c"; cmp -s "$d/tx_isp_t40_recovered.c" "$W/m.c" && { echo "$n: mutation did not apply: $m"; exit 1; }
		check "$W/m.c" > /dev/null 2>&1 && { echo "$n: mutant not caught: $m"; exit 1; }
		k=$((k + 1))
	done <<'M'
s/^static bool t40_dn_top_fd = true;/static bool t40_dn_top_fd;/
s/^    t40_top_fd_irq();$/    ;/
s/^    WRITE_ONCE(t40_top_fd_req, 1U);/    ;/
s/i < 100U && READ_ONCE(t40_top_fd_req)/i < 1U/
s/!isp_ch0_frm_done_storage\[0\])$/0)/
s/^    if ((uint32_t)system_reg_read(0x40U) == top)/    if (0)/
s/REGTRACE_T40_DN_STEP(t40_dn_top_write(/REGTRACE_T40_DN_STEP(system_reg_write(0x40U, /
s/    if (cmpxchg(&t40_top_fd_req, 1U, 0U) == 1U)/    if (t40_top_fd_req)/
M
	echo "$n: $k mutants caught"
fi
echo "$n: OK"
