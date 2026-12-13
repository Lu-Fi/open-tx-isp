#!/bin/sh
# t41_wdr_deghost_1427.sh [--mutate]: host guard for driver/t41/tx_isp_t41_wdr_deghost.h (openimp #1427): the T41
# WDR deghost (+ degweight_ev, getVar) against frozen vendor results (t41_wdr_deghost_1427/expected.txt,
# tools/gen_t41_wdr_deghost_1427.py) and the kmalloc-NULL paths (beyond vendor, user OK 2026-12-13).
# --mutate: ten source mutants (one on the kmalloc-NULL path) of the header must each fail.
set -e
H=$(cd "$(dirname "$0")" && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -o "$T/host" "$H/t41_wdr_deghost_1427/host.c"
"$T/host" "$H/t41_wdr_deghost_1427/expected.txt"
[ "${1:-}" = --mutate ] || exit 0
mkdir -p "$T/m/tests/x" "$T/m/driver/t41"
cp "$H/t41_wdr_deghost_1427/host.c" "$T/m/tests/x/host.c"
n=0
while IFS='|' read -r name expr; do
	[ -n "$name" ] || continue
	sed "$expr" "$H/../driver/t41/tx_isp_t41_wdr_deghost.h" > "$T/m/driver/t41/tx_isp_t41_wdr_deghost.h"
	if cmp -s "$T/m/driver/t41/tx_isp_t41_wdr_deghost.h" "$H/../driver/t41/tx_isp_t41_wdr_deghost.h"; then
		echo "t41_wdr_deghost_1427: mutant $name did not apply"; exit 1
	fi
	$CC -O1 -w -o "$T/mut" "$T/m/tests/x/host.c"
	if "$T/mut" "$H/t41_wdr_deghost_1427/expected.txt" > /dev/null; then
		echo "t41_wdr_deghost_1427: mutant $name survived"; exit 1
	fi
	n=$((n + 1))
done <<'M'
knot_1633|s/1599, 1633, 1727/1599, 1663, 1727/
match_tie|s/if ((int)dj <= (int)d) {/if ((int)dj < (int)d) {/
match_signed|s/if ((int)dj <= (int)d) {/if (dj <= d) {/
hist_order|s/{ 1, 4, 0, 3, 2, 5 }/{ 4, 1, 0, 3, 2, 5 }/
var_step|s/t41_wdrd_step(idx, j, 2) \* 10/t41_wdrd_step(idx, j, 1) * 10/
floor_off|s/? t41_wdrd_knot_x\[i\] : b)/? b : b)/
dw_cap|s/if (v > cap)/if (v >= cap + 1 \&\& 0)/
recip_zero|s/: 0x10000;/: 0xffff;/
strength_cap|s/s > 15 ? 15 : s/s > 14 ? 14 : s/
null_keep|s/\t\t\tgoto out;\t\/\* beyond vendor/\t\t\t;\t\/* beyond vendor/
M
echo "t41_wdr_deghost_1427: $n mutants killed"
