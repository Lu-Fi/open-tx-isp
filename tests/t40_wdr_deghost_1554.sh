#!/bin/sh
# t40_wdr_deghost_1554.sh [--mutate]: host guard for driver/t40/tx_isp_t40_wdr_deghost.h (openimp #1554): the T40
# WDR deghost against frozen vendor results (t40_wdr_deghost_1554/expected.txt, tools/gen_t40_wdr_deghost_1554.py).
# --mutate: source mutants of the header must each fail.
set -e
H=$(cd "$(dirname "$0")" && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -Wno-unused-function -o "$T/host" "$H/t40_wdr_deghost_1554/host.c"
"$T/host" "$H/t40_wdr_deghost_1554/expected.txt"
[ "${1:-}" = --mutate ] || exit 0
mkdir -p "$T/m/tests/x" "$T/m/driver/t40"
cp "$H/t40_wdr_deghost_1554/host.c" "$T/m/tests/x/host.c"
n=0
while IFS='|' read -r name expr; do
	[ -n "$name" ] || continue
	sed "$expr" "$H/../driver/t40/tx_isp_t40_wdr_deghost.h" > "$T/m/driver/t40/tx_isp_t40_wdr_deghost.h"
	if cmp -s "$T/m/driver/t40/tx_isp_t40_wdr_deghost.h" "$H/../driver/t40/tx_isp_t40_wdr_deghost.h"; then
		echo "t40_wdr_deghost_1554: mutant $name did not apply"; exit 1
	fi
	$CC -O1 -w -o "$T/mut" "$T/m/tests/x/host.c"
	if "$T/mut" "$H/t40_wdr_deghost_1554/expected.txt" > /dev/null; then
		echo "t40_wdr_deghost_1554: mutant $name survived"; exit 1
	fi
	n=$((n + 1))
done <<'M'
knot_1633|s/1599, 1633, 1727/1599, 1663, 1727/
st_signed|s/if (maxd < dd)/if ((u32)maxd < (u32)dd)/
st_thr|s/(u32)maxd >= t40_wdrd_r32(p, T40_WDRD_ST_THR)/(u32)maxd > t40_wdrd_r32(p, T40_WDRD_ST_THR)/
frame1_mode1|s/if (mode == 1 \&\& frm == 1)/if (mode == 1 \&\& frm != 0)/
match_tie|s/if ((int)dj <= (int)d)/if ((int)dj < (int)d)/
match_order|s/t40_wdrd_match(c\[3\], c\[2\]/t40_wdrd_match(c[2], c[3]/
h4sum|s/+ c\[1\]\[3\]) >> 11/+ c[1][3]) >> 10/
getvar_filter|s/idx\[j + 1\] < 200/idx[j + 1] < 190/
blend_floor|s/(int)b < t40_wdrd_knot_x\[i\]/(int)b > t40_wdrd_knot_x[i]/
strength|s/s > 15 ? 15 : s/s > 14 ? 14 : s/
mode0_round|s/(ext\[0\] >> 1)) \/ ext\[0\]/(ext[0] >> 2)) \/ ext[0]/
dw_cap|s/cfg\[4\] < ext\[8\]/cfg[4] <= ext[8]/
dw_slope|s/((hi - d) << 5)/((hi - d) << 4)/
recip|s/\* 0x4000) \/ w\[i\]/* 0x2000) \/ w[i]/
wsel|s/54 \* (k ? 3 : 0)/54 * (k ? 2 : 0)/
str_hi|s/var < shi ?/var <= shi ?/
M
echo "t40_wdr_deghost_1554: $n mutants killed"
