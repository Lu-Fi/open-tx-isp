/* SPDX-License-Identifier: MIT */
/*
 * Shared AWB gray-world fallback core (openimp AWB study 2026-12-02, C2).
 *
 * The newer Ingenic AWB (T40/T41 tisp_awb_ct_detect, T32/T33 tisp_awb_ct_detect_simd_3) ends a
 * detection that finds no support in Tiziano_Awb_Ct_Detect_GrayWorld(_mode): a weighted mean of the
 * zone R/G and B/G ratios (zones inside the calibrated axis window weigh 4x), optionally refined by
 * a second pass weighted with the universal distance function around the first mean.  The older
 * tiziano-1 firmware (T21/T23/T31 Tiziano_awb_fpga) has no such step: a failed detection snaps the
 * gains to the static calibration point (tx-isp-t31.ko Tiziano_awb_fpga 0x282f8, status == 1 ->
 * _awb_mf_para[2..5] = 0x100).
 *
 * This header is the SoC-neutral leaf, written from the T41 port (driver/t41/tx_isp_t41_awb_gray.h,
 * t41_awb_grayworld_mode, itself oracle-checked against the vendor) on plain arrays, so that any SoC
 * with a 15 x 15 zone ratio grid can call it.  Arithmetic (u32 fixed point, wrapping, rounding) is the
 * T41 one; tests/awb_grayworld_host.c checks it bit-exact against t41_awb_grayworld_mode and
 * t41_awb_ct_calculate on random inputs.  Nothing here is called by a driver by default.
 *
 * Inputs: red / blue = zone ratios with `fraction` fraction bits in the units of the calibration axes
 * (dense, rows * cols, row major); spatial = integer zone weights (0 drops a zone); lut = the
 * 514-entry distance weight table (min(256, round(319 * exp(-16 d / 2025))), present in every
 * tiziano bin, e.g. T31 _ls_w_lut, T41 s+0x3520, T32 gw_tab).
 */
#ifndef TX_ISP_AWB_GRAYWORLD_H
#define TX_ISP_AWB_GRAYWORLD_H

#define TX_ISP_AWB_GW_MAX_ZONES 225U

struct tx_isp_awb_gw_cfg {
	unsigned int rows, cols;		/* 1 .. 15 */
	unsigned int precision;			/* fixed-point bits of the weights (T41 p+0xcd2) */
	unsigned int fraction;			/* fraction bits of the ratios (T41 p+0xcd4), >= 1 */
	unsigned int win_r[2], win_b[2];	/* axis[0], axis[14] of R/G and B/G (unscaled) */
	unsigned int refine;			/* 1 = distance-weighted second pass (T41 p+0xd64) */
	const unsigned int *lut;		/* 514 distance weights */
};

/* fix_point_mult2_32 / fix_point_div_32 as the vendor builds them (same as t41_ae_fixed_mul/div) */
static inline unsigned int tx_isp_awb_gw_mul(unsigned int s, unsigned int a, unsigned int b)
{
	unsigned int m = s ? (1U << s) - 1 : ~0U;

	return (a & m) * (b >> s) + (a >> s) * (b & m) + ((a >> s) * (b >> s) << s) + (((a & m) * (b & m)) >> s);
}

static inline unsigned int tx_isp_awb_gw_div(unsigned int s, unsigned int a, unsigned int b)
{
	unsigned int i, rem = a % b, frac = 0;

	for (i = 0; i < s; ++i) {
		rem <<= 1;
		frac <<= 1;
		if (rem >= b) {
			rem -= b;
			frac |= 1;
		}
	}
	return frac | (a / b << s);
}

static inline unsigned int tx_isp_awb_gw_mul3(unsigned int s, unsigned int a, unsigned int b, unsigned int c)
{
	return tx_isp_awb_gw_mul(s, tx_isp_awb_gw_mul(s, a, b), c);
}

/* distance weight: LUT below 514, then the vendor's quantised tail (514..817), 0 beyond */
static inline unsigned int tx_isp_awb_gw_dist_weight(const unsigned int *lut, unsigned int d)
{
	if (d < 514)
		return lut[d];
	if (d < 540)
		return 5;
	if (d < 572)
		return 4;
	if (d < 615)
		return 3;
	if (d < 679)
		return 2;
	return d < 818;
}

/*
 * One gray-world selection.  *failed must be 1 on entry (as the vendor: the step runs only after a
 * failed detection), else nothing happens.  Result: out[0..1] = mean R/G, B/G (fraction bits) and
 * *failed = 0; a first pass without weight gives out = unity (1 << precision) and *failed = 1 (the
 * vendor's 5000 K point); a refinement without weight keeps the first mean and sets *failed = 1, as
 * the vendor does.  scratch: rows * cols words.  Returns 1 when the first pass found no weight, -1 for
 * a bad configuration, else 0.
 */
