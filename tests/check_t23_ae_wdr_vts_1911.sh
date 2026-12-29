#!/bin/sh
# openimp #1911: tisp_ae_wdr_en hands the lines (sensor_info + 0x4a) and the line length (+ 0x48) to the deflicker table in
# the order of the stock module (T23 0x49ca4 a3 = lhu 72, 0x49cac a2 = lhu 74, sw a2,8 / sw a3,12) and raises the request
# words of IspAeFlag, not words of a tuning table.  --mutate: mutants die.
cd "$(dirname "$0")" || exit 2
N=check_t23_ae_wdr_vts_1911
T=$(mktemp -d) || exit 2; trap 'rm -rf $T' EXIT
SRC=${SRC:-../driver/t23/tx_isp_t23_core.c}
run() {	# the real structs and function against recording stubs
	{
		sed -n '/^struct t23_ae_wdr_request {/,/^};/p;/^#define T23_AE_REQ_/p;/^struct t23_flicker_ctx {/,/^};/p;/^struct t23_flicker_sensor {/,/^};/p' $1
		sed -n '/^static int tisp_ae_wdr_en(int enable)$/,/^}/p' $1
	} > $T/fn.h
	cat > $T/h.c <<'C'
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#define BUILD_BUG_ON(c) _Static_assert(!(c), "layout")
static char tparams[0x4000], zero[0x4000], ivdc[8192], sensor_info[256];
#define ivdc_threshold_line (*(uint32_t *)(ivdc + 4096))
static unsigned char __attribute__((aligned(4))) IspAeFlag[44];
static uint32_t _flicker_t[4] = { 50 }, _deflick_lut[120], _nodes_num[1], _ae_parameter[42], regtrace_t23_ae_wdr_en, a[4];
static int tiziano_deflicker_expt(uint32_t hz, uint32_t fps, uint32_t v, uint32_t h, uint32_t *l, uint32_t *n)
{ (void)l; (void)n; a[0] = hz; a[1] = fps; a[2] = v; a[3] = h; return 0; }
static int tiziano_ae_init_exp_th(void) { return 0; }
static void tiziano_ae_para_addr(void) { }
static int tiziano_ae_set_hardware_param(uint32_t i, uintptr_t p, uint32_t f) { (void)i; (void)p; (void)f; return 0; }
#include "fn.h"
int main(void)
{
	((uint32_t *)IspAeFlag)[2] = ((uint32_t *)IspAeFlag)[3] = ((uint32_t *)IspAeFlag)[7] = 7;
	*(uint32_t *)(sensor_info + 0x30) = 25 << 16 | 1; *(uint16_t *)(sensor_info + 0x48) = 2560; *(uint16_t *)(sensor_info + 0x4a) = 1500;
	tisp_ae_wdr_en(1);
	if (a[0] != 50 || a[1] != (25 << 16 | 1) || a[2] != 1500 || a[3] != 2560 || _flicker_t[2] != 1500 || _flicker_t[3] != 2560) {
		printf("deflicker: hz %u lines %u line length %u, context %u %u\n", a[0], a[2], a[3], _flicker_t[2], _flicker_t[3]);
		return 1;
	}
	/* the request words are IspAeFlag (.data 0x342bc), not a tuning table; the WDR flag is ae_wdr_en (.bss 0x1f26c) */
	static const uint32_t want[11] = { 1, 1, 7, 7, 1, 1, 1, 0, 1, 1, 1 };
	if (memcmp(IspAeFlag, want, sizeof(want)) || regtrace_t23_ae_wdr_en != 1 || memcmp(tparams, zero, sizeof(zero)) || memcmp(ivdc, zero, sizeof(ivdc))) {
		printf("request words or a foreign word written\n");
		return 1;
	}
	return 0;
}
C
	gcc -O1 -std=gnu11 -w -I$T -o $T/h $T/h.c 2> $T/cc.log || { head -5 $T/cc.log; return 3; }
	timeout 20 $T/h
}
run $SRC || { echo "$N: FAIL"; exit 1; }
[ "$1" = --mutate ] || { echo "$N: OK"; exit 0; }
n=0
for e in 's/^    flicker->frame_height = frame_height;$/    flicker->frame_height = frame_width;/' \
	's/^    flicker->frame_width = frame_width;$/    flicker->frame_width = frame_height;/' \
	's/^    frame_height = sensor->frame_height;$/    frame_height = sensor->frame_width;/' \
	's/(void \*)IspAeFlag;	.*0x342bc.*$/((char *)tparams + 0x32bc);/' \
	's/^    regtrace_t23_ae_wdr_en = (uint32_t)enable;/    ;/'; do
	sed "$e" $SRC > $T/m.c; cmp -s $SRC $T/m.c && { echo "$N: mutation does not apply: $e"; exit 1; }
	run $T/m.c > /dev/null; [ $? -eq 1 ] || { echo "$N: mutation not caught: $e"; exit 1; }
	n=$((n + 1))
done
echo "$N: $n mutations killed"
