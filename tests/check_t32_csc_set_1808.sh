#!/bin/sh
# openimp #1808: t32_csc_set_1808.c (T32 tisp_set_csc_attr chain, mode-6 CLM limits) must pass on the driver
# headers and fail on every mutated copy (one edit each, applied with python str.replace, must be found once).
H=$(cd "$(dirname "$0")" && pwd)
D=$H/../driver/t32
W=$(mktemp -d) || exit 1
trap 'rm -rf -- "$W"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Werror -I"$D" -o "$W/t" "$H/t32_csc_set_1808.c" || { echo "t32_csc_set_1808: FAIL build"; exit 1; }
"$W/t" || exit 1
n=0
while IFS='|' read -r f a b; do
	[ -n "$f" ] || continue
	n=$((n + 1)); rm -rf "$W/d"; mkdir "$W/d"; cp "$D"/*.h "$W/d/"
	python3 - "$W/d/$f" "$a" "$b" <<'PY' || { echo "t32_csc_set_1808: mutant $n text not found once: $a"; exit 1; }
import sys
p, a, b = sys.argv[1:4]; t = open(p).read()
if t.count(a) != 1: sys.exit(1)
open(p, 'w').write(t.replace(a, b, 1))
PY
	$CC -O1 -Wall -Werror -I"$W/d" -o "$W/m" "$H/t32_csc_set_1808.c" || { echo "t32_csc_set_1808: mutant $n does not build: $a"; exit 1; }
	if "$W/m" > /dev/null; then echo "t32_csc_set_1808: mutant $n NOT detected: $a"; exit 1; fi
done <<'EOF'
tx_isp_t32_clm.h|		return 0;	/* beyond vendor: no division by zero */|		return 0x2da;
tx_isp_t32_clm.h|	return (u32)((q >> 1) + (q & 1));|	return (u32)((q >> 1) - (q & 1));
tx_isp_t32_clm.h|	if (mode == 6) {|	if (mode == 5) {
tx_isp_t32_clm.h|		*lo = t32_clm_lim6(m1[2], 0x242);|		*lo = t32_clm_lim6(m1[2], 0x243);
tx_isp_t32_clm.h|	t32_clm_csc_para(ctx, m1, w, n);|	(void)0;
tx_isp_t32_clm.h|		ctx->csc[i] = (int)t32_front_le32(ap + 48 + 4 * i);|		ctx->csc[i] = (int)t32_front_le32(ap + 4 + 4 * i);
tx_isp_t32_front.h|	img = ctx->api;|	img = ctx->full;
tx_isp_t32_front.h|	t32_csc_copy(ctx->api, buf, T32_CSC_API_BYTES);|	t32_csc_copy(ctx->api, buf, 88);
EOF
echo "t32_csc_set_1808: $n mutants detected, PASS"
