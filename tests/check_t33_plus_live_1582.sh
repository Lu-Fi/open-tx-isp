#!/bin/sh
# check_t33_plus_live_1582.sh [driver] [--mutate]   (Lu-Fi/openimp#1582, #1649)
# T33 Plus hooks on the LIVE AWB frame: dn_vis must read the statistics bank (the T32 zone tables are parked and stay
# 0 on T33: zones 0 in every frame, box run r1221p), awb_sat_weight 3 / 4 must reach t33_awbL_long (they acted as
# 1 / 2), awb_sat_bin shows the bin word.  Host proof: t33_plus_live_1582_host.c.
d=${1:-$(dirname "$0")/../driver}
here=$(cd "$(dirname "$0")" && pwd)
CC=${CC:-cc}
if [ "$2" = --mutate ] || [ "$1" = --mutate ]; then
	[ "$1" = --mutate ] && d=$(dirname "$0")/../driver
	self=$0; bad=0
	mut() { t=$(mktemp -d); cp -r "$d" "$t"/driver; sed -i "$2" "$t/driver/$1"; sh "$self" "$t/driver" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation $3 not caught"; bad=1; }; rm -rf "$t"; }
	mut t33/tx_isp_t33_awbc.c 's/t33_awb_dn_vis(&ai.a, bank + (num & 3) \* AWBC_STAT_ONE, ACCESS_ONCE(dn_vis));/t32_awb_dn_vis(\&ai.a);/' parked
	mut t32/tx_isp_t32_dn_vis.h 's/\t\t\t\tst->g0_w\[z\] = zn.wn;/\t\t\t\tst->g0_w[z] = 0;/' count
	mut t32/tx_isp_t32_dn_vis.h 's/\t\t\tif (sel == 2) {/\t\t\tif (0) {/' allquads
	mut t32/tx_isp_t32_dn_vis.h '/if (t33_st_le16(bank) != t33_st_le16(bank + t33_awb_tag_off(rows, cols)))/,+1d' torn
	mut t32/tx_isp_t32_dn_vis.h '/\t\tfor (; c < 32; c++)/,+1d' stale
	mut t32/tx_isp_t32_dn_vis.h 's/st->g0_w, th, rows \* 32);/st->g0_w, 0, rows * 32);/' pixfloor
	mut t32/tx_isp_t32_dn_vis.h 's/ \& 0xffff) >> 4;/ \& 0xffff) >> 12;/' pixshare
	mut t32/tx_isp_t33_awbL.h 's/\t\tif (t33_awbL_sat_wb\[0\])\t/\t\tif (0)\t/' wbhook
	mut t32/tx_isp_t33_awbL.h 's/unsigned long long b = (t33_aL_r32(r, 28) \* gb) >> 8;/unsigned long long b = (t33_aL_r32(r, 28) * gr) >> 8;/' wbgain
	mut t33/tx_isp_t33_awbc.c '/t33_awbL_sat_wb\[0\] = t33_awbL_sat_wb\[1\] = 0;/d' wbclear
	mut t33/tx_isp_t33_awbc.c '/awb_sat_bin = ai.a.par->sat_mode;/d' satbin
	mut t33/tx_isp_t33_awbc.c 's/\tif (t32_awb_lg_sat_wb) {\t/\tif (1) {\t/' wbalways
	[ $bad -eq 0 ] && echo "check_t33_plus_live_1582: mutations caught"
	exit $bad
fi
d=$(cd "$d" && pwd)
fail=0
die() { echo "check_t33_plus_live_1582: FAIL: $*"; fail=1; }
A=$d/t33/tx_isp_t33_awbc.c
grep -q 't33_awb_dn_vis(&ai.a, bank + (num & 3) \* AWBC_STAT_ONE, ACCESS_ONCE(dn_vis));' $A || die "T33 dn_vis does not read the frame's bank"
grep -q 't32_awb_dn_vis(' $A && die "T33 still calls t32_awb_dn_vis (parked tables, zones 0)"
grep -B1 't33_awb_dn_vis(&ai.a' $A | grep -q 'if (unlikely(ACCESS_ONCE(dn_vis)))' || die "T33 dn_vis hook not behind the gate"
grep -q 't33_awbL_sat_wb\[0\] = t33_awbL_sat_wb\[1\] = 0;' $A || die "awb_sat_weight 3 / 4: gains not cleared after the frame"
grep -q 'awb_sat_bin = ai.a.par->sat_mode;' $A || die "awb_sat_bin not updated"
[ "$(grep -n 't32_awb_plus_leave_wb(ai.a.par' $A | cut -d: -f1)" -lt "$(grep -n 'awb_sat_bin = ai.a.par->sat_mode;' $A | cut -d: -f1)" ] || die "awb_sat_bin read before the bin word is restored"
grep -q 'module_param(awb_sat_bin, uint, 0444);' $d/t32/tx_isp_t32_awb_plus.c || die "awb_sat_bin parameter"
grep -q '		if (t33_awbL_sat_wb\[0\])	/\* openimp' $d/t32/tx_isp_t33_awbL.h || die "awb_sat_weight 3 / 4 hook missing in t33_awbL_long"
grep -q '	if (t32_awb_lg_sat_wb) {	' $A || die "the gains must be set only for awb_sat_weight 3 / 4"
grep -q '^static u32 t33_awbL_sat_wb\[2\];$' $d/t32/tx_isp_t33_awbL.h || die "t33_awbL_sat_wb must default to 0 (vendor)"
t=$(mktemp -d)
if $CC -O1 -Wall -Wextra -Werror -I$d/t32 $here/t33_plus_live_1582_host.c -o $t/h 2>$t/err; then
	$t/h > $t/out 2>&1 || { tail -5 $t/out; die "host test"; }
	grep -q 'PASS' $t/out || die "host test did not pass"
else
	head -5 $t/err; die "host test does not build"
fi
rm -rf $t
[ $fail = 0 ] && echo "check_t33_plus_live_1582: PASS"
exit $fail
