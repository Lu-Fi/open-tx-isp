#!/bin/sh
# openimp #1956 (TV-1): T10/T20 contrast control with all ten curve nodes used and the gain above the last node
# takes the last node (stock, inlined in apical_isp_core_ops_s_ctrl 0x745c, reads curves[10] behind the array).
# Host test on the real function text; --mutate restores the stock test and must fail.  Beyond vendor.
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=$d/../driver/t20/sdk/source/apical-isp/tx-isp-core-tuning.c
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
awk '/^static (unsigned int t20_(tune_around|contrast_at_gain)|inline int apical_isp_contrast_s_control)\(/{f=1} f{print} f&&/^}/{f=0}' "$SRC" > "$w/fn.c"
[ -s "$w/fn.c" ] || { echo "FAIL: apical_isp_contrast_s_control not found"; exit 1; }
run() { $CC -O1 -w -DFN_FILE="\"$1\"" -o "$w/t" "$d/t20_contrast_last_node_1956_host.c" && "$w/t"; }
run "$w/fn.c"
if [ "$1" = "--mutate" ]; then
	sed -e 's/if (i == CONTRAST_CURVES_MAXNUM || node/if (node/' "$w/fn.c" > "$w/m.c"
	cmp -s "$w/fn.c" "$w/m.c" && { echo "FAIL: mutant did not change the source"; exit 1; }
	if run "$w/m.c" > "$w/m.log" 2>&1; then echo "FAIL: mutant with the stock test passes"; exit 1; fi
	echo "check_t20_contrast_last_node_1956: mutant dies"
fi
