/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T32 local contrast enhancement (LCE, block 0xc000, plus the 0x25054..0x25070
 * smoothing words) from the IQ bin at AddSensor (S4 step 7): tisp_lce_init ->
 * tisp_lce_malloc_cfg, tisp_lce_size_para_calc, the register setup,
 * tisp_lce_curve_init_default -> tisp_lce_write_all_reg and
 * tisp_lce_write_ctrl_reg (with the 5x5 Gaussian of tisp_lce_gauss_lpf).
 *
 * IQ bin section 15 (712 bytes).  The grid geometry comes from the frame
 * size alone (blocks of 64 x 32 pixels; the 1920x1080 frame takes a
 * different, table driven path of the vendor that is not built here).  The
 * gain dependent strength tables are read at gain index 0 (the vendor's
 * initial state).  The default curve is the 20 byte pattern 0, 8 .. 0x38,
 * 0x40, 0x50 .. 0xf0 repeated 576 times, in both halves of a 0x5a00 byte
 * buffer (t32_lce_curve).
 *
 * Two DMA buffers are needed: the working buffer (0x26400 bytes; the four
 * address registers 0xc090 .. 0xc09c at +0, +0x9900, +0x13200, +0x1cb00)
 * and the curve buffer (0x5a00 bytes, register 0xc0a4); their physical
 * addresses are arguments.
 *
 * Refused: section byte +0x1fb set (the gain dependent strength tables are then interpolated
 * in two dimensions, tisp_lce_tgain_interp_strength; not built) and a grid of 0.
 * Checked bit-exact against the vendor flow (Matt Davis' recovered C, PR #15) by
 * tests/t32_oracle (t32_lce_oracle) and against the vendor module's tisp_lce_init
 * itself by tests/t33_binoracle block t32-lceinit.
 */
#ifndef TX_ISP_T32_LCE_H
#define TX_ISP_T32_LCE_H

#include "tx_isp_t32_tp.h"

#define T32_SEC_LCE		15
#define T32_LCE_SEC_BYTES	712U
#define T32_LCE_ID		0x0134dacdU
#define T32_LCE_WORK_BYTES	0x26400U
#define T32_LCE_CURVE_BYTES	0x5a00U
#define T32_LCE_WRITES		33
#define T32_LCE_MAX_WRITES	33
#define T32_LCE_BANK_BYTES	0x9900U	/* one of the four statistics banks of the working buffer */

/* section 15 fields t32_lce_init reads (byte offsets) */
#define T32_LCE_S_STR16		0xdaU	/* nine u16 strength tables by gain, T32_LCE_GAIN_STEPS entries each */
#define T32_LCE_GAIN_STEPS	11U
#define T32_LCE_S_LIM		0x1a0U	/* four u16 limits (10 bit) of 0xc060 / 0xc064 */
#define T32_LCE_S_CTRL		0x1abU	/* five control bytes of 0xc068 (bits 0, 4, 8..9, 12, 16) */
#define T32_LCE_S_LPF_SIGMA	0x1b0U	/* strength of the 9 x 9 Gauss low pass, 0 = off */
#define T32_LCE_S_BY_EV		0x1fbU	/* strengths by exposure bands instead of the gain (refused) */

/* entry 0 (gain index 0) of strength table k */
#define T32_LCE_STR16(sec, k)	(t32_tp_le16((sec) + T32_LCE_S_STR16 + 2 * T32_LCE_GAIN_STEPS * (k)) & 0x1ffU)

/* the default curve: 576 x the 20 byte pattern, in out (0x2d00 bytes) */
static inline void t32_lce_curve(u8 *out)
{
	u8 pat[20];
	unsigned int i;

	for (i = 0; i < 8; i++)
		pat[i] = (u8)(8 * i);
	for (i = 0; i < 12; i++)
		pat[8 + i] = (u8)(0x40 + 16 * i);
	for (i = 0; i < 576; i++)
		memcpy(out + 20 * i, pat, 20);
}

/* tisp_lce_gauss_calc_exp: e^x in Q8 by 15 series terms with the vendor's 32 bit wrap */
static inline int t32_lce_exp(int x)
{
	int acc = 1 << 8, k;
	long long t = acc;

	for (k = 1; k <= 15; k++) {
		int f = (x / k) >> 2;

		t = (long long)((unsigned long long)t * (unsigned long long)(long long)f);
		t >>= 8;
		acc = (int)((unsigned int)acc + (unsigned int)t);
	}
	return acc;
}

/*
 * tisp_lce_gauss_lpf: the 15 weights of the upper left quadrant of the 9 x 9
 * kernel for strength sigma (at least 9).  The kernel is symmetric about the
 * centre, so the quadrant's upper triangle (c >= r) is enough; out[] holds it
 * centre first: out[0] is the centre weight, out[14] the far corner.
 */
static inline void t32_lce_lpf(u32 sigma, u16 out[15])
{
	static u32 w[9][9];
	int dy, dx, tot = 0, r, c;
	u32 sigma2, oi = 14;	/* out[] slot of w[r][r] (the diagonal): 14, 9, 5, 2, 0 */

	if (sigma < 9)
		sigma = 9;
	sigma2 = sigma * sigma;
	for (dy = 0; dy < 9; dy++) {
		for (dx = 0; dx < 9; dx++) {
			u32 r2 = (u32)((dy - 4) * (dy - 4) + (dx - 4) * (dx - 4));
			int e = t32_lce_exp((int)((r2 * 0x80000U + (sigma2 >> 1)) / sigma2));
			int v = e ? ((e >> 1) + 0x1000000) / e : 0;

			w[dy][dx] = (u32)v;
			tot += v;
		}
	}
	for (r = 0; r < 5; r++) {
		for (c = r; c < 5; c++) {
			unsigned long long num = (unsigned long long)(long long)(int)w[r][c] << 16;

			out[(r + oi - c) & 0xff] = (u16)t32_tp_div64(num, (unsigned long long)(long long)tot);
		}
		oi = (oi + r - 5) & 0xff;
	}
}

/*
 * sec: section 15 (712 bytes, not modified), width/height of the frame,
 * work_pa / curve_pa: physical addresses of the two buffers.  Returns the
 * number of writes (33) or -1 for a refused case.
 */
static inline int t32_lce_init(const u8 *sec, u32 width, u32 height, u32 work_pa, u32 curve_pa,
			       struct t32_front_write *w)
{
	u32 q = height >> 1, r = q % 18, v = (width & 0x3f) >> 1, c2 = (width >> 5) & 0xfe;
	u32 c5 = ((q / 18) & 0x7f) * 2, l[9], p7[10], x, idx, n44[6];
	const u8 *ctrl, *lim;
	u16 g[15];
	unsigned int n = 0, i, j;

	if (t32_front_le32(sec) != T32_LCE_ID || sec[T32_LCE_S_BY_EV] ||
	    !c2 || !c5)
		return -1;
	n44[0] = v ? c2 + 2 : c2;
	n44[1] = v ? c2 + 1 : c2;
	n44[2] = c2;
	n44[3] = r ? c5 + 2 : c5;
	n44[4] = r ? c5 + 1 : c5;
	n44[5] = c5;
	for (i = 0; i < 3; i++)
		for (j = 0; j < 3; j++)
			l[3 * i + j] = n44[j] * n44[3 + i];
	if (l[8] > 0x4000) {
		idx = 3;
	} else if (l[8] > 0x2000) {
		idx = 4;
	} else if (l[8] > 0x1000) {
		idx = 5;
	} else if (l[8] > 0x800) {
		idx = 6;
	} else if (l[8] > 0x400) {
		idx = 7;
	} else if (l[8] > 0x200) {
		idx = 8;
	} else if (l[8] > 0x100) {
		idx = 9;
	} else {
		idx = 10;
	}
	x = 0x8000000U >> (idx - 3);
	for (i = 0; i < 9; i++) {
		if (!l[i])
			return -1;
		p7[i] = ((l[i] >> 1) + x) / l[i];
	}
	p7[9] = idx;

	/* tisp_lce_malloc_cfg */
	T32_FWR(w, n, 0xc090, work_pa);
	T32_FWR(w, n, 0xc094, work_pa + T32_LCE_BANK_BYTES);
	T32_FWR(w, n, 0xc098, work_pa + 2 * T32_LCE_BANK_BYTES);
	T32_FWR(w, n, 0xc09c, work_pa + 3 * T32_LCE_BANK_BYTES);
	T32_FWR(w, n, 0xc080, 3);
	/* tisp_lce_init */
	T32_FWR(w, n, 0xc040, c5 << 16 | c2);
	T32_FWR(w, n, 0xc044, (r & 0x1f) << 8 | (v & 0x3f) | (p7[9] & 0xf) << 20);
	T32_FWR(w, n, 0xc048, (p7[1] & 0x1fff) << 16 | (p7[0] & 0x1fff));
	T32_FWR(w, n, 0xc04c, p7[2] & 0x1fff);
	T32_FWR(w, n, 0xc050, (p7[4] & 0x1fff) << 16 | (p7[3] & 0x1fff));
	T32_FWR(w, n, 0xc054, p7[5] & 0x1fff);
	T32_FWR(w, n, 0xc058, (p7[7] & 0x1fff) << 16 | (p7[6] & 0x1fff));
	T32_FWR(w, n, 0xc05c, p7[8] & 0x1fff);
	T32_FWR(w, n, 0xc0a0, 0x280);
	T32_FWR(w, n, 0xc010, 1);
	/* tisp_lce_curve_init_default -> tisp_lce_write_all_reg */
	T32_FWR(w, n, 0xc0a4, curve_pa);
	/* tisp_lce_write_ctrl_reg */
	ctrl = sec + T32_LCE_S_CTRL;
	T32_FWR(w, n, 0xc068, (ctrl[1] & 1U) << 4 | (ctrl[2] & 3U) << 8 | (ctrl[0] & 1U) |
		(ctrl[3] & 1U) << 12 | (ctrl[4] & 1U) << 16);
	for (i = 0; i < 4; i++)
		T32_FWR(w, n, 0xc06c + 4 * i, T32_LCE_STR16(sec, 2 * i + 1) << 16 | T32_LCE_STR16(sec, 2 * i));
	T32_FWR(w, n, 0xc07c, T32_LCE_STR16(sec, 8));
	lim = sec + T32_LCE_S_LIM;
	T32_FWR(w, n, 0xc060, (t32_tp_le16(lim + 2) & 0x3ffU) << 16 | (t32_tp_le16(lim) & 0x3ff));
	T32_FWR(w, n, 0xc064, (t32_tp_le16(lim + 6) & 0x3ffU) << 16 | (t32_tp_le16(lim + 4) & 0x3ff));
	memset(g, 0, sizeof(g));
	if (sec[T32_LCE_S_LPF_SIGMA])
		t32_lce_lpf(sec[T32_LCE_S_LPF_SIGMA], g);
	for (i = 0; i < 7; i++)
		T32_FWR(w, n, 0x25054 + 4 * i, (u32)g[2 * i] | (u32)g[2 * i + 1] << 16);
	T32_FWR(w, n, 0x25070, g[14]);
	T32_FWR(w, n, 0xc010, 1);
	return (int)n;
}

/*
 * Per-frame helpers (no register writes): tisp_lce_hist_adjust,
 * tisp_lce_16bit_data_converge, tisp_lce_pdf_to_cdf, tisp_lce_hist_method,
 * tisp_lce_thres_search, tisp_lce_std_hist_transform.  The vendor reads a few
 * constant tables (t32_data_d6b50, d6c64/d6c65/d6c67, bf9ec, d6be4, d6b64);
 * the caller fills struct t32_lce_tab from data.c.  Checked by
 * tests/t32_oracle (t32_lceh_oracle).
 */
struct t32_lce_tab {
	u8 adj_base[20];	/* t32_data_d6b50 */
	u8 pdf_shift;		/* t32_data_d6c67 */
	u8 pdf_rnd;		/* t32_data_d6c64 */
	u8 pdf_sh;		/* t32_data_d6c65 */
	u16 w[32];		/* t32_data_bf9ec */
	u32 up[32];		/* t32_data_d6be4 */
	u32 down[32];		/* t32_data_d6b64 */
};

/* tisp_lce_hist_adjust: cur[20] moves towards the base table, scaled by up/down */
static inline void t32_lce_hist_adjust(u8 *cur, const u8 *up, const u8 *down,
				       const struct t32_lce_tab *tab)
{
	unsigned int i;

	for (i = 0; i < 20; i++) {
		u32 base = tab->adj_base[i];
		u32 d = (cur[i] - base) & 0xffff;
		int adj = 0;

		if ((short)d > 0)
			adj = (short)(d * up[i]);
		else if ((short)d < 0)
			adj = (short)(d * down[i]);
		cur[i] = (u8)(((base << 8) + 128 + (u32)adj) >> 8);
	}
}

static inline u32 t32_lce_round7(u32 v)
{
	return ((v >> 6) & 1) + ((int)v >> 7);
}

/* tisp_lce_16bit_data_converge: cur[20] follows target[20], step limited to lo..hi */
static inline void t32_lce_16bit_data_converge(u32 gain, u32 lo, u32 hi, const u8 *target, u8 *cur)
{
	unsigned int i;

	gain &= 0xff;
	lo &= 0xff;
	hi &= 0xff;
	for (i = 0; i < 20; i++) {
		u32 t = target[i], c = cur[i], d;

		if ((int)(t + lo) < (int)c) {
			d = t32_lce_round7(((c - t) & 0xffff) * gain) & 0xffff;
			if (d < lo)
				cur[i] = (u8)(t + lo);
			else if (hi < d)
				cur[i] = (u8)(t + hi);
			else
				cur[i] = (u8)(t + d);
		} else if ((int)(lo + c) < (int)t) {
			d = t32_lce_round7(((t - c) & 0xffff) * gain) & 0xffff;
			if (d < lo)
				cur[i] = (u8)(t - lo);
			else if (hi < d)
				cur[i] = (u8)(t - hi);
			else
				cur[i] = (u8)(t - d);
		}
	}
}

/*
 * tisp_lce_16bit_data_converge_simd: the MXU2 variant of tisp_lce_16bit_data_converge.  Elements 0..15 run
 * as 32 bit lanes, elements 16..19 as scalar code; lo and hi are masked to 8 bits once at the start for both,
 * gain is not masked at all.  All compares are signed 32 bit, d = ((cur - target) * gain + 64) >> 7
 * (arithmetic).  The lanes test hi < d before d < lo, the scalar tail the other way round (they differ only
 * for hi < d < lo, i.e. hi < lo).
 */
static inline void t32_lce_16bit_data_converge_simd(u32 gain, u32 lo, u32 hi, const u8 *target, u8 *cur)
{
	unsigned int i;

	for (i = 0; i < 20; i++) {
		int vec = i < 16;
		int l = lo & 0xff, h = hi & 0xff;
		int t = target[i], c = cur[i], d, r, dir = 0;

		if (t + l < c)
			dir = 1;
		else if (l + c < t)
			dir = -1;
		else
			continue;
		d = (int)((u32)(dir > 0 ? c - t : t - c) * gain + 64) >> 7;
		if (vec)
			r = h < d ? h : (d < l ? l : d);
		else
			r = d < l ? l : (h < d ? h : d);
		cur[i] = (u8)(dir > 0 ? t + r : t - r);
	}
}

/*
 * lce_16bit_data_converge_16bit_simd (0x541b0): the 16 bit lane MXU2 variant of the converge above.  All 20 elements
 * (16 + 4 in a second pass) run as 16 bit lanes: gain, lo and hi are sign extended from 8 bits (not masked), the
 * product |cur - target| * gain wraps to 16 bits, d = signed (p >> 7) rounded by bit 6, all compares are signed
 * 16 bit.  The clamp order is the same for every element: d < lo gives lo, else hi < d gives hi.  Not bit-exact
 * with t32_lce_16bit_data_converge (8 bit masks) nor with the 32 bit _simd variant above (sign extension, wrap, order).
 */
static inline void t32_lce_16bit_data_converge_16bit_simd(u32 gain, u32 lo, u32 hi, const u8 *target, u8 *cur)
{
	unsigned int i;
	u32 g = (u16)(signed char)gain;
	int l = (signed char)lo, h = (signed char)hi;

	for (i = 0; i < 20; i++) {
		int t = target[i], c = cur[i], d, r;
		u32 p = (u32)(c > t ? c - t : t - c) * g;

		d = (int)(s16)p >> 7;
		d += (p >> 6) & 1;
		r = d < l ? l : (h < d ? h : d);
		if (c + l < t)		/* the lanes select this last: it wins when lo < 0 makes both tests true */
			cur[i] = (u8)(t - r);
		else if (t + l < c)
			cur[i] = (u8)(t + r);
	}
}

static inline u32 t32_lce_cdf_val(u32 v, const struct t32_lce_tab *tab)
{
	return ((v >> (tab->pdf_rnd & 31)) & 1) + (v >> (tab->pdf_sh & 31));
}

/* tisp_lce_pdf_to_cdf: 32 bin pdf -> 20 byte cdf; -1 (vendor logs an error, writes nothing) for a zero total */
static inline int t32_lce_pdf_to_cdf(const u16 *pdf, u8 *out, const struct t32_lce_tab *tab)
{
	u16 cum[32];
	u32 sum = 0, k, i;

	for (i = 0; i < 32; i++) {
		cum[i] = (u16)sum;
		sum = (sum + pdf[i]) & 0xffff;
	}
	if (!sum)
		return -1;
	k = (u32)((int)(1U << (tab->pdf_shift & 31)) / (int)sum);
	for (i = 0; i < 8; i++)
		out[i] = (u8)t32_lce_cdf_val(cum[i] * k, tab);
	for (i = 0; i < 12; i++)
		out[8 + i] = (u8)t32_lce_cdf_val(cum[9 + 2 * i] * k, tab);
	return 0;
}

/*
 * lce_pdf_to_cdf_16bit_simd (0x54984): 8 pdf rows of 32 u16 bins (pdf[r * 32 + k]) -> 8 cdf rows of 20 bytes
 * (out[r * 20 + j]).  Unlike t32_lce_pdf_to_cdf there is no normalisation by the total.  Per row a running 32 bit
 * sum: output j is the sum of the bins before it, clamped to 32767 when it reaches 32768, divided by 128 (floor,
 * low byte).  Outputs 0..7 step one bin, outputs 8..19 two bins (bins 8 + 2 (j - 8) and 9 + 2 (j - 8)).
 * The clamp is applied to the sum before each output only, so the sum can run past 32767 inside a two bin step.
 */
static inline void t32_lce_pdf_to_cdf_16bit_simd(const u16 *pdf, u8 *out)
{
	unsigned int r, j;

	for (r = 0; r < 8; r++) {
		const u16 *p = pdf + r * 32;
		u32 sum = 0;

		for (j = 0; j < 20; j++) {
			if (sum > 32767)
				sum = 32767;
			out[r * 20 + j] = (u8)(sum >> 7);
			if (j < 8)
				sum += p[j];
			else
				sum += p[2 * j - 8] + p[2 * j - 7];
		}
	}
}

/*
 * lce_hist_filter_and_judge_16bit_simd (0x54318): for 8 selected histogram rows (hist[idx[k] * 32 + bin], 32 u16 bins
 * per row) the index of the first bin that is not zero (0 for an empty row; the vendor keeps a saturating running
 * sum per lane and latches the bin index where it first becomes > 0).  out[k] is a u16.
 * Not related to any scalar function of this header.
 */
static inline void t32_lce_hist_filter_and_judge_16bit_simd(const u16 *hist, const u16 *idx, u16 *out)
{
	unsigned int k, i;

	for (k = 0; k < 8; k++) {
		out[k] = 0;
		for (i = 0; i < 32; i++) {
			if (hist[idx[k] * 32 + i]) {
				out[k] = (u16)i;
				break;
			}
		}
	}
}

/* lce_self_light_correct_local_simd_test column offsets (rodata d6b50, 20 bytes) */
static const u8 t32_lce_slc_ofs[20] = {
	0x00, 0x08, 0x10, 0x18, 0x20, 0x28, 0x30, 0x38, 0x40, 0x50,
	0x60, 0x70, 0x80, 0x90, 0xa0, 0xb0, 0xc0, 0xd0, 0xe0, 0xf0,
};

/*
 * lce_self_light_correct_local_simd_test (0x54bd0): 8 rows x 20 bytes (in[r * 20 + j] -> out[r * 20 + j]).
 * With enable (byte 8 of the vendor's a2 structure) non-zero, the value's deviation from the column offset,
 * d = in - ofs[j], is scaled: d > 0 uses up[j], d < 0 uses down[j], d = (d * k) >> 7 (arithmetic, floor);
 * out = low byte of (d + ofs[j]).  The vendor does this in 16 bit lanes (wrap of the product at 16 bit), which
 * only changes d by multiples of 512 and so never the output byte.  With enable == 0 the
 * result is in unchanged.  Not related to any scalar function of this header.
 */
static inline void t32_lce_self_light_correct_local_simd_test(const u8 *in, u8 *out, u32 enable, const u8 *up,
							      const u8 *down)
{
	unsigned int r, j;

	for (r = 0; r < 8; r++) {
		for (j = 0; j < 20; j++) {
			int d = in[r * 20 + j] - t32_lce_slc_ofs[j];

			if (enable && d > 0)
				d = d * up[j] >> 7;
			else if (enable && d < 0)
				d = d * down[j] >> 7;
			out[r * 20 + j] = (u8)(d + t32_lce_slc_ofs[j]);
		}
	}
}

#define T32_LCE_HM16_SHIFT 20	/* rodata d6c67 (0x14), already within 0..31 */

/* lce_hist_method_16bit_simd: 1024 / n for n = 0..31 (rounded; rodata bf9a8, 32 u16) */
static const u16 t32_lce_hm16_recip[32] = {
	0x400, 0x400, 0x200, 0x155, 0x100, 0x0cd, 0x0ab, 0x092, 0x080, 0x072, 0x066, 0x05d, 0x055, 0x04f, 0x049, 0x044,
	0x040, 0x03c, 0x039, 0x036, 0x033, 0x031, 0x02f, 0x02d, 0x02b, 0x029, 0x027, 0x026, 0x025, 0x023, 0x022, 0x021,
};

/* parameter block of lce_hist_method_16bit_simd (the vendor reads these words of its a2 argument) */
struct t32_lce_hm16_par {
	u32 r0;
	u32 n;		/* +4: low 8 bits, centre bin, 0..31 */
	u32 r2[3];
	u32 c3;		/* +20: low 8 bits, offset of the b ramp */
	u32 b;		/* +24: low 8 bits, slope of the b ramp (scaled by 1024 / n) */
	u32 k8;		/* +28: low 8 bits, histogram gain (128 = 1.0) */
	u32 c1;		/* +32: low 16 bits, offset of the a ramp */
	u32 a;		/* +36: low 16 bits, slope of the a ramp (scaled by 1024 / n) */
	u32 e1;		/* +40: low 16 bits, a at the centre bin */
	u32 e2;		/* +44: low 16 bits, b at the centre bin */
	u32 sh;		/* +48: low 8 bits (used & 31), shift of the over-full branch */
};

/*
 * lce_hist_method_16bit_simd (0x54438): reshape a 32 bin histogram (u16) into out[32] (u16) with a tent:
 * ramp a (offset c1, slope A) and ramp b (offset c3, slope B) rising to the centre bin n and falling again
 * (mirrored, 31 - i), A = (a * 1024/n) >> 10, B = (b * 1024/n) >> 10 as 32 bit values, e1 / e2 at the centre.
 * m[i] = (u16)min(a[i], g[i]) (unsigned), g[i] = (((hist[i] - 1024) * k8) >> 7) + 1024; S = sum m.  If S > 0x8000 only
 * the high four of every eight bins are processed (vendor behaviour, the low four bins of each group are written
 * from the same four inputs); else m[i] + b[i] * (0x8000 - S) / sum(b) (unsigned, ~0 for sum 0).  Finally the
 * remaining 0x8000 - total is spread: h = (rem << 5) >> 10 on every bin and rem % 32 on bin 31.
 * v = (sum << 5 >> 14) + 1 is at least 65 there (and sum < 2^26 for every parameter), so the vendor's divide-by-zero
 * handling is never reached.  BEYOND VENDOR (#281): n above 31 is clamped to 31 (the vendor overflows its stack
 * arrays there); n <= 31 is bit-exact.  The vendor's memcpy of a 64 byte
 * table into its scratch buffer (bf860) is overwritten completely before it is read and is not ported.
 * Not related to t32_lce_hist_method (different algorithm).
 */
static inline void t32_lce_hist_method_16bit_simd(const u16 *hist, u16 *out, const struct t32_lce_hm16_par *p)
{
	u32 n = (p->n & 0xff) > 31 ? 31 : p->n & 0xff, c1 = p->c1 & 0xffff, c3 = p->c3 & 0xff, k8 = p->k8 & 0xff;	/* BEYOND VENDOR (#281) */
	u32 scale_a = (p->a & 0xffff) * t32_lce_hm16_recip[n], scale_b = (p->b & 0xff) * t32_lce_hm16_recip[n];
	u32 step_a = (u32)((int)scale_a >> 10), step_b = (u32)((int)scale_b >> 10);
	u32 a[32], b[32], bsum = 0, sum = 0, tot = 0, rem, i;
	u16 m[32];
	u16 buf[32];
	int h;

	for (i = 0; i < 32; i++) {
		u32 x = i < n ? i : 31 - i;

		a[i] = i == n ? p->e1 & 0xffff : c1 + step_a * x;
		b[i] = i == n ? p->e2 & 0xffff : c3 + step_b * x;
		bsum += b[i];
	}
	for (i = 0; i < 32; i++) {
		u32 g = (u32)(((int)((hist[i] - 1024U) * k8)) >> 7) + 1024U;

		g = a[i] < g ? a[i] : g;
		m[i] = (u16)g;
		sum += g;
	}
	rem = 0x8000U - sum;
	if ((int)rem < 0) {
		u32 sh = 1U << T32_LCE_HM16_SHIFT, v = (u32)(((int)(sum << 5)) >> 14) + 1;
		u32 r = (u32)((int)sh / (int)v), s = p->sh & 31, g4, j;

		for (g4 = 0; g4 < 4; g4++) {
			for (j = 0; j < 4; j++) {
				u32 x = m[g4 * 8 + 4 + j], y = (u32)((int)(r * x) >> s), z = (u32)((int)x >> s);

				buf[g4 * 8 + j] = (u16)y;
				buf[g4 * 8 + 4 + j] = (u16)z;
				tot += y + z;
			}
		}
	} else {
		for (i = 0; i < 32; i++) {
			u32 q = bsum ? b[i] * rem / bsum : ~0U;

			buf[i] = (u16)(m[i] + q);
			tot += m[i] + q;
		}
	}
	rem = 0x8000U - tot;
	h = (int)(rem << 5) >> 10;
	for (i = 0; i < 32; i++)
		out[i] = (u16)(buf[i] + h);
	out[31] = (u16)(out[31] + (int)rem % 32);
}

/*
 * Ramp weight 1024 / n of bf9ec.  With lo / mid / hi <= 32 the index is -1 .. 31; -1 (the halfword before the
 * table) comes only with an empty ramp (lo or mid 0, mid or hi 32), whose weight the vendor reads but never
 * stores: 0 here (openimp #277).
 */
static inline u32 t32_lce_w(const struct t32_lce_tab *tab, u32 idx)
{
	return idx > 31 ? 0 : tab->w[idx];
}

/*
 * tisp_lce_hist_method: clip the 32 bin histogram at thr[0], spread the clipped
 * mass with ramps; par = { lo, mid, hi }.  Returns -1 (hist untouched) where the
 * vendor would overflow its stack (a parameter above 32).
 */
static inline int t32_lce_hist_method(u16 *hist, const u8 *thr, const u8 *par,
				      const struct t32_lce_tab *tab)
{
	u16 h[32];
	u32 w[32];
	u8 b[32];
	u32 lo = par[0], mid = par[1], hi = par[2];
	u32 exc = 0, half = 0, quart = 0, quart2 = 0, rem = 0, rest = 0, x, i;
	int narrow, ramp;

	if (lo > 32 || mid > 32 || hi > 32)
		return -1;
	for (i = 0; i < 32; i++) {
		h[i] = hist[i];
		w[i] = 0;
		b[i] = 0;
		if (thr[0] < h[i]) {
			exc = (exc - thr[0] + h[i]) & 0xffff;
			h[i] = thr[0];
		}
	}
	narrow = (int)(mid - lo) < 3;
	if (narrow)
		half = ((exc + 1) >> 1) & 0xffff;
	else
		quart = ((exc + 2) >> 2) & 0xffff;
	if ((int)(hi - mid) < 3) {
		ramp = 0;
		if (narrow)
			rem = (exc - half) & 0xffff;
		else
			rem = (exc - 2 * quart) & 0xffff;
	} else {
		ramp = 1;
		quart2 = ((exc + 2) >> 2) & 0xffff;
		if (narrow)
			rest = (exc - half - quart2) & 0xffff;
		else
			rest = (exc - 2 * quart - quart2) & 0xffff;
	}

	if (narrow) {
		if (hi == 0) {
			hi = 1;
			mid = 1;
		}
		x = t32_lce_w(tab, mid - 1) * half;
		for (i = 0; i < mid; i++) {
			w[i] = x;
			b[i] = (u8)tab->up[i];
		}
	} else {
		if (hi == 0) {
			hi = 1;
			mid = 1;
			lo = 1;
		}
		x = t32_lce_w(tab, lo - 1) * quart;
		for (i = 0; i < lo; i++) {
			w[i] = x;
			b[i] = (u8)tab->down[32 - lo + i];
		}
		x = t32_lce_w(tab, mid - lo - 1) * quart;
		for (i = lo; i < mid; i++) {
			w[i] = x;
			b[i] = (u8)tab->up[i - lo];
		}
	}

	if (!ramp) {
		x = t32_lce_w(tab, 31 - mid) * rem;
		for (i = mid; i < 32; i++) {
			w[i] = x;
			b[i] = (u8)tab->down[i];
		}
	} else {
		x = t32_lce_w(tab, hi - mid - 1) * quart2;
		for (i = mid; i < hi; i++) {
			w[i] = x;
			b[i] = (u8)tab->down[32 - hi + i];
		}
		x = t32_lce_w(tab, 31 - hi) * rest;
		for (i = hi; i < 32; i++) {
			w[i] = x;
			b[i] = (u8)tab->up[i - hi];
		}
	}

	for (i = 0; i < 32; i++) {
		u32 v = (u32)b[i] * w[i];

		hist[i] = (u16)(h[i] + (((v >> 14) & 1) + (v >> 15)));
	}
	return 0;
}

/*
 * lce_hist_filter_and_judge_16bit (0x53b40): running sum of the 32 u16 bins; the first bin where the sum
 * reaches 16385 gives its index, else 0.  *out = index (u8).
 */
static inline void t32_lce_hist_filter_and_judge_16bit(const u16 *hist, u8 *out)
{
	u32 sum = 0, i;

	for (i = 0; i < 32; i++) {
		sum += hist[i];
		if (sum >= 16385) {
			*out = (u8)i;
			return;
		}
	}
	*out = 0;
}

/* lce_hist_filter_and_judge (0x53b7c): the same on 32 bit bins */
static inline void t32_lce_hist_filter_and_judge(const u32 *hist, u8 *out)
{
	u32 sum = 0, i;

	for (i = 0; i < 32; i++) {
		sum += hist[i];
		if (sum >= 16385) {
			*out = (u8)i;
			return;
		}
	}
	*out = 0;
}

/*
 * lce_pdf_to_cdf (0x53c3c): 32 u32 pdf bins -> 20 byte cdf, no normalisation.  Running 32 bit sum, clamped to
 * 32767 when it reaches 32768, output = sum >> 7 (low byte).  Outputs 0..7 step one bin, 8..19 two bins.
 */
static inline void t32_lce_pdf_to_cdf_raw(const u32 *pdf, u8 *out)
{
	u32 sum = 0, i;

	for (i = 0; i < 8; i++) {
		if (sum >> 15)
			sum = 32767;
		out[i] = (u8)(sum >> 7);
		sum += pdf[i];
	}
	for (i = 0; i < 12; i++) {
		if (sum >> 15)
			sum = 32767;
		out[8 + i] = (u8)(sum >> 7);
		sum += pdf[8 + 2 * i] + pdf[9 + 2 * i];
	}
}

/*
 * lce_self_light_correct_local (0x53cc0): 20 bytes in -> out.  ofs = t32_data_d6b50 (the 20 byte column
 * offsets), d = in - ofs; d > 0 scales by up[j] (a3), d < 0 by down[j] (arg4), both only when the enable
 * bytes a2[8] / a2[12] are non-zero; out = low byte of (d + ofs).
 */
static inline void t32_lce_self_light_correct_local(const u8 *in, u8 *out, const u8 *en, const u8 *up,
						    const u8 *down)
{
	unsigned int j;

	for (j = 0; j < 20; j++) {
		int d = in[j] - t32_lce_slc_ofs[j];

		if (d > 0) {
			if (en[8])
				d = d * up[j] >> 7;
			else
				d = 0;
		} else if (d < 0) {
			if (en[12])
				d = d * down[j] >> 7;
			else
				d = 0;
		}
		out[j] = (u8)(d + t32_lce_slc_ofs[j]);
	}
}

/* signed divide as the vendor's mechanical C does it (min / -1 and divide by zero cases) */
static inline u32 t32_lce_sdiv(u32 n, u32 d)
{
	if (n == 0x80000000U && d == ~0U)
		return 0x80000000U;
	if (d)
		return (u32)((int)n / (int)d);
	return (int)n < 0 ? 1 : ~0U;
}

/*
 * lce_hist_method reads its 1024 / n table (rodata bf9a8) unchecked: for n >= 32 it reads the rodata that follows
 * the 32 entry table (data.c:2701; n <= 46 is all the vendor's frame survives, see below).
 */
static const u16 t32_lce_hm_recip[47] = {
	0x400, 0x400, 0x200, 0x155, 0x100, 0x0cd, 0x0ab, 0x092, 0x080, 0x072, 0x066, 0x05d, 0x055, 0x04f,
	0x049, 0x044, 0x040, 0x03c, 0x039, 0x036, 0x033, 0x031, 0x02f, 0x02d, 0x02b, 0x029, 0x027, 0x026,
	0x025, 0x023, 0x022, 0x021, 0x020, 0x000, 0x7fff, 0x2aab, 0x1555, 0x0ccd, 0x0889, 0x0618, 0x0492, 0x038e,
	0x02d8, 0x0254, 0x01f0, 0x01a4, 0x0168,
};

/*
 * lce_hist_method (0x53690): 32 u32 bins in, 32 u32 bins out, parameters in the same block as
 * t32_lce_hm16_par (n +4, c3 +20, b +24, k8 +28, c1 +32, a +36, e1 +40, e2 +44, sh +48).
 * Tent ramps a / b as in the 16 bit variant, m = signed min(a, ((h - 1024) * k8 >> 7) + 1024).
 * rem = 0x8000 - sum(m): rem >= 0 adds rem * b * q >> sh_b with q = (1 << sh_b) / sum(b) (sh_b = rodata d6c66);
 * rem < 0 scales every bin by (1 << sh_a) / v >> p->sh, v = (sum << 5 >> 14) + 1 (sh_a = rodata d6c67).
 * The rest of the 0x8000 total is spread over the bins, rem % 32 on bin 31.
 *
 * n is the low byte of p->n.  The vendor's frame keeps the ramps a, b as two 32 word arrays back to back, and
 * its first loop runs for i < n without a bound: for n >= 32 the a values spill over into b (b[i - 32] = a[i])
 * and no mirrored second half exists, sum(b) covers n values; the centre value e1 goes to b[n - 32] (e2 only
 * into sum(b)).  The port reproduces that.  The vendor itself corrupts its saved registers from n = 36, its
 * return address from n = 45 and the saved output pointer (frame word 147) from n = 47, so only n <= 31 can
 * occur on hardware without a crash; the host oracle's C reference is well defined up to n = 46.  n above 46
 * is clamped: BEYOND VENDOR (openimp #260, user OK 2026-11-10, docs/BEYOND_VENDOR.md), the vendor overwrites
 * its own stack there.
 */
static inline void t32_lce_hist_method32(const u32 *hist, u32 *out, const struct t32_lce_hm16_par *p,
					 u32 sh_b, u32 sh_a)
{
	u32 n = p->n & 0xff, c1 = p->c1 & 0xffff, c3 = p->c3 & 0xff, k8 = p->k8 & 0xff;
	u32 scale_a, scale_b, sa, sb;
	u32 a[32], b[32], m[32], buf[32], bsum = 0, sum = 0, tot = 0, rem, i;
	int h;

	if (n > 46)
		n = 46;
	scale_a = (p->a & 0xffff) * t32_lce_hm_recip[n];
	scale_b = (p->b & 0xff) * t32_lce_hm_recip[n];
	sa = (u32)((int)scale_a >> 10);
	sb = (u32)((int)scale_b >> 10);
	for (i = 0; i < n; i++) {
		u32 av = c1 + sa * i, bv = c3 + sb * i;

		bsum += bv;
		if (i < 32) {
			a[i] = av;
			b[i] = bv;
		} else {
			b[i - 32] = av;
		}
	}
	if (n < 32) {
		a[n] = p->e1 & 0xffff;
		b[n] = p->e2 & 0xffff;
		for (i = n + 1; i < 32; i++) {
			a[i] = c1 + sa * (31 - i);
			b[i] = c3 + sb * (31 - i);
			bsum += b[i];
		}
	} else {
		b[n - 32] = p->e1 & 0xffff;
	}
	bsum += p->e2 & 0xffff;
	for (i = 0; i < 32; i++) {
		u32 g = (u32)((int)((hist[i] - 1024U) * k8) >> 7) + 1024U;

		m[i] = (int)a[i] < (int)g ? a[i] : g;
		sum += m[i];
	}
	rem = 0x8000U - sum;
	if ((int)rem < 0) {
		u32 r = t32_lce_sdiv(1U << (sh_a & 31), (u32)((int)(sum << 5) >> 14) + 1);
		u32 s = p->sh & 31;

		for (i = 0; i < 32; i++) {
			buf[i] = (r * m[i]) >> s;
			tot += buf[i];
		}
	} else {
		u32 q = t32_lce_sdiv(1U << (sh_b & 31), bsum);

		for (i = 0; i < 32; i++) {
			buf[i] = m[i] + ((rem * b[i] * q) >> (sh_b & 31));
			tot += buf[i];
		}
	}
	rem = 0x8000U - tot;
	h = (int)(rem << 5) >> 10;
	for (i = 0; i < 32; i++)
		out[i] = buf[i] + (u32)h;
	out[31] += (u32)((int)rem % 32);
}

/* tisp_lce_thres_search: bins where the running sum reaches thr[0..2] -> out[3] (8, 16, 24 when not found) */
static inline void t32_lce_thres_search(const u16 *hist, const u16 *thr, u8 *out)
{
	u32 cum = 0, i = 0;

	for (;;) {
		cum = (cum + hist[i]) & 0xffff;
		if (cum >= thr[0])
			break;
		if (++i == 32) {
			out[0] = 8;
			out[1] = 16;
			out[2] = 24;
			return;
		}
	}
	out[0] = (u8)i;
	while (cum < thr[1]) {
		if (i == 31) {
			out[1] = 16;
			out[2] = 24;
			return;
		}
		i++;
		cum = (cum + hist[i]) & 0xffff;
	}
	out[1] = (u8)i;
	while (cum < thr[2] && i < 31) {
		i++;
		cum = (cum + hist[i]) & 0xffff;
	}
	out[2] = (u8)i;
}

/*
 * tisp_lce_thres_search_simd_v4: thres_search for 16 histograms at once.  hist[16][32] (u16, hist k at byte
 * 64 * k), thr[0..2] (the vendor loads 8 halfwords from the thr pointer and uses the first three).
 * Per histogram the running sum saturates at 65535 (the scalar version wraps).  out0 / out1 / out2 get, per
 * histogram, the bin where the sum reaches thr[0] / thr[1] / thr[2], independent of each other, defaulting
 * to 8 / 16 / 24.  The vendor lanes latch a found threshold by replacing it with 0xffff, so a sum that
 * saturates at 65535 reaches it again and moves the result to every later bin.
 */
static inline void t32_lce_thres_search_simd(const u16 hist[16][32], const u16 *thr, u8 *out0, u8 *out1, u8 *out2)
{
	unsigned int k, i;

	for (k = 0; k < 16; k++) {
		u32 sum = 0, thr0 = thr[0], thr1 = thr[1], thr2 = thr[2];

		out0[k] = 8;
		out1[k] = 16;
		out2[k] = 24;
		for (i = 0; i < 32; i++) {
			sum += hist[k][i];
			if (sum > 0xffff)
				sum = 0xffff;
			if (thr0 <= sum) {
				out0[k] = (u8)i;
				thr0 = 0xffff;
			}
			if (thr1 <= sum) {
				out1[k] = (u8)i;
				thr1 = 0xffff;
			}
			if (thr2 <= sum) {
				out2[k] = (u8)i;
				thr2 = 0xffff;
			}
		}
	}
}

/* tisp_lce_std_hist_transform: scale the 32 bins, then bring their sum to 0x8000 (or report the excess in *over) */
static inline void t32_lce_std_hist_transform(u16 *h, u32 mult, u32 shift, u16 *over)
{
	u32 sum = 0, i;

	for (i = 0; i < 32; i++) {
		u32 v = ((u32)h[i] * mult) >> (shift & 31);

		h[i] = (u16)v;
		sum += v;
	}
	if ((int)sum < 0x8000) {
		u32 d = 0x8000 - sum;
		u32 add = ((int)d >> 5) & 0xffff;
		u32 rem = d & 0x1f;

		for (i = 0; i < rem; i++)
			h[i] = (u16)(h[i] + 1);
		for (i = 0; i < 32; i++)
			h[i] = (u16)(h[i] + add);
	} else if (sum != 0x8000) {
		*over = (u16)(sum - 0x8000);
	}
}

/*
 * tisp_lce_std_hist_transform_simd: std_hist_transform with signed arithmetic.  v = (int)(h * mult) >> (shift & 31)
 * (product wrapped to 32 bit, arithmetic shift), h[] keeps the low 16 bits, sum is the 32 bit sum of the full v.
 * sum < 0x8000 (signed): add (0x8000 - sum) >> 5 (arithmetic, low 16 bits) to every bin and 1 more to the first
 * (0x8000 - sum) & 31 bins; sum > 0x8000 (signed): *over = sum - 0x8000; sum == 0x8000: nothing.
 * Unlike t32_lce_std_hist_transform the product is not treated as unsigned.
 */
static inline void t32_lce_std_hist_transform_simd(u16 *h, u32 mult, u32 shift, u16 *over)
{
	u32 sum = 0, i;

	for (i = 0; i < 32; i++) {
		u32 v = (u32)((int)((u32)h[i] * mult) >> (shift & 31));

		h[i] = (u16)v;
		sum += v;
	}
	if ((int)sum < 0x8000) {
		u32 d = 0x8000 - sum;
		u32 add = d >> 5;	/* only the low 16 bits are used, so the arithmetic shift of the vendor makes no difference */
		u32 rem = d & 0x1f;

		for (i = 0; i < rem; i++)
			h[i] = (u16)(h[i] + 1);
		for (i = 0; i < 32; i++)
			h[i] = (u16)(h[i] + add);
	} else if (sum != 0x8000) {
		*over = (u16)(sum - 0x8000);
	}
}

/* lce_std_hist_transform_simd: the same on 32 bit bins, no excess output (the vendor does nothing for sum > 0x8000) */
static inline void t32_lce_std_hist_transform_simd32(u32 *h, u32 mult, u32 shift)
{
	u32 sum = 0, i;

	for (i = 0; i < 32; i++) {
		h[i] = (u32)((int)(h[i] * mult) >> (shift & 31));
		sum += h[i];
	}
	if ((int)sum < 0x8000) {
		u32 d = 0x8000 - sum;
		u32 add = (u32)((int)d >> 5);
		u32 rem = d & 0x1f;

		for (i = 0; i < rem; i++)
			h[i]++;
		for (i = 0; i < 32; i++)
			h[i] += add;
	}
}

/*
 * Tisp_lce_soft_t41_simd (vendor 0x54ce4): the per frame LCE main path.  tisp_lce_par takes it when the byte at
 * ctx + 10039 is non-zero; that byte is 13..25 on every normal path (written only by tisp_tmo_tmo_size_update),
 * so this is the normal T32 per frame LCE path (the other one, Tisp_lce_soft_simd_v4, is taken only for a huge tile
 * count).  Arguments: par = the parameter block (ctx + 9932), w = the working buffer, mode = ctx + 10288.
 *
 * Working buffer layout (byte offsets in w): 0 .. 0x9000 the 576 tile histograms (32 x u16 each, 18 groups of 32 tiles);
 * LCE_A = 100931: the target cdf (20 bytes, the previous result), LCE_A + 21 / + 149 two 128 byte zero areas, + 277 the
 * summed 32 bin u32 histogram, + 405 the pdf (32 x u32), + 533 the cdf (20 bytes), + 553 the corrected cdf (20 bytes).
 *
 * The six scalar leaves and the 0x54bd0 helper are ported above and reached through the hook table (the oracles
 * run the vendor functions on one side and these ports on the other).
 */
#define T32_LCE_T41_A 100931U

struct t32_lce_t41_ops {
	void (*hfj)(const u32 *hist, u8 *out);
	void (*hist_method)(const u32 *hist, u32 *out, const u32 *p);
	void (*pdf_to_cdf)(const u32 *pdf, u8 *out);
	void (*slc)(const u8 *in, u8 *out, const u8 *en, const u8 *up, const u8 *down);
	void (*converge)(u32 gain, u32 lo, u32 hi, const u8 *target, u8 *cur);
	void (*hfj16)(const u16 *hist, u8 *out);
	void (*slc_simd_test)(const u8 *in, u8 *out, u32 enable, const u8 *up, const u8 *down);
	u8 shift_byte;		/* rodata d6c67 */
};

static inline u32 t32_lce_t41_rd32(const u8 *p)
{
	u32 v;

	memcpy(&v, p, 4);
	return v;
}

/*
 * blk1: set up, sum the 576 tile histograms into the 32 bin u32 histogram (which is not cleared first: the
 * vendor adds onto what the buffer holds), scale (hist * par[4]) >> par[8] and spread the residual to 0x8000,
 * judge the threshold, reshape (hist_method) -> pdf -> cdf, optional self light correction, converge the cdf
 * towards the target (not in mode 4) and store it as the new target.
 * Dropped: the vendor's 64 byte memcpy into its stack frame (bf860 -> sp + 96), overwritten before it is read.
 */
static inline void t32_lce_t41_blk1(const u8 *par, u8 *w, u32 mode, const struct t32_lce_t41_ops *ops)
{
	u8 *tgt = w + T32_LCE_T41_A, *z1 = w + T32_LCE_T41_A + 21, *z2 = w + T32_LCE_T41_A + 149;
	u8 *histb = w + T32_LCE_T41_A + 277, *pdfb = w + T32_LCE_T41_A + 405, *cdf = w + T32_LCE_T41_A + 533;
	u8 *cur = w + T32_LCE_T41_A + 553;
	u32 hist[32], pdf[32], hm[18];
	u32 mult = t32_lce_t41_rd32(par + 4), shift = t32_lce_t41_rd32(par + 8);
	u32 p289 = par[289], p290 = par[290];
	u32 tot = 0, rem, i, t, g, thr;
	u8 thr8;

	memset(z1, 0, 128);
	memset(z2, 0, 128);
	memcpy(hist, histb, 128);
	for (g = 0; g < 18; g++)
		for (t = 0; t < 32; t++) {
			const u8 *src = w + g * 2048 + t * 64;

			for (i = 0; i < 32; i++)
				hist[i] += (u32)src[2 * i] | (u32)src[2 * i + 1] << 8;
		}
	for (i = 0; i < 32; i++) {
		hist[i] = (u32)((int)(hist[i] * mult) >> (shift & 31));
		tot += hist[i];
	}
	if ((int)tot < 0x8000) {
		rem = 0x8000U - tot;
		for (i = 0; i < (rem & 31); i++)
			hist[i]++;
		for (i = 0; i < 32; i++)
			hist[i] += (u32)((int)rem >> 5);
	}
	memcpy(histb, hist, 128);
	ops->hfj(hist, &thr8);
	thr = thr8;
	if (par[284] == 1)
		thr = par[285];
	w[T32_LCE_T41_A - 2] = (u8)thr;
	memset(hm, 0, sizeof(hm));
	hm[1] = thr;
	/* words 3 / 4 (par[289], par[290]) are stored by the vendor but read by nobody (hist_method ignores them): dropped */
	hm[5] = par[291];
	hm[6] = par[292];
	hm[7] = par[293];
	hm[8] = p289 << 3;
	hm[9] = p290 << 3;
	hm[10] = (p289 + p290) << 3;
	hm[11] = par[291] + par[292];
	hm[12] = (u8)(ops->shift_byte - 6);
	ops->hist_method(hist, pdf, hm);
	memcpy(pdfb, pdf, 128);
	ops->pdf_to_cdf(pdf, cdf);
	if (par[294] == 1) {
		hm[2] = par[297];	/* the vendor's en structure is the hist_method block, words 2 / 3 reused */
		hm[3] = par[298];
		ops->slc(cdf, cur, (const u8 *)hm, par + 299, par + 319);
	}
	if (mode != 4)
		ops->converge(par[339], par[340], par[341], tgt, cur);
	memcpy(tgt, cur, 20);
}

/* the vendor's scratch .bss (e18a4 .. e1d74), in its layout; one LCE call's worth of it, zero at the start */
struct t32_lce_t41_scr {
	u8 tmp[16];		/* e18a4: staging of the last four result bytes (not mirrored) */
	u8 rows[8][20];		/* e18b4: the eight tiles' cdf rows after the self light correction */
	u8 cdf[8][20];		/* e1954: the eight tiles' cdf rows */
	u32 b[32];		/* e19f4: ramp b */
	u8 stage[16];		/* e1a74: vector constant staging (not mirrored) */
	u32 a[32];		/* e1a84: ramp a (limit curve) */
	u16 m[32];		/* e1b04: limited bins, 16 bit */
	u16 thr[8];		/* e1b44: threshold byte of each tile (low byte written by the judge) */
	u16 out[8][32];		/* e1b54: the eight tiles' new bins */
	u16 flag[8];		/* e1d54: tile is the one selected by par[110] / par[111] */
	u16 tid[8];		/* e1d64: tile index */
};

struct t32_lce_t41_st {
	const u8 *par;
	u8 *w;
	u32 mode;
	const struct t32_lce_t41_ops *ops;
	u32 a[20];		/* cdf * par[112] (stack words 472 .. 567 of the vendor) */
	struct t32_lce_t41_scr s;
};

#define T32_LCE_T41_OUT	76032U	/* per tile result rows (20 bytes each) */
#define T32_LCE_T41_PREV	87552U	/* per tile previous rows (20 bytes each) */
#define T32_LCE_T41_THR	(T32_LCE_T41_A - 1155U)	/* per tile threshold byte */

/* blk2: the global cdf (blk1 result) scaled by the blend weight par[112], as u32 words */
static inline void t32_lce_t41_blk2(struct t32_lce_t41_st *st)
{
	const u8 *cur = st->w + T32_LCE_T41_A + 553;
	u32 k = st->par[112], i;

	for (i = 0; i < 20; i++)
		st->a[i] = cur[i] * k;
}

/*
 * blk3: the eight tiles of one group (columns grp .. grp + 7 of tile row row): per tile, gain table entry idx
 * (0 / 1 before / after column par[13], +2 from row par[12] on), bins = (bin * gain) >> 9 (arithmetic), and the
 * 0x8000 total restored (rem = 0x8000 - sum when below: rem % 32 bins + 1, all bins + rem / 32).
 */
static inline void t32_lce_t41_blk3(struct t32_lce_t41_st *st, u32 row, u32 grp)
{
	const u8 *par = st->par;
	u32 idx0 = row < par[12] ? 0 : 2, j, i;

	for (j = 0; j < 8; j++) {
		u32 col = grp + j, tile = (row * 32 + col) & 0xffff, idx = col < par[13] ? idx0 : idx0 + 1;
		u32 gain = t32_lce_t41_rd32(par + 68 + 4 * idx), sum = 0;
		u16 bins[32];

		st->s.tid[j] = (u16)tile;
		st->s.flag[j] = par[110] == row ? par[111] == col : 0;
		memcpy(bins, st->w + tile * 64, 64);
		for (i = 0; i < 32; i++) {
			u32 y = (u32)((int)(bins[i] * gain) >> 9);

			sum += y;
			bins[i] = (u16)y;
		}
		if ((int)sum < 0x8000) {
			u32 rem = 0x8000U - sum;

			for (i = 0; i < (rem & 31); i++)
				bins[i]++;
			for (i = 0; i < 32; i++)
				bins[i] = (u16)(bins[i] + ((int)rem >> 5));
		}
		memcpy(st->w + tile * 64, bins, 64);
	}
}

/*
 * blk4: per tile of the group: threshold (judge, or par[230] when par[229] == 1), stored per tile index; the two
 * tent curves a (par[234] * 8 ... par[235] * 8 at the threshold) and b (par[236] ... par[237]) around it, slopes
 * from 1024 / thr; the bins limited by a: m = min(a, ((bin - 1024) * par[238] >> 7) + 1024) (unsigned min),
 * and then renormalised to 0x8000: too much -> scaled by (1 << d6c67) / ((sum << 5 >> 14) + 1) >> (d6c67 - 6), too little
 * -> the rest spread in proportion to b; the last 0x8000 residual spread as in blk3 (rem % 32 on bin 31).
 * The threshold is used modulo 32 (the vendor's 32 entry arrays overflow above 31; it is at most 31 on every real path).
 */
static inline void t32_lce_t41_blk4(struct t32_lce_t41_st *st)
{
	const u8 *par = st->par;
	struct t32_lce_t41_scr *s = &st->s;
	u32 j, i;

	for (j = 0; j < 8; j++) {
		u32 tile = s->tid[j], thr, slope_a, slope_b, sb = 0, sm = 0, tot = 0, rem, h, outv[32];
		u16 bins[32];

		memcpy(bins, st->w + tile * 64, 64);
		st->ops->hfj16(bins, (u8 *)&s->thr[j]);
		if (par[229] == 1)
			s->thr[j] = par[230];
		st->w[T32_LCE_T41_THR + tile] = (u8)s->thr[j];
		thr = (u8)s->thr[j] & 31;
		slope_a = (u32)((int)(par[235] * 8 * t32_lce_hm_recip[thr]) >> 10);
		slope_b = (u32)((int)(par[237] * t32_lce_hm_recip[thr]) >> 10);
		for (i = 0; i < 32; i++) {
			u32 d = i < thr ? i : (i > thr ? 31 - i : 0);

			if (i == thr) {
				s->a[i] = (par[234] + par[235]) << 3;
				s->b[i] = par[236] + par[237];
			} else {
				s->a[i] = slope_a * d + (par[234] << 3);
				s->b[i] = slope_b * d + par[236];
			}
			sb += s->b[i];
		}
		for (i = 0; i < 32; i++) {
			u32 y = (u32)((int)((bins[i] - 1024U) * par[238]) >> 7) + 1024U;

			s->m[i] = (u16)(s->a[i] < y ? s->a[i] : y);
			sm += s->a[i] < y ? s->a[i] : y;
		}
		if ((int)(0x8000U - sm) < 0) {
			u32 q = t32_lce_sdiv(1U << (st->ops->shift_byte & 31), (u32)((int)(sm << 5) >> 14) + 1);

			for (i = 0; i < 32; i++) {
				outv[i] = (u32)((int)(q * s->m[i]) >> ((u8)(st->ops->shift_byte - 6) & 31));
				tot += outv[i];
			}
		} else {
			rem = 0x8000U - sm;
			if (sb) {	/* one divisor per tile: multiply-high, not 32 divu (openimp #1322) */
				struct t32_fdiv f = t32_fdiv_init(sb);

				for (i = 0; i < 32; i++) {
					outv[i] = s->m[i] + t32_fdiv_q(s->b[i] * rem, &f);
					tot += outv[i];
				}
			} else {
				for (i = 0; i < 32; i++) {
					outv[i] = s->m[i] + ~0U;
					tot += outv[i];
				}
			}
		}
		rem = 0x8000U - tot;
		h = (u32)((int)(rem << 5) >> 10);
		for (i = 0; i < 32; i++)
			s->out[j][i] = (u16)(outv[i] + h);
		s->out[j][31] = (u16)(s->out[j][31] + (int)rem % 32);
	}
}

/* blk5: the cdf (20 bytes) of each of the eight new tile bin sets (lce_pdf_to_cdf_raw on the u16 bins widened to u32) */
static inline void t32_lce_t41_blk5(struct t32_lce_t41_st *st)
{
	u32 j, i, pdf[32];

	for (j = 0; j < 8; j++) {
		for (i = 0; i < 32; i++)
			pdf[i] = st->s.out[j][i];
		t32_lce_pdf_to_cdf_raw(pdf, st->s.cdf[j]);
	}
}

/*
 * blk6: the eight cdf rows through the 8 x 20 self light correction (par[239] != 0; enable par[242], up par + 244,
 * down par + 264) or copied.
 */
static inline void t32_lce_t41_blk6(struct t32_lce_t41_st *st)
{
	const u8 *par = st->par;

	if (par[239])
		st->ops->slc_simd_test(&st->s.cdf[0][0], &st->s.rows[0][0], par[242], par + 244, par + 264);
	else
		memcpy(st->s.rows, st->s.cdf, sizeof(st->s.rows));
}

/* one element of the temporal limiter (16 bit lanes, signed compares): c = new, p = previous, k gain, lo dead zone / minimum step, hi maximum step */
static inline u8 t32_lce_t41_limit(u32 c, u32 p, s16 k, s16 lo, s16 hi)
{
	u16 d = (u16)(c > p ? c - p : p - c), prod = (u16)(d * (u16)k);
	s16 v = (s16)((s16)prod >> 7), s;

	v = (s16)(v + ((prod >> 6) & 1));
	s = (s16)(v < lo ? lo : (hi < v ? hi : v));
	if ((s16)(u16)(c + lo) < (s16)p)
		return (u8)(p - s);
	if ((s16)(u16)(p + lo) < (s16)c)
		return (u8)(p + s);
	return (u8)c;
}

/*
 * blk7: per tile of the group: the tile selected by par[110] / par[111] is copied out for inspection (bins, cdf,
 * corrected row at LCE_A + 637 / 701 / 721); except in mode 4 the corrected row is limited against the tile's previous
 * row (gain par[119], dead zone par[120], maximum par[121], all signed bytes), becomes the previous row, and the
 * result row is the blend (a + (128 - par[112]) * row) >> 7 with a = cdf * par[112] from blk2 (the last four bytes with rounding).
 */
static inline void t32_lce_t41_blk7(struct t32_lce_t41_st *st)
{
	const u8 *par = st->par;
	u8 *w = st->w;
	u32 j, i;

	for (j = 0; j < 8; j++) {
		u8 *row = st->s.rows[j], *prev = w + T32_LCE_T41_PREV + st->s.tid[j] * 20U, *res = w + T32_LCE_T41_OUT + st->s.tid[j] * 20U;
		u32 k = par[112];

		if (st->s.flag[j]) {
			memcpy(w + T32_LCE_T41_A + 637, st->s.out[j], 64);
			memcpy(w + T32_LCE_T41_A + 701, st->s.cdf[j], 20);
			memcpy(w + T32_LCE_T41_A + 721, row, 20);
		}
		if (st->mode != 4)
			for (i = 0; i < 20; i++)
				row[i] = t32_lce_t41_limit(row[i], prev[i], (signed char)par[119], (signed char)par[120], (signed char)par[121]);
		memcpy(prev, row, 20);
		for (i = 0; i < 20; i++) {
			u32 x = st->a[i] + (128 - k) * row[i];

			res[i] = (u8)((int)x >> 7);
			if (i >= 16)
				res[i] = (u8)(res[i] + ((x >> 6) & 1));
		}
	}
}

/*
 * Tisp_lce_soft_t41_simd: scratch = the vendor's scratch .bss (zeroed here), the blocks in order, the 18 rows x
 * 4 groups of 8 tile columns.
 */
static inline void t32_lce_t41(const u8 *par, u8 *w, u32 mode, const struct t32_lce_t41_ops *ops)
{
	/* about 1.7 KB: static scratch like the vendor's .bss (not reentrant, as there), not on the kernel stack */
	static struct t32_lce_t41_st st;
	u32 row, grp;

	memset(&st, 0, sizeof(st));
	st.par = par;
	st.w = w;
	st.mode = mode;
	st.ops = ops;
	t32_lce_t41_blk1(par, w, mode, ops);
	t32_lce_t41_blk2(&st);
	for (row = 0; row < 18; row++)
		for (grp = 0; grp < 32; grp += 8) {
			t32_lce_t41_blk3(&st, row, grp);
			t32_lce_t41_blk4(&st);
			t32_lce_t41_blk5(&st);
			t32_lce_t41_blk6(&st);
			t32_lce_t41_blk7(&st);
		}
}

/*
 * Tisp_lce_soft_simd_v4 (vendor 0x4db64): the other per frame LCE path.  tisp_lce_par takes it when the byte at
 * ctx + 10039 is 0, which tisp_tmo_tmo_size_update writes only when the tile count product overflows 16 bits
 * (openimp #234); the normal path is Tisp_lce_soft_t41_simd above.  Arguments: par = the parameter block
 * (ctx + 9932), w = the working buffer, mode = ctx + 10288 (low byte); band = the four 3 x u16 threshold rows
 * of the vendor's .bss e188c (written by tisp_lce_init), one per quadrant.
 *
 * The 18 x 32 tiles are split into four quadrants by row par[12] and column par[13] (q = 0 / 1 above the row,
 * 2 / 3 from it on; odd q from the column on).  Per quadrant the vendor runs groups of 16 tiles through its own
 * MXU2 code (the hist_method / cdf / hist_adjust steps inlined as 16 or 4 lane vectors, with saturating 16 bit
 * lanes) and the remaining tiles one by one through the scalar leaves.  Per tile: the histogram (w + 64 * tile,
 * 32 x u16) is saved at w + 0x9900 + 64 * tile, clipped at par[201 + q] and the clipped mass spread back by the
 * thresholds of band row q; its cdf, normalised to 1 << d6c67, gives the 20 byte row (bins 0..7, 9, 11 .. 31) at
 * w + 76032 + 20 * tile, which is moved towards the base curve d6b50 (up par + 161, down par + 181), then
 * (except in mode 4) limited against the previous row at w + 87552 + 20 * tile (par[119] gain, par[120] /
 * par[121] minimum / maximum step) and stored as the new previous row.
 * The scalar tiles are skipped when par[108] is set in mode 0 and their histogram moved by at most par[109]
 * (get_distance_1dim against the saved one); the 16 tile groups are never skipped.
 *
 * Dropped: the per column bytes (w + 0x9000 words * par[68 + 4q] >> 24) and the par + 32 + 4q word the vendor
 * hands to tisp_lce_hist_method, which overwrites / ignores both; the vendor's printk when a scalar tile's cdf
 * total is 0 (the row is then left as it was, as in the vendor).
 * Refused (-1): par[12] > 18 or par[13] > 32 (nothing written; the vendor then runs past the 576 tiles, above 32 its
 * column loop does not end), and a scalar tile whose tisp_lce_hist_method refuses (a threshold above 32, which the
 * thresholds of tisp_lce_thres_search never give; the tiles before it are then already written).
 * The weight table index is -1 (the halfword before bf9ec, 0 in data.c:2717) only for an empty ramp, so its value is
 * never used; t32_lce_hist_method handles it like the vendor (openimp #277).
 * A 16 tile group with a cdf total of 0 divides by 0 (the MIPS result is undefined; this port takes the value of
 * the mechanical C, t32_lce_sdiv).
 * Checked by tests/t32_oracle (t32_lcev4_1 .. _5_oracle per block, t32_lcev4_oracle end to end).
 */
#define T32_LCE_V4_SAVE		0x9900U	/* saved tile histograms */
#define T32_LCE_V4_OUT		76032U	/* per tile result rows (20 bytes each) */
#define T32_LCE_V4_PREV		87552U	/* per tile previous rows (20 bytes each) */

struct t32_lce_v4_ops {
	void (*thres_simd)(const u16 hist[16][32], const u16 *thr, u8 *lo, u8 *mid, u8 *hi);
	void (*thres)(const u16 *hist, const u16 *thr, u8 *out);
	int (*hist_method)(u16 *hist, const u8 *thr, const u8 *lmh);
	void (*hist_adjust)(u8 *cur, const u8 *up, const u8 *down);
	void (*converge)(u32 gain, u32 lo, u32 hi, const u8 *target, u8 *cur);
	void (*converge_simd)(u32 gain, u32 lo, u32 hi, const u8 *target, u8 *cur);
	const struct t32_lce_tab *tab;	/* bf9ec, d6be4, d6b64, d6b50, d6c64 / 65 / 67 */
	u8 mx;				/* 16 tile groups with MXU2 (t32_lce_v4_mx_grp; the caller brackets the call) */
};

/* the vendor's scratch .bss e1e48 .. e20d8 of the 16 tile groups, in its layout (u16 / u8 per tile of the group) */
struct t32_lce_v4_scr {
	u16 exc[16];		/* e1e48: clipped mass */
	u16 narrow[16];		/* e1e68: 1 = mid - lo <= 2 (one ramp below mid) */
	u16 half[16];		/* e1e88: (exc + 1) / 2 when narrow */
	u16 quart_lo[16];	/* e1ea8: (exc + 2) / 4 when not narrow (below lo) */
	u16 quart_mid[16];	/* e1ec8: the same value (lo .. mid) */
	u16 flat[16];		/* e1ee8: 1 = hi - mid <= 2 (one ramp above mid) */
	u16 rem[16];		/* e1f08: the rest above mid when flat */
	u16 quart_hi[16];	/* e1f28: (exc + 2) / 4 when not flat (mid .. hi) */
	u16 rest[16];		/* e1f48: the rest above hi when not flat */
	u8 lo[16], mid[16], hi[16];	/* e1f68 / e1f78 / e1f88: thresholds (all 1 when hi is 0) */
	u32 w[32];		/* e1f98: spread amount per bin (last tile) */
	u32 b[32];		/* e2018: ramp weight per bin (last tile) */
	u16 cdf[32];		/* e2098: cdf (0..7) and normalised cdf (8..31) of the last tile */
};

struct t32_lce_v4_st {
	const u8 *par;
	u8 *w;
	u32 mode;
	const u16 *band;
	const struct t32_lce_v4_ops *ops;
	struct t32_lce_v4_scr s;
	u16 h[16][32];		/* work copy of a group's histograms (kept off the kernel stack) */
	u8 mx;			/* this call runs the 16 tile groups with MXU2 (ops->mx and the vendor ramp tables) */
	u32 b3[4][20] __attribute__((aligned(16)));	/* MXU2 blk3: base, base * 256 + 128, up, down (u32 lanes) */
};

static inline u32 t32_lce_v4_addus16(u32 a, u32 b)
{
	return a + b > 0xffff ? 0xffff : a + b;
}

static inline u32 t32_lce_v4_subus(u32 a, u32 b)
{
	return a > b ? a - b : 0;
}

/* the 1024 / n weight table bf9ec at index i (-1 .. 31; -1 only for an empty ramp, where the value is not used) */
static inline u32 t32_lce_v4_w(const struct t32_lce_tab *tab, int i)
{
	return i < 0 ? 0 : tab->w[i];
}

/* the MXU2 rounding right shift (by s & 31, + the last bit shifted out) */
static inline u32 t32_lce_v4_rshr(u32 v, u32 s)
{
	s &= 31;
	return (v >> s) + (s ? (v >> (s - 1)) & 1 : 0);
}

/* get_distance_1dim (0x4c3f4): sum of |a - b| (each 16 bit) over the 32 bins, / 4 */
static inline u32 t32_lce_get_distance_1dim(const u8 *a, const u8 *b)
{
	u32 sum = 0, i;

	for (i = 0; i < 32; i++) {
		u32 x = a[2 * i] | a[2 * i + 1] << 8, y = b[2 * i] | b[2 * i + 1] << 8;

		sum += (x < y ? y - x : x - y) & 0xffff;
	}
	return sum >> 2;
}

/*
 * blk1: one 16 tile group (tiles tile0 .. tile0 + 15, quadrant q): save the histograms, the three thresholds per
 * tile (tisp_lce_thres_search_simd_v4 with band row q), clip at par[201 + q] (the clipped mass summed in saturating
 * 16 bit lanes: bins i, i + 8, i + 16, i + 24 pairwise, then the 8 lanes wrapping), and the split of the clipped
 * mass (saturating 16 bit arithmetic) into the ramp amounts of tisp_lce_hist_method.
 */
static inline void t32_lce_v4_blk1(struct t32_lce_v4_st *st, u32 tile0, u32 q)
{
	struct t32_lce_v4_scr *s = &st->s;
	u32 clip = st->par[201 + q], j, i;
	u8 lo[16], mid[16], hi[16];
	u16 (*h)[32] = st->h;

	for (j = 0; j < 16; j++)
		memcpy(st->w + T32_LCE_V4_SAVE + (tile0 + j) * 64, st->w + (tile0 + j) * 64, 64);
	memcpy(h, st->w + tile0 * 64, sizeof(st->h));
	st->ops->thres_simd((const u16 (*)[32])h, st->band + 3 * q, lo, mid, hi);
	for (j = 0; j < 16; j++) {
		u32 e[32], exc = 0, quart, a, b;

		for (i = 0; i < 32; i++) {
			e[i] = t32_lce_v4_subus(h[j][i], clip);
			if (clip < h[j][i])
				h[j][i] = (u16)clip;
		}
		for (i = 0; i < 8; i++) {
			u32 p = t32_lce_v4_addus16(e[i], e[i + 8]), r = t32_lce_v4_addus16(e[i + 16], e[i + 24]);

			exc += t32_lce_v4_addus16(p, r);
		}
		s->exc[j] = (u16)exc;
		exc &= 0xffff;
		a = (int)mid[j] - (int)lo[j] > 2;
		b = t32_lce_v4_subus(hi[j], mid[j]) > 2;
		quart = t32_lce_v4_addus16(exc, 2) >> 2;
		s->narrow[j] = !a;
		s->half[j] = a ? 0 : (u16)(t32_lce_v4_addus16(exc, 1) >> 1);
		s->quart_lo[j] = s->quart_mid[j] = a ? (u16)quart : 0;
		s->flat[j] = !b;
		s->quart_hi[j] = b ? (u16)quart : 0;
		if (a)
			exc = t32_lce_v4_subus(t32_lce_v4_subus(exc, quart), quart);
		else
			exc = t32_lce_v4_subus(exc, s->half[j]);
		s->rem[j] = b ? 0 : (u16)exc;
		s->rest[j] = b ? (u16)t32_lce_v4_subus(exc, quart) : 0;
		if (hi[j] == 0)
			lo[j] = mid[j] = hi[j] = 1;
		s->lo[j] = lo[j];
		s->mid[j] = mid[j];
		s->hi[j] = hi[j];
	}
	memcpy(st->w + tile0 * 64, h, sizeof(st->h));
}

/* the spread amount x on bins from .. to - 1 with the ramp weights tab[k + i - from] (k = first table index) */
static inline void t32_lce_v4_ramp(struct t32_lce_v4_scr *s, u32 from, u32 to, u32 x, const u32 *tab, int k)
{
	u32 i;

	for (i = from; i < to; i++) {
		s->w[i] = x;
		s->b[i] = tab[k + (int)(i - from)];
	}
}

/*
 * blk2: tile j of the group (tile index tile): the ramps of tisp_lce_hist_method from the blk1 amounts (bf9ec weight
 * times amount per bin, d6be4 rising / d6b64 falling shape), the new histogram (clipped bins + the rounded
 * (w * b) >> 15, 16 bit wrap) back into w, its cdf (16 bit wrap) and the cdf normalised to 1 << d6c67 (signed divide by
 * the total, products and rounding shifts by d6c65 in 32 bit lanes): row bytes 0..7 = bins 0..7, 8..19 = bins 9, 11 .. 31.
 */
static inline void t32_lce_v4_blk2(struct t32_lce_v4_st *st, u32 j, u32 tile)
{
	const struct t32_lce_tab *tab = st->ops->tab;
	struct t32_lce_v4_scr *s = &st->s;
	u32 lo = s->lo[j], mid = s->mid[j], hi = s->hi[j], i, c = 0, qt;
	u8 *out = st->w + T32_LCE_V4_OUT + tile * 20;
	u16 h[32];

	if (s->narrow[j] == 1) {
		t32_lce_v4_ramp(s, 0, mid, t32_lce_v4_w(tab, (int)mid - 1) * s->half[j], tab->up, 0);
	} else {
		t32_lce_v4_ramp(s, 0, lo, t32_lce_v4_w(tab, (int)lo - 1) * s->quart_lo[j], tab->down, 32 - (int)lo);
		t32_lce_v4_ramp(s, lo, mid, t32_lce_v4_w(tab, (int)(mid - lo) - 1) * s->quart_mid[j], tab->up, 0);
	}
	if (s->flat[j] == 1) {
		t32_lce_v4_ramp(s, mid, 32, t32_lce_v4_w(tab, 31 - (int)mid) * s->rem[j], tab->down, (int)mid);
	} else {
		t32_lce_v4_ramp(s, mid, hi, t32_lce_v4_w(tab, (int)(hi - mid) - 1) * s->quart_hi[j], tab->down, 32 - (int)hi + (int)mid);
		t32_lce_v4_ramp(s, hi, 32, t32_lce_v4_w(tab, 31 - (int)hi) * s->rest[j], tab->up, 0);
	}
	memcpy(h, st->w + tile * 64, 64);
	for (i = 0; i < 32; i++) {
		u32 v = s->w[i] * s->b[i];

		h[i] = (u16)(h[i] + ((v >> 15) + ((v >> 14) & 1)));
		s->cdf[i] = (u16)c;
		c = (c + h[i]) & 0xffff;
	}
	memcpy(st->w + tile * 64, h, 64);
	qt = t32_lce_sdiv(1U << (tab->pdf_shift & 31), c);
	for (i = 0; i < 8; i++)
		out[i] = (u8)t32_lce_v4_rshr(s->cdf[i] * qt, tab->pdf_sh);
	for (i = 8; i < 32; i++)
		s->cdf[i] = (u16)t32_lce_v4_rshr(s->cdf[i] * qt, tab->pdf_sh);
	for (i = 0; i < 12; i++)
		out[8 + i] = (u8)s->cdf[9 + 2 * i];
}

/*
 * blk3: the row of tile j moved towards the base curve d6b50 (the inlined tisp_lce_hist_adjust in 32 bit lanes:
 * no 16 bit wrap of the step, unlike the scalar leaf), then, except in mode 4, limited against the previous row
 * (tisp_lce_16bit_data_converge_simd, inlined by the vendor).
 */
static inline void t32_lce_v4_blk3(struct t32_lce_v4_st *st, u32 tile)
{
	const u8 *par = st->par;
	u8 *out = st->w + T32_LCE_V4_OUT + tile * 20;
	u32 i;

	for (i = 0; i < 20; i++) {
		int base = st->ops->tab->adj_base[i], d = out[i] - base;

		out[i] = (u8)((u32)(base * 256 + d * (d < 0 ? par[181 + i] : par[161 + i]) + 128) >> 8);
	}
	if (st->mode != 4)
		st->ops->converge_simd(par[119], par[120], par[121], st->w + T32_LCE_V4_PREV + tile * 20, out);
}

/* one 16 tile group: blk1, then per tile blk2, blk3 and the row as the new previous row */
static inline void t32_lce_v4_grp(struct t32_lce_v4_st *st, u32 tile0, u32 q)
{
	u32 j;

	t32_lce_v4_blk1(st, tile0, q);
	for (j = 0; j < 16; j++) {
		u32 tile = (tile0 + j) & 0xffff;

		t32_lce_v4_blk2(st, j, tile);
		t32_lce_v4_blk3(st, tile);
		memcpy(st->w + T32_LCE_V4_PREV + tile * 20, st->w + T32_LCE_V4_OUT + tile * 20, 20);
	}
}

/*
 * blk4: one tile through the scalar leaves (quadrant q): skipped in mode 0 with par[108] set when its histogram moved
 * by at most par[109]; else saved, thresholds (tisp_lce_thres_search), reshaped (tisp_lce_hist_method), cdf, the row
 * normalised as in blk2 but rounded by bit d6c64 (not d6c65 - 1) and left as it was for a cdf total of 0,
 * tisp_lce_hist_adjust, tisp_lce_16bit_data_converge (not in mode 4), new previous row.  -1: hist_method refused.
 */
static inline int t32_lce_v4_blk4(struct t32_lce_v4_st *st, u32 tile, u32 q)
{
	const struct t32_lce_tab *tab = st->ops->tab;
	const u8 *par = st->par;
	u8 *w = st->w, *cur = w + tile * 64, *save = w + T32_LCE_V4_SAVE + tile * 64;
	u8 *out = w + T32_LCE_V4_OUT + tile * 20, *prev = w + T32_LCE_V4_PREV + tile * 20;
	u8 lmh[3], clip = par[201 + q];
	u16 h[32], cdf[32];
	u32 i, c = 0, qt;

	if (par[108] && !st->mode && t32_lce_get_distance_1dim(save, cur) <= par[109])
		return 0;
	memcpy(save, cur, 64);
	memcpy(h, cur, 64);
	st->ops->thres(h, st->band + 3 * q, lmh);
	if (st->ops->hist_method(h, &clip, lmh) < 0)
		return -1;
	memcpy(cur, h, 64);
	for (i = 0; i < 32; i++) {
		cdf[i] = (u16)c;
		c = (c + h[i]) & 0xffff;
	}
	if (c) {
		qt = t32_lce_sdiv(1U << (tab->pdf_shift & 31), c);
		for (i = 0; i < 20; i++) {
			u32 v = cdf[i < 8 ? i : 2 * i - 7] * qt;

			out[i] = (u8)((v >> (tab->pdf_sh & 31)) + ((v >> (tab->pdf_rnd & 31)) & 1));
		}
	}
	st->ops->hist_adjust(out, par + 161, par + 181);
	if (st->mode != 4)
		st->ops->converge(par[119], par[120], par[121], prev, out);
	memcpy(prev, out, 20);
	return 0;
}

/*
 * Tisp_lce_soft_simd_v4, 16 tile groups with MXU2 (openimp #1322).
 *
 * The vendor runs the group part of Tisp_lce_soft_simd_v4 (blocks blk1 .. blk3 of t32_lce_v4_grp) in MXU2 lanes; the
 * scalar port costs ~3 ms per frame on the T32 (576 tiles, kworker ~7 % of the CPU at 25 fps).  This is the same
 * computation with the 32 bins of one tile in four 8 x u16 vectors (eight 4 x u32 vectors where the products need
 * 32 bits), tile after tile (blk1 of tile j only reads tile j, so blk1 .. blk3 run per tile; the scratch block ends
 * the same):
 *  - blk1: the saturating running sum as a vector scan (saturating adds commute), the threshold bins as the count of
 *    bins below each threshold (the sum never falls, so the first bin that reaches t is that count; a latched lane
 *    ends at bin 31 when the sum ends at 65535, as t32_lce_thres_search_simd), clip (minimum, saturating
 *    difference), the clipped mass as the 16 bit sum of the saturating pair sums;
 *  - blk2: the ramps as one piecewise linear product per bin, v = a * i + c (a, c per segment; a later segment
 *    overrides an earlier one where they overlap, as the scalar ramp writes do), rounded >> 15 (SRLRI), the
 *    exclusive cdf as a wrapping scan, the normalisation (cdf * qt, rounded >> d6c65) in 32 bit lanes;
 *  - blk3: the move towards the base and the limit against the previous row in 32 bit lanes (the vendor's
 *    t32_lce_16bit_data_converge_simd clamp order: hi first for elements 0..15, lo first for 16..19).
 * The ramp tables must be the vendor's d6be4 = 1 .. 32 and d6b64 = 32 .. 1 (t32_lce_v4_mx_ok); the scratch
 * w / b / cdf of the last tile are written as the scalar blk2 leaves them.
 * Bit-exact with t32_lce_v4_grp: tests/t32_lcemx_host.c (lane model) and the per-stream selftest on the device
 * (tx_isp_t32_blkirq.c), which keeps the scalar path when the two differ.
 */
#include "tx_isp_t32_mxu2.h"

/* vector registers */
#define MX_H0	0	/* 0..3: the tile's bins (u16) */
#define MX_S0	4	/* 4..7: running sums */
#define MX_X0	8	/* 8..11: clipped parts / temporaries */
#define MX_CL	12	/* clip level */
#define MX_T0	13	/* 13..15: the three thresholds */
#define MX_SU1	16	/* shift up by 1 / 2 / 4 halfwords (zero fill) */
#define MX_SU2	17
#define MX_SU4	18
#define MX_SD4	19	/* shift down by 4 / 2 / 1 halfwords */
#define MX_SD2	20
#define MX_SD1	21
#define MX_PK	22	/* two 4 x u32 -> 8 x u16 (low halves) */
#define MX_I	23	/* bin index 4k .. 4k + 3 (u32) */
#define MX_LT	24	/* compare mask */
#define MX_A	25	/* per lane slope / offset */
#define MX_C	26
#define MX_V	27	/* products */
#define MX_V2	28
#define MX_Q	29	/* normalisation factor / shift */
#define MX_SH	30
#define MX_T	31	/* temporary */
/* segment coefficients (blk2) reuse the threshold / sum registers: a1..a4 in 4..7, c1..c4 in 8..11 */

#define X80 0x80
static const u8 t32_lcemx_sel[19][16] __attribute__((aligned(16))) = {
	{ X80, X80, 0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26 },		/* SU1 */
	{ X80, X80, X80, X80, 0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22 },		/* SU2 */
	{ X80, X80, X80, X80, X80, X80, X80, X80, 0, 2, 4, 6, 8, 10, 12, 14 },	/* SU4 */
	{ 16, 18, 20, 22, 24, 26, 28, 30, X80, X80, X80, X80, X80, X80, X80, X80 },	/* SD4 */
	{ 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30, X80, X80, X80, X80 },	/* SD2 */
	{ 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30, X80, X80 },		/* SD1 */
	{ 0, 2, 8, 10, 16, 18, 24, 26, 1, 3, 9, 11, 17, 19, 25, 27 },		/* PK: t lanes 0..3, s lanes 0..3 */
	{ 0, 2, X80, X80, 4, 6, X80, X80, 8, 10, X80, X80, 12, 14, X80, X80 },	/* 7 WLO: u16 lanes 0..3 -> u32 */
	{ 16, 18, X80, X80, 20, 22, X80, X80, 24, 26, X80, X80, 28, 30, X80, X80 },	/* 8 WHI: lanes 4..7 -> u32 */
	{ 0, 8, 16, 24, 1, 9, 17, 25, X80, X80, X80, X80, X80, X80, X80, X80 },	/* 9 out 0..7: t, s lanes 0..3 */
	{ X80, X80, X80, X80, X80, X80, X80, X80, 8, 24, 9, 25, X80, X80, X80, X80 },	/* 10 out 8..11: t, s lanes 1, 3 */
	{ X80, X80, X80, X80, X80, X80, X80, X80, X80, X80, X80, X80, 8, 24, 9, 25 },	/* 11 out 12..15 */
	{ 8, 24, 9, 25, X80, X80, X80, X80, X80, X80, X80, X80, X80, X80, X80, X80 },	/* 12 out 16..19 */
	{ 0, X80, X80, X80, 2, X80, X80, X80, 4, X80, X80, X80, 6, X80, X80, X80 },	/* 13 bytes 0..3 -> u32 lanes */
	{ 8, X80, X80, X80, 10, X80, X80, X80, 12, X80, X80, X80, 14, X80, X80, X80 },	/* 14 bytes 4..7 */
	{ 16, X80, X80, X80, 18, X80, X80, X80, 20, X80, X80, X80, 22, X80, X80, X80 },	/* 15 bytes 8..11 */
	{ 24, X80, X80, X80, 26, X80, X80, X80, 28, X80, X80, X80, 30, X80, X80, X80 },	/* 16 bytes 12..15 */
	{ X80, X80, X80, X80, X80, X80, X80, X80, 0, 8, 16, 24, 1, 9, 17, 25 },	/* 17 lane bytes: t, s lanes 0..3 -> 8..15 */
	{ 0, 8, 16, 24, X80, X80, X80, X80, X80, X80, X80, X80, X80, X80, X80, X80 },	/* 18 lane bytes: t lanes 0..3 -> 0..3 */
};
#undef X80
static const u32 t32_lcemx_idx[32] __attribute__((aligned(16))) = {
	0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
	16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
};

/* the ramp tables the piecewise form assumes (t32_blk_tab_init, vendor d6be4 / d6b64) */
static inline int t32_lce_v4_mx_ok(const struct t32_lce_tab *tab)
{
	u32 i;

	for (i = 0; i < 32; i++)
		if (tab->up[i] != i + 1 || tab->down[i] != 32 - i)
			return 0;
	return 1;
}




/* the four 8 lane scans of MX_S0..3 side by side (independent chains), saturating or wrapping, then the carries */
#define MX_SH4(sel) do { VSHUFV(8, 4, 4, sel); VSHUFV(9, 5, 5, sel); VSHUFV(10, 6, 6, sel); VSHUFV(11, 7, 7, sel); } while (0)
#define MX_AD4(sat) do { \
	if (sat) { VADDUUH(4, 4, 8); VADDUUH(5, 5, 9); VADDUUH(6, 6, 10); VADDUUH(7, 7, 11); } \
	else { VADDH(4, 4, 8); VADDH(5, 5, 9); VADDH(6, 6, 10); VADDH(7, 7, 11); } \
} while (0)
#define MX_SCAN4(sat) do { \
	MX_SH4(MX_SU1); MX_AD4(sat); MX_SH4(MX_SU2); MX_AD4(sat); MX_SH4(MX_SU4); MX_AD4(sat); \
	VREPIH(MX_T, 4, 7); if (sat) VADDUUH(5, 5, MX_T); else VADDH(5, 5, MX_T); \
	VREPIH(MX_T, 5, 7); if (sat) VADDUUH(6, 6, MX_T); else VADDH(6, 6, MX_T); \
	VREPIH(MX_T, 6, 7); if (sat) VADDUUH(7, 7, MX_T); else VADDH(7, 7, MX_T); \
} while (0)

