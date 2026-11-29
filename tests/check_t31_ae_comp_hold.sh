#!/bin/sh
# check_t31_ae_comp_hold.sh [driver/t31]   (Lu-Fi/openimp#1027)
# Stock T31 (tx-isp-t31.ko md5 66be565): tisp_ae_s_comp 0x54b74 sets data_a0df0 = 1; ae0_interrupt_static
# 0x4f120..0x4f13c reads that flag, clears it and zeroes _ae_stat[1] (IspAeTuneParam[7] = &_ae_stat, 0x53c34),
# so a settled AE leaves its stable hold and re-aims at the new compensated target.
d=${1:-$(dirname "$0")/../driver/t31}
t=$d/tx_isp_tuning.c
[ -f "$t" ] || { echo "usage: $0 [driver/t31]" >&2; exit 2; }
fail=0
irq=$(awk '/^int ae0_interrupt_static\(void\)$/{on=1} on{print} on&&/^}/{exit}' "$t")
echo "$irq" | grep -q 'if (data_a0df0 == 1)' || { echo "check_t31_ae_comp_hold: ae0_interrupt_static does not test data_a0df0"; fail=1; }
echo "$irq" | grep -q 'data_a0df0 = 0;' || { echo "check_t31_ae_comp_hold: ae0_interrupt_static does not clear data_a0df0"; fail=1; }
echo "$irq" | grep -q 'dmsc_ptr\[1\] = 0;' || { echo "check_t31_ae_comp_hold: ae0_interrupt_static does not drop the _ae_stat stable flag"; fail=1; }
grep -q 'dmsc_fc_t3_stren_intp = (uint32_t \*)&_ae_stat;' "$t" || { echo "check_t31_ae_comp_hold: stable-flag pointer is not &_ae_stat"; fail=1; }
comp=$(awk '/^int tisp_ae_s_comp\(uint8_t comp_x\)$/{on=1} on{print} on&&/^}/{exit}' "$t")
echo "$comp" | grep -q 'data_a0df0 = 1;' || { echo "check_t31_ae_comp_hold: tisp_ae_s_comp does not request the hold drop"; fail=1; }
[ $fail -eq 0 ] && echo "check_t31_ae_comp_hold: OK"
exit $fail
