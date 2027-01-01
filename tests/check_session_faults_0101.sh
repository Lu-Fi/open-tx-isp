#!/bin/sh
# check_session_faults_0101.sh   (openimp #2714 #2715 #2716 #2717)
# Calls outside a stream: source rules + the auto zoom window check of T32 / T33 on the host.
H=$(cd "$(dirname "$0")" && pwd); D=${DRIVER_DIR:-$H/../driver}; bad=0
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
no() { echo "check_session_faults_0101: $1"; bad=1; }
body() { awk -v n="$2" 'index($0, n "(") && /^[a-z]/ && !/;$/ && !/,$/{p=1} index($0, n "(") && /^[a-z]/ && /,$/{h=1} h&&/\)$/{p=1;h=0} h&&/;$/{h=0} p{print} p&&/^}/{exit}' "$D/$1"; }
T21=t21/tx_isp_t21_recovered.c; T30=t30/tx_isp_t30_recovered.c; T40=t40/tx_isp_t40_recovered.c; T41=t41/tx_isp_t41_recovered.c

# a failed S_INPUT leaves no sensor selected
for f in $T21 $T30 $T41; do
	body $f subdev_sensor_ops_set_input | awk '/^undo:/{u=1} u&&/active(\[vinum\])? = NULL;/{print "ok"; exit}' | grep -q ok || no "$f: failed S_INPUT leaves the sensor selected"
done
# STREAMON without a sensor, and a refused VIC start is not "running"
body $T21 vic_core_s_stream | grep -q -- '->sensor)$' || no "T21 VIC start without a sensor"
body $T21 vic_core_s_stream | awk '/tx_isp_vic_start/{s=1} s&&/if \(!ret\)/{print "ok"; exit} s&&/state = 4/{exit}' | grep -q ok || no "T21 VIC counts a refused start as running"
body $T30 tx_isp_vic_start | grep -q 'if (!attr)' || no "T30 VIC start without a sensor"
body $T30 csi_video_s_stream | grep -q 'if (!csi->vin.attr)' || no "T30 CSI stream without a sensor"
# T21 DQBUF is done with the buffer before it gives the lock back
awk '/case 0xc0445611:/{c=1} c&&/__private_spin_lock_irqsave/{l=1} c&&/private_spin_unlock_irqrestore/{l=0} c&&/__fill_v4l2_buffer/{print l; exit}' "$D/$T21" | grep -qx 1 || no "T21 DQBUF reads the buffer without the lock"
# T41: the teardown excludes the tuning controls, start / stop requests run one at a time
body $T41 ispcore_core_ops_init | awk '/mutex_lock\(&t41_tuning_mutex\)/{l=1} /mutex_unlock\(&t41_tuning_mutex\)/{l=0} /tisp_deinit\(vinum\)|tisp_disable_tuning\(\)/{print l; if (++n == 2) exit}' | tr -d '\n' | grep -qx 11 || no "T41 teardown without the tuning lock"
body $T41 " isp_core_tunning_unlocked_ioctl" | awk '/mutex_lock\(&t41_tuning_mutex\)/{l++} l==2&&/148\) != 3/{print "ok"; exit} /ioctl_body/{exit}' | grep -q ok || no "T41 tuning state not tested under the lock"
grep -q '\.unlocked_ioctl = .*t41_tx_isp_ioctl_entry' "$D/$T41" || no "T41 start / stop requests in parallel"
# WaitFrameDone: two waiters do not clear each other's flag
grep -qE 'frame_done_(cond|seq) = 0;$' "$D/t31/tx_isp_frame_done.c" && no "T31 waiters share a flag"
grep -q 'tx_isp_t30_frame_done_cond) = 0' "$D/t30/tx_isp_t30_tuning_ctl.h" && no "T30 waiters share a flag"
for f in $T40 $T41; do body $f isp_frame_done_wait | grep -q 'WRITE_ONCE(\*cond, 0)' && no "$f waiters share a flag"; done
# auto zoom window
grep -q 't32_zoom_ok(buf, t32_tc_sw, t32_tc_sh)' "$D/t32/tx_isp_t32_tunctl.c" || no "T32 / T33 auto zoom window not tested"
cat > "$T/z.c" <<'C'
#include <stdio.h>
#include "tx_isp_t32_zoomchk.h"
static int z(unsigned e, unsigned x, unsigned y, unsigned w, unsigned h, unsigned sw, unsigned sh)
{
	unsigned b[15] = { 0 };
	b[2] = e; b[5] = x; b[8] = y; b[11] = w; b[14] = h;
	return t32_zoom_ok(b, sw, sh);
}
int main(void)
{
	int bad = 0;
	bad |= !z(1, 0, 0, 1920, 1080, 1920, 1080) || !z(1, 960, 540, 960, 540, 1920, 1080);
	bad |= z(1, 961, 540, 960, 540, 1920, 1080) || z(1, 960, 541, 960, 540, 1920, 1080);
	bad |= z(1, 0, 0, 0, 1080, 1920, 1080) || z(1, 0, 0, 1920, 0, 0, 0) || z(1, -2u, 0, 4, 4, 1920, 1080);
	bad |= !z(0, 9999, 0, 0, 0, 1920, 1080) || !z(1, 0, 0, 640, 360, 0, 0);
	return bad;
}
C
${CC:-gcc} -Wall -Werror -I"$D/t32" -o "$T/z" "$T/z.c" 2>/dev/null && "$T/z" || no "auto zoom window check"
[ $bad = 0 ] && echo "check_session_faults_0101: ok"
exit $bad
