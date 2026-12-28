/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T32 AE exposure allocation: readable C of the vendor functions
 * tisp_ae_api_ev_alloc_calc, tisp_ae_ev_alloc_calc and tisp_ae_ev_list_alloc_calc
 * (Matt Davis' recovered C, PR #15 @ 2e2e06bc).  The fixed point maths are
 * hooks (the vendor's fix_point_* functions); every function is checked
 * against the vendor C by tests/t32_oracle (t32_aev*_oracle).
 */
#ifndef TX_ISP_T32_AEV_H
#define TX_ISP_T32_AEV_H

#include "tx_isp_t32_stats.h"

/* openimp #1341 oimp_flicker_plus AUTO gate (tx_isp_t32_flkplus.h, included by the AE units first); empty = vendor */
#ifndef T32_FLK_AFMODE
#define T32_FLK_AFMODE(m) (m)
#endif

struct t32_aev_ops {
	u32 (*div32)(u32 shift, u32 a, u32 b);
	u32 (*mult2_32)(u32 shift, u32 a, u32 b);
	t32_u64 (*div64)(u32 shift, t32_u64 a, t32_u64 b);
	t32_u64 (*mult2_64)(u32 shift, t32_u64 a, t32_u64 b);
	t32_u64 (*mult3_64)(u32 shift, t32_u64 a, t32_u64 b, t32_u64 c);
	/* tisp_ae_list_alloc_calc only: the frame rate hooks */
	void (*set_fps)(u32 ch);			/* tisp_set_ae_sensor_fps */
	u32 (*max_exp_fps)(u32 ch, u32 ev);		/* tisp_ae_max_exp_calc_fps */
};

/* low word of a 64 bit logical shift right (vendor __lshrdi3 on a 32 bit value) */
static inline u32 t32_aev_lsr(u32 v, u32 sh)
{
	return (u32)((t32_u64)v >> (sh & 63));
}

/*
 * Shared core of tisp_ae_api_ev_alloc_calc and the default case of
 * tisp_ae_ev_alloc_calc: from the target x = a3:a2 and the state words st
 * (608, 612, 620, table 1700) it updates the three allocations *s0 (<< shift),
 * *s1, *s2.  Returns 1 when the vendor sets its "limited" flag (the caller of
 * tisp_ae_ev_alloc_calc counts it in st[1184]).
 */
/*
 * The minimum EV: the T32 counts it as "limited" (T32 ko 0x2c768-0x2c774 -> 0x2c7d4), so that after tune[1620] frames the
 * long AE holds its target; the T33 does not (T33 ko 0x2c1b8 -> 0x2c070-0x2c074, count cleared at 0x2c264; openimp #2181).
 */
#ifdef TX_ISP_T33
#define T32_AEV_MIN_LIMITED	0
#else
#define T32_AEV_MIN_LIMITED	1
#endif

static inline u32 t32_aev_core(const u8 *st, u32 sh, u32 mode, u32 af_mode, u32 af_period, u32 k50, u32 n, u32 target_lo,
			       u32 target_hi, u32 m, u32 *ps0, u32 *ps1, u32 *ps2, const struct t32_aev_ops *ops)
{
	u32 sx = sh & 31, sB = t32_ld32(st, 612), sC = t32_ld32(st, 620);
	u32 it = *ps0, gain_c = *ps1, gain_b = *ps2, flag = 0;
	u32 amax = t32_ld32(st, 608) << sx;
	t32_u64 xx = ops->div64(sh, (t32_u64)target_hi << 32 | target_lo, m), px;
	u32 lo = (u32)xx, hi = (u32)(xx >> 32), th, v, r;

	if (hi == 0 && lo < amax) {
		lo = amax;
		hi = 0;
	}
	xx = (t32_u64)hi << 32 | lo;
	if (mode == 1) {
		th = t32_ld32(st, T32_AER_HI(1700)) << sx;
		if (hi == 0 && lo < th) {
			if (af_mode == 0) {
				v = t32_aev_lsr(lo, sh) << sx;
				if (v < it)
					it = v;
				lo = ops->div32(sh, lo, it);
				if (!(gain_b < lo)) {
					gain_c = mode << sx;
					gain_b = lo;
				} else if (!(ops->mult2_32(sh, gain_b, gain_c) < lo)) {
					gain_c = ops->div32(sh, lo, gain_b);
				}
			} else if (af_mode == mode) {
				if (th < it)
					it = th;
				gain_b = af_mode << sx;
				gain_c = gain_b;
			} else {
				int f = th < it;

				r = ops->div32(sh, af_period << sx, k50 << sx);
				r = ops->mult2_32(sh, th, r);
				r = (r >> sx) << sx;
				if (f)
					it = th;
				if (r < it)
					it = r;
				gain_b = mode << sx;
				if (!(lo < it)) {
					it = t32_aev_lsr(lo, sh) << sx;
					gain_b = ops->div32(sh, lo, it);
				}
				gain_c = 1U << sx;
			}
		} else {
			const u8 *tbl = st + T32_AER_HI(1700);
			u32 idx = 1, lim;

			v = ops->div32(sh, t32_ld32(tbl, 4 * n) << sx, amax);
			lim = (20U << sx) + it;
			for (;;) {
				if (!(lim < v))
					break;
				n = (n - 1) & 0xffff;
				if (n == 0) {
					n = 1;
					break;
				}
				v = t32_ld32(tbl, 4 * n) << sx;
			}
			while (!(n < idx)) {
				if (hi != 0 || !(lo < (t32_ld32(tbl, 4 * idx) << sx))) {
					idx = (idx + 1) & 0xff;
					continue;
				}
				break;
			}
			v = t32_ld32(tbl, 4 * (idx - 1)) << sx;
			if (v < it)
				it = v;
			v = (u32)ops->div64(sh, xx, it);
			if (!(gain_b < v)) {
				gain_c = 1U << sx;
				gain_b = v;
			} else {
				r = ops->div32(sh, v, gain_b);
				if (r < gain_c)
					gain_c = r;
				flag = 1;
			}
		}
	} else {
		r = ops->mult2_32(sh, m, amax);
		if (target_hi == 0 && !(r < target_lo)) {
			gain_c = sC;
			gain_b = sB;
			it = amax;
			flag = T32_AEV_MIN_LIMITED;
		} else if (hi == 0 && !(it < lo)) {
			it = t32_aev_lsr(lo, sh) << sx;
			gain_c = (u32)ops->div64(sh, lo, it);
			gain_b = 1024;
		} else {
			px = ops->mult2_64(sh, it, gain_b);
			if (!(px < xx)) {
				gain_b = (u32)ops->div64(sh, xx, it);
				gain_c = 1U << sx;
			} else if (!(ops->mult3_64(sh, it, gain_b, gain_c) < xx)) {
				px = ops->mult2_64(sh, it, gain_b);
				gain_c = (u32)ops->div64(sh, xx, px);
			} else {
				flag = 1;
			}
		}
	}
	*ps0 = it;
	*ps1 = gain_c;
	*ps2 = gain_b;
	return flag;
}

/*
 * AE state limit words of the exposure split (tisp_ae_init's state template:
 * the it / again / dgain minima and maxima of the clamped limits).
 */
enum {
	T32_AEV_ST_IT_MIN = 608,
	T32_AEV_ST_AG_MIN = 612,
	T32_AEV_ST_DG_MIN = 620,
	T32_AEV_ST_IT_MAX = 624,
	T32_AEV_ST_AG_MAX = 628,
	T32_AEV_ST_DG_MAX = 636,
};

/* tuning words of the split not named in tx_isp_t32_stats.h: fraction bits and the AF ratio mode */
enum {
	T32_AEV_T_FRAC = 1736,
	T32_AEV_T_AF_RATIO = 2924,
};

#define T32_AEV_AF_RATIO_LIMIT	50U	/* the vendor's fixed ratio limit of the AF ratio mode */

/*
 * tisp_ae_api_ev_alloc_calc: splits the target x = target_hi:target_lo into the
 * three allocation outputs *out_it (exposure, >> shift), *out_ag (analog gain)
 * and *out_dg (digital gain) from the channel state st, the tuning (shift, AF
 * enable / mode / ratio) and the AF step byte of buf.  Returns *out_dg.
 */
static inline u32 t32_aev_api_ev_alloc_calc(const u8 *tune, const u8 *buf, const u8 *st, u32 target_lo,
					    u32 target_hi, u32 *out_it, u32 *out_ag, u32 *out_dg,
					    const struct t32_aev_ops *ops)
{
	u32 sh = t32_st16(tune, T32_AEV_T_FRAC), sx = sh & 31, ag_min = t32_ld32(st, T32_AEV_ST_AG_MIN);
	u32 dg_min = t32_ld32(st, T32_AEV_ST_DG_MIN);
	u32 it_val = t32_ld32(st, T32_AEV_ST_IT_MAX) << sx;
	u32 dg_ratio = ops->div32(sh, t32_ld32(st, T32_AEV_ST_DG_MAX), dg_min);
	u32 gain_min_prod = ops->mult2_32(sh, ag_min, dg_min);
	u32 ag_ratio = ops->div32(sh, t32_ld32(st, T32_AEV_ST_AG_MAX), ag_min);

	t32_aev_core(st, sh, t32_st16(tune, T32_AEA_T_AFEN), T32_FLK_AFMODE(t32_st16(tune, T32_AEA_T_AFMODE)),
		     t32_st16(tune, T32_AEV_T_AF_RATIO), T32_AEV_AF_RATIO_LIMIT, buf[T32_AEA_BUF_AFSTEP],
		     target_lo, target_hi, gain_min_prod, &it_val, &dg_ratio, &ag_ratio, ops);
	*out_it = it_val >> sx;
	*out_ag = ops->mult2_32(sh, ag_ratio, ag_min);
	*out_dg = ops->mult2_32(sh, dg_ratio, dg_min);
	return *out_dg;
}

/*
 * buf word at off: the vendor's clamp of the running value into the buffer.
 * A new value below the stored one replaces it; otherwise a stored value below
 * the floor is raised to the floor.  Returns the resulting value.
 */
static inline u32 t32_aev_clamp(u8 *buf, u32 off, u32 nv, u32 floor)
{
	u32 cur = t32_ld32(buf, off);

	if (nv < cur) {
		t32_wr32(buf, off, nv);
		return nv;
	}
	if (cur < floor) {
		t32_wr32(buf, off, floor);
		return floor;
	}
	return cur;
}

/*
 * A given exposure or second gain while another part is still automatic.  T32: the running value, clamped.  T33
 * (tx-isp-t33.ko 3028d4ac 0x2b3b4 / 0x2c3e0; openimp #2181): it is limited when the value applied last (st[576] /
 * st[588]) is out of the range, the running value itself is not tested.
 */
#define T32_AEV_ST_LAST_IT	576U
#define T32_AEV_ST_LAST_DG	588U

static inline u32 t32_aev_given(u8 *buf, const u8 *st, u32 off, u32 last_off, u32 max, u32 min)
{
#ifdef TX_ISP_T33
	u32 last = t32_ld32(st, last_off);

	if (!(max < last) && !(last < min))
		return t32_ld32(buf, off);
	t32_wr32(buf, off, max < last ? max : min);
	return max < last ? max : min;
#else
	(void)st;
	(void)last_off;
	return t32_aev_clamp(buf, off, max, min);
#endif
}

/*
 * tisp_ae_ev_alloc_calc: like tisp_ae_api_ev_alloc_calc, but with the
 * st[1276/1277/1279] selector (st[1284] == 1 forces case 7) choosing which of
 * the three allocations are taken from the running clamps in buf (8608, 8612,
 * 8620) and which are derived from the target x = a3:a2.  Case 0 (no selector)
 * is the shared core; its "limited" flag counts in st[1184] and sets buf u16
 * 8568 once the count passes tune[1620], every other case clears st[1184].
 * k50 is the vendor's 8th argument.  The vendor return value (a leftover
 * pointer) is not reproduced.
 */
static inline void t32_aev_ev_alloc_calc(const u8 *tune, u8 *buf, u8 *st, u32 target_lo, u32 target_hi, u32 *o_a,
					 u32 *o_b, u32 *o_c, u32 k50, const struct t32_aev_ops *ops)
{
	u32 sh = t32_st16(tune, 1736), sx = sh & 31, sA = t32_ld32(st, 608), sB = t32_ld32(st, 612);
	u32 sC = t32_ld32(st, 620), sD = t32_ld32(st, 628), sE = t32_ld32(st, 624), sF = t32_ld32(st, 636);
	u32 it = sE << sx, gain_c = ops->div32(sh, sF, sC), m = ops->mult2_32(sh, sB, sC);
	u32 gain_b = ops->div32(sh, sD, sB), sel, aux, m2, xlo, flag = 0;
	t32_u64 xx, p;
	int xf;

	sel = (u32)st[1277] << 1 | (u32)st[1279] << 2 | st[1276];
	if (st[1284] == 1)
		sel = 7;
	else if (!(sel - 1 < 7))
		sel = 0;
	switch (sel) {
	case 1:
		it = t32_aev_given(buf, st, 8608, T32_AEV_ST_LAST_IT, sE, sA) << sx;
		aux = 1U << sx;
		xx = ops->div64(sh, (t32_u64)target_hi << 32 | target_lo, it);
		xlo = (u32)xx;
		{
			u32 xhi = (u32)(xx >> 32), lhi = (u32)((int)aux >> 31);
			u32 d = sD, f = sF;
			int s2f = 0, c18 = 0;

			if (lhi < xhi) {
				s2f = 1;
				c18 = 1;
			} else if (xhi != lhi) {
				d = f = aux;
			} else {
				s2f = xhi != 0;
				if (aux < xlo)
					c18 = 1;
				else
					d = f = aux;
			}
			if (c18) {
				if (!s2f && !(d < xlo)) {
					d = (u32)ops->div64(sh, (t32_u64)target_hi << 32 | target_lo, it);
					f = aux;
				} else {
					m2 = ops->mult2_32(sh, d, f);
					if (!s2f && !(m2 < xlo))
						f = (u32)ops->div64(sh, xlo, d);
				}
			}
			gain_b = d;
			gain_c = f;
		}
		*o_b = ops->mult2_32(sh, gain_b, sB);
		*o_c = ops->mult2_32(sh, gain_c, sC);
		break;
	case 2:
		gain_b = t32_aev_clamp(buf, 8612, sD, sB);
		xx = ops->div64(sh, (t32_u64)target_hi << 32 | target_lo, gain_b);
		xlo = (u32)xx;
		xf = (xx >> 32) != 0;
		aux = sA << sx;
		m2 = ops->mult2_32(sh, m, aux);
		if (!xf && !(m2 < xlo)) {
			gain_c = 1U << sx;
			it = aux;
		} else if (!xf && !(it < xlo)) {
			it = t32_aev_lsr(xlo, sh) << sx;
			gain_c = 1U << sx;
		} else {
			m2 = ops->mult2_32(sh, it, gain_c);
			if (!xf && !(m2 < xlo))
				gain_c = (u32)ops->div64(sh, xlo, it);
		}
		*o_b = gain_b;
		*o_c = ops->mult2_32(sh, gain_c, sC);
		break;
	case 3:
		it = t32_aev_given(buf, st, 8608, T32_AEV_ST_LAST_IT, sE, sA) << sx;
		gain_c = t32_aev_clamp(buf, 8612, sD, sB);
		p = ops->mult2_64(sh, it, gain_c);
		xx = ops->div64(sh, (t32_u64)target_hi << 32 | target_lo, p);
		aux = sF;
		if ((xx >> 32) == 0) {
			if ((u32)xx < sC)
				aux = sC;
			else if ((u32)xx < aux)
				aux = (u32)xx;
		}
		*o_b = gain_c;
		*o_c = ops->mult2_32(sh, aux, sC);
		break;
	case 4:
		gain_c = t32_aev_given(buf, st, 8620, T32_AEV_ST_LAST_DG, sF, sC);
		xx = ops->div64(sh, (t32_u64)target_hi << 32 | target_lo, gain_c);
		xlo = (u32)xx;
		xf = (xx >> 32) != 0;
		aux = sA << sx;
		m2 = ops->mult2_32(sh, m, aux);
		if (!xf && !(m2 < xlo)) {
			gain_b = sB;
			it = aux;
		} else if (!xf && !(it < xlo)) {
			it = t32_aev_lsr(xlo, sh) << sx;
			gain_b = sB;
		} else {
			m2 = ops->mult2_32(sh, it, gain_b);
			if (!xf && !(m2 < xlo))
				gain_b = (u32)ops->div64(sh, xlo, it);
		}
		*o_b = ops->mult2_32(sh, gain_b, sB);
		*o_c = gain_c;
		break;
	case 5:
		it = t32_aev_given(buf, st, 8608, T32_AEV_ST_LAST_IT, sE, sA) << sx;
		gain_c = t32_aev_given(buf, st, 8620, T32_AEV_ST_LAST_DG, sF, sC);
		p = ops->mult2_64(sh, it, gain_c);
		xx = ops->div64(sh, (t32_u64)target_hi << 32 | target_lo, p);
		aux = sD;
		if ((xx >> 32) == 0) {
			if ((u32)xx < sB)
				aux = sB;
			else if ((u32)xx < aux)
				aux = (u32)xx;
		}
		*o_b = ops->mult2_32(sh, aux, sB);
		*o_c = gain_c;
		break;
	case 6:
		gain_b = t32_aev_clamp(buf, 8612, sD, sB);
		gain_c = t32_aev_given(buf, st, 8620, T32_AEV_ST_LAST_DG, sF, sC);
		p = ops->mult2_64(sh, gain_b, gain_c);
		xx = ops->div64(sh, (t32_u64)target_hi << 32 | target_lo, p);
		aux = sA << sx;
		m2 = ops->mult2_32(sh, m, aux);
		if ((xx >> 32) == 0) {
			if (!(m2 < (u32)xx))
				it = aux;
			else if (!(it < (u32)xx))
				it = t32_aev_lsr((u32)xx, sh) << sx;
		}
		*o_b = gain_b;
		*o_c = gain_c;
		break;
	case 7:
		it = t32_aev_clamp(buf, 8608, sE, sA) << sx;
		*o_b = t32_aev_clamp(buf, 8612, sD, sB);
		*o_c = t32_aev_clamp(buf, 8620, sF, sC);
		break;
	default:
		flag = t32_aev_core(st, sh, t32_st16(tune, 2920), T32_FLK_AFMODE(t32_st16(tune, 2922)), t32_st16(tune, 2924),
				    k50, buf[12842], target_lo, target_hi, m, &it, &gain_c, &gain_b, ops);
		*o_b = ops->mult2_32(sh, gain_b, sB);
		*o_c = ops->mult2_32(sh, gain_c, sC);
		break;
	}
	*o_a = it >> sx;
	if (flag) {
		u32 cnt = t32_ld32(st, 1184) + 1;

		t32_wr32(st, 1184, cnt);
		if (t32_ld32(tune, 1620) < cnt)
			t32_wr16(buf, 8568, 1);
	} else {
		t32_wr32(st, 1184, 0);
	}
}

/*
 * Entry k (0 .. 255) of the st +1696 table of tisp_ae_ev_list_alloc_calc's
 * mode 1.  The channel state block is 2184 B (d3a40 + ch * 2184); for k > 121
 * the vendor reads past it into the next channel's block, which stays zero:
 * the exposure list runs only with one pipeline (dc284 +900 == 1), so no
 * other channel is initialised.  Vendor-equal, without the out-of-range
 * read (openimp #333).
 */
#define T32_AEV_ST_BYTES	2184U
static inline u32 t32_aev_st_tab(const u8 *st, u32 k)
{
	u32 off = 1696 + 4 * k;

	if (off + 4 > T32_AEV_ST_BYTES)
		return 0;
	return t32_ld32(st, off < 1700 ? off : T32_AER_HI(off));
}

/* frame rate state shared by the cases of tisp_ae_ev_list_alloc_calc */
struct t32_aev_fps {
	u32 nv, rate_lim, rate_cur, ev_thr, rate_restore, ch;
};

/*
 * The vendor's frame rate decision for the exposure value v: above the new
 * limit nv the rate limit st[1264] is applied, above buf[8688] the rate
 * follows tisp_ae_max_exp_calc_fps (never raised above st[1264]), below it the
 * buf[8692] rate is restored.  Every change goes to tune[1664] and
 * tisp_set_ae_sensor_fps.  The max_exp hook's 3rd/4th argument registers are
 * stale in the vendor code and not passed.
 */
static inline void t32_aev_fps_adjust(u8 *tune, const struct t32_aev_fps *f, u32 v, const struct t32_aev_ops *ops)
{
	u32 r;

	if (f->nv < v) {
		if (f->rate_cur != f->rate_lim) {
			t32_wr32(tune, 1664, f->rate_lim);
			ops->set_fps(f->ch);
		}
	} else if (f->ev_thr < v) {
		r = ops->max_exp_fps(f->ch, v);
		if (f->rate_lim < r && f->rate_cur != r) {
			t32_wr32(tune, 1664, r);
			ops->set_fps(f->ch);
		}
	} else if (v < f->ev_thr && f->rate_restore != f->rate_cur && f->rate_cur != 0) {
		t32_wr32(tune, 1664, f->rate_restore);
		ops->set_fps(f->ch);
	}
}

/* the exposure word of the AE buffer (the state exposure mirrored here) */
#define T32_AEV_BUF_EXP	8608U

/*
 * tisp_ae_exp_clamp: frame rate decision on the stored exposure, then clamp it
 * to the new limit nv and floor it at the exposure minimum it_min.  Returns
 * the exposure << shift (sx = the low 5 bits of the fraction word).
 */
static inline u32 t32_aev_exp_clamp(u8 *tune, u8 *buf, const struct t32_aev_fps *f, u32 it_min,
				    u32 sx, const struct t32_aev_ops *ops)
{
	u32 exposure = t32_ld32(buf, T32_AEV_BUF_EXP), exposure_sx;

	t32_aev_fps_adjust(tune, f, exposure, ops);
	if (f->nv < exposure) {
		/* the vendor re-reads the exposure word and tests nv < value again: dead after this store */
		t32_wr32(buf, T32_AEV_BUF_EXP, f->nv);
		exposure = f->nv;
	}
	exposure_sx = exposure << sx;
	if (exposure < it_min) {
		exposure_sx = it_min << sx;
		t32_wr32(buf, T32_AEV_BUF_EXP, it_min);
	}
	return exposure_sx;
}

/* the result lo word of a division with a plain 32 bit divisor */
static inline u32 t32_aev_div64_lo(const struct t32_aev_ops *ops, u32 sh, t32_u64 a, u32 b)
{
	return (u32)ops->div64(sh, a, (t32_u64)b);
}

/* tisp_ae_ev_list_alloc_calc: the inputs and the allocation in work */
struct t32_aev_alloc {
	const struct t32_aev_ops *ops;
	u8 *tune, *buf;
	const u8 *st;
	struct t32_aev_fps fps;
	u32 sh, sx;		/* tune[1736]: the fraction bits, and the same as a shift count */
	u32 it_min;		/* st[608]: exposure minimum (lines) */
	u32 g1_min, g1_max;	/* st[612] / st[628]: range of the first gain */
	u32 g2_min, g2_max;	/* st[620] / st[636]: range of the second gain */
	u32 gmin_prod;		/* both minimum gains multiplied */
	u32 g1_span, g2_span;	/* maximum / minimum of the first / second gain */
	u32 all;		/* exposure and both gains are given */
	t32_u64 x;		/* the target a3:a2 */
	u32 it;			/* exposure << sx */
	u32 g1, g2;		/* the two gains */
};

static inline u32 t32_aev_mul(const struct t32_aev_alloc *a, u32 x, u32 y)
{
	return a->ops->mult2_32(a->sh, x, y);
}

static inline u32 t32_aev_div(const struct t32_aev_alloc *a, u32 x, u32 y)
{
	return a->ops->div32(a->sh, x, y);
}

/* target / d, the full quotient */
static inline t32_u64 t32_aev_xdiv(const struct t32_aev_alloc *a, u32 d)
{
	return a->ops->div64(a->sh, a->x, (t32_u64)d);
}

/* the stored exposure (T32: with the frame rate decision), clamped (buf[8608]) */
static inline u32 t32_aev_alloc_exp(const struct t32_aev_alloc *a)
{
#ifdef TX_ISP_T33
	return (a->all ? t32_aev_clamp(a->buf, T32_AEV_BUF_EXP, a->fps.nv, a->it_min) :
		t32_aev_given(a->buf, a->st, T32_AEV_BUF_EXP, T32_AEV_ST_LAST_IT, a->fps.nv, a->it_min)) << a->sx;
#else
	return t32_aev_exp_clamp(a->tune, a->buf, &a->fps, a->it_min, a->sx, a->ops);
#endif
}

/* the running first / second gain of the buffer (buf[8612] / buf[8620]), clamped */
static inline u32 t32_aev_alloc_g1(const struct t32_aev_alloc *a)
{
	return t32_aev_clamp(a->buf, 8612, a->g1_max, a->g1_min);
}

static inline u32 t32_aev_alloc_g2(const struct t32_aev_alloc *a)
{
	if (a->all)
		return t32_aev_clamp(a->buf, 8620, a->g2_max, a->g2_min);
	return t32_aev_given(a->buf, a->st, 8620, T32_AEV_ST_LAST_DG, a->g2_max, a->g2_min);
}

/* q limited to lo .. hi (a quotient above 32 bits is above hi) */
static inline u32 t32_aev_range(t32_u64 q, u32 lo, u32 hi)
{
	if (q < lo)
		return lo;
	return q < hi ? (u32)q : hi;
}

/*
 * Selector 1, the exposure is given: the target over the exposure is the total gain.  Up to the two minimum
 * gains multiplied both stay at the minimum; then the first gain takes all of it up to its maximum; the second
 * gain gets the rest, up to its maximum.
 */
static inline void t32_aev_alloc_gains(struct t32_aev_alloc *a)
{
	t32_u64 q;

	a->it = t32_aev_alloc_exp(a);
	q = t32_aev_xdiv(a, a->it);
	a->g1 = a->g1_min;
	a->g2 = a->g2_min;
	if (q <= a->gmin_prod)
		return;
	if (q <= a->g1_max) {
		a->g1 = (u32)q;
		return;
	}
	a->g1 = a->g1_max;
	if (q > t32_aev_mul(a, a->g1_max, a->g2_max))
		a->g2 = a->g2_max;
	else
		a->g2 = t32_aev_div64_lo(a->ops, a->sh, (u32)q, a->g1_max);
}

/*
 * Selectors 2, 4 and 6, one or both gains are given (2: the first, 4: the second, 6: both): the target over the
 * given gain(s) is the exposure e (<< sx), as far as it lies between the minimum exposure times the minimum
 * gains and the maximum exposure nv; inside that range the frame rate follows e (T32 only).  Below the range the
 * exposure is the minimum.  Above it the exposure is the maximum and the free gain takes the rest, limited to
 * the ratio of its range (maximum / minimum).  The vendor's selector 2 gives a free second gain of 1.0 below
 * the range and target / exposure inside it; selector 4 gives the minimum first gain in both.
 */
static inline void t32_aev_alloc_exposure(struct t32_aev_alloc *a, u32 sel)
{
	u32 fixed, it_low = a->it_min << a->sx, low, e, span, rest;
	t32_u64 q;

	if (sel == 6) {
		a->g1 = t32_aev_alloc_g1(a);
		a->g2 = t32_aev_alloc_g2(a);
		q = t32_aev_xdiv(a, t32_aev_mul(a, a->g1, a->g2));
	} else {
		fixed = sel == 2 ? t32_aev_alloc_g1(a) : t32_aev_alloc_g2(a);
		a->g1 = sel == 2 ? fixed : a->g1_min;
		a->g2 = sel == 2 ? 1U << a->sx : fixed;
		q = t32_aev_xdiv(a, fixed);
	}
	e = (u32)q;
	low = t32_aev_mul(a, a->gmin_prod, it_low);
	a->it = a->fps.nv << a->sx;
	if (q <= low) {
		a->it = it_low;
		return;
	}
	if (q > a->it) {
		if (sel == 6)
			return;
		span = sel == 2 ? a->g2_span : a->g1_span;
		rest = q > t32_aev_mul(a, a->it, span) ? span : t32_aev_div64_lo(a->ops, a->sh, e, a->it);
		if (sel == 2)
			a->g2 = rest;
		else
			a->g1 = rest;
		return;
	}
#ifndef TX_ISP_T33	/* the T33 changes the frame rate only from the list (t32_aev_list_between) */
	t32_aev_fps_adjust(a->tune, &a->fps, e, a->ops);
#endif
	a->it = t32_aev_lsr(e, a->sh) << a->sx;
	if (sel == 2)
		a->g2 = t32_aev_div64_lo(a->ops, a->sh, e, a->it);
}

/* the exposure list of the state: 16 targets (st +80, 64 bit) and their rows (st +672: +4 exposure, +8 / +12 gains) */
#define T32_AEV_LIST_TARGETS	80U
#define T32_AEV_LIST_ROWS	672U

static inline t32_u64 t32_aev_list_target(const u8 *st, u32 i)
{
	return (t32_u64)t32_ld32(st, T32_AEV_LIST_TARGETS + 8 * i + 4) << 32 | t32_ld32(st, T32_AEV_LIST_TARGETS + 8 * i);
}

/* row i as it is: exposure and both gains */
static inline void t32_aev_list_take(struct t32_aev_alloc *a, u32 i)
{
	const u8 *row = a->st + T32_AEV_LIST_ROWS + 16 * i;

	a->it = t32_ld32(row, 4) << a->sx;
	a->g1 = t32_ld32(row, 8);
	a->g2 = t32_ld32(row, 12);
}

/* the first gain is limited to cap: the second gain makes up for it */
static inline void t32_aev_list_cap(struct t32_aev_alloc *a, u32 cap)
{
	a->g2 = t32_aev_div64_lo(a->ops, a->sh, a->x, t32_aev_mul(a, a->it, cap));
	a->g1 = cap;
}

/*
 * The target lies between row and row + 1.  The frame rate first: an exposure of the two rows above st[624]
 * asks for the rate of the next row's exposure; with both below st[624] (and buf[8688] below it) that rate is
 * limited to the restore rate buf[8692].  Then the exposure e the target needs with the row's two gains: inside
 * the two rows' exposures it is used (whole lines) with the row's first gain, the second gain takes the rest
 * (a row without a first gain: the first gain takes the rest, up to the next row's).  Outside, the exposure is
 * the nearer row's and the first gain takes the rest: below the row's own first gain that one is used, above
 * the next row's first gain the next row's, and the second gain makes up for it.
 */
static inline void t32_aev_list_between(struct t32_aev_alloc *a, u32 row)
{
	const u8 *p = a->st + T32_AEV_LIST_ROWS + 16 * row;
	u32 it = t32_ld32(p, 4), it_next = t32_ld32(p, 20), g1 = t32_ld32(p, 8), g2 = t32_ld32(p, 12);
	u32 g1_next = t32_ld32(p, 24), it_fps = t32_ld32(a->st, 624), rate, e;

	if (it_fps < it || it_fps < it_next) {
		rate = a->ops->max_exp_fps(a->fps.ch, it_next);
		t32_wr32(a->tune, 1664, rate);
		a->ops->set_fps(a->fps.ch);
	} else if (it < it_fps && it_next < it_fps && a->fps.ev_thr < it_fps) {
		rate = a->ops->max_exp_fps(a->fps.ch, it_next);
		t32_wr32(a->tune, 1664, a->fps.rate_restore < rate ? a->fps.rate_restore : rate);
		a->ops->set_fps(a->fps.ch);
	}
	e = t32_aev_div64_lo(a->ops, a->sh, a->x, t32_aev_mul(a, g1, g2));
	a->g2 = g2;
	if (e < it << a->sx || it_next << a->sx < e) {
		a->it = (e < it << a->sx ? it : it_next) << a->sx;
		a->g1 = t32_aev_div64_lo(a->ops, a->sh, a->x, t32_aev_mul(a, a->it, g2));
		if (a->g1 < g1)
			t32_aev_list_cap(a, g1);
		else if (g1_next < a->g1)
			t32_aev_list_cap(a, g1_next);
		return;
	}
	a->it = (e >> a->sx) << a->sx;
	if (g1) {
		t32_aev_list_cap(a, g1);
		return;
	}
	a->g1 = t32_aev_div64_lo(a->ops, a->sh, a->x, t32_aev_mul(a, a->it, g2));
	if (g1_next < a->g1)
		t32_aev_list_cap(a, g1_next);
}

/* the exposure went down by ratio: the first gain follows, below its minimum the second gain takes over */
static inline void t32_aev_list_trade(struct t32_aev_alloc *a, u32 ratio)
{
	u32 r;

	a->g1 = t32_aev_mul(a, a->g1, ratio);
	if (a->g1 < a->g1_min) {
		r = t32_aev_mul(a, a->g2, t32_aev_div(a, ratio, a->g2_min));
		a->g2 = a->g2_min < r ? r : a->g2_min;
		a->g1 = a->g1_min;
	}
}

/*
 * List mode tune[2920] == 1: the exposure is limited to st[1700] lines.  An exposure at or above the limit goes
 * to the st +1696 table entry of its multiple (20 lines added), at most the next row's exposure.  Below the
 * limit tune[2922] decides: 1 the limit itself, 2 the limit scaled by tune[2924] / k (k is the vendor's 8th
 * argument) when that is below the limit and above the exposure (whole lines); a scaled limit at or above the
 * limit gives the limit without a change of the gains.  The gains follow every change of the exposure.
 */
static inline void t32_aev_list_limit(struct t32_aev_alloc *a, u32 row, u32 k)
{
	u32 limit = t32_ld32(a->st, T32_AER_HI(1700)) << a->sx, rule = t32_st16(a->tune, 2922), r, scaled;

	if (!(a->it < limit)) {
		r = t32_aev_div(a, (20U << a->sx) + a->it, limit);
		r = t32_aev_st_tab(a->st, (r >> a->sx) & 0xff) << a->sx;
		limit = t32_ld32(a->st, T32_AEV_LIST_ROWS + 16 * (row + 1) + 4) << a->sx;
		limit = limit < r ? limit : r;
	} else if (rule == 2) {
		r = t32_aev_div(a, (u32)t32_st16(a->tune, 2924) << a->sx, k << a->sx);
		scaled = t32_aev_mul(a, limit, r);
		if (!(scaled < limit)) {
			a->it = limit;
		} else if (a->it < scaled) {
			t32_aev_list_trade(a, t32_aev_div(a, a->it, scaled));
			a->it = (scaled >> a->sx) << a->sx;
		}
		return;
	} else if (rule != 1) {
		return;
	}
	t32_aev_list_trade(a, t32_aev_div(a, a->it, limit));
	a->it = limit;
}

/*
 * Selector 0, the exposure list.  The targets below x are counted (at most 15; a target repeated by its
 * successor ends the list).  A first target above x gives row 0 as it is; a target at the stored position
 * buf u16 8576 that is still below x gives that row; otherwise x lies between the last row below it and the
 * next one (a first target equal to x: rows 0 and 1).
 */
static inline void t32_aev_alloc_list(struct t32_aev_alloc *a, u32 k)
{
	u32 pos = t32_st16(a->buf, 8576), row = 0, n = 0;
	t32_u64 t;

	for (;;) {
		t = t32_aev_list_target(a->st, n);
		if (!(t < a->x))
			break;
		row = n++;
		if (n == 16 || t32_aev_list_target(a->st, n) == t)
			break;
	}
	if (n == 0 && t != a->x)
		t32_aev_list_take(a, 0);
	else if (t32_aev_list_target(a->st, pos) < a->x)
		t32_aev_list_take(a, pos);
	else
		t32_aev_list_between(a, row);
	if (t32_st16(a->tune, 2920) == 1)
		t32_aev_list_limit(a, row, k);
}

/*
 * tisp_ae_ev_list_alloc_calc: ev_alloc_calc with the exposure list.  The target x = a3:a2 is split into the
 * exposure and two gains.  The selector bits st[1276] (the exposure is given), st[1277] (the first gain is
 * given) and st[1279] (the second gain is given) take the given parts from the running values of the buffer
 * (buf[8608] with the frame rate decision, buf[8612], buf[8620]); st[1284] == 1 gives all three.  Without a
 * given part the exposure list is used (t32_aev_alloc_list).  The outputs are *o_a (exposure, lines), *o_b,
 * *o_c (the gains).  Frame rate changes: tune[1664] and the hooks.  The vendor return value (a leftover
 * pointer) is not reproduced.
 */
static inline void t32_aev_list_alloc_calc(const u8 *ctune, u8 *buf, u8 *st, u32 ch, u32 a2, u32 a3, u32 *o_a,
					   u32 *o_b, u32 *o_c, u32 k, const struct t32_aev_ops *ops)
{
	struct t32_aev_alloc a = {
		.ops = ops, .tune = (u8 *)ctune, .buf = buf, .st = st,
		.fps = { t32_ld32(buf, 8684), t32_ld32(st, 1264), t32_ld32(st, 1260), t32_ld32(buf, 8688),
			 t32_ld32(buf, 8692), ch },
		.sh = t32_st16(ctune, 1736), .sx = t32_st16(ctune, 1736) & 31,
		.it_min = t32_ld32(st, 608),
		.g1_min = t32_ld32(st, 612), .g1_max = t32_ld32(st, 628),
		.g2_min = t32_ld32(st, 620), .g2_max = t32_ld32(st, 636),
		.x = (t32_u64)a3 << 32 | a2,
	};
	u32 sel = (u32)st[1277] << 1 | (u32)st[1279] << 2 | st[1276];
	t32_u64 q;

	/*
	 * The vendor works these three out on entry, before it looks at the selector (0x2caa8 fix_point_mult2_32,
	 * 0x2cac4 / 0x2cad8 fix_point_div_32), also on the paths that never read them: same calls, same order.
	 */
	a.gmin_prod = t32_aev_mul(&a, a.g1_min, a.g2_min);
	a.g2_span = t32_aev_div(&a, a.g2_max, a.g2_min);
	a.g1_span = t32_aev_div(&a, a.g1_max, a.g1_min);
	if (st[1284] == 1)
		sel = 7;
	a.all = sel == 7;
	switch (sel) {
	case 1:
		t32_aev_alloc_gains(&a);
		break;
	case 2:
	case 4:
	case 6:
		t32_aev_alloc_exposure(&a, sel);
		break;
	case 3:		/* exposure and first gain given: the second gain takes the rest */
		a.it = t32_aev_alloc_exp(&a);
		a.g1 = t32_aev_alloc_g1(&a);
		q = t32_aev_xdiv(&a, t32_aev_mul(&a, a.it, a.g1));
		a.g2 = t32_aev_range(q, a.g2_min, a.g2_max);
		break;
	case 5:		/* exposure and second gain given: the first gain takes the rest */
		a.it = t32_aev_alloc_exp(&a);
		a.g2 = t32_aev_alloc_g2(&a);
		q = t32_aev_xdiv(&a, t32_aev_mul(&a, a.it, a.g2));
		a.g1 = t32_aev_range(q, a.g1_min, a.g1_max);
		break;
	case 7:
		a.it = t32_aev_alloc_exp(&a);
		a.g1 = t32_aev_alloc_g1(&a);
		a.g2 = t32_aev_alloc_g2(&a);
		break;
	default:
		t32_aev_alloc_list(&a, k);
		break;
	}
	*o_a = a.it >> a.sx;
	*o_b = a.g1;
	*o_c = a.g2;
}

#endif /* TX_ISP_T32_AEV_H */
