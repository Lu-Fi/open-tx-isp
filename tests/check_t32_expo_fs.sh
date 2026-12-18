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
body() { awk -v s="$2" 'index($0, s) == 1 && !/\);[ \t]*$/ {on = 1} on {print} on && /^}/ {exit}' "$1"; }	# not a prototype
need() { echo "$1" | grep -q -- "$2" || { echo "check_t32_expo_fs: $3"; fail=1; }; }
# The AE frame runs like the vendor's (all in its hard IRQ: tisp_ae_interrupt_static 0x3270c ->
# tisp_ae_long_ev_alloc, tisp_ae_calc_process): promptly in an RT kthread woken by the interrupt, the setter
# queues the word, the ISP gain words go out before the calc, the AE events run after the AWB work (event thread).
w=$(body "$ae" 'static void aec_frame(')
[ -n "$w" ] || { echo "check_t32_expo_fs: no aec_frame"; fail=1; }
echo "$w" | grep -q 't32_core_sensor_expo' && { echo "check_t32_expo_fs: the AE frame writes the sensor directly (must queue for the frame start)"; fail=1; }
s=$(body "$ae" 'static u32 drv_sensor(')
need "$(echo "$s" | grep -A2 'case T32_SNS_SET_AGAIN:')" 'aec_expo_update();' 'the analog gain setter does not queue the exposure word (vendor sensor_set_analog_gain 0x13c6c)'
need "$(body "$ae" 'static void aec_expo_update(')" 'aec_fs_queue(packed);' 'aec_expo_update does not queue the exposure'
ia=$(echo "$w" | grep -n 'aec_in_work = true;' | head -1 | cut -d: -f1); ii=$(echo "$w" | grep -n 't32_aec_irq(&aec);' | head -1 | cut -d: -f1)
fl=$(echo "$w" | grep -n 'aec_flush();' | head -1 | cut -d: -f1); cc=$(echo "$w" | grep -n 't32_aec_calc(&aec);' | head -1 | cut -d: -f1)
ev=$(echo "$w" | grep -n 'schedule_work(&aec_ev_work);' | head -1 | cut -d: -f1)
if [ -z "$ia" ] || [ -z "$ii" ] || [ -z "$fl" ] || [ -z "$cc" ] || [ -z "$ev" ] || [ "$ia" -ge "$ii" ] || [ "$ii" -ge "$fl" ] || [ "$fl" -ge "$cc" ] || [ "$cc" -ge "$ev" ]; then
	echo "check_t32_expo_fs: aec_frame order must be: events deferred, irq part, ISP gain flush, calc, event work"; fail=1
fi
need "$(body "$ae" 'static void drv_event(')" 'if (!aec_in_work) {' 'drv_event does not defer the AE events while the frame runs'
a=$(body "$ae" 'static int aec_thread(')
need "$a" 'sched_priority = 98' 'AE thread is not priority 98 (below the frame-start sender)'
need "$a" 'SCHED_FIFO' 'AE thread is not SCHED_FIFO'
need "$a" 'aec_frame();' 'AE thread does not run the AE frame'
k=$(body "$ae" 'void t32_aec_kick(')
echo "$k" | grep -q 'schedule_work' && { echo "check_t32_expo_fs: the AE interrupt queues a work item (behind the AWB work) instead of waking the AE thread"; fail=1; }
need "$k" 'wake_up(&aec_wq);' 'the AE interrupt does not wake the AE thread'
t=$(body "$ae" 'static int aec_fs_thread(')
need "$t" 'sched_priority = 99' 'frame-start thread is not priority 99 (vendor fs_work_kthread)'
need "$t" 'SCHED_FIFO' 'frame-start thread is not SCHED_FIFO'
need "$t" 't32_core_sensor_expo(v)' 'frame-start thread does not send the queued exposure'
need "$t" ', 200);' 'frame-start wait has no 200 tick timeout (vendor wait_for_completion_timeout 200)'
i=$(body "$hw" 'static irqreturn_t t32_vic_irq(')
need "$i" 'if ((vic0_sta & 0x10) && !(readl(isp_base + T32_VIC_BASE(0) + 0x20c) & 7))' 'VIC 0 frame start (index 0) gate missing'
need "$i" 't32_aec_frame_start();' 'VIC interrupt does not wake the frame-start sensor write'
x=$(body "$ae" 'void t32_aec_detach(')
c=$(echo "$x" | grep -n 'WRITE_ONCE(aec_task, NULL);' | head -1 | cut -d: -f1)
k=$(echo "$x" | grep -n 'WRITE_ONCE(aec_fs_task, NULL);' | head -1 | cut -d: -f1)
if [ -z "$c" ] || [ -z "$k" ] || [ "$c" -ge "$k" ]; then
	echo "check_t32_expo_fs: detach must stop the frame-start thread after the AE thread"; fail=1
fi
[ $fail -eq 0 ] && echo "check_t32_expo_fs: ok"
exit $fail
