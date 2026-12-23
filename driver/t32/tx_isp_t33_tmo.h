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

/*
 * the curve blend of tisp_tmo_tmo_{lum,sat}curve_ev_interp: f and the set
 * index k from the EV knots (rising, 0x1664) or the BV knots (falling, 0x1608)
 */
static inline void t33_tmo_curve_pick(const u8 *s, u32 ev, u32 evhi, u32 bv, u32 *f, u32 *k)
{
	u32 i, a, b;

	*f = 0;
	*k = 10;
	if (!s[0x1660]) {
		for (i = 0; i < 10; i++) {
			a = t33_le32(s + 0x1664 + 4 * i);
			b = t33_le32(s + 0x1668 + 4 * i);
			if (!evhi && a <= ev && ev < b) {
				*f = ((b - ev) * 0x100) / (b - a) & 0xffff;
				*k = i;
				break;
			}
		}
		if (evhi || t33_le32(s + 0x168c) <= ev) {
			*f = 0;
			*k = 10;
		}
		if (!evhi && ev < t33_le32(s + 0x1664)) {
			*f = 0x100;
			*k = 0;
		}
	} else {
		for (i = 0; i < 10; i++) {
			a = t33_le32(s + 0x1608 + 4 * i);
			b = t33_le32(s + 0x160c + 4 * i);
			if (bv <= a && b < bv) {
				*f = ((a - bv) * 0x100) / (a - b) & 0xffff;
				*k = i;
				break;
			}
		}
		if (bv <= t33_le32(s + 0x1630)) {
			*f = 0;
			*k = 10;
		}
		if (t33_le32(s + 0x1608) < bv) {
			*f = 0x100;
			*k = 0;
		}
	}
	if (*k > 9)
		*k = 9;
}

#endif /* TX_ISP_T33_TMO_H */
