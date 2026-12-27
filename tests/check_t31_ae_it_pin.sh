#!/bin/sh
# check_t31_ae_it_pin.sh [driver/t31]   (openimp #230, T31 light-box gate 2026-12-01)
# Stock ae0_tune2 (tx-isp-t31.ko b5ba5fa8 0x51500-0x51530) picks the phase-H split from the IT pin flag ctrls[13] (+0x34):
# 1 = ref-IT split (keep >= ctrls[3], gains reach the EV), 0 = free split. Stock tisp_set_sensor_integration_time (0x4ef2c)
# holds the cached IT only for full manual ctrls[0]. A never-set selector left a pinned IT with the gains of the free split.
d=${1:-$(dirname "$0")/../driver/t31}; t=$d/tx_isp_tuning.c
[ -f "$t" ] || { echo "usage: $0 [driver/t31]" >&2; exit 2; }
fail=0
grep -q 'if (tisp_ae_ctrls\[13\] == 1) {' "$t" && grep -q '^            ae0_tune2_gains_ref_it(&t);' "$t" || { echo "check_t31_ae_it_pin: phase H does not select the ref-IT split by ctrls[13]"; fail=1; }
grep -q 'data_c46d0' "$t" && grep -q 'data_c46d0 == 1' "$t" && { echo "check_t31_ae_it_pin: phase H still tests data_c46d0"; fail=1; }
f=$(awk '/^static void tisp_set_sensor_integration_time\(uint32_t time\)$/{on=1} on{print} on&&/^}/{exit}' "$t")
echo "$f" | grep -q 'tisp_ae_integration_hold_active()' && { echo "check_t31_ae_it_pin: the IT write holds on the IT pin (stock: ctrls[0] only)"; fail=1; }
echo "$f" | grep -q 'tisp_ae_ctrls\[0\] != 0' || { echo "check_t31_ae_it_pin: the IT write does not test ctrls[0]"; fail=1; }
[ $fail -eq 0 ] && echo "check_t31_ae_it_pin: OK"
exit $fail
