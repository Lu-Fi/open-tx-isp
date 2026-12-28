#!/bin/sh
# openimp #2230: T10/T20 isp_core_frame_channel_streamon runs under core->stop_lock like the
# stream-off (#1949), so a stream-on cannot run inside a core stream-off of the same channel (that one sleeps in the
# DMA wait between two locked sections).  Host model on the real function text (tests/t20_streamon_lock_2230_host.c);
# --mutate: without the lock in the stream-on, or with the lock dropped before the body, the model must fail.
# Beyond vendor: stock has no common lock either (docs/BEYOND_VENDOR.md).
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=$d/../driver/t20/sdk/source/apical-isp/tx-isp-core.c
N=check_t20_streamon_lock_2230
CC=${HOSTCC:-cc}
command -v "$CC" >/dev/null 2>&1 || { echo "$N: FAIL (no C compiler: the check cannot run)"; exit 1; }
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
awk '/^static int isp_core_frame_channel_streamon_locked\(/{f=1} /^static int isp_core_frame_channel_queue_buffer\(/{f=0} f' "$SRC" > "$w/fn.c"
grep -q '^static int isp_core_frame_channel_streamon(struct tx_isp_core_device \*core, int value)$' "$w/fn.c" ||
	{ echo "$N: FAIL (stream-on wrapper not found)"; exit 1; }
run() { $CC -O1 -w -fno-pie -no-pie -DFN_FILE="\"$1\"" -o "$w/t" "$d/t20_streamon_lock_2230_host.c" 2> "$w/cc.err" && "$w/t"; }
run "$w/fn.c" || { head -5 "$w/cc.err"; echo "$N: FAIL"; exit 1; }
if [ "$1" = "--mutate" ]; then
	awk '/^static int isp_core_frame_channel_streamon\(/{f=1} f&&/mutex_(un)?lock\(&core->stop_lock\);/{next} {print} /^}/{f=0}' "$w/fn.c" > "$w/m1.c"
	cmp -s "$w/fn.c" "$w/m1.c" && { echo "$N: mutant 1 not applied"; exit 1; }
	if run "$w/m1.c" > "$w/m1.log" 2>&1; then echo "$N: FAIL (mutant without the stream-on stop lock passes)"; exit 1; fi
	grep -q 'inside the' "$w/m1.log" || { cat "$w/m1.log"; echo "$N: FAIL (mutant 1 died for another reason)"; exit 1; }
	awk '/^static int isp_core_frame_channel_streamon\(/{f=1} f&&/mutex_lock\(&core->stop_lock\);/{print; print "\tmutex_unlock(&core->stop_lock);"; next} f&&/mutex_unlock\(&core->stop_lock\);/{next} {print} /^}/{f=0}' "$w/fn.c" > "$w/m2.c"
	cmp -s "$w/fn.c" "$w/m2.c" && { echo "$N: mutant 2 not applied"; exit 1; }
	if run "$w/m2.c" > "$w/m2.log" 2>&1; then echo "$N: FAIL (mutant with the lock dropped early passes)"; exit 1; fi
	[ -s "$w/cc.err" ] && { echo "$N: FAIL (mutant 2 does not build)"; exit 1; }
	echo "$N: 2 mutants die"
fi
echo "$N: PASS"
