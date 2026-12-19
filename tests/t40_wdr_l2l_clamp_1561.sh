#!/bin/sh
# t40_wdr_l2l_clamp_1561.sh [--mutate]: host guard for the beyond-vendor clamp of p[0x310c] 70..127 -> 15 in
# driver/t40/tx_isp_t40_wdr_fusion.h (openimp #1561, user OK 2026-12-19).  --mutate: the clamp removed / moved must fail.
set -e
H=$(cd "$(dirname "$0")" && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
awk '/^static struct t40_wdr_log_tables \{/ {f=1} f {print} f && /^#define label_line2log/ {f=0}' \
	"$H/../driver/t40/tx_isp_t40_recovered.c" > "$T/t40_wdr_tables.h"
$CC -O1 -w -I"$T" -o "$T/c" "$H/t40_wdr_l2l_clamp_1561/clamp.c"
"$T/c" "$H/t40_wdr_fusion_1550/expected.txt"
[ "${1:-}" = --mutate ] || exit 0
mkdir -p "$T/m/tests/t40_wdr_l2l_clamp_1561" "$T/m/tests/t40_wdr_fusion_1550" "$T/m/driver/t40"
cp "$H/t40_wdr_l2l_clamp_1561/clamp.c" "$T/m/tests/t40_wdr_l2l_clamp_1561/"
cp "$H/t40_wdr_fusion_1550/host.c" "$T/m/tests/t40_wdr_fusion_1550/"
n=0
while IFS='|' read -r name expr; do
	[ -n "$name" ] || continue
	sed "$expr" "$H/../driver/t40/tx_isp_t40_wdr_fusion.h" > "$T/m/driver/t40/tx_isp_t40_wdr_fusion.h"
	cmp -s "$T/m/driver/t40/tx_isp_t40_wdr_fusion.h" "$H/../driver/t40/tx_isp_t40_wdr_fusion.h" && { echo "t40_wdr_l2l_clamp_1561: mutant $name did not apply"; exit 1; }
	$CC -O1 -w -I"$T" -o "$T/mut" "$T/m/tests/t40_wdr_l2l_clamp_1561/clamp.c"
	if "$T/mut" "$H/t40_wdr_fusion_1550/expected.txt" > /dev/null 2>&1; then echo "t40_wdr_l2l_clamp_1561: mutant $name survived"; exit 1; fi
	n=$((n + 1))
done <<'M'
no_clamp|s/return v > 69 ? 15 : v;/return v;/
clamp_14|s/return v > 69 ? 15 : v;/return v > 69 ? 14 : v;/
clamp_low|s/return v > 69 ? 15 : v;/return v > 15 ? 15 : v;/
M
echo "t40_wdr_l2l_clamp_1561: $n mutants killed"