static inline int tx_isp_awb_gw_mean(const struct tx_isp_awb_gw_cfg *c, const unsigned int *red,
				     const unsigned int *blue, const unsigned int *spatial, unsigned int *scratch,
				     unsigned int out[2], unsigned int *failed)
{
	unsigned int p, f, n, i, unity, round, sum_r = 0, sum_b = 0, sum_w = 0, mean_r, mean_b;
	unsigned int min_r, max_r, min_b, max_b;

	if (!c || !red || !blue || !spatial || !scratch || !out || !failed || !c->lut ||
	    !c->rows || c->rows > 15 || !c->cols || c->cols > 15 || c->precision > 30 ||
	    !c->fraction || c->fraction > 30)
		return -1;
	if (*failed != 1)
		return 0;
	p = c->precision;
	f = c->fraction;
	n = c->rows * c->cols;
	unity = 1U << p;
	round = 1U << (f - 1);
	min_r = c->win_r[0] << f; max_r = c->win_r[1] << f;
	min_b = c->win_b[0] << f; max_b = c->win_b[1] << f;
	for (i = 0; i < n; ++i) {
		unsigned int sw = spatial[i] << p;
		unsigned int w = red[i] >= min_r && red[i] <= max_r && blue[i] >= min_b && blue[i] <= max_b ?
				 4U << p : unity;

		sum_r += tx_isp_awb_gw_mul3(p, red[i], sw, w);
		sum_b += tx_isp_awb_gw_mul3(p, blue[i], sw, w);
		sum_w += tx_isp_awb_gw_mul(p, sw, w);
	}
	if (!sum_w || !sum_r || !sum_b) {
		*failed = 1;
		out[0] = out[1] = unity;
		return 1;
	}
	*failed = 0;
	mean_r = tx_isp_awb_gw_div(p, sum_r, sum_w);
	mean_b = tx_isp_awb_gw_div(p, sum_b, sum_w);
	if (c->refine == 1) {
		unsigned int cr = (round + mean_r) >> f, cb = (round + mean_b) >> f;

		for (i = 0; i < n; ++i) {
			unsigned int rr = (round + red[i]) >> f, bb = (round + blue[i]) >> f;
			unsigned int dr = rr > cr ? rr - cr : cr - rr, db = bb > cb ? bb - cb : cb - bb;

			scratch[i] = tx_isp_awb_gw_dist_weight(c->lut, dr * dr + db * db) << f;
		}
		sum_r = sum_b = sum_w = 0;
		for (i = 0; i < n; ++i) {
			unsigned int sw = spatial[i] << p;

			sum_r += tx_isp_awb_gw_mul3(p, red[i], sw, scratch[i]);
			sum_b += tx_isp_awb_gw_mul3(p, blue[i], sw, scratch[i]);
			sum_w += tx_isp_awb_gw_mul(p, sw, scratch[i]);
		}
		if (!sum_w || !sum_r || !sum_b) {
			*failed = 1;
		} else {
			mean_r = tx_isp_awb_gw_div(p, sum_r, sum_w);
			mean_b = tx_isp_awb_gw_div(p, sum_b, sum_w);
		}
	}
	out[0] = mean_r;
	out[1] = mean_b;
	return 0;
}

/* (b - a) interpolation of the vendor ISPAWBInterpolation1/2 in the T41 form (t41_awb_ct_lerp) */
static inline unsigned int tx_isp_awb_gw_lerp(unsigned int p, unsigned int f, unsigned int x, unsigned int a,
					      unsigned int b, unsigned int left, unsigned int right, int table)
{
	unsigned int den = (b - a) << f, dist = x - (a << f), delta = right >= left ? right - left : left - right;
	unsigned int base = left;

	if (table) {
		delta <<= f;
		base <<= f;
	}
	delta = tx_isp_awb_gw_div(p, tx_isp_awb_gw_mul(p, delta, dist), den);
	return right >= left ? base + delta : base - delta;
}

/*
 * Colour temperature of (red, blue) on the calibrated 15 x 15 reciprocal-temperature mesh (axes
 * rising, mesh[row = blue index][col = red index]), as t41_awb_ct_calculate: inputs clamped to the
 * axes, bilinear inside, along one axis on the last knot, 5000 K for a zero mesh value.
 * Returns -1 (ct untouched) when the axes do not rise strictly.
 */
static inline int tx_isp_awb_gw_ct(const unsigned int *axis_r, const unsigned int *axis_b, const unsigned int *mesh,
				   unsigned int precision, unsigned int fraction, unsigned int red, unsigned int blue,
				   unsigned int *ct)
{
	unsigned int p = precision, f = fraction, ix = 0, iy = 0, i, a, b, mired;
	const unsigned int *m;

	if (!axis_r || !axis_b || !mesh || !ct || p > 31 || !f || f > 31)
		return -1;
	for (i = 0; i < 15; ++i)
		if (axis_r[i] > (~0U >> f) || axis_b[i] > (~0U >> f) ||
		    (i && (axis_r[i] <= axis_r[i - 1] || axis_b[i] <= axis_b[i - 1])))
			return -1;
	if (red < (axis_r[0] << f)) red = axis_r[0] << f;
	if (red > (axis_r[14] << f)) red = axis_r[14] << f;
	if (blue < (axis_b[0] << f)) blue = axis_b[0] << f;
	if (blue > (axis_b[14] << f)) blue = axis_b[14] << f;
	while (ix < 14 && red >= (axis_r[ix + 1] << f)) ++ix;
	while (iy < 14 && blue >= (axis_b[iy + 1] << f)) ++iy;
	m = mesh + iy * 15 + ix;
	if (ix == 14) {
		mired = iy == 14 ? m[0] << f :
			tx_isp_awb_gw_lerp(p, f, blue, axis_b[iy], axis_b[iy + 1], m[0], m[15], 1);
	} else {
		a = tx_isp_awb_gw_lerp(p, f, red, axis_r[ix], axis_r[ix + 1], m[0], m[1], 1);
		if (iy == 14) {
			mired = a;
		} else {
			b = tx_isp_awb_gw_lerp(p, f, red, axis_r[ix], axis_r[ix + 1], m[15], m[16], 1);
			mired = tx_isp_awb_gw_lerp(p, f, blue, axis_b[iy], axis_b[iy + 1], a, b, 0);
		}
	}
	*ct = mired ? ((1U << (f - 1)) + tx_isp_awb_gw_div(f, 1000000U << f, mired)) >> f : 5000;
	return 0;
}

#endif /* TX_ISP_AWB_GRAYWORLD_H */
