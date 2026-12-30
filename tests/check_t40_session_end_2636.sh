#!/bin/sh
# check_t40_session_end_2636.sh [--mutate] [driver/t40]   (openimp #2636)
# T40: a session ends exactly once, whatever node of a dead streamer is released last.  The real release functions of
# /dev/tx-isp and /dev/framechanN run on the host in every order.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
n=check_t40_session_end_2636
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t40}/tx_isp_t40_recovered.c
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	{ grep '^static bool t40_session_end_owed;' "$1"
	  for x in 'static int regtrace_tx_isp_open(' 'static bool t40_no_channel_streams(' 'static void t40_session_end(' \
		'static void t40_session_end_late(' 'static int regtrace_tx_isp_release(' 'static int regtrace_framechan_release('; do fn "$1" "$x"; done
	} > "$W/body.inc"
	${CC:-cc} -O1 -w -I"$W" "$H/t40_session_end_2636_host.c" -o "$W/h" || { echo "$n: host build failed"; return 2; }
	timeout 20 "$W/h"
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	k=0; t=0
	m() {
		t=$((t + 1)); sed "$1" "$f" > "$W/x.c"; cmp -s "$f" "$W/x.c" && { echo "$n: mutant $t changes nothing: $1"; return; }
		check "$W/x.c" > /dev/null 2>&1; [ $? = 1 ] && k=$((k + 1)) || echo "$n: mutant $t survived: $1"
	}
	l='/^static void t40_session_end_late(/,/^}/'; e='/^static void t40_session_end(/,/^}/'
	m 's/^    t40_session_end_late();.*//'
	m "$l"'s/t40_session_end_owed && //'
	m "$l"'s/ && atomic_read(&regtrace_tx_isp_open_count) == 0//'
	m "$l"'s/ && t40_no_channel_streams()//'
	m "$l"'s/^    mutex_lock(.*//;'"$l"'s/^    mutex_unlock(.*//'
	m "$l"'s/^    t40_pipe_lock(.*//;'"$l"'s/^    t40_pipe_unlock(.*//'
	m "$l"'s/^    mutex_unlock(.*//'
	m "$l"'s/^    t40_pipe_unlock(.*//'
	m "$e"'s/^    t40_session_end_owed = .*//'
	m "$e"'s/^    t40_session_end_owed = .*/    t40_session_end_owed = true;/'
	m "$e"'s/regtrace_t40_release_reset && t40_no_channel_streams()/regtrace_t40_release_reset/'
	m "$e"'s/^    regtrace_t40_pipe_session_end();.*//'
	m 's/^    return regtrace_msca_ch_en == 0 || regtrace_msca_ch_en == ~0U;/    return regtrace_msca_ch_en == 0;/'
	m 's/^        t40_session_end();$//'
	[ $k = $t ] || exit 1
	echo "$n: $k/$t mutants killed"
fi
echo "$n: ok"
