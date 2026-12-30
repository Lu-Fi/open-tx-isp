#!/bin/sh
# check_t40_open_race_2544.sh [--mutate] [driver/t40]   (openimp #2544)
# T40 /dev/tx-isp: an open that arrives at any step of the last release must count and must not run into the teardown.
# The real open and release functions run on the host; every call they make lets one open in.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
n=check_t40_open_race_2544
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t40}/tx_isp_t40_recovered.c
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	{ fn "$1" 'static int regtrace_tx_isp_open('; fn "$1" 'static bool t40_no_channel_streams('
	  fn "$1" 'static void t40_session_end('; fn "$1" 'static int regtrace_tx_isp_release('; } > "$W/body.inc"
	${CC:-cc} -O1 -w -I"$W" "$H/t40_open_race_2544_host.c" -o "$W/h" || { echo "$n: host build failed"; return 2; }
	"$W/h"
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
	m "$r"'s/^    if (atomic_dec_return(/    mutex_unlock(\&regtrace_tx_isp_open_lock); mutex_lock(\&regtrace_tx_isp_open_lock);&/;'"$r"'s/^        t40_session_end();.*/        mutex_unlock(\&regtrace_tx_isp_open_lock); mutex_lock(\&regtrace_tx_isp_open_lock);&/'
	m "$o"'s/ == 1)/ >= 1)/'
	[ $k = $t ] || exit 1
	echo "$n: $k/$t mutants killed"
fi
echo "$n: ok"
