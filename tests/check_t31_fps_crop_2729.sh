#!/bin/sh
# check_t31_fps_crop_2729.sh [--mutate] [driver/t31]   (Lu-Fi/openimp #2729)
# A frame rate that leaves the scaler no time for the active crop is refused and the sensor gets its old rate back.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}; t=$(dirname "$0")
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
run() { # core.c module.c
	{
		awk '/^static bool tisp_fcrop_clock_fits\(/ {p = 1} /^\/\* First eight words of the channel/ {exit} p' "$1"
		awk '/^int sensor_fps_control_packed\(/ {p = 1} p {print} p && /^}/ {exit}' "$2"
	} > "$T/t31_fps_crop_cut.h"
	${HOSTCC:-gcc} -O1 -Wall -Wno-unused -I"$T" -I"$d" -o "$T/x" "$t/t31_fps_crop_2729_host.c" 2> "$T/err" || { head -5 "$T/err"; return 3; }
	"$T/x"
}
run "$d/tx_isp_core.c" "$d/tx_isp_module.c" || exit 1
[ $mut = 1 ] || exit 0
n=0; bad=0
m() { # file sed-expression
	n=$((n + 1)); cp "$d/tx_isp_core.c" "$T/c.c"; cp "$d/tx_isp_module.c" "$T/m.c"
	sed -i "$2" "$T/$1.c"
	run "$T/c.c" "$T/m.c" > "$T/out"; r=$?
	[ $r = 1 ] || { echo "mutant $n (rc $r) not killed: $2"; bad=1; }
}
m m 's/!tisp_fcrop_rate_fits()/0/'
m m 's/u32 back_fps = old_fps/u32 back_fps = packed_fps/'
m m 's/(old_fps >> 16) && (old_fps & 0xffff) &&/1 \&\&/'
m m 's/&& old_fps != packed_fps//'
m m '/^        mutex_unlock(&sensor_ops_call_mutex);$/d'
m c 's/return !win_w || !win_h || tisp/return tisp/'
m c 's/tisp_channel_attr_word(ds0_attr, 12);$/ds0_attr[11];/'
[ $bad = 0 ] && echo "PASS $n mutants killed"
exit $bad
