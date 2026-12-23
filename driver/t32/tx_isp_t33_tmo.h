/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) TMO (tone mapping), module list 8, IQ bin section 4
 * (0x1690 bytes): shared helpers of the tisp_tmo_init ports
 * (tx_isp_t33_tmoSW.h, tx_isp_t33_tmoA.h, tx_isp_t33_r13A.h / r13B.h):
 *
 *  - the EV (or BV, sec[0x1660]) interpolation of the 11-point tables;
 *  - tisp_tmo_log2;
 *  - the set index and blend factor of tisp_tmo_tmo_lumcurve_ev_interp
 *    (201-point luminance curve between eleven curve sets) and
 *    tisp_tmo_tmo_satcurve_ev_interp (25 points).
 * The V table (tisp_tmo_modechange_stat_refresh pattern packed by
 * tisp_tmo_s2s3_ddrV_init, 1500 words) is T33_TMO_V_BYTES long.
 */
#ifndef TX_ISP_T33_TMO_H
#define TX_ISP_T33_TMO_H

#include "tx_isp_t33_blk.h"
#include "tx_isp_t33_intp.h"

#define T33_MOD_TMO		8
#define T33_SEC_TMO		4
#define T33_TMO_SEC_BYTES	0x1690U
#define T33_TMO_V_WORDS		1500U
#define T33_TMO_V_BYTES		(T33_TMO_V_WORDS * 4)

/* section 4: what picks the luminance / saturation curve set */
#define T33_TMO_SEC_BV_KNOTS	0x1608	/* 11 LE u32, falling */
#define T33_TMO_SEC_BV_MODE	0x1660	/* byte, not 0: the sets follow the BV, else the EV */
#define T33_TMO_SEC_EV_KNOTS	0x1664	/* 11 LE u32, rising */
#define T33_TMO_CURVE_SETS	11U

/* tisp_{ev,bv}_intp_{uint8,int8,uint16}_t: 11 points t (8 / 16 bit) over 11 LE u32 knots e */
static inline int t33_tmo_intp(u32 x, const u8 *e, const u8 *t, int bits, int sgn, int bv)
{
	u32 k, lo, hi, d, a, b;
	unsigned long long f;
	int r;

	/* tisp_ev_intp_int8_t / tisp_bv_intp_int8_t: the oracle-proven ports (tx_isp_t33_intp.h, block intp) */
	if (bits == 8 && sgn)
		return bv ? t33_bv_intp_s8(x, e, t) : t33_ev_intp_s8(x, e, t);
	for (k = 0; k < 11; k++) {
		u32 kv = t33_le32(e + 4 * k);

		if (bv ? kv < x : x < kv)
			break;
	}
#define T33_TMO_T(i)	(bits == 16 ? (u32)t32_tp_le16(t + 2 * (i)) : sgn ? (u32)(int)(s8)t[i] : (u32)t[i])
	if (k == 11) {
		a = T33_TMO_T(10);
	} else if (!k) {
		a = T33_TMO_T(0);
	} else {
		hi = t33_le32(e + 4 * k);
		lo = t33_le32(e + 4 * k - 4);
		d = bv ? lo - hi : hi - lo;
		if (!d)
			return 2;
		f = (unsigned long long)(bv ? lo - x : x - lo) * 0x1000 + (d >> 1);
		a = T33_TMO_T(k - 1);
		b = T33_TMO_T(k);
		a = (u32)t33_sub_interp((u32)t32_tp_div64(f, (unsigned long long)d), (int)a, (int)b);
	}
#undef T33_TMO_T
	if (bits == 16)
		return (u16)a;
	r = sgn ? (s8)a : (u8)a;
	return r;
}

/* tisp_tmo_log2 */
static inline u32 t33_tmo_log2(u16 a, u16 b)
{
	u32 c = 0;
	u16 s = 2;

	if (a >= b)
		return 0;
	do {
		c++;
		if (b <= (u16)(a + s))
			return c;
		s <<= 1;
	} while (c != 17);
	return c;
}

/* knot i of a list of LE u32 knots */
static inline u32 t33_tmo_knot(const u8 *knots, u32 i)
{
	return t33_le32(knots + 4 * i);
}

/*
 * the curve blend of tisp_tmo_tmo_{lum,sat}curve_ev_interp: the curve set k
 * and the weight f (0x100 = all of set k, 0 = all of set k + 1) from the EV
 * knots (rising) or, in the BV mode of the section, the BV knots (falling)
 */
static inline void t33_tmo_curve_pick(const u8 *s, u32 ev, u32 evhi, u32 bv, u32 *f, u32 *k)
{
	const u8 *ev_knots = s + T33_TMO_SEC_EV_KNOTS, *bv_knots = s + T33_TMO_SEC_BV_KNOTS;
	const u32 last = T33_TMO_CURVE_SETS - 1;
	u32 i, a, b;

	*f = 0;
	*k = last;
	if (!s[T33_TMO_SEC_BV_MODE]) {
		for (i = 0; i < last; i++) {
			a = t33_tmo_knot(ev_knots, i);
			b = t33_tmo_knot(ev_knots, i + 1);
			if (!evhi && a <= ev && ev < b) {
				*f = ((b - ev) * 0x100) / (b - a) & 0xffff;
				*k = i;
				break;
			}
		}
		if (evhi || t33_tmo_knot(ev_knots, last) <= ev) {
			*f = 0;
			*k = last;
		}
		if (!evhi && ev < t33_tmo_knot(ev_knots, 0)) {
			*f = 0x100;
			*k = 0;
		}
	} else {
		for (i = 0; i < last; i++) {
			a = t33_tmo_knot(bv_knots, i);
			b = t33_tmo_knot(bv_knots, i + 1);
			if (bv <= a && b < bv) {
				*f = ((a - bv) * 0x100) / (a - b) & 0xffff;
				*k = i;
				break;
			}
		}
		if (bv <= t33_tmo_knot(bv_knots, last)) {
			*f = 0;
			*k = last;
		}
		if (t33_tmo_knot(bv_knots, 0) < bv) {
			*f = 0x100;
			*k = 0;
		}
	}
	/* set k + 1 is read too */
	if (*k > last - 1)
		*k = last - 1;
}

#endif /* TX_ISP_T33_TMO_H */
