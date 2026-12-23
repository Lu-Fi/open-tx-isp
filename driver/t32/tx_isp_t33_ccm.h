/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) colour correction (CCM), module list 10, IQ bin section 12
 * (0x760 bytes) and its payload (sec[0x75e] knots of 10 s32: colour
 * temperature, 3x3 matrix): tisp_ccm_init -> tisp_ccm_interp_by_ct,
 * tisp_ccm_interp_by_ev, tisp_ccm_no_interp, tisp_ccm_calc_para_refresh
 * (func_ccm_calc_single_ks: arguments from the disassembly, |d out| and
 * |d in| as 64 bit), tisp_ccm_write_reg(0) slot stores.  Block state as
 * the vendor's word array (0x290 bytes, ccm_sp / ccm_ip / ccm_ap defaults).
 *
 * Section: +4/+8/+0x68 enables, +0xc 12 EV points (EV >> 20), +0x3c EV
 * hysteresis, +0x40 manual matrix flag with the matrix at +0x44, then
 * 12-point EV tables (stride 0x30) at +0x6c (12 tables), +0x2b0, +0x434,
 * +0x5b8 (8 each) behind the enables at +0x2ac/+0x430/+0x5b4, +0x738 CT
 * hysteresis, +0x73a u16 per-knot hysteresis, +0x75d copy flag.
 * Init: CT 5000 K (ccm_ip), EV 0 as the T32 init (the PRJ008 EV tables
 * are flat, so the EV does not show in the trace).  QEMU trace of the
 * vendor module (openimp #388): list 10 word-equal.
 */
#ifndef TX_ISP_T33_CCM_H
#define TX_ISP_T33_CCM_H

#include "tx_isp_t33_blk.h"
#include "tx_isp_t33_ccmsm.h"

#define T33_MOD_CCM		10
#define T33_SEC_CCM		12
#define T33_CCM_SEC_BYTES	0x760U
#define T33_CCM_WORDS		0xa4U
#define T33_CCM_INIT_CT		5000U
#define T33_CCM_INIT_EV		0U

static const struct t33_tcmd t33_ccm_tmpl[] = {
	{ 0x09010, 1, 0 }, { 0x09040, 9, 0 }, { 0x09084, 1, 0 }, { 0x0907c, 5, 1 }, { 0x09088, 12, 1 },
	{ 0x090b4, 3, 1 },
};

/* section 12: what the CT interpolation reads */
#define T33_CCM_S_MANUAL	0x40	/* word: take the matrix at _MANUAL_M */
#define T33_CCM_S_MANUAL_M	0x44
#define T33_CCM_S_KNOT_HY	0x73a	/* u16 per knot: half width of its CT band */
#define T33_CCM_S_COPY_AP	0x75d	/* byte 1: the CT matrix also goes to ccm_ap */
#define T33_CCM_S_KNOTS		0x75e	/* byte: knots in the payload */
#define T33_CCM_KNOT_BYTES	40U	/* payload knot: colour temperature, 3x3 s32 matrix */

/* block state words */
#define T33_CCM_V_CT		4U	/* colour temperature and segment of the kept matrix */
#define T33_CCM_V_SEG		5U
#define T33_CCM_V_SP_M		0x54U	/* ccm_sp matrix */
#define T33_CCM_V_CT_M		0x5fU	/* matrix at the colour temperature */
#define T33_CCM_V_EV_IN		0x68U	/* input matrix of the EV step */
#define T33_CCM_V_AP_M		0x9aU	/* ccm_ap matrix */

static inline u32 t33_ccm_knot_ct(const u8 *lut, u32 k)
{
	return t33_le32(lut + T33_CCM_KNOT_BYTES * k);
}

static inline const u8 *t33_ccm_knot_m(const u8 *lut, u32 k)
{
	return lut + T33_CCM_KNOT_BYTES * k + 4;
}

static inline u32 t33_ccm_knot_hy(const u8 *sec, u32 k)
{
	return t32_tp_le16(sec + T33_CCM_S_KNOT_HY + 2 * k);
}

/* the CT segment: 2k inside the band of knot k, 2k + 1 between k and k + 1, n when no band or gap takes it */
static inline u32 t33_ccm_ct_seg(const u8 *sec, const u8 *lut, u32 ct)
{
	u32 n = sec[T33_CCM_S_KNOTS], i;

#define BAND_LO(i)	((int)(t33_ccm_knot_ct(lut, i) - t33_ccm_knot_hy(sec, i)))
#define BAND_HI(i)	((int)(t33_ccm_knot_ct(lut, i) + t33_ccm_knot_hy(sec, i)))
	if (!(BAND_HI(0) < (int)ct))
		return 0;
	if (BAND_LO(n - 1) <= (int)ct)
		return (n - 1) * 2;
	for (i = 1; i < n; i++) {
		if ((int)ct < BAND_LO(i)) {
			if (BAND_HI(i - 1) < (int)ct)
				return (i - 1) * 2 + 1;
		} else if ((int)ct <= BAND_HI(i)) {
			return i * 2;
		}
	}
	return n;
#undef BAND_LO
#undef BAND_HI
}

/* a coefficient num / den of the way from a to b, rounded to nearest, in 14 bits signed */
static inline int t33_ccm_mix(int a, int b, int num, int den)
{
	int s = (den - num) * a + num * b;

	s = (s + (s < 1 ? -(den >> 1) : den >> 1)) / den;
	return s < -0x2000 ? -0x2000 : s > 0x1fff ? 0x1fff : s;
}

/*
 * tisp_ccm_interp_by_ct (vendor 0xd9a78), the forced path from the CT knots:
 * segment and matrix at ct (the manual matrix, a knot's inside its band or
 * below / above all knots, else between the two bands), copied to ccm_sp
 * and the EV step.  Binary oracle: tests/t33_binoracle/ccmct.conf.
 */
static inline void t33_ccm_ct(u32 *v, const u8 *sec, const u8 *lut, u32 ct)
{
	u32 n = sec[T33_CCM_S_KNOTS], i, k, at, below, hy_at, hy_below;
	u32 *m = v + T33_CCM_V_CT_M;
	const u8 *src = NULL;

	v[T33_CCM_V_CT] = ct;
	v[T33_CCM_V_SEG] = t33_ccm_ct_seg(sec, lut, ct);
	if (t33_le32(sec + T33_CCM_S_MANUAL)) {
		src = sec + T33_CCM_S_MANUAL_M;
	} else if (n == 1 || ct <= t33_ccm_knot_ct(lut, 0)) {
		src = t33_ccm_knot_m(lut, 0);
	} else if (ct >= t33_ccm_knot_ct(lut, n - 1)) {
		src = t33_ccm_knot_m(lut, n - 1);
	} else {
		for (i = 1; i < n && t33_ccm_knot_ct(lut, i) < ct; i++)
			;
		if (i < n) {
			at = t33_ccm_knot_ct(lut, i);
			below = t33_ccm_knot_ct(lut, i - 1);
			hy_at = t33_ccm_knot_hy(sec, i);
			hy_below = t33_ccm_knot_hy(sec, i - 1);
			if (!(below + hy_below < ct)) {
				src = t33_ccm_knot_m(lut, i - 1);
			} else if (!(ct < at - hy_at)) {
				src = t33_ccm_knot_m(lut, i);
			} else {
				int den = (int)(at - below - hy_at - hy_below), num = (int)(ct - below - hy_below);

				for (k = 0; k < 9; k++)
					m[k] = (u32)t33_ccm_mix(t33_s32(t33_ccm_knot_m(lut, i - 1) + 4 * k),
								t33_s32(t33_ccm_knot_m(lut, i) + 4 * k), num, den);
			}
		}
	}
	if (src)
		for (k = 0; k < 9; k++)
			m[k] = t33_le32(src + 4 * k);
	for (k = 0; k < 9; k++) {
		v[T33_CCM_V_SP_M + k] = m[k];
		if (sec[T33_CCM_S_COPY_AP] == 1)
			v[T33_CCM_V_AP_M + k] = m[k];
		v[T33_CCM_V_EV_IN + k] = m[k];
	}
}

/* tisp_ccm_interp_by_ev (forced): the 36 EV tables into v[0x72..0x98]; 2 on equal EV points */
static inline int t33_ccm_ev(u32 *v, const u8 *sec, u32 ev_lo, u32 ev_hi)
{
	static const u16 base[4] = { 0x6c, 0x2b0, 0x434, 0x5b8 };
	static const u8 cnt[4] = { 12, 8, 8, 8 }, word[4] = { 0x72, 0x7f, 0x88, 0x91 };
	u32 e = ev_hi << 22 | ev_lo >> 10, t0, t1, f = 0;
	unsigned int i, g, k, idx = 12;

	v[2] = ev_lo;
	v[3] = ev_hi;
	for (i = 0; i < 12; i++)
		if (e < t33_le32(sec + 0xc + 4 * i)) {
			idx = i;
			break;
		}
	if (idx && idx < 12) {
		t0 = t33_le32(sec + 0xc + 4 * idx - 4);
		t1 = t33_le32(sec + 0xc + 4 * idx);
		if (t1 == t0)
			return 2;
		f = (u32)t32_tp_div64((unsigned long long)(e - t0) * 0x1000 + ((int)(t1 - t0) >> 1),
				      (unsigned long long)(t1 - t0));
	}
	for (g = 0; g < 4; g++)
		for (k = 0; k < cnt[g]; k++) {
			const u8 *p = sec + base[g] + 0x30 * k;

			if (idx == 12)
				v[word[g] + k] = t33_le32(p + 0x2c);
			else if (!idx)
				v[word[g] + k] = t33_le32(p);
			else
				v[word[g] + k] = (u32)t33_sub_interp(f, t33_s32(p + 4 * idx - 4), t33_s32(p + 4 * idx));
		}
	return 0;
}

/* func_ccm_calc_single_ks (proven port t33_ccm_single_ks, block ccmsm): |d out| and |d in| as 64 bit */
static inline void t33_ccm_ks(u32 a, u32 b, u32 *val, u32 *shift)
{
	unsigned long long r = t33_ccm_single_ks(a, 0, b, 0);

	*val = (u32)r & 0xff;
	*shift = (u32)(r >> 8) & 0xff;
}

/*
 * Block words of t33_ccm_calc (u32 words of the 0x290-byte state): the
 * matrix copy t33_ccm_ct fills at MATRIX_COPY and the four EV table groups
 * at EV0_TABLE .. EV3_TABLE (12 words then 8 + 8 + 8) are copied into the
 * calc words t33_ccm_store reads: the two CCM enables, the EV enables, the
 * 3x3 matrix, the EV0 table and, for EV1 .. EV3, the four in / four out
 * words and the three slope values / shifts t33_ccm_ks computes.
 */
enum {
	T33_CCM_V_MATRIX_COPY	= 0x68,	/* 9 words (0x68 .. 0x70) */
	T33_CCM_V_EV0_TABLE	= 0x72,	/* 12 words (0x72 .. 0x7d) */
	T33_CCM_V_EV1_TABLE	= 0x7f,	/* 8 words: 4 in, 4 out (0x7f .. 0x86) */
	T33_CCM_V_EV2_TABLE	= 0x88,	/* 8 words: 4 in, 4 out (0x88 .. 0x8f) */
	T33_CCM_V_EV3_TABLE	= 0x91,	/* 8 words: 4 in, 4 out (0x91 .. 0x98) */
	T33_CCM_V_CALC_EN0	= 6,	/* EN0 copy (list word 8 bit 16) */
	T33_CCM_V_CALC_EN1	= 7,	/* EN1 copy (list word 8 bit 20) */
	T33_CCM_V_CALC_MATRIX	= 0x11,	/* 9 matrix words (list words 3 .. 7) */
	T33_CCM_V_CALC_EV0_EN	= 0x1a,	/* EV0 enable copy (list word 8 bit 24) */
	T33_CCM_V_CALC_EV0	= 0x1b,	/* 12 EV0 words (list words 9 .. 11, 0x12, 0x13) */
	T33_CCM_V_CALC_EV1_EN	= 0x27,	/* EV1 enable copy (list word 0xd bit 8) */
	T33_CCM_V_CALC_EV1	= 0x28,	/* 8 EV1 words: 4 in, 4 out */
	T33_CCM_V_CALC_EV1_VAL	= 0x30,	/* 3 slope values (list word 0xf) */
	T33_CCM_V_CALC_EV1_SH	= 0x33,	/* 3 slope shifts (list word 0x23) */
	T33_CCM_V_CALC_EV2_EN	= 0x36,	/* EV2 enable copy (list word 0xd bit 0) */
	T33_CCM_V_CALC_EV2	= 0x37,	/* 8 EV2 words: 4 in, 4 out */
	T33_CCM_V_CALC_EV2_VAL	= 0x3f,	/* 3 slope values (list word 0x11) */
	T33_CCM_V_CALC_EV2_SH	= 0x42,	/* 3 slope shifts (list word 0x24) */
	T33_CCM_V_CALC_EV3_EN	= 0x45,	/* EV3 enable copy (list word 0xd bit 4) */
	T33_CCM_V_CALC_EV3	= 0x46,	/* 8 EV3 words: 4 in, 4 out */
	T33_CCM_V_CALC_EV3_VAL	= 0x4e,	/* 3 slope values (list word 0x10) */
	T33_CCM_V_CALC_EV3_SH	= 0x51,	/* 3 slope shifts (list word 0x22) */
};

/* tisp_ccm_calc_para_refresh */
static inline void t33_ccm_calc(u32 *v)
{
	/* { first in, first out, value word, shift word } of the three slope sets */
	static const u8 ks[3][4] = {
		{ T33_CCM_V_CALC_EV1, T33_CCM_V_CALC_EV1 + 4,
		  T33_CCM_V_CALC_EV1_VAL, T33_CCM_V_CALC_EV1_SH },
		{ T33_CCM_V_CALC_EV2, T33_CCM_V_CALC_EV2 + 4,
		  T33_CCM_V_CALC_EV2_VAL, T33_CCM_V_CALC_EV2_SH },
		{ T33_CCM_V_CALC_EV3, T33_CCM_V_CALC_EV3 + 4,
		  T33_CCM_V_CALC_EV3_VAL, T33_CCM_V_CALC_EV3_SH },
	};
	unsigned int k, j;

	v[T33_CCM_V_CALC_EN0] = v[T33_CCM_V_EN0];
	v[T33_CCM_V_CALC_EN1] = v[T33_CCM_V_EN1];
	for (k = 0; k < 9; k++)
		v[T33_CCM_V_CALC_MATRIX + k] = v[T33_CCM_V_MATRIX_COPY + k];
	v[T33_CCM_V_CALC_EV0_EN] = v[T33_CCM_V_EV0_EN];
	v[T33_CCM_V_CALC_EV1_EN] = v[T33_CCM_V_EV1_EN];
	v[T33_CCM_V_CALC_EV2_EN] = v[T33_CCM_V_EV2_EN];
	v[T33_CCM_V_CALC_EV3_EN] = v[T33_CCM_V_EV3_EN];
	for (k = 0; k < 12; k++)
		v[T33_CCM_V_CALC_EV0 + k] = v[T33_CCM_V_EV0_TABLE + k];
	for (k = 0; k < 8; k++) {
		v[T33_CCM_V_CALC_EV1 + k] = v[T33_CCM_V_EV1_TABLE + k];
		v[T33_CCM_V_CALC_EV2 + k] = v[T33_CCM_V_EV2_TABLE + k];
		v[T33_CCM_V_CALC_EV3 + k] = v[T33_CCM_V_EV3_TABLE + k];
	}
	for (j = 0; j < 3; j++)
		for (k = 0; k < 3; k++) {
			int din = (int)(v[ks[j][0] + k + 1] - v[ks[j][0] + k]);
			int dout = (int)(v[ks[j][1] + k + 1] - v[ks[j][1] + k]);

			if (din)	/* else the vendor prints "ccm error" and keeps the old values */
				t33_ccm_ks((u32)t33_iabs(dout), (u32)t33_iabs(din), &v[ks[j][2] + k], &v[ks[j][3] + k]);
		}
}

/*
 * tisp_ccm_no_interp (proven port t33_ccm_no_interp, block ccmsm: the enables of the section as u32 words;
 * sec u32 aligned in the driver, the tparamsP copy) + tisp_ccm_calc_para_refresh
 */
static inline void t33_ccm_para(u32 *v, const u8 *sec)
{
	t33_ccm_no_interp(v, (const u32 *)(const void *)sec);
	t33_ccm_calc(v);
}

#define T33_CCM_PAIR10(a, b)		((v[a] & 0x3ff) << 4 | (v[b] & 0x3ff) << 16)
#define T33_CCM_PACK_BYTES(a, b, c)	((v[a] & 0xff) << 8 | (v[b] & 0xff) << 16 | (v[c] & 0xff))
#define T33_CCM_PACK_SHIFTS(a, b, c)	((v[a] & 0xf) << 4 | (v[b] & 0xf) << 8 | (v[c] & 0xf))

/*
 * List 10 slots t33_ccm_store fills (slot s is list word s + 1 in the
 * t33_ccm_tmpl layout): the 0x09010 update value, the 0x09040 block (the
 * 3x3 matrix, the enable bits and the six low EV0 words), the 0x09084 EV
 * enables, the 0x0907c slopes / EV0 tails, the 0x09088 EV in / out pairs
 * (in this list order) and the 0x090b4 shifts.
 */
enum {
	T33_CCM_L_UPDATE	= 1,	/* 0x09010 value */
	T33_CCM_L_MATRIX	= 3,	/* five 14 bit pairs: matrix words 0-1 .. 6-7 */
	T33_CCM_L_MATRIX_W8	= 7,	/* last matrix word */
	T33_CCM_L_ENABLES	= 8,	/* EN0 bit 16, EN1 bit 20, EV0_EN bit 24 */
	T33_CCM_L_EV0_PAIRS	= 9,	/* three 14 bit pairs: EV0 words 0-1 .. 4-5 */
	T33_CCM_L_EV_ENABLES	= 0xd,	/* EV2 bit 0, EV3 bit 4, EV1 bit 8 */
	T33_CCM_L_EV1_SLOPE	= 0xf,	/* EV1 slope values as bytes */
	T33_CCM_L_EV3_SLOPE	= 0x10,	/* EV3 slope values as bytes */
	T33_CCM_L_EV2_SLOPE	= 0x11,	/* EV2 slope values as bytes */
	T33_CCM_L_EV0_TAIL0	= 0x12,	/* EV0 words 6-8 as bytes */
	T33_CCM_L_EV0_TAIL1	= 0x13,	/* EV0 words 9-11 as bytes */
	T33_CCM_L_EV2_IN23	= 0x15,	/* EV2 in words 2-3 as a 10 bit pair */
	T33_CCM_L_EV2_OUT01	= 0x16,	/* EV2 out words 0-1 */
	T33_CCM_L_EV2_OUT23	= 0x17,	/* EV2 out words 2-3 */
	T33_CCM_L_EV2_IN01	= 0x18,	/* EV2 in words 0-1 */
	T33_CCM_L_EV3_IN01	= 0x19,	/* EV3 in words 0-1 */
	T33_CCM_L_EV3_IN23	= 0x1a,	/* EV3 in words 2-3 */
	T33_CCM_L_EV3_OUT01	= 0x1b,	/* EV3 out words 0-1 */
	T33_CCM_L_EV3_OUT23	= 0x1c,	/* EV3 out words 2-3 */
	T33_CCM_L_EV1_IN23	= 0x1d,	/* EV1 in words 2-3 */
	T33_CCM_L_EV1_OUT01	= 0x1e,	/* EV1 out words 0-1 */
	T33_CCM_L_EV1_OUT23	= 0x1f,	/* EV1 out words 2-3 */
	T33_CCM_L_EV1_IN01	= 0x20,	/* EV1 in words 0-1 */
	T33_CCM_L_EV3_SH	= 0x22,	/* EV3 three 4 bit shifts */
	T33_CCM_L_EV1_SH	= 0x23,	/* EV1 three 4 bit shifts */
	T33_CCM_L_EV2_SH	= 0x24,	/* EV2 three 4 bit shifts */
};

/*
 * tisp_ccm_write_reg(0): fill the list 10 slots of t33_ccm_tmpl from the
 * calc block words: the 3x3 matrix, the enable word, the EV0 table, the EV
 * tables and the slope value / shift words of EV1 .. EV3, then the update
 * value.  EV table words 0 .. 3 are the four in knots, 4 .. 7 the four out
 * knots (the 10 bit pairs below are packed in the order the list expects).
 */
static inline void t33_ccm_store(const u32 *v, u32 *l)
{
	unsigned int k;

	for (k = 0; k < 4; k++)
		T33_SW(l, T33_CCM_L_MATRIX + k,
		       (v[T33_CCM_V_CALC_MATRIX + 2 * k + 1] & 0x3fff) << 16 |
		       (v[T33_CCM_V_CALC_MATRIX + 2 * k] & 0x3fff));
	T33_SW(l, T33_CCM_L_MATRIX_W8, v[T33_CCM_V_CALC_MATRIX + 8] & 0x3fff);
	for (k = 0; k < 3; k++)
		T33_SW(l, T33_CCM_L_EV0_PAIRS + k,
		       (v[T33_CCM_V_CALC_EV0 + 2 * k + 1] & 0x3fff) << 16 |
		       (v[T33_CCM_V_CALC_EV0 + 2 * k] & 0x3fff));
	T33_SW(l, T33_CCM_L_EV1_SLOPE,
	       T33_CCM_PACK_BYTES(T33_CCM_V_CALC_EV1_VAL + 1, T33_CCM_V_CALC_EV1_VAL + 2,
				  T33_CCM_V_CALC_EV1_VAL));
	T33_SW(l, T33_CCM_L_EV3_SLOPE,
	       T33_CCM_PACK_BYTES(T33_CCM_V_CALC_EV3_VAL + 1, T33_CCM_V_CALC_EV3_VAL + 2,
				  T33_CCM_V_CALC_EV3_VAL));
	T33_SW(l, T33_CCM_L_EV2_SLOPE,
	       T33_CCM_PACK_BYTES(T33_CCM_V_CALC_EV2_VAL + 1, T33_CCM_V_CALC_EV2_VAL + 2,
				  T33_CCM_V_CALC_EV2_VAL));
	T33_SW(l, T33_CCM_L_EV0_TAIL0,
	       T33_CCM_PACK_BYTES(T33_CCM_V_CALC_EV0 + 7, T33_CCM_V_CALC_EV0 + 8,
				  T33_CCM_V_CALC_EV0 + 6));
	T33_SW(l, T33_CCM_L_EV0_TAIL1,
	       T33_CCM_PACK_BYTES(T33_CCM_V_CALC_EV0 + 10, T33_CCM_V_CALC_EV0 + 11,
				  T33_CCM_V_CALC_EV0 + 9));
	T33_SW(l, T33_CCM_L_EV_ENABLES,
	       (v[T33_CCM_V_CALC_EV3_EN] & 1) << 4 | (v[T33_CCM_V_CALC_EV1_EN] & 1) << 8 |
	       (v[T33_CCM_V_CALC_EV2_EN] & 1));
	T33_SW(l, T33_CCM_L_EV2_IN23, T33_CCM_PAIR10(T33_CCM_V_CALC_EV2 + 2, T33_CCM_V_CALC_EV2 + 3));
	T33_SW(l, T33_CCM_L_EV2_OUT01, T33_CCM_PAIR10(T33_CCM_V_CALC_EV2 + 4, T33_CCM_V_CALC_EV2 + 5));
	T33_SW(l, T33_CCM_L_EV2_OUT23, T33_CCM_PAIR10(T33_CCM_V_CALC_EV2 + 6, T33_CCM_V_CALC_EV2 + 7));
	T33_SW(l, T33_CCM_L_EV2_IN01, T33_CCM_PAIR10(T33_CCM_V_CALC_EV2, T33_CCM_V_CALC_EV2 + 1));
	T33_SW(l, T33_CCM_L_EV3_IN01, T33_CCM_PAIR10(T33_CCM_V_CALC_EV3, T33_CCM_V_CALC_EV3 + 1));
	T33_SW(l, T33_CCM_L_EV3_IN23, T33_CCM_PAIR10(T33_CCM_V_CALC_EV3 + 2, T33_CCM_V_CALC_EV3 + 3));
	T33_SW(l, T33_CCM_L_EV3_OUT01, T33_CCM_PAIR10(T33_CCM_V_CALC_EV3 + 4, T33_CCM_V_CALC_EV3 + 5));
	T33_SW(l, T33_CCM_L_EV3_OUT23, T33_CCM_PAIR10(T33_CCM_V_CALC_EV3 + 6, T33_CCM_V_CALC_EV3 + 7));
	T33_SW(l, T33_CCM_L_EV1_IN23, T33_CCM_PAIR10(T33_CCM_V_CALC_EV1 + 2, T33_CCM_V_CALC_EV1 + 3));
	T33_SW(l, T33_CCM_L_EV1_OUT01, T33_CCM_PAIR10(T33_CCM_V_CALC_EV1 + 4, T33_CCM_V_CALC_EV1 + 5));
	T33_SW(l, T33_CCM_L_EV1_OUT23, T33_CCM_PAIR10(T33_CCM_V_CALC_EV1 + 6, T33_CCM_V_CALC_EV1 + 7));
	T33_SW(l, T33_CCM_L_EV1_IN01, T33_CCM_PAIR10(T33_CCM_V_CALC_EV1, T33_CCM_V_CALC_EV1 + 1));
	T33_SW(l, T33_CCM_L_EV3_SH,
	       T33_CCM_PACK_SHIFTS(T33_CCM_V_CALC_EV3_SH + 1, T33_CCM_V_CALC_EV3_SH + 2,
				   T33_CCM_V_CALC_EV3_SH));
	T33_SW(l, T33_CCM_L_EV1_SH,
	       T33_CCM_PACK_SHIFTS(T33_CCM_V_CALC_EV1_SH + 1, T33_CCM_V_CALC_EV1_SH + 2,
				   T33_CCM_V_CALC_EV1_SH));
	T33_SW(l, T33_CCM_L_EV2_SH,
	       T33_CCM_PACK_SHIFTS(T33_CCM_V_CALC_EV2_SH + 1, T33_CCM_V_CALC_EV2_SH + 2,
				   T33_CCM_V_CALC_EV2_SH));
	T33_SW(l, T33_CCM_L_ENABLES,
	       (v[T33_CCM_V_CALC_EN0] & 1) << 16 | (v[T33_CCM_V_CALC_EN1] & 1) << 20 |
	       (v[T33_CCM_V_CALC_EV0_EN] & 1) << 24);
	T33_SW(l, T33_CCM_L_UPDATE, 1);
}

/*
 * tisp_ccm_ev_update (long EV event): EV clamped to 0x100 << 32, the
 * interp_by_ev gate (|EV - last| below sec+0x3c: nothing), then
 * calc_para_refresh and write_reg into list l.  True when the words were
 * rebuilt; the vendor reruns list 10 either way (tispCcmRefresh).  The CT
 * update (tisp_ccm_ct_update) only interpolates v[0x5f..0x70]: the matrix
 * words follow at the next EV refresh.
 */
static inline int t33_ccm_ev_update(u32 *v, const u8 *sec, u32 lo, u32 hi, u32 *l)
{
	unsigned long long a, b, d;

	if (hi > 0x100 || (hi == 0x100 && lo)) {
		lo = 0;
		hi = 0x100;
	}
	a = (unsigned long long)hi << 32 | lo;
	b = (unsigned long long)v[3] << 32 | v[2];
	d = a > b ? a - b : b - a;
	if ((d >> 32 ? 0xffffffffU : (u32)d) < t33_le32(sec + 0x3c))
		return 0;
	if (t33_ccm_ev(v, sec, lo, hi))
		return 0;
	t33_ccm_calc(v);	/* no no_interp in tisp_ccm_ev_update: the enables stay from the init / switch */
	t33_ccm_store(v, l);
	return 1;
}

#undef T33_CCM_PAIR10
#undef T33_CCM_PACK_BYTES
#undef T33_CCM_PACK_SHIFTS

/*
 * Block init into list l (capacity cap words); sec: section 12, lut: its
 * payload (lutbytes); v: T33_CCM_WORDS words of block state.  Returns the
 * list length, -1 when the payload does not hold the knots.
 */
static inline int t33_ccm_init(const u8 *sec, const u8 *lut, u32 lutbytes, u32 ct, u32 ev_lo, u32 ev_hi,
			       u32 *v, u32 *l, u32 cap)
{
	int len;
	unsigned int k;

	if (!sec[0x75e] || lutbytes < sec[0x75e] * 40U)
		return -1;
	len = t33_rcfg_tmpl_init(l, cap, t33_ccm_tmpl, ARRAY_SIZE(t33_ccm_tmpl));
	for (k = 0; k < T33_CCM_WORDS; k++)
		v[k] = 0;
	/* ccm_sp (identity at 0x150), ccm_ip (8), ccm_ap (0x264) */
	v[0x54] = v[0x58] = v[0x5c] = 0x400;
	v[4] = 5000;
	v[5] = 0xff;
	v[0x9a] = v[0x9e] = v[0xa2] = 0x400;
	v[2] = ev_lo >> 10 | ev_hi << 22;
	v[3] = ev_hi >> 10;
	t33_ccm_ct(v, sec, lut, ct);
	t33_ccm_ev(v, sec, v[2], v[3]);
	t33_ccm_para(v, sec);
	if (len > 0)
		t33_ccm_store(v, l);
	return len;
}

#endif /* TX_ISP_T33_CCM_H */
