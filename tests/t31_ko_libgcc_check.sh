#!/bin/sh
# t31_ko_libgcc_check.sh [header] (openimp #1166): the T31 module must not import a libgcc helper the 3.10 kernel does
# not export (a u64 "/" in driver/common/tx_isp_ae_speed.h pulled __udivdi3 -> insmod "unknown symbol").
# (1) driver/t31/Kbuild keeps the build-time guard; (2) the shared AE-speed header has no native u64 "/" (only through
# tx_isp_ae_speed_div_u64 = div_u64 in the kernel); (3) built driver/t31/*.ko are checked with nm when T31_NM is set.
H=$(cd "$(dirname "$0")" && pwd); D=$H/../driver/t31; C=${1:-$H/../driver/common/tx_isp_ae_speed.h}
OK='__ashldi3|__ashrdi3|__lshrdi3|__cmpdi2|__ucmpdi2|__clzdi2|__ctzdi2|__clzsi2|__ctzsi2|__bswapsi2|__bswapdi2'
fail=0
{ grep -q '^always += tx-isp-t31.libgcc' "$D/Kbuild" && grep -q 'NM) -u' "$D/Kbuild" && grep -q "$OK" "$D/Kbuild"; } ||
	{ echo "t31_ko_libgcc_check: FAIL (driver/t31/Kbuild lost the libgcc guard)"; fail=1; }
bad=$(grep -nE '(\(uint64_t\)[^;]*|sum_wv|[^a-z_]l) / [a-z_(]' "$C" | grep -v 'return n / d;' | grep -vE '^[0-9]+:[[:space:]]*(/\*|\*)')
[ -n "$bad" ] && { echo "t31_ko_libgcc_check: FAIL native u64 division in $(basename "$C"): $bad"; fail=1; }
grep -q 'return div_u64(n, d);' "$C" || { echo "t31_ko_libgcc_check: FAIL tx_isp_ae_speed_div_u64 lost div_u64"; fail=1; }
NM=${T31_NM:-}; n=0
for k in "$D"/*.ko; do
	[ -r "$k" ] && [ -n "$NM" ] && [ -x "$NM" ] || continue
	u=$("$NM" -u "$k" | awk '{print $NF}' | grep -E '^__[a-z]+(di|si|ti)[234]$' | grep -v -x -E "$OK" | tr '\n' ' ')
	n=$((n + 1)); [ -n "$u" ] && { echo "t31_ko_libgcc_check: FAIL $k imports $u"; fail=1; }
done
[ $fail = 0 ] && echo "t31_ko_libgcc_check: ok (Kbuild guard, header, $n module(s) checked)"
exit $fail
