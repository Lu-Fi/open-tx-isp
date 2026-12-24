#!/bin/sh
# openimp #1954: T10/T20 compact AWB CT lookup clamps the point to the RG / BG axis ends like stock
# AWB_mesh.isra.1 (sltu 0x2ba04, 0x2ba4c, 0x2ba8c, 0x2bad0); inside the axes nothing changes.  Host test on the
# real function text; --mutate removes each of the four clamps and must fail.
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=$d/../driver/t20/tx_isp_t20_firmware.c
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
awk '/^static void t20_awb_ct_update\(/{f=1} f{print} f&&/^}/{exit}' "$SRC" > "$w/fn.c"
[ -s "$w/fn.c" ] || { echo "FAIL: t20_awb_ct_update not found"; exit 1; }
run() { $CC -O1 -w -DFN_FILE="\"$1\"" -o "$w/t" "$d/t20_awb_ct_clamp_1954_host.c" && "$w/t"; }
run "$w/fn.c"
if [ "$1" = "--mutate" ]; then
	n=0
	for c in 'average_rg < rg_pos\[0\]' 'average_rg > rg_pos\[14\]' 'average_bg < bg_pos\[0\]' 'average_bg > bg_pos\[14\]'; do
		sed -e "s/if ($c)/if (0)/" "$w/fn.c" > "$w/m.c"
		cmp -s "$w/fn.c" "$w/m.c" && { echo "FAIL: mutant '$c' did not change the source"; exit 1; }
		if run "$w/m.c" > "$w/m.log" 2>&1; then echo "FAIL: mutant without '$c' passes"; exit 1; fi
		n=$((n + 1))
	done
	echo "check_t20_awb_ct_clamp_1954: $n mutants die"
fi
