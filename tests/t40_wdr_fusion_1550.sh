#!/bin/sh
# t40_wdr_fusion_1550.sh [--mutate]: host guard for driver/t40/tx_isp_t40_wdr_fusion.h (openimp #1550): the T40
# WDR fusion against frozen vendor results (t40_wdr_fusion_1550/expected.txt, tools/gen_t40_wdr_fusion_1550.py).
# The three log tables come from driver/t40/tx_isp_t40_recovered.c.  --mutate: source mutants of the header
# must each fail.
set -e
H=$(cd "$(dirname "$0")" && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
awk '/^static struct t40_wdr_log_tables \{/ {f=1} f {print} f && /^#define label_line2log/ {f=0}' \
	"$H/../driver/t40/tx_isp_t40_recovered.c" > "$T/t40_wdr_tables.h"
[ "$(grep -c '^#define \(label_line2log\|value_line2log\|value_log2line\)' "$T/t40_wdr_tables.h")" = 3 ] || { echo "t40_wdr_fusion_1550: log tables not found"; exit 1; }
$CC -O1 -Wall -Wextra -Werror -Wno-unused-function -I"$T" -o "$T/host" "$H/t40_wdr_fusion_1550/host.c"
"$T/host" "$H/t40_wdr_fusion_1550/expected.txt"
[ "${1:-}" = --mutate ] || exit 0
mkdir -p "$T/m/tests/x" "$T/m/driver/t40"
cp "$H/t40_wdr_fusion_1550/host.c" "$T/m/tests/x/host.c"
n=0
while IFS='|' read -r name expr; do
	[ -n "$name" ] || continue
	sed "$expr" "$H/../driver/t40/tx_isp_t40_wdr_fusion.h" > "$T/m/driver/t40/tx_isp_t40_wdr_fusion.h"
	if cmp -s "$T/m/driver/t40/tx_isp_t40_wdr_fusion.h" "$H/../driver/t40/tx_isp_t40_wdr_fusion.h"; then
		echo "t40_wdr_fusion_1550: mutant $name did not apply"; exit 1
	fi
	$CC -O1 -w -I"$T" -o "$T/mut" "$T/m/tests/x/host.c"
	if "$T/mut" "$H/t40_wdr_fusion_1550/expected.txt" > /dev/null; then
		echo "t40_wdr_fusion_1550: mutant $name survived"; exit 1
	fi
	n=$((n + 1))
done <<'M'
thr_step|s/diff_thr_maxvalue = 50;/diff_thr_maxvalue = 49;/
lim_shift|s/0x30dc) \* gain + 0x80) >> 8/0x30dc) * gain + 0x80) >> 7/
off_a_neg|s/(u32)(int)(s16)(0U - t40_wdrf_r16(p, 0x31e4))/t40_wdrf_r16(p, 0x31e4)/
seg_shift|s/(u - k\[1\]) \& 0xffff, 6)/(u - k[1]) \& 0xffff, 7)/
fix_y_period|s/if (frameSum_fix_y > 20)/if (frameSum_fix_y > 19)/
tone_shift|s/t40_wdrf_r16(p, 0x300c + 2 \* i) >> 4)/t40_wdrf_r16(p, 0x300c + 2 * i) >> 3)/
ramp_mask|s/c\[22\], c\[23\], 5, 0x7ffff, 3/c[22], c[23], 4, 0x7ffff, 3/
mode1_sel|s/<= exp ? 1 : 3;/<= exp ? 3 : 1;/
blk_corner|s/(col == 14 ? gcor : grow)/(col == 14 ? grow : gcor)/
M
# layout mutant (openimp #1561): value_line2log / label_line2log swapped in the table block; tuning values 16..69
# read past value_log2line into them, so the vendor .data order matters
mkdir -p "$T/lay"
awk '/^    unsigned char value_line2log\[432\];$/ {v=$0; next} /^    unsigned char label_line2log\[444\];$/ {print; print v; next} {print}' \
	"$T/t40_wdr_tables.h" > "$T/lay/t40_wdr_tables.h"
cmp -s "$T/t40_wdr_tables.h" "$T/lay/t40_wdr_tables.h" && { echo "t40_wdr_fusion_1550: layout mutant did not apply"; exit 1; }
$CC -O1 -w -I"$T/lay" -o "$T/mut" "$H/t40_wdr_fusion_1550/host.c"
if "$T/mut" "$H/t40_wdr_fusion_1550/expected.txt" > /dev/null; then
	echo "t40_wdr_fusion_1550: layout mutant survived"; exit 1
fi
n=$((n + 1))
echo "t40_wdr_fusion_1550: $n mutants killed"
