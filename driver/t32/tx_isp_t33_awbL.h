/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) AWB long algorithm: tisp_t33_awb_long_alogrithm and tisp_t33_awb_sat_weight, on raw
 * byte blocks (the AWB parameter section "par", the run state "st", the history block "hist" and the
 * statistics buffer).  The helpers the vendor code calls (register read, fixed point multiply / divide,
 * the MXU bracket and the colour temperature detection) come in through t33_awbL_ops.
 *
 * Statistics buffer: 28 byte zones, fields from +8 (the first 8 bytes are the head with the tag), a row
 * of an odd column count padded by 4 bytes; the buffer is 29696 bytes, index from register 0x1608c.
 */
#ifndef TX_ISP_T33_AWBL_H
#define TX_ISP_T33_AWBL_H

#include "tx_isp_t33_blk.h"
#ifdef __KERNEL__
#include <linux/string.h>
#else
#include <string.h>
#endif

struct t33_awbL_ops {
	u32 (*reg_read)(u32 reg);					/* system_reg_read */
	u32 (*mult)(u32 bits, u32 a, u32 b);				/* fix_point_mult2_32 */
	unsigned long long (*div)(u32 bits, unsigned long long num, unsigned long long den);	/* fix_point_div */
	void (*mxu_begin)(u32 mask);					/* kernel_mxu_begin_partial */
	void (*ct_detect)(u8 *d, u32 *rb, u32 *flag);			/* tisp_awb_ct_detect_simd_3 */
	void (*mxu_end)(void);						/* kernel_mxu_end */
};

#define T33_AWBL_RA	9517U	/* word index of the three 15 entry rings in the state */
#define T33_AWBL_RB	9532U
#define T33_AWBL_RC	9547U

/*
 * The fields of the AWB section the long algorithm uses.  The section has the T32 field offsets: these are the
 * members of struct t32_awb_par (tx_isp_t32_awb.h, our names; the vendor module has none).
 */
enum {
	T33_AWBL_P_SAT_THR = 4,
	T33_AWBL_P_LG_CNT_A = 8,	/* 1 while a gain transition runs, 0 = settled (no transition) */
	T33_AWBL_P_LG_CNT_B = 12,	/* frames since the last big change */
	T33_AWBL_P_LG_GR = 16,		/* current red / blue gain */
	T33_AWBL_P_LG_GB = 20,
	T33_AWBL_P_WB_R = 24,		/* measured red / blue balance */
	T33_AWBL_P_WB_B = 28,
	T33_AWBL_P_CT = 44,
	T33_AWBL_P_CAL_R = 52,
	T33_AWBL_P_CAL_B = 56,
	T33_AWBL_P_ZONES_H = 3186,	/* zone grid: rows, columns */
	T33_AWBL_P_ZONES_W = 3190,
	T33_AWBL_P_LG_DIM_A = 3290,	/* their product: the divisor of the zone shares */
	T33_AWBL_P_LG_DIM_B = 3292,
	T33_AWBL_P_FP_SHIFT = 3306,
	T33_AWBL_P_OUT_SHIFT = 3308,
	T33_AWBL_P_LG_WIN = 3310,	/* smoothing window over the last 15 detections */
	T33_AWBL_P_LG_RESTART = 3312,	/* in a transition (LG_CNT_A != 0): gain change above which it restarts with the new gains */
	T33_AWBL_P_LG_SMALL = 3314,	/* settled (LG_CNT_A == 0): gain change up to which it stays settled, above it a transition starts */
	T33_AWBL_P_LG_STILL = 3316,	/* change of the zone means below which the picture is still */
	T33_AWBL_P_SAT_MODE = 3438,
};

/*
 * One 28 byte zone of the statistics buffer: group 1 (all quads) and group 0 (the white ones), each the red sum,
 * the divisor and the blue sum (words) and a count (halfword); the T32 names n_r / den / n_b / w.
 */
enum {
	T33_AWBL_Z_G1_R = 8,
	T33_AWBL_Z_G1_DEN = 12,
	T33_AWBL_Z_G1_B = 16,
	T33_AWBL_Z_G0_R = 20,
	T33_AWBL_Z_G0_DEN = 24,
	T33_AWBL_Z_G0_B = 28,
	T33_AWBL_Z_G1_N = 32,
	T33_AWBL_Z_G0_N = 34,
};

