/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T41 Tiziano_wdr_deghost_fpga (openimp #1427): per frame WDR deghost curves and
 * weights, readable C of the vendor function (tx-isp-t41.ko a7149dfe 0x39e74,
 * 0xa9c bytes), with its helpers tisp_wdr_degweight_ev (0x37174) and
 * tisp_wdr_getVar (0x378bc).  Included once by tx_isp_t41_recovered.c after
 * tx_isp_t41_wdr_fusion.h (uses wdr_info, wdr_frm_num, tisp_wdr_interplate,
 * tisp_wdr_exptime_update).  Oracle-proven, not bit-exact:
 * tools/ko_emu/oracle_t41_wdr_deghost_1427.py (Unicorn, vendor ko),
 * tests/t41_wdr_deghost_1427 (host, frozen vendor results).
 *
 * Same algorithm as T32 (driver/t32/tx_isp_t32_wdrfpga.h phase 1): record
 * wdr_info[ch] +0x0c par, +0x10 ext, +0x14 hw, +0x18 work; the par members sit
 * 4 bytes lower than on T32; T41 inlines tisp_wdr_get_map (9 kmalloc buffers).
 *
 * Vendor quirks kept: the knot x axis has 1633 where the 64 step gives 1663; the
 * histogram match compares the unsigned distances signed (slt); the deghost blend
 * mixes the main curve with its own copy (only the floor at the knot axis acts);
 * tisp_wdr_getVar reads up to idx[257] of index table B, i.e. up to 4 bytes past
 * the 0x27d8 byte work area; its second loop takes the first n entries without
 * the < 200 filter of the first; mode 0 divides by ext[0] (short exposure)
 * unchecked (the module is built with -mno-check-zero-division, no trap).
 * Beyond vendor (user OK 2026-12-13): a failed private_kmalloc frees all buffers
 * and returns before the curves and weights are written (they keep the last
 * frame's values); the vendor dereferences NULL.
 */
#ifndef TX_ISP_T41_WDR_DEGHOST_H
#define TX_ISP_T41_WDR_DEGHOST_H

/* vendor .rodata+7828: x positions of the 81 knot WDR curves (sic: 1633) */
static const u16 t41_wdrd_knot_x[81] = {
	0, 15, 31, 47, 63, 79, 95, 111, 127, 143, 159, 175, 191, 207, 223, 239, 255,
	287, 319, 351, 383, 415, 447, 479, 511,
	575, 639, 703, 767, 831, 895, 959, 1023, 1087, 1151, 1215, 1279, 1343, 1407, 1471, 1535,
	1599, 1633, 1727, 1791, 1855, 1919, 1983, 2047, 2111, 2175, 2239, 2303, 2367, 2431, 2495,
	2559, 2623, 2687, 2751, 2815, 2879, 2943, 3007, 3071, 3135, 3199, 3263, 3327, 3391, 3455,
	3519, 3583, 3647, 3711, 3775, 3839, 3903, 3967, 4031, 4095,
};

/* parameter block (par) members */
#define T41_WDRD_P_DW_XS	0x2c	/* u32[8]: exposure knots of tisp_wdr_degweight_ev */
#define T41_WDRD_P_EXPK		0x7c	/* u32[4]: exposure knots of the 4 weight curves */
#define T41_WDRD_P_MODE		0x1e0	/* u16: 1 = histogram matching, 0 = exposure ratio, other = keep */
#define T41_WDRD_P_VAR_LO	0x1e2	/* u16: slope variance from which the curve is blended */
#define T41_WDRD_P_VAR_HI	0x1e4	/* u16: variance from which the blend weight is W_HI */
#define T41_WDRD_P_W_LO		0x1e6	/* u16: blend weight at VAR_LO */
#define T41_WDRD_P_W_HI		0x1e8	/* u16: blend weight from VAR_HI on */
#define T41_WDRD_P_STR_ON	0x1ea	/* u16: 1 = strength follows the variance */
#define T41_WDRD_P_STR_LO	0x1ec
#define T41_WDRD_P_STR_HI	0x1ee
#define T41_WDRD_P_STR_Y0	0x1f0
#define T41_WDRD_P_STR_Y1	0x1f2
#define T41_WDRD_P_STR		0x1f4	/* u16: resulting strength */
#define T41_WDRD_P_DW_CFG	0x1f6	/* u16[5]: degweight configuration */
#define T41_WDRD_P_DW_OUT	0x200	/* u16: degweight result */
#define T41_WDRD_P_DW_YS	0x202	/* u16[8]: degweight weights */
#define T41_WDRD_P_WCURVE	0x212	/* u16[4][27]: weight curves at the 4 exposure knots */
#define T41_WDRD_P_DIVSH	0x71b	/* u8: numerator scale of the reciprocal table (<< 14) */
#define T41_WDRD_NW		27
/* hardware image (hw) members */
#define T41_WDRD_H_RECIP	0x1c	/* u32[27]: (scale << 14) / weight, rounded */
#define T41_WDRD_H_CURVE_A	0xa0	/* u16[81] */
#define T41_WDRD_H_CURVE_B	0x142	/* u16[81] */
#define T41_WDRD_H_CURVE	0x1e4	/* u16[81]: [0] strength 0..15, [1..80] the curve */
/* work area: 6 histograms of 256 u32 from +0x38, the 3 match index tables */
#define T41_WDRD_W_HIST		0x38
#define T41_WDRD_W_IDX_C	0x21d8
#define T41_WDRD_W_IDX_A	0x23d8
#define T41_WDRD_W_IDX_B	0x25d8

/*
 * OEM tisp_wdr_degweight_ev (a7149dfe 0x37174): deghost weight from the exposure.
 * cfg[4] >= ext[3] (total gain) gives the cap ys[0], else 0.  cfg[0] == 1: the
 * weight follows the long exposure ext[1] on the 8 knot line (xs, ys), capped.
 * cfg[1] == 1: also capped by 32 below cfg[3], falling to 0 at cfg[2], over the
 * exposure change d.
 */
u32 tisp_wdr_degweight_ev(const u16 *cfg, const u32 *xs, const u16 *ys, u32 d, const u32 *ext)
{
	u32 cap = cfg[4] < ext[3] ? 0 : ys[0], v = cap, e = ext[1], i;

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
static inline int t41_wdrd_step(const u16 *idx, u32 j, u32 g)
{
	return ((int)idx[j + g] - (int)idx[j] + 1) / 2;
}

/*
 * OEM tisp_wdr_getVar (a7149dfe 0x378bc): variance (x 100) of the slopes of the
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
			sum += (u32)t41_wdrd_step(idx, j, 1);
		}
	mean = (sum * 10 + (n >> 1)) / n;
	for (j = 0; j < n; j++) {
		u32 dv = (u32)t41_wdrd_step(idx, j, 2) * 10 - mean;

		acc += dv * dv;
	}
	return (acc + (n >> 1)) / n;
}

/*
 * One histogram match of the inlined tisp_wdr_get_map: for every level k of the
 * cumulative histogram o, the level of s with the nearest count (search goes up
 * from the last match, ties take the higher level; distances compared signed).
 * idx[k] = match + 1, map[k] = 16 (match + 1) - 1.
 */
static void t41_wdrd_match(const u32 *o, const u32 *s, u16 *idx, u16 *map)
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
static void t41_wdrd_map_curve(u16 *c, const u16 *map)
{
	u32 i;

	for (i = 0; i < 16; i++)
		c[1 + i] = map[i];
	for (i = 0; i < 8; i++)
		c[17 + i] = map[17 + 2 * i];
	for (i = 0; i < 56; i++)
		c[25 + i] = map[35 + 4 * i];
}

#define T41_WDRD_NBUF	9	/* get_map buffers: 6 cumulative histograms, 3 maps */

/*
 * The inlined tisp_wdr_get_map: cumulative histograms of the 6 work histograms;
 * hist 3 matched onto hist 0 gives curve A and index table A, hist 5 onto hist 2
 * curve B and table C, hist 4 onto hist 1 the main curve and table B.
 * Returns 0, or -1 when a buffer could not be allocated (beyond vendor).
 */
static int t41_wdrd_get_map(u8 *hw, u8 *work)
{
	/* work histogram feeding each cumulative buffer, in the vendor allocation order */
	static const u8 src[6] = { 1, 4, 0, 3, 2, 5 };
	void *b[T41_WDRD_NBUF];
	u32 *c[6];
	u16 *map[3];
	u32 i, j;
	int ret = 0;

	for (i = 0; i < T41_WDRD_NBUF; i++)
		b[i] = private_kmalloc(i < 6 ? 1024 : 512, GFP_ATOMIC);
	for (i = 0; i < T41_WDRD_NBUF; i++)
		if (!b[i])
			ret = -1;
	if (ret)
		goto out;
	for (i = 0; i < T41_WDRD_NBUF; i++)
		memset(b[i], 0, i < 6 ? 1024 : 512);
	for (i = 0; i < 6; i++) {
		const u32 *h = (const u32 *)(work + T41_WDRD_W_HIST + 1024 * src[i]);

		c[i] = b[i];
		c[i][0] = h[0];
		for (j = 1; j < 256; j++)
			c[i][j] = c[i][j - 1] + h[j];
	}
	map[0] = b[6];		/* main curve */
	map[1] = b[7];		/* curve A */
	map[2] = b[8];		/* curve B */
	t41_wdrd_match(c[3], c[2], (u16 *)(work + T41_WDRD_W_IDX_A), map[1]);
	t41_wdrd_match(c[5], c[4], (u16 *)(work + T41_WDRD_W_IDX_C), map[2]);
	t41_wdrd_match(c[1], c[0], (u16 *)(work + T41_WDRD_W_IDX_B), map[0]);
	t41_wdrd_map_curve((u16 *)(hw + T41_WDRD_H_CURVE_A), map[1]);
	t41_wdrd_map_curve((u16 *)(hw + T41_WDRD_H_CURVE_B), map[2]);
	t41_wdrd_map_curve((u16 *)(hw + T41_WDRD_H_CURVE), map[0]);
out:
	for (i = 0; i < T41_WDRD_NBUF; i++)
		private_kfree(b[i]);
	return ret;
}

static inline u32 t41_wdrd_r16(const u8 *p, u32 off)
{
	return *(const u16 *)(p + off);
}

static inline u32 t41_wdrd_r32(const u8 *p, u32 off)
{
	return *(const u32 *)(p + off);
}

/* rounded line between two variance knots: y0 + ((x1 - x0) / 2 + (y1 - y0) (v - x0)) / (x1 - x0) */
static inline u32 t41_wdrd_ramp(u32 x0, u32 x1, u32 y0, u32 y1, u32 v)
{
	u32 span = x1 - x0;

	return ((u32)((int)span / 2) + (y1 - y0) * (v - x0)) / span + y0;
}

/* member off of the record wdr_info[ch] (a pointer; tests/t41_wdr_deghost_1427 overrides it on the host) */
#ifndef t41_wdrd_rec
#define t41_wdrd_rec(ch, off) (*(u8 *const *)((const u8 *)(uintptr_t)wdr_info[ch] + (off)))
#endif

/*
 * Tiziano_wdr_deghost_fpga (ch): per frame deghost curves.  Mode 1: the histogram
 * matching above into the curves A, main and B; when the slope variance of index
 * table B reaches VAR_LO the main curve is blended (with its own copy, sic) and
 * floored at the knot axis; its strength comes from its first two knots and it is
 * copied over A and B.  Mode 0: the curve is the knot axis scaled by long / short
 * exposure (clamped to 4095), copied over A and B.  Then (any mode) the optional
 * variance strength, the 27 weights at the long exposure (interpolated between the
 * 4 curves) and their reciprocals.
 */
int Tiziano_wdr_deghost_fpga(uint32_t ch)
{
	u8 *par = t41_wdrd_rec(ch, 0x0c), *hw = t41_wdrd_rec(ch, 0x14), *work = t41_wdrd_rec(ch, 0x18);
	u32 *ext = (u32 *)t41_wdrd_rec(ch, 0x10);
	u16 *cur = (u16 *)(hw + T41_WDRD_H_CURVE);
	u16 *w = (u16 *)(ext + 9);
	const u8 *wc = par + T41_WDRD_P_WCURVE;
	u32 exp = ext[1], var = 0, i, k, mode, d;
	u16 *tmp;

	tmp = private_kmalloc(162, GFP_ATOMIC);
	if (!tmp)	/* beyond vendor (user OK 2026-12-13): the vendor clears NULL */
		return 0;
	memset(tmp, 0, 162);
	d = (u32)tisp_wdr_exptime_update((struct t41_wdr_exptime_history *)ext) & 0xffff;
	*(u16 *)(par + T41_WDRD_P_DW_OUT) =
		(u16)tisp_wdr_degweight_ev((const u16 *)(par + T41_WDRD_P_DW_CFG), (const u32 *)(par + T41_WDRD_P_DW_XS),
					   (const u16 *)(par + T41_WDRD_P_DW_YS), d, ext);
	mode = t41_wdrd_r16(par, T41_WDRD_P_MODE);
	if (mode == 1) {
		u32 lo = t41_wdrd_r16(par, T41_WDRD_P_VAR_LO), s;

		if (t41_wdrd_get_map(hw, work))
			goto out;	/* beyond vendor (user OK 2026-12-13): failed kmalloc, keep the last curves */
		var = tisp_wdr_getVar((const u16 *)(work + T41_WDRD_W_IDX_B));
		if (var >= lo) {
			u32 hi = t41_wdrd_r16(par, T41_WDRD_P_VAR_HI), kk = t41_wdrd_r16(par, T41_WDRD_P_W_HI);

			if (var < hi)
				kk = t41_wdrd_ramp(lo, hi, t41_wdrd_r16(par, T41_WDRD_P_W_LO), kk, var);
			for (i = 0; i < 81; i++)
				tmp[i] = cur[i];
			for (i = 1; i < 81; i++) {
				u32 b = (u32)((int)(tmp[i] * kk + (16 - kk) * cur[i] + 8) / 16) & 0xffff;

				cur[i] = (u16)((int)b < t41_wdrd_knot_x[i] ? t41_wdrd_knot_x[i] : b);
			}
		}
		s = ((cur[1] * 31 + 8 - cur[2] * 15) >> 4) & 0xffff;
		cur[0] = (u16)(s > 15 ? 15 : s);
		memcpy(hw + T41_WDRD_H_CURVE_A, cur, 162);
		memcpy(hw + T41_WDRD_H_CURVE_B, cur, 162);
	} else if (mode == 0) {
		u32 g = (ext[1] * 128 + (ext[0] >> 1)) / ext[0];

		for (i = 0; i < 81; i++) {
			u32 v = g * t41_wdrd_knot_x[i] >> 7;

			cur[i] = (u16)(v > 0xfff ? 0xfff : v);
		}
		memcpy(hw + T41_WDRD_H_CURVE_A, cur, 162);
		memcpy(hw + T41_WDRD_H_CURVE_B, cur, 162);
	}
	if (t41_wdrd_r16(par, T41_WDRD_P_STR_ON) == 1 && *(u8 *)&wdr_frm_num == 1) {	/* vendor lbu */
		u32 lo = t41_wdrd_r16(par, T41_WDRD_P_STR_LO), hi = t41_wdrd_r16(par, T41_WDRD_P_STR_HI);

		if (var >= lo)
			*(u16 *)(par + T41_WDRD_P_STR) = (u16)(var < hi ?
				t41_wdrd_ramp(lo, hi, t41_wdrd_r16(par, T41_WDRD_P_STR_Y0), t41_wdrd_r16(par, T41_WDRD_P_STR_Y1), var) :
				t41_wdrd_r16(par, T41_WDRD_P_STR_Y1));
	}
	for (k = 0; k < 4; k++)
		if (exp < t41_wdrd_r32(par, T41_WDRD_P_EXPK + 4 * k))
			break;
	for (i = 0; i < T41_WDRD_NW; i++) {
		if (k == 0 || k == 4)
			w[i] = (u16)t41_wdrd_r16(wc, 54 * (k ? 3 : 0) + 2 * i);
		else
			w[i] = (u16)tisp_wdr_interplate(t41_wdrd_r32(par, T41_WDRD_P_EXPK + 4 * (k - 1)),
							t41_wdrd_r32(par, T41_WDRD_P_EXPK + 4 * k),
							t41_wdrd_r16(wc, 54 * (k - 1) + 2 * i),
							t41_wdrd_r16(wc, 54 * k + 2 * i), exp);
	}
	for (i = 0; i < T41_WDRD_NW; i++)
		*(u32 *)(hw + T41_WDRD_H_RECIP + 4 * i) =
			w[i] ? ((u32)(w[i] >> 1) + (u32)par[T41_WDRD_P_DIVSH] * 0x4000) / w[i] : 0x10000;
out:
	private_kfree(tmp);
	return 0;
}

#endif /* TX_ISP_T41_WDR_DEGHOST_H */
