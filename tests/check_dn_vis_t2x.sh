#!/bin/sh
# #1162 oimp_dn_plus figure on T21 / T23: hooks present, guarded by the switch, and the sysfs names equal to T31's.
cd "$(dirname "$0")/../driver" || exit 2
f=0; die() { echo "check_dn_vis_t2x: FAIL: $*"; f=1; }
grep -q 'if (unlikely(ACCESS_ONCE(dn_vis))) tx_isp_dn_vis_mod_frame((const unsigned int \*)awb_array_r' t21/tx_isp_t21_recovered.c || die "T21 hook"
# T21: the hook runs before the IR-freeze return (the figure matters most at night)
awk '/tx_isp_dn_vis_mod_frame\(\(const unsigned int \*\)awb_array_r/{h=NR} /if \(awb_ir_freeze && day_night == 1/{if(!i)i=NR} END{exit !(h && i && h < i && i - h < 3)}' t21/tx_isp_t21_recovered.c || die "T21 hook not before the IR freeze return"
grep -q 'if (unlikely(ACCESS_ONCE(dn_vis))) tx_isp_dn_vis_mod_frame(regtrace_t23_awb_hlil_snapshot_data.r' t23/tx_isp_t23_awb_runtime.inc || die "T23 hook"
for s in t21 t23; do grep -q '^TX_ISP_DN_VIS_MODULE("'$(echo $s | tr t T)'")$' $s/tx_isp_${s}_awb_x.c || die "$s parameter block"; done
for n in dn_vis_min_g dn_vis_sat_g dn_vis_ir_rg dn_vis_ir_bg dn_vis_figure dn_vis_spread dn_vis_offset dn_vis_rg dn_vis_bg dn_vis_zones dn_vis_frames dn_vis_empty; do
	grep -q "module_param_named($n," t31/tx_isp_tuning.c || die "T31 lost $n"
	grep -q "module_param_named($n," common/tx_isp_dn_vis_mod.h || die "common block lacks $n"
done
[ $f = 0 ] && echo "check_dn_vis_t2x: PASS"
exit $f