/*
 * The run state (T33 layout; names of struct t32_awb_state where it has the member).  Word tables of 32 zones
 * per row at word 0: red / blue ratio of group 0, of group 1, the two counts (1024 words each); bytes below.
 */
enum {
	T33_AWBL_W_RAW = 7450,		/* word index: the uncalibrated red / blue ratios of group 0 */
	T33_AWBL_W_SHARE = 16662,	/* word index: red sum, divisor, blue sum of group 1 per count */
	T33_AWBL_ST_LG_HAVE = 0x94a8,	/* byte: 1 = the rings hold a history */
	T33_AWBL_ST_LG_CALM = 0x94b0,	/* byte: 1 = the last frame changed nothing */
	T33_AWBL_ST_UPDATE_MODE = 0x10438,	/* word: the bytes update (0) and mode (2) */
	T33_AWBL_ST_AVG_R = 0x10444,	/* halfwords: mean ratios of the frame, ... */
	T33_AWBL_ST_AVG_B = 0x10446,
	T33_AWBL_ST_PREV_R = 0x10448,	/* ... of the frame before, ... */
	T33_AWBL_ST_PREV_B = 0x1044a,
	T33_AWBL_ST_REF_R = 0x1044c,	/* ... of the last frame that ran the detection */
	T33_AWBL_ST_REF_B = 0x1044e,
};

/* the history block: the group 0 ratios per zone (halfwords), their means and 0x10000 / mean */
enum {
	T33_AWBL_H_ZR = 150,
	T33_AWBL_H_ZB = 2198,
	T33_AWBL_H_AVG_R = 4278,
	T33_AWBL_H_AVG_B = 4280,
	T33_AWBL_H_INV_R = 4286,
	T33_AWBL_H_INV_B = 4288,
};

/*
 * Word access to the byte blocks at any alignment, as loads / stores in line.  Not memcpy: the kernel build is
 * -ffreestanding, where a 4 byte memcpy is a real call (about 7000 of them per AWB frame, openimp #1322).
 */
struct t33_aL_u32 { u32 v; } __attribute__((packed, may_alias));
struct t33_aL_u16 { u16 v; } __attribute__((packed, may_alias));

static inline u32 t33_aL_r32(const u8 *p, u32 off)
{
	return ((const struct t33_aL_u32 *)(p + off))->v;
}

static inline u32 t33_aL_r16(const u8 *p, u32 off)
{
	return ((const struct t33_aL_u16 *)(p + off))->v;
}

static inline void t33_aL_w32(u8 *p, u32 off, u32 v)
{
	((struct t33_aL_u32 *)(p + off))->v = v;
}

static inline void t33_aL_w16(u8 *p, u32 off, u32 v)
{
	((struct t33_aL_u16 *)(p + off))->v = (u16)v;
}

static inline u32 t33_aL_sr(const u8 *st, u32 i)
{
	return t33_aL_r32(st, 4 * i);
}

static inline void t33_aL_sw(u8 *st, u32 i, u32 v)
{
	t33_aL_w32(st, 4 * i, v);
}

/* start of the zones of a row: rows of an odd column count carry 4 pad bytes each */
static inline const u8 *t33_aL_zrow(const u8 *data, u32 cols, u32 row)
{
	return data + ((cols & 1) ? 4 * row : 0);
}

static inline u32 t33_aL_absd(u32 a, u32 b)
{
	return a < b ? b - a : a - b;
}