/* blk1 counts: per threshold register 13..15 the bins whose running sum (MX_S0..3) is below it, as negative lane
 * counts in 23..25 (16 bit), and the clipped mass (MX_X0) folded alongside; 26..28 / MX_T clobbered */
#define MX_CNT(k) do { \
	VCLTUH(26, MX_S0 + (k), 13); VCLTUH(27, MX_S0 + (k), 14); VCLTUH(28, MX_S0 + (k), 15); \
	VADDH(23, 23, 26); VADDH(24, 24, 27); VADDH(25, 25, 28); \
} while (0)
#define MX_FOLD(sel) do { \
	VSHUFV(26, 23, 23, sel); VSHUFV(27, 24, 24, sel); VSHUFV(28, 25, 25, sel); VSHUFV(MX_T, MX_X0, MX_X0, sel); \
	VADDH(23, 23, 26); VADDH(24, 24, 27); VADDH(25, 25, 28); VADDH(MX_X0, MX_X0, MX_T); \
} while (0)

/* blk2 ramp of bins k .. k + 7 as two independent chains: lanes k .. k + 3 (23 index, 24 mask, 25 a, 26 c) and
 * k + 4 .. (12, 29, 27, 28); a, c from the segment coefficients 4..7 / 8..11 (later segments from their start on),
 * v = a * i + c rounded >> 15, packed to 8 x u16 and added to the bins k .. k + 7 (k = 0, 8, 16, 24) */
