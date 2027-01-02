#!/bin/sh
# check_t2x_audit_1201.sh [driver/t20]   (Lu-Fi/openimp #1089-#1092, #1097, #1098, #1123)
# Source-level guards for the T10/T20 audit fixes of 2026-12-01 whose behaviour is proven in
# QEMU (-M ingenic-t10 / ingenic-t20, audit t10-audit1201): each check fails on the code before.
d=${1:-$(dirname "$0")/../driver/t20}
FW=$("$(dirname "$0")/t20_fw/onefile.sh" "$d")
CORE=$("$(dirname "$0")/t20_fw/corefile.sh" "$d")
s=$d
[ -f "$s/tx_isp_t20_irq_line.c" ] || { echo "usage: $0 [driver/t20]" >&2; exit 2; }
fail=0
chk() { grep -q -- "$2" "$1" || { echo "check_t2x_audit_1201: missing in ${1#$d/}: $3"; fail=1; }; }
nochk() { if grep -q -- "$2" "$1"; then echo "check_t2x_audit_1201: still in ${1#$d/}: $3"; fail=1; fi; }
# #1089 day/night switch atomic (irqs off like the vendor frame-end IRQ) and under the tuning lock
chk "$CORE" 'local_irq_save(dn_flags);' '#1089 irq-off day/night table switch'
chk "$CORE" 'mutex_lock(&tuning->mlock);' '#1089 tuning mlock in the day/night work'
chk "$CORE" 'ret = apical_isp_day_or_night_switch(core);' '#1089 work calls the locked wrapper'
# #1090 only enabled sources are dispatched, core ISR respects status
chk "$CORE" 'if (!(status & TX_ISP_TOP_IRQ_ISP)) {' '#1090 core ISR status gate'
# #1123 F1: a latched source outside the enable set is not acked and not claimed; line off while
# TOP_IRQ_ENABLE is 0 (vendor tx_isp_disable_irq), requested without auto-enable to match
chk "$s/tx_isp_t20_irq_line.c" 'pending = raw & enable;' '#1123 ack only enabled sources'
chk "$s/tx_isp_t20_irq_line.c" 'return IRQ_NONE;' '#1123 IRQ_NONE for non-enabled-only interrupts'
chk "$s/tx_isp_t20_irq_line.c" 'disable_irq_nosync(irq_dev->irq);' '#1123 line off when ENABLE becomes 0'
chk "$s/tx_isp_t20_irq_line.c" 'irq_set_status_flags(irq, IRQ_NOAUTOEN);' '#1123 request without auto-enable'
nochk "$s/tx_isp_t20_irq_line.c" 'tx_isp_clear_irq(irqdev, state' '#1123 ack of the raw status'
# #1123 F5: NULL hostdata must not unregister the client (sensor remove() reads hostdata)
awk '/if \(!sensor\) \{/{p=1} p{print} p&&/return -ISP_ERROR;/{exit}' "$s/tx_isp_t20_input_sensor.c" | grep -q "i2c_unregister_device(client);" &&
  { echo "check_t2x_audit_1201: #1123 F5 NULL-hostdata path unregisters the client"; fail=1; }
# #1123 F7: wait loops bounded by wall time, not by an iteration count
nochk "$s/tx_isp_t20_input_vic.c" 'i < 5000' '#1123 F7 VIC wait counted in iterations'
nochk "$CORE" 'i < 5000 && (APICAL_READ_32' '#1123 F7 DMA writer wait counted in iterations'
# #1091 QBUF/DQBUF serialised, lock dropped across the vb2 wait
nochk "$s/tx_isp_t20_chan_node.c" 'v4l2_disable_ioctl_locking(vfd, VIDIOC_QBUF);' '#1091 QBUF without lock'
nochk "$s/tx_isp_t20_chan_node.c" 'v4l2_disable_ioctl_locking(vfd, VIDIOC_DQBUF);' '#1091 DQBUF without lock'
chk "$s/tx_isp_t20_chan_node.c" '	mutex_unlock(&vdev->mlock);' '#1091 wait_prepare drops mlock'
# #1123 F6: the hooks must be wired the right way round (prepare = unlock before the sleep,
# finish = lock after it) and each helper must do what its name says; swapped hooks fail here.
chk "$s/tx_isp_t20_chan_node.c" '^	OSDEP_VB2_WAIT_OPS(frame_channel_vb2_unlock, frame_channel_vb2_lock)' '#1123 F6 wait_prepare = unlock, wait_finish = lock'
chk "$d/tx_isp_t20_osdep_video.h" '^#define OSDEP_VB2_WAIT_OPS(unlock, lock)[[:space:]]*\.wait_prepare = unlock, \.wait_finish = lock,$' '#1123 F6 order of the 3.10 hooks'
body() { awk -v f="$2" '$0 ~ "^static void " f "\\(" {p=1} p {print} p && /^}/ {exit}' "$1"; }
body "$s/tx_isp_t20_chan_node.c" frame_channel_vb2_unlock | grep -q 'mutex_unlock(&vdev->mlock);' &&
  ! body "$s/tx_isp_t20_chan_node.c" frame_channel_vb2_unlock | grep -q 'mutex_lock(' ||
  { echo "check_t2x_audit_1201: #1123 F6 frame_channel_vb2_unlock does not (only) unlock"; fail=1; }
body "$s/tx_isp_t20_chan_node.c" frame_channel_vb2_lock | grep -q 'mutex_lock(&vdev->mlock);' &&
  ! body "$s/tx_isp_t20_chan_node.c" frame_channel_vb2_lock | grep -q 'mutex_unlock(' ||
  { echo "check_t2x_audit_1201: #1123 F6 frame_channel_vb2_lock does not (only) lock"; fail=1; }
# #1092 AWB statistics read in the IRQ, calculation in the firmware thread
chk "$FW" 'void tx_isp_t20_simple_awb_thread(void)' '#1092 thread-side AWB'
chk "$CORE" '		tx_isp_t20_simple_awb_thread();' '#1092 firmware thread calls it'
# #1097 SPI sensor / missing hostdata
chk "$s/tx_isp_t20_input_sensor.c" 'SPI sensor %s is not supported' '#1097 SPI branch returns'
chk "$s/tx_isp_t20_input_sensor.c" 'has no sensor data' '#1097 NULL hostdata check'
# #1098 hardening batch
chk "$FW" '> 0xf8u - 4u)' '#1098 APICAL_READ_32 ext bound'
chk "$FW" 'if (offset > 0xf8u - 2u)' '#1098 APICAL_READ_16 ext bound'
chk "$FW" 'if (sample_size > 4)' '#1098 i2c sample bound'
chk "$s/tx_isp_t20_input_vic.c" 'goto clk_failed;' '#1098 VIC clock failure fails the probe'
chk "$d/tx_isp_t20_osdep_video.c" 'static unsigned int t20_mmap_live;' '#1098 MMAP pool not LIFO-only'
chk "$CORE" 'buf = kzalloc((count+2), GFP_KERNEL);' '#1098 sen_reg parse room'
chk "$s/tx_isp_t20_chan_node.c" 'if (mutex_lock_interruptible(&vdev->mlock))' '#1098 atomic open check'
nochk "$s/tx_isp_t20_input_csi.c" '	mdelay(10);' '#1098 P5 busy wait at MIPI start'
chk "$CORE" '#error "driver/t20 (T10/T20) ISR relies on a uniprocessor kernel' '#1098 B8 UP guard'
[ $fail = 0 ] && echo "check_t2x_audit_1201: PASS"
exit $fail
