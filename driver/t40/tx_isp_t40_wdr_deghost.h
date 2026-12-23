/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T40 Tiziano_wdr_deghost_fpga (openimp #1554): per frame WDR deghost curves and
 * weights, readable C of the vendor function (tx-isp-t40.ko b311092b 0x3d64c,
 * 0xb78 bytes), with its helpers tisp_wdr_degweight_ev (0x39e7c) and
 * tisp_wdr_getVar (0x3a5c8).  Included once by tx_isp_t40_recovered.c after
 * tx_isp_t40_wdr_fusion.h.  The machine lift had 18 lost HI/LO sites and
 * compiled without a return path, so tisp_wdr_main_process ended after the call.
 * Oracle-proven, not bit-exact: tools/ko_emu/oracle_t40_wdr_deghost_1554.py
 * (Unicorn, vendor ko), tests/t40_wdr_deghost_1554 (host, frozen vendor results).
 *
 * Same algorithm as T41 (driver/t41/tx_isp_t41_wdr_deghost.h), on one record:
 * the argument is the WDR parameter record (main_wdr_used_para / seco_...):
 * byte 0 the frame flag, +0x0c the exposure history (short, long, previous long +0x28, total gain +0x2c),
 * +0x30.. deghost tuning, +0x4c0/+0x6c0/+0x8c0 the match index tables,
 * +0xac0 6 histograms of 256 u32, +0x22c0/+0x2362/+0x2404 the 81 knot curves.
 * T40 only: the curves are only rebuilt on frame 1 and when one of 6 statistics
 * moved by at least +0x4a0 (or on frame 0, which then does nothing); the first
 * 4 cumulative entries of histogram 4 go to +0x4bc.
 *
 * Vendor quirks kept: the knot x axis has 1633 where the 64 step gives 1663; the
 * histogram match and the statistics maximum compare unsigned distances signed
 * (slt); the deghost blend mixes the main curve with its own copy (only the
 * floor at the knot axis acts); tisp_wdr_getVar's second loop takes the first n
 * entries without the < 200 filter of the first; mode 0 divides by the short
 * exposure unchecked (the module is built with -mno-check-zero-division, no
 * trap); no allocation is checked (like tx_isp_t40_wdr_fusion.h).
 */
#ifndef TX_ISP_T40_WDR_DEGHOST_H
#define TX_ISP_T40_WDR_DEGHOST_H

/* vendor .rodata (copied to the stack as 81 int): x positions of the 81 knot WDR curves (sic: 1633) */
static const int t40_wdrd_knot_x[81] = {
	0, 15, 31, 47, 63, 79, 95, 111, 127, 143, 159, 175, 191, 207, 223, 239, 255,
	287, 319, 351, 383, 415, 447, 479, 511,
	575, 639, 703, 767, 831, 895, 959, 1023, 1087, 1151, 1215, 1279, 1343, 1407, 1471, 1535,
	1599, 1633, 1727, 1791, 1855, 1919, 1983, 2047, 2111, 2175, 2239, 2303, 2367, 2431, 2495,
	2559, 2623, 2687, 2751, 2815, 2879, 2943, 3007, 3071, 3135, 3199, 3263, 3327, 3391, 3455,
	3519, 3583, 3647, 3711, 3775, 3839, 3903, 3967, 4031, 4095,
};

/* record members */
#define T40_WDRD_EXT		0x0c	/* u32[]: exposure history: [0] short, [1] long, [7] previous long, [8] total gain */
#define T40_WDRD_MODE		0x30	/* u16: 1 = histogram matching, 0 = exposure ratio, other = keep */
#define T40_WDRD_VAR_LO		0x32	/* u16: slope variance from which the curve is blended */
#define T40_WDRD_VAR_HI		0x34	/* u16: variance from which the blend weight is W_HI */
#define T40_WDRD_W_LO		0x36	/* u16: blend weight at VAR_LO */
#define T40_WDRD_W_HI		0x38	/* u16: blend weight from VAR_HI on */
#define T40_WDRD_STR_ON		0x3a	/* u16: 1 = strength follows the variance */
#define T40_WDRD_STR_LO		0x3c
#define T40_WDRD_STR_HI		0x3e
#define T40_WDRD_STR_Y0		0x40
#define T40_WDRD_STR_Y1		0x42
#define T40_WDRD_STR		0x44	/* u16: resulting strength */
#define T40_WDRD_DW_CFG		0x46	/* u16[5]: degweight configuration */
#define T40_WDRD_DW_OUT		0x50	/* u16: degweight result */
#define T40_WDRD_DW_XS		0x64	/* u32[8]: exposure knots of tisp_wdr_degweight_ev */
#define T40_WDRD_DW_YS		0x84	/* u16[8]: degweight weights */
#define T40_WDRD_DIVSH		0x100	/* u32: numerator scale of the reciprocal table (<< 14) */
#define T40_WDRD_W		0x2fc	/* u16[27]: weights at the long exposure */
#define T40_WDRD_RECIP		0x334	/* u32[27]: (scale << 14) / weight, rounded */
#define T40_WDRD_WCURVE		0x3a0	/* u16[4][27]: weight curves at the 4 exposure knots */
#define T40_WDRD_EXPK		0x478	/* u32[4]: exposure knots of the 4 weight curves */
#define T40_WDRD_ST_A		0x488	/* u32[6]: statistics, compared with ST_B */
#define T40_WDRD_ST_THR		0x4a0	/* u32: rebuild threshold of the statistics distance */
#define T40_WDRD_ST_B		0x4a4	/* u32[6] */
#define T40_WDRD_H4SUM		0x4bc	/* u32: (first 4 cumulative entries of histogram 4 + 1024) >> 11 */
#define T40_WDRD_IDX_C		0x4c0	/* u16[256]: match index tables */
#define T40_WDRD_IDX_A		0x6c0
#define T40_WDRD_IDX_B		0x8c0
#define T40_WDRD_HIST		0xac0	/* u32[6][256] */
#define T40_WDRD_CURVE_A	0x22c0	/* u16[81] */
#define T40_WDRD_CURVE_B	0x2362	/* u16[81] */
#define T40_WDRD_CURVE		0x2404	/* u16[81]: [0] strength 0..15, [1..80] the curve */
#define T40_WDRD_NW		27

/*
 * OEM tisp_wdr_degweight_ev (b311092b 0x39e7c): deghost weight from the exposure.
 * cfg[4] >= ext[8] (the total gain, record +0x2c; T41 has it at ext[3]) gives the cap
 * ys[0], else 0.  cfg[0] == 1: the
 * weight follows the long exposure ext[1] on the 8 knot line (xs, ys), capped.
 * cfg[1] == 1: also capped by 32 below cfg[3], falling to 0 at cfg[2], over the
 * exposure change d.
 */
u32 tisp_wdr_degweight_ev(const u16 *cfg, const u32 *xs, const u16 *ys, u32 d, const u32 *ext)
{
	u32 cap = cfg[4] < ext[8] ? 0 : ys[0], v = cap, e = ext[1], i;

	if (cfg[0] == 1) {
		if (xs[0] >= e) {
			v = ys[0];
		} else if (xs[7] < e) {
			v = ys[7];
		} else {
			v = 0;	/* unreachable: one segment holds e */
			for (i = 0; i < 7; i++) {
				if (xs[i] < e && xs[i + 1] >= e) {
					u32 span = xs[i + 1] - xs[i];

					v = ((u32)(ys[i + 1] - ys[i]) * (e - xs[i]) + (span >> 1)) / span + ys[i];
					break;
				}
			}
		}
		if (v > cap)
			v = cap;
	}
	if (cfg[1] == 1) {
		u32 hi = cfg[2], lo = cfg[3], c = 0;

		if (d < hi)
			c = d < lo ? 32 : (((hi - d) << 5) + ((hi - lo) >> 1)) / (hi - lo);
		if (c < v)
			v = c;
	}
	return v;
}

/* step of the index table over g entries: (idx[j + g] - idx[j] + 1) / 2, signed */
static inline int t40_wdrd_step(const u16 *idx, u32 j, u32 g)
{
	return ((int)idx[j + g] - (int)idx[j] + 1) / 2;
}

/*
 * OEM tisp_wdr_getVar (b311092b 0x3a5c8): variance (x 100) of the slopes of the
 * 256 entry index table idx.  n = 1 + the entries j whose next two entries are below
 * 200; mean = 10 x the sum of their steps idx[j + 1] - idx[j] (halved, rounded) / n;
 * then the mean squared deviation of the first n double steps idx[j + 2] - idx[j]
 * (halved, unfiltered, sic: a different slope than the mean's), rounded.
 */
u32 tisp_wdr_getVar(const u16 *idx)
{
	u32 n = 1, sum = 0, acc = 0, mean, j;

	for (j = 0; j < 255; j++)
		if (idx[j + 1] < 200 && idx[j + 2] < 200) {
			n++;
			sum += (u32)t40_wdrd_step(idx, j, 1);
		}
	mean = (sum * 10 + (n >> 1)) / n;
	for (j = 0; j < n; j++) {
		u32 dv = (u32)t40_wdrd_step(idx, j, 2) * 10 - mean;

		acc += dv * dv;
	}
	return (acc + (n >> 1)) / n;
}

/*
 * One histogram match: for every level k of the cumulative histogram o, the level
 * of s with the nearest count (search goes up from the last match, ties take the
 * higher level; distances compared signed).  idx[k] = match + 1,
 * map[k] = 16 (match + 1) - 1.
 */
static void t40_wdrd_match(const u32 *o, const u32 *s, u16 *idx, u16 *map)
{
	u32 best = 0, k, j;

	for (k = 0; k < 256; k++) {
		u32 d = s[best] > o[k] ? s[best] - o[k] : o[k] - s[best];

		for (j = best + 1; j < 256; j++) {
			u32 dj = s[j] > o[k] ? s[j] - o[k] : o[k] - s[j];

			if ((int)dj <= (int)d) {
				best = j;
				d = dj;
			}
		}
		idx[k] = (u16)(best + 1);
		map[k] = (u16)(((best + 1) << 4) - 1);
	}
}

/* 81 knot curve from a 256 level map: knots 1..16 = levels 0..15, 17..24 = 17, 19 .. 31,
 * 25..80 = 35, 39 .. 255; knot 0 is left alone */
static void t40_wdrd_map_curve(u16 *c, const u16 *map)
{
	u32 i;

	for (i = 0; i < 16; i++)
		c[1 + i] = map[i];
	for (i = 0; i < 8; i++)
		c[17 + i] = map[17 + 2 * i];
	for (i = 0; i < 56; i++)
		c[25 + i] = map[35 + 4 * i];
}

#define T40_WDRD_NBUF	9	/* match buffers: 6 cumulative histograms, 3 maps */

/*
 * Histogram matching: cumulative histograms of the 6 record histograms; hist 3
 * matched onto hist 0 gives curve A and index table A, hist 5 onto hist 2 curve B
 * and table C, hist 4 onto hist 1 the main curve and table B.
 */
static void t40_wdrd_get_map(u8 *p)
{
	/* record histogram feeding each cumulative buffer, in the vendor allocation order */
	static const u8 src[6] = { 1, 4, 0, 3, 2, 5 };
	void *b[T40_WDRD_NBUF];
	u32 *c[6];
	u16 *map[3];
	u32 i, j;

	for (i = 0; i < T40_WDRD_NBUF; i++)
		b[i] = private_kmalloc(i < 6 ? 1024 : 512, GFP_ATOMIC);
	for (i = 0; i < T40_WDRD_NBUF; i++)
		memset(b[i], 0, i < 6 ? 1024 : 512);
	for (i = 0; i < 6; i++) {
		const u32 *h = (const u32 *)(p + T40_WDRD_HIST + 1024 * src[i]);

		c[i] = b[i];
		c[i][0] = h[0];
		for (j = 1; j < 256; j++)
			c[i][j] = c[i][j - 1] + h[j];
	}
	map[0] = b[6];		/* main curve */
	map[1] = b[7];		/* curve A */
	map[2] = b[8];		/* curve B */
	t40_wdrd_match(c[3], c[2], (u16 *)(p + T40_WDRD_IDX_A), map[1]);
	t40_wdrd_match(c[5], c[4], (u16 *)(p + T40_WDRD_IDX_C), map[2]);
	t40_wdrd_match(c[1], c[0], (u16 *)(p + T40_WDRD_IDX_B), map[0]);
	t40_wdrd_map_curve((u16 *)(p + T40_WDRD_CURVE_A), map[1]);
	t40_wdrd_map_curve((u16 *)(p + T40_WDRD_CURVE_B), map[2]);
	t40_wdrd_map_curve((u16 *)(p + T40_WDRD_CURVE), map[0]);
	*(u32 *)(p + T40_WDRD_H4SUM) = (c[1][0] + c[1][1] + 0x400 + c[1][2] + c[1][3]) >> 11;
	for (i = 0; i < T40_WDRD_NBUF; i++)
		private_kfree(b[i]);
}

static inline u32 t40_wdrd_r16(const u8 *p, u32 off)
{
	return *(const u16 *)(p + off);
}

static inline u32 t40_wdrd_r32(const u8 *p, u32 off)
{
	return *(const u32 *)(p + off);
}

/* rounded line between two variance knots: y0 + ((x1 - x0) / 2 + (y1 - y0) (v - x0)) / (x1 - x0) */
static inline u32 t40_wdrd_ramp(u32 x0, u32 x1, u32 y0, u32 y1, u32 v)
{
	u32 span = x1 - x0;

	return ((u32)((int)span / 2) + (y1 - y0) * (v - x0)) / span + y0;
}

/*
 * Tiziano_wdr_deghost_fpga (record p): per frame deghost curves, see the file
 * comment.  Mode 1: the histogram matching into the curves A, main and B; when
 * the slope variance of index table B reaches VAR_LO the main curve is blended
 * (with its own copy, sic) and floored at the knot axis; its strength comes from
 * its first two knots and it is copied over A and B.  Mode 0: the curve is the
 * knot axis scaled by long / short exposure (clamped to 4095), copied over A
 * and B.  Then the optional variance strength; on every frame the 27 weights at
 * the long exposure (interpolated between the 4 curves) and their reciprocals.
 */
int32_t Tiziano_wdr_deghost_fpga(uintptr_t wdr_para)
{
	u8 *p = (u8 *)wdr_para;
	u32 *ext = (u32 *)(p + T40_WDRD_EXT);
	u16 *cur = (u16 *)(p + T40_WDRD_CURVE);
	u16 *w = (u16 *)(p + T40_WDRD_W);
	const u8 *wc = p + T40_WDRD_WCURVE;
	u32 frm = p[0], exp = ext[1], var = 0, i, k, d;
	int maxd = 0;
	u16 *b0, *b1, *tmp;

	b0 = private_kmalloc(162, GFP_ATOMIC);	/* b0 / b1: allocated and cleared, unused (vendor) */
	b1 = private_kmalloc(162, GFP_ATOMIC);
	tmp = private_kmalloc(162, GFP_ATOMIC);
	memset(b0, 0, 162);
	memset(b1, 0, 162);
	memset(tmp, 0, 162);
	d = (u32)tisp_wdr_exptime_update(ext) & 0xffff;
	*(u16 *)(p + T40_WDRD_DW_OUT) =
		(u16)tisp_wdr_degweight_ev((const u16 *)(p + T40_WDRD_DW_CFG), (const u32 *)(p + T40_WDRD_DW_XS),
					   (const u16 *)(p + T40_WDRD_DW_YS), d, ext);
	for (i = 0; i < 6; i++) {
		u32 a = t40_wdrd_r32(p, T40_WDRD_ST_A + 4 * i), b = t40_wdrd_r32(p, T40_WDRD_ST_B + 4 * i);
		int dd = (int)(b < a ? a - b : b - a);

		if (maxd < dd)
			maxd = dd;
	}
	/* vendor order: frame 0 enters too, but every step below needs frame 1 */
	if ((u32)maxd >= t40_wdrd_r32(p, T40_WDRD_ST_THR) || frm == 0) {
		u32 mode = t40_wdrd_r16(p, T40_WDRD_MODE);

		if (mode == 1 && frm == 1) {
			u32 lo = t40_wdrd_r16(p, T40_WDRD_VAR_LO), s;

			t40_wdrd_get_map(p);
			var = tisp_wdr_getVar((const u16 *)(p + T40_WDRD_IDX_B));
			if (var >= lo) {
				u32 hi = t40_wdrd_r16(p, T40_WDRD_VAR_HI), kk = t40_wdrd_r16(p, T40_WDRD_W_HI);

				if (var < hi)
					kk = t40_wdrd_ramp(lo, hi, t40_wdrd_r16(p, T40_WDRD_W_LO), kk, var);
				for (i = 0; i < 81; i++)
					tmp[i] = cur[i];
				for (i = 1; i < 81; i++) {
					u32 b = (u32)((int)(tmp[i] * kk + (16 - kk) * cur[i] + 8) / 16) & 0xffff;

					cur[i] = (u16)((int)b < t40_wdrd_knot_x[i] ? (u32)t40_wdrd_knot_x[i] : b);
				}
			}
			s = ((cur[1] * 31 + 8 - cur[2] * 15) >> 4) & 0xffff;
			cur[0] = (u16)(s > 15 ? 15 : s);
			memcpy(p + T40_WDRD_CURVE_A, cur, 162);
			memcpy(p + T40_WDRD_CURVE_B, cur, 162);
		} else if (mode == 0 && frm == 1) {
			for (i = 0; i < 81; i++) {
				u32 v = ((ext[1] * 128 + (ext[0] >> 1)) / ext[0]) * (u32)t40_wdrd_knot_x[i] >> 7;

				cur[i] = (u16)(v > 0xfff ? 0xfff : v);
			}
			memcpy(p + T40_WDRD_CURVE_A, cur, 162);
			memcpy(p + T40_WDRD_CURVE_B, cur, 162);
		}
		if (t40_wdrd_r16(p, T40_WDRD_STR_ON) == 1 && frm == 1) {
			u32 slo = t40_wdrd_r16(p, T40_WDRD_STR_LO), shi = t40_wdrd_r16(p, T40_WDRD_STR_HI);

			if (var >= slo)
				*(u16 *)(p + T40_WDRD_STR) = (u16)(var < shi ?
					t40_wdrd_ramp(slo, shi, t40_wdrd_r16(p, T40_WDRD_STR_Y0), t40_wdrd_r16(p, T40_WDRD_STR_Y1), var) :
					t40_wdrd_r16(p, T40_WDRD_STR_Y1));
		}
	}
	for (k = 0; k < 4; k++)
		if (exp < t40_wdrd_r32(p, T40_WDRD_EXPK + 4 * k))
			break;
	for (i = 0; i < T40_WDRD_NW; i++) {
		if (k == 0 || k == 4)
			w[i] = (u16)t40_wdrd_r16(wc, 54 * (k ? 3 : 0) + 2 * i);
		else
			w[i] = (u16)tisp_wdr_interplate(t40_wdrd_r32(p, T40_WDRD_EXPK + 4 * (k - 1)),
							t40_wdrd_r32(p, T40_WDRD_EXPK + 4 * k),
							t40_wdrd_r16(wc, 54 * (k - 1) + 2 * i),
							t40_wdrd_r16(wc, 54 * k + 2 * i), exp);
	}
	for (i = 0; i < T40_WDRD_NW; i++)
		*(u32 *)(p + T40_WDRD_RECIP + 4 * i) =
			w[i] ? ((u32)(w[i] >> 1) + t40_wdrd_r32(p, T40_WDRD_DIVSH) * 0x4000) / w[i] : 0x10000;
	private_kfree(b0);
	private_kfree(b1);
	private_kfree(tmp);
	return 0;
}

#endif /* TX_ISP_T40_WDR_DEGHOST_H */
