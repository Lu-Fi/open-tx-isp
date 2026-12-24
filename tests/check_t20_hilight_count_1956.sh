#!/bin/sh
# openimp #1956 (TV-3): T10/T20 hi-light depress s/g_ctrl refuse an AE_BALANCED_LINEAR table with fewer than
# three elements (stock 0x619c uses v[2] unchecked).  Host test on the real function text; --mutate removes the
# check in each function and must fail.  Beyond vendor (docs/BEYOND_VENDOR.md).
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=$d/../driver/t20/sdk/source/apical-isp/tx-isp-core-tuning.c
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
awk '/^static int apical_isp_hi_light_depress_[sg]_ctrl\(/{f=1} f{print} f&&/^}/{f=0}' "$SRC" > "$w/fn.c"
[ "$(grep -c '^static int apical_isp_hi_light_depress_' "$w/fn.c")" = 2 ] || { echo "FAIL: hi_light functions not found"; exit 1; }
run() { $CC -O1 -w -DFN_FILE="\"$1\"" -o "$w/t" "$d/t20_hilight_count_1956_host.c" && "$w/t"; }
run "$w/fn.c"
if [ "$1" = "--mutate" ]; then
	n=0
	for k in 1 2; do
		awk -v k=$k '/if \(rows \* cols < 3\)/{c++; if(c==k){sub(/rows \* cols < 3/,"0")}} {print}' "$w/fn.c" > "$w/m.c"
		cmp -s "$w/fn.c" "$w/m.c" && { echo "FAIL: mutant $k did not change the source"; exit 1; }
		if run "$w/m.c" > "$w/m.log" 2>&1; then echo "FAIL: mutant $k (check removed) passes"; exit 1; fi
		n=$((n + 1))
	done
	echo "check_t20_hilight_count_1956: $n mutants die"
fi
