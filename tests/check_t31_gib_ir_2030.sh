#!/bin/sh
# check_t31_gib_ir_2030.sh [--mutate] [driver/t31]   (Lu-Fi/openimp#2030)
# Stock tx-isp-t31.ko .data: gib_ir_mode = {1, 0}, gib_ir_value = {0x2d, 0x2d}; only tisp_gib_deir_ir_update names
# them, so the DEIR IR update runs for the whole uptime.  Ours started gib_ir_mode at {0, 0}: the update was dead.
# 1. the two initialisers in tx_isp_tuning.c equal the stock words (read from T31_OEM_KO by t31_ko_data.py when set);
# 2. host run of tisp_gib_deir_ir_update + tiziano_gib_deir_ir_interpolation (cut out of the source): which IR values
#    write the DEIR tables.  Stock interpolation (Ghidra 0x323ac): zone 0 after zone 0 and a repeated zone 2 / 4
#    write nothing; every other call writes.
# --mutate: mutants must fail.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}
here=$(cd "$(dirname "$0")" && pwd)
n=check_t31_gib_ir_2030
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
s/^static uint32_t gib_ir_mode\[2\] = {1, 0};/static uint32_t gib_ir_mode[2] = {0, 0};/
s/^static uint32_t gib_ir_value\[2\] = {0x2d, 0x2d};/static uint32_t gib_ir_value[2] = {0, 0};/
/zone 0 after zone 0 writes nothing/,/deir_flag_last = deir_flag;/s/            return 0;/            ;/
s/    if (GIB_CFG_DEIR_EN == 1 \&\& gib_ir_mode\[0\] == 1) {/    if (GIB_CFG_DEIR_EN == 1 \&\& gib_ir_mode[0] == 0) {/
s/        if (gib_ir_mode\[1\] < delta || trig_set_deir == 1) {/        if (gib_ir_mode[1] <= delta || trig_set_deir == 1) {/
M
	echo "$n: $k mutants caught"; exit 0
fi
want_mode="1 0"; want_value="2d 2d"; ko=
if [ -n "$T31_OEM_KO" ] && [ -s "$T31_OEM_KO" ]; then
	r=$(python3 "$here/t31_ko_data.py" "$T31_OEM_KO" gib_ir_mode gib_ir_value | tr '\n' ' ')
	[ "$r" = "gib_ir_mode $want_mode gib_ir_value $want_value " ] || { echo "$n: FAIL stock .data differs from the pinned words: $r"; exit 1; }
	ko=" (stock .data read from the ko)"
fi
grep -q '^static uint32_t gib_ir_mode\[2\] = {1, 0};' "$t" || { echo "$n: FAIL gib_ir_mode must start {1, 0}"; exit 1; }
grep -q '^static uint32_t gib_ir_value\[2\] = {0x2d, 0x2d};' "$t" || { echo "$n: FAIL gib_ir_value must start {0x2d, 0x2d}"; exit 1; }
w=$(mktemp -d) || exit 2
trap 'rm -rf "$w"' EXIT
python3 "$here/t31_binoracle/extract.py" "$t" "$w/fn.h" tiziano_gib_deir_ir_interpolation tisp_gib_deir_ir_update > /dev/null ||
	{ echo "$n: a function was not found in $t"; exit 1; }
grep -E '^static uint32_t gib_ir_(mode|value)\[2\] = ' "$t" > "$w/init.h"
cat > "$w/t.c" <<'T'
#include <stdio.h>
#include <stdint.h>
static uint32_t gib_ir_point[4] = { 10, 20, 30, 40 };
static uint32_t tiziano_gib_deir_r_h[33], tiziano_gib_deir_g_h[33], tiziano_gib_deir_b_h[33];
static uint32_t tiziano_gib_deir_r_m[33], tiziano_gib_deir_g_m[33], tiziano_gib_deir_b_m[33];
static uint32_t tiziano_gib_deir_r_l[33], tiziano_gib_deir_g_l[33], tiziano_gib_deir_b_l[33];
static uint32_t GIB_CFG_DEIR_EN = 1, trig_set_deir;
static int writes;
static const uint32_t *last_r;
static int tisp_gib_bypass_active(void) { return 0; }
static int tiziano_gib_deir_reg(const uint32_t *r, const uint32_t *g, const uint32_t *b) { (void)g; (void)b; last_r = r; writes++; return 0; }
static void tiziano_gib_deir_interpolate(uint32_t *out, uint32_t ir, uint32_t hi, uint32_t lo, const uint32_t *a, const uint32_t *b)
{ (void)out; (void)ir; (void)hi; (void)lo; (void)a; (void)b; }
#include "init.h"
#include "fn.h"
int main(void)
{
	/* IR value, stock: table write expected (1) or not (0).  Zones: > 40: 0, 31..40: 1, 21..30: 2, 11..20: 3, <= 10: 4.
	 * gib_ir_value[1] starts 0x2d (45), threshold gib_ir_mode[1] = 0: the update runs when the value moved. */
	static const struct { uint32_t ir; int wr; } seq[] = {
		{ 45, 0 },	/* same as the start value: no update */
		{ 50, 0 },	/* zone 0 after zone 0: nothing */
		{ 35, 1 },	/* zone 1 */
		{ 36, 1 },	/* zone 1 again: interpolated, written */
		{ 36, 0 },	/* value not moved (threshold 0): no update */
		{ 25, 1 },	/* zone 2 */
		{ 26, 0 },	/* zone 2 again: nothing */
		{ 15, 1 },	/* zone 3 */
		{ 5, 1 },	/* zone 4 */
		{ 4, 0 },	/* zone 4 again: nothing */
		{ 60, 1 },	/* back to zone 0: the _h tables */
		{ 61, 0 },	/* zone 0 after zone 0 */
		{ 61, 0 },	/* value not moved: no update */
	};
	unsigned int i;
	int fails = 0;

	for (i = 0; i < sizeof(seq) / sizeof(seq[0]); i++) {
		int before = writes;

		tisp_gib_deir_ir_update(seq[i].ir);
		if (writes - before != seq[i].wr) {
			printf("  FAIL step %u (ir %u): %d table writes, stock %d\n", i, seq[i].ir, writes - before, seq[i].wr);
			fails++;
		}
	}
	if (last_r != tiziano_gib_deir_r_h) { printf("  FAIL the last write (zone 0) is not the _h table\n"); fails++; }
	return fails != 0;
}
T
$CC -Wall -Wno-unused-function -Wno-unused-variable -o "$w/t" "$w/t.c" 2> "$w/cc.log" || { echo "$n: host build failed"; head -5 "$w/cc.log"; exit 1; }
"$w/t" || { echo "$n: FAIL"; exit 1; }
echo "$n: OK$ko"
