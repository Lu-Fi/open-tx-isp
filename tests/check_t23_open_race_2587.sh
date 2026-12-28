#!/bin/sh
# check_t23_open_race_2587.sh [--mutate] [driver/t23]   (openimp #2587)
# T23 /dev/tx-isp: an open that arrives at any step of the last release must not run into the teardown and keeps its
# sensor pin; the calls that take t23_fs_lock stay outside the open lock.  The real open and release run on the host.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
n=check_t23_open_race_2587
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t23}/tx_isp_t23_core.c
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	{ fn "$1" 'static int regtrace_tx_isp_open('; fn "$1" 'static int regtrace_tx_isp_release('; } > "$W/body.inc"
	${CC:-cc} -O1 -w -I"$W" "$H/t23_open_race_2587_host.c" -o "$W/h" || { echo "$n: host build failed"; return 2; }
	timeout 20 "$W/h"
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	k=0; t=0
	m() {
		t=$((t + 1)); sed "$1" "$f" > "$W/x.c"; cmp -s "$f" "$W/x.c" && { echo "$n: mutant $t changes nothing: $1"; return; }
		check "$W/x.c" > /dev/null 2>&1; [ $? = 1 ] && k=$((k + 1)) || echo "$n: mutant $t survived: $1"
	}
	o='/^static int regtrace_tx_isp_open(/,/^}/'; r='/^static int regtrace_tx_isp_release(/,/^}/'
	m "$o"'s/^    mutex_lock(.*//;'"$o"'s/^    mutex_unlock(.*//'
	m "$r"'s/^    mutex_lock(.*//;'"$r"'s/^    mutex_unlock(.*//'
	m "$r"'s/^    mutex_unlock(.*//'
	m "$o"'s/^    mutex_unlock(.*//'
	m "$r"'s/^        tx_isp_sensor_unpin_all(/        mutex_unlock(\&regtrace_tx_isp_open_lock); mutex_lock(\&regtrace_tx_isp_open_lock);&/'
	m "$r"'{s/^    mutex_unlock(.*//;s/^    t23_fs_after_release(.*/&    mutex_unlock(\&regtrace_tx_isp_open_lock);/}'
	m "$o"'{s/^    mutex_lock(.*//;s/^    t23_fs_wait_prime(/    mutex_lock(\&regtrace_tx_isp_open_lock);&/}'
	[ $k = $t ] || exit 1
	echo "$n: $k/$t mutants killed"
fi
echo "$n: ok"
