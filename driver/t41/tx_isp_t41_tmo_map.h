/* SPDX-License-Identifier: MIT */
#ifndef TX_ISP_T41_TMO_MAP_H
#define TX_ISP_T41_TMO_MAP_H

#ifdef __KERNEL__
#include <linux/string.h>
#else
#include <string.h>
#endif
#include "tx_isp_t41_tmo.h"
#include "tx_isp_t41_tmo_kernels.h"

#define T41_TMO_COLS 25U
#define T41_TMO_ROWS 15U
#define T41_TMO_TILES (T41_TMO_COLS * T41_TMO_ROWS)
#define T41_TMO_BINS 10U
#define T41_TMO_SAMPLES (T41_TMO_TILES * T41_TMO_BINS)
#define T41_TMO_LAST_ROW ((T41_TMO_ROWS - 1) * T41_TMO_COLS)

/* byte offsets in the TMO tuning block p (T41_TMO_PARAM_BYTES) */
#define T41_TMO_P_SPATIAL	0x230	/* 375 bytes: spatial kernel index per tile (0..10) */
#define T41_TMO_P_RANGE	0x3a7	/* 375 bytes: range kernel index per tile (0..14), directly behind */
#define T41_TMO_P_DIFF_X	0x1508	/* 8 u16: neighbourhood difference knots */
#define T41_TMO_P_DIFF_Y	0x1518	/* 8 u16: spatial kernel at the knots (Q6) */
#define T41_TMO_P_W_SHARE	0x1714	/* range kernel weights (Q4): dark / bright share, */
#define T41_TMO_P_W_COUNT	0x1715	/* ... bright-bin count, */
#define T41_TMO_P_W_LUMA	0x1716	/* ... mean luma */
#define T41_TMO_P_DARK_X	0x1717	/* 3 bytes: share of bins 0..6 in percent */
#define T41_TMO_P_BRIGHT_X	0x171a	/* 3 bytes: share of bins 8..9 in percent */
#define T41_TMO_P_DARK_Y	0x171d	/* 3 bytes */
#define T41_TMO_P_BRIGHT_Y	0x1720	/* 3 bytes */
#define T41_TMO_P_COUNT_X	0x1723	/* 3 bytes: number of bins above 150 pixels */
#define T41_TMO_P_COUNT_Y	0x172b	/* 3 bytes */
#define T41_TMO_P_LUMA_X	0x1733	/* 3 bytes: mean luma */
#define T41_TMO_P_LUMA_Y	0x1736	/* 3 bytes */
#define T41_TMO_P_MODE	0x1739	/* 0: tables from the bin, 1: constant kernels, 2: per-tile selection */
#define T41_TMO_P_RANGE_CONST	0x173a	/* mode 1 range kernel */
#define T41_TMO_P_SPATIAL_CONST	0x173b	/* mode 1 spatial kernel */
#define T41_TMO_P_FLOOR	0x173c	/* 1: no bin output below its identity value */
#define T41_TMO_P_RADIUS	0x1742	/* filter radius in tiles (0..4) */

/*
 * Kernel selection of stock tisp_tmo_fpga (tx-isp-t41.ko 4bf4e6fb 0x68990..
 * 0x6902c, the scalar part before the MXU3 filter; openimp #1268).  The
 * filter always reads the per-tile spatial / range kernel tables at
 * p[0x230 + tile] / p[0x3a7 + tile]; the mode byte p[0x1739] only decides how
 * they are filled first, in place:
 *  - mode 2: per inner tile (rows 1..13, cols 1..23) from its histogram:
 *    share of bins 0..6 and of bins 8..9 (percent), the number of bins with
 *    more than 150 pixels, the mean luma (Q12) and the sum of the absolute
 *    count differences to the 3x3 neighbourhood (>> 6), each mapped through
 *    a piecewise-linear table of the bin; the border rows / columns copy the
 *    next inner row / column;
 *  - mode 1: every tile gets the constant kernels p[0x173b] / p[0x173a];
 *  - any other mode: the tables are left as the bin holds them.
 * tisp_tmo_interplate is a signed (x1 - x0) division, as stock.  Not
 * defined by stock and not modelled: a value inside the range of a
 * non-monotonic table that hits no segment (stock keeps a stale register;
 * here the last value of that table), x1 == x0 (stock divides by 0; here
 * y0) and a zero histogram total (stock divides by 0; here both shares 0).
 */
