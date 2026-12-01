#!/bin/sh
# check_t2x_audit_1201.sh [driver/t20]   (Lu-Fi/openimp #1089-#1092, #1097, #1098)
# Source-level guards for the T10/T20 audit fixes of 2026-12-01 whose behaviour is proven in
# QEMU (-M ingenic-t10 / ingenic-t20, audit t10-audit1201): each check fails on the code before.
d=${1:-$(dirname "$0")/../driver/t20}
s=$d/sdk/source
[ -f "$s/tx-isp-interrupt.c" ] || { echo "usage: $0 [driver/t20]" >&2; exit 2; }
fail=0
chk() { grep -q -- "$2" "$1" || { echo "check_t2x_audit_1201: missing in ${1#$d/}: $3"; fail=1; }; }
nochk() { if grep -q -- "$2" "$1"; then echo "check_t2x_audit_1201: still in ${1#$d/}: $3"; fail=1; fi; }
# #1089 day/night switch atomic (irqs off like the vendor frame-end IRQ) and under the tuning lock
chk "$s/apical-isp/tx-isp-core-tuning.c" 'local_irq_save(dn_flags);' '#1089 irq-off day/night table switch'
chk "$s/apical-isp/tx-isp-core-tuning.c" 'mutex_lock(&tuning->mlock);' '#1089 tuning mlock in the day/night work'
chk "$s/apical-isp/tx-isp-core.c" 'ret = apical_isp_day_or_night_switch(core);' '#1089 work calls the locked wrapper'
# #1090 only enabled sources are dispatched, core ISR respects status
chk "$s/tx-isp-interrupt.c" 'pending = state & (~mask) & enable;' '#1090 pending masked by TOP_IRQ_ENABLE'
chk "$s/apical-isp/tx-isp-core.c" 'if (!(status & TX_ISP_TOP_IRQ_ISP)) {' '#1090 core ISR status gate'
# #1091 QBUF/DQBUF serialised, lock dropped across the vb2 wait
nochk "$s/tx-isp-frame-channel.c" 'v4l2_disable_ioctl_locking(vfd, VIDIOC_QBUF);' '#1091 QBUF without lock'
nochk "$s/tx-isp-frame-channel.c" 'v4l2_disable_ioctl_locking(vfd, VIDIOC_DQBUF);' '#1091 DQBUF without lock'
chk "$s/tx-isp-frame-channel.c" '	mutex_unlock(&vdev->mlock);' '#1091 wait_prepare drops mlock'
# #1092 AWB statistics read in the IRQ, calculation in the firmware thread
chk "$d/tx_isp_t20_firmware.c" 'void tx_isp_t20_simple_awb_thread(void)' '#1092 thread-side AWB'
chk "$s/apical-isp/tx-isp-core.c" '		tx_isp_t20_simple_awb_thread();' '#1092 firmware thread calls it'
# #1097 SPI sensor / missing hostdata
chk "$s/tx-isp-video-in.c" 'SPI sensor %s is not supported' '#1097 SPI branch returns'
chk "$s/tx-isp-video-in.c" 'has no sensor data' '#1097 NULL hostdata check'
# #1098 hardening batch
chk "$d/tx_isp_t20_firmware.c" '> 0xf8u - 4u)' '#1098 APICAL_READ_32 ext bound'
chk "$d/tx_isp_t20_firmware.c" 'if (offset > 0xf8u - 2u)' '#1098 APICAL_READ_16 ext bound'
chk "$d/tx_isp_t20_firmware.c" 'if (sample_size > 4)' '#1098 i2c sample bound'
chk "$s/tx-isp-vic.c" 'goto clk_failed;' '#1098 VIC clock failure fails the probe'
chk "$s/tx-isp-videobuf.c" 'static unsigned int t20_mmap_live;' '#1098 MMAP pool not LIFO-only'
chk "$s/apical-isp/tx-isp-core.c" 'buf = kzalloc((count+2), GFP_KERNEL);' '#1098 sen_reg parse room'
chk "$s/tx-isp-frame-channel.c" 'if (mutex_lock_interruptible(&vdev->mlock))' '#1098 atomic open check'
nochk "$s/tx-isp-csi.c" '	mdelay(10);' '#1098 P5 busy wait at MIPI start'
chk "$s/apical-isp/tx-isp-core.c" '#error "driver/t20 (T10/T20) ISR relies on a uniprocessor kernel' '#1098 B8 UP guard'
[ $fail = 0 ] && echo "check_t2x_audit_1201: PASS"
exit $fail
