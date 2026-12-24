#!/bin/sh
# check_t31_regpack_1224.sh [--mutate] [driver/t31]   (Lu-Fi/openimp review round 2026-12-24)
# Register packers of driver/t31/tx_isp_tuning.c whose operands were swapped against the stock tx-isp-t31.ko
# (md5 86b9235f; objdump addresses).  Each function is cut out of the source (t31_binoracle/extract.py), built
# for the host with stub operands and its system_reg_write list is compared with the stock packing:
#  #2021 tiziano_ccm_lut_parameter 0x26f00-0x26f10: 0x5020 = dp[4] << 16 | dp[3]  (s0 = tiziano_ccm_dp_cfg)
# --mutate: the old forms must fail.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}
here=$(cd "$(dirname "$0")" && pwd)
n=check_t31_regpack_1224
t=$d/tx_isp_tuning.c
[ -f "$t" ] || { echo "usage: $0 [--mutate] [driver/t31]" >&2; exit 2; }
CC=${HOSTCC:-cc}
if [ $mut = 1 ]; then
	k=0
	while IFS= read -r m; do
		[ -n "$m" ] || continue
		w=$(mktemp -d)
		sed "$m" "$t" > "$w/tx_isp_tuning.c"; cp "$d"/tx_isp_t31_mdns.[ch] "$w/" 2>/dev/null
		cmp -s "$t" "$w/tx_isp_tuning.c" && { echo "$n: mutation did not apply: $m"; rm -rf "$w"; exit 1; }
		if sh "$0" "$w" >/dev/null 2>&1; then echo "$n: mutant not caught: $m"; rm -rf "$w"; exit 1; fi
		rm -rf "$w"; k=$((k + 1))
	done <<'M'
s/system_reg_write(0x5020, (data_aa478 << 16) | data_aa47c);/system_reg_write(0x5020, (data_aa47c << 16) | data_aa478);/
M
	echo "$n: $k mutants caught"; exit 0
fi
w=$(mktemp -d) || exit 2
trap 'rm -rf "$w"' EXIT
python3 "$here/t31_binoracle/extract.py" "$t" "$w/fn.h" tiziano_ccm_lut_parameter > /dev/null ||
	{ echo "$n: a function was not found in $t"; exit 1; }
cat > "$w/t.c" <<'T'
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stddef.h>
typedef uint32_t u32;
typedef uint8_t u8;
#define pr_debug(...) ((void)0)
static struct { u32 reg, val; } wr[256];
static int nwr, fails;
static int system_reg_write(u32 reg, u32 val) { wr[nwr].reg = reg; wr[nwr].val = val; nwr++; return 0; }
static u32 reg_last(u32 reg) { int i; u32 v = 0xdeadbeef; for (i = 0; i < nwr; i++) if (wr[i].reg == reg) v = wr[i].val; return v; }
#define EXPECT(reg, want, what) do { u32 g_ = reg_last(reg), w_ = (want); if (g_ != w_) { \
	printf("  FAIL %s: reg 0x%x = 0x%08x, stock 0x%08x\n", what, (unsigned)(reg), g_, w_); fails++; } } while (0)
/* operands */
static u32 ccm_real, data_aa470, tiziano_ccm_dp_cfg, data_aa474, data_aa47c, data_aa478;
#include "fn.h"
int main(void)
{
	int32_t ccm[9] = { 1, 2, 3, 4, 5, 6, 7, 8, 9 };

	/* #2021: dp = { cfg, [1], [2], [3], [4] } = tiziano_ccm_dp_cfg, data_aa470, data_aa474, data_aa47c, data_aa478 */
	ccm_real = 1; tiziano_ccm_dp_cfg = 3; data_aa470 = 8; data_aa474 = 0x50; data_aa47c = 0x123; data_aa478 = 0x456;
	nwr = 0; tiziano_ccm_lut_parameter(ccm);
	EXPECT(0x5018, (8u << 16) | (3u << 12) | 0x50, "#2021 ccm dp 0x5018");
	EXPECT(0x5020, (0x456u << 16) | 0x123, "#2021 ccm dp 0x5020 = dp[4] << 16 | dp[3]");
	return fails != 0;
}
T
$CC -Wall -Wno-unused-function -Wno-unused-variable -o "$w/t" "$w/t.c" 2> "$w/cc.log" || { echo "$n: host build failed"; head -5 "$w/cc.log"; exit 1; }
"$w/t" || { echo "$n: FAIL"; exit 1; }
echo "$n: OK"
