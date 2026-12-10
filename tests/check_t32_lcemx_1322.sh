#!/bin/sh
# openimp #1322: the MXU2 LCE v4 groups (t32_lce_v4_mx_grp, driver/t32/tx_isp_t32_lce.h) against the scalar groups
# (t32_lcemx_host.c, MXU2 lane model), then one-token mutations of the MXU2 code: every one must be detected.
set -e
H=$(cd "$(dirname "$0")" && pwd)
D=$H/../driver/t32
CC=${HOSTCC:-cc}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
build() {	# $1 = driver dir, $2 = output
	$CC -O1 -fno-pie -Wall -Wextra -Werror -Wno-unused-function -I"$H/t32_oracle" -I"$1" "$H/t32_lcemx_host.c" \
		"$H/t32_oracle/env.c" -no-pie -o "$2"
}
build "$D" "$T/ok"
"$T/ok"
cp -r "$D" "$T/d"
n=0; miss=0
while IFS= read -r e; do
	[ -n "$e" ] || continue
	n=$((n + 1))
	sed "$e" "$D/tx_isp_t32_lce.h" > "$T/d/tx_isp_t32_lce.h"
	if cmp -s "$T/d/tx_isp_t32_lce.h" "$D/tx_isp_t32_lce.h"; then echo "t32_lcemx: mutation $n did not apply: $e"; miss=$((miss + 1)); continue; fi
	if ! build "$T/d" "$T/m" 2>/dev/null; then echo "t32_lcemx: mutation $n does not build: $e"; miss=$((miss + 1)); continue; fi
	if T32_LCEMX_N=60 timeout 60 "$T/m" >/dev/null 2>&1; then echo "t32_lcemx: mutation $n NOT detected: $e"; miss=$((miss + 1)); fi
