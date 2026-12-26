#!/bin/sh
# check_t32_streamoff_2478.sh [driver dir]   (Lu-Fi/openimp #2478)
# T32 / T33: a sensor whose stream off fails must not block the next STREAMON.  The real t32_sensor_stream,
# t32_ioc_streamon and t32_ioc_streamoff run on the host against a sensor stub that fails on demand and a model of the
# ISP / IVDC state.  Every mutant must fail (a mutant that does not build is an error).
D=${1:-$(dirname "$0")/../driver}; c=$D/t32/tx_isp_t32_core.c; N=t32_streamoff_2478
CC=${CC:-cc}; HOST=$(dirname "$0")/t32_streamoff_2478_host.c
[ -f "$c" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
T=$(mktemp -d) || exit 1
trap 'rm -rf "$T"' EXIT
body() { awk -v s="$2" 'index($0, s) == 1 && !/;$/ {on = 1} on {print} on && /^}/ {exit}' "$1"; }
run() { # <core.c> <tag>; rc 2 = does not build
	{ body "$1" 'static int t32_sensor_stream('; body "$1" 'static int t32_ioc_streamon('; body "$1" 'static int t32_ioc_streamoff('; } >"$T/bodies.h"
	[ "$(grep -c '^}' "$T/bodies.h")" = 3 ] || return 2
	$CC -O1 -w -I"$T" "$HOST" -o "$T/$2" 2>"$T/$2.err" || return 2
	"$T/$2" >"$T/$2.log" 2>&1 || return 1
}
run "$c" ok || { echo "$N: FAIL"; head -6 "$T/ok.log" "$T/ok.err" 2>/dev/null; exit 1; }
# the last close, RELEASE_SENSOR, the sensor rmmod (#2175) and the module exit stop a sensor whose stream off failed
[ "$(grep -c 'if (.*streaming || .*sensor_off_due)$' "$c")" = 4 ] || { echo "$N: FAIL (a stop path ignores sensor_off_due)"; exit 1; }
n=0
mut() { # <name> <sed on t32_sensor_stream>
	n=$((n + 1)); sed "/^static int t32_sensor_stream(/,/^}/{$2
}" "$c" >"$T/m.c"
	cmp -s "$c" "$T/m.c" && { echo "$N: mutant $1 did not apply"; exit 1; }
	run "$T/m.c" "m$n"; r=$?
	[ $r = 1 ] || { echo "$N: mutant $1 survived or does not build (rc $r)"; exit 1; }
}
mut keep-streaming 's/	vi->streaming = on && !ret;/	if (!ret) vi->streaming = on;/'
mut on-always 's/	vi->streaming = on && !ret;/	vi->streaming = on;/'
mut no-retry 's/	vi->sensor_off_due = .*/	vi->sensor_off_due = 0;/'
mut due-on-start 's/	vi->sensor_off_due = .*/	vi->sensor_off_due = !!ret;/'
mut due-lost 's/	vi->sensor_off_due = .*/	vi->sensor_off_due = ret \&\& !on;/'
mut hw-off-twice 's/		if (vi->streaming) {/		{/'
mut rc-lost 's/^	return ret;/	return 0;/'
echo "$N: PASS ($n mutants killed)"