#define MX_SEG(ra, rc, cmp) do { \
	VCLTUW(24, 23, cmp); VCLTUW(29, 12, cmp); \
	VBSELV(25, ra, 25, 24); VBSELV(27, ra, 27, 29); VBSELV(26, rc, 26, 24); VBSELV(28, rc, 28, 29); \
} while (0)
#define MX_RAMP2(k) do { \
	VLD(23, &t32_lcemx_idx[(k)]); VLD(12, &t32_lcemx_idx[(k) + 4]); \
	VORV(25, 4, 4); VORV(27, 4, 4); VORV(26, 8, 8); VORV(28, 8, 8); \
	if (s->narrow[j] != 1) \
		MX_SEG(5, 9, MX_T0); \
	MX_SEG(6, 10, MX_T0 + 1); \
	if (s->flat[j] != 1) \
		MX_SEG(7, 11, MX_T0 + 2); \
	VMULW(25, 25, 23); VMULW(27, 27, 12); VADDW(25, 25, 26); VADDW(27, 27, 28); \
	VSRLRIW(25, 25, 15); VSRLRIW(27, 27, 15); \
	VSHUFV(MX_T, 27, 25, MX_PK); VADDH(MX_H0 + (k) / 8, MX_H0 + (k) / 8, MX_T); \
} while (0)

