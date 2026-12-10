// SPDX-License-Identifier: GPL-2.0
/*
 * openimp #1322: Tisp_lce_soft_simd_v4 with the 16 tile groups in MXU2 (t32_lce_v4_mx_grp, MXU2 lane model of
 * tx_isp_t32_mxu2.h) against the scalar groups (t32_lce_v4_grp), whole t32_lce_v4 calls: every byte of the
 * working buffer (bins, saved bins, rows, previous rows) and the scratch block must match.  Cases: the vendor tables
 * (t32_blk_tab_init) and frame size shifts, random parameters / band rows / modes / geometry (par[12], par[13]) as the
 * vendor oracle t32_lcev4_oracle draws them, histograms from flat to saturating, a running sequence with the
 * previous rows carried over.  Exit 0 = equal.  The device runs the same check as its per-stream selftest.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "t32_oracle_env.h"
#include "tx_isp_t32_blkirq.h"

#define WORK (T32_LCE_V4_PREV + 576 * 20)
static u8 w1[WORK] __attribute__((aligned(16))), w2[WORK] __attribute__((aligned(16)));
static u8 par[512];
static u16 band[12];
static struct t32_lce_v4_st v1, v2;
static u32 rs = 0x1322u;

static u32 rnd(void)
{
	rs ^= rs << 13;
	rs ^= rs >> 17;
	rs ^= rs << 5;
	return rs;
}

static void gen(u32 c)
{
	u32 i, sc = 1u << (rnd() % 13), tot = 0;

	if (c % 8 == 0 || c < 2)
		for (i = 0; i < WORK; i++)
			w1[i] = (u8)rnd();
	for (i = 0; i < 576 * 32; i++) {
		u32 v = rnd() % (1 + sc);

		switch ((c + i / 32) % 5) {
		case 0: v = rnd() & 0xffff; break;			/* saturating sums */
		case 1: if (!(rnd() % 3)) v = 0; break;
		case 2: if ((i & 31) == (c + i / 32) % 32) v += 3000 + rnd() % 30000; break;	/* one peak */
		default: break;
		}
		w1[2 * i] = (u8)v;
		w1[2 * i + 1] = (u8)(v >> 8);
		if (i < 32)
			tot += v;
	}
	for (i = 0; i < sizeof(par); i++)
		par[i] = (u8)rnd();
	for (i = 0; i < 12; i++) {
		u32 k = i % 3;

		band[i] = (u16)((rnd() % 10) ? (tot * (k + 1)) / 4 + rnd() % (1 + tot / 8) : rnd() % (2 * tot + 2));
		if (!(rnd() % 20))
			band[i] = (u16)rnd();
	}
	for (i = 0; i < 4; i++)
		par[201 + i] = (rnd() % 3) ? (u8)(sc / 2 + rnd() % (1 + sc)) : (u8)rnd();
	par[12] = (u8)(rnd() % 19);
	par[13] = (u8)((rnd() % 3) ? 16 * (rnd() % 3) : rnd() % 33);
	par[108] = (rnd() % 2) ? 0 : (u8)rnd();
	par[120] = (u8)(rnd() % 3 ? rnd() % 8 : rnd());
	par[121] = (u8)(rnd() % 3 ? rnd() % 64 : rnd());
}

int main(void)
{
	struct t32_lce_v4_ops mx = t32_blk_v4_ops;
	u32 c, n = getenv("T32_LCEMX_N") ? (u32)atoi(getenv("T32_LCEMX_N")) : 120, bad = 0, groups = 0;
	static const u32 sizes[4][2] = { { 2560, 1440 }, { 1920, 1080 }, { 2304, 1296 }, { 640, 360 } };

	mx.mx = 1;
	for (c = 0; c < n; c++) {
		u32 mode = (rnd() % 3) ? ((rnd() % 3) ? 4 : 0) : rnd() % 6;
		int r1, r2;

		t32_lce_size_shifts(sizes[c % 4][0], sizes[c % 4][1], t32_blk_d6c);
		t32_blk_tab_init(&t32_blk_tab);
		if (!t32_lce_v4_mx_ok(&t32_blk_tab)) {
			printf("t32_lcemx_host: the vendor ramp tables do not pass t32_lce_v4_mx_ok\n");
			return 1;
		}
		gen(c);
		if (c % 3 == 1)		/* a running sequence: previous rows of the last case, new bins */
			memcpy(w1 + T32_LCE_V4_PREV, w2 + T32_LCE_V4_PREV, 576 * 20);
		memcpy(w2, w1, WORK);
		r1 = t32_lce_v4(par, w1, mode, band, &t32_blk_v4_ops, &v1);
		r2 = t32_lce_v4(par, w2, mode, band, &mx, &v2);
		if (v2.mx)
			groups += (u32)(18 * ((par[13] / 16) + (32 - par[13]) / 16));
		if (r1 != r2 || memcmp(w1, w2, WORK) || memcmp(&v1.s, &v2.s, sizeof(v1.s))) {
			u32 k;

			for (k = 0; k < WORK && w1[k] == w2[k]; k++)
				;
			printf("t32_lcemx_host: case %u mode %u par12 %u par13 %u: MISMATCH rc %d/%d, work byte 0x%x (%02x/%02x), scratch %s\n",
			       c, mode, par[12], par[13], r1, r2, k, k < WORK ? w1[k] : 0, k < WORK ? w2[k] : 0,
			       memcmp(&v1.s, &v2.s, sizeof(v1.s)) ? "differs" : "same");
			if (++bad > 3)
				break;
		}
	}
	if (!groups) {
		printf("t32_lcemx_host: no MXU2 group ran\n");
		return 1;
	}
	printf("t32_lcemx_host: %u cases, %u MXU2 groups, %u mismatches\n", c, groups, bad);
	return bad != 0;
}