static inline int t41_tmo_lerp(int x0, int x1, int y0, int y1, int x)
{
	int dx = x1 - x0;

	if (!dx)
		return y0;	/* vendor: div by 0, unpredictable */
	return (dx * y0 + (y1 - y0) * (x - x0) + (dx >> 1)) / dx;
}

/* 3-point table: below t[0] -> v[0]; t[0] <= x < t[1] and t[1] <= x < t[2] interpolate; else v[2] */
static inline unsigned int t41_tmo_sel3(const unsigned char *t, const unsigned char *v, unsigned int x)
{
	if (x < t[0])
		return v[0];
	if (x < t[1])
		return (unsigned int)t41_tmo_lerp(t[0], t[1], v[0], v[1], (int)x) & 0xff;
	if (x < t[2])
		return (unsigned int)t41_tmo_lerp(t[1], t[2], v[1], v[2], (int)x) & 0xff;
	return v[2];
}

static inline void t41_tmo_select_kernels(unsigned char *p, unsigned int shift,
		const unsigned int *sums, const unsigned int *counts)
{
	unsigned int row, col, i, nb = 0, k5 = 0;

	if (p[T41_TMO_P_MODE] == 1) {
		for (i = 0; i < T41_TMO_TILES; ++i) {
			p[T41_TMO_P_SPATIAL + i] = p[T41_TMO_P_SPATIAL_CONST];
			p[T41_TMO_P_RANGE + i] = p[T41_TMO_P_RANGE_CONST];
		}
		return;
	}
	if (p[T41_TMO_P_MODE] != 2)
		return;
	for (row = 1; row < T41_TMO_ROWS - 1; ++row) {
		for (col = 1; col < T41_TMO_COLS - 1; ++col) {
			unsigned int tile = row * T41_TMO_COLS + col;
			const unsigned int *c = counts + tile * T41_TMO_BINS;
			const unsigned int *sm = sums + tile * T41_TMO_BINS;
			unsigned int lum = 0, diff = 0, lo = 0, hi = 0, total;
			unsigned int pct_lo = 0, pct_hi = 0, k1, k2, k4;
			unsigned int bin, n = 0;
			int dy, dx;

			for (bin = 0; bin < T41_TMO_BINS; ++bin) {
				unsigned int v = c[bin], v16 = v & 0xffff;

				lum += (bin * 819U * v + (sm[bin] << 9)) >> shift;
				if (v16 > 150)
					n = (n + 1) & 0xff;
				for (dy = -1; dy <= 1; ++dy)
					for (dx = -1; dx <= 1; ++dx) {
						unsigned int o = counts[(tile + dy * (int)T41_TMO_COLS + dx) *
									T41_TMO_BINS + bin] & 0xffff;

						diff += (o > v16 ? o - v16 : v16 - o) & 0xffff;
					}
				if (bin <= 6)
					lo += v16;
				else if (bin >= 8)
					hi += v16;
			}
			lum >>= 12;
			diff >>= 6;
			lo &= 0xffff;
			hi &= 0xffff;
			total = (lo + hi + (c[7] & 0xffff)) & 0xffff;
			if (total) {
				pct_lo = lo * 100 / total;
				pct_hi = hi * 100 / total;
			}
			k1 = t41_tmo_sel3(p + T41_TMO_P_DARK_X, p + T41_TMO_P_DARK_Y, pct_lo & 0xff);
			k2 = t41_tmo_sel3(p + T41_TMO_P_BRIGHT_X, p + T41_TMO_P_BRIGHT_Y, pct_hi & 0xff);
			/* bright-bin count: two segments, every matching segment interpolates */
			if (n < p[T41_TMO_P_COUNT_X]) {
				nb = p[T41_TMO_P_COUNT_Y];
			} else if (n >= p[T41_TMO_P_COUNT_X + 2]) {
				nb = p[T41_TMO_P_COUNT_Y + 2];
			} else {
				for (i = 0; i < 2; ++i)
					if (p[T41_TMO_P_COUNT_X + i] <= n && n < p[T41_TMO_P_COUNT_X + 1 + i])
						nb = (unsigned int)t41_tmo_lerp(p[T41_TMO_P_COUNT_X + i], p[T41_TMO_P_COUNT_X + 1 + i],
								p[T41_TMO_P_COUNT_Y + i], p[T41_TMO_P_COUNT_Y + 1 + i], (int)n) & 0xff;
			}
			/* luma: x <= t0 -> v0, t0 < x <= t1 / t1 < x <= t2 interpolate, else v2 */
			if (lum <= p[T41_TMO_P_LUMA_X])
				k4 = p[T41_TMO_P_LUMA_Y];
			else if (lum <= p[T41_TMO_P_LUMA_X + 1])
				k4 = (unsigned int)t41_tmo_lerp(p[T41_TMO_P_LUMA_X], p[T41_TMO_P_LUMA_X + 1], p[T41_TMO_P_LUMA_Y], p[T41_TMO_P_LUMA_Y + 1], (int)lum) & 0xff;
			else if (lum <= p[T41_TMO_P_LUMA_X + 2])
				k4 = (unsigned int)t41_tmo_lerp(p[T41_TMO_P_LUMA_X + 1], p[T41_TMO_P_LUMA_X + 2], p[T41_TMO_P_LUMA_Y + 1], p[T41_TMO_P_LUMA_Y + 2], (int)lum) & 0xff;
			else
				k4 = p[T41_TMO_P_LUMA_Y + 2];
			/* neighbourhood difference: 8-point u16 table, values Q6 (x & 0x3fff) */
			{
				const unsigned char *tx = p + T41_TMO_P_DIFF_X, *ty = p + T41_TMO_P_DIFF_Y;
#define T41_TMO_U16(b, k) ((unsigned int)(b)[2 * (k)] | (unsigned int)(b)[2 * (k) + 1] << 8)
				if (diff < T41_TMO_U16(tx, 0)) {
					k5 = (T41_TMO_U16(ty, 0) & 0x3fff) >> 6;
				} else if (diff >= T41_TMO_U16(tx, 7)) {
					k5 = (T41_TMO_U16(ty, 7) & 0x3fff) >> 6;
				} else {
					for (i = 0; i < 7; ++i)
						if (T41_TMO_U16(tx, i) <= diff && diff < T41_TMO_U16(tx, i + 1))
							k5 = (unsigned int)((t41_tmo_lerp((int)T41_TMO_U16(tx, i),
								(int)T41_TMO_U16(tx, i + 1), (int)T41_TMO_U16(ty, i),
								(int)T41_TMO_U16(ty, i + 1), (int)diff) + 0x20) / 0x40) & 0xff;
				}
#undef T41_TMO_U16
			}
			p[T41_TMO_P_SPATIAL + tile] = (unsigned char)k5;
			p[T41_TMO_P_RANGE + tile] = (unsigned char)((p[T41_TMO_P_W_COUNT] * nb + p[T41_TMO_P_W_SHARE] * ((k1 + k2 + 8) >> 4) +
							   p[T41_TMO_P_W_LUMA] * k4 + 8) >> 4);
		}
	}
	for (i = 0; i < T41_TMO_COLS; ++i) {
		unsigned char *q = p + T41_TMO_P_SPATIAL + i;

		q[0] = q[T41_TMO_COLS];
		q[T41_TMO_TILES] = q[T41_TMO_TILES + T41_TMO_COLS];
		q[T41_TMO_LAST_ROW] = q[T41_TMO_LAST_ROW - T41_TMO_COLS];
		q[T41_TMO_TILES + T41_TMO_LAST_ROW] = q[T41_TMO_TILES + T41_TMO_LAST_ROW - T41_TMO_COLS];
	}
	for (i = 0; i < T41_TMO_ROWS; ++i) {
		unsigned char *q = p + T41_TMO_P_SPATIAL + i * T41_TMO_COLS;

		q[0] = q[1];
		q[T41_TMO_TILES] = q[T41_TMO_TILES + 1];
		q[T41_TMO_COLS - 1] = q[T41_TMO_COLS - 2];
		q[T41_TMO_TILES + T41_TMO_COLS - 1] = q[T41_TMO_TILES + T41_TMO_COLS - 2];
	}
}

