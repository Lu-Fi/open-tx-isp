#!/bin/sh
# check_t40_ev_session_2621.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #2621)
# Every block init gets the gain and the EV of the AE once, also when the new session starts on the exposure of the last one:
# ADR (EV slots), DPC and LCE (gain) of session 2 equal those of session 1.  Stock keeps its gates (t40_ev_last = .bss 0x1a80) but
# starts its AE again at every core init (0x1eb20), so they always open there.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
h=$(cd "$(dirname "$0")" && pwd); d=${1:-$h/../driver/t40}; N=check_t40_ev_session_2621
[ -f "$d/tx_isp_t40_recovered.c" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
d=$(cd "$d" && pwd)
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
fn() { awk -v h="$2" '!p&&index($0,h)==1{b="";p=1} p==1{b=b $0 "\n"; if(/;$/){p=0} else if(/^\{/){p=2; printf "%s",b; next}} p==2{print} p==2&&/^}/{exit}' "$1"; }
run() { # recovered.c vawb.h
	{
		grep -h '^static .*\bt40_ev_last;' "$2"
		grep -h '^static .*\bt40_ev_stale;' "$1" || echo 'static uint32_t t40_ev_stale;'
		grep -h '^static bool t40_tgain_keep;' "$1" || echo 'static bool t40_tgain_keep;'
		grep -h '^static uint32_t ta_custom_[a-z_]*\[2\];' "$1"
		fn "$1" 'static void regtrace_t40_ev_fanout('
		fn "$1" 'static void regtrace_gc4653_tuning_again_update('
		grep -q '^static void t40_session_gates_open(void)' "$1" && fn "$1" 'static void t40_session_gates_open(' || echo 'static void t40_session_gates_open(void) { }'
		fn "$1" 'static int regtrace_isp_block_init_sync('
		fn "$2" 'static u64 t40_vawb_ev_q10('
		fn "$2" 'static void t40_main_long_ev_update('
		fn "$2" 'static void t40_vawb_ev_follow('
	} > "$T/ev.inc"
	${HOSTCC:-cc} -std=gnu11 -O1 -w -fno-strict-aliasing -I"$T" -I"$d" -o "$T/host" "$h/t40_ev_session_2621_host.c" 2> "$T/err" || { grep -m5 error "$T/err"; return 3; }
	timeout 20 "$T/host"
}
run "$d/tx_isp_t40_recovered.c" "$d/tx_isp_t40_vawb.h" || { echo "$N: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$N: ok"; exit 0; }
k=0
while IFS='@' read -r file m; do
	cp "$d/tx_isp_t40_recovered.c" "$d/tx_isp_t40_vawb.h" "$T/"
	sed "$m" "$d/$file" > "$T/$file"
	cmp -s "$d/$file" "$T/$file" && { echo "mutation does not apply: $m"; exit 1; }
	(run "$T/tx_isp_t40_recovered.c" "$T/tx_isp_t40_vawb.h") > "$T/out" 2>&1; rc=$?
	[ $rc = 1 ] || { echo "mutation rc $rc, not killed: $m"; head -3 "$T/out"; exit 1; }
	k=$((k + 1))
done <<'EOF'
tx_isp_t40_recovered.c@/^static void t40_session_gates_open(/,/^}/s/^    WRITE_ONCE(t40_ev_stale, 1U);.*//
tx_isp_t40_recovered.c@/^static void t40_session_gates_open(/,/^}/s/^    regtrace_gc4653_tuning_again_update(.*//
tx_isp_t40_recovered.c@/^static void t40_session_gates_open(/,/^}/s/^    if (t40_tgain_keep)/    if (0)/
tx_isp_t40_recovered.c@/^static void t40_session_gates_open(/,/^}/s/^    mutex_unlock(.*//
tx_isp_t40_recovered.c@/^static int regtrace_isp_block_init_sync(/,/^}/s/^    if (!ran \&\& regtrace_isp_block_init_ran)/    if (regtrace_isp_block_init_ran)/
tx_isp_t40_recovered.c@/^static int regtrace_isp_block_init_sync(/,/^}/s/^    if (!ran \&\& regtrace_isp_block_init_ran)/    if (!ran)/
tx_isp_t40_recovered.c@/^static int regtrace_isp_block_init_sync(/,/^}/s/^    ran = regtrace_isp_block_init_ran;/    ran = regtrace_isp_block_init_ran; if (!ran) t40_session_gates_open(); ran = 1;/
tx_isp_t40_vawb.h@s/^	if (!xchg(&t40_ev_stale, 0U) && ev == t40_ev_last)/	if (ev == t40_ev_last)/
tx_isp_t40_vawb.h@s/^	if (!xchg(&t40_ev_stale, 0U) && ev == t40_ev_last)/	if (!t40_ev_stale \&\& ev == t40_ev_last)/
tx_isp_t40_vawb.h@/^static void t40_main_long_ev_update(/,/^}/{s/!xchg(&t40_ev_stale, 0U)/!t40_ev_stale/;s/^	t40_ev_last = ev;/	t40_ev_last = ev; t40_ev_stale = 0;/;}
tx_isp_t40_vawb.h@/^static void t40_vawb_ev_follow(/,/^}/s/^	t40_vawb_ev = (u32)(ev >> 10);/	t40_vawb_ev = (u32)(ev >> 10); xchg(\&t40_ev_stale, 0U);/
EOF
echo "$N: $k/$k mutations killed"
