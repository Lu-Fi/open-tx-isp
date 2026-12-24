#!/bin/sh
# openimp #1950: T10/T20 video-in: G_INPUT without an active sensor returns an error (stock dereferences NULL),
# ENUMINPUT / S_INPUT use a found flag instead of reading "sensor->index" through the list head.  Host test on
# the real function text; --mutate removes each guard and must fail.  Beyond vendor (docs/BEYOND_VENDOR.md).
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=$d/../driver/t20/sdk/source/tx-isp-video-in.c
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
awk '/^static long subdev_core_ops_enum_input\(/{f=1} /^static long subdev_core_ops_streamon\(/{f=0} f' "$SRC" > "$w/fn.c"
[ -s "$w/fn.c" ] || { echo "FAIL: input functions not found in $SRC"; exit 1; }
run() { $CC -O1 -w -fno-pie -no-pie -DFN_FILE="\"$1\"" -o "$w/t" "$d/t20_video_in_input_1950_host.c" && "$w/t"; }
run "$w/fn.c"
if [ "$1" = "--mutate" ]; then
	n=0
	mut() { # name, sed expression
		sed -e "$2" "$w/fn.c" > "$w/m.c"
		cmp -s "$w/fn.c" "$w/m.c" && { echo "FAIL: mutant $1 did not change the source"; exit 1; }
		if run "$w/m.c" > "$w/m.log" 2>&1; then echo "FAIL: mutant $1 passes"; exit 1; fi
		n=$((n + 1))
	}
	mut get_input_null 's/^	if (!vi->active)$/	if (0)/'
	mut enum_found 's/^	if(!found)$/	if(sensor->index != input->index)/'
	mut set_found 's/^	if(!found){$/	if(sensor->index != *index){/'
	echo "check_t20_video_in_input_1950: $n mutants die"
fi
