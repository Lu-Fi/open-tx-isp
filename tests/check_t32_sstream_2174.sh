#!/bin/sh
# T32/T33 /dev/tx-isp STREAMON / STREAMOFF state gates (openimp #2174): the driver bodies in t32_sstream_2174_host.c
# against the transcribed vendor ispcore_video_s_stream; t32_isp_ioctl must call the gates and the channel stop
# before core.lock.  Every mutant must fail (a mutant that does not build is an error).  Usage: check_t32_sstream_2174.sh [driver dir]
D=${1:-$(dirname "$0")/../driver}
CC=${CC:-cc}
HOST=$(dirname "$0")/t32_sstream_2174_host.c
T=$(mktemp -d /tmp/t32sstream.XXXXXX) || exit 1
trap 'rm -rf "$T"' EXIT
body() { awk -v s="$2" 'index($0, s) == 1 && !/;$/ {on = 1} on {print} on && /^}/ {exit}' "$1"; }
run() { # <core.c> <fs.c> <tag>; rc 2 = does not build
	{ body "$1" 'static int t32_ioc_streamon('; body "$1" 'static int t32_ioc_streamoff('; body "$1" 'static void t32_ioc_stop_channels('
	  body "$2" 'void t32_fs_stop_streaming('; } | sed 's/T32_SSTREAM_LINE/2945/' >"$T/$3.b"
	[ "$(grep -c '^}' "$T/$3.b")" = 4 ] || return 2
	awk -v bf="$T/$3.b" '$0 == "SS_BODIES" {while ((getline l < bf) > 0) print l; next} {print}' "$HOST" >"$T/$3.c"
	$CC -O1 -w "$T/$3.c" -o "$T/$3" 2>"$T/$3.err" || return 2
	"$T/$3" >"$T/$3.log" 2>&1 || return 1
}
wire() { # <core.c>: the ioctl calls the gates, the channel stop before core.lock
	b=$(body "$1" 'static long t32_isp_ioctl(')
	echo "$b" | grep -q 'ret = t32_ioc_streamon(vi);' && echo "$b" | grep -q 'ret = t32_ioc_streamoff(vi);' &&
		echo "$b" | grep -n 't32_ioc_stop_channels(vi, cmd, arg);\|mutex_lock(&core.lock);' | head -1 | grep -q t32_ioc_stop_channels
}
c=$D/t32/tx_isp_t32_core.c fs=$D/t32/tx_isp_t32_fs.c
[ -f "$c" ] && [ -f "$fs" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
run "$c" "$fs" ok || { echo "t32_sstream_2174: FAIL"; head -6 "$T/ok.log" "$T/ok.err" 2>/dev/null; exit 1; }
wire "$c" || { echo "t32_sstream_2174: t32_isp_ioctl does not use the gates / stops the channels after core.lock"; exit 1; }
n=0
mut() { # <name> <core|fs|wire> <sed>
	n=$((n + 1))
	if [ "$2" = fs ]; then sed "$3" "$fs" >"$T/f$n.c"; cmp -s "$fs" "$T/f$n.c" && { echo "t32_sstream_2174: mutant $1 did not apply"; exit 1; }
		run "$c" "$T/f$n.c" m$n; r=$?
	else sed "$3" "$c" >"$T/c$n.c"; cmp -s "$c" "$T/c$n.c" && { echo "t32_sstream_2174: mutant $1 did not apply"; exit 1; }
		if [ "$2" = wire ]; then wire "$T/c$n.c"; r=$?; [ $r = 0 ] || r=1; else run "$T/c$n.c" "$fs" m$n; r=$?; fi
	fi
	[ $r = 2 ] && { echo "t32_sstream_2174: mutant $1 does not build"; exit 1; }
	[ $r = 0 ] && { echo "t32_sstream_2174: mutant $1 survived"; exit 1; }
	echo "t32_sstream_2174: mutant $1 killed"
}
mut on-no-input-gate core '/^static int t32_ioc_streamon(/,/^}/s/	if (!vi->input_on) {/	if (0) {/'
mut on-restart core '/^static int t32_ioc_streamon(/,/^}/{/	if (vi->streaming)/{N;d}}'
mut off-no-gate core '/^static int t32_ioc_streamoff(/,/^}/s/	if (!vi->input_on \&\& !vi->streaming) {/	if (0) {/'
mut off-gate-input-only core '/^static int t32_ioc_streamoff(/,/^}/s/	if (!vi->input_on \&\& !vi->streaming) {/	if (!vi->input_on) {/'
mut off-always core '/^static int t32_ioc_streamoff(/,/^}/s/return vi->streaming || vi->sensor_off_due ? t32_sensor_stream(vi, 0) : 0;/return t32_sensor_stream(vi, 0);/'
mut off-rc core '/^static int t32_ioc_streamoff(/,/^}/{0,/return -1;/s/return -1;/return 0;/}'
mut on-rc core '/^static int t32_ioc_streamon(/,/^}/{0,/return -1;/s/return -1;/return -22;/}'
mut no-print core '/^static int t32_ioc_streamon(/,/^}/{/isp_printf(2,/d}'
mut stop-no-channels core '/^static void t32_ioc_stop_channels(/,/^}/s/		t32_fs_stop_streaming();/		(void)0;/'
mut stop-not-release core '/^static void t32_ioc_stop_channels(/,/^}/s/ \&\& cmd != T32_IOC_RELEASE_SENSOR//'
mut stop-any-cmd core '/^static void t32_ioc_stop_channels(/,/^}/s/	if (cmd != T32_IOC_STREAMOFF \&\& cmd != T32_IOC_RELEASE_SENSOR)/	if (0)/'
mut stop-bad-pointer core '/^static void t32_ioc_stop_channels(/,/^}/s/	if (cmd == T32_IOC_STREAMOFF \&\& T32_GET(arg, ia))/	if (0)/'
mut stop-get-release core '/^static void t32_ioc_stop_channels(/,/^}/s/	if (cmd == T32_IOC_STREAMOFF \&\& T32_GET/	if (T32_GET/'
mut stop-when-idle core '/^static void t32_ioc_stop_channels(/,/^}/s/	if (on)$/	if (1)/'
mut fs-all-channels fs '/^void t32_fs_stop_streaming(/,/^}/s/		if (fchan\[c\].streaming)/		if (1)/'
mut fs-first-only fs '/^void t32_fs_stop_streaming(/,/^}/s/	for (c = 0; c < T32_MSCA_CHANNELS; c++) {/	for (c = 0; c < 1; c++) {/'
mut wire-on wire '/^static long t32_isp_ioctl(/,/^}/s/ret = t32_ioc_streamon(vi);/ret = t32_sensor_stream(vi, 1);/'
mut wire-after-lock wire '/^static long t32_isp_ioctl(/,/^}/{/	t32_ioc_stop_channels(vi, cmd, arg);/d;s/	core.ioctls++;/	core.ioctls++;\n	t32_ioc_stop_channels(vi, cmd, arg);/}'
# openimp #2485: the bin lookup walks the buffer list under its lock in both builds
grep -q '^#define T32_ALLOC_LOCK()	spin_lock(&t32_alloc_lock)$' "$c" && [ "$(grep -c '^#define T32_ALLOC_LOCK()' "$c")" = 1 ] &&
	body "$c" 'int t32_core_iq_bin(' | awk '/T32_ALLOC_LOCK\(\)/ {l = 1} /T32_ALLOC_UNLOCK\(\)/ {l = 0} /list_for_each_entry/ && !l {b = 1} /^		return/ && l {b = 1} END {exit b}' ||
	{ echo "t32_sstream_2174: t32_core_iq_bin walks core.allocs without t32_alloc_lock"; exit 1; }
echo "t32_sstream_2174: PASS ($n mutants killed)"
