#!/bin/sh
# check_t31_wdr_mask_2015.sh [--mutate] [driver/t31]   (openimp #2015)
# WDR keep mask of the TOP bypass register 0xc.  Stock tx-isp-t31.ko (md5 86b9235f): tisp_init 0x16434 and tisp_s_wdr_en
# 0x64908 build 0xa1ffdf76 (blocks 7 and 13 forced on), tisp_day_or_night_s_ctrl 0x62460 and tisp_cust_mode_s_ctrl
# 0x627c4 build 0xa1fffff6.  tisp_compute_top_bypass_from_params is cut out of the source and run on the host with
# flags[7] = flags[13] = 1; the four callers must pass the mask of their stock function.  With T31_OEM_KO the four
# constants are read from the module (t31_ko_lui_ori.py).  Also: tiziano_rdns_init binds the list of the current mode
# (stock 0x595fc).  --mutate: the old forms must fail.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}
here=$(cd "$(dirname "$0")" && pwd)
n=check_t31_wdr_mask_2015
t=$d/tx_isp_tuning.c
[ -f "$t" ] || { echo "usage: $0 [--mutate] [driver/t31]" >&2; exit 2; }
CC=${HOSTCC:-cc}
if [ $mut = 1 ]; then
	k=0
	while IFS= read -r m; do
		[ -n "$m" ] || continue
		w=$(mktemp -d)
		sed "$m" "$t" > "$w/tx_isp_tuning.c"
		cmp -s "$t" "$w/tx_isp_tuning.c" && { echo "$n: mutation did not apply: $m"; rm -rf "$w"; exit 1; }
		if sh "$0" "$w" >/dev/null 2>&1; then echo "$n: mutant not caught: $m"; rm -rf "$w"; exit 1; fi
		rm -rf "$w"; k=$((k + 1))
	done <<'M'
s/^#define TISP_TOP_WDR_AND_INIT	0xa1ffdf76/#define TISP_TOP_WDR_AND_INIT	0xa1fffff6/
s/^#define TISP_TOP_WDR_AND_DN	0xa1fffff6/#define TISP_TOP_WDR_AND_DN	0xa1ffdf76/
s/tisp_compute_top_bypass_from_params(wdr_enable, TISP_TOP_WDR_AND_INIT);/tisp_compute_top_bypass_from_params(wdr_enable, TISP_TOP_WDR_AND_DN);/
s/reg_0c = (reg_0c \& TISP_TOP_WDR_AND_INIT) | 0x880002;/reg_0c = (reg_0c \& TISP_TOP_WDR_AND_DN) | 0x880002;/
s/bypass_val = (bypass_val \& wdr_and) | 0x00880002;/bypass_val = (bypass_val \& 0xa1fffff6) | 0x00880002;/
s/    rdns_text_base_thres_array_now = rdns_wdr_en ?/    rdns_text_base_thres_array_now = 0 ?/
M
	echo "$n: $k mutants caught"; exit 0
fi
w=$(mktemp -d) || exit 2
trap 'rm -rf "$w"' EXIT
python3 "$here/t31_binoracle/extract.py" "$t" "$w/fn.h" tisp_compute_top_bypass_from_params > /dev/null ||
	{ echo "$n: tisp_compute_top_bypass_from_params was not found in $t"; exit 1; }