/* normalisation of the cdf bins 8k .. 8k + 7 (MX_S0 + k; 23 / 24 = the u32 widening selectors), the row bytes into
 * 12 (bytes 0..15) / 13 (16..19); the scratch cdf of the last tile (jj == 15); 15 / 25..28 / MX_T clobbered */
#define MX_NORM2(k, jj) do { \
	VSHUFV(25, MX_S0 + (k), MX_S0 + (k), 23); VSHUFV(27, MX_S0 + (k) + 1, MX_S0 + (k) + 1, 23); \
	VSHUFV(26, MX_S0 + (k), MX_S0 + (k), 24); VSHUFV(28, MX_S0 + (k) + 1, MX_S0 + (k) + 1, 24); \
	VMULW(25, 25, MX_Q); VMULW(27, 27, MX_Q); VMULW(26, 26, MX_Q); VMULW(28, 28, MX_Q); \
	VSRLRW(25, 25, MX_SH); VSRLRW(27, 27, MX_SH); VSRLRW(26, 26, MX_SH); VSRLRW(28, 28, MX_SH); \
	if ((jj) == 15) { \
		if (k) { VSHUFV(MX_T, 26, 25, MX_PK); VST(MX_T, &s->cdf[8 * (k)]); } \
		VSHUFV(MX_T, 28, 27, MX_PK); VST(MX_T, &s->cdf[8 * (k) + 8]); \
	} \
	VLD(15, t32_lcemx_sel[9 + (k)]); \
	if ((k) == 0) { VSHUFV(12, 26, 25, 15); } else { VSHUFV(MX_T, 26, 25, 15); VORV(12, 12, MX_T); } \
	VLD(15, t32_lcemx_sel[10 + (k)]); \
	if ((k) + 1 < 3) { VSHUFV(MX_T, 28, 27, 15); VORV(12, 12, MX_T); } else { VSHUFV(13, 28, 27, 15); } \
} while (0)

