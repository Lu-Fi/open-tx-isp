#!/bin/sh
# openimp #2532: T10/T20: the open of a frame channel node before the first ISP init must not reach the firmware
# (its crop FSM has no ISP pointer yet; stock tx-isp-t20.ko _update_ds 0x21920 reads through NULL = oops).
# The core refuses SET_CROP / SET_SCALER in STOP.  Host test on the real dispatcher; --mutate must fail.  Beyond vendor.
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=$d/../driver/t20/sdk/source/apical-isp/tx-isp-core.c
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
awk '/case TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_SET_CROP:/{f=1} /case TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_SCALER_CAP:/{f=0}
     /case TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_SET_SCALER:/{f=1} /case TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_STREAM_ON:/{exit} f' "$SRC" > "$w/fn.c"
[ -s "$w/fn.c" ] || { echo "FAIL: SET_CROP / SET_SCALER cases not found"; exit 1; }
cat > "$w/t.c" <<'C'
#include <errno.h>
#include <stdio.h>
enum { TX_ISP_STATE_STOP, TX_ISP_STATE_START, TX_ISP_STATE_RUN };
enum { TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_SET_CROP = 1, TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_SET_SCALER };
typedef struct { int index; } frame_chan_vdev_t;
struct core { int state; };
#define atomic_read(a) (*(a))
static int crops, scalers;
static int isp_core_frame_channel_set_crop(void *c, long v) { crops++; return 1; }
static int isp_core_frame_channel_set_scaler(void *c, long v) { scalers++; return 1; }
static void t2x_fcrop_chan_changed(void *c, int i) { }
static int call(struct core *core, int cmd)
{
	struct { long value; } c = { 0 }, *ctl = &c;
	int ret = 0;
	switch (cmd) {
#include FN_FILE
	}
	return ret;
}
int main(void)
{
	struct core c = { TX_ISP_STATE_STOP };
	int s;
	if (call(&c, 1) != -EPERM || call(&c, 2) != -EPERM || crops || scalers) { puts("FAIL: crop / scaler reach the firmware in STOP"); return 1; }
	for (s = TX_ISP_STATE_START; s <= TX_ISP_STATE_RUN; s++) {
		c.state = s;
		if (call(&c, 1) != 1 || call(&c, 2) != 1) { puts("FAIL: crop / scaler refused while running"); return 1; }
	}
	return !(crops == 2 && scalers == 2);
}
C
run() { $CC -O1 -w -DFN_FILE="\"$1\"" -o "$w/t" "$w/t.c" && "$w/t"; }
run "$w/fn.c"
if [ "$1" = "--mutate" ]; then
	n=0
	for k in 1 2; do	# drop the guard of one case
		awk -v k=$k '/if \(atomic_read\(&core->state\) == TX_ISP_STATE_STOP\) \{/ && ++c == k {s=1} !s; s && /^\t\t\t}/ {s=0}' "$w/fn.c" > "$w/m.c"
		cmp -s "$w/fn.c" "$w/m.c" && { echo "FAIL: mutant $k did not change the source"; exit 1; }
		if run "$w/m.c" > "$w/m.log" 2>&1; then echo "FAIL: mutant $k passes"; exit 1; fi
		n=$((n + 1))
	done
	sed 's/== TX_ISP_STATE_STOP/!= TX_ISP_STATE_RUN/' "$w/fn.c" > "$w/m.c"
	if run "$w/m.c" > "$w/m.log" 2>&1; then echo "FAIL: mutant start_refused passes"; exit 1; fi
	echo "check_t20_chan_open_early_2532: $((n + 1)) mutants die"
fi
