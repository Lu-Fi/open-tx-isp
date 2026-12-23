#!/bin/sh
# check_t41_fixmul_1721.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #1721)
# T41 fix_point_mult2_32 / fix_point_mult3_32 (driver/t41/tx_isp_t41_math.c) against the stock tx-isp-t41.ko
# (T41_OEM_KO, md5 10534b89: 0x17d84 / 0x17dc8) in tools/ko_emu/oracle_t41_fix_point_mult2_1721.py:
# stock mask ~0 >> (-p & 31) (4ab at p = 0), 32-bit low product before the shift, p mod 32, no range test.
# With T41_NOINL_O set the mipsel object is compared as well.
# --mutate: four reverted forms (mask 0 at p = 0, 64-bit low product, range test, exact mult3) must deviate.
# No T41_OEM_KO: SKIP (exit 0).
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd)
d=${1:-$H/../driver/t41}; f=$d/tx_isp_t41_math.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
[ -n "$T41_OEM_KO" ] && [ -f "$T41_OEM_KO" ] || { echo "check_t41_fixmul_1721: SKIP (T41_OEM_KO not set)"; exit 0; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
M=
if [ $mut = 1 ]; then
	# mutant sources sit next to the real one so the shared header path still resolves
	mkdir -p "$W/driver/t41" "$W/driver/include/tx_isp"; cp "$H/../driver/include/tx_isp/tx_isp_math.h" "$W/driver/include/tx_isp/"
	n=0
	for e in 's/0xffffffffU >> ((0U - p) \& 31U);/sh ? (1U << sh) - 1U : 0;/' \
		's/((al \* bl) >> sh)/(u32)(((u64)al * bl) >> sh)/' \
		's/u32 sh = p \& 31U;/u32 sh = p \& 31U; if (p > 31U) return 0;/' \
		's/fix_point_mult2_32((s32)point_pos, (s32)first, (s32)second)/(s32)tx_isp_fixmul_u32(point_pos, first, second)/'; do
		n=$((n + 1)); sed "$e" "$f" > "$W/driver/t41/m$n.c"
		cmp -s "$f" "$W/driver/t41/m$n.c" && { echo "check_t41_fixmul_1721: mutant $n did not apply"; exit 1; }
		M="$M --mutant $W/driver/t41/m$n.c"
	done
fi
O=; [ -n "$T41_NOINL_O" ] && [ -f "$T41_NOINL_O" ] && O="--obj $T41_NOINL_O"
# shellcheck disable=SC2086
python3 -I "$H/../tools/ko_emu/oracle_t41_fix_point_mult2_1721.py" "$T41_OEM_KO" "$f" $O $M || { echo "check_t41_fixmul_1721: FAIL"; exit 1; }
echo "check_t41_fixmul_1721: ok"
