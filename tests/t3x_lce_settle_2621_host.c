// SPDX-License-Identifier: GPL-2.0
/*
 * openimp #2621, T32 / T33: do the LCE curves reach their place when the histogram stays the same?  On the T40 they stopped on the
 * way (a histogram close to the last used one is skipped and a centre moves one bin per use).  A constant statistics
 * picture, two different previous curves (the default one and a random one): after 128 frames both must be the curve that an
 * update at once (mode 4) gives, within the smallest step of the bin.  argv: T32 bins; built with -DTX_ISP_T33: T33 bins and path.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "t32_oracle_env.h"
#include "tx_isp_t32_iq.h"
static u32 rs = 0x2621u;
static u32 rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static u8 bin[1 << 20];
static u8 *sec_of(const char *path)
{
	FILE *f = fopen(path, "rb");
	u32 n = f ? (u32)fread(bin, 1, sizeof(bin), f) : 0, len = 0, off = n ? t32_iq_section(bin, n, 15, &len) : 0;

	if (f)
		fclose(f);
	return off ? bin + off : NULL;
}
/* a zone histogram: some peaks on a floor, 32 bins */
static void zone(u16 *h)
{
	u32 i, k = 1 + rnd() % 4;

	for (i = 0; i < 32; i++)
		h[i] = (u16)(rnd() % 40);
	while (k--)
		h[rnd() % 32] += (u16)(500 + rnd() % 3000);
}
static int far_off(const u8 *a, const u8 *b, u32 n, u32 lim)
{
	u32 i, d, m = 0;

	for (i = 0; i < n; i++) {
		d = (u32)abs((int)a[i] - (int)b[i]);
		if (d > m)
			m = d;
	}
	return m > lim ? (int)m : 0;
}
#ifdef TX_ISP_T33
#include "tx_isp_t33_lcepf.h"
static struct t33_lce_pf c[3];
static u16 in[288 * 32];
static u32 sum[288];
int main(int argc, char **argv)
{
	int k, i, bad = 0, sets = 0;

	for (i = 1; i < argc; i++) {
		u8 *p = sec_of(argv[i]), s[T33_LCE_SEC_BYTES];
		u32 z, fr, lo;

		if (!p)
			continue;
		memcpy(s, p, sizeof(s));
		t33_lce_size(s, 1080, 1920);
		t33_lcepf_init(&c[0], s, 1920, 1080);
		c[1] = c[2] = c[0];
		for (z = 0; z < 288; z++) {
			zone(&in[z * 32]);
			sum[z] = rnd() & 0x3fffff;
		}
		for (z = 0; z < sizeof(c[1].cur32); z++)
			c[1].cur32[z] = (u8)rnd();
		lo = c[0].p[T33_LCEPF_P_CONV_LO] & 0xff;
		for (fr = 0; fr < 128; fr++)
			for (k = 0; k < 3; k++) {
				memcpy(c[k].w_hist, in, sizeof(in));
				memcpy(c[k].w_zsum, sum, sizeof(sum));
				t33_lcepf_soft(&c[k], s, k == 2 ? 4 : 0);
			}
		for (k = 0; k < 2; k++)
			if ((z = (u32)far_off(c[k].cur20, c[2].cur20, sizeof(c[2].cur20), lo))) {
				printf("T33 %s: start %d stays %u off\n", strrchr(argv[i], '/'), k, z);
				bad++;
			}
		sets++;
	}
	printf("t3x_lce_settle_2621 T33: %d bins, %d off\n", sets, bad);
	return bad || !sets;
}
#else
#include "tx_isp_t32_blkirq.h"
#include "tx_isp_t32_lcetg.h"
#define WORK (T32_LCE_V4_PREV + 576 * 20)
static u8 w[3][WORK] __attribute__((aligned(16))), in[576 * 64];
static u8 st[T32_LCETG_STATE_BYTES];
static struct t32_lce_v4_st v;
int main(int argc, char **argv)
{
	/* the frame sizes of real sensors, and one whose tiles do not fit the groups of 16 */
	static const u16 dim[][2] = { { 1920, 1080 }, { 2560, 1440 }, { 2592, 1944 }, { 2880, 1620 }, { 2960, 1666 } };
	int i, bad = 0, sets = 0, skip = 0, frozen = getenv("LCE_SKIP") != NULL;
	u32 g, k, fr, z;

	for (i = 1; i < argc; i++)
		for (g = 0; g < 5; g++) {
			u8 *p = sec_of(argv[i]), s[712];
			const u8 *par = st + T32_LCP_PARAMS;
			u16 band[12];

			if (!p)
				continue;
			memcpy(s, p, sizeof(s));
			skip += s[144] != 0;
			if (frozen)
				s[144] = 1;
			t32_lce_state_init(st, s, dim[g][0], dim[g][1]);
			t32_lce_size_shifts(dim[g][0], dim[g][1], t32_blk_d6c);
			t32_blk_tab_init(&t32_blk_tab);
			t32_lce_band(dim[g][0], dim[g][1], band);
			for (z = 0; z < 576; z++)
				zone((u16 *)(void *)(in + 64 * z));
			for (k = 0; k < 3; k++)
				for (z = T32_LCE_V4_PREV; z < WORK; z++)
					w[k][z] = k == 1 ? (u8)rnd() : (u8)(8 * (z % 20));
			for (fr = 0; fr < 128; fr++)
				for (k = 0; k < 3; k++) {
					memcpy(w[k], in, sizeof(in));
					if (t32_lce_v4(par, w[k], k == 2 ? 4 : 0, band, &t32_blk_v4_ops, &v) < 0)
						return 2;
				}
			for (k = 0; k < 2; k++)
				if ((z = (u32)far_off(w[k] + T32_LCE_V4_OUT, w[2] + T32_LCE_V4_OUT, 576 * 20, par[120]))) {
					printf("T32 %s %ux%u: start %u stays %u off\n", strrchr(argv[i], '/'), dim[g][0], dim[g][1], k, z);
					bad++;
				}
			sets++;
		}
	printf("t3x_lce_settle_2621 T32: %d runs, %d off, skip flag set in %d\n", sets, bad, skip);
	return bad || !sets;
}
#endif
