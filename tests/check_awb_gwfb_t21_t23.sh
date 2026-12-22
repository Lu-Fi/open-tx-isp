#!/bin/sh
# #1133 A on T21 / T23 (awb_gw_fallback): pin the hooks and the Tiziano_Awb_Ct_Detect argument numbers the
# T21 hook reads (tx_isp_t21_awb_x.c: arg n >= 5 at sp + 4 (n - 1)); a rewrite that moves them fails here.
cd "$(dirname "$0")/../driver" || exit 2
f=0; die() { echo "check_awb_gwfb_t21_t23: FAIL: $*"; f=1; }
I=t21/tx_isp_t21_adr_oem.inc
# call site in the rewritten L_Tiziano_awb_fpga (#539 worker Z2): zones, counts, ctd[0..1], o32 frame ct_stk (args 5..19)
grep -q 'q_ = t21_awb_ctdet_post(L_Tiziano_Awb_Ct_Detect(T21_VA(zone_rgbg), T21_VA(zone_pix_cnt), ctd\[0\], ctd\[1\], T21_VA(ct_stk)),' $I || die "T21 call site not wrapped"
grep -q 'T21_VA(zone_rgbg), T21_VA(zone_pix_cnt), T21_VA(ct_stk)); (void)q_; }' $I || die "T21 hook does not get the Ct_Detect frame"
grep -q 'ct_stk\[17\] = T21_VA(ct_out);' $I && grep -q 'ct_stk\[18\] = T21_VA(&ct_flag);' $I || die "T21 Ct_Detect out / flag arguments (18 / 19) moved"
[ "$(grep -c 'L_Tiziano_Awb_Ct_Detect(' $I)" = 4 ] || die "T21: unexpected number of Ct_Detect references"
# the readable Ct_Detect body (#539): arg[n - 1] = stock argument n; it reads rg_pos / bg_pos / CT mesh / weights / LUT /
# point pos as arguments 10 / 11 / 12 / 13 / 16 / 17, writes ct (15), R/G + B/G (18), status (19); failure tail: status 1,
# ct 5000, both ratios 256
B=$(awk '/^static __attribute__.*L_Tiziano_Awb_Ct_Detect\(uint32_t r_a0/{p=1} p&&/^}/{exit} p' $I)
for o in 'rg_pos = (const uint32_t \*)(uintptr_t)arg\[9\]' 'bg_pos = (const uint32_t \*)(uintptr_t)arg\[10\]' \
	'ctmesh = (const uint32_t \*)(uintptr_t)arg\[11\]' 'zone_w = (const uint32_t \*)(uintptr_t)arg\[12\]' \
	'ct_out = (uint32_t \*)(uintptr_t)arg\[14\]' 'light_lut = (const uint32_t \*)(uintptr_t)arg\[15\]' \
	'q = \*(const uint32_t \*)(uintptr_t)arg\[16\]' 'out = (uint32_t \*)(uintptr_t)arg\[17\]' \
	'status = (uint32_t \*)(uintptr_t)arg\[18\]'; do echo "$B" | grep -q "$o" || die "T21 Ct_Detect argument moved: $o"; done
echo "$B" | grep -A4 '^no_zone:' | tr -d '\n\t' | grep -q 'no_zone:\*status = 1;\*ct_out = 5000;out\[0\] = 0x100;out\[1\] = 0x100;' || die "T21 Ct_Detect failure tail changed"
grep -q 'T21_CTDET_PTR(stk, 19), \*rgbg = T21_CTDET_PTR(stk, 18), \*ct = T21_CTDET_PTR(stk, 15)' t21/tx_isp_t21_awb_x.c || die "T21 hook argument numbers changed"
grep -q 't31_awb_gwfb_invalidate(&t21_awb_gwfb_ws)' t21/tx_isp_t21_recovered.c || die "T21 bank refresh does not drop the hold point"
R=t23/tx_isp_t23_awb_runtime.inc
grep -q 'T23_AWB_GWFB_OK(result);' $R || die "T23 success hook missing"
grep -q 'T23_AWB_GWFB_FAIL(result, regtrace_t23_awb_hlil_ratio,' $R || die "T23 no-zone hook missing"
awk '/^no_usable_zone:/{p=1} p&&/T23_AWB_GWFB_FAIL/{ok=1} p&&/^}/{exit} END{exit !ok}' $R || die "T23 FAIL hook not in no_usable_zone"
grep -q 't31_awb_gwfb_invalidate(&t23_awb_gwfb_ws)' t23/tx_isp_t23_core.c || die "T23 bank load does not drop the hold point"
for s in t21 t23; do grep -q '^unsigned int awb_gw_fallback;$' $s/tx_isp_${s}_awb_x.c || die "$s: awb_gw_fallback missing / initialised"; done
[ $f = 0 ] && echo "check_awb_gwfb_t21_t23: PASS"
exit $f
