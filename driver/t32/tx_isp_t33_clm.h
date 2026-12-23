/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) CLM (colour lookup), module list 19, IQ bin section 20
 * (0x40 bytes) and its payload (sec[0x3b] knots: first all u16 tables of
 * 0x836 bytes = s16 colour temperature + 1050 u16, then all byte tables of
 * 1050 bytes): tisp_clm_init -> tisp_csc_get, tisp_clm_ct_interp (forced),
 * tisp_clm_calc_para_refresh, tisp_clm_t33_write_reg + tisp_clm_t33_write_lut
 * (two LUT halves through the 0x320c4 / 0x32104 ports, 105 entries of four
 * words each).
 *
 * The CT interpolation keeps the vendor's upper threshold, which reads the
 * knot temperature at a u16 stride of 0x41a instead of 0x41b and compares
 * it unsigned (only used between two knots; on PRJ008 it reads 0, so 0 - hyst
 * wraps and every CT between the knot bands interpolates; at the init CT
 * 5000 K the bins take the last knot).  QEMU trace of the vendor module (openimp #388): list 19 word-equal.
 * Binary oracle: tests/t33_binoracle/clmct.conf (CT), clmwr.conf (registers, LUT).
 */
#ifndef TX_ISP_T33_CLM_H
#define TX_ISP_T33_CLM_H

#include "tx_isp_t33_blk.h"

#define T33_MOD_CLM		19
#define T33_SEC_CLM		20
#define T33_CLM_SEC_BYTES	0x40U
#define T33_CLM_N		1050U
#define T33_CLM_KNOT16		0x836U
#define T33_CLM_KNOT8		0x41aU
#define T33_CLM_KNOT16_UP	0x834U	/* the stride of the vendor's upper threshold read */

/* section 20 (LE u16 unless noted) */
#define T33_CLM_S_R40		0x04	/* 11 bits of register 0x10040 */
#define T33_CLM_S_PAIR		0x06	/* three pairs of 10-bit words: 0x10094 .. 0x1009c */
#define T33_CLM_S_RANGE		0x12	/* two ranges (from, to; 11 bits): 0x100a0 / 0x100a4 */
#define T33_CLM_S_HYST		0x1a	/* CT hysteresis of each knot */
#define T33_CLM_S_BIT12		0x3a	/* bytes: bits 12 / 0 / 4 / 8 of register 0x10090 */
#define T33_CLM_S_KNOTS		0x3b	/* byte: number of CT knots in the payload */
#define T33_CLM_S_BIT0		0x3c
#define T33_CLM_S_BIT4		0x3d
#define T33_CLM_S_BIT8		0x3e

/* the CSC set of tisp_csc_get: mode word, two 3x3 s32 matrices */
#define T33_CLM_CSC_BYTES	0x5cU
#define T33_CLM_CSC_M1		0x04U
#define T33_CLM_CSC_M2		0x30U
#define T33_CLM_CSC_USER	6U	/* mode: limits from matrix 1 */

/* the LUT: 15 rows of 70 entries; each half takes 35 of a row in groups of five (four list words) */
#define T33_CLM_ROWS		15U
#define T33_CLM_ROW		70U
#define T33_CLM_GROUPS		7U
#define T33_CLM_GROUP		5U
/* list slots of LUT half h: port word before the data, first data word, port word after */
#define T33_CLM_LUT_OPEN(h)	(19U + 425U * (h))
#define T33_CLM_LUT_DATA(h)	(21U + 425U * (h))
#define T33_CLM_LUT_CLOSE(h)	(442U + 425U * (h))
#define T33_CLM_LUT_START	0x101U
#define T33_CLM_LUT_END		0x680102U

static const struct t33_tcmd t33_clm_tmpl[] = {
	{ 0x10010, 1, 0 }, { 0x10040, 6, 0 }, { 0x10090, 8, 0 }, { 0x320c0, 1, 0 }, { 0x320c4, 420, 1 },
	{ 0x320c0, 1, 0 }, { 0x32100, 1, 0 }, { 0x32104, 420, 1 }, { 0x32100, 1, 0 },
};

/* list slot of a register of the first three template runs */
static inline u32 t33_clm_slot(u32 reg)
{
	if (reg == 0x10010)
		return 1;
	return reg < 0x10090 ? 3 + (reg - 0x10040) / 4 : 10 + (reg - 0x10090) / 4;
}
#define T33_CLM_W(l, reg, x)	T33_SW(l, t33_clm_slot(reg), x)

static inline u32 t33_clm_g16(const u8 *p, u32 off)
{
	return t32_tp_le16(p + off);
}

/* tisp_clm_itp */
static inline int t33_clm_itp(int a, int b, u32 f)
{
	int x = (int)((u32)(b - a) * f);

	return (s16)(a + (s16)((x >> 12) + ((x >> 11) & 1)));
}

/* tisp_clm_calc_para_refresh: reciprocal of d with its shift */
static inline void t33_clm_recip(int d, u32 *val, u32 *shift)
{
	u32 s;

	if (d < 3) {
		*val = d == 2 ? 0x200 : 0;
		*shift = 0;
		return;
	}
	for (s = 1; s < 10 && d > (2 << s); s++)
		;
	*val = (u16)(((d >> 1) + (0x400 << s)) / d);
	*shift = s;
}

/* colour temperature of knot k (payload) and its hysteresis (section) */
static inline int t33_clm_knot_ct(const u8 *knot16, int k)
{
	return (int)(s16)t33_clm_g16(knot16, (u32)k * T33_CLM_KNOT16);
}

static inline int t33_clm_knot_hy(const u8 *sec, int k)
{
	return (int)t33_clm_g16(sec, T33_CLM_S_HYST + 2 * (u32)k);
}

/* byte j / word j of knot k */
static inline int t33_clm_knot_b(const u8 *knot8, int k, int j)
{
	return (signed char)knot8[(u32)k * T33_CLM_KNOT8 + (u32)j];
}

static inline u32 t33_clm_knot_w(const u8 *knot16, int k, int j)
{
	return t33_clm_g16(knot16, (u32)k * T33_CLM_KNOT16 + 2 + 2 * (u32)j);
}

/* tisp_clm_ct_interp (forced): b8 / w16 the 1050 byte / u16 entries */
static inline int t33_clm_ct(const u8 *sec, const u8 *lut, u32 lutbytes, int ct, u8 *b8, u16 *w16)
{
	int n = sec[T33_CLM_S_KNOTS], i, lo = 0, j, src = 0;
	const u8 *knot16 = lut, *knot8 = lut + n * T33_CLM_KNOT16;

#define KCT(k)	t33_clm_knot_ct(knot16, k)
#define HY(k)	t33_clm_knot_hy(sec, k)
	if (n < 1 || lutbytes < (u32)n * (T33_CLM_KNOT16 + T33_CLM_KNOT8))
		return -1;
	if (n == 1 || ct <= KCT(0)) {
		src = 0;
	} else if (ct >= KCT(n - 1)) {
		src = n - 1;
	} else {
		for (i = 1; i < n && ct > KCT(i); i++)
			;
		if (i >= n)
			return 0;
		lo = i - 1;
		if (ct <= KCT(lo) + HY(lo)) {
			src = lo;
		} else if ((u32)ct < (u32)((int)(s16)t33_clm_g16(knot16, (u32)i * T33_CLM_KNOT16_UP) - HY(i))) {	/* unsigned, as the vendor */
			int up = KCT(i) - HY(i), base = KCT(lo) + HY(lo);
			u32 f;

			if (up <= ct)
				return -1;
			f = (u32)((ct - base) * 0x1000) / (u32)(up - base);
			for (j = 0; j < (int)T33_CLM_N; j++) {
				b8[j] = (u8)t33_clm_itp(t33_clm_knot_b(knot8, lo, j), t33_clm_knot_b(knot8, i, j), f);
				w16[j] = (u16)t33_clm_itp((s16)t33_clm_knot_w(knot16, lo, j),
							  (s16)t33_clm_knot_w(knot16, i, j), f);
			}
			return 0;
		} else {
			src = i;
		}
	}
#undef KCT
#undef HY
	memcpy(b8, knot8 + src * T33_CLM_KNOT8, T33_CLM_N);
	for (j = 0; j < (int)T33_CLM_N; j++)
		w16[j] = (u16)t33_clm_knot_w(knot16, src, j);
	return 0;
}

/* the knot segment of tisp_clm_ct_interp: 2k on knot k, 2k + 1 between k and k + 1, n outside */
static inline int t33_clm_seg(const u8 *sec, const u8 *lut, int ct)
{
	int n = sec[T33_CLM_S_KNOTS], i;

#define KCT(k)	t33_clm_knot_ct(lut, k)
#define HY(k)	t33_clm_knot_hy(sec, k)
	if (n < 1 || !(KCT(0) + HY(0) < ct) || !(ct < KCT(n - 1) - HY(n - 1)))
		return KCT(0) + HY(0) < ct ? n : 0;
	for (i = 1; i < n; i++) {
		if (ct < KCT(i) - HY(i)) {
			if (KCT(i - 1) + HY(i - 1) < ct)
				return (2 * (i - 1) + 1) & 0xff;
		} else if (ct <= KCT(i) + HY(i)) {
			return (2 * i) & 0xff;
		}
	}
	return n;
#undef KCT
#undef HY
}

/*
 * tisp_clm_ct_interp not forced (tisp_clm_ct_update): keep the old tables
 * (return 1) when the CT stays in the kept even segment *seg or within the
 * hysteresis hy (clm_info u16 + 0x898) of the kept CT *last (clm_info word
 * 0x18, the distance taken unsigned as the vendor); else keep ct and its
 * segment and return 0 (the caller interpolates, t33_clm_ct, and writes).
 */
static inline int t33_clm_ct_gate(const u8 *sec, const u8 *lut, int ct, u32 *last, u8 *seg, u32 hy)
{
	int s = t33_clm_seg(sec, lut, ct);
	u32 d = (u32)ct <= *last ? *last - (u32)ct : (u32)ct - *last;

	if (*seg == (u8)s && !(s & 1))
		return 1;
	if ((int)d <= (int)hy)
		return 1;
	*last = (u32)ct;
	*seg = (u8)s;
	return 0;
}

/* tisp_round_int64(x, 6), then the absolute value */
static inline u32 t33_clm_r6(int x)
{
	int r = (int)((x >> 6) + ((x >> 5) & 1));

	return (u32)(r < 0 ? -r : r);
}

/* coefficient k of a CSC matrix as the registers take it */
static inline u32 t33_clm_coef(const u8 *m, u32 k)
{
	return t33_clm_r6(t33_s32(m + 4 * k));
}

/* tisp_clm_calc_para_refresh (vendor 0xd6a38): the reciprocals of the two section ranges */
struct t33_clm_div {
	u32 val[2];
	u32 shift[2];
};

static inline void t33_clm_calc(const u8 *sec, struct t33_clm_div *d)
{
	unsigned int k;

	for (k = 0; k < 2; k++) {
		u32 from = t33_clm_g16(sec, T33_CLM_S_RANGE + 4 * k), to = t33_clm_g16(sec, T33_CLM_S_RANGE + 4 * k + 2);

		t33_clm_recip((int)to - (int)from, &d->val[k], &d->shift[k]);
	}
}

/* the two 10-bit limits of register 0x10054 by CSC mode: low field, high field */
static const u16 t33_clm_lim[6][2] = {
	{ 0x242, 0x2da }, { 0x238, 0x2b1 }, { 0x228, 0x28a }, { 0x222, 0x272 }, { 0x220, 0x2b6 }, { 0x21c, 0x295 },
};

/*
 * A limit of the user CSC mode from matrix coefficient c (16.16): below 1.0
 * the mode 0 limit dflt, above it 2^26 / (1.0 - c) rounded - a signed
 * division with a negative divisor, as the vendor does it (0xd7374 / 0xd73a4;
 * openimp #1806).  c = 1.0: the vendor divides by zero; here the mode 0 limit
 * (docs/BEYOND_VENDOR.md).
 */
static inline u32 t33_clm_user_lim(int c, u32 dflt)
{
	int q;

	if (c >> 16 <= 0 || c == 0x10000)
		return dflt;
	q = 0x8000000 / (0x10000 - c);
	return (u32)((q >> 1) + (q & 1));
}

/*
 * tisp_clm_t33_write_reg (vendor 0xd7150) up to its LUT call: the block's
 * registers from the section, the CSC set and the range reciprocals.
 */
static inline void t33_clm_regs(const u8 *sec, const u8 *csc, const struct t33_clm_div *d, u32 *l)
{
	const u8 *m1 = csc + T33_CLM_CSC_M1, *m2 = csc + T33_CLM_CSC_M2;
	u32 mode = t33_le32(csc), lim_lo = 0, lim_hi = 0, k;

	if (mode < ARRAY_SIZE(t33_clm_lim)) {
		lim_lo = t33_clm_lim[mode][0];
		lim_hi = t33_clm_lim[mode][1];
	} else if (mode == T33_CLM_CSC_USER) {
		lim_hi = t33_clm_user_lim(t33_s32(m1), t33_clm_lim[0][1]);
		lim_lo = t33_clm_user_lim(t33_s32(m1 + 8), t33_clm_lim[0][0]);
	}
	T33_CLM_W(l, 0x10040, t33_clm_g16(sec, T33_CLM_S_R40) & 0x7ff);
	T33_CLM_W(l, 0x10044, (t33_clm_coef(m2, 7) & 0x7ff) << 16 | (t33_clm_coef(m2, 2) & 0x7ff));
	T33_CLM_W(l, 0x10048, (t33_clm_coef(m2, 4) & 0x1ff) << 16 | (t33_clm_coef(m2, 5) & 0x3ff));
	T33_CLM_W(l, 0x1004c, (t33_clm_coef(m1, 1) & 0x3ff) << 16 | (t33_clm_coef(m1, 0) & 0x1ff));
	T33_CLM_W(l, 0x10050, t33_clm_coef(m1, 2) & 0xff);
	T33_CLM_W(l, 0x10054, (lim_hi & 0x3ff) << 16 | (lim_lo & 0x3ff));
	T33_CLM_W(l, 0x10090, (sec[T33_CLM_S_BIT12] & 1U) << 12 | (sec[T33_CLM_S_BIT0] & 1U) |
			      (sec[T33_CLM_S_BIT4] & 1U) << 4 | (sec[T33_CLM_S_BIT8] & 1U) << 8);
	for (k = 0; k < 3; k++)
		T33_CLM_W(l, 0x10094 + 4 * k, (t33_clm_g16(sec, T33_CLM_S_PAIR + 4 * k + 2) & 0x3ff) << 16 |
					      (t33_clm_g16(sec, T33_CLM_S_PAIR + 4 * k) & 0x3ff));
	for (k = 0; k < 2; k++)
		T33_CLM_W(l, 0x100a0 + 4 * k, (t33_clm_g16(sec, T33_CLM_S_RANGE + 4 * k + 2) & 0x7ff) << 16 |
					      (t33_clm_g16(sec, T33_CLM_S_RANGE + 4 * k) & 0x7ff));
	T33_CLM_W(l, 0x100a8, (d->val[1] & 0x3ff) << 16 | (d->val[0] & 0x3ff));
	T33_CLM_W(l, 0x100ac, (d->shift[1] & 0xf) << 8 | (d->shift[0] & 0xf));
	T33_CLM_W(l, 0x10010, 1);
}

/*
 * One group of five entries as four list words: the five bytes (7 bits each)
 * and four of the five words (9 bits each).  As the vendor: the first word of
 * a group is not in the LUT and the second fills two fields.
 */
static inline void t33_clm_lut_group(const u8 *b, const u16 *w, u32 *l, u32 slot)
{
	u32 b4 = b[4] & 0x7fU, w1 = w[1] & 0x1ffU, w3 = w[3] & 0x1ffU;

	T33_SW(l, slot, (b[0] & 0x7fU) | (b[1] & 0x7fU) << 7 | (b[2] & 0x7fU) << 14 | (b[3] & 0x7fU) << 21 | b4 << 28);
	T33_SW(l, slot + 1, b4 >> 4);
	T33_SW(l, slot + 2, w1 | w1 << 9 | (w[2] & 0x1ffU) << 18 | w3 << 27);
	T33_SW(l, slot + 3, w3 >> 5 | (w[4] & 0x1ffU) << 4);
}

/* both halves of each row through their ports: the stores of tisp_clm_t33_write_lut (vendor 0xd6d10) */
static inline void t33_clm_lut(const u8 *b8, const u16 *w16, u32 *l)
{
	u32 h, row, g, slot;

	for (h = 0; h < 2; h++) {
		slot = T33_CLM_LUT_DATA(h);
		T33_SW(l, T33_CLM_LUT_OPEN(h), T33_CLM_LUT_START);
		for (row = 0; row < T33_CLM_ROWS; row++)
			for (g = 0; g < T33_CLM_GROUPS; g++, slot += 4) {
				u32 e = T33_CLM_ROW * row + T33_CLM_ROW / 2 * h + T33_CLM_GROUP * g;

				t33_clm_lut_group(b8 + e, w16 + e, l, slot);
			}
		T33_SW(l, T33_CLM_LUT_CLOSE(h), T33_CLM_LUT_END);
	}
}

/*
 * Block init into list l (capacity cap words): sec section 20, lut / lutbytes
 * its payload, csc_get the vendor's tisp_csc_get (the 92-byte CSC set of
 * csc_para), ct the init colour temperature.  Returns the list length, -1 on
 * a refused section.  The vendor's LUT writer ends with a second store of
 * 0x10040 and 0x10010 (same values): one list word each here.
 */
#ifdef __KERNEL__
#define T33_CLM_FN	static noinline_for_stack __maybe_unused int
#else
#define T33_CLM_FN	static inline int
#endif
T33_CLM_FN t33_clm_init(const u8 *sec, const u8 *lut, u32 lutbytes, int (*csc_get)(u32 ch, u8 *out), int ct,
			u32 *l, u32 cap)
{
	static u8 csc[T33_CLM_CSC_BYTES];
	static u8 b8[T33_CLM_N];	/* callers are serialised (stream-on) */
	static u16 w16[T33_CLM_N];
	struct t33_clm_div div;
	int len;

	if (csc_get(0, csc))
		return -1;
	if (t33_clm_ct(sec, lut, lutbytes, ct, b8, w16) < 0)
		return -1;
	len = t33_rcfg_tmpl_init(l, cap, t33_clm_tmpl, ARRAY_SIZE(t33_clm_tmpl));
	if (len <= 0)
		return len;
	t33_clm_calc(sec, &div);
	t33_clm_regs(sec, csc, &div, l);
	t33_clm_lut(b8, w16, l);
	return len;
}

#endif /* TX_ISP_T33_CLM_H */
