#!/bin/sh
# check_ae_plus_review2.sh [repo]   (Lu-Fi/openimp #1155 #1156 #1160, OIMP Plus review 2 2026-12-03)
# S1: with the #1156 split the T31 dead band (stable entry) sees the newest luma, the stable band (exit) the mean.
# S2: the rise boost of the limited sets is min(bin, 2); T40 keeps the set-2-only bin word.
# S3: the T31 bank reload (three memcpys + tx_isp_ae_speed_bank_loaded) and the ae_speed apply run with interrupts off.
R=${1:-$(dirname "$0")/..}; fail=0
T31=$R/driver/t31/tx_isp_tuning.c; H=$R/driver/common/tx_isp_ae_speed.h; T40=$R/driver/t40/tx_isp_t40_recovered.c
chk() { grep -q -- "$2" "$1" || { echo "FAIL $(basename $1): missing: $2"; fail=1; }; }
# S1: in the split branch t.luma is set back to the law luma BEFORE ae0_tune2_settle
awk '/if \(hold_luma != t.luma\) \{/{on=1} on&&/t.luma = law_luma;/{l=NR} on&&/go = ae0_tune2_settle\(&t\);/{s=NR; exit} END{exit !(l && s && l < s)}' "$T31" ||
  { echo "FAIL S1: t.luma = law_luma must come before ae0_tune2_settle in the hold split"; fail=1; }
# S2
chk "$H" '#define TX_ISP_AE_SPEED_UP_BOOST_MAX 2U'
chk "$T40" 'define T40_AET_UP_BOOST(s, af) tx_isp_ae_speed_up_boost_set2('
# S3: the lock spans the three memcpys and the flag, and the AE run applies only through the locked helper
awk '/^int tiziano_ae_params_refresh\(void\)/{on=1} on&&/local_irq_save\(flags\)/{a=NR} on&&/memcpy\(&_AePointPos/{p=NR} on&&/memcpy\(&ae_ev_step/{e=NR}
     on&&/tx_isp_ae_speed_bank_loaded\(&ae_speed_st\)/{b=NR} on&&/local_irq_restore\(flags\)/{u=NR; exit}
     END{exit !(a && a < p && p < e && e < b && b < u)}' "$T31" || { echo "FAIL S3: reload memcpys + bank_loaded not inside local_irq_save"; fail=1; }
[ "$(grep -c 'tx_isp_ae_speed_apply(ae_ev_step.data' "$T31")" = 1 ] || { echo "FAIL S3: tx_isp_ae_speed_apply must have one (locked) call site"; fail=1; }
awk '/local_irq_save\(aesp_flags\)/{a=NR} /tx_isp_ae_speed_apply\(ae_ev_step.data/{p=NR} /local_irq_restore\(aesp_flags\)/{u=NR} END{exit !(a && a < p && p < u)}' "$T31" || { echo "FAIL S3: apply outside the lock"; fail=1; }
# default-off items (#1163 G3/G4, #1162 D1/D2, #1133 W2, #1161 F2)
nochk() { ! grep -q -- "$2" "$1" || { echo "FAIL $(basename $1): must not contain: $2"; fail=1; }; }
chk "$T31" 'int gam_lock = gamma_plus_st.set;'
[ "$(grep -c 'local_irq_save(gam_flags);\|local_irq_restore(gam_flags);' "$T31")" = 2 ] || { echo "FAIL G3: gamma LUT writer lock pair"; fail=1; }
chk "$T31" 'module_param_named(gamma_ev_user_stops, gamma_plus_st.stops, uint, 0444);'
chk "$T31" 'module_param_cb(dn_vis_snapshot, &t31_dn_vis_snapshot_ops, NULL, 0444);'
chk "$T31" 'module_param_named(dn_vis_empty, dn_vis_st.empty, uint, 0444);'
chk "$T31" 'module_param_named(antiflicker_auto_blind, ae_flicker_blind_runs, uint, 0444);'
nochk "$R/driver/common/tx_isp_awb_hold.h" '/ h->hist_n'
nochk "$R/driver/t31/tx_isp_t31_awb_gwfb.h" '/ ws->hist_n'
[ $fail = 0 ] && echo "check_ae_plus_review2: PASS" || { echo "check_ae_plus_review2: FAIL"; exit 1; }