grep -E '^#define TISP_TOP_WDR_AND_(INIT|DN)	' "$t" > "$w/def.h"
[ "$(wc -l < "$w/def.h")" = 2 ] || { echo "$n: FAIL the two mask defines are missing"; exit 1; }
cat > "$w/t.c" <<'T'
#include <stdio.h>
#include <stdint.h>
typedef uint32_t u32;
typedef uint8_t u8;
#define pr_info(...) ((void)0)
static u32 flags[32];
static void *tparams_active = flags, *tparams_day;
static u32 isp_bypass_override;
static int isp_bypass_all;
static u32 tisp_apply_debug_top_bypass_overrides(u32 v, const char *r) { (void)r; return v; }
#include "def.h"
#include "fn.h"
int main(void)
{
	int i, fails = 0;
	u32 loop = 0x8077efff, v;

	flags[7] = 1; flags[13] = 1; flags[2] = 1;
	for (i = 0; i < 32; i++)
		loop = (loop & ~(1u << i)) + (flags[i] << i);
#define EXPECT(got, want, what) do { v = (got); if (v != (want)) { \
	printf("  FAIL %s: 0x%08x, stock 0x%08x\n", what, v, (u32)(want)); fails++; } } while (0)
	EXPECT(tisp_compute_top_bypass_from_params(1, TISP_TOP_WDR_AND_INIT), (loop & 0xa1ffdf76) | 0x880002, "init / s_wdr_en WDR");
	EXPECT(tisp_compute_top_bypass_from_params(1, TISP_TOP_WDR_AND_DN), (loop & 0xa1fffff6) | 0x880002, "day/night WDR");
	EXPECT(tisp_compute_top_bypass_from_params(0, TISP_TOP_WDR_AND_INIT), (loop & 0xb577fffd) | 0x34000009, "linear");
	EXPECT(tisp_compute_top_bypass_from_params(1, TISP_TOP_WDR_AND_INIT) & 0x2080, 0, "blocks 7 and 13 on at WDR init");
	EXPECT(tisp_compute_top_bypass_from_params(1, TISP_TOP_WDR_AND_DN) & 0x2080, 0x2080, "blocks 7 and 13 from the bank at day/night");
	return fails != 0;
}
T
$CC -Wall -Wno-unused-function -Wno-unused-variable -o "$w/t" "$w/t.c" 2> "$w/cc.log" || { echo "$n: host build failed"; head -5 "$w/cc.log"; exit 1; }
"$w/t" || { echo "$n: FAIL"; exit 1; }
# callers: each passes the mask of its stock function
fn() { awk -v s="$1" '$0 == s {on=1} on{print} on&&/^}/{exit}' "$t"; }
[ "$(grep -c 'tisp_compute_top_bypass_from_params(' "$t")" = 5 ] || { echo "$n: FAIL expected the definition, one comment and three callers"; exit 1; }
fn 'int tisp_init(void *sensor_info_arg, char *param_name)' | grep -q 'tisp_compute_top_bypass_from_params(wdr_enable, TISP_TOP_WDR_AND_INIT);' ||
	{ echo "$n: FAIL tisp_init must use TISP_TOP_WDR_AND_INIT"; exit 1; }
[ "$(grep -c 'tisp_compute_top_bypass_from_params(tisp_si_wdr_cache(&sensor_info) == 1, TISP_TOP_WDR_AND_DN);' "$t")" = 2 ] ||
	{ echo "$n: FAIL the day/night and custom-mode paths must use TISP_TOP_WDR_AND_DN"; exit 1; }
fn 'int tisp_s_wdr_en(int enable)' | grep -q 'reg_0c = (reg_0c & TISP_TOP_WDR_AND_INIT) | 0x880002;' ||
	{ echo "$n: FAIL tisp_s_wdr_en must use TISP_TOP_WDR_AND_INIT"; exit 1; }
fn 'int tiziano_rdns_init(void)' | grep -q '^    rdns_text_base_thres_array_now = rdns_wdr_en ?$' ||
	{ echo "$n: FAIL tiziano_rdns_init must bind the list of the current mode"; exit 1; }
ko=
if [ -n "$T31_OEM_KO" ] && [ -s "$T31_OEM_KO" ]; then
	r=$(python3 "$here/t31_ko_lui_ori.py" "$T31_OEM_KO" a1ff tisp_init tisp_s_wdr_en tisp_day_or_night_s_ctrl tisp_cust_mode_s_ctrl | tr '\n' ' ')
	[ "$r" = "tisp_init a1ffdf76 tisp_s_wdr_en a1ffdf76 tisp_day_or_night_s_ctrl a1fffff6 tisp_cust_mode_s_ctrl a1fffff6 " ] ||
		{ echo "$n: FAIL stock masks differ: $r"; exit 1; }
	ko=" (stock masks read from the ko)"
fi
echo "$n: OK$ko"
