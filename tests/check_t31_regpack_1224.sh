#!/bin/sh
# check_t31_regpack_1224.sh [--mutate] [driver/t31]   (Lu-Fi/openimp review round 2026-12-24)
# Register packers of driver/t31/tx_isp_tuning.c whose operands were swapped against the stock tx-isp-t31.ko
# (md5 86b9235f; objdump addresses).  Each function is cut out of the source (t31_binoracle/extract.py), built
# for the host with stub operands and its system_reg_write list is compared with the stock packing:
#  #2021 tiziano_ccm_lut_parameter 0x26f00-0x26f10: 0x5020 = dp[4] << 16 | dp[3]  (s0 = tiziano_ccm_dp_cfg)
#  #2025 tisp_dmsc_d_ud_ns_par_cfg 0x2523c: 0x49a0 = d_ud_ns_opt[0] << 16 | d_ns_thres, 0x49a4 = opt[1] << 16 | ud_ns_thres
#        tisp_dmsc_deir_par_cfg 0x24fcc: 0x4944 = deir_oe_en[0] << 8 | deir_oe_en[1]
#        tisp_dmsc_sp_alias_par_cfg 0x24d5c: 0x4874 = sp_alias_thres << 16 | sp_alias_par[0]
#  #2027 tisp_mdns_top_func_cfg 0x32bd4: 0x7814 bits [3:0] = mdns_y_con_thres_intp (not mdns_ass_enable_array, which no
#        stock register writer names: with T31_OEM_KO the relocation list of the function is read, t31_ko_relocs.py)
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
/0x49a0,/,/0x49a4,/s/dmsc_param_word(0xa1, 0) << 16/dmsc_param_word(0xa1, 1) << 16/
/0x49a4,/,/dmsc_sp_ud_ns_thres_val/s/dmsc_param_word(0xa1, 1) << 16/dmsc_param_word(0xa1, 0) << 16/
s/(dmsc_param_word(0x9b, 0) << 8) |/(dmsc_param_word(0x9b, 1) << 8) |/
/0x4874,/,/);/s/dmsc_param_word(0x8f, 0));/dmsc_param_word(0x8f, 1));/
s/top1 = tx_isp_t31_mdns_top1(mdns_y_con_thres_intp,/top1 = tx_isp_t31_mdns_top1(mdns_ass_enable_array,/
M
	echo "$n: $k mutants caught"; exit 0
fi
w=$(mktemp -d) || exit 2
trap 'rm -rf "$w"' EXIT
python3 "$here/t31_binoracle/extract.py" "$t" "$w/fn.h" tiziano_ccm_lut_parameter tisp_dmsc_d_ud_ns_par_cfg tisp_dmsc_deir_par_cfg \
	tisp_dmsc_sp_alias_par_cfg > /dev/null ||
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
static u32 dmsc_sp_d_ns_thres_val, dmsc_sp_ud_ns_thres_val, dmsc_sp_alias_thres_val;
static u32 dmsc_deir_fusion_thres_val, dmsc_deir_fusion_stren_val;
/* word W of DMSC parameter ID: a value that names both */
static u32 dmsc_param_word(int id, unsigned int w) { return ((u32)(id & 0xf) << 4) | (w + 1); }
static u32 dmsc_pack16(u32 hi, u32 lo) { return (hi << 16) | lo; }
#include "fn.h"
int main(void)
{
	int32_t ccm[9] = { 1, 2, 3, 4, 5, 6, 7, 8, 9 };

	/* #2021: dp = { cfg, [1], [2], [3], [4] } = tiziano_ccm_dp_cfg, data_aa470, data_aa474, data_aa47c, data_aa478 */
	ccm_real = 1; tiziano_ccm_dp_cfg = 3; data_aa470 = 8; data_aa474 = 0x50; data_aa47c = 0x123; data_aa478 = 0x456;
	nwr = 0; tiziano_ccm_lut_parameter(ccm);
	EXPECT(0x5018, (8u << 16) | (3u << 12) | 0x50, "#2021 ccm dp 0x5018");
	EXPECT(0x5020, (0x456u << 16) | 0x123, "#2021 ccm dp 0x5020 = dp[4] << 16 | dp[3]");
	/* #2025 */
	dmsc_sp_d_ns_thres_val = 0x333; dmsc_sp_ud_ns_thres_val = 0x444; dmsc_sp_alias_thres_val = 0x55;
	nwr = 0; tisp_dmsc_d_ud_ns_par_cfg(); tisp_dmsc_deir_par_cfg(); tisp_dmsc_sp_alias_par_cfg();
	EXPECT(0x49a0, (dmsc_param_word(0xa1, 0) << 16) | 0x333, "#2025 0x49a0 = d_ud_ns_opt[0] << 16 | d_ns_thres");
	EXPECT(0x49a4, (dmsc_param_word(0xa1, 1) << 16) | 0x444, "#2025 0x49a4 = d_ud_ns_opt[1] << 16 | ud_ns_thres");
	EXPECT(0x4944, (dmsc_param_word(0x9b, 0) << 8) | dmsc_param_word(0x9b, 1), "#2025 0x4944 = deir_oe_en[0] << 8 | [1]");
	EXPECT(0x4874, (0x55u << 16) | dmsc_param_word(0x8f, 0), "#2025 0x4874 = alias_thres << 16 | sp_alias_par[0]");
	return fails != 0;
}
T
$CC -Wall -Wno-unused-function -Wno-unused-variable -o "$w/t" "$w/t.c" 2> "$w/cc.log" || { echo "$n: host build failed"; head -5 "$w/cc.log"; exit 1; }
"$w/t" || { echo "$n: FAIL"; exit 1; }
# #2027: the call site (the packer tx_isp_t31_mdns_top1 itself is covered by tx_isp_t31_mdns_test)
f=$(awk '$0 == "static int tisp_mdns_top_func_cfg(int enable)" {on=1} on{print} on&&/^}/{exit}' "$t")
echo "$f" | grep -q 'top1 = tx_isp_t31_mdns_top1(mdns_y_con_thres_intp,$' && ! echo "$f" | grep -q 'mdns_ass_enable_array' ||
	{ echo "$n: FAIL #2027: 0x7814 bits [3:0] must come from mdns_y_con_thres_intp"; exit 1; }
grep -q '^	return y_con_thres |$' "$d/tx_isp_t31_mdns.c" || { echo "$n: FAIL #2027: tx_isp_t31_mdns_top1 does not put its first operand at bit 0"; exit 1; }
ko=
if [ -n "$T31_OEM_KO" ] && [ -s "$T31_OEM_KO" ]; then
	r=$(python3 "$here/t31_ko_relocs.py" "$T31_OEM_KO" tisp_mdns_top_func_cfg | tr '\n' ' ')
	case "$r" in *"mdns_ref_wei_byps_array mdns_y_con_thres_intp mdns_sta_group_num_array"*) ;;
	*) echo "$n: FAIL #2027: stock tisp_mdns_top_func_cfg does not read mdns_y_con_thres_intp for 0x7814: $r"; exit 1;; esac
	case "$r" in *mdns_ass_enable_array*) echo "$n: FAIL #2027: stock tisp_mdns_top_func_cfg names mdns_ass_enable_array"; exit 1;; esac
	ko=" (stock relocations read from the ko)"
fi
echo "$n: OK$ko"
