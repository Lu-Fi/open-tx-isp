#!/bin/sh
# openimp #1808: t32_csc_ctx_1808.c must pass unmodified and fail for every mutant (-DMUT=1..3).
H=$(cd "$(dirname "$0")" && pwd)
W=$(mktemp -d) || exit 1
trap 'rm -rf -- "$W"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Werror -DMUT=0 -o "$W/t" "$H/t32_csc_ctx_1808.c" || { echo "t32_csc_ctx_1808: FAIL build"; exit 1; }
"$W/t" || exit 1
for m in 1 2 3; do
	$CC -O1 -Wall -Werror -DMUT=$m -o "$W/m" "$H/t32_csc_ctx_1808.c" || { echo "t32_csc_ctx_1808: FAIL mutant $m build"; exit 1; }
	if "$W/m" > /dev/null; then echo "t32_csc_ctx_1808: mutant $m NOT detected"; exit 1; fi
done
echo "t32_csc_ctx_1808: 3 mutants detected, PASS"
