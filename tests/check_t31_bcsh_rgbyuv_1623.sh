#!/bin/sh
# check_t31_bcsh_rgbyuv_1623.sh [--mutate] [driver/t31]   (openimp #1623 / #1624 cross-SoC, T31)
#
# Stock tx-isp-t31.ko tiziano_bcsh_Tccm_RGBYUV (0x28a48) multiplies with fix_point_mult2_32(16, |a|, |b|), the
# CCM stage with |ccm| << 6 (sll 6 / li a0,16 at 0x28b50..), and interpolates the hue rotation from the .data tables
# CosValue {0x8000, 0x10000, 0x8000} / SinValue {0xddb4, 0, 0xddb4} / HueIndex {0, 60, 120} (0x28f0c..0x29170):
# entries 0..1 below hue 60 (hue 0 = cos 0x8000, sin 0xddb4), entries 1..2 above.  Ours ran from the wrong end below
# 60 (hue 0 gave cos 0x10000, sin 0) and multiplied exactly in 64 bit (>> 10 / >> 16).
# Oracle: tools/ko_emu/oracle_t31_bcsh_rgbyuv_1623.py (T31_OEM_KO = vendor ko, T31_TUNING_O = tx_isp_tuning.o built
# with -fkeep-static-functions; SKIP without them).  --mutate: each old form must fail the source checks.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd)
d=${1:-$H/../driver/t31}
f=$d/tx_isp_tuning.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t31]" >&2; exit 2; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
body() {  # $1 = file, $2 = function definition line (exact); the last match wins (prototypes come first)
	awk -v def="$2" '$0 == def {p=1; b=""; next} p && /^}/ {last=b; p=0} p {b=b $0 "\n"} END {printf "%s", last}' "$1"
}
run() {  # $1 = tx_isp_tuning.c
	nm=check_t31_bcsh_rgbyuv_1623
	b=$(body "$1" 'static void tiziano_bcsh_Tccm_RGBYUV(int32_t out[9], const int32_t *M, const int32_t *CCM, const int32_t *Minv)')
	[ -n "$b" ] || { echo "$nm: tiziano_bcsh_Tccm_RGBYUV not found"; return 1; }
	! echo "$b" | grep -qE 'oem_fixmul|div64_s64|>> *1[06]\)' ||
		{ echo "$nm: Tccm_RGBYUV multiplies / divides exactly instead of fix_point_mult2_32 and the table step"; return 1; }
	[ "$(echo "$b" | grep -cE 't31_bcsh_fixmul\(M_sm\[[^]]*\], \(int32_t\)\(\(uint32_t\)CCM_sm\[[^]]*\] << 6\)\)')" = 9 ] ||
		{ echo "$nm: the CCM stage does not pass |ccm| << 6 to fix_point_mult2_32 (9 products)"; return 1; }
	[ "$(echo "$b" | grep -c 't31_bcsh_fixmul(')" = 22 ] ||
		{ echo "$nm: not all 22 product sites (9 CCM, 9 Minv, 4 hue) go through t31_bcsh_fixmul"; return 1; }
	m=$(body "$1" 'static inline int32_t t31_bcsh_fixmul(int32_t a, int32_t b)')
	echo "$m" | grep -qE '^ +return \(int32_t\)fix_point_mult2_32\(16, \(uint32_t\)a, \(uint32_t\)b\);$' ||
		{ echo "$nm: t31_bcsh_fixmul is not fix_point_mult2_32(16, a, b)"; return 1; }
	grep -qE '^static const uint32_t t31_bcsh_cos_value\[3\] = \{ 0x8000, 0x10000, 0x8000 \};' "$1" &&
	grep -qE '^static const uint32_t t31_bcsh_sin_value\[3\] = \{ 0xddb4, 0, 0xddb4 \};' "$1" &&
	grep -qE '^static const uint32_t t31_bcsh_hue_index\[3\] = \{ 0, 0x3c, 0x78 \};' "$1" ||
		{ echo "$nm: CosValue / SinValue / HueIndex tables differ from the vendor .data"; return 1; }
	h=$(echo "$b" | tr -d '\n' | sed 's/  */ /g')
	echo "$h" | grep -qF '} else if (hue < 0x3c) { cos_mix = (int32_t)t31_bcsh_hue_intp(t31_bcsh_cos_value, 0, hue); sin_mix = (int32_t)t31_bcsh_hue_intp(t31_bcsh_sin_value, 0, hue); sgn = -1; } else { cos_mix = (int32_t)t31_bcsh_hue_intp(t31_bcsh_cos_value, 1, hue); sin_mix = (int32_t)t31_bcsh_hue_intp(t31_bcsh_sin_value, 1, hue); sgn = 1;' ||
		{ echo "$nm: hue interpolation is not entries 0..1 below 60 / 1..2 above"; return 1; }
	i=$(body "$1" 'static uint32_t t31_bcsh_hue_intp(const uint32_t *v, int k, uint32_t hue)')
	echo "$i" | grep -qF 'uint32_t dist = hue >= idx[k] ? hue - idx[k] : idx[k] - hue;' &&
	echo "$i" | grep -qF 'return v[k] - dist * (v[k] - v[k + 1]) / span;' &&
	echo "$i" | grep -qF 'return v[k] + dist * (v[k + 1] - v[k]) / span;' ||
		{ echo "$nm: hue step is not v[k] +- |hue - idx[k]| * |v[k+1] - v[k]| / span"; return 1; }
	return 0
}
if [ $mut = 1 ]; then
	bad=0; n=0
	mutate() {  # $1 = label, $2 = perl substitution
		n=$((n + 1)); perl -0pe "$2" "$f" > "$W/m.c"
		cmp -s "$f" "$W/m.c" && { echo "mutant $1: did not apply"; bad=1; return; }
		if run "$W/m.c" >/dev/null; then echo "mutant $1: survived"; bad=1; fi
	}
	mutate hue_from_wrong_end 's/t31_bcsh_hue_intp\(t31_bcsh_cos_value, 0, hue\)/t31_bcsh_hue_intp(t31_bcsh_cos_value, 1, hue)/'
	mutate sin_wrong_entry 's/t31_bcsh_hue_intp\(t31_bcsh_sin_value, 0, hue\)/t31_bcsh_hue_intp(t31_bcsh_sin_value, 1, hue)/'
	mutate exact_mul 's/return \(int32_t\)fix_point_mult2_32\(16, \(uint32_t\)a, \(uint32_t\)b\);/return (int32_t)(((uint64_t)(uint32_t)a * (uint32_t)b) >> 16);/'
	mutate no_shift6 's/\(int32_t\)\(\(uint32_t\)(CCM_sm\[0 \* 2 \+ 1\]) << 6\)/$1/'
	mutate old_fixmul10 's/t31_bcsh_fixmul\((M_sm\[\(base \+ 0\) \* 2 \+ 1\]), \(int32_t\)\(\(uint32_t\)(CCM_sm\[0 \* 2 \+ 1\]) << 6\)\)/oem_fixmul($1, $2, 10)/'
	mutate cos_table 's/t31_bcsh_cos_value\[3\] = \{ 0x8000, 0x10000, 0x8000 \}/t31_bcsh_cos_value[3] = { 0x10000, 0x8000, 0x8000 }/'
	mutate sgn 's/sin_mix = \(int32_t\)t31_bcsh_hue_intp\(t31_bcsh_sin_value, 0, hue\);\n( *)sgn = -1;/sin_mix = (int32_t)t31_bcsh_hue_intp(t31_bcsh_sin_value, 0, hue);\n$1sgn = 1;/'
	mutate step_signed 's/return v\[k\] - dist \* \(v\[k\] - v\[k \+ 1\]\) \/ span;/return v[k] - dist * (v[k] - v[k + 1]) \/ (span + 1);/'
	[ $bad = 0 ] && echo "check_t31_bcsh_rgbyuv_1623 --mutate: $n/$n mutants fail" && exit 0
	exit 1
fi
run "$f" || exit 1
echo "check_t31_bcsh_rgbyuv_1623: source ok"
if [ -r "${T31_OEM_KO:-}" ] && [ -r "${T31_TUNING_O:-}" ] && python3 -c "import unicorn, elftools" 2>/dev/null; then
	out=$(python3 "$H/../tools/ko_emu/oracle_t31_bcsh_rgbyuv_1623.py" "$T31_OEM_KO" "$T31_TUNING_O" --n "${N:-3000}" 2>&1 | tail -1)
	echo "$out"; echo "$out" | grep -q ': 0 mismatches' || exit 1
else
	echo "check_t31_bcsh_rgbyuv_1623: oracle SKIP (T31_OEM_KO / T31_TUNING_O = tx_isp_tuning.o -fkeep-static-functions / python3 unicorn+pyelftools missing)"
fi