/* clip of bins 8k .. 8k + 7: clipped part to MX_X0 + k, bins to the minimum */
#define MX_CLIP(k) do { VSUBUUH(MX_X0 + (k), MX_H0 + (k), MX_CL); VMINUH(MX_H0 + (k), MX_H0 + (k), MX_CL); } while (0)



/* blk3 of the row, 4 bytes (vector k of 5) in u32 lanes: the move towards the base (t32_lce_hist_adjust inlined, 32 bit
 * lanes), then unless mode 4 the limit against the previous row (t32_lce_16bit_data_converge_simd: elements 0..15 clamp
 * hi first, 16..19 lo first).  o = row lanes, t = previous row lanes; 12..15 = lo, hi, gain, 64; 10 / 11 / MX_T / 23 /
 * 24 / 27 / 28 are clobbered. */
#define MX_B3(o, t, k, conv) do { \
	VLD(MX_V, &st->b3[0][4 * (k)]); \
	VLD(MX_V2, &st->b3[2][4 * (k)]); \
	VLD(MX_T, &st->b3[3][4 * (k)]); \
	VCLTSW(MX_LT, o, MX_V); \
	VBSELV(MX_V2, MX_V2, MX_T, MX_LT); \
	VSUBW(o, o, MX_V); \
	VMULW(o, o, MX_V2); \
	VLD(MX_V, &st->b3[1][4 * (k)]); \
	VADDW(o, o, MX_V); \
	VSRLIW(o, o, 8); \
	if (conv) { \
		VADDW(MX_V, t, 12); VCLTSW(MX_I, MX_V, o);		/* up: t + lo < c */ \
		VADDW(MX_V, o, 12); VCLTSW(MX_LT, MX_V, t);	/* down: lo + c < t */ \
		VSUBW(MX_V, o, t); VSUBW(MX_V2, t, o); VBSELV(MX_V, MX_V2, MX_V, MX_I); \
		VMULW(MX_V, MX_V, 14); VADDW(MX_V, MX_V, 15); VSRLIW(MX_V, MX_V, 7); \
		VCLTSW(10, MX_V, 12); VCLTSW(11, 13, MX_V);	/* d < lo, hi < d, both on d itself */ \
		if ((k) < 4) { \
			VBSELV(MX_V, MX_V, 12, 10); VBSELV(MX_V, MX_V, 13, 11); \
		} else { \
			VBSELV(MX_V, MX_V, 13, 11); VBSELV(MX_V, MX_V, 12, 10); \
		} \
		VSUBW(MX_V2, t, MX_V); VBSELV(o, o, MX_V2, MX_LT); \
		VADDW(MX_V2, t, MX_V); VBSELV(o, o, MX_V2, MX_I); \
	} \
} while (0)

