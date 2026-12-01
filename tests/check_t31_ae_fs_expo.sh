#!/bin/sh
# check_t31_ae_fs_expo.sh [driver/t31]   (Lu-Fi/openimp#1002)
# Stock T31 (tx-isp-t31.ko sensor_set_integration_time 0x1d00c / _analog_gain 0x1d090) only latches the AE exposure; the IRQ
# thread (0x77030, woken by the bit 13/27/29 callbacks, expo_fs 0) or the frame-start work (0x76b08, bit 12, expo_fs 1) sends it.
# The AE path (data_b2f04) must latch, the core ISR must send; bits 12/13/27 must stay unmasked.
d=${1:-$(dirname "$0")/../driver/t31}
t=$d/tx_isp_tuning.c; c=$d/tx_isp_core.c; m=$d/tx_isp_module.c
[ -f "$t" ] && [ -f "$c" ] && [ -f "$m" ] || { echo "usage: $0 [driver/t31]" >&2; exit 2; }
fail=0
f=$(awk '/^static int data_b2f04\(uint32_t param, int flag\)$/{on=1} on{print} on&&/^}/{exit}' "$t")
echo "$f" | grep -q 'tx_isp_t31_expo_latch();' || { echo "check_t31_ae_fs_expo: data_b2f04 does not latch the exposure (tx_isp_t31_expo_latch)"; fail=1; }
echo "$f" | grep -q 'schedule_work(&sensor_expo_work)' && { echo "check_t31_ae_fs_expo: data_b2f04 writes the sensor exposure at once"; fail=1; }
grep -q 'tx_isp_t31_expo_irq(interrupt_status' "$c" || { echo "check_t31_ae_fs_expo: core ISR does not send the latched exposure (tx_isp_t31_expo_irq)"; fail=1; }
u=$(grep '^#define T31_ISR_UNUSED' "$c")
case "$u" in *BIT\(12\)*|*BIT\(13\)*|*BIT\(27\)*|"") echo "check_t31_ae_fs_expo: a stock exposure wake-up source is masked or T31_ISR_UNUSED missing: $u"; fail=1;; esac
grep -q 'BIT(13) | BIT(27) | BIT(29)' "$m" || { echo "check_t31_ae_fs_expo: wake-up bits differ from stock (13/27/29, expo_fs 1: 12)"; fail=1; }
# B-R1 (#1002): stock sends the packed IT|AG snapshot taken at latch time (0xd414-0xd430 / 0xd490-0xd4ac), not the live attrs
l=$(awk '/^void tx_isp_t31_expo_latch\(void\)$/{on=1} on{print} on&&/^}/{exit}' "$m")
echo "$l" | grep -q 't31_expo_snap_store();' || { echo "check_t31_ae_fs_expo: the latch does not keep the IT|AG snapshot (B-R1)"; fail=1; }
grep -q 't31_expo_snap_take(&again, &it)' "$m" || { echo "check_t31_ae_fs_expo: sensor_expo_work does not send the latched snapshot (B-R1)"; fail=1; }
[ $fail -eq 0 ] && echo "check_t31_ae_fs_expo: OK"
exit $fail
