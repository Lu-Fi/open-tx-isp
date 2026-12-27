#!/bin/sh
# check_t31_deflick_1882.sh [--mutate]   (Lu-Fi/openimp#1882)
# Host run of tiziano_deflicker_expt() cut out of driver/t31/tx_isp_tuning.c: node tables of the stock tx-isp-t31.ko
# (0x530c0, values read from the oracle run) and the empty table for the inputs on which the stock divide traps.
# The full comparison is the oracle block tests/t31_binoracle/deflick.
H=$(cd "$(dirname "$0")" && pwd); n=check_t31_deflick_1882
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
run() { # $1 = source
	python3 "$H/t31_binoracle/extract.py" "$1" "$W/t31_extract.h" tisp_sensor_split_raw_fps tiziano_deflicker_expt || return 2
	cat > "$W/t.c" <<'C'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "tx_isp_t31_fixvendor.h"
typedef uint32_t u32;
#define clamp_t(t, v, lo, hi) ((t)(v) < (t)(lo) ? (t)(lo) : (t)(v) > (t)(hi) ? (t)(hi) : (t)(v))
struct flicker_t { uint32_t data[6]; } _flicker_t;
uint32_t data_a0df8, ae_flicker_mains, ae_flicker_fps_num, ae_flicker_fps_den;
#include "t31_extract.h"
static uint32_t lut[121], nodes;
static int t(uint32_t hz, uint32_t fps, uint32_t h, uint32_t last, uint32_t a, uint32_t b, uint32_t tail, uint32_t mains)
{
	memset(lut, 0xa5, sizeof(lut));
	nodes = 77;
	data_a0df8 = 0;
	tiziano_deflicker_expt(hz, fps, h, 9, lut, &nodes);
	if (nodes == last && lut[0] == a && lut[1] == b && lut[119] == tail && lut[120] == 0xa5a5a5a5 && data_a0df8 == 1 &&
	    ae_flicker_mains == mains && _flicker_t.data[0] == hz && _flicker_t.data[1] == fps &&
	    _flicker_t.data[2] == h && _flicker_t.data[3] == 9)
		return 0;
	printf("FAIL hz %u fps 0x%x h %u: last %u lut %u %u .. %u mains %u\n", hz, fps, h, nodes, lut[0], lut[1], lut[119], ae_flicker_mains);
	return 1;
}
int main(void)
{
	int bad = 0;

	bad += t(50, 25 << 16 | 1, 1125, 3, 281, 563, 1125, 50);
	bad += t(60, 25 << 16 | 1, 1440, 3, 300, 600, 1200, 60);
	bad += t(50, 120 << 16 | 1, 1125, 0, 1350, 1350, 1350, 50);
	bad += t(41, 25 << 16 | 1, 1125, 2, 343, 686, 1029, 0);
	bad += t(0, 25 << 16 | 1, 1125, 0, 0, 0, 0, 0);
	bad += t(50, 0, 1125, 0, 0, 0, 0, 0);
	bad += t(50, 25 << 16, 1125, 0, 0, 0, 0, 0);
	bad += t(50, 1, 1125, 0, 0, 0, 0, 0);
	return !!bad;
}
C
	${CC:-cc} -w -I"$W" -I"$H/../driver/t31" -o "$W/t" "$W/t.c" || return 2
	"$W/t"
}
src=$H/../driver/t31/tx_isp_tuning.c
if [ "$1" = --mutate ]; then
	k=0
	while IFS= read -r e; do
		sed "$e" "$src" > "$W/m.c"
		cmp -s "$src" "$W/m.c" && { echo "$n: mutation did not apply: $e"; exit 1; }
		run "$W/m.c" > /dev/null; r=$?
		[ $r = 1 ] || { echo "$n: mutant not caught (rc $r): $e"; exit 1; }
		k=$((k + 1))
	done <<'M'
s/if (!rate || !fps_num || !fps_den) {/if (!rate || !fps_num) {/
s/lines) + 0x8000) >> 16;/lines) + 0) >> 16;/
s/if (flicker_t == 50 || flicker_t == 60) {/if (1) {/
s/lut\[i\] = lut\[n - 1\];/lut[i] = 0;/
M
	echo "$n: $k mutants caught"; exit 0
fi
run "$src" && echo "$n: OK"