/* the ramp of the scalar blk2 for tile j, for the scratch w / b of the last tile only */
static inline void t32_lce_v4_mx_scr(struct t32_lce_v4_st *st, u32 j)
{
	const struct t32_lce_tab *tab = st->ops->tab;
	struct t32_lce_v4_scr *s = &st->s;
	u32 lo = s->lo[j], mid = s->mid[j], hi = s->hi[j];

	if (s->narrow[j] == 1) {
		t32_lce_v4_ramp(s, 0, mid, t32_lce_v4_w(tab, (int)mid - 1) * s->half[j], tab->up, 0);
	} else {
		t32_lce_v4_ramp(s, 0, lo, t32_lce_v4_w(tab, (int)lo - 1) * s->quart_lo[j], tab->down, 32 - (int)lo);
		t32_lce_v4_ramp(s, lo, mid, t32_lce_v4_w(tab, (int)(mid - lo) - 1) * s->quart_mid[j], tab->up, 0);
	}
	if (s->flat[j] == 1) {
		t32_lce_v4_ramp(s, mid, 32, t32_lce_v4_w(tab, 31 - (int)mid) * s->rem[j], tab->down, (int)mid);
	} else {
		t32_lce_v4_ramp(s, mid, hi, t32_lce_v4_w(tab, (int)(hi - mid) - 1) * s->quart_hi[j], tab->down, 32 - (int)hi + (int)mid);
		t32_lce_v4_ramp(s, hi, 32, t32_lce_v4_w(tab, 31 - (int)hi) * s->rest[j], tab->up, 0);
	}
}

