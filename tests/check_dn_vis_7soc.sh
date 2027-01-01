#!/bin/sh
# #1307 oimp_dn_plus figure on T10 / T20 / T30 / T32 / T33 / T40: hook present and behind the dn_vis gate (nothing runs
# while it is 0), the parameter block in the unit that owns the zone data, T31 sysfs names kept.
cd "$(dirname "$0")/../driver" || exit 2
f=0; die() { echo "check_dn_vis_7soc: FAIL: $*"; f=1; }
T20=$(../tests/t20_fw/onefile.sh)
G='if (unlikely(ACCESS_ONCE(dn_vis)))'
# T10 / T20 (the same firmware units): compact AWB + vendor awb_read_statistics, block with T10/T20 label
grep -q "$G.*#1307.*" "$T20" || die "T20 hook"
[ "$(grep -c "$G" "$T20")" -ge 2 ] || die "T20 needs 2 hooks (compact AWB and awb_read_statistics)"
grep -q '^TX_ISP_DN_VIS_MODULE("T10/T20")$' "$T20" || die "T20 parameter block"
grep -q 'include "../t20/tx_isp_t20_fw.c"' t10/tx_isp_t10_fw.c && grep -q 'include "tx_isp_t20_awb.c"' t20/tx_isp_t20_fw.c || die "T10 no longer wraps the T20 file"
# T30
grep -q "$G" t30/tx_isp_t30_recovered.c || die "T30 hook"
grep -q 'tx_isp_dn_vis_apical_frame(&t30_dn_vis_zones' t30/tx_isp_t30_recovered.c || die "T30 frame call"
grep -q '^TX_ISP_DN_VIS_MODULE("T30")$' t30/tx_isp_t30_awb_x.c || die "T30 parameter block"
# T32 / T33: hook in the AWB frame work of each SoC, one shared parameter unit (T33 includes the T32 file)
grep -q "$G" t32/tx_isp_t32_awbc.c || die "T32 hook"
grep -q "$G" t33/tx_isp_t33_awbc.c || die "T33 hook"
grep -q '^TX_ISP_DN_VIS_MODULE("T32")$' t32/tx_isp_t32_dn_vis.c || die "T32 parameter block"
grep -q '^TX_ISP_DN_VIS_MODULE("T33")$' t32/tx_isp_t32_dn_vis.c || die "T33 parameter block"
grep -q 'include "../t32/tx_isp_t32_dn_vis.c"' t33/tx_isp_t33_dn_vis.c || die "T33 unit"
grep -q 'tx_isp_t32_dn_vis.o' t32/Kbuild || die "T32 Kbuild"
grep -q 'tx_isp_t33_dn_vis.o' t33/Kbuild || die "T33 Kbuild"
# T40: hook in the long algorithm after the group sums, parameter unit in Kbuild
grep -q 'if (unlikely(\*(volatile unsigned int \*)&dn_vis))' t40/tx_isp_t40_awb_long.inc || die "T40 hook"
grep -q 'tx_isp_dn_vis_mod_frame(sum_r, sum_g, sum_b, sum_n, thr, rows \* 15)' t40/tx_isp_t40_awb_long.inc || die "T40 frame call"
grep -q '^TX_ISP_DN_VIS_MODULE("T40")$' t40/tx_isp_t40_dn_vis.c || die "T40 parameter block"
grep -q 'tx_isp_t40_dn_vis.o' t40/Kbuild || die "T40 Kbuild"
# one parameter block per ko
[ "$(grep -l '^TX_ISP_DN_VIS_MODULE(' t10/*.c 2>/dev/null | wc -l)" = 0 ] || die "t10 has its own block (it wraps the T20 file)"
for s in "$T20" t30/tx_isp_t30_awb_x.c t32/tx_isp_t32_dn_vis.c t40/tx_isp_t40_dn_vis.c; do
	[ "$(grep -c '^TX_ISP_DN_VIS_MODULE(' $s)" -ge 1 ] || die "$s: no parameter block"
done
# the T31 names stay the reference
for n in dn_vis_min_g dn_vis_sat_g dn_vis_ir_rg dn_vis_ir_bg dn_vis_figure dn_vis_spread dn_vis_offset dn_vis_rg dn_vis_bg dn_vis_zones dn_vis_frames dn_vis_empty; do
	grep -q "module_param_named($n," common/tx_isp_dn_vis_mod.h || die "common block lacks $n"
done
[ $f = 0 ] && echo "check_dn_vis_7soc: PASS"
exit $f
