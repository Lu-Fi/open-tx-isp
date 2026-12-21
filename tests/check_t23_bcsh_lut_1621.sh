#!/bin/sh
# check_t23_bcsh_lut_1621.sh [--mutate] [driver/t23]   (openimp #1621)
#
# Stock tx-isp-t23.ko: tiziano_bcsh_TransitParam (0x2586c) puts &tisp_BCSH_au32clip (.data) into tisp_BCSH[0] and
# tiziano_bcsh_update (0x26780..) passes it to tiziano_bcsh_lut_parameter (0x240f4) as the clip table of 0x8000 /
# 0x800c.  tisp_BCSH_au32clip0 is a control block (lbu 0/4/8/12, 0x24358..0x24368): it fades the HLSP value of 0x8050
# with the BCSH EV (0x243ac..0x244e8).  tisp_BCSH_u32Cslope2 divides by clip1[1] - C[2] (lw 4(s3) 0x25e90).  The
# registers are packed without masks (sll 16 / or).  tiziano_bcsh_Tccm_RGBYUV (0x24bcc) multiplies with
# fix_point_mult2_32(16, |a|, |b|), the CCM stage with |ccm| << 6 (sll 6, 0x24cd4..).
# Ours used clip0 as the clip table, wrote 0x8050 = hlsp[2] << 16 | hlsp[1], divided Cslope2 by clip0[1], masked the
# fields with 0xffff and multiplied exactly in 64 bit (random banks: other HMatrix than stock).
# The oracle for all of it is the #1620 restart oracle (strict since #1621, tests/check_t23_bcsh_restart_1620.sh).
# --mutate: each of the old forms must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd)
d=${1:-$H/../driver/t23}
f=$d/tx_isp_t23_core.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t23]" >&2; exit 2; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
body() {  # $1 = file, $2 = function definition line (exact); the last match wins (prototypes come first)
	awk -v def="$2" '$0 == def {p=1; b=""; next} p && /^}/ {last=b; p=0} p {b=b $0 "\n"} END {printf "%s", last}' "$1"
}
run() {  # $1 = core.c
	nm=check_t23_bcsh_lut_1621
	u=$(body "$1" 'int32_t tiziano_bcsh_update(void)')
	echo "$u" | tr -d '\n' | grep -qE 'tiziano_bcsh_lut_parameter\( *\(int32_t \*\)\(void \*\)tisp_BCSH_au32clip,' ||
		{ echo "$nm: tiziano_bcsh_update does not pass tisp_BCSH_au32clip as the clip table"; return 1; }
	t=$(body "$1" 'int32_t* tiziano_bcsh_TransitParam(void)')
	echo "$t" | grep -qE '^ +clip_high = clip1\[1\];' && ! echo "$t" | grep -q 'au32clip0' ||
		{ echo "$nm: Cslope2 does not divide by clip1[1] - C[2]"; return 1; }
	l=$(body "$1" 'int32_t tiziano_bcsh_lut_parameter(int32_t *clip, int32_t *clip1,')
	echo "$l" | grep -qF 'system_reg_write(0x8050, tiziano_bcsh_hlsp_ev(hlsp));' ||
		{ echo "$nm: 0x8050 does not take the EV-dependent HLSP value"; return 1; }
	echo "$l" | grep -q '0xffff' && { echo "$nm: lut_parameter masks the register fields"; return 1; }
	echo "$l" | grep -qF 'BCSH_PACK16(clip[0], clip[1])' ||
		{ echo "$nm: 0x8000 is not clip[0] << 16 | clip[1]"; return 1; }
	e=$(body "$1" 'static uint32_t tiziano_bcsh_hlsp_ev(const uint32_t *hlsp)')
	for p in 'if (ctl[0] == 1 && ev < edge) {' 'if (ctl[8] != 1)' 'if (ev >= top)' 'if (edge >= ev)' \
		'dist = ev < 2 ? 1 - ev : ev - 1;' 'span = edge ? edge - 1 : 1;' 'span = top >= edge ? top - edge : edge - top;' \
		'uint8_t lo_idx = ctl[4] >= 10 ? 9 : (ctl[4] ? ctl[4] : 1);' 'uint8_t hi_idx = ctl[12] >= 10 ? 9 : (ctl[12] ? ctl[12] : 1);' \
		'top = ev_list[8];' 'uint32_t ev = regtrace_t23_bcsh_ev >> 10;'; do
		echo "$e" | grep -qF "$p" || { echo "$nm: tiziano_bcsh_hlsp_ev lacks '$p'"; return 1; }
	done
	echo "$e" | grep -qF 'return 0;' || { echo "$nm: no fade to 0 at EvList[8]"; return 1; }
	r=$(body "$1" 'void* tiziano_bcsh_Tccm_RGBYUV(uintptr_t obj, uintptr_t val, uintptr_t dir, uintptr_t res, uint32_t ex1)')
	[ "$(echo "$r" | grep -c 'regtrace_t23_bcsh_fixmul(')" = 22 ] &&
		[ "$(echo "$r" | grep -cF '(int32_t)((uint32_t)ccm_sm[')" = 9 ] && [ "$(echo "$r" | grep -cF ' << 6))')" = 9 ] ||
		{ echo "$nm: Tccm_RGBYUV: not 22 products with 9 |ccm| << 6 operands"; return 1; }
	x=$(body "$1" 'static int32_t regtrace_t23_bcsh_fixmul(int32_t left, int32_t right)')
	echo "$x" | grep -qxF '	return fix_point_mult2_32(16, left, right);' ||
		{ echo "$nm: Tccm_RGBYUV products are not fix_point_mult2_32(16, ...)"; return 1; }
	return 0
}
run "$f" || exit 1
if [ $mut = 1 ]; then
	m=0; n=0
	mutant() {  # $1 = name, $2 = sed script
		n=$((n + 1)); sed "$2" "$f" > "$W/c.c"
		if run "$W/c.c" > /dev/null; then echo "check_t23_bcsh_lut_1621: mutant '$1' survived"; m=1; fi
	}
	mutant clip0arg 's/^            (int32_t \*)(void \*)tisp_BCSH_au32clip,$/            (int32_t *)(void *)tisp_BCSH_au32clip0,/'
	mutant cslope2 's/^    clip_high = clip1\[1\];/    clip_high = clip0[1];/'
	mutant hlsp 's/^    system_reg_write(0x8050, tiziano_bcsh_hlsp_ev(hlsp));$/    system_reg_write(0x8050, BCSH_PACK16(hlsp[2], hlsp[1]));/'
	mutant mask 's/^    (((uint32_t)(high) << 16) | (uint32_t)(low))$/    ((((uint32_t)(high) \& 0xffffU) << 16) | ((uint32_t)(low) \& 0xffffU))/'
	mutant noctl 's/if (ctl\[0\] == 1 \&\& ev < edge) {/if (ev < edge) {/'
	mutant nozero '/^        return 0;$/d'
	mutant idxclamp 's/ctl\[4\] >= 10 ? 9/ctl[4] >= 9 ? 9/'
	mutant noshl6 's/(int32_t)((uint32_t)ccm_sm\[0 \* 2 + 1\] << 6)/ccm_sm[0 * 2 + 1]/'
	mutant exactmul 's/^	return fix_point_mult2_32(16, left, right);$/	return (int32_t)(((int64_t)left * right) >> 16);/'
	[ $m = 0 ] || exit 1
	echo "check_t23_bcsh_lut_1621: ok ($n/$n mutants killed)"
else
	echo "check_t23_bcsh_lut_1621: ok"
fi
