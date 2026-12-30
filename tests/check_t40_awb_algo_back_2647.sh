#!/bin/sh
# check_t40_awb_algo_back_2647.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #2647, #2648)
# A custom AWB library with the translated AWB chain: its results are a manual mode in the AWB context, the unregister gives
# the mode and the gains of the application back (stock 0x34ed4 leaves the last gains).
# #2648: the last close of /dev/tx-isp unregisters the AE / AWB libraries of a killed application.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
h=$(cd "$(dirname "$0")" && pwd); d=${1:-$h/../driver/t40}; N=check_t40_awb_algo_back_2647
C=$d/tx_isp_t40_recovered.c
[ -f "$C" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
run() {
	awk '/^(static )?(int32_t|int|void) (t40_awb_algo_result_live|tisp_awb_algo_handle|tisp_awb_algo_deinit_internal|tx_isp_ioctl_algo_close|t40_algo_session_end|regtrace_tx_isp_release|regtrace_t40_tuning_set_awb_attr)\(/ && !/;/ { p = 1 } p { print } /^}/ { p = 0 }' "$1" |
		sed 's/^int32_t tisp_awb_algo_deinit_internal/static &/' > "$T/fn.inc"
	awk '/^struct regtrace_t40_awb_(gain|custom|attr)_wire \{/ { p = 1 } p { print } /^};/ { p = 0 }' "$1" > "$T/wire.inc"
	${HOSTCC:-cc} -std=gnu11 -O1 -w -DT2648 -I"$T" -o "$T/host" "$h/t40_awb_algo_back_2647_host.c" 2> "$T/err" || { head -20 "$T/err"; return 3; }
	timeout 20 "$T/host"
}
run "$C" || { echo "$N: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$N: ok"; exit 0; }
k=0
while read -r m; do
	sed "$m" "$C" > "$T/m.c"
	cmp -s "$C" "$T/m.c" && { echo "mutation does not apply: $m"; exit 1; }
	(run "$T/m.c") > "$T/out" 2>&1; rc=$?
	[ $rc = 1 ] || { echo "mutation rc $rc, not killed: $m"; head -3 "$T/out"; exit 1; }
	k=$((k + 1))
done <<'M'
s/^            t40_awb_algo_saved\[1\] = rgain;$//
s/^            (void)tisp_awb_set_mode(0, back);$//
s/^    if (!READ_ONCE(t40_awb_algo_manual) \&\& t40_awb_live_words(/    if (t40_awb_live_words(/
s/^        t40_awb_algo_saved\[1\] = gain\[0\];$//
s/^        t40_awb_algo_saved\[0\] = mode;$//
s/^            return t40_awb_algo_result_live(awb_attr);/            return tisp_s_awb_attr(0, (uintptr_t)awb_attr);/
s/^        t40_algo_session_end();$//
s/k < 2U \* T40_ALGO_IDX_COUNT/k < 2U/
s/(void)tx_isp_ioctl_algo_close(k \& 1U, k >> 1);/(void)tx_isp_ioctl_algo_close(1, k >> 1);/
M
echo "$N: ok ($k mutants killed)"
