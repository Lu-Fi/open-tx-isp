#!/bin/sh
# T32/T33 tuning frame-done wait (openimp #2179, two callers #2483): t32_tunctl_ctrl / t32_tx_os_isp_frame_done_wait of
# tx_isp_t32_tunctl.c in the host model t32_fdwait_2179_host.c (no t32_tc_lock over the 0x91 wait, raw jiffies like
# the vendor).  Every mutant must fail (a mutant that does not build is an error).  Usage: check_t32_fdwait_2179.sh [driver dir]
D=${1:-$(dirname "$0")/../driver}
CC=${CC:-cc}
HOST=$(dirname "$0")/t32_fdwait_2179_host.c
T=$(mktemp -d /tmp/t32fdwait.XXXXXX) || exit 1
trap 'rm -rf "$T"' EXIT
body() { awk -v s="$2" 'index($0, s) == 1 && !/;$/ {on = 1} on {print} on && /^}/ {exit}' "$1"; }
run() { # <tunctl.c> <tag>
	{ body "$1" 'int t32_tx_os_isp_frame_done_wait('; body "$1" 'void t32_tunctl_frame_done('; body "$1" 'long t32_tunctl_ctrl('; } >"$T/$2.b"
	[ "$(grep -c '^}' "$T/$2.b")" = 3 ] || return 2
	awk -v bf="$T/$2.b" '$0 == "FD_BODIES" {while ((getline l < bf) > 0) print l; next} {print}' "$HOST" >"$T/$2.c"
	$CC -O1 -w "$T/$2.c" -o "$T/$2" 2>"$T/$2.err" || return 2
	"$T/$2" >"$T/$2.log" 2>&1 || return 1
}
f=$D/t32/tx_isp_t32_tunctl.c
[ -f "$f" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
run "$f" ok || { echo "t32_fdwait_2179: FAIL"; head -6 "$T/ok.log" "$T/ok.err" 2>/dev/null; exit 1; }
n=0
mut() { # <name> <sed>
	n=$((n + 1))
	sed "$2" "$f" >"$T/m$n.c"
	cmp -s "$f" "$T/m$n.c" && { echo "t32_fdwait_2179: mutant $1 did not apply"; exit 1; }
	run "$T/m$n.c" m$n; r=$?
	[ $r = 2 ] && { echo "t32_fdwait_2179: mutant $1 does not build"; exit 1; }
	[ $r = 0 ] && { echo "t32_fdwait_2179: mutant $1 survived"; exit 1; }
	echo "t32_fdwait_2179: mutant $1 killed"
}
mut ms 's/(long)min(wait, 0x7fffffffU));/(long)min(wait, 0x7fffffffU) * 100 \/ 1000);/'
mut no-clamp 's/(long)min(wait, 0x7fffffffU));/(long)wait);/'
mut no-fast-path 's/	if (w\[1\] \&\& w\[2\] == T32_TC_ID_FIRST + 0x91) {/	if (0) {/'
mut fast-set 's/	if (w\[1\] \&\& w\[2\] == T32_TC_ID_FIRST + 0x91) {/	if (w[2] == T32_TC_ID_FIRST + 0x91) {/'
mut fast-id 's/	if (w\[1\] \&\& w\[2\] == T32_TC_ID_FIRST + 0x91) {/	if (w[1] \&\& w[2] == T32_TC_ID_FIRST + 0x92) {/'
mut fast-no-copy '/^long t32_tunctl_ctrl(/,/^}/{0,/copy_to_user/s/copy_to_user((void __user \*)arg, w, 16)/0/}'
mut fast-before-chcheck '/^long t32_tunctl_ctrl(/,/^}/{/	if (ch >= T32_TC_CH)/{N;d}}'
mut any-frame '/^int t32_tx_os_isp_frame_done_wait(/,/^}/{s/ != start,/,/}'
mut shared-start '/^int t32_tx_os_isp_frame_done_wait(/,/^}/{s/	u32 \*c = count, start = /	static u32 start; u32 *c = count; start = /}'
mut wait-zero '/^int t32_tx_os_isp_frame_done_wait(/,/^}/{s/	if (wait)$/	if (1)/}'
mut count-hi '/^int t32_tx_os_isp_frame_done_wait(/,/^}/{s/	c\[1\] = t32_tc_fd_cnt\[ch\]\[1\];/	c[1] = t32_tc_fd_cnt[ch][0];/}'
echo "t32_fdwait_2179: PASS ($n mutants killed)"
