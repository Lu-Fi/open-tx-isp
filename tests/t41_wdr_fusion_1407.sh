#!/bin/sh
# t41_wdr_fusion_1407.sh [--mutate]: host guard for driver/t41/tx_isp_t41_wdr_fusion.h (openimp #1407): the T41
# WDR fusion against frozen vendor results (t41_wdr_fusion_1407/expected.txt, tools/gen_t41_wdr_fusion_1407.py).
# --mutate: six source mutants of the header must each fail.
set -e
H=$(cd "$(dirname "$0")" && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -o "$T/host" "$H/t41_wdr_fusion_1407/host.c"
"$T/host" "$H/t41_wdr_fusion_1407/expected.txt"
[ "${1:-}" = --mutate ] || exit 0
mkdir -p "$T/m/tests/x" "$T/m/driver/t41"
cp "$H/t41_wdr_fusion_1407/host.c" "$T/m/tests/x/host.c"
n=0
while IFS='|' read -r name expr; do
	[ -n "$name" ] || continue
	sed "$expr" "$H/../driver/t41/tx_isp_t41_wdr_fusion.h" > "$T/m/driver/t41/tx_isp_t41_wdr_fusion.h"
	if cmp -s "$T/m/driver/t41/tx_isp_t41_wdr_fusion.h" "$H/../driver/t41/tx_isp_t41_wdr_fusion.h"; then
		echo "t41_wdr_fusion_1407: mutant $name did not apply"; exit 1
	fi
	$CC -O1 -w -o "$T/mut" "$T/m/tests/x/host.c"
	if "$T/mut" "$H/t41_wdr_fusion_1407/expected.txt" > /dev/null; then
		echo "t41_wdr_fusion_1407: mutant $name survived"; exit 1
	fi
	n=$((n + 1))
done <<'M'
thr_step|s/< 51 ? (u16)(thr - prev) : 50/< 52 ? (u16)(thr - prev) : 51/
lim_shift|s/lim = (gain \* ext\[4\] + 0x80) >> 8/lim = (gain * ext[4] + 0x80) >> 7/
off_a_x0|s/tisp_wdr_interplate(t41_wdrf_r16(par, 0x686), t41_wdrf_r16(par, 0x688)/tisp_wdr_interplate(t41_wdrf_r16(par, 0x684), t41_wdrf_r16(par, 0x688)/
seg_shift|s/(u - k\[1\]) \& 0xffff, 6)/(u - k[1]) \& 0xffff, 7)/
lum_round|s/(uint32_t)w\[2\] \* lum\[2\] + 5) \/ 10/(uint32_t)w[2] * lum[2] + 4) \/ 10/
interp_half|s/+ (uint32_t)(span >> 1)) \/ span + (int)y0/) \/ span + (int)y0/
M
echo "t41_wdr_fusion_1407: $n mutants killed"
