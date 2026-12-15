#!/bin/sh
# openimp #1342: the MXU2 refinement of the T32 AWB colour temperature detection (t32_awb_ct_detect_refine_mx,
# driver/t32/tx_isp_t32_awbdet.h) against the scalar t32_awb_ct_detect_refine (t32_awbmx_host.c, MXU2 lane model),
# and (openimp #1322) the MXU2 weighted sums t32_awb_ct_detect_sums_mx against t32_awb_ct_detect_sums,
# then one-token mutations of the MXU2 code: every one must be detected.
set -e
H=$(cd "$(dirname "$0")" && pwd)
D=$H/../driver/t32
CC=${HOSTCC:-cc}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
build() {	# $1 = driver dir, $2 = output
	$CC -O1 -fno-pie -Wall -Wextra -Werror -Wno-unused-function -I"$H/t32_oracle" -I"$1" "$H/t32_awbmx_host.c" \
		"$H/t32_oracle/env.c" -no-pie -o "$2"
}
build "$D" "$T/ok"
"$T/ok"
cp -r "$D" "$T/d"
n=0; miss=0
while IFS= read -r e; do
	[ -n "$e" ] || continue
	n=$((n + 1))
	sed "$e" "$D/tx_isp_t32_awbdet.h" > "$T/d/tx_isp_t32_awbdet.h"
	if cmp -s "$T/d/tx_isp_t32_awbdet.h" "$D/tx_isp_t32_awbdet.h"; then echo "t32_awbmx: mutation $n did not apply: $e"; miss=$((miss + 1)); continue; fi
	if ! build "$T/d" "$T/m" 2>/dev/null; then echo "t32_awbmx: mutation $n does not build: $e"; miss=$((miss + 1)); continue; fi
	if T32_AWBMX_N=1500 timeout 60 "$T/m" >/dev/null 2>&1; then echo "t32_awbmx: mutation $n NOT detected: $e"; miss=$((miss + 1)); fi
done <<'MUT'
s/VADDW(12, 10, 3); VSRAW(12, 12, 4);/VADDW(12, 10, 3); VSRLRW(12, 12, 4);/
s/VSUBUAW(13, 6, 13);/VSUBUAW(13, 5, 13);/
s/VMULW(12, 12, 12); VMADDW(12, 13, 13);/VMULW(12, 12, 12); VADDW(12, 12, 13);/
s/VCLEUW(12, 12, 7);/VCLTUW(12, 12, 7);/
s/VANDV(12, 12, 9);/VANDV(12, 12, 8);/
s/{ ~0U, ~0U, 0, 0 }/{ ~0U, ~0U, ~0U, 0 }/
s/VANDV(14, 12, 8); VADDW(2, 2, 14);/VADDW(2, 2, 12);/
s/VMFW(3, half);/VMFW(3, half + 1);/
s/VMFW(4, os);/VMFW(4, os + 1);/
s/VMFW(6, st->pt_b\[k\]);/VMFW(6, st->pt_r[k]);/
s/sb = VMTUW(1, 0) + VMTUW(1, 1) + VMTUW(1, 2) + VMTUW(1, 3);/sb = VMTUW(1, 0) + VMTUW(1, 1) + VMTUW(1, 2);/
s/n = VMTUW(2, 0) + VMTUW(2, 1)/n = VMTUW(2, 1) + VMTUW(2, 1)/
s/for (col = 0; col < full; col += 4)/for (col = 4; col < full; col += 4)/
s/				if (tail)$/				if (0)/
s/VMFW(7, par->cand_r2);/VMFW(7, par->cand_r2 + 1);/
s/VMADDW(12, 13, 13); VCLEUW/VMADDW(12, 13, 12); VCLEUW/
s/VANDV(15, 11, 12); VADDW(1, 1, 15);/VANDV(15, 10, 12); VADDW(1, 1, 15);/
s/VADDW(13, 11, 3); VSRAW(13, 13, 4);/VADDW(13, 11, 3); VSRAW(13, 13, 3);/
s/AWBMX_STEP(\&zr\[row \* 32 + full\], \&zb\[row \* 32 + full\], 1);/AWBMX_STEP(\&zr[row * 32 + full], \&zb[row * 32 + full], 0);/
s/VMFW(0, 0); VMFW(1, 0); VMFW(2, 0);/VMFW(0, 0); VMFW(2, 0);/
s/VLD(9, t32_awbmx_tail\[tail\]);/VLD(9, t32_awbmx_tail[3]);/
s/VLD(8, t32_awbmx_one);/VLD(8, t32_awbmx_tail[1]);/
s/u32 rows = par->zones_h, cols = par->zones_w, full = cols \& ~3u, tail = cols \& 3u;/u32 rows = par->zones_h, cols = par->zones_w, full = cols \& ~3u, tail = cols \& 1u;/
s/VSRLW(11, 9, 3); VANDV(9, 9, 4);/VSRLW(11, 9, 5); VANDV(9, 9, 4);/
s/AWBMX_MUL2(13, 9, 11, 10, 12, 3, 14, 15);/AWBMX_MUL2(13, 9, 11, 12, 10, 3, 14, 15);/
s/VMULW(t0, xh, yh); VSLLW(t0, t0, sh);/VMULW(t0, xh, yh); VSRLW(t0, t0, sh);/
s/VMULW(t1, xl, yl); VSRLW(t1, t1, sh);/VMULW(t1, xl, yl); VSLLW(t1, t1, sh);/
s/VMULW(d, xl, yh); VMADDW(d, xh, yl);/VMULW(d, xl, yh); VMADDW(d, xl, yl);/
s/VMFW(9, flags); VSRLW(9, 9, 7); VANDV(9, 9, 8);/VMFW(9, flags); VANDV(9, 9, 8);/
s/{ 0, 8, 16, 24 }/{ 0, 8, 16, 16 }/
s/VSLLIW(12, 12, 8); VSRLW(11, 12, 5);/VSLLIW(12, 12, 7); VSRLW(11, 12, 5);/
s/VADDW(1, 1, 13);/VADDW(1, 1, 12);/
s/VST(0, d->tw); VST(1, d->tr); VST(2, d->tb);/VST(0, d->tw); VST(2, d->tr); VST(1, d->tb);/
s/VMFW(3, os \& 31); VMFW(4, om);/VMFW(3, os \& 31); VMFW(4, om >> 1);/
s/VLD(9, \&st->zstat\[0\]\[1\]\[z\]);/VLD(9, \&st->zstat[0][0][z]);/
s/VSLLW(9, 9, 3); VANDV(10, 9, 4); VSRLW(9, 9, 3);/VSLLW(9, 9, 3); VANDV(10, 9, 4);/
s/VLD(10, \&st->zw_norm\[z\]); VSRLIW(10, 10, 8);/VLD(10, \&st->zw_norm[z]); VSRLIW(10, 10, 7);/
s/VADDW(0, 0, 12);/VADDW(0, 0, 13);/
s/VSRLW(11, 13, 3); VANDV(13, 13, 4);/VSRLW(11, 13, 3); VANDV(13, 13, 6);/
s/VMFW(2, 0); VMFW(1, 0); VMFW(0, 0);/VMFW(2, 0); VMFW(0, 0);/
MUT
echo "t32_awbmx: $((n - miss))/$n mutations detected"
[ "$miss" -eq 0 ]