done <<'MUT'
s/{ X80, X80, 0, 2, 4, 6, 8, 10/{ X80, X80, 0, 2, 4, 6, 8, 12/
s/{ X80, X80, X80, X80, X80, X80, X80, X80, 0, 2, 4, 6, 8, 10, 12, 14 },/{ X80, X80, X80, X80, X80, X80, X80, X80, 0, 2, 4, 6, 8, 10, 12, 12 },/
s/{ 16, 18, 20, 22, 24, 26, 28, 30, X80/{ 16, 18, 20, 22, 24, 26, 28, 28, X80/
s/{ 0, 2, 8, 10, 16, 18, 24, 26, 1, 3, 9, 11, 17, 19, 25, 27 }/{ 0, 2, 8, 10, 16, 18, 24, 26, 1, 3, 9, 11, 17, 19, 25, 25 }/
s/{ 8, 24, 9, 25, X80, X80/{ 8, 24, 9, 24, X80, X80/
s/sat = VMTUH(MX_S0 + 3, 7) == 0xffff;/sat = VMTUH(MX_S0 + 3, 7) == 0xfffe;/
s/lo = n0 == 32 ? 8 : sat ? 31 : n0;/lo = n0 == 32 ? 8 : n0;/
s/hi = n2 == 32 ? 24 : sat ? 31 : n2;/hi = n2 == 32 ? 24 : sat ? 30 : n2;/
s/(0x10000U - MX_HSUM(MX_X0)) \& 0xffffU;/(0x10001U - MX_HSUM(MX_X0)) \& 0xffffU;/
s/VMINUH(MX_H0 + (k), MX_H0 + (k), MX_CL);/VMINUH(MX_H0 + (k), MX_H0 + (k), MX_T0);/
s/VADDUUH(MX_X0, MX_X0, MX_X0 + 1); VADDUUH(MX_X0 + 2/VADDH(MX_X0, MX_X0, MX_X0 + 1); VADDUUH(MX_X0 + 2/
s/VREPIH(MX_T, MX_S0 + 1, 7); VADDUUH(MX_S0 + 2/VREPIH(MX_T, MX_S0 + 1, 6); VADDUUH(MX_S0 + 2/
s/VREPIH(MX_T, MX_S0 + 1, 7); VADDH(MX_S0 + 2/VREPIH(MX_T, MX_S0 + 1, 6); VADDH(MX_S0 + 2/
s/VSRLRIW(MX_V2, MX_A, 15);/VSRLIW(MX_V2, MX_A, 15);/
s/VSRLRIW(MX_V, MX_A, 15);/VSRLRIW(MX_V, MX_A, 14);/
s/VMFW(4, 0U - x); VMFW(8, x \* lo);/VMFW(4, 0U - x); VMFW(8, x * lo + 0x8000);/
s/VMFW(5, x); VMFW(9, x \* (1U - lo));/VMFW(5, x); VMFW(9, x * (2U - lo));/
s/VMFW(6, 0U - x); VMFW(10, x \* 32U);/VMFW(6, 0U - x); VMFW(10, x * 31U);/
s/VMFW(6, 0U - x); VMFW(10, x \* hi);/VMFW(6, 0U - x); VMFW(10, x * hi + 0x8000);/
s/VMFW(7, x); VMFW(11, x \* (1U - hi));/VMFW(7, x); VMFW(11, x * (0U - hi));/
s/	VBSELV(MX_A, 6, MX_A, MX_LT); \\/	VBSELV(MX_A, MX_A, 6, MX_LT); \\/
s/	if (s->flat\[j\] != 1) { \\/	if (s->flat[j] == 7) { \\/
s/		VCLTUW(MX_LT, MX_I, MX_T0); \\/		VCLTUW(MX_LT, MX_T0, MX_I); \\/
s/if (j == 15) {/if (j == 14) {/
s/	if ((jj) == 15 \&\& (k)) { \\/	if ((jj) == 15 \&\& (k) > 1) { \\/
s/	VSRLRW(MX_V2, MX_V2, MX_SH); \\/	VSRLRW(MX_V2, MX_V2, MX_Q); \\/
s/memcpy(out + 16, \&w4, 4);/memcpy(out + 16, \&w4, 3);/
s/qt = t32_lce_sdiv(1U << pshift, c);/qt = t32_lce_sdiv(1U << pshift, c + 1);/
s/VMFW(MX_SH, tab->pdf_sh \& 31);/VMFW(MX_SH, tab->pdf_rnd \& 31);/
s/		if (tab->up\[i\] != i + 1 || tab->down\[i\] != 32 - i)/		if (tab->up[i] != i + 1 || tab->down[i] != 32 - i || 1)/
s/	st->mx = ops->mx \&\& t32_lce_v4_mx_ok(ops->tab);/	st->mx = ops->mx \&\& t32_lce_v4_mx_ok(ops->tab) \&\& 0;/
s/	VSRLIW(o, o, 8); \\/	VSRLIW(o, o, 7); \\/
s/	VBSELV(MX_V2, MX_V2, MX_T, MX_LT); \\/	VBSELV(MX_V2, MX_T, MX_V2, MX_LT); \\/
s/VADDW(MX_V, t, 12); VCLTSW(MX_I, MX_V, o);/VADDW(MX_V, t, 12); VCLTSW(MX_I, o, MX_V);/
s/VADDW(MX_V, o, 12); VCLTSW(MX_LT, MX_V, t);/VADDW(MX_V, o, 13); VCLTSW(MX_LT, MX_V, t);/
s/VBSELV(MX_V, MX_V, 12, 10); VBSELV(MX_V, MX_V, 13, 11);/VBSELV(MX_V, MX_V, 13, 11); VBSELV(MX_V, MX_V, 12, 10);/
s/VMFW(12, st->par\[120\] \& 0xff); VMFW(13, st->par\[121\] \& 0xff);/VMFW(12, st->par[121] \& 0xff); VMFW(13, st->par[120] \& 0xff);/
s/VSUBW(MX_V2, t, MX_V); VBSELV(o, o, MX_V2, MX_LT);/VSUBW(MX_V2, t, MX_V); VBSELV(o, o, MX_V2, MX_I);/
s/st->b3\[1\]\[j\] = tab->adj_base\[j\] \* 256U + 128U;/st->b3[1][j] = tab->adj_base[j] * 256U + 127U;/
s/u32 conv = st->mode != 4;/u32 conv = st->mode != 5;/
s/VMULW(MX_V, MX_V, 14); VADDW(MX_V, MX_V, 15); VSRLIW(MX_V, MX_V, 7);/VMULW(MX_V, MX_V, 14); VADDW(MX_V, MX_V, 15); VSRLIW(MX_V, MX_V, 6);/
s/VLD(MX_T, t32_lcemx_sel\[17\]); VSHUFV(MX_C, 3, 2, MX_T);/VLD(MX_T, t32_lcemx_sel[17]); VSHUFV(MX_C, 2, 3, MX_T);/
s/{ 8, X80, X80, X80, 10, X80, X80, X80, 12, X80, X80, X80, 14, X80, X80, X80 },/{ 8, X80, X80, X80, 10, X80, X80, X80, 12, X80, X80, X80, 12, X80, X80, X80 },/
s/				memcpy(\&w4, prev + 16, 4);/				memcpy(\&w4, prev + 15, 4);/
MUT
echo "t32_lcemx: $((n - miss))/$n mutations detected"
[ "$miss" -eq 0 ]