/* ISA-scalar translation of the H20250310a local histogram filter. Input
 * is tile-major, output is bin-major. All Q shifts, lane-width truncations,
 * zero padding and temporal rounding are deliberate. No sensor identity or
 * captured output is involved. Callers own serialization / complete frames.
 * Modes 0/1 select spatial/range kernels from calibration; mode 2 uses the
 * tables t41_tmo_select_kernels() filled (stock tisp_tmo_fpga, #1268).
 */
static inline int t41_tmo_map(const unsigned char *p, unsigned int bytes,
		unsigned int shift, const unsigned int *sums,
		const unsigned int *counts, const unsigned int *previous,
		int first_frame, unsigned int *out)
{
	unsigned int tile, bin, radius, mode;
	if (!p || bytes != T41_TMO_PARAM_BYTES || !sums || !counts ||
	    !previous || !out || out == sums || out == counts ||
	    shift > 9 || p[T41_TMO_P_RADIUS] > 4 || p[T41_TMO_P_MODE] > 2 || p[T41_TMO_P_FLOOR] > 1)
		return -1;
	radius = p[T41_TMO_P_RADIUS];
	mode = p[T41_TMO_P_MODE] == 1;	/* 2: tables filled by t41_tmo_select_kernels (#1268) */
	if (mode == 1 && (p[T41_TMO_P_SPATIAL_CONST] > 10 || p[T41_TMO_P_RANGE_CONST] > 14))
		return -1;
	for (tile = 0; tile < T41_TMO_TILES; ++tile) {
		if (!mode && (p[T41_TMO_P_SPATIAL + tile] > 10 || p[T41_TMO_P_RANGE + tile] > 14))
			return -1;
	}
	for (tile = 0; tile < T41_TMO_SAMPLES; ++tile) {
		if (sums[tile] > 65535 || counts[tile] > 65535 ||
		    (!first_frame && previous[tile] > 4095))
			return -1;
	}
	for (tile = 0; tile < T41_TMO_TILES; ++tile) {
		unsigned int n[T41_TMO_BINS] = { 0 };
		unsigned int s[T41_TMO_BINS] = { 0 };
		unsigned int sk = mode ? p[T41_TMO_P_SPATIAL_CONST] : p[T41_TMO_P_SPATIAL + tile];
		unsigned int rk = mode ? p[T41_TMO_P_RANGE_CONST] : p[T41_TMO_P_RANGE + tile];
		unsigned int extra = radius == 4 ? 2 : 0;
		int row = tile / T41_TMO_COLS, col = tile % T41_TMO_COLS;
		int dy, dx;
		for (dy = -(int)radius; dy <= (int)radius; ++dy) {
			int y = row + dy;
			if (y < 0 || y >= (int)T41_TMO_ROWS)
				continue;
			for (dx = -(int)radius; dx <= (int)radius; ++dx) {
				int x = col + dx;
				unsigned int ax = dx < 0 ? -dx : dx;
				unsigned int ay = dy < 0 ? -dy : dy;
				unsigned int weight, src, swap;
				if (x < 0 || x >= (int)T41_TMO_COLS)
					continue;
				if (ax > ay) { swap = ax; ax = ay; ay = swap; }
				weight = t41_tmo_spatial_kernels[sk][ay * (ay + 1) / 2 + ax];
				if (!weight)
					continue;
				src = (y * T41_TMO_COLS + x) * T41_TMO_BINS;
				for (bin = 0; bin < T41_TMO_BINS; ++bin) {
					unsigned int count = counts[src + bin];
					unsigned int luma = ((sums[src + bin] << 9) +
						count * (819U * bin)) >> shift;
					n[bin] += weight * count;
					s[bin] += (weight * luma) >> extra;
				}
			}
		}
		for (bin = 0; bin < T41_TMO_BINS; ++bin) {
			n[bin] >>= 8;
			s[bin] >>= 10 - extra;
		}
		for (bin = 0; bin < T41_TMO_BINS; ++bin) {
			unsigned long long numerator = 0, denominator = 0;
			unsigned int value, divisor, index = bin * T41_TMO_TILES + tile;
			int k;
			for (k = -2; k <= 2; ++k) {
				int b = (int)bin + k;
				unsigned int w = t41_tmo_range_kernels[rk][k < 0 ? -k : k];
				if (b < 0 || b >= (int)T41_TMO_BINS)
					continue;
				numerator += (w * s[b]) >> 1;
				denominator += w * n[b];
			}
			divisor = (unsigned int)(denominator >> (shift + 5));
			if (!divisor)
				divisor = 1;
			value = (((unsigned int)(numerator >> 2) / divisor) >> 1) & 32767;
			if (p[T41_TMO_P_FLOOR]) {
				unsigned int floor = (bin * 4095 + 5) / 10;
				if (value < floor)
					value = floor;
			}
			if (value > 4095)
				value = 4095;
			if (!first_frame)
				value = (previous[index] * 15 + value) >> 4;
			out[index] = value;
		}
	}
	return 0;
}


