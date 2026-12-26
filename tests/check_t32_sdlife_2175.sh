#!/bin/sh
# check_t32_sdlife_2175.sh [driver dir]   (Lu-Fi/openimp #2175)
# T32 / T33: the sensor object outlives every reader, rmmod of the sensor module ends a running stream first, and the
# last close is decided once.  The real functions of tx_isp_t32_core.c run on the host with threads; mutants must die.
D=${1:-$(dirname "$0")/../driver}; c=$D/t32/tx_isp_t32_core.c; N=t32_sdlife_2175
CC=${CC:-cc}; HOST=$(dirname "$0")/t32_sdlife_2175_host.c
[ -f "$c" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
T=$(mktemp -d) || exit 1
trap 'rm -rf "$T"' EXIT
body() { awk -v s="$2" 'index($0, s) == 1 && !/;$/ {on = 1} on {print} on && /^}/ {exit}' "$1"; }
run() { # <core.c> <tag>; rc 2 = does not build
	{ grep -E '^static (DEFINE_SPINLOCK|DECLARE_WAIT_QUEUE_HEAD|unsigned int) ?\(?t32_sd_' "$1"
	for f in 'static void *t32_sd_get(' 'static void t32_sd_put(' 'static bool t32_sd_idle(' 'static void t32_sd_drop(' \
		'static void t32_vi_release(' 'static bool t32_vi_uses(' 'void t32_core_sensor_driver_gone(' 'u32 t32_core_sensor_fps('; do body "$1" "$f"; done; } >"$T/bodies.h"
	{ grep '^static DEFINE_MUTEX(t32_open_lock)' "$1"; body "$1" 'static int t32_isp_open('; body "$1" 'static int t32_isp_release('; } >"$T/close.h"
	$CC -O1 -w -pthread -I"$T" "$HOST" -o "$T/$2" 2>"$T/$2.err" || return 2
	timeout 60 "$T/$2" >"$T/$2.log" 2>&1 || return 1
}
run "$c" ok || { echo "$N: FAIL"; head -6 "$T/ok.log" "$T/ok.err" 2>/dev/null; exit 1; }
# nobody outside core.lock follows vi->sd without a reference: the getters go through t32_sd_get
for f in 'int t32_core_sensor_expo(' 'int t32_core_sensor_expo_fs(' 'u32 t32_core_sensor_data_type(' 'u32 t32_core_sensor_vts(' \
	'int t32_core_sensor_ae_src(' 'u32 t32_core_sensor_fps(' 'int t32_core_sensor_mbus(' 'u32 t33_core_sensor_dbus(' \
	'static bool t33_info_sensor_get(' 'int t32_core_sensor_set_fps('; do
	b=$(body "$c" "$f")
	echo "$b" | grep -q 't32_sd_get(' && echo "$b" | grep -q 't32_sd_put()' && ! echo "$b" | grep -q 'vi->sd' ||
		{ echo "$N: FAIL ($f without a reference)"; exit 1; }
done
# every user of the raw blocks ends its use
a=$(cat "$D"/t32/*.c "$D"/t33/*.c | grep -c '[(! ]t32_core_sensor_ae_src(&'); p=$(cat "$D"/t32/*.c "$D"/t33/*.c | grep -c '^	*t32_core_sensor_put();')
[ "$a" = "$p" ] || { echo "$N: FAIL ($a users of t32_core_sensor_ae_src, $p t32_core_sensor_put)"; exit 1; }
# the sensor registry exists before the devices
awk '/__init tx_isp_t32_init/ {on = 1} on && /tx_isp_sinfo_init\(\)/ {s = NR} on && /tx_isp_t32_core_init\(\)/ {k = NR} END {exit !(s && s < k)}' \
	"$D/t32/tx_isp_t32_sinfo.c" || { echo "$N: FAIL (devices before the sensor registry)"; exit 1; }
n=0
mut() { # <name> <sed>
	n=$((n + 1)); sed "$2" "$c" >"$T/m.c"
	cmp -s "$c" "$T/m.c" && { echo "$N: mutant $1 did not apply"; exit 1; }
	run "$T/m.c" "m$n"; r=$?
	[ $r = 1 ] || { echo "$N: mutant $1 survived or does not build (rc $r)"; exit 1; }
}
mut no-wait '/^static void t32_sd_drop/,/^}/s/	wait_event.*//'
mut no-count '/^static void \*t32_sd_get/,/^}/s/		t32_sd_users++;/		;/;/^static void t32_sd_put/,/^}/s/!--t32_sd_users/0/'
mut late-drop '/^static void t32_vi_release/,/^}/s/	t32_sd_drop(vi);.*//'
mut keep-stream '/^void t32_core_sensor_driver_gone/,/^}/s/			t32_sensor_stream(vi, 0);/			;/'
mut keep-channels '/^void t32_core_sensor_driver_gone/,/^}/s/	t32_fs_stop_streaming();.*//'
mut off-not-due '/^void t32_core_sensor_driver_gone/,/^}/s/ || vi->sensor_off_due//'
mut any-driver '/^static bool t32_vi_uses/,/^}/s/ && vi->client->dev.*;/;/'
mut close-race '/^static int t32_isp_release/,/^}/s/mutex_\(un\)*lock(&t32_open_lock);/;/'
echo "$N: PASS ($n mutants killed)"
