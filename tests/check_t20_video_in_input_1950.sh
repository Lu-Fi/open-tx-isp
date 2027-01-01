#!/bin/sh
# openimp #1950: T10/T20 video-in: G_INPUT without an active sensor returns an error (stock dereferences NULL),
# ENUMINPUT / S_INPUT use a found flag instead of reading "sensor->index" through the list head.  Host test on
# the real function text; --mutate removes each guard and must fail.  A-08: a failed S_INPUT unwinds (prepare /
# init undo their own work, an init failure unprepares once) and leaves no active sensor.  Beyond vendor (docs/BEYOND_VENDOR.md).
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=$d/../driver/t20/sdk/source/tx-isp-video-in.c
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
awk '/^static long subdev_core_ops_enum_input\(/{f=1} /^static long subdev_core_ops_streamon\(/{f=0} f' "$SRC" > "$w/fn.0"
# the two forms of osdep_input_name() in tx_isp_t20_osdep.h: first 7.x, then 3.10
{ echo '#ifdef TX_ISP_T20_K7'; grep '^#define osdep_input_name' "$d/../driver/t20/tx_isp_t20_osdep.h" | sed '2i #else'; echo '#endif'; cat "$w/fn.0"; } > "$w/fn.c"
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
	# A-08 (S_INPUT error unwinding)
	pmut() { # name, perl -0 expression
		perl -0pe "$2" "$w/fn.c" > "$w/m.c"
		cmp -s "$w/fn.c" "$w/m.c" && { echo "FAIL: mutant $1 did not change the source"; exit 1; }
		if run "$w/m.c" > "$w/m.log" 2>&1; then echo "FAIL: mutant $1 passes"; exit 1; fi
		n=$((n + 1))
	}
	pmut a08_labels 's/err_init:\n\ttx_isp_pipeline_call\(vi->p, unprepare\);\nerr_prepare:\n/err_prepare:\n\ttx_isp_pipeline_call(vi->p, unprepare);\nerr_init:\n/'
	pmut a08_active 's/(err_sync:\n[^\n]*\n)\tvi->active = NULL;/$1\t;/'
	mut a08_sync_ret '0,/^			ret = arg.ret;$/{//d}'
	pmut a08_sync_ret2 's/\t\tret = arg.ret;\n(\t\tgoto err_sync;)/$1/'
	echo "check_t20_video_in_input_1950: $n mutants die"
fi
