#!/bin/sh
# check_t31_bcsh_attr_2024.sh [--mutate] [driver/t31]   (Lu-Fi/openimp#2024)
# tisp_bcsh_set_attr (SetCCMAttr while BCSH carries the colour matrix), stock 0x2b95c:
#  mode 1 (byte 0): the user matrix (attribute bytes 4..39) becomes all six BCSH matrices; byte 1 == 0 clears word 0
#  of tisp_BCSH_au32Sthres / _wdr (only word 0);
#  any other mode: the six matrices and the two Sthres lists are read again from the bank (8 memcpy), nothing else.
# Ours copied the identity matrix, cleared all three Sthres words and ran the whole params refresh.
# Host run of the source functions (cut out with t31_binoracle/extract.py) against these rules; with T31_OEM_KO the
# eight stock bank offsets are read from the ko (t31_ko_memcpy_list.py) and compared with the BCSH_TPARAMS_* defines.
# --mutate: mutants must fail.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}
here=$(cd "$(dirname "$0")" && pwd)
n=check_t31_bcsh_attr_2024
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
s/memcpy(bcsh_CCM_t_wdr, bcsh_attr_blob + 4, sizeof(bcsh_CCM_t_wdr));/memcpy(bcsh_CCM_t_wdr, bcsh_attr_blob + 8, sizeof(bcsh_CCM_t_wdr));/
s/memcpy(bcsh_CCM_a,     bcsh_attr_blob + 4, sizeof(bcsh_CCM_a));//
s/            bcsh_Sthres\[0\] = 0;/            memset(bcsh_Sthres, 0, sizeof(bcsh_Sthres));/
s/            bcsh_Sthres_wdr\[0\] = 0;//
s/        tiziano_bcsh_attr_bank_reload();/        tiziano_bcsh_params_refresh();/
s/    memcpy(bcsh_Sthres,     p + BCSH_TPARAMS_STHRES_OFF,     0x0c);//
s/^#define BCSH_TPARAMS_CCM_A_WDR_OFF      0x12494/#define BCSH_TPARAMS_CCM_A_WDR_OFF      0x12470/
M
	echo "$n: $k mutants caught"; exit 0
fi
w=$(mktemp -d) || exit 2
trap 'rm -rf "$w"' EXIT
python3 "$here/t31_binoracle/extract.py" "$t" "$w/fn.h" tiziano_bcsh_attr_bank_reload tisp_bcsh_set_attr > /dev/null ||
	{ echo "$n: a function was not found in $t"; exit 1; }
grep -E '^#define BCSH_TPARAMS_(CCM_[DTA](_WDR)?|STHRES(_WDR)?)_OFF ' "$t" > "$w/off.h"
[ "$(wc -l < "$w/off.h")" = 8 ] || { echo "$n: the eight BCSH_TPARAMS_* bank offsets were not found"; exit 1; }
ko=
if [ -n "$T31_OEM_KO" ] && [ -s "$T31_OEM_KO" ]; then
	python3 "$here/t31_ko_memcpy_list.py" "$T31_OEM_KO" tisp_bcsh_set_attr > "$w/ko.txt" || exit 1
	for kv in "CCMMatrix_d CCM_D" "CCMMatrix_t CCM_T" "CCMMatrix_a CCM_A" "Sthres STHRES" "CCMMatrix_d_wdr CCM_D_WDR" \
		"CCMMatrix_t_wdr CCM_T_WDR" "CCMMatrix_a_wdr CCM_A_WDR" "Sthres_wdr STHRES_WDR"; do
		set -- $kv
		vo=$(awk -v s="tisp_BCSH_au32$1" '$1 == s { print $2 }' "$w/ko.txt")
		oo=$(awk -v s="BCSH_TPARAMS_$2_OFF" '$2 == s { print $3 }' "$w/off.h")
		[ -n "$vo" ] && [ $((0x$vo - 0x111c0)) = $((oo)) ] ||
			{ echo "$n: FAIL bank offset of $2: ours $oo, stock tparams + 0x$vo - 0x111c0"; exit 1; }
	done
	[ "$(wc -l < "$w/ko.txt")" = 8 ] || { echo "$n: FAIL stock tisp_bcsh_set_attr makes $(wc -l < "$w/ko.txt") bank copies, 8 expected"; exit 1; }
	ko=" (stock bank offsets read from the ko)"
