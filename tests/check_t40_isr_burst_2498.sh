#!/bin/sh
# check_t40_isr_burst_2498.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #2498)
# More than core_ops_cb_max_per_jiffy ISP interrupt handler calls in one jiffy (the timer CPU had its interrupts off)
# must not switch the interrupt handlers off: stock isp_irq_handle (tx-isp-t40.ko 0xd690) has no limit.  The old driver
# latched, and channel 1 completed no frame until the module was loaded again.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t40}
V=$d/tx_isp_t40_recovered.c; H=$(dirname "$0")/t40_isr_burst_2498_host.c
[ -f "$V" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
run() { # source tag
	mkdir -p "$T/$2"
	awk '/^static bool regtrace_core_ops_cb_bisect_ok\(/ {p = 1} p {print} p && /^}/ {exit}' "$1" > "$T/$2/bisect_ok_cut.h"
	[ -s "$T/$2/bisect_ok_cut.h" ] || { echo "FAIL: regtrace_core_ops_cb_bisect_ok not found"; return 3; }
	${HOSTCC:-gcc} -O1 -w -I"$T/$2" -o "$T/$2/t" "$H" 2> "$T/err" || { head -5 "$T/err"; return 3; }
	"$T/$2/t"
}
run "$V" base || exit 1
grep -q '^static bool regtrace_core_ops_cb_storm_latch;$' "$V" || { echo "FAIL: the storm latch must be off by default"; exit 1; }
if grep -v 'bisect_ok\|^ \*' "$V" | grep -q 'regtrace_core_ops_cb_storm_latch = true'; then
	echo "FAIL: the driver switches the storm latch on"; exit 1
fi
if [ $mut = 1 ]; then
	n=0
	while IFS= read -r s; do
		n=$((n + 1)); sed "/^static bool regtrace_core_ops_cb_bisect_ok(/,/^}/{$s
}" "$V" > "$T/m.c"
		cmp -s "$V" "$T/m.c" && { echo "mutant $n did not apply: $s"; exit 1; }
		run "$T/m.c" "m$n" > "$T/out" 2>&1; rc=$?
		[ $rc = 1 ] || { echo "mutant $n: rc $rc, not killed by a case: $s"; head -3 "$T/out"; exit 1; }
	done <<-'M'
	s/if (regtrace_core_ops_cb_storm_latch)/if (1)/
	s/if (regtrace_core_ops_cb_storm_latch)/if (0)/
	s/jiffy_calls ==$/jiffy_calls >=/
	s/jiffy_calls >=$/jiffy_calls >/
	s/regtrace_core_ops_cb_jiffy_calls = 0;/;/
	s/regtrace_core_ops_cb_storm_count++;/;/
	s/regtrace_core_ops_cb_jiffy_calls++;/regtrace_core_ops_cb_jiffy_calls += 2;/
	s/now != (unsigned long)regtrace_core_ops_cb_jiffy/1/
	s/regtrace_core_ops_cb = false;/;/
	s/regtrace_core_ops_cb_storm_tripped = 0;/;/
	M
	echo "mutants: $n/$n mutations killed"
fi
echo "check_t40_isr_burst_2498: ok"
