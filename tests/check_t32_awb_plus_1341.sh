#!/bin/sh
# check_t32_awb_plus_1341.sh [driver] [--mutate]   (Lu-Fi/openimp#1341)
# oimp_awb_plus awb_sat_weight on T32 / T33: default 0 (vendor), the patch word is par word 3438 as both vendor
# sat_weight ports read it, both AWB units patch around the frame and restore, both Kbuilds build the parameter unit.
d=${1:-$(dirname "$0")/../driver}
if [ "$2" = --mutate ] || [ "$1" = --mutate ]; then
	[ "$1" = --mutate ] && d=$(dirname "$0")/../driver
	self=$0; n=0; bad=0
	for m in 's/^unsigned int awb_sat_weight;/unsigned int awb_sat_weight = 1;/' 's/^unsigned int awb_recover, awb_recover_fired;/unsigned int awb_recover = 25, awb_recover_fired;/' ; do
		t=$(mktemp -d); cp -r "$d" "$t"/driver; sed -i "$m" "$t/driver/t32/tx_isp_t32_awb_plus.c"
		n=$((n + 1)); sh "$self" "$t/driver" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation $n not caught"; bad=1; }; rm -rf "$t"
	done
	for f in t32/tx_isp_t32_awbc.c t33/tx_isp_t33_awbc.c; do
		t=$(mktemp -d); cp -r "$d" "$t"/driver; sed -i '/t32_awb_plus_leave/d; /satw_on, satw_save/d; /t32_awb_lg_diag = NULL;/d' "$t/driver/$f"
		sh "$self" "$t/driver" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation leave $f not caught"; bad=1; }; rm -rf "$t"
	done
	t=$(mktemp -d); cp -r "$d" "$t"/driver; sed -i 's/tx_isp_t33_awb_plus.o/tx_isp_t33_dn_vis.o/' "$t/driver/t33/Kbuild"
	sh "$self" "$t/driver" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation kbuild not caught"; bad=1; }; rm -rf "$t"
	[ $bad -eq 0 ] && echo "check_t32_awb_plus_1341: mutations caught"
	exit $bad
fi
fail=0
no() { echo "check_t32_awb_plus_1341: $1"; fail=1; }
h=$d/t32/tx_isp_t32_awb_plus.h
for f in "$h" "$d/t32/tx_isp_t32_awb_plus.c" "$d/t32/tx_isp_t32_awbc.c" "$d/t33/tx_isp_t33_awbc.c" "$d/t33/tx_isp_t33_awb_plus.c" "$d/t32/Kbuild" "$d/t33/Kbuild" "$d/t32/tx_isp_t32_awb.h" "$d/t32/tx_isp_t33_awbL.h"; do [ -f "$f" ] || { echo "missing $f" >&2; exit 2; }; done
grep -q '^unsigned int awb_sat_weight;$' "$d/t32/tx_isp_t32_awb_plus.c" || no "default is not 0 (vendor)"
grep -q 'T32_AWB_AT(3438, u16 sat_mode)' "$d/t32/tx_isp_t32_awb.h" || no "sat_mode is not par word 3438"
grep -q 't33_aL_r16(par, T33_AWBL_P_SAT_MODE)' "$d/t32/tx_isp_t33_awbL.h" || no "T33 sat_weight does not read word 3438"
grep -q '^	T33_AWBL_P_SAT_MODE = 3438,$' "$d/t32/tx_isp_t33_awbL.h" || no "T33_AWBL_P_SAT_MODE is not par word 3438"
grep -q 't33_awb_plus_enter(ai.a.par, ACCESS_ONCE(awb_sat_weight), &satw_save, &t32_awb_lg_sat_wb)' "$d/t33/tx_isp_t33_awbc.c" || no "enter missing in t33"
grep -q 't32_awb_plus_leave_wb(ai.a.par, satw_on, satw_save, &t32_awb_lg_sat_wb)' "$d/t33/tx_isp_t33_awbc.c" || no "leave missing in t33"
grep -q 'if (t32_awb_lg_sat_wb)' "$d/t32/tx_isp_t33_awbalg.h" || no "T33 long algorithm ignores awb_sat_weight 3 / 4"
# T32 (#1341 modes 3 / 4 / 5, #1348 ring): the wb enter / leave around the frame, the diag pointer cleared after it
grep -q 't32_awb_plus_enter_wb(ai.a.par, ACCESS_ONCE(awb_sat_weight), &satw_save, &t32_awb_lg_sat_wb)' "$d/t32/tx_isp_t32_awbc.c" || no "enter_wb missing in t32"
grep -q 't32_awb_plus_leave_wb(ai.a.par, satw_on, satw_save, &t32_awb_lg_sat_wb)' "$d/t32/tx_isp_t32_awbc.c" || no "leave_wb missing in t32"
grep -q 't32_awb_lg_diag = NULL;' "$d/t32/tx_isp_t32_awbc.c" || no "diag pointer not cleared after the frame"
grep -q '^unsigned int awb_diag;$' "$d/t32/tx_isp_t32_awb_plus.c" || no "awb_diag default is not 0"
grep -q '^unsigned int awb_recover, awb_recover_fired;$' "$d/t32/tx_isp_t32_awb_plus.c" || no "awb_recover default is not 0"
grep -q 'if (!n || refused) {' "$d/t32/tx_isp_t32_awb_plus.h" && grep -q 't32_awb_recover_step(ACCESS_ONCE(awb_recover), rc, &proc.rc, &proc.path' "$d/t32/tx_isp_t32_awbc.c" || no "awb_recover 0 does not leave the AWB alone"
grep -q 'st->lg_calm = 0;' "$d/t32/tx_isp_t32_awb_plus.h" || no "awb_recover does not release the still gate (#1348 freeze)"
grep -q '(\*rcp == 1 && a->par->lg_cnt_a)' "$d/t32/tx_isp_t32_awb_plus.h" || no "awb_recover does not finish a frozen transition"
grep -q 'dr + db > T32_AWB_RECOVER_THR && (\*rcp == 1' "$d/t32/tx_isp_t32_awb_plus.h" || no "awb_recover ignores a stale target after a colour change"
grep -q '^#define T32_AWB_RECOVER_THR 24U$' "$d/t32/tx_isp_t32_awb_plus.h" || no "awb_recover colour threshold is not 24"
grep -q 'tx_isp_t32_awb_plus.o' "$d/t32/Kbuild" || no "T32 Kbuild"
grep -q 'tx_isp_t33_awb_plus.o' "$d/t33/Kbuild" || no "T33 Kbuild"
[ $fail -eq 0 ] && echo "check_t32_awb_plus_1341: ok"
exit $fail