/* tisp_t33_awb_sat_weight: out[row * 32 + col] = saturation weight of the zone; wt the two channel weights */
static inline void t33_awbL_sat_weight(const struct t33_awbL_ops *o, const u8 *par, const u8 *buf, u8 *out,
				       const u32 *wt)
{
	const u32 rows = t33_aL_r16(par, T33_AWBL_P_ZONES_H), cols = t33_aL_r16(par, T33_AWBL_P_ZONES_W);
	const u32 lim = t33_aL_r32(par, T33_AWBL_P_SAT_THR), sh = t33_aL_r16(par, T33_AWBL_P_FP_SHIFT) & 31;
	u32 idx, row, col, rowz = 0, off = 0, zone;

	idx = o->reg_read(0x1608c) & 3;
	for (row = 0; row < rows; row++) {
		const u8 *zb = buf + idx * 29696U + ((cols & 1) ? 4 * row : 0);

		zone = rowz;
		for (col = 0; col < cols; col++) {
			const u8 *r = zb + ((zone + off) & 0xffff) * 28;
			u32 wg = t33_aL_r32(r, 24), v = 1;

			if (wg && lim < t33_aL_r16(r, 34)) {
				u32 a = (t33_aL_r32(r, 20) * wt[0]) >> sh;
				u32 b = (t33_aL_r32(r, 28) * wt[1]) >> sh;
				u32 mn = a < b ? a : b;
				u32 den;

				if (wg < mn)
					mn = wg;
				if (mn) {
					mn <<= sh;
					if (t33_aL_r16(par, T33_AWBL_P_SAT_MODE) == 1) {
						u32 mx = a > b ? a : b;

						den = wg > mx ? wg : mx;
					} else {
						den = (a + b + wg) / 3;
					}
					v = mn / den;
				}
			}
			t33_aL_w32(out, 4 * zone, v);
			zone = (zone + 1) & 0xffff;
		}
		rowz = (rowz + 32) & 0xffff;
		off = (off + ((cols - 32) & 0xffff)) & 0xffff;
	}
}

/*
 * openimp #1649 awb_sat_weight 3 / 4 on T33 (beyond vendor): tisp_t33_awb_sat_weight in white-balanced space, the
 * T32 rule (t32_awb_sat_weight_wb).  The vendor weighs the RAW white sums (wt = one): a neutral grey under warm
 * light gets the weight of a saturated colour.  Here R and B are scaled by the applied gains of the previous frame
 * (gain[0] / gain[1], Q8: 256 = 1x = the G gain) in 64 bit.  Zone choice, the weight 1 of a skipped zone, the bank
 * (0x1608c) and the min / max (word 3438 = 1) and min / mean rules are the vendor's.
 * t33_awbL_sat_wb: the two gains while the driver asks for it for this frame; 0 = vendor (the oracle builds).
 */
#ifdef __KERNEL__
#include <linux/math64.h>
#define t33_aL_div64(a, b)	div64_u64((a), (b))
#else
#define t33_aL_div64(a, b)	((a) / (b))
#endif
static u32 t33_awbL_sat_wb[2];

static inline void t33_awbL_sat_weight_wb(const struct t33_awbL_ops *o, const u8 *par, const u8 *buf, u8 *out,
					  const u32 *gain)
{
	const u32 rows = t33_aL_r16(par, T33_AWBL_P_ZONES_H), cols = t33_aL_r16(par, T33_AWBL_P_ZONES_W);
	const u32 lim = t33_aL_r32(par, T33_AWBL_P_SAT_THR), sh = t33_aL_r16(par, T33_AWBL_P_FP_SHIFT) & 31;
	const unsigned long long gr = gain[0] ? gain[0] : 256, gb = gain[1] ? gain[1] : 256;
	u32 idx, row, col;

	idx = o->reg_read(0x1608c) & 3;
	for (row = 0; row < rows; row++) {
		const u8 *zb = buf + idx * 29696U + ((cols & 1) ? 4 * row : 0) + row * cols * 28;

		for (col = 0; col < cols; col++) {
			const u8 *r = zb + col * 28;
			unsigned long long wg = t33_aL_r32(r, 24), v = 1;

			if (wg && lim < t33_aL_r16(r, 34)) {
				unsigned long long a = (t33_aL_r32(r, 20) * gr) >> 8;
				unsigned long long b = (t33_aL_r32(r, 28) * gb) >> 8;
				unsigned long long mn = a < b ? a : b, den;

				if (wg < mn)
					mn = wg;
				if (mn) {
					if (t33_aL_r16(par, T33_AWBL_P_SAT_MODE) == 1) {
						den = a > b ? a : b;
						if (den < wg)
							den = wg;
					} else {
						den = t33_aL_div64(a + b + wg, 3);
					}
					v = den ? t33_aL_div64(mn << sh, den) : 0xffffffffULL;
					if (v > 0xffffffffULL)
						v = 0xffffffffULL;
				}
			}
			t33_aL_w32(out, 4 * (row * 32 + col), (u32)v);
		}
	}
}

