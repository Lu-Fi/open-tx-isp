#!/bin/sh
# T40 AF set-up from the tuning bank (driver/t40/tx_isp_t40_af_hw.h, openimp #1212): frozen stock results + mutants on
# the host; with T40_OEM_KO and python3 unicorn also the full Unicorn oracle (tools/ko_emu/oracle_t40_af_hw_1212.py).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=$(mktemp -d "${TMPDIR:-/tmp}/t40_af_hw.XXXXXX")
trap 'rm -rf "$OUT"' EXIT
CF="-O1 -Wall -Wextra -Werror -Wno-unused-function"
cc $CF -o "$OUT/t" "$HERE/main.c"
"$OUT/t"
# mutants of the header must change a frozen stock hash
mkdir -p "$OUT/m/driver/t40" "$OUT/m/tests/t40/af_hw_host"
cp "$HERE/main.c" "$HERE/frozen.inc" "$OUT/m/tests/t40/af_hw_host/"
n=0
for m in 's/z--;/z++;/' 's/- 14U) \/ (int32_t)cols/- 44U) \/ (int32_t)cols/' 's/i < 7U; i++/i < 6U; i++/' \
	's/(uint32_t)b\[3\] << 7/(uint32_t)b[3] << 6/' 's/? 0x122U : 0x50U/? 0x50U : 0x122U/' \
	's/	if (inter\[T40_AF_IN_API\] == 1)/	if (inter[T40_AF_IN_API] != 1)/' 's/inter\[T40_AF_IN_DN_BUSY\] \&\& !inter/inter[T40_AF_IN_DN_BUSY] || !inter/'; do
	n=$((n + 1))
	sed "$m" "$HERE/../../../driver/t40/tx_isp_t40_af_hw.h" > "$OUT/m/driver/t40/tx_isp_t40_af_hw.h"
	cmp -s "$HERE/../../../driver/t40/tx_isp_t40_af_hw.h" "$OUT/m/driver/t40/tx_isp_t40_af_hw.h" && { echo "t40_af_hw_host: mutant $n did not apply"; exit 1; }
	cc $CF -o "$OUT/m$n" "$OUT/m/tests/t40/af_hw_host/main.c"
	"$OUT/m$n" > /dev/null && { echo "t40_af_hw_host: mutant $n NOT detected"; exit 1; }
done
echo "t40_af_hw_host: $n mutants detected"
echo "t40_af_hw_host: $n/$n source mutations killed"   # the form tests/hand_oracle_allow.tsv guards are read by
if [ -r "${T40_OEM_KO:-}" ] && python3 -c 'import unicorn, elftools' 2>/dev/null; then
	python3 "$HERE/../../../tools/ko_emu/oracle_t40_af_hw_1212.py" "$T40_OEM_KO" "$OUT/t" --n "${N:-600}" | tail -1
else
	echo "t40_af_hw_host: oracle SKIP (T40_OEM_KO / python3 unicorn missing)"
fi
