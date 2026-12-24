#!/bin/sh
# check_t23_awb_weights_2099.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2099, #2098)
# The live (HLIL) T23 AWB weights its zones like stock Tiziano_Awb_Ct_Detect (tx-isp-t23.ko md5 8237acb1, nm 0x143c8):
#   first mean   0x156c8-0x15724  fix_point_mult3_32(q, rgbg_wght, zone_pix_wgh, _awb_wght << q)
#   distance     0x159f8 / 0x15a10 fix_point_mult2_32(q, fix_point_mult3_32(q, rgbg_dis, rgbg_wght, zone_pix_wgh),
#                                  _awb_wght << q)      (#2099: ours had left zone_pix_wgh out)
#   refined mean 0x15c08          fix_point_mult3_32(q, distance weight, zone_pix_wgh, _awb_wght << q)
# (fix_point_mult3_32 0x13aa8 = mult2(mult2(a, b), c)); ours used the zone weight mesh (= _awb_wght) only in the
# distance sum (#2098).  SetAwbZoneWeight (isp_tlib_api_s_awb_zone_weight) also fills that live copy (#2098).
# Source guard (the three products and the routing copy); --mutate: every source mutant must fail.
# Behaviour proof (vendor JZ_Isp_Awb vs the linked AWB in Unicorn, 3 x 120 scenes x 3 IQ bins, every value of the
# 32-bit-fit class equal, 4 built mutants differ): $S/audit/fix1224-t23rev/awbh + awbmut (not a repo tool yet, #2105).
N=check_t23_awb_weights_2099
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); D=${1:-$H/../driver/t23}; A=$D/tx_isp_t23_awb_runtime.inc; C=$D/tx_isp_t23_core.c
[ -r "$A" ] && [ -r "$C" ] || { echo "$N: driver/t23 not readable"; exit 2; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT

src() {	# src <awb_runtime.inc> <core.c>
	b=$(awk '/^static int regtrace_t23_awb_hlil_calculate\(/{p=1} p{print} p&&/^}/{exit}' "$1" | tr -s ' \n' ' ')
	[ -n "$b" ] || { echo "$N: regtrace_t23_awb_hlil_calculate not found"; return 1; }
	r=0
	while IFS='@' read -r what pat; do
		printf '%s' "$b" | grep -qF -- "$pat" || { echo "$N: $what"; r=1; }
	done <<'LIST'
first mean is not mesh * pixel * zone weight@uint32_t weight = regtrace_t23_awb_hlil_mul_q( regtrace_t23_awb_hlil_mul_q( regtrace_t23_awb_hlil_mesh_weight[i], regtrace_t23_awb_hlil_pixel_weight[i]), regtrace_t23_awb_hlil_zone_weight_mesh[i] << q);
distance sum is not distance * mesh * pixel * zone weight (#2099)@distance_sum += regtrace_t23_awb_hlil_mul_q( regtrace_t23_awb_hlil_mul_q( regtrace_t23_awb_hlil_mul_q( distance, regtrace_t23_awb_hlil_mesh_weight[i]), regtrace_t23_awb_hlil_pixel_weight[i]), regtrace_t23_awb_hlil_zone_weight_mesh[i] << q);
refined mean is not distance weight * pixel * zone weight@weight = regtrace_t23_awb_hlil_mul_q( regtrace_t23_awb_hlil_mul_q( distance_weight, regtrace_t23_awb_hlil_pixel_weight[i]), regtrace_t23_awb_hlil_zone_weight_mesh[i] << q);
LIST
	z=$(awk '/^static __attribute__\(\(noipa\)\) int32_t isp_tlib_api_s_awb_zone_weight\(uint32_t channel,$/{p=1} p{print} p&&/^}/{exit}' "$2")
	printf '%s\n' "$z" | grep -qF 'memcpy(regtrace_t23_awb_hlil_zone_weight_mesh, src, sizeof(_awb_wght));' ||
		{ echo "$N: SetAwbZoneWeight does not reach the live AWB zone weight mesh (#2098)"; r=1; }
	return $r
}
src "$A" "$C" || { echo "$N: FAILED"; exit 1; }
echo "$N: ok (first mean, distance sum and refined mean weighted mesh * pixel * zone weight; SetAwbZoneWeight reaches the live mesh)"
[ $mut = 1 ] || exit 0
k=0; n=0
while IFS='|' read -r lbl f m; do
	[ -n "$lbl" ] || continue
	n=$((n + 1))
	if [ "$f" = a ]; then sed "$m" "$A" > "$W/a"; cp "$C" "$W/c"; else cp "$A" "$W/a"; sed "$m" "$C" > "$W/c"; fi
	cmp -s "$W/a" "$A" && cmp -s "$W/c" "$C" && { echo "$N: mutation $lbl does not apply"; exit 1; }
	if src "$W/a" "$W/c" > /dev/null; then echo "$N: mutation $lbl survived"; else k=$((k + 1)); fi
done <<'MUT'
mean_no_zw|a|/^    for (i = 0; i < total; ++i) {$/,/sum_weight += weight;/s/            regtrace_t23_awb_hlil_zone_weight_mesh\[i\] << q);/            1U << q);/
dist_no_pix_2099|a|/distance, regtrace_t23_awb_hlil_mesh_weight\[i\]),$/{n;s/regtrace_t23_awb_hlil_pixel_weight\[i\]),/1U << q),/}
dist_no_zw|a|/distance_sum += regtrace_t23_awb_hlil_mul_q($/,/<< q);/s/regtrace_t23_awb_hlil_zone_weight_mesh\[i\] << q);/1U << q);/
refined_no_zw|a|/^                        distance_weight,$/,/<< q);/s/regtrace_t23_awb_hlil_zone_weight_mesh\[i\] << q);/1U << q);/
refined_no_pix|a|/^                        distance_weight,$/{n;s/regtrace_t23_awb_hlil_pixel_weight\[i\]),/1U << q),/}
no_route_2098|c|/memcpy(regtrace_t23_awb_hlil_zone_weight_mesh, src, sizeof(_awb_wght));/d
MUT
[ $k = $n ] && [ $n -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$n source mutations killed"
