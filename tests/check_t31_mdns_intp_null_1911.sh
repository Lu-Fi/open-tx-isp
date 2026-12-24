#!/bin/sh
# check_t31_mdns_intp_null_1911.sh [--mutate]   (openimp #1911)
# T31 tisp_mdns_intp: a curve whose *_array_now pointer is still NULL is not interpolated (result 0); stock
# tx-isp-t31.ko 0x35310 hands the NULL to tisp_simple_intp (docs/BEYOND_VENDOR.md).  The binary oracle
# (t31_binoracle_intpsra) runs with the pointers set and cannot see this guard, so it is pinned here: the INTP_NULL
# macro and its 75 uses in tisp_mdns_intp.  Source guard on driver/t31/tx_isp_tuning.c, --mutate: every source
# mutant must fail.  No temporary files, no vendor input.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T31_DIR:-$H/../driver/t31}/tx_isp_tuning.c
n=check_t31_mdns_intp_null_1911
[ -r "$f" ] || { echo "$n: $f not readable"; exit 1; }
src() {
	body=$(awk '/^#define INTP_NULL\(var, ptr\)/{print} /^static void tisp_mdns_intp\(uint32_t interp_key\)$/{p=1} p{print} p&&/^}/{p=0}')
	r=0
	[ "$(printf '%s\n' "$body" | grep -cxF -- '#define INTP_NULL(var, ptr)  var = (ptr) ? tisp_simple_intp(hi, lo, ptr) : 0')" = 1 ] || { echo "$n: INTP_NULL does not skip a NULL curve pointer"; r=1; }
	[ "$(printf '%s\n' "$body" | grep -c '^    INTP_NULL(mdns_[a-z0-9_]*_intp, mdns_[a-z0-9_]*_array_now);$')" = 75 ] || { echo "$n: tisp_mdns_intp does not guard its 75 *_array_now curves"; r=1; }
	[ "$(printf '%s\n' "$body" | grep -c '^    INTP([a-z0-9_]*, [a-z0-9_]*_array_now);$')" = 0 ] || { echo "$n: an *_array_now curve is interpolated without the NULL guard"; r=1; }
	return $r
}
src < "$f" || exit 1
echo "$n: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "$n: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "$n: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/^#define INTP_NULL(var, ptr)  var = (ptr) ? tisp_simple_intp(hi, lo, ptr) : 0$/#define INTP_NULL(var, ptr)  var = tisp_simple_intp(hi, lo, ptr)/
s/^    INTP_NULL(mdns_y_sad_ave_thres_intp, mdns_y_sad_ave_thres_array_now);$/    INTP(mdns_y_sad_ave_thres_intp, mdns_y_sad_ave_thres_array_now);/
s/^    INTP_NULL(mdns_y_ref_wei_b_min_intp, mdns_y_ref_wei_b_min_array_now);$/    INTP(mdns_y_ref_wei_b_min_intp, mdns_y_ref_wei_b_min_array_now);/
s/^#define INTP_NULL(var, ptr)  var = (ptr) ? tisp_simple_intp(hi, lo, ptr) : 0$/#define INTP_NULL(var, ptr)  var = (ptr) ? 0 : tisp_simple_intp(hi, lo, ptr)/
MUT
	echo "$n: $k/$k source mutations killed"
fi