/* one 16 tile group as t32_lce_v4_grp; called between t32_mx_begin / t32_mx_end */
static inline void t32_lce_v4_mx_grp(struct t32_lce_v4_st *st, u32 tile0, u32 q)
{
	const struct t32_lce_tab *tab = st->ops->tab;
	struct t32_lce_v4_scr *s = &st->s;
	const u16 *thr = st->band + 3 * q;
	u32 clip = st->par[201 + q], pshift = tab->pdf_shift & 31, j;

	VLD(MX_SU1, t32_lcemx_sel[0]);
	VLD(MX_SU2, t32_lcemx_sel[1]);
	VLD(MX_SU4, t32_lcemx_sel[2]);
	VLD(MX_SD4, t32_lcemx_sel[3]);
	VLD(MX_SD2, t32_lcemx_sel[4]);
	VLD(MX_SD1, t32_lcemx_sel[5]);
	VLD(MX_PK, t32_lcemx_sel[6]);
	VMFW(MX_SH, tab->pdf_sh & 31);
	for (j = 0; j < 20; j++) {
		st->b3[0][j] = tab->adj_base[j];
		st->b3[1][j] = tab->adj_base[j] * 256U + 128U;
		st->b3[2][j] = st->par[161 + j];
		st->b3[3][j] = st->par[181 + j];
	}
	for (j = 0; j < 16; j++) {
		u32 tile = (tile0 + j) & 0xffff, n0, n1, n2, sat, exc, quart, a, b, lo, mid, hi, x, c, qt, w4;
		u8 *hp = st->w + tile * 64, *sv = st->w + T32_LCE_V4_SAVE + tile * 64;
		u8 *out = st->w + T32_LCE_V4_OUT + tile * 20;
		/* ---- blk1: save, thresholds of the unclipped bins, clip, clipped mass ---- */
		VLD(MX_H0, hp); VLD(MX_H0 + 1, hp + 16); VLD(MX_H0 + 2, hp + 32); VLD(MX_H0 + 3, hp + 48);
		VST(MX_H0, sv); VST(MX_H0 + 1, sv + 16); VST(MX_H0 + 2, sv + 32); VST(MX_H0 + 3, sv + 48);
		VORV(MX_S0, MX_H0, MX_H0); VORV(MX_S0 + 1, MX_H0 + 1, MX_H0 + 1);
		VORV(MX_S0 + 2, MX_H0 + 2, MX_H0 + 2); VORV(MX_S0 + 3, MX_H0 + 3, MX_H0 + 3);
		VMFH(MX_CL, clip);
		VMFH(MX_T0, thr[0]); VMFH(MX_T0 + 1, thr[1]); VMFH(MX_T0 + 2, thr[2]);
		MX_SCAN4(1);
		MX_CLIP(0); MX_CLIP(1); MX_CLIP(2); MX_CLIP(3);
		VADDUUH(MX_X0, MX_X0, MX_X0 + 1); VADDUUH(MX_X0 + 2, MX_X0 + 2, MX_X0 + 3); VADDUUH(MX_X0, MX_X0, MX_X0 + 2);
		VCLTUH(23, MX_S0, 13); VCLTUH(24, MX_S0, 14); VCLTUH(25, MX_S0, 15);
		MX_CNT(1); MX_CNT(2); MX_CNT(3);
		MX_FOLD(MX_SD4); MX_FOLD(MX_SD2); MX_FOLD(MX_SD1);
		sat = VMTUH(MX_S0 + 3, 7) == 0xffff;
		n0 = (0x10000U - VMTUH(23, 0)) & 0xffffU;
		n1 = (0x10000U - VMTUH(24, 0)) & 0xffffU;
		n2 = (0x10000U - VMTUH(25, 0)) & 0xffffU;
		exc = VMTUH(MX_X0, 0);
		lo = n0 == 32 ? 8 : sat ? 31 : n0;
		mid = n1 == 32 ? 16 : sat ? 31 : n1;
		hi = n2 == 32 ? 24 : sat ? 31 : n2;
		s->exc[j] = (u16)exc;
		a = (int)mid - (int)lo > 2;
		b = t32_lce_v4_subus(hi, mid) > 2;
		quart = t32_lce_v4_addus16(exc, 2) >> 2;
		s->narrow[j] = !a;
		s->half[j] = a ? 0 : (u16)(t32_lce_v4_addus16(exc, 1) >> 1);
		s->quart_lo[j] = s->quart_mid[j] = a ? (u16)quart : 0;
		s->flat[j] = !b;
		s->quart_hi[j] = b ? (u16)quart : 0;
		if (a)
			exc = t32_lce_v4_subus(t32_lce_v4_subus(exc, quart), quart);
		else
			exc = t32_lce_v4_subus(exc, s->half[j]);
		s->rem[j] = b ? 0 : (u16)exc;
		s->rest[j] = b ? (u16)t32_lce_v4_subus(exc, quart) : 0;
		if (hi == 0)
			lo = mid = hi = 1;
		s->lo[j] = (u8)lo;
		s->mid[j] = (u8)mid;
		s->hi[j] = (u8)hi;

		/* ---- blk2: v = a * i + c per segment (later segments win from their start on), rounded >> 15 ---- */
		if (s->narrow[j] == 1) {
			x = t32_lce_v4_w(tab, (int)mid - 1) * s->half[j];		/* x * (i + 1) */
			VMFW(4, x); VMFW(8, x);
		} else {
			x = t32_lce_v4_w(tab, (int)lo - 1) * s->quart_lo[j];		/* x * (lo - i) */
			VMFW(4, 0U - x); VMFW(8, x * lo);
			x = t32_lce_v4_w(tab, (int)(mid - lo) - 1) * s->quart_mid[j];	/* x * (i - lo + 1) */
			VMFW(5, x); VMFW(9, x * (1U - lo));
		}
		if (s->flat[j] == 1) {
			x = t32_lce_v4_w(tab, 31 - (int)mid) * s->rem[j];		/* x * (32 - i) */
			VMFW(6, 0U - x); VMFW(10, x * 32U);
		} else {
			x = t32_lce_v4_w(tab, (int)(hi - mid) - 1) * s->quart_hi[j];	/* x * (hi - i) */
			VMFW(6, 0U - x); VMFW(10, x * hi);
			x = t32_lce_v4_w(tab, 31 - (int)hi) * s->rest[j];		/* x * (i - hi + 1) */
			VMFW(7, x); VMFW(11, x * (1U - hi));
		}
		VMFW(MX_T0, lo); VMFW(MX_T0 + 1, mid); VMFW(MX_T0 + 2, hi);
		MX_RAMP2(0); MX_RAMP2(8); MX_RAMP2(16); MX_RAMP2(24);
		VST(MX_H0, hp); VST(MX_H0 + 1, hp + 16); VST(MX_H0 + 2, hp + 32); VST(MX_H0 + 3, hp + 48);

		/* exclusive cdf (16 bit wrap) and its total */
		VORV(MX_S0, MX_H0, MX_H0); VORV(MX_S0 + 1, MX_H0 + 1, MX_H0 + 1);
		VORV(MX_S0 + 2, MX_H0 + 2, MX_H0 + 2); VORV(MX_S0 + 3, MX_H0 + 3, MX_H0 + 3);
		MX_SCAN4(0);
		c = VMTUH(MX_S0 + 3, 7);
		VSUBH(MX_S0, MX_S0, MX_H0); VSUBH(MX_S0 + 1, MX_S0 + 1, MX_H0 + 1);
		VSUBH(MX_S0 + 2, MX_S0 + 2, MX_H0 + 2); VSUBH(MX_S0 + 3, MX_S0 + 3, MX_H0 + 3);
		if (j == 15) {
			t32_lce_v4_mx_scr(st, j);
			VST(MX_S0, &s->cdf[0]);
		}

		/* normalised to 1 << d6c67: rshr (cdf * qt, d6c65) in 32 bit lanes; the 20 byte row */
		qt = t32_lce_sdiv(1U << pshift, c);
		VMFW(MX_Q, qt);
		VLD(23, t32_lcemx_sel[7]); VLD(24, t32_lcemx_sel[8]);
		MX_NORM2(0, j); MX_NORM2(2, j);
		VORV(MX_A, 12, 12); VORV(MX_C, 13, 13);
		/* ---- blk3: the row bytes to u32 lanes (0..4), previous row (5..9), adjust + limit, back to bytes ---- */
		{
			u8 *prev = st->w + T32_LCE_V4_PREV + tile * 20;
			u32 conv = st->mode != 4;

			VLD(MX_T, t32_lcemx_sel[13]); VSHUFV(0, MX_A, MX_A, MX_T); VSHUFV(4, MX_C, MX_C, MX_T);
			VLD(MX_T, t32_lcemx_sel[14]); VSHUFV(1, MX_A, MX_A, MX_T);
			VLD(MX_T, t32_lcemx_sel[15]); VSHUFV(2, MX_A, MX_A, MX_T);
			VLD(MX_T, t32_lcemx_sel[16]); VSHUFV(3, MX_A, MX_A, MX_T);
			if (conv) {
				memcpy(&w4, prev + 16, 4);
				VLD(MX_V, prev);
				VMFW(MX_V2, w4);
				VLD(MX_T, t32_lcemx_sel[13]); VSHUFV(5, MX_V, MX_V, MX_T); VSHUFV(9, MX_V2, MX_V2, MX_T);
				VLD(MX_T, t32_lcemx_sel[14]); VSHUFV(6, MX_V, MX_V, MX_T);
				VLD(MX_T, t32_lcemx_sel[15]); VSHUFV(7, MX_V, MX_V, MX_T);
				VLD(MX_T, t32_lcemx_sel[16]); VSHUFV(8, MX_V, MX_V, MX_T);
				VMFW(12, st->par[120] & 0xff); VMFW(13, st->par[121] & 0xff); VMFW(14, st->par[119]); VMFW(15, 64);
			}
			MX_B3(0, 5, 0, conv); MX_B3(1, 6, 1, conv); MX_B3(2, 7, 2, conv); MX_B3(3, 8, 3, conv);
			MX_B3(4, 9, 4, conv);
			VLD(MX_T, t32_lcemx_sel[9]); VSHUFV(MX_A, 1, 0, MX_T);
			VLD(MX_T, t32_lcemx_sel[17]); VSHUFV(MX_C, 3, 2, MX_T); VORV(MX_A, MX_A, MX_C);
			VLD(MX_T, t32_lcemx_sel[18]); VSHUFV(MX_C, 4, 4, MX_T);
			w4 = VMTUW(MX_C, 0);
			VST(MX_A, out);
			memcpy(out + 16, &w4, 4);
			VST(MX_A, prev);
			memcpy(prev + 16, &w4, 4);
		}
	}
}

