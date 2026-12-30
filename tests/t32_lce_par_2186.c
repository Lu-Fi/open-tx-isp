/* openimp #2186: the LCE soft path (t32_lce_t41) works with one set of parameters per frame.  A gain step that rewrites the
 * block while the 72 tile groups run must not change this frame.  argv[1] = the group during which it comes, 0 = never. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#ifndef __KERNEL__
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;
#endif
#include "tx_isp_t32_lce.h"
#define WSZ 0x26400U
static u8 par[400], w[2][WSZ];
static int calls, at;
static u32 rs;
static u32 rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static void change(void)
{
	int i;

	if (++calls == at)
		for (i = 104; i < 344; i++)	/* what tisp_lce_par_to_used writes */
			par[i] ^= 0x15;
}
static void h_hfj(const u32 *h, u8 *o) { t32_lce_hist_filter_and_judge(h, o); }
static void h_hm(const u32 *h, u32 *o, const u32 *p) { t32_lce_hist_method32(h, o, (const struct t32_lce_hm16_par *)p, 20, 20); change(); }
static void h_cdf(const u32 *p, u8 *o) { t32_lce_pdf_to_cdf_raw(p, o); }
static void h_slc(const u8 *i, u8 *o, const u8 *e, const u8 *u, const u8 *d) { t32_lce_self_light_correct_local(i, o, e, u, d); }
static void h_conv(u32 g, u32 lo, u32 hi, const u8 *t, u8 *c) { t32_lce_16bit_data_converge(g, lo, hi, t, c); }
static void h_hfj16(const u16 *h, u8 *o) { t32_lce_hist_filter_and_judge_16bit(h, o); change(); }
static void h_slct(const u8 *i, u8 *o, u32 en, const u8 *u, const u8 *d) { t32_lce_self_light_correct_local_simd_test(i, o, en, u, d); }
static struct t32_lce_t41_ops ops = { h_hfj, h_hm, h_cdf, h_slc, h_conv, h_hfj16, h_slct, 20 };
static void frame(u8 *buf, u32 seed, int change_at)
{
	u32 i, gain;

	rs = seed; calls = 0; at = change_at;
	for (i = 0; i < sizeof(par); i++)
		par[i] = (u8)rnd();
	for (i = 0; i < WSZ; i++)
		buf[i] = (u8)rnd();
	for (i = 0; i < 4; i++) { gain = 400 + rnd() % 300; memcpy(par + 68 + 4 * i, &gain, 4); }
	par[12] = 9; par[13] = 16; par[110] = 3; par[111] = 5; par[229] = 1; par[230] = 12;
	t32_lce_t41(par, buf, 0, &ops);
}
int main(void)
{
	int n, k, total;

	for (k = 1; k <= 4; k++) {
		frame(w[0], 0x1234567U * k, 0);
		total = calls;
		if (total < 72) { printf("FAIL: only %d hook calls\n", total); return 1; }
		for (n = 1; n <= total; n += total / 24) {
			frame(w[1], 0x1234567U * k, n);
			if (memcmp(w[0], w[1], WSZ)) { printf("FAIL: seed %d: new parameters at call %d of %d change this frame\n", k, n, total); return 1; }
		}
	}
	printf("ok\n");
	return 0;
}
