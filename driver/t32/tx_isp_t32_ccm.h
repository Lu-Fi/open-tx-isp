/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T32 colour correction matrix (CCM, block 0x9000) from the IQ bin at
 * AddSensor (S4 step 7): tisp_ccm_init -> tisp_ccm_interp_by_ct (5000 K),
 * tisp_ccm_interp_by_ev (exposure 0), tisp_ccm_calc_para_refresh,
 * tisp_ccm_write_reg and the block id.
 *
 * IQ bin section 12 (872 bytes) and the payload behind it: +0x364 knots of
 * 10 s32 { colour temperature, 3x3 matrix }, +0x365 the hysteresis in K.
 * The matrix of the knot at or around 5000 K is taken as it is when the
 * temperature is within the hysteresis of a knot, otherwise the nine
 * coefficients are interpolated linearly (clamped to +-0x1fff).  The
 * saturation/ev byte tables of the section are copied when the exposure
 * is below the first threshold (the init case: exposure 0), and the
 * 1/(range) factors of the five ranges are computed with the vendor's
 * power-of-two buckets.
 *
 * Built: the init flow with the vendor's initial state (colour temperature
 * 5000, exposure 0, no API override, no tuning array: section bytes
 * +0x360/+0x361 are cleared as the vendor does, so pass a writable copy).
 * A nonzero +0x38 word selects the fixed matrix of the section (+0x3c, nine
 * s32) instead of the knots, as tisp_ccm_interp_by_ct does.
 * A section whose +0x35f byte is 0 runs as the vendor's (tisp_ccm_init has no
 * refusal, T32 ko 0x8ceb8 only prints an id mismatch and goes on): the 12
 * exposure gains are 0x400 (t32_ccm_ev_interp, openimp #1874 B9-01).
 * Refused (beyond vendor, fail-closed): a wrong section id and an empty or
 * short knot table.  The exposure knot
 * interpolation (also with a zero first threshold) is t32_ccm_ev_knots.
 *
 * Per frame: struct t32_ccm keeps the vendor's state; t32_ccm_ct_update and
 * t32_ccm_ev_update are tisp_ccm_ct_update / tisp_ccm_ev_update with the cache
 * of the two interpolations and the API override switches.
 *
 * Checked bit-exact against the vendor flow (Matt Davis' recovered C, PR #15)
 * by tests/t32_oracle (t32_ccm_oracle: init, t32_ccmf_oracle: per frame).
 */
#ifndef TX_ISP_T32_CCM_H
#define TX_ISP_T32_CCM_H

#include "tx_isp_t32_tp.h"


#define T32_SEC_CCM		12
#define T32_CCM_SEC_BYTES	872U
#define T32_CCM_ID		0x0134dacdU
#define T32_CCM_CT		5000
#define T32_CCM_WRITES		24
#define T32_CCM_MAX_WRITES	24

/* section 12: the fields the start and the two interpolations use (byte offsets) */
enum {
	T32_CCM_SEC_EV_THR	= 0x34,		/* u32: exposure change an EV update needs */
	T32_CCM_SEC_FIXED	= 0x38,		/* u32: nonzero = the fixed matrix, 1 = the fixed EV set too */
	T32_CCM_SEC_FIX_MAT	= 0x3c,		/* nine s32: the fixed matrix */
	T32_CCM_SEC_FIX_GAIN	= 0x200,	/* twelve s16: the fixed EV gains */
	T32_CCM_SEC_CT_THR	= 0x248,	/* s16: colour temperature change an update needs */
	T32_CCM_SEC_FIX_LIM4	= 0x2ae,	/* four s16: the fixed limits of T32_CCM_CP_LIM4 */
	T32_CCM_SEC_FIX_LIM2	= 0x346,	/* two s16: the fixed limits of T32_CCM_CP_LIM2 */
	T32_CCM_SEC_EV_ON	= 0x35f,	/* exposure dependence on */
	T32_CCM_SEC_TUNE_SW	= 0x360,	/* 1: always tuned (see t32_ccm_tuned) */
	T32_CCM_SEC_DN		= 0x361,	/* day/night byte of the same switch */
	T32_CCM_SEC_SYNC_A	= 0x362,	/* 1: API matrix -> fixed matrix, EV switch -> API (untuned / tuned) */
	T32_CCM_SEC_SYNC_B	= 0x363,	/* 1: tuned matrix -> API, API EV switch -> section (tuned / untuned) */
	T32_CCM_SEC_KNOTS	= 0x364,	/* number of colour temperature knots in the payload */
	T32_CCM_SEC_HYST	= 0x365,	/* hysteresis around a knot in K */
};

/* the parameter block cp (struct t32_ccm): what the interpolations fill behind the 3x3 matrix */
enum {
	T32_CCM_CP_LIM4		= 0x3c,		/* four s16 limits (ranges 4 and 5 of t32_ccm_calc_para) */
	T32_CCM_CP_LIM2		= 0x4c,		/* two s16 limits (range 3) */
	T32_CCM_CP_EV_GAIN	= 0x50,		/* twelve s16 EV gains, 1024 = 1.0 */
};

static inline int t32_ccm_i32(const u8 *p)
{
	return (int)(p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24);
}

/*
 * tisp_ccm_sub_interp: a + round((b - a) * f / 4096).  The vendor forms the
 * product in 32 bit (sign-extended) before the rounding shift.
 */
static inline int t32_ccm_sub(u32 f, int a, int b)
{
	long long v = (int)((u32)(b - a) * f);

	return a + (int)((v >> 12) + ((v >> 11) & 1));
}

/* the bucket of tisp_ccm_calc_para_refresh: *shift and 1 / d scaled by 2^(shift + 10) */
static inline u32 t32_ccm_bucket(int d, u8 *shift)
{
	int k, base;

	if (d < 3) {
		*shift = 0;
		return d == 2 ? 0x200 : 0;
	}
	k = d > 0x400 ? 10 : d > 0x200 ? 9 : d > 0x100 ? 8 : d > 0x80 ? 7 : d > 0x40 ? 6 :
	    d > 0x20 ? 5 : d > 0x10 ? 4 : d > 8 ? 3 : d > 4 ? 2 : 1;
	base = 0x400 << k;
	*shift = (u8)k;
	return (u16)((u32)((d >> 1) + base) / (u32)d);
}

/* section u16 */
#define T32_CCM_S16(s, o)	t32_tp_le16((s) + (o))

/*
 * The exposure-dependent values of the section: twelve exposure knots (the
 * thresholds are u32 at +4, ascending) each carrying 22 u16 values, stored as
 * 22 arrays of 12 entries.  { offset in cp, offset of knot 0 in the section }.
 */
static const u16 t32_ccm_ev_map[22][2] = {
	{ 0x4c, 0x316 }, { 0x4e, 0x32e },
	{ 0x50, 0xe0 }, { 0x52, 0xf8 }, { 0x54, 0x110 }, { 0x56, 0x128 }, { 0x58, 0x140 }, { 0x5a, 0x158 },
	{ 0x5c, 0x170 }, { 0x5e, 0x188 }, { 0x60, 0x1a0 }, { 0x62, 0x1b8 }, { 0x64, 0x1d0 }, { 0x66, 0x1e8 },
	{ 0x3c, 0x2b6 }, { 0x3e, 0x2ce }, { 0x40, 0x2e6 }, { 0x42, 0x2fe },
	{ 0x44, 0x24a }, { 0x46, 0x262 }, { 0x48, 0x27e }, { 0x4a, 0x296 },
};

/*
 * tisp_ccm_interp_by_ev, knot part: ev = exposure >> 10 (the init flow passes
 * 0).  Below the first threshold the values of knot 0 are taken, at or above
 * the last (12th) threshold those of knot 11, in between the two neighbouring
 * knots are blended with f = ((ev - lo) * 4096 + (hi - lo) / 2) / (hi - lo)
 * (signed 32 bit operands, unsigned 64 bit division, as the vendor does).
 * The vendor's equal-threshold exit (returns 2) cannot be reached: the walk only
 * gets here with thr[k - 1] <= ev < thr[k].
 */
static inline void t32_ccm_ev_knots(const u8 *sec, u8 *cp, u32 ev)
{
	int k, i;

	for (k = 0; k < 12; k++) {
		u32 thr = t32_front_le32(sec + 4 + 4 * k);

		if (ev >= thr) {
			if (k != 11)
				continue;
			for (i = 0; i < 22; i++)
				t32_tp_put16(cp + t32_ccm_ev_map[i][0], T32_CCM_S16(sec, t32_ccm_ev_map[i][1] + 22));
			return;
		}
		if (k == 0) {
			for (i = 0; i < 22; i++)
				t32_tp_put16(cp + t32_ccm_ev_map[i][0], T32_CCM_S16(sec, t32_ccm_ev_map[i][1]));
			return;
		}
		{
			u32 prev = t32_front_le32(sec + 4 * k);
			u32 delta = thr - prev;
			long long num, den;
			u32 f;

			den = (int)delta;
			num = (long long)(int)(ev - prev) * 4096 + (den >> 1);
			f = (u32)t32_tp_div64((unsigned long long)num, (unsigned long long)den);
			for (i = 0; i < 22; i++) {
				u32 o = t32_ccm_ev_map[i][1] + 2 * (k - 1);

				t32_tp_put16(cp + t32_ccm_ev_map[i][0],
					     t32_ccm_sub(f, T32_CCM_S16(sec, o), T32_CCM_S16(sec, o + 2)));
			}
			return;
		}
	}
}

/*
 * The vendor's per-channel state of the block (tisp_ccm_init allocates it and
 * copies the compiled-in defaults d6d7c / d6d58 / d6de8 / d6d30 into it).
 */
struct t32_ccm {
	u8 *sec;		/* section 12, live: the vendor edits it (+0x3c, +0x35f) */
	const u8 *lut;		/* knot payload, sec[0x364] knots of 40 bytes */
	u32 lutbytes;
	u8 cp[0x68];		/* parameter block */
	u32 mat_out[9];		/* the matrix last handed out (a copy of cp[0..36)) */
	u32 ev_lo, ev_hi;	/* exposure of the last accepted ev update */
	u32 ct, ct_code;	/* colour temperature and knot band of the last ct update */
	u8 api_on, api_ev;	/* override switches of the API (d6d30 +0, +1) */
	u32 api_mat[9];		/* API override matrix (d6d30 +4) */
	u16 lut_size;		/* the vendor's t32_data_da93e: bytes of the last payload copy */
	/* the pointers tisp_ccm_deinit frees: ctx +8 cp, +12 mat, +4 state, +16 api */
	void *cp_owned, *mat_owned, *state_owned, *api_owned;
	void *(*lut_alloc)(u32 size);
	void (*lut_free)(void *p);
};

/* the compiled-in parameter block d6d7c (data.c:25868): identity matrix, limits, unit gains */
static const u32 t32_ccm_cp_default[26] = {
	0x400, 0, 0, 0, 0x400, 0, 0, 0, 0x400,
	0, 0, 0, 0, 0, 0,
	0x00800010, 0x06000400, 0x00800040, 0, 0,
	0x04000400, 0x04000400, 0x04000400, 0x04000400, 0x04000400, 0x04000400,
};

/*
 * Is the matrix computed by the tuning (1) or does the API override it (0)?
 * Section byte 0x360 = 1 or (0 with byte 0x361 below 2) always tunes; any
 * other value tunes only while the API switch is off.
 */
static inline int t32_ccm_tuned(const struct t32_ccm *st)
{
	const u8 *sec = st->sec;

	return sec[0x360] == 1 || (sec[0x360] == 0 && sec[0x361] < 2) || !st->api_on;
}

/*
 * tisp_ccm_interp_by_ct, matrix part: the matrix at colour temperature ct from
 * the knots (hysteresis hyst around each knot).  The vendor compares the knot
 * temperatures unsigned and forms the weighted sum in 32 bit (the low word of
 * its 64-bit multiply-accumulate).
 */
static inline void t32_ccm_knot_matrix(const u8 *lut, int knots, int hyst, u32 ct, int *mat)
{
	int i, idx;

	if (knots == 1 || t32_front_le32(lut) >= ct) {
		for (i = 0; i < 9; i++)
			mat[i] = t32_ccm_i32(lut + 4 + 4 * i);
	} else if (t32_front_le32(lut + 40 * (knots - 1)) <= ct) {
		for (i = 0; i < 9; i++)
			mat[i] = t32_ccm_i32(lut + 40 * (knots - 1) + 4 + 4 * i);
	} else {
		/* first knot at or above ct (exists: the last one is above) */
		for (idx = 1; idx < knots && t32_front_le32(lut + 40 * idx) < ct; idx++)
			;
		{
			const u8 *lo = lut + 40 * (idx - 1), *hi = lut + 40 * idx;
			u32 clo = t32_front_le32(lo), chi = t32_front_le32(hi);

			if (clo + (u32)hyst < ct && ct < chi - (u32)hyst) {
				int den = (int)(chi - clo - 2U * (u32)hyst), num = (int)(ct - clo - (u32)hyst);

				for (i = 0; i < 9; i++) {
					u32 a = t32_front_le32(lo + 4 + 4 * i), b = t32_front_le32(hi + 4 + 4 * i);
					int s = (int)((u32)(den - num) * a + (u32)num * b);
					u32 r = (u32)(den >> 1);

					s = (int)(s < 1 ? (u32)s - r : (u32)s + r) / den;
					mat[i] = s < -0x2000 ? -0x2000 : s > 0x1fff ? 0x1fff : s;
				}
			} else {
				/* within the hysteresis of a knot: that knot's matrix */
				const u8 *k = clo + (u32)hyst < ct ? hi : lo;

				for (i = 0; i < 9; i++)
					mat[i] = t32_ccm_i32(k + 4 + 4 * i);
			}
		}
	}
}

/*
 * The knot band of a colour temperature (signed compares, hysteresis hyst):
 * 0 below the first knot, 2k on knot k, 2k + 1 between knots k and k + 1,
 * 2 (knots - 1) at the last knot (the walk never reaches the vendor's final
 * "knots" value for knots >= 2, it is kept for exactness).
 */
static inline u32 t32_ccm_ct_band(const u8 *lut, int knots, int hyst, int ct)
{
	int i;

	if (!((int)((u32)hyst + t32_front_le32(lut)) < ct))
		return 0;
	if (!(ct < (int)(t32_front_le32(lut + 40 * (knots - 1)) - (u32)hyst)))
		return 2U * (u32)(knots - 1);
	for (i = 1; i < knots; i++) {
		u32 c = t32_front_le32(lut + 40 * i);

		if (ct < (int)(c - (u32)hyst)) {
			if ((int)((u32)hyst + t32_front_le32(lut + 40 * (i - 1))) < ct)
				return 2U * (u32)(i - 1) + 1;
		} else if (!((int)((u32)hyst + c) < ct)) {
			return 2U * (u32)i;
		}
	}
	return (u32)knots;
}

/*
 * tisp_ccm_interp_by_ct.  Returns 0 when the matrix was (re)computed, 1 when
 * nothing changed.  force 1 recomputes always; any other nonzero value only
 * lifts the cache (and is refused while the API overrides the matrix).
 * Cache: the same even band is done; the same odd band (between two knots) and
 * every band change need the colour temperature to move by more than the
 * u16 threshold at +0x248.
 */
static inline int t32_ccm_ct_interp(struct t32_ccm *st, u32 ct, u32 force)
{
	u8 *sec = st->sec, *cp = st->cp;
	int knots = sec[T32_CCM_SEC_KNOTS], hyst = sec[T32_CCM_SEC_HYST], i;
	u32 band, m;

	force &= 0xff;
	if (!t32_ccm_tuned(st)) {
		/* the API matrix, taken only on a forced call */
		if (force != 1)
			return 1;
		for (i = 0; i < 9; i++)
			t32_tp_put32(cp + 4 * i, st->api_mat[i]);
		memcpy(st->mat_out, st->api_mat, sizeof(st->mat_out));
		if (sec[T32_CCM_SEC_SYNC_A] == 1)
			for (i = 0; i < 9; i++)
				t32_tp_put32(sec + T32_CCM_SEC_FIX_MAT + 4 * i, st->api_mat[i]);
		return 0;
	}
	band = t32_ccm_ct_band(st->lut, knots, hyst, (int)ct);
	if (!force) {
		if (band == st->ct_code && !(band & 1))
			return 1;
		m = (u32)((int)(ct - st->ct) >> 31);
		if (!((int)T32_CCM_S16(sec, T32_CCM_SEC_CT_THR) < (int)(((ct - st->ct) ^ m) - m)))
			return 1;
	}
	st->ct = ct;
	st->ct_code = band;
	if (t32_front_le32(sec + T32_CCM_SEC_FIXED)) {
		/* fixed matrix: the section's own nine coefficients */
		memcpy(cp, sec + T32_CCM_SEC_FIX_MAT, 36);
	} else {
		int mat[9];

		t32_ccm_knot_matrix(st->lut, knots, hyst, ct, mat);
		for (i = 0; i < 9; i++)
			t32_tp_put32(cp + 4 * i, (u32)mat[i]);
	}
	for (i = 0; i < 9; i++)
		st->mat_out[i] = t32_front_le32(cp + 4 * i);
	if (sec[T32_CCM_SEC_SYNC_B] == 1)
		memcpy(st->api_mat, st->mat_out, sizeof(st->api_mat));
	return 0;
}

/*
 * tisp_ccm_interp_by_ev, cache and switches around t32_ccm_ev_knots.  The
 * exposure is hi:lo (64 bit; the knot walk uses hi << 22 | lo >> 10).
 * Returns 0 when the parameter block changed, 1 when not (cache hit, or the
 * fixed set of the section, which the vendor reports as 1 as well).
 */
static inline int t32_ccm_ev_interp(struct t32_ccm *st, u32 lo, u32 hi, u32 force)
{
	u8 *sec = st->sec, *cp = st->cp;
	int tuned = t32_ccm_tuned(st), i;
	u32 dv, thr, dhi;
	unsigned long long now = (unsigned long long)hi << 32 | lo, old = (unsigned long long)st->ev_hi << 32 | st->ev_lo, d;

	d = ((int)hi < (int)st->ev_hi || (hi == st->ev_hi && lo < st->ev_lo)) ? old - now : now - old;
	dhi = (u32)(d >> 32);
	dv = (int)dhi < 1 ? (u32)d : 0xffffffffU;
	force &= 0xff;

	if ((tuned && !sec[T32_CCM_SEC_EV_ON]) || (!tuned && !st->api_ev)) {
		/* no exposure dependence: unit gains */
		for (i = 0; i < 12; i++)
			t32_tp_put16(cp + T32_CCM_CP_EV_GAIN + 2 * i, 1024);
		if (!tuned && sec[T32_CCM_SEC_SYNC_B] == 1)
			sec[T32_CCM_SEC_EV_ON] = st->api_ev;
		if (tuned && sec[T32_CCM_SEC_SYNC_A] == 1)
			st->api_ev = sec[T32_CCM_SEC_EV_ON];
		return 0;
	}
	thr = t32_front_le32(sec + T32_CCM_SEC_EV_THR);
	if (dv < thr && !force)
		return 1;
	st->ev_lo = lo;
	st->ev_hi = hi;
	if (t32_front_le32(sec + T32_CCM_SEC_FIXED) == 1) {
		t32_tp_put16(cp + T32_CCM_CP_LIM2, T32_CCM_S16(sec, T32_CCM_SEC_FIX_LIM2));
		t32_tp_put16(cp + T32_CCM_CP_LIM2 + 2, T32_CCM_S16(sec, T32_CCM_SEC_FIX_LIM2 + 2));
		for (i = 0; i < 12; i++)
			t32_tp_put16(cp + T32_CCM_CP_EV_GAIN + 2 * i, T32_CCM_S16(sec, T32_CCM_SEC_FIX_GAIN + 2 * i));
		for (i = 0; i < 4; i++)
			t32_tp_put16(cp + T32_CCM_CP_LIM4 + 2 * i, T32_CCM_S16(sec, T32_CCM_SEC_FIX_LIM4 + 2 * i));
		return 1;
	}
	t32_ccm_ev_knots(sec, cp, hi << 22 | lo >> 10);
	return 0;
}

/* tisp_ccm_calc_para_refresh: { hi, lo, scale, shift } of five ranges */
static inline void t32_ccm_calc_para(struct t32_ccm *st)
{
	static const u8 ranges[5][4] = {	/* hi, lo, scale, shift offset in cp */
		{ 0x46, 0x44, 0x26, 0x24 }, { 0, 0, 0x2a, 0x28 }, { 0x4a, 0x48, 0x2e, 0x2c },
		{ 0x4e, 0x4c, 0x32, 0x30 }, { 0x3e, 0x3c, 0x36, 0x34 } };
	u8 *cp = st->cp;
	const u8 *sec = st->sec;
	int i, d;
	u32 v;
	u8 sh;

	for (i = 0; i < 5; i++) {
		if (i == 1)
			d = (int)T32_CCM_S16(sec, 0x27c) - (int)T32_CCM_S16(sec, 0x27a);
		else
			d = (int)t32_tp_le16(cp + ranges[i][0]) - (int)t32_tp_le16(cp + ranges[i][1]);
		v = t32_ccm_bucket(d, &sh);
		t32_tp_put16(cp + ranges[i][2], v);
		cp[ranges[i][3]] = sh;
	}
	d = (int)t32_tp_le16(cp + 0x42) - (int)t32_tp_le16(cp + 0x40);
	v = t32_ccm_bucket(d, &sh);
	t32_tp_put16(cp + 0x3a, v);
	cp[0x38] = sh;
}

/*
 * tisp_ccm_write_reg: the register words of the three groups in the vendor's write order (struct t32_tp_field,
 * tx_isp_t32_tp.h): V = a field of the parameter block cp, S = a field of section 12.
 */
#define R	T32_TP_R
#define V	T32_TP_V
#define S	T32_TP_S
#define END	T32_TP_END

/* the matrix part 0x9040..0x9050 */
static const struct t32_tp_field t32_ccm_matrix_fields[] = {
	R(0x9040), V(4, 14, 16), V(0, 14, 0),
	R(0x9044), V(0xc, 14, 16), V(8, 14, 0),
	R(0x9048), V(0x14, 14, 16), V(0x10, 14, 0),
	R(0x904c), V(0x1c, 14, 16), V(0x18, 14, 0),
	R(0x9050), S(0x359, 2, 28), S(0x358, 2, 24), S(0x357, 1, 20), S(0x356, 1, 16), V(0x20, 14, 0),
	END,
};

/* the exposure part 0x9054..0x908c */
static const struct t32_tp_field t32_ccm_ev_fields[] = {
	R(0x9054), V(0x24, 4, 28), V(0x46, 11, 16), V(0x44, 11, 4), S(0x35a, 1, 0),
	R(0x9058), V(0x28, 4, 28), S(0x27a, 12, 16), S(0x35b, 1, 12), V(0x26, 10, 0),
	R(0x905c), V(0x2a, 10, 12), S(0x27c, 12, 0),
	R(0x9060), V(0x2c, 4, 28), V(0x4a, 11, 16), V(0x48, 11, 4), S(0x35c, 1, 0),
	R(0x9064), V(0x30, 4, 28), V(0x4c, 11, 16), S(0x35d, 1, 12), V(0x2e, 10, 0),
	R(0x9068), V(0x32, 10, 12), V(0x4e, 11, 0),
	R(0x906c), V(0x3e, 11, 16), V(0x3c, 11, 4), S(0x35e, 1, 0),
	R(0x9070), V(0x42, 11, 12), V(0x40, 11, 0),
	R(0x9074), V(0x38, 4, 28), V(0x34, 4, 24), V(0x3a, 10, 12), V(0x36, 10, 0),
	R(0x9078), V(0x52, 14, 16), V(0x50, 14, 0),
	R(0x907c), V(0x56, 14, 16), V(0x54, 14, 0),
	R(0x9080), V(0x5a, 14, 16), V(0x58, 14, 0),
	R(0x9084), V(0x5e, 14, 16), V(0x5c, 14, 0),
	R(0x9088), V(0x62, 14, 16), V(0x60, 14, 0),
	R(0x908c), V(0x66, 14, 16), V(0x64, 14, 0),
	END,
};

/* the tail 0x9090, 0x9094 */
static const struct t32_tp_field t32_ccm_tail_fields[] = {
	R(0x9090), S(0x350, 8, 24), S(0x34e, 8, 16), S(0x34c, 8, 8), S(0x34a, 8, 0),
	R(0x9094), S(0x354, 8, 8), S(0x352, 8, 0),
	END,
};

#undef R
#undef V
#undef S
#undef END

/*
 * tisp_ccm_write_reg(mode): 0 all groups, 1 the exposure part (0x9054..0x908c),
 * 2 the matrix part (0x9040..0x9050), 3 the tail (0x9090, 0x9094); every mode
 * ends with the update strobe 0x9010.  Returns the number of writes.
 */
static inline unsigned int t32_ccm_write(const struct t32_ccm *st, u32 mode, struct t32_front_write *w)
{
	unsigned int n = 0;

	mode &= 0xff;
	if (mode == 0 || mode == 2)
		t32_tp_put_fields(t32_ccm_matrix_fields, st->sec, st->cp, w, &n);
	if (mode < 2)
		t32_tp_put_fields(t32_ccm_ev_fields, st->sec, st->cp, w, &n);
	if (mode == 0 || mode == 3)
		t32_tp_put_fields(t32_ccm_tail_fields, st->sec, st->cp, w, &n);
	T32_FWR(w, n, 0x9010, 1);
	return n;
}

/*
 * tisp_ccm_ct_update: the colour temperature changed.  Recomputes the matrix
 * (not forced) and writes the matrix part.  Returns the number of writes
 * (0 when the cache says nothing changed).
 */
static inline int t32_ccm_ct_update(struct t32_ccm *st, u32 ct, struct t32_front_write *w)
{
	if (t32_ccm_ct_interp(st, ct, 0))
		return 0;
	return (int)t32_ccm_write(st, 2, w);
}

/*
 * tisp_ccm_ev_update: the exposure (hi:lo) changed.  The exposure is limited
 * to 256 << 32, the interpolation is not forced; on a change the derived
 * parameters are refreshed and the exposure part written.
 */
static inline int t32_ccm_ev_update(struct t32_ccm *st, u32 lo, u32 hi, struct t32_front_write *w)
{
	if (hi > 256 || (hi == 256 && lo != 0)) {
		lo = 0;
		hi = 256;
	}
	if (t32_ccm_ev_interp(st, lo, hi, 0))
		return 0;
	t32_ccm_calc_para(st);
	return (int)t32_ccm_write(st, 1, w);
}

/*
 * tisp_ccm_init with the state kept: sec: writable copy of section 12, lut:
 * the payload behind it (lutbytes long, knots * 40).  Returns the number of
 * writes (24), -1 on a refused section.
 */
static inline int t32_ccm_start(struct t32_ccm *st, u8 *sec, const u8 *lut, u32 lutbytes, struct t32_front_write *w)
{
	unsigned int n;
	int i;

	if (t32_front_le32(sec) != T32_CCM_ID)
		return -1;
	st->sec = sec;
	st->lut = lut;
	st->lutbytes = lutbytes;
	sec[T32_CCM_SEC_TUNE_SW] = 0;
	sec[T32_CCM_SEC_DN] = 0;
	if (sec[T32_CCM_SEC_KNOTS] < 1 || lutbytes < (u32)sec[T32_CCM_SEC_KNOTS] * 40U)
		return -1;
	for (i = 0; i < 26; i++)
		t32_tp_put32(st->cp + 4 * i, t32_ccm_cp_default[i]);
	for (i = 0; i < 9; i++) {
		st->mat_out[i] = t32_ccm_cp_default[i];
		st->api_mat[i] = t32_ccm_cp_default[i];
	}
	st->ev_lo = 0;
	st->ev_hi = 0;
	st->ct = T32_CCM_CT;
	st->ct_code = 255;
	st->api_on = 0;
	st->api_ev = 0;
	st->cp_owned = NULL;
	st->mat_owned = NULL;
	st->state_owned = NULL;
	st->api_owned = NULL;
	st->lut_size = 0;
	st->lut_alloc = NULL;
	st->lut_free = NULL;

	/* first calls forced: colour temperature 5000, exposure 0 */
	t32_ccm_ct_interp(st, T32_CCM_CT, 1);
	t32_ccm_ev_interp(st, 0, 0, 1);
	t32_ccm_calc_para(st);
	n = t32_ccm_write(st, 0, w);
	T32_FWR(w, n, 0x9000, T32_CCM_ID);
	return (int)n;
}

/*
 * tisp_ccm_dn_params_refresh: the tuning section moved (day/night switch).
 * The vendor points the state at the new section (+0x7e40 of the tuning
 * block), clears the day/night byte +0x361, then forces both interpolations
 * (colour temperature and exposure from the state), refreshes the derived
 * parameters and writes all groups.
 */
static inline int t32_ccm_dn_params_refresh(struct t32_ccm *st, u8 *tuning_base,
					    struct t32_front_write *w)
{
	st->sec = tuning_base + 0x7e40;
	st->sec[0x361] = 0;
	t32_ccm_ct_interp(st, st->ct, 1);
	t32_ccm_ev_interp(st, st->ev_lo, st->ev_hi, 1);
	t32_ccm_calc_para(st);
	return (int)t32_ccm_write(st, 0, w);
}

/*
 * tisp_ccm_wdr_en: the WDR mode changed.  Forces both interpolations from
 * the state and writes all groups.
 */
static inline int t32_ccm_wdr_en(struct t32_ccm *st, struct t32_front_write *w)
{
	t32_ccm_ct_interp(st, st->ct, 1);
	t32_ccm_ev_interp(st, st->ev_lo, st->ev_hi, 1);
	t32_ccm_calc_para(st);
	return (int)t32_ccm_write(st, 0, w);
}

/* tisp_ccm_wake_up: rewrite all groups from the current parameter block */
static inline int t32_ccm_wake_up(struct t32_ccm *st, struct t32_front_write *w)
{
	return (int)t32_ccm_write(st, 0, w);
}

/*
 * tisp_ccm_irq_frame_done: bump the per-channel frame counter (the vendor's
 * u32 at t32_data_e28e0[ch], masked to 17 bits).  The port takes the counter
 * slot directly.
 */
static inline u32 t32_ccm_irq_frame_done(u32 *frame)
{
	*frame = (*frame + 1) & 0x1ffffU;
	return 1;
}

/*
 * The API block of the vendor's context (ctx +16, 40 bytes, a copy of d6d30):
 * { api_on, api_ev, 2 pad bytes, nine s32 } = api_on .. api_mat of the state.
 */
static inline u8 *t32_ccm_api_blob(const struct t32_ccm *st)
{
	return (u8 *)st + __builtin_offsetof(struct t32_ccm, api_on);
}

/*
 * tisp_ccm_deinit: the vendor's context is { sec, state, cp, mat, api } (offsets
 * 0, 4, 8, 12, 16).  Frees +8, +12, +4, +16 (each when set) and the context,
 * then clears the slot.  The section copy (+0) is not freed.
 */
static inline int t32_ccm_deinit(void (*vfree)(void *p), struct t32_ccm **slot)
{
	struct t32_ccm *st = *slot;

	if (st) {
		if (st->cp_owned)
			vfree(st->cp_owned);
		if (st->mat_owned)
			vfree(st->mat_owned);
		if (st->state_owned)
			vfree(st->state_owned);
		if (st->api_owned)
			vfree(st->api_owned);
		vfree(*slot);
		*slot = NULL;
	}
	return 0;
}

/*
 * tisp_ccm_param_array_get: copy the section (872 bytes), the 36-byte matrix
 * handed out last (ctx +12), then the knot payload (knots * 40 bytes) into buf; *len is
 * 908 + knots * 40.  The vendor reads the knot count from sec[0x364] and the
 * payload from t32_data_dc274[ch] + 24.
 */
static inline int t32_ccm_param_array_get(const struct t32_ccm *st, u8 *buf, u32 *len)
{
	u32 knots = st->sec[0x364];
	u32 i;

	memcpy(buf, st->sec, T32_CCM_SEC_BYTES);
	memcpy(buf + T32_CCM_SEC_BYTES, st->mat_out, 36);
	for (i = 0; i < knots; i++)
		memcpy(buf + 908 + 40 * i, st->lut + 40 * i, 40);
	*len = 908 + knots * 40;
	return 0;
}

/*
 * tisp_ccm_param_array_set: copy the section (872 bytes) in, grow the knot
 * payload to knots * 40 bytes when needed, copy the payload, then force both
 * interpolations (colour temperature from the state, exposure from the state)
 * and write all groups.  The vendor sets sec[0x361] = 1 and the exposure
 * cache to 255 before the forced calls.
 */
static inline int t32_ccm_param_array_set(struct t32_ccm *st, const u8 *buf,
					  struct t32_front_write *w)
{
	u32 need;

	memcpy(st->sec, buf, T32_CCM_SEC_BYTES);
	need = (u32)st->sec[0x364] * 40U;
	if (need > st->lutbytes) {
		if (st->lut) {
			st->lut_free((void *)st->lut);
			st->lut = NULL;
		}
		st->lutbytes = need;
		st->lut = st->lut_alloc(need);
	}
	st->lut_size = (u16)need;
	memcpy((u8 *)st->lut, buf + 872, (u16)need);
	st->sec[0x361] = 1;
	st->ct_code = 255;
	t32_ccm_ct_interp(st, st->ct, 1);
	t32_ccm_ev_interp(st, st->ev_lo, st->ev_hi, 1);
	t32_ccm_calc_para(st);
	return (int)t32_ccm_write(st, 0, w);
}

/*
 * tisp_ccm_api_set: the API hands a 40-byte matrix.  The vendor sets
 * sec[0x361] = 2, the exposure cache to 255, copies the matrix into the API
 * slot, forces both interpolations and writes all groups.
 */
static inline int t32_ccm_api_set(struct t32_ccm *st, const u8 *mat,
				  struct t32_front_write *w)
{
	st->sec[0x361] = 2;
	st->ct_code = 255;
	memcpy(t32_ccm_api_blob(st), mat, 40);
	t32_ccm_ct_interp(st, st->ct, 1);
	t32_ccm_ev_interp(st, st->ev_lo, st->ev_hi, 1);
	t32_ccm_calc_para(st);
	return (int)t32_ccm_write(st, 0, w);
}

/* tisp_ccm_api_get: copy the 40-byte API matrix out; -1 when no context */
static inline int t32_ccm_api_get(const struct t32_ccm *st, u8 *mat)
{
	if (!st)
		return -1;
	memcpy(mat, t32_ccm_api_blob(st), 40);
	return 0;
}

static inline int t32_ccm_init(u8 *sec, const u8 *lut, u32 lutbytes, struct t32_front_write *w)
{
	struct t32_ccm st;

	return t32_ccm_start(&st, sec, lut, lutbytes, w);
}

#endif /* TX_ISP_T32_CCM_H */
