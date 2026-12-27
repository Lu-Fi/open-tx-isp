#!/bin/sh
# check_t31_ae_ctrls.sh   (openimp #551)
#
# Vendor tx-isp-t31.ko: max analog gain and max ISP digital gain are fields of the AE control object
# (tisp_ae_ctrls[5] / [8], the BN names data_c46b0 / data_c46bc), set from the IQ bin ae_exp_th by
# tiziano_ae_init_exp_th and read by the AE solver and tisp_g_ev_attr (isp-m0 "MAX SENSOR analog gain",
# "MAX ISP digital gain").  Separate copies with fixed defaults made the AE run with 85x / 1x instead of the bin limits.
# Exit 0 = ok, 1 = violation.
F=$(dirname "$0")/../driver/t31/tx_isp_tuning.c
fail=0
no() { echo "check_t31_ae_ctrls: $*"; fail=1; }
grep -qE '^static uint32_t data_c46(b0|bc)\b' "$F" && no "separate data_c46b0 / data_c46bc copies are back"
grep -q 'ev_buffer\[8\] = tisp_log2_fixed_to_fixed(tisp_ae_ctrls\[5\] + 4, 10, 5);' "$F" || no "tisp_g_ev_attr word 8 must read tisp_ae_ctrls[5]"
grep -q 'ev_buffer\[9\] = tisp_log2_fixed_to_fixed(tisp_ae_ctrls\[8\] + 4, 10, 5);' "$F" || no "tisp_g_ev_attr word 9 must read tisp_ae_ctrls[8]"
grep -q 'tisp_ae_ctrls\[5\] = ae_exp_th.data\[1\];' "$F" && grep -q 'tisp_ae_ctrls\[8\] = ae_exp_th.data\[3\];' "$F" || no "AE init must fill ctrls[5] / [8] from ae_exp_th"
# openimp #553: ae0_tune2 stable + ratio inside stable_tol must hold the EV (vendor 0x506a4..0x506e0 branches to
# 0x50c10 = _ae_ev store); falling through to the +-1 margin check keeps re-aiming and never holds like the vendor.
# (since the #539 phase split: ae0_tune2_settle returns false = no Phase F, with new_ev = the current EV)
blk=$(awk '/if \(t->ratio < band_hi && band_lo < t->ratio\) \{/{f=1} f{print} f&&/^        \}/{exit}' "$F")
printf '%s\n' "$blk" | grep -q 't->new_ev = t->ev;' && printf '%s\n' "$blk" | grep -q 'return false;' ||
	no "ae0_tune2 stable in-band case must hold the EV (no Phase F)"
# openimp #559: vendor tisp_set_fps only re-tunes the anti-flicker table (if flicker_hz), no tisp_ae_trig (that
# force-wrote both AE channels: AE1 latch 0xa800 = 1 at boot, vendor 0); flicker_hz (init 50) survives anti-flicker off.
awk 'index($0, "case 0x80000e0: { // SET FPS"){f=1;next} f&&/^        case 0x/{exit} f' "$F" | grep -q 'tisp_ae_trig()' && no "SetSensorFPS must not call tisp_ae_trig (vendor tisp_set_fps)"
grep -q '^static uint32_t t31_flicker_hz = 50;' "$F" && grep -q '_flicker_t.data\[0\] = t31_flicker_hz;' "$F" || no "anti-flicker must keep the vendor flicker_hz (init 50, unchanged when off)"
# openimp #1149: vendor Tiziano_ae0_fpga hands ae0_weight_mean2 the tiziano_ae_para_addr block, so arg12 / arg13 (zone
# correction gate *(arg12+0x24), *(arg13+4)) are _exp_parameter and &_ae_stat (linear and WDR).  _scene_para /
# ae_scene_mode_th switched the correction on for every T31 bin (_exp_parameter[9] = 0 there): AE 11-16 % brighter.
w=$(awk '/^static void tiziano_ae0_select_wrapper_inputs\(/{f=1; b=""} f{b=b $0 "\n"} f&&/^}/{f=0; o=b} END{printf "%s", o}' "$F")
printf '%s\n' "$w" | grep -q '\*awb_cfg = (void \*)&_exp_parameter;' && printf '%s\n' "$w" | grep -q '\*corr_cfg = (void \*)&_ae_stat;' ||
	no "ae0_weight_mean2 arg12/arg13 must be _exp_parameter / &_ae_stat (vendor tiziano_ae_para_addr block)"
printf '%s\n' "$w" | grep -vE '^ *(/?\*)' | grep -qE '_scene_para|ae_scene_mode_th' && no "ae0_weight_mean2 correction gate must not read _scene_para / ae_scene_mode_th"
# openimp #1879: the applied exposure has one storage, tisp_ae_ctrls[1..4] (vendor 0x4e694, 0x519a0, 0x519c8, 0x51a20);
# with copies GetAeAttr, tisp_get_ae_info and SetExpr read the last manual values
grep -qE '\bdata_c46(a0|a4|a8|ac)\b' "$F" && no "copies of tisp_ae_ctrls[1..4] are back"
b=$(awk '/^static void tisp_set_ae0_ag\(uint32_t ag, uint32_t dg\)$/{f=1} f{print} f&&/^}/{exit}' "$F")
for w in 'tisp_ae_ctrls\[1\] = actual_ag;' 'tisp_ae_ctrls\[2\] = actual_dg;' 'tisp_ae_ctrls\[4\] = dg_comp;'; do
	printf '%s\n' "$b" | grep -q "$w" || no "tisp_set_ae0_ag must store: $w"
done
[ $fail = 0 ] && echo "check_t31_ae_ctrls: ok"
exit $fail