fi
cat > "$w/t.c" <<'T'
#include <stdio.h>
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;
#include "off.h"
static uint8_t bank[0x13000];
static const uint8_t *tparams_active = bank, *tparams_day;
static int tuning_bin_loaded = 1, BCSH_real, refreshes, updates;
static struct { void *tuning_data; } isp, *ourISPdev = &isp;
static int8_t bcsh_ctrl; static uint8_t bcsh_ctrl_aux, bcsh_attr_blob[0x28];
static uint32_t bcsh_CCM_d[9], bcsh_CCM_t[9], bcsh_CCM_a[9], bcsh_CCM_d_wdr[9], bcsh_CCM_t_wdr[9], bcsh_CCM_a_wdr[9];
static uint32_t bcsh_Sthres[3], bcsh_Sthres_wdr[3], other_list[4];
static void tiziano_bcsh_params_refresh(void) { refreshes++; memset(other_list, 0, sizeof(other_list)); }
static int tiziano_bcsh_update(void *p) { (void)p; updates++; return 0; }
#include "fn.h"
static int fails;
#define EXPECT(c, msg) do { if (!(c)) { printf("  FAIL %s (line %d)\n", msg, __LINE__); fails++; } } while (0)
static uint32_t *mat[6] = { bcsh_CCM_d, bcsh_CCM_t, bcsh_CCM_a, bcsh_CCM_d_wdr, bcsh_CCM_t_wdr, bcsh_CCM_a_wdr };
static const unsigned moff[6] = { BCSH_TPARAMS_CCM_D_OFF, BCSH_TPARAMS_CCM_T_OFF, BCSH_TPARAMS_CCM_A_OFF,
	BCSH_TPARAMS_CCM_D_WDR_OFF, BCSH_TPARAMS_CCM_T_WDR_OFF, BCSH_TPARAMS_CCM_A_WDR_OFF };
static void fill(void)
{
	int i, k;
	for (i = 0; i < 6; i++) for (k = 0; k < 9; k++) mat[i][k] = 0xaaaa0000 + i * 16 + k;
	for (k = 0; k < 3; k++) { bcsh_Sthres[k] = 0x70 + k; bcsh_Sthres_wdr[k] = 0x80 + k; }
	for (k = 0; k < 4; k++) other_list[k] = 0x55;
}
int main(void)
{
	uint32_t attr[10];
	int i, k;

	for (i = 0; i < (int)sizeof(bank); i++) bank[i] = (uint8_t)(i * 7 + (i >> 8));
	/* stock bank offsets (tisp_bcsh_set_attr memcpy sources, tparams offset - 0x111c0) */
	EXPECT(BCSH_TPARAMS_CCM_D_OFF == 0x12220 && BCSH_TPARAMS_CCM_T_OFF == 0x12244 && BCSH_TPARAMS_CCM_A_OFF == 0x12268 &&
	       BCSH_TPARAMS_STHRES_OFF == 0x122b0 && BCSH_TPARAMS_CCM_D_WDR_OFF == 0x1244c && BCSH_TPARAMS_CCM_T_WDR_OFF == 0x12470 &&
	       BCSH_TPARAMS_CCM_A_WDR_OFF == 0x12494 && BCSH_TPARAMS_STHRES_WDR_OFF == 0x124dc, "stock bank offsets");
	for (k = 0; k < 9; k++) attr[1 + k] = 0x1000 + k;
	/* mode 1, byte 1 == 0 */
	attr[0] = 1; fill(); tisp_bcsh_set_attr(attr);
	for (i = 0; i < 6; i++) EXPECT(!memcmp(mat[i], attr + 1, 36), "mode 1: user matrix in all six matrices");
	EXPECT(bcsh_Sthres[0] == 0 && bcsh_Sthres[1] == 0x71 && bcsh_Sthres[2] == 0x72, "mode 1, byte 1 == 0: only Sthres word 0 cleared");
	EXPECT(bcsh_Sthres_wdr[0] == 0 && bcsh_Sthres_wdr[1] == 0x81 && bcsh_Sthres_wdr[2] == 0x82, "mode 1, byte 1 == 0: only Sthres_wdr word 0 cleared");
	EXPECT(refreshes == 0 && other_list[0] == 0x55, "mode 1: no params refresh");
	/* mode 1, byte 1 == 1: thresholds kept */
	attr[0] = 0x101; fill(); tisp_bcsh_set_attr(attr);
	EXPECT(bcsh_Sthres[0] == 0x70 && bcsh_Sthres_wdr[0] == 0x80, "mode 1, byte 1 != 0: Sthres kept");
	EXPECT(!memcmp(bcsh_CCM_a_wdr, attr + 1, 36), "mode 1, byte 1 != 0: user matrix");
	/* mode 0: the eight lists from the bank, nothing else */
	attr[0] = 0; fill(); tisp_bcsh_set_attr(attr);
	for (i = 0; i < 6; i++) EXPECT(!memcmp(mat[i], bank + moff[i], 36), "mode 0: matrix from its bank offset");
	EXPECT(!memcmp(bcsh_Sthres, bank + BCSH_TPARAMS_STHRES_OFF, 12), "mode 0: Sthres from the bank");
	EXPECT(!memcmp(bcsh_Sthres_wdr, bank + BCSH_TPARAMS_STHRES_WDR_OFF, 12), "mode 0: Sthres_wdr from the bank");
	EXPECT(refreshes == 0 && other_list[0] == 0x55, "mode 0: the other BCSH lists are not reloaded");
	EXPECT(BCSH_real == 1 && updates == 3, "forced update after every call");
	return fails != 0;
}
T
$CC -Wall -Wno-unused-function -Wno-unused-variable -o "$w/t" "$w/t.c" 2> "$w/cc.log" || { echo "$n: host build failed"; head -5 "$w/cc.log"; exit 1; }
"$w/t" || { echo "$n: FAIL"; exit 1; }
echo "$n: OK$ko"
