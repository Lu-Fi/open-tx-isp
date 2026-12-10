#!/bin/sh
# check_t32_expo_fs.sh [driver/t32]   (Lu-Fi/openimp#1327)
# The T32 AE must hand the sensor exposure over at the next VIC 0 frame start like the module vendor
# tx-isp-t32.ko (71bfc866): sensor_set_integration_time / sensor_set_analog_gain only queue the packed word
# (core sensor control entry 6), isp_vic_interrupt_service_routine 0x1eb0..0x1f48 completes fs_work_comp on a
# VIC 0 frame start with frame index (0x20c & 7) == 0, and fs_work_kthread (SCHED_FIFO 99) sends it
# (ispcore_irq_fs_work0, 0x2000017).  A write straight from the AE work lands before or after the frame start
# by chance and the AE's exposure list no longer matches the frame (box: overshoot, rebound in a lamp fade).
d=${1:-$(dirname "$0")/../driver/t32}
ae=$d/tx_isp_t32_ae.c; hw=$d/tx_isp_t32_hw.c
[ -f "$ae" ] && [ -f "$hw" ] || { echo "usage: $0 [driver/t32]" >&2; exit 2; }
fail=0
body() { awk -v s="$2" 'index($0, s) == 1 {on = 1} on {print} on && /^}/ {exit}' "$1"; }
need() { echo "$1" | grep -q -- "$2" || { echo "check_t32_expo_fs: $3"; fail=1; }; }
w=$(body "$ae" 'static void aec_work_fn(')
echo "$w" | grep -q 't32_core_sensor_expo' && { echo "check_t32_expo_fs: the AE work writes the sensor directly (must queue for the frame start)"; fail=1; }
need "$w" 'aec_fs_queue(packed);' 'the AE work does not queue the exposure'
t=$(body "$ae" 'static int aec_fs_thread(')
need "$t" 'sched_priority = 99' 'frame-start thread is not priority 99 (vendor fs_work_kthread)'
need "$t" 'SCHED_FIFO' 'frame-start thread is not SCHED_FIFO'
need "$t" 't32_core_sensor_expo(v)' 'frame-start thread does not send the queued exposure'
need "$t" ', 200);' 'frame-start wait has no 200 tick timeout (vendor wait_for_completion_timeout 200)'
i=$(body "$hw" 'static irqreturn_t t32_vic_irq(')
need "$i" 'if ((s0 & 0x10) && !(readl(isp_base + T32_VIC_BASE(0) + 0x20c) & 7))' 'VIC 0 frame start (index 0) gate missing'
need "$i" 't32_aec_frame_start();' 'VIC interrupt does not wake the frame-start sensor write'
x=$(body "$ae" 'void t32_aec_detach(')
c=$(echo "$x" | grep -n 'cancel_work_sync(&aec_work);' | head -1 | cut -d: -f1)
k=$(echo "$x" | grep -n 'kthread_stop(t);' | head -1 | cut -d: -f1)
if [ -z "$c" ] || [ -z "$k" ] || [ "$c" -ge "$k" ]; then
	echo "check_t32_expo_fs: detach must stop the frame-start thread after the AE work is cancelled"; fail=1
fi
[ $fail -eq 0 ] && echo "check_t32_expo_fs: ok"
exit $fail