/*
 * Same result as t41_tmo_map(), bit for bit, with fewer operations per
 * frame (no SIMD; stock tisp_tmo_fpga uses MXU for the same filter).
 *
 * - The spatial weight depends only on (|dx|, |dy|). Values at +-dx are
 *   first added into horizontal pair sums, so a tile needs (2r+1)*(r+1)
 *   products instead of (2r+1)^2. In 32-bit unsigned arithmetic
 *   w*a + w*b == w*(a+b) also holds after wrap-around, as the reference
 *   sums wrap too.
 * - Luma is computed once per cell, not once per tile/neighbour pair, and
 *   zero padding replaces the bounds checks.
 * - Radius 4 shifts every luma product (extra = 2) before summing. While
 *   no product w*l overflows, (w*l)>>2 == w*(l>>2) + (w*(l&3))>>2, so the
 *   pair sums carry l>>2 and the two low-bit pairs pick a precomputed
 *   correction. If a product could overflow (only for shift < 5), the
 *   reference loop runs instead.
 */
#define T41_TMO_PAD 4U
#define T41_TMO_PW (T41_TMO_COLS + 2U * T41_TMO_PAD)
#define T41_TMO_PH (T41_TMO_ROWS + 2U * T41_TMO_PAD)
#define T41_TMO_KERNELS 11U