/* the tiles of quadrant q in tile row row, columns from .. to - 1: 16 tile groups while 16 columns are left, then one by one */
static inline int t32_lce_v4_quad(struct t32_lce_v4_st *st, u32 row, u32 from, u32 to, u32 q)
{
	u32 col = from;

	for (; col + 16 <= to; col += 16) {
		if (st->mx)
			t32_lce_v4_mx_grp(st, (row * 32 + col) & 0xffff, q);
		else
			t32_lce_v4_grp(st, (row * 32 + col) & 0xffff, q);
	}
	for (; col < to; col++)
		if (t32_lce_v4_blk4(st, (row * 32 + col) & 0xffff, q) < 0)
			return -1;
	return 0;
}

/* Tisp_lce_soft_simd_v4: rows 0 .. par[12] - 1 with quadrants 0 / 1, the rest of the 18 rows with 2 / 3 */
static inline int t32_lce_v4(const u8 *par, u8 *w, u32 mode, const u16 *band, const struct t32_lce_v4_ops *ops,
			     struct t32_lce_v4_st *st)
{
	u32 row, rq;

	if (par[12] > 18 || par[13] > 32)
		return -1;
	memset(st, 0, sizeof(*st));
	st->par = par;
	st->w = w;
	st->mode = mode & 0xff;
	st->band = band;
	st->ops = ops;
	st->mx = ops->mx && t32_lce_v4_mx_ok(ops->tab);
	for (row = 0; row < 18; row++) {
		rq = row < par[12] ? 0 : 2;
		if (t32_lce_v4_quad(st, row, 0, par[13], rq) < 0 || t32_lce_v4_quad(st, row, par[13], 32, rq + 1) < 0)
			return -1;
	}
	return 0;
}

#endif /* TX_ISP_T32_LCE_H */