/* tisp_t33_awb_long_alogrithm; d the ct detection context, drops the counter word (awbInfo + 20) */
static inline void t33_awbL_long(const struct t33_awbL_ops *o, u8 *d, u8 *par, u8 *st, u8 *hist, u8 *drops,
				 const u8 *buf, u32 num)
{
	const u32 rows = t33_aL_r16(par, T33_AWBL_P_ZONES_H), cols = t33_aL_r16(par, T33_AWBL_P_ZONES_W);
	const u32 sh = t33_aL_r16(par, T33_AWBL_P_FP_SHIFT), sh2 = t33_aL_r16(par, T33_AWBL_P_OUT_SHIFT);
	const u32 lim = t33_aL_r32(par, T33_AWBL_P_SAT_THR), cnt_a = t33_aL_r32(par, T33_AWBL_P_LG_CNT_A), cnt_b = t33_aL_r32(par, T33_AWBL_P_LG_CNT_B);
	const u32 gr0 = t33_aL_r32(par, T33_AWBL_P_LG_GR), gb0 = t33_aL_r32(par, T33_AWBL_P_LG_GB);
	const u32 wr0 = t33_aL_r32(par, T33_AWBL_P_WB_R), wb0 = t33_aL_r32(par, T33_AWBL_P_WB_B);
	const u32 th_restart = t33_aL_r16(par, T33_AWBL_P_LG_RESTART), th_small = t33_aL_r16(par, T33_AWBL_P_LG_SMALL), th_still = t33_aL_r16(par, T33_AWBL_P_LG_STILL);
	const u32 one = 1U << (sh & 31), shl = (sh - 10) & 31;
	const u32 area = (t33_aL_r16(par, T33_AWBL_P_LG_DIM_A) * t33_aL_r16(par, T33_AWBL_P_LG_DIM_B)) & 0xffff;
	const u8 *data = buf + num * 29696U, *zb, *z;
	const u32 tag = t33_aL_r16(data, 0);
	u32 wt[2], rb[2], flag[2], cal_r, cal_b, row, col, rowbase, zi1, cntr, cntb, sumr, sumb, win, k, have;
	u32 zr, zo, ws, sa, sb, sc, g1, g2, half, sum, toff, avg, vi;
	unsigned long long d1, d2;
	int round;

	wt[0] = wt[1] = rb[0] = rb[1] = one;
	flag[0] = flag[1] = 0;
	cal_r = o->mult(sh, one, t33_aL_r32(par, T33_AWBL_P_CAL_R) << shl);
	cal_b = o->mult(sh, one, t33_aL_r32(par, T33_AWBL_P_CAL_B) << shl);

	/* per zone ratios into the state tables (and the history block) */
	rowbase = 0;
	for (row = 0; row < rows; row++) {
		zb = t33_aL_zrow(data, cols, row);
		zi1 = ((row + 64) * 32) & 0xffff;
		for (col = 0; col < cols; col++) {
			u32 p = (zi1 - 2048) & 0xffff, q1 = (zi1 - 1024) & 0xffff, q3 = (zi1 + 1024) & 0xffff;
			u32 g, x, y;

			z = zb + ((rowbase + col) & 0xffff) * 28;
			g = t33_aL_r32(z, T33_AWBL_Z_G0_DEN);
			if (!g) {
				t33_aL_sw(st, p, 0);
				t33_aL_sw(st, q1, 0);
				t33_aL_sw(st, p + 4096, 0);
				t33_aL_w16(hist, T33_AWBL_H_ZR +2 * p, 0);
				t33_aL_w16(hist, T33_AWBL_H_ZB +2 * p, 0);
			} else {
				x = (t33_aL_r32(z, T33_AWBL_Z_G0_R) << 10) / g;
				y = (t33_aL_r32(z, T33_AWBL_Z_G0_B) << 10) / g;
				t33_aL_sw(st, p, o->mult(sh, x << shl, cal_r));
				t33_aL_sw(st, q1, o->mult(sh, y << shl, cal_b));
				t33_aL_sw(st, p + 4096, t33_aL_r16(z, T33_AWBL_Z_G0_N));
				t33_aL_w16(hist, T33_AWBL_H_ZR +2 * p, x);
				t33_aL_w16(hist, T33_AWBL_H_ZB +2 * p, y);
			}
			t33_aL_sw(st, T33_AWBL_W_RAW + p, t33_aL_r16(hist, T33_AWBL_H_ZR +2 * p));
			t33_aL_sw(st, T33_AWBL_W_RAW + q1, t33_aL_r16(hist, T33_AWBL_H_ZB +2 * p));
			g = t33_aL_r32(z, T33_AWBL_Z_G1_DEN);
			if (!g) {
				t33_aL_sw(st, zi1, 0);
				t33_aL_sw(st, q3, 0);
				t33_aL_sw(st, q1 + 4096, 0);
			} else {
				x = (t33_aL_r32(z, T33_AWBL_Z_G1_R) << 10) / g;
				y = (t33_aL_r32(z, T33_AWBL_Z_G1_B) << 10) / g;
				t33_aL_sw(st, zi1, o->mult(sh, x << shl, cal_r));
				t33_aL_sw(st, q3, o->mult(sh, y << shl, cal_b));
				t33_aL_sw(st, q1 + 4096, t33_aL_r16(z, T33_AWBL_Z_G1_N));
			}
			zi1 = (zi1 + 1) & 0xffff;
		}
		rowbase = (rowbase + cols) & 0xffff;
	}

	/* sums and non zero counts of the two ratio tables */
	cntr = cntb = cols * rows;
	sumr = sumb = 0;
	zr = 2048;
	for (row = 0; row < rows; row++) {
		vi = zr;
		for (col = 0; col < cols; col++) {
			u32 ea = t33_aL_sr(st, vi), eb = t33_aL_sr(st, (vi + 1024) & 0xffff);

			sumr += ea;
			sumb += eb;
			vi = (vi + 1) & 0xffff;
			cntr -= (ea == 0);
			cntb -= (eb == 0);
		}
		zr = (zr + 32) & 0xffff;
	}
	d1 = o->div(sh, sumr, cal_r);
	round = (int)(1U << (sh2 & 31)) / 2;
	d2 = o->div(sh, sumb, cal_b);

	/* mean ratios: reference pair moves to the previous pair */
	t33_aL_w16(st, T33_AWBL_ST_PREV_R, t33_aL_r16(st, T33_AWBL_ST_AVG_R));
	t33_aL_w16(st, T33_AWBL_ST_PREV_B, t33_aL_r16(st, T33_AWBL_ST_AVG_B));
	if (!cntr) {
		t33_aL_w16(st, T33_AWBL_ST_AVG_R, 256);
		t33_aL_w16(hist, T33_AWBL_H_AVG_R, 256);
	} else {
		u32 v = (u32)((d1 + (unsigned long long)(long long)round) >> (sh2 & 63));

		avg = (cntr / 2 + v) / cntr;
		t33_aL_w16(st, T33_AWBL_ST_AVG_R, avg);
		t33_aL_w16(hist, T33_AWBL_H_AVG_R, avg);
	}
	if (!cntb) {
		t33_aL_w16(st, T33_AWBL_ST_AVG_B, 256);
		t33_aL_w16(hist, T33_AWBL_H_AVG_B, 256);
	} else {
		u32 v = (u32)((d2 + (unsigned long long)(long long)round) >> (sh2 & 63));

		avg = (cntb / 2 + v) / cntb;
		t33_aL_w16(st, T33_AWBL_ST_AVG_B, avg);
		t33_aL_w16(hist, T33_AWBL_H_AVG_B, avg);
	}
	t33_aL_w16(hist, T33_AWBL_H_INV_R, 0x10000 / (int)t33_aL_r16(hist, T33_AWBL_H_AVG_R));
	t33_aL_w16(hist, T33_AWBL_H_INV_B, 0x10000 / (int)t33_aL_r16(hist, T33_AWBL_H_AVG_B));

	/* per zone count ratios */
	zr = 0;
	zo = 0;
	for (row = 0; row < rows; row++) {
		u32 zc = zr;

		zb = t33_aL_zrow(data, cols, row);
		for (col = 0; col < cols; col++) {
			u32 n;

			z = zb + ((zc + zo) & 0xffff) * 28;
			n = t33_aL_r16(z, T33_AWBL_Z_G1_N);
			if (!n) {
				t33_aL_sw(st, T33_AWBL_W_SHARE + zc, 0);
				t33_aL_sw(st, T33_AWBL_W_SHARE + 1024 + zc, 0);
				t33_aL_sw(st, T33_AWBL_W_SHARE + 2048 + zc, 0);
			} else {
				t33_aL_sw(st, T33_AWBL_W_SHARE + zc, t33_aL_r32(z, T33_AWBL_Z_G1_R) / n);
				t33_aL_sw(st, T33_AWBL_W_SHARE + 1024 + zc, t33_aL_r32(z, T33_AWBL_Z_G1_DEN) / n);
				t33_aL_sw(st, T33_AWBL_W_SHARE + 2048 + zc, t33_aL_r32(z, T33_AWBL_Z_G1_B) / n);
			}
			zc = (zc + 1) & 0xffff;
		}
		zr = (zr + 32) & 0xffff;
		zo = (zo + ((cols - 32) & 0xffff)) & 0xffff;
	}

	/* clear the zones whose counts per area are within the limit */
	zr = 0;
	zo = 0;
	for (row = 0; row < rows; row++) {
		u32 zi = zr;

		zb = t33_aL_zrow(data, cols, row);
		for (col = 0; col < cols; col++) {
			u32 n, wn, na, wa, zib;

			z = zb + ((zo + zi) & 0xffff) * 28;
			n = t33_aL_r16(z, T33_AWBL_Z_G1_N);
			wn = t33_aL_r16(z, T33_AWBL_Z_G0_N);
			na = (u32)((int)(n * 1000) / (int)area) & 0xffff;
			wa = (u32)((int)(wn * 1000) / (int)area) & 0xffff;
			zib = (zi + 1024) & 0xffff;
			if (!(lim < wa)) {
				t33_aL_sw(st, zi, 0);
				t33_aL_sw(st, zib, 0);
				t33_aL_sw(st, zi + 4096, 0);
				t33_aL_w16(hist, T33_AWBL_H_ZR +2 * zi, 0);
				t33_aL_w16(hist, T33_AWBL_H_ZB +2 * zi, 0);
				t33_aL_sw(st, T33_AWBL_W_RAW + zi, 0);
				t33_aL_sw(st, T33_AWBL_W_RAW + zib, 0);
			}
			if (!(lim < na)) {
				t33_aL_sw(st, (zi + 2048) & 0xffff, 0);
				t33_aL_sw(st, (zi + 3072) & 0xffff, 0);
				t33_aL_sw(st, zib + 4096, 0);
			}
			zi = (zi + 1) & 0xffff;
		}
		zr = (zr + 32) & 0xffff;
		zo = (zo + ((cols - 32) & 0xffff)) & 0xffff;
	}

	if (((t33_aL_r16(par, T33_AWBL_P_SAT_MODE) - 1) & 0xffff) < 2) {
		if (t33_awbL_sat_wb[0])	/* openimp #1649 awb_sat_weight 3 / 4 (beyond vendor) */
			t33_awbL_sat_weight_wb(o, par, buf, st + 24576, t33_awbL_sat_wb);
		else
			t33_awbL_sat_weight(o, par, buf, st + 24576, wt);
	}

	/* the closing tag of the buffer must be the head tag */
	if (cols & 1)
		toff = ((7 * (cols >> 1) + 4) * rows + 1) * 8;
	else
		toff = (cols >> 1) * 56 * rows + 8;
	if (t33_aL_r16(data, toff) != tag) {
		t33_aL_w32(drops, 0, t33_aL_r32(drops, 0) + 1);
		return;
	}

	/* still picture test against the reference means */
	have = st[T33_AWBL_ST_LG_HAVE];
	if (have == 1) {
		u32 dr = t33_aL_absd(t33_aL_r16(st, T33_AWBL_ST_AVG_R), t33_aL_r16(st, T33_AWBL_ST_REF_R)) & 0xffff;
		u32 db = t33_aL_absd(t33_aL_r16(st, T33_AWBL_ST_AVG_B), t33_aL_r16(st, T33_AWBL_ST_REF_B)) & 0xffff;

		if (st[T33_AWBL_ST_LG_CALM] == 1 && ((dr + db) & 0xffff) < th_still && !(t33_aL_r32(st, T33_AWBL_ST_UPDATE_MODE) & 0x00ff00ffU))
			return;
	}
	t33_aL_w16(st, T33_AWBL_ST_REF_R, t33_aL_r16(st, T33_AWBL_ST_AVG_R));
	t33_aL_w16(st, T33_AWBL_ST_REF_B, t33_aL_r16(st, T33_AWBL_ST_AVG_B));
	memset((void *)(unsigned long)t33_aL_r32(d, 144), 0, 784);
	memset((void *)(unsigned long)t33_aL_r32(d, 148), 0, 784);
	memset((void *)(unsigned long)t33_aL_r32(d, 152), 0, 784);
	memset((void *)(unsigned long)t33_aL_r32(d, 156), 0, 144);
	memset((void *)(unsigned long)t33_aL_r32(d, 160), 0, 720);
	memset((void *)(unsigned long)t33_aL_r32(d, 164), 0, 960);
	memset((void *)(unsigned long)t33_aL_r32(d, 172), 0, 4096);
	memset((void *)(unsigned long)t33_aL_r32(d, 176), 0, 4096);
	memset((void *)(unsigned long)t33_aL_r32(d, 180), 0, 4096);
	memset((void *)(unsigned long)t33_aL_r32(d, 184), 0, 4096);
	memset((void *)(unsigned long)t33_aL_r32(d, 188), 0, 4096);
	o->mxu_begin(0);
	o->ct_detect(d, rb, flag);
	o->mxu_end();

	/* the three 15 entry rings of the detected colour point; weighted means over the newest entries */
	win = t33_aL_r16(par, T33_AWBL_P_LG_WIN);
	if (have == 1) {
		for (k = 0; k < 14; k++) {
			t33_aL_sw(st, T33_AWBL_RA + k, t33_aL_sr(st, T33_AWBL_RA + k + 1));
			t33_aL_sw(st, T33_AWBL_RB + k, t33_aL_sr(st, T33_AWBL_RB + k + 1));
			t33_aL_sw(st, T33_AWBL_RC + k, t33_aL_sr(st, T33_AWBL_RC + k + 1));
		}
		t33_aL_sw(st, T33_AWBL_RA + 14, rb[0]);
		t33_aL_sw(st, T33_AWBL_RB + 14, rb[1]);
		t33_aL_sw(st, T33_AWBL_RC + 14, t33_aL_r32(par, T33_AWBL_P_CT));
		if (win >= 16)
			win = 15;
		else if (!win)
			win = 1;
		ws = sa = sb = sc = 0;
		for (k = 16 - win; k <= 15; k++) {
			ws += k;
			sa += k * t33_aL_sr(st, T33_AWBL_RA + k - 1);
			sb += k * t33_aL_sr(st, T33_AWBL_RB + k - 1);
			sc += k * t33_aL_sr(st, T33_AWBL_RC + k - 1);
		}
		rb[0] = (ws / 2 + sa) / ws;
		rb[1] = (ws / 2 + sb) / ws;
		t33_aL_w32(par, T33_AWBL_P_CT, (ws / 2 + sc) / ws);
	} else {
		for (k = 0; k < 15; k++) {
			t33_aL_sw(st, T33_AWBL_RA + k, rb[0]);
			t33_aL_sw(st, T33_AWBL_RB + k, rb[1]);
			t33_aL_sw(st, T33_AWBL_RC + k, t33_aL_r32(par, T33_AWBL_P_CT));
		}
	}
	if (have != 1) {
		st[T33_AWBL_ST_LG_HAVE] = 1;
		st[T33_AWBL_ST_LG_CALM] = 0;
		win = 1;
	} else if (t33_aL_sr(st, T33_AWBL_RA + 13) == t33_aL_sr(st, T33_AWBL_RA + 14) &&
		   t33_aL_sr(st, T33_AWBL_RB + 13) == t33_aL_sr(st, T33_AWBL_RB + 14) &&
		   !(t33_aL_r32(st, T33_AWBL_ST_UPDATE_MODE) & 0x00ff00ffU) &&
		   t33_aL_r32(par, T33_AWBL_P_LG_GR) == t33_aL_r32(par, T33_AWBL_P_WB_R) && t33_aL_r32(par, T33_AWBL_P_LG_GB) == t33_aL_r32(par, T33_AWBL_P_WB_B)) {
		st[T33_AWBL_ST_LG_CALM] = 1;
		return;
	}

	/* the gains of the colour point against the stored reference */
	g1 = (u32)o->div(sh, one, rb[0]);
	g2 = (u32)o->div(sh, one, rb[1]);
	half = 1U << ((sh2 - 1) & 31);
	g1 = (g1 + half) >> (sh2 & 31);
	g2 = (g2 + half) >> (sh2 & 31);
	sum = t33_aL_absd(g1, gr0) + t33_aL_absd(g2, gb0);

	if (!cnt_a) {
		if (!(th_small < sum) || flag[0] == 1) {
			t33_aL_w32(par, T33_AWBL_P_LG_CNT_A, 0);
			t33_aL_w32(par, T33_AWBL_P_LG_CNT_B, 0);
			return;
		}
		t33_aL_w32(par, T33_AWBL_P_LG_GB, g2);
		t33_aL_w32(par, T33_AWBL_P_LG_CNT_A, 1);
		t33_aL_w32(par, T33_AWBL_P_LG_CNT_B, 1);
		t33_aL_w32(par, T33_AWBL_P_LG_GR, g1);
		t33_aL_w32(par, T33_AWBL_P_WB_R, (u32)((int)(g1 - gr0) / (int)win) + wr0);
		t33_aL_w32(par, T33_AWBL_P_WB_B, (u32)((int)(g2 - gb0) / (int)win) + wb0);
		return;
	}
	if (th_restart < sum && flag[0] != 1) {
		t33_aL_w32(par, T33_AWBL_P_LG_GR, g1);
		t33_aL_w32(par, T33_AWBL_P_LG_GB, g2);
		t33_aL_w32(par, T33_AWBL_P_LG_CNT_A, 1);
		t33_aL_w32(par, T33_AWBL_P_LG_CNT_B, 1);
		t33_aL_w32(par, T33_AWBL_P_WB_R, (u32)((int)(g1 - wr0) / (int)win) + wr0);
		t33_aL_w32(par, T33_AWBL_P_WB_B, (u32)((int)(g2 - wb0) / (int)win) + wb0);
		return;
	}
	if (cnt_b + 1 == win || win == 1) {
		t33_aL_w32(par, T33_AWBL_P_LG_CNT_A, 0);
		t33_aL_w32(par, T33_AWBL_P_WB_R, t33_aL_r32(par, T33_AWBL_P_LG_GR));
		t33_aL_w32(par, T33_AWBL_P_WB_B, t33_aL_r32(par, T33_AWBL_P_LG_GB));
		t33_aL_w32(par, T33_AWBL_P_LG_CNT_B, t33_aL_r32(par, T33_AWBL_P_LG_CNT_B) + 1);
		return;
	}
	t33_aL_w32(par, T33_AWBL_P_LG_CNT_A, 1);
	win -= cnt_b;
	t33_aL_w32(par, T33_AWBL_P_WB_R, (u32)((int)(g1 - wr0) / (int)win) + wr0);
	t33_aL_w32(par, T33_AWBL_P_WB_B, (u32)((int)(g2 - wb0) / (int)win) + wb0);
	t33_aL_w32(par, T33_AWBL_P_LG_CNT_B, t33_aL_r32(par, T33_AWBL_P_LG_CNT_B) + 1);
}

#endif /* TX_ISP_T33_AWBL_H */