/* Spatial weight for offsets (ax, ay); the kernel table is indexed by the
 * sorted pair. */
static inline unsigned int t41_tmo_spatial_weight(unsigned int sk,
		unsigned int ax, unsigned int ay)
{
	unsigned int lo = ax < ay ? ax : ay, hi = ax < ay ? ay : ax;

	return t41_tmo_spatial_kernels[sk][hi * (hi + 1) / 2 + lo];
}

struct t41_tmo_map_scratch {
	unsigned int c[T41_TMO_PH][T41_TMO_PW][T41_TMO_BINS];
	unsigned int l[T41_TMO_PH][T41_TMO_PW][T41_TMO_BINS];
	unsigned char q[T41_TMO_PH][T41_TMO_PW][T41_TMO_BINS];
	unsigned int w[T41_TMO_KERNELS][T41_TMO_PAD + 1][T41_TMO_PAD + 1];
	unsigned short fq[T41_TMO_KERNELS][T41_TMO_PAD + 1][T41_TMO_PAD + 1][16];
};

static inline int t41_tmo_map_fast(const unsigned char *p, unsigned int bytes,
		unsigned int shift, const unsigned int *sums,
		const unsigned int *counts, const unsigned int *previous,
		int first_frame, unsigned int *out,
		struct t41_tmo_map_scratch *ws)
{
	unsigned int tile, bin, radius, mode, extra, a, ay, x, y, k;
	if (!p || bytes != T41_TMO_PARAM_BYTES || !sums || !counts ||
	    !previous || !out || out == sums || out == counts || !ws ||
	    shift > 9 || p[T41_TMO_P_RADIUS] > 4 || p[T41_TMO_P_MODE] > 2 || p[T41_TMO_P_FLOOR] > 1)
		return -1;
	radius = p[T41_TMO_P_RADIUS];
	mode = p[T41_TMO_P_MODE] == 1;	/* 2: tables filled by t41_tmo_select_kernels (#1268) */
	extra = radius == 4 ? 2 : 0;
	if (mode == 1 && (p[T41_TMO_P_SPATIAL_CONST] > 10 || p[T41_TMO_P_RANGE_CONST] > 14))
		return -1;
	for (tile = 0; tile < T41_TMO_TILES; ++tile) {
		if (!mode && (p[T41_TMO_P_SPATIAL + tile] > 10 || p[T41_TMO_P_RANGE + tile] > 14))
			return -1;
	}
	for (tile = 0; tile < T41_TMO_SAMPLES; ++tile) {
		if (sums[tile] > 65535 || counts[tile] > 65535 ||
		    (!first_frame && previous[tile] > 4095))
			return -1;
	}
	/* Largest luma is ((65535 << 9) + 65535 * 7371) >> shift; times 255
	 * it stays below 2^32 for shift >= 5. */
	if (extra && shift < 5)
		return t41_tmo_map(p, bytes, shift, sums, counts, previous,
				   first_frame, out);
	for (k = 0; k < T41_TMO_KERNELS; ++k) {
		for (a = 0; a <= T41_TMO_PAD; ++a) {
			for (ay = 0; ay <= T41_TMO_PAD; ++ay) {
				unsigned int lo = a < ay ? a : ay, hi = a < ay ? ay : a;
				unsigned int w = t41_tmo_spatial_kernels[k][hi * (hi + 1) / 2 + lo];
				unsigned int r1, r2;

				ws->w[k][a][ay] = w;
				if (extra)
					for (r1 = 0; r1 < 4; ++r1)
						for (r2 = 0; r2 < 4; ++r2)
							ws->fq[k][a][ay][r1 * 4 + r2] =
								((w * r1) >> 2) + ((w * r2) >> 2);
			}
		}
	}
	memset(ws->c, 0, sizeof(ws->c));
	memset(ws->l, 0, sizeof(ws->l));
	memset(ws->q, 0, sizeof(ws->q));
	for (y = 0; y < T41_TMO_ROWS; ++y) {
		for (x = 0; x < T41_TMO_COLS; ++x) {
			unsigned int src = (y * T41_TMO_COLS + x) * T41_TMO_BINS;
			unsigned int *cd = ws->c[y + T41_TMO_PAD][x + T41_TMO_PAD];
			unsigned int *ld = ws->l[y + T41_TMO_PAD][x + T41_TMO_PAD];
			unsigned char *qd = ws->q[y + T41_TMO_PAD][x + T41_TMO_PAD];

			for (bin = 0; bin < T41_TMO_BINS; ++bin) {
				unsigned int count = counts[src + bin];
				unsigned int luma = ((sums[src + bin] << 9) +
						     count * (819U * bin)) >> shift;

				cd[bin] = count;
				if (extra) {
					ld[bin] = luma >> 2;
					qd[bin] = luma & 3;
				} else {
					ld[bin] = luma;
				}
			}
		}
	}
	for (tile = 0; tile < T41_TMO_TILES; ++tile) {
		unsigned int rk = mode ? p[T41_TMO_P_RANGE_CONST] : p[T41_TMO_P_RANGE + tile];
		unsigned int sk = mode ? p[T41_TMO_P_SPATIAL_CONST] : p[T41_TMO_P_SPATIAL + tile];
		unsigned int row = tile / T41_TMO_COLS, col = tile % T41_TMO_COLS;
		unsigned int n[T41_TMO_BINS] = { 0 }, sm[T41_TMO_BINS] = { 0 };
		int dy;

		for (dy = -(int)radius; dy <= (int)radius; ++dy) {
			unsigned int py = row + T41_TMO_PAD + dy;

			ay = dy < 0 ? -dy : dy;
			for (a = 0; a <= radius; ++a) {
				unsigned int w = ws->w[sk][a][ay];
				unsigned int pl = col + T41_TMO_PAD - a, pr = col + T41_TMO_PAD + a;
				const unsigned int *cl = ws->c[py][pl], *cr = ws->c[py][pr];
				const unsigned int *ll = ws->l[py][pl], *lr = ws->l[py][pr];

				if (!w)
					continue;
				if (!a) {
					for (bin = 0; bin < T41_TMO_BINS; ++bin) {
						n[bin] += w * cl[bin];
						sm[bin] += w * ll[bin];
					}
				} else {
					for (bin = 0; bin < T41_TMO_BINS; ++bin) {
						n[bin] += w * (cl[bin] + cr[bin]);
						sm[bin] += w * (ll[bin] + lr[bin]);
					}
				}
				if (extra) {
					const unsigned short *fq = ws->fq[sk][a][ay];
					const unsigned char *ql = ws->q[py][pl], *qr = ws->q[py][pr];

					if (!a)
						for (bin = 0; bin < T41_TMO_BINS; ++bin)
							sm[bin] += fq[ql[bin] * 4];
					else
						for (bin = 0; bin < T41_TMO_BINS; ++bin)
							sm[bin] += fq[ql[bin] * 4 + qr[bin]];
				}
			}
		}
		for (bin = 0; bin < T41_TMO_BINS; ++bin) {
			n[bin] >>= 8;
			sm[bin] >>= 10 - extra;
		}
		for (bin = 0; bin < T41_TMO_BINS; ++bin) {
			unsigned long long numerator = 0, denominator = 0;
			unsigned int value, divisor, index = bin * T41_TMO_TILES + tile;
			int kk;
			for (kk = -2; kk <= 2; ++kk) {
				int b = (int)bin + kk;
				unsigned int w = t41_tmo_range_kernels[rk][kk < 0 ? -kk : kk];
				if (b < 0 || b >= (int)T41_TMO_BINS)
					continue;
				numerator += (w * sm[b]) >> 1;
				denominator += w * n[b];
			}
			divisor = (unsigned int)(denominator >> (shift + 5));
			if (!divisor)
				divisor = 1;
			value = (((unsigned int)(numerator >> 2) / divisor) >> 1) & 32767;
			if (p[T41_TMO_P_FLOOR]) {
				unsigned int floor = (bin * 4095 + 5) / 10;
				if (value < floor)
					value = floor;
			}
			if (value > 4095)
				value = 4095;
			if (!first_frame)
				value = (previous[index] * 15 + value) >> 4;
			out[index] = value;
		}
	}
	return 0;
}

#endif
