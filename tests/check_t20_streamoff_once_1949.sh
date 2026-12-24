#!/bin/sh
# openimp #1949: T10/T20 isp_core_frame_channel_streamoff stops a channel once when two stoppers race (frame
# channel STREAMOFF vs isp_core_video_s_stream(0)).  Host model on the real function text; --mutate removes the
# stop lock and must fail (chan_state decremented twice).  Beyond vendor: stock 0xea48 has the same two locked
# sections without a common lock (docs/BEYOND_VENDOR.md).
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=$d/../driver/t20/sdk/source/apical-isp/tx-isp-core.c
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
cut_fn() { awk '/^static int isp_core_frame_channel_streamoff_locked\(/{f=1} /^static int isp_core_frame_channel_queue_buffer\(/{f=0} f' "$SRC" > "$1"; }
cut_fn "$w/fn.c"
grep -q 'mutex_lock(&core->stop_lock);' "$w/fn.c" || { echo "FAIL: stop lock not found in isp_core_frame_channel_streamoff"; exit 1; }
grep -q 'mutex_init(&core_dev->stop_lock);' "$SRC" || { echo "FAIL: stop_lock is never initialised"; exit 1; }
run() { $CC -O1 -w -fno-pie -no-pie -DFN_FILE="\"$1\"" -o "$w/t" "$d/t20_streamoff_once_1949_host.c" && "$w/t"; }
run "$w/fn.c"
if [ "$1" = "--mutate" ]; then
	sed -e '/mutex_lock(&core->stop_lock);/d' -e '/mutex_unlock(&core->stop_lock);/d' "$w/fn.c" > "$w/m1.c"
	if run "$w/m1.c" > "$w/m1.log" 2>&1; then echo "FAIL: mutant without the stop lock passes"; exit 1; fi
	grep -q 'chan_state' "$w/m1.log" || { cat "$w/m1.log"; echo "FAIL: mutant died for another reason"; exit 1; }
	# mutant 2: the #406 early return no longer tests STOP -> the waiting stopper stops again
	sed -e 's/if (chan->state == TX_ISP_STATE_STOP) {/if (0) {/' "$w/fn.c" > "$w/m2.c"
	if run "$w/m2.c" > "$w/m2.log" 2>&1; then echo "FAIL: mutant without the stopped test passes"; exit 1; fi
	echo "check_t20_streamoff_once_1949: 2 mutants die"
fi
