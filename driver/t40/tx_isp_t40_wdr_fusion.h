/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T40 Tiziano_wdr_fusion_fpga (openimp #1550): per frame WDR fusion parameters, readable C of the
 * vendor function (tx-isp-t40.ko b311092b 0x3a92c, 0x2d20 bytes).  Included once by
 * tx_isp_t40_recovered.c.  The machine lift had 84 lost div/mflo/madd/seh/negu sites and compiled
 * without a return path, so tisp_wdr_main_process ended after the call (#1542).
 * Oracle-proven, not bit-exact: tools/ko_emu/oracle_t40_wdr_fusion_1550.py (Unicorn, vendor ko).
 *
 * The argument is the WDR parameter record (main_wdr_used_para / seco_wdr_used_para): byte 0 the
 * frame number flag, +0x0c short and +0x10 long exposure, +0x24a8.. statistics (block sums 0x24c0 /
 * 0x2844, histogram 0x2bc8), +0x2e48.. hardware image (fusion curve +0x2e84, 99 entry tone curve
 * +0x2f46, 33 entry curve +0x300c, register mirror +0x304e..+0x30b8), +0x30ba.. tuning (the WDR
 * block of the tuning bin).
 *
 * Vendor quirks kept: the knot interpolations divide without zero checks (the kernel is built with
 * -mno-check-zero-division like the vendor ko, no trap); the two statistics buffers are cleared with
 * 510 and 450 bytes and summed over the sort length (up to 255 entries) as the vendor does.
 */
#ifndef TX_ISP_T40_WDR_FUSION_H
#define TX_ISP_T40_WDR_FUSION_H

/* fusion state kept across frames (vendor .bss b311092b: fix_y_tmp 0x42c4, diff_fix_y 0x42b8,
 * frameSum_fix_y 0x42b4, thr_maxvalue_tmp 0x42d0, ev_change_switch 0x42d2, ev_last_switch 0x42d4,
 * frameSum 0x42d6, wdr_fus_par01_tmp 0x42d8; .data maxvalue_16bit_tmp 0x2bfc2 = 0xfff).  The vendor's
 * diff_fix_y (0x42b8) and diff_thr_maxvalue (0x42ce) are written before every read and only in this
 * function (no other reference in the ko): locals here. */
static u16 fix_y_tmp[5], thr_maxvalue_tmp;
static u16 ev_change_switch, ev_last_switch;
static u8 frameSum_fix_y, frameSum;
static u32 wdr_fus_par01_tmp[2];
static u16 maxvalue_16bit_tmp = 0xfff;

/* vendor .rodata+0x1870: default 97 entry fusion table copied to +0x2e84 every frame */
static const u16 t40_wdrf_fus_def[97] = {
	0, 96, 192, 280, 360, 440, 510, 580, 650, 710, 770, 830, 892, 953, 1013, 1073, 1131, 1185, 1235, 1285,
	1342, 1409, 1484, 1556, 1618, 1668, 1714, 1765, 1826, 1889, 1946, 1993, 2033, 2072, 2115, 2162, 2210,
	2253, 2291, 2325, 2359, 2395, 2433, 2472, 2511, 2546, 2578, 2607, 2636, 2666, 2696, 2727, 2758, 2787,
	2815, 2842, 2867, 2891, 2914, 2936, 2958, 2980, 3002, 3024, 3047, 3088, 3122, 3155, 3195, 3234, 3267,
	3302, 3341, 3373, 3398, 3428, 3464, 3497, 3526, 3555, 3589, 3625, 3659, 3693, 3728, 3757, 3778, 3801,
	3830, 3864, 3898, 3932, 3965, 3998, 4031, 4063, 4095,
};

/* vendor .rodata+0x1934: default 33 entry curve */
static const u16 t40_wdrf_curve_def[33] = {
	0, 16, 32, 48, 64, 96, 128, 160, 192, 224, 256, 320, 384, 448, 512, 640, 768, 896, 1024, 1152,
	1280, 1408, 1536, 1792, 2048, 2304, 2560, 2816, 3072, 3328, 3584, 3840, 4095,
};

#define T40_WDRF_N	33		/* curve entries */
#define T40_WDRF_CSZ	(2 * T40_WDRF_N)

/* u8 field of the record (macros: an inline function swaps two registers in the caller, not bit-exact) */
#define t40_wdrf_r8(p, off)	((p)[off])
#define t40_wdrf_w8(p, off, v)	((p)[off] = (v))

static inline u32 t40_wdrf_r16(const u8 *p, u32 off)
{
	return *(const u16 *)(p + off);
}

static inline int t40_wdrf_s16(const u8 *p, u32 off)
{
	return *(const s16 *)(p + off);
}

static inline u32 t40_wdrf_r32(const u8 *p, u32 off)
{
	return *(const u32 *)(p + off);
}

static inline void t40_wdrf_w16(u8 *p, u32 off, u32 v)
{
	*(u16 *)(p + off) = (u16)v;
}

static inline void t40_wdrf_w32(u8 *p, u32 off, u32 v)
{
	*(u32 *)(p + off) = v;
}

/* knot table x[n] at xo, y[n] at yo: y0 below x0, y[n-1] from x[n-1] on, else
 * y0 + (span / 2 + (y1 - y0)(v - x0)) / span, signed division, 16 bit */
static inline u32 t40_wdrf_knots(const u8 *p, u32 xo, u32 yo, u32 n, u32 v)
{
	u32 i;

	if (v < t40_wdrf_r16(p, xo))
		return t40_wdrf_r16(p, yo);
	if (!(v < t40_wdrf_r16(p, xo + 2 * (n - 1))))
		return t40_wdrf_r16(p, yo + 2 * (n - 1));
	for (i = 1; i < n; i++)
		if (v < t40_wdrf_r16(p, xo + 2 * i)) {
			u32 x0 = t40_wdrf_r16(p, xo + 2 * i - 2), y0 = t40_wdrf_r16(p, yo + 2 * i - 2);
			int span = (int)(t40_wdrf_r16(p, xo + 2 * i) - x0);

			return (y0 + (u32)((int)((u32)(span / 2) + (t40_wdrf_r16(p, yo + 2 * i) - y0) * (v - x0)) /
					   span)) & 0xffff;
		}
	return 0;
}

/* same, unsigned division (span / 2 signed) */
static inline u32 t40_wdrf_uknots(const u8 *p, u32 xo, u32 yo, u32 n, u32 v)
{
	u32 i;

	if (v < t40_wdrf_r16(p, xo))
		return t40_wdrf_r16(p, yo);
	if (!(v < t40_wdrf_r16(p, xo + 2 * (n - 1))))
		return t40_wdrf_r16(p, yo + 2 * (n - 1));
	for (i = 1; i < n; i++)
		if (v < t40_wdrf_r16(p, xo + 2 * i)) {
			u32 x0 = t40_wdrf_r16(p, xo + 2 * i - 2), y0 = t40_wdrf_r16(p, yo + 2 * i - 2);
			u32 span = t40_wdrf_r16(p, xo + 2 * i) - x0;

			return (y0 + ((u32)((int)span / 2) + (t40_wdrf_r16(p, yo + 2 * i) - y0) * (v - x0)) / span) &
			       0xffff;
		}
	return 0;
}

/* signed knot table (16 bit result, signed y and division) */
static inline int t40_wdrf_sknots(const u8 *p, u32 xo, u32 yo, u32 n, u32 v)
{
	u32 i;

	if (v < t40_wdrf_r16(p, xo))
		return t40_wdrf_s16(p, yo);
	if (!(v < t40_wdrf_r16(p, xo + 2 * (n - 1))))
		return t40_wdrf_s16(p, yo + 2 * (n - 1));
	for (i = 1; i < n; i++)
		if (v < t40_wdrf_r16(p, xo + 2 * i)) {
			u32 x0 = t40_wdrf_r16(p, xo + 2 * i - 2), y0 = t40_wdrf_r16(p, yo + 2 * i - 2);
			int span = (int)(t40_wdrf_r16(p, xo + 2 * i) - x0);

			return (s16)(y0 + (u32)((int)((u32)(span / 2) + (t40_wdrf_r16(p, yo + 2 * i) - y0) * (v - x0)) /
						span));
		}
	return 0;
}

/* knot table through tisp_wdr_interplate, 16 bit result */
static inline u32 t40_wdrf_iknots(const u8 *p, u32 xo, u32 yo, u32 n, u32 v)
{
	u32 i;

	if (v < t40_wdrf_r16(p, xo))
		return t40_wdrf_r16(p, yo);
	if (!(v < t40_wdrf_r16(p, xo + 2 * (n - 1))))
		return t40_wdrf_r16(p, yo + 2 * (n - 1));
	for (i = 1; i < n; i++)
		if (v < t40_wdrf_r16(p, xo + 2 * i))
			return (u32)tisp_wdr_interplate(t40_wdrf_r16(p, xo + 2 * i - 2), t40_wdrf_r16(p, xo + 2 * i),
							t40_wdrf_r16(p, yo + 2 * i - 2), t40_wdrf_r16(p, yo + 2 * i), v) & 0xffff;
	return 0;
}

/* 5 values at v: set lo (5 u16) up to x0, set lo + 10 above x1, interpolated between */
static inline void t40_wdrf_set5(const u8 *p, u32 xo, u32 lo, u16 *out, u32 v)
{
	u32 x0 = t40_wdrf_r16(p, xo), x1 = t40_wdrf_r16(p, xo + 2), i;

	for (i = 0; i < 5; i++) {
		u32 a = t40_wdrf_r16(p, lo + 2 * i), b = t40_wdrf_r16(p, lo + 10 + 2 * i);

		out[i] = (u16)(!(x0 < v) ? a : !(x1 < v) ? (u32)tisp_wdr_interplate(x0, x1, a, b, v) : b);
	}
}

/* curve segment c[i] = a + ((b - a) d + 2^(sh-1)) >> sh (a, b signed); a == NULL: a = c */
static inline void t40_wdrf_seg(u16 *c, const u8 *a, const u8 *b, u32 d, u32 sh)
{
	u32 i;

	for (i = 0; i < T40_WDRF_N; i++) {
		int y0 = a ? t40_wdrf_s16(a, 2 * i) : (s16)c[i], y1 = t40_wdrf_s16(b, 2 * i);

		c[i] = (u16)(((int)((u32)(y1 - y0) * d + (1U << (sh - 1))) >> sh) + y0);
	}
}

/* last segment: c[i] = a + ((b - a) d + span / 2) / span, signed */
static inline void t40_wdrf_segn(u16 *c, const u8 *a, const u8 *b, u32 d, int span)
{
	u32 i;

	for (i = 0; i < T40_WDRF_N; i++) {
		int y0 = t40_wdrf_s16(a, 2 * i), y1 = t40_wdrf_s16(b, 2 * i);

		c[i] = (u16)((int)((u32)(y1 - y0) * d + (u32)(span >> 1)) / span + y0);
	}
}

/*
 * Fusion curve at u (6 knots +0x32fc, 5 curves of 33 u16 from set): from c (the base) to
 * set[0] up to knot 1, then set[k - 1] to set[k] per knot interval, set[4] above the last
 * knot; c unchanged at or below knot 0.
 */
static inline void t40_wdrf_curve(const u8 *p, u16 *c, u32 set, u32 u)
{
	const u8 *s = p + set;	/* curve n of the set is s + n * T40_WDRF_CSZ */
	u32 k[6], i;

	for (i = 0; i < 6; i++)
		k[i] = t40_wdrf_r16(p, 0x32fc + 2 * i);
	if (!(k[0] < u))
		return;
	if (u <= k[1])
		t40_wdrf_seg(c, NULL, s, (u - k[0]) & 0xffff, 5);
	else if (u <= k[2])
		t40_wdrf_seg(c, s, s + 1 * T40_WDRF_CSZ, (u - k[1]) & 0xffff, 6);
	else if (u <= k[3])
		t40_wdrf_seg(c, s + 1 * T40_WDRF_CSZ, s + 2 * T40_WDRF_CSZ, (u - k[2]) & 0xffff, 7);
	else if (u <= k[4])
		t40_wdrf_seg(c, s + 2 * T40_WDRF_CSZ, s + 3 * T40_WDRF_CSZ, (u - k[3]) & 0xffff, 7);
	else if (u <= k[5])
		t40_wdrf_segn(c, s + 3 * T40_WDRF_CSZ, s + 4 * T40_WDRF_CSZ, (u - k[4]) & 0xffff, (int)(k[5] - k[4]));
	else
		memcpy(c, s + 4 * T40_WDRF_CSZ, T40_WDRF_CSZ);
}

/* luminance statistics of the WDR parameter record */
#define T40_WDRF_HIST		0x2bc8	/* 160 bin histogram */
#define T40_WDRF_LUM_OUT	0x32d8	/* four luminance levels (u16, ..0x32de) */
#define T40_WDRF_LUM_WGT	0x32e0	/* weights */
#define T40_WDRF_LUM_LVL	0x32e4	/* levels */

/* luminance levels +0x32d8..0x32de of the 160 bin histogram +0x2bc8 (levels +0x32e4, weights +0x32e0) */
static inline void t40_wdrf_lum(u8 *p, const u16 *lut)
{
	tisp_wdr_get_lum_s((uintptr_t)(p + T40_WDRF_HIST), (uintptr_t)(p + T40_WDRF_LUM_LVL),
			   (uintptr_t)(p + T40_WDRF_LUM_OUT), (uintptr_t)(p + T40_WDRF_LUM_WGT), (uintptr_t)lut);
}

/* ramp step of the curve knots a -> b: ((b - a + add) & mask) >> sh (a, b signed) */
static inline s16 t40_wdrf_step(u16 a, u16 b, u32 add, u32 mask, u32 sh)
{
	return (s16)((((u32)((int)(s16)b - (int)(s16)a) + add) & mask) >> sh);
}

/* constant step d = s16 value added n times after out[at]: out[at + k] = out[at] + k d */
static inline void t40_wdrf_ramp(u8 *p, u32 at, u32 n, s16 d)
{
	u32 k;

	for (k = 1; k <= n; k++)
		t40_wdrf_w16(p, at + 2 * k, (u32)(t40_wdrf_s16(p, at + 2 * k - 2) + d));
}

/*
 * Tiziano_wdr_fusion_fpga (WDR parameter record).  In vendor order:
 *  - exposure dependent threshold pair (+0x30c0) -> +0x30ba / +0x30bc, limit pair (+0x30c6) -> +0x30c2 / +0x30c4;
 *  - exposure ratio long / short (8.8, clamped), two knot offsets -> +0x30dc / +0x30de;
 *  - 15 x 15 block statistics by the block sizes (+0x314a..), sorted, mean of the first n and of the top 10;
 *  - five weighted terms -> the maximum value (moved by at most 50 per frame) and its limit;
 *  - tone curve y knots +0x35b8 (moved by at most 1 every 21 frames), output mode switch;
 *  - fusion curve by the scaled limit between the exposure knots, luminance blend, 99 entry
 *    curve +0x2f46, 33 entry tone curve +0x300c, slopes, log2 widths, register mirror.
 */
/*
 * log-to-line table index (p[0x310c] & 0x7f) * 8: the vendor reads value_log2line past its 122 entries for values
 * above 15.  Up to 69 it reads the adjacent log tables, kept in the vendor .data order (vendor-equal); from 70 it
 * reads tisp_fops pointers and AE state.  BEYOND VENDOR (openimp #1561, user OK 2026-12-19): 70..127 take 15, the
 * last value inside the table.  All known T40 tuning bins hold 14.
 */
static inline u32 t40_wdrf_l2l_sel(u8 v)
{
	v &= 0x7f;
	return v > 69 ? 15 : v;
}

int64_t Tiziano_wdr_fusion_fpga(uintptr_t wdr_para)
{
	u8 *p = (u8 *)wdr_para;
	u32 frm = p[0], lexp = t40_wdrf_r32(p, 0xc), exp = t40_wdrf_r32(p, 0x10), g4 = t40_wdrf_r16(p, 0x3152);
	u32 maxv = t40_wdrf_r32(p, 0x24bc), nsort = t40_wdrf_r16(p, 0x3140) & 0xff;
	u32 gcol = t40_wdrf_r16(p, 0x314a), grow = t40_wdrf_r16(p, 0x314c), gcor = t40_wdrf_r16(p, 0x314e);
	u32 gin = t40_wdrf_r16(p, 0x3150), l50 = t40_wdrf_l2l_sel(t40_wdrf_r8(p, 0x310c)) << 9;
	u32 ratio, t, blk_ratio, blk_ratio16, avg, top, maxc, gdiv, gain, thr, lim, sc, u, v, i, mode, x;
	int off_a = 0, off_b, ws[5];
	u16 lut[160], fus[97], c[T40_WDRF_N], dc[5] = { 0 }, e8[5] = { 0 }, f4[5] = { 0 }, q[5] = { 0 };
	s16 sl[4];
	u16 *a8, *a4, *s, *s00, *tb, *t90, diff_fix_y[5], diff_thr_maxvalue;

	a8 = private_kmalloc(510, GFP_ATOMIC);
	a4 = private_kmalloc(510, GFP_ATOMIC);
	for (i = 0; i < 160; i++)	/* vendor .rodata+0x1730 */
		lut[i] = (u16)(i < 32 ? 64 * i + 63 : 16 * i + 1551);
	memcpy(fus, t40_wdrf_fus_def, sizeof(fus));
	memcpy(c, t40_wdrf_curve_def, sizeof(c));
	s = private_kmalloc(T40_WDRF_CSZ, GFP_ATOMIC);
	s00 = private_kmalloc(T40_WDRF_CSZ, GFP_ATOMIC);
	tb = private_kmalloc(T40_WDRF_CSZ, GFP_ATOMIC);
	t90 = private_kmalloc(T40_WDRF_CSZ, GFP_ATOMIC);
	memset(tb, 0, T40_WDRF_CSZ);
	memset(t90, 0, T40_WDRF_CSZ);
	memcpy(t90, c, T40_WDRF_CSZ);
	tisp_wdr_exptime_update(p + 0xc);
	memset(a8, 0, 510);
	memset(a4, 0, 450);
	memset(s, 0, T40_WDRF_CSZ);
	memset(s00, 0, T40_WDRF_CSZ);

	/* exposure dependent threshold pair */
	if (t40_wdrf_r16(p, 0x30c0) == 1) {
		u32 e0 = t40_wdrf_r32(p, 0x3154), e1 = t40_wdrf_r32(p, 0x3158), te[3];
		s16 b[3], c0[3], d0[3];

		for (i = 0; i < 3; i++) {
			if (exp < e0) {
				b[i] = (s16)t40_wdrf_r16(p, 0x315c + 2 * i);
				c0[i] = (s16)t40_wdrf_r16(p, 0x3162 + 2 * i);
				d0[i] = (s16)t40_wdrf_r16(p, 0x3168 + 2 * i);
			} else if (exp < e1) {
				b[i] = (s16)tisp_wdr_interplate(e0, e1, t40_wdrf_s16(p, 0x315c + 2 * i), t40_wdrf_s16(p, 0x316e + 2 * i), exp);
				c0[i] = (s16)tisp_wdr_interplate(e0, e1, t40_wdrf_s16(p, 0x3162 + 2 * i), t40_wdrf_s16(p, 0x3174 + 2 * i), exp);
				d0[i] = (s16)tisp_wdr_interplate(e0, e1, t40_wdrf_s16(p, 0x3168 + 2 * i), t40_wdrf_s16(p, 0x317a + 2 * i), exp);
			} else {
				b[i] = (s16)t40_wdrf_r16(p, 0x316e + 2 * i);
				c0[i] = (s16)t40_wdrf_r16(p, 0x3174 + 2 * i);
				d0[i] = (s16)t40_wdrf_r16(p, 0x317a + 2 * i);
			}
		}
		for (i = 0; i < 3; i++)
			te[i] = (u32)(int)b[i] * g4;
		if (te[0] < maxv) {
			t40_wdrf_w16(p, 0x30ba, (u16)c0[0]);
			v = (u16)d0[0];
		} else if (te[2] < maxv) {
			u32 a = !(maxv > te[1]), bb = a + 1, span = te[a] - te[bb], n = te[a] - maxv;

			t40_wdrf_w16(p, 0x30ba, ((u32)(c0[bb] - c0[a]) * n + (span >> 1)) / span + (u32)c0[a]);
			v = ((u32)(d0[bb] - d0[a]) * n + (span >> 1)) / span + (u32)d0[a];
		} else {
			t40_wdrf_w16(p, 0x30ba, (u16)c0[2]);
			v = (u16)d0[2];
		}
		t40_wdrf_w16(p, 0x30bc, v);
	}

	/* limit pair by the maximum and by the exposure, the larger of each */
	if (t40_wdrf_r16(p, 0x30c6) == 1) {
		u32 k[3], A, B, C, D;

		for (i = 0; i < 3; i++)
			k[i] = t40_wdrf_r16(p, 0x3180 + 2 * i) * g4;
		if (k[0] < maxv) {
			A = t40_wdrf_r16(p, 0x3186);
			B = t40_wdrf_r16(p, 0x318c);
		} else if (k[2] < maxv) {
			u32 a = !(maxv > k[1]), span = k[a] - k[a + 1], n = k[a] - maxv;

			A = (t40_wdrf_r16(p, 0x3186 + 2 * a) + ((t40_wdrf_r16(p, 0x3188 + 2 * a) - t40_wdrf_r16(p, 0x3186 + 2 * a)) * n +
							       (span >> 1)) / span) & 0xffff;
			B = (t40_wdrf_r16(p, 0x318c + 2 * a) + ((t40_wdrf_r16(p, 0x318e + 2 * a) - t40_wdrf_r16(p, 0x318c + 2 * a)) * n +
							       (span >> 1)) / span) & 0xffff;
		} else {
			A = t40_wdrf_r16(p, 0x318a);
			B = t40_wdrf_r16(p, 0x3190);
		}
		C = t40_wdrf_uknots(p, 0x3192, 0x319a, 4, exp);
		D = t40_wdrf_uknots(p, 0x3192, 0x31a2, 4, exp);
		t40_wdrf_w16(p, 0x30c2, C <= A ? A : C);
		t40_wdrf_w16(p, 0x30c4, D <= B ? B : D);
	}

	/* exposure ratio (8.8) and the two knot offsets */
	ratio = (exp * 256 + (lexp >> 1)) / lexp;
	t = t40_wdrf_r16(p, 0x30ee) << 8;
	t = ((ratio & 0xffff) <= t ? ratio : t) & 0xffff;
	if (t40_wdrf_r16(p, 0x31b4) == 1) {
		off_a = t40_wdrf_sknots(p, 0x31aa, 0x31b6, 5, t);
		if (t40_wdrf_r16(p, 0x31d6) == 1) {
			u32 l;

			t40_wdrf_lum(p, lut);
			if (off_a < (int)t40_wdrf_r16(p, 0x31e6))
				t40_wdrf_w16(p, 0x31e6, (u32)off_a);
			l = t40_wdrf_r16(p, 0x32de);
			if (l < t40_wdrf_r16(p, 0x31d8))
				off_a = (s16)-t40_wdrf_r16(p, 0x31e2);
			else if (l < t40_wdrf_r16(p, 0x31da))
				off_a = (s16)-tisp_wdr_interplate(t40_wdrf_r16(p, 0x31d8), t40_wdrf_r16(p, 0x31da),
								  t40_wdrf_r16(p, 0x31e2), t40_wdrf_r16(p, 0x31e4), l);
			else if (l < t40_wdrf_r16(p, 0x31dc))
				off_a = (s16)tisp_wdr_interplate(t40_wdrf_r16(p, 0x31da), t40_wdrf_r16(p, 0x31dc),
								 (u32)(int)(s16)(0U - t40_wdrf_r16(p, 0x31e4)), t40_wdrf_r16(p, 0x31e6), l);
			else if (l < t40_wdrf_r16(p, 0x31de))
				off_a = (s16)tisp_wdr_interplate(t40_wdrf_r16(p, 0x31dc), t40_wdrf_r16(p, 0x31de),
								 t40_wdrf_r16(p, 0x31e6), t40_wdrf_r16(p, 0x31e8), l);
			else
				off_a = t40_wdrf_s16(p, 0x31e8);
		}
	}
	off_b = t40_wdrf_r16(p, 0x31ca) == 1 ? t40_wdrf_sknots(p, 0x31c0, 0x31cc, 5, t) : off_a;
	t40_wdrf_w16(p, 0x30de, t - (u32)off_b);
	t40_wdrf_w16(p, 0x30dc, t - (u32)off_a);
	gain = 0xfff;
	if (t40_wdrf_r16(p, 0x30ec) == 1)
		gain = ((t40_wdrf_r32(p, 0x24a8) + t40_wdrf_r32(p, 0x24ac) + t40_wdrf_r32(p, 0x24b0) +
			 t40_wdrf_r32(p, 0x24b4)) & 0x3ffff) >> 2;

	/* 15 x 15 block statistics: inner blocks / last row / last column / corner by their sizes */
	for (i = 0; i < 225; i++) {
		u32 row = i / 15, col = i % 15, g = row == 14 ? (col == 14 ? gcor : grow) : col == 14 ? gcol : gin;

		a8[i] = (u16)((int)(t40_wdrf_r32(p, 0x24c0 + 4 * i) * 16 + (g >> 1)) / (int)g);
		a4[i] = (u16)((int)(t40_wdrf_r32(p, 0x2844 + 4 * i) * 16 + (g >> 1)) / (int)g);
	}
	tisp_wdr_paixu((int16_t *)a8, nsort, 1);
	tisp_wdr_paixu_part_0((int16_t *)a4, 10);
	for (i = 0, avg = 0, top = 0; i < nsort; i++) {
		avg += a8[i];
		top += a4[i];
	}
	avg = (((nsort >> 1) + avg) / nsort + 1) & 0xffff;
	top = ((top + 5) / 10) & 0xffff;
	blk_ratio = (u32)(((int)(t * top) / (int)avg) >> 8);	/* exposure ratio scaled by top 10 mean / sorted mean */
	if (t40_wdrf_r16(p, 0x35c4) == 1)
		t40_wdrf_w16(p, 0x35ce, t40_wdrf_iknots(p, 0x35c6, 0x35d0, 4, blk_ratio));
	maxc = maxv > 0xffff ? 0xffff : maxv;
	blk_ratio16 = blk_ratio < 0x10000 ? blk_ratio : 0xffff;
	t40_wdrf_w16(p, 0x35d8, top);
	t40_wdrf_w16(p, 0x35da, avg);
	t40_wdrf_w16(p, 0x35de, blk_ratio16);
	gdiv = (maxc / g4) & 0xffff;
	t40_wdrf_w16(p, 0x35dc, gdiv);

	/* five weighted terms of the maximum value */
	{
		u32 w1, w2, w3, w4, w5, e0, e1;

		w1 = t40_wdrf_r16(p, 0x3292) == 1 ? t40_wdrf_iknots(p, 0x3294, 0x32a8, 9, blk_ratio16) : t40_wdrf_r16(p, 0x32a6);
		if (t40_wdrf_r16(p, 0x31ea) == 1) {
			if (t40_wdrf_r16(p, 0x31d6) == 0)
				t40_wdrf_lum(p, lut);
			w2 = t40_wdrf_knots(p, 0x31ec, 0x3204, 11, t40_wdrf_r16(p, 0x32de));
		} else {
			w2 = t40_wdrf_r16(p, 0x3202);
		}
		w3 = t40_wdrf_r16(p, 0x321a) == 1 ? t40_wdrf_knots(p, 0x321c, 0x3234, 11, top) : t40_wdrf_r16(p, 0x3232);
		w4 = t40_wdrf_r16(p, 0x324a) == 1 ? t40_wdrf_knots(p, 0x324c, 0x3264, 11, avg) : t40_wdrf_r16(p, 0x3262);
		if (t40_wdrf_r16(p, 0x327a) == 1) {
			u32 kn[5];

			for (i = 0; i < 5; i++)
				kn[i] = t40_wdrf_r16(p, 0x327c + 2 * i) * g4;
			if (kn[0] < maxc) {
				w5 = t40_wdrf_r16(p, 0x3288);
			} else if (kn[4] < maxc) {
				for (i = 1, w5 = 0; i < 5; i++)
					if (kn[i] < maxc) {
						u32 y = t40_wdrf_r16(p, 0x3288 + 2 * i);

						w5 = (y + ((t40_wdrf_r16(p, 0x3286 + 2 * i) - y) * (maxc - kn[i])) /
							  (kn[i - 1] - kn[i])) & 0xffff;
						break;
					}
			} else {
				w5 = t40_wdrf_r16(p, 0x3290);
			}
		} else {
			w5 = t40_wdrf_r16(p, 0x3286);
		}
		e0 = t40_wdrf_r32(p, 0x32d0);
		e1 = t40_wdrf_r32(p, 0x32d4);
		for (i = 0; i < 5; i++)
			ws[i] = exp < e0 ? t40_wdrf_s16(p, 0x32ba + 2 * i) : exp < e1 ?
				tisp_wdr_interplate(e0, e1, t40_wdrf_s16(p, 0x32ba + 2 * i), t40_wdrf_s16(p, 0x32c4 + 2 * i), exp) :
				t40_wdrf_s16(p, 0x32c4 + 2 * i);
		thr = (w1 * (u32)ws[4] + 8 + w2 * (u32)ws[0] + w3 * (u32)ws[1] + w4 * (u32)ws[2] + w5 * (u32)ws[3]) >> 4;
	}
	if (frm) {
		u32 prev = thr_maxvalue_tmp;

		if (prev < thr) {
			diff_thr_maxvalue = (u16)(thr - prev);
			if (diff_thr_maxvalue > 50)
				diff_thr_maxvalue = 50;
			thr = diff_thr_maxvalue + prev;
		} else {
			diff_thr_maxvalue = (u16)(prev - thr);
			if (diff_thr_maxvalue > 50)
				diff_thr_maxvalue = 50;
			thr = prev - diff_thr_maxvalue;
		}
	}
	thr_maxvalue_tmp = (u16)thr;
	lim = 0xfff;
	if (t40_wdrf_r16(p, 0x30ba) < 0x1000) {
		lim = (u32)((int)(t40_wdrf_r16(p, 0x30dc) * gain + 0x80) >> 8);
		if (thr < lim)
			lim = thr;
	} else {
		gain = 0xfff;
	}

	/* tone curve y knots +0x35b8 */
	if (t40_wdrf_r16(p, 0x35b6) == 1) {
		t40_wdrf_w16(p, 0x3604, gdiv);
		t40_wdrf_w16(p, 0x3600, top);
		t40_wdrf_w16(p, 0x3602, blk_ratio16);
		t40_wdrf_set5(p, 0x35e0, 0x35ec, dc, top);
		t40_wdrf_set5(p, 0x35e4, 0x3614, e8, blk_ratio16);
		t40_wdrf_set5(p, 0x35e8, 0x363c, f4, t40_wdrf_r16(p, 0x3604));
		for (i = 0; i < 5; i++)
			t40_wdrf_w16(p, 0x35b8 + 2 * i, (e8[i] * t40_wdrf_r16(p, 0x3608) + dc[i] * t40_wdrf_r16(p, 0x3606) +
							 f4[i] * t40_wdrf_r16(p, 0x360a)) >> 4);
		if (!frm) {
			for (i = 0; i < 5; i++)
				fix_y_tmp[i] = (u16)t40_wdrf_r16(p, 0x35b8 + 2 * i);
		} else {
			if (frameSum_fix_y == 0)
				for (i = 0; i < 5; i++) {
					u16 f = fix_y_tmp[i], y = (u16)t40_wdrf_r16(p, 0x35b8 + 2 * i), st;

					/* at most 1 per update */
					if (f < y) {
						diff_fix_y[i] = 1;
						st = 1;
					} else {
						diff_fix_y[i] = (u16)(f - y) < 2 ? (u16)(f - y) : 1;
						st = (u16)-diff_fix_y[i];
					}
					fix_y_tmp[i] = (u16)(f + st);
				}
			for (i = 0; i < 5; i++)
				t40_wdrf_w16(p, 0x35b8 + 2 * i, fix_y_tmp[i]);
			frameSum_fix_y++;
			if (frameSum_fix_y > 20)
				frameSum_fix_y = 0;
		}
	}

	/* output mode switch on exposure change */
	if (t40_wdrf_r8(p, 0x367c) == 1) {
		mode = t40_wdrf_r32(p, 0x3684);
		if (mode == 0) {
			u32 ev = t40_wdrf_r32(p, 0x10);

			if (t40_wdrf_r32(p, 0x368c) < ev_change_switch || frameSum == 0) {
				u32 e0 = t40_wdrf_r32(p, 0x3674), e1 = t40_wdrf_r32(p, 0x3678);
				static const u16 y5[5] = { 0, 50, 100, 150, 200 };

				if (exp < e1) {
					u32 a = t40_wdrf_r16(p, 0x30ba), b = t40_wdrf_r16(p, 0x30bc);

					if (e0 < exp) {
						for (i = 0; i < 5; i++)
							t40_wdrf_w16(p, 0x35b8 + 2 * i, (u32)tisp_wdr_interplate(e0, e1, y5[i], 0, exp));
						v = (u32)tisp_wdr_interplate(e0, e1, 0, 0x100, exp);
						for (i = 0; i < 5; i++)
							t40_wdrf_w16(p, 0x311a + 2 * i, v);
						wdr_fus_par01_tmp[0] = (u32)tisp_wdr_interplate(e0, e1, a, 0xffd, exp);
						wdr_fus_par01_tmp[1] = (u32)tisp_wdr_interplate(e0, e1, b, 0xfff, exp);
						maxvalue_16bit_tmp = (u16)tisp_wdr_interplate(e0, e1, lim, 0xfff, exp);
					} else {
						for (i = 0; i < 5; i++) {
							t40_wdrf_w16(p, 0x35b8 + 2 * i, y5[i]);
							t40_wdrf_w16(p, 0x311a + 2 * i, 0);
						}
						maxvalue_16bit_tmp = (u16)lim;
						wdr_fus_par01_tmp[0] = a;
						wdr_fus_par01_tmp[1] = b;
					}
				} else {
					for (i = 0; i < 5; i++) {
						t40_wdrf_w16(p, 0x311a + 2 * i, 0x100);
						t40_wdrf_w16(p, 0x35b8 + 2 * i, 0);
					}
					wdr_fus_par01_tmp[0] = 0xffd;
					wdr_fus_par01_tmp[1] = 0xfff;
					maxvalue_16bit_tmp = 0xfff;
				}
				ev_last_switch = (u16)ev;
			}
			ev_change_switch = ev < ev_last_switch ? (u16)(ev_last_switch - ev) : (u16)(ev - ev_last_switch);
			lim = maxvalue_16bit_tmp;
			frameSum++;
			if (t40_wdrf_r32(p, 0x3688) < frameSum)
				frameSum = 0;
			t40_wdrf_w16(p, 0x30ba, wdr_fus_par01_tmp[0]);
			t40_wdrf_w16(p, 0x30bc, wdr_fus_par01_tmp[1]);
		} else if (mode == 1) {
			u32 ev = t40_wdrf_r32(p, 0x10);

			if (t40_wdrf_r32(p, 0x368c) < ev_change_switch || frameSum == 0) {
				t40_wdrf_w8(p, 0x3142, t40_wdrf_r32(p, 0x3678) <= exp ? 1 : 3);
				ev_last_switch = (u16)ev;
			}
			ev_change_switch = ev < ev_last_switch ? (u16)(ev_last_switch - ev) : (u16)(ev - ev_last_switch);
			frameSum++;
			if (t40_wdrf_r32(p, 0x3688) < frameSum)
				frameSum = 0;
		}
	}

	/* limit outputs, scale */
	sc = lim > 0xfff ? ((lim * 32 + (gain >> 1)) / gain) & 0xffff : 0x20;
	t40_wdrf_w16(p, 0x30e6, lim);
	t40_wdrf_w16(p, 0x30e8, gain);
	t40_wdrf_w16(p, 0x30ea, thr);
	v = t40_wdrf_uknots(p, 0x359c, 0x35a4, 4, lim);
	u = (sc - v) & 0xffff;
	t40_wdrf_w16(p, 0x3118, sc - v);
	t40_wdrf_w16(p, 0x30e4, (u * 256 + (sc >> 1)) / sc);

	/* fusion curve by u between the exposure knots: low set +0x3308, high set +0x3452 */
	memcpy(p + 0x2e84, fus, sizeof(fus));
	{
		u32 e0 = t40_wdrf_r32(p, 0x32f4), e1 = t40_wdrf_r32(p, 0x32f8);

		if (e0 < exp && !(e1 < exp)) {
			if (t40_wdrf_r16(p, 0x32fc) < u) {
				int span = (int)(e1 - e0);

				memcpy(s, c, T40_WDRF_CSZ);
				memcpy(s00, c, T40_WDRF_CSZ);
				t40_wdrf_curve(p, s, 0x3308, u);
				t40_wdrf_curve(p, s00, 0x3452, u);
				for (i = 0; i < T40_WDRF_N; i++)
					c[i] = (u16)((int)((u32)((s16)s00[i] - (s16)s[i]) * ((exp - e0) & 0xffff) +
							   (u32)(span >> 1)) / span + (s16)s[i]);
			}
		} else {
			t40_wdrf_curve(p, c, e0 < exp ? 0x3452 : 0x3308, u);
		}
	}

	/* luminance blend of the fusion curve */
	if (t40_wdrf_r16(p, 0x32ea) == 1) {
		if (t40_wdrf_r16(p, 0x31d6) == 0 && t40_wdrf_r16(p, 0x31ea) == 0)
			t40_wdrf_lum(p, lut);
		if (t40_wdrf_r16(p, 0x32d8) > 0xf3c)
			t40_wdrf_w16(p, 0x32dc, (u32)((int)(t40_wdrf_r16(p, 0x32dc) + t40_wdrf_r16(p, 0x32da)) >> 1));
		if (t40_wdrf_r16(p, 0x32dc) <= t40_wdrf_r16(p, 0x32ee)) {
			for (i = 0; i < T40_WDRF_N; i++) {
				u16 w = (u16)((int)(t90[i] * u + 0x10) >> 5);

				tb[i] = w > 0xfff ? 0xfff : w;
			}
			if (t40_wdrf_r16(p, 0x32ec) < t40_wdrf_r16(p, 0x32dc)) {
				u32 k = (u32)tisp_wdr_interplate(t40_wdrf_r16(p, 0x32ec), t40_wdrf_r16(p, 0x32ee),
								 t40_wdrf_r16(p, 0x32f0), t40_wdrf_r16(p, 0x32f2),
								 t40_wdrf_r16(p, 0x32dc)) & 0xffff;

				for (i = 0; i < T40_WDRF_N; i++) {
					u16 w = (u16)((int)(tb[i] * k + (0x80 - k) * (u32)(int)(s16)c[i]) >> 7);

					tb[i] = w > 0xfff ? 0xfff : w;
				}
			}
			memcpy(c, tb, T40_WDRF_CSZ);
		}
	}

	/* 99 entry curve +0x2f46: c[0..10], then constant steps from c[10..32] */
	for (i = 0; i < 11; i++)
		t40_wdrf_w16(p, 0x2f46 + 2 * i, c[i]);
	t40_wdrf_ramp(p, 0x2f5a, 8, t40_wdrf_step(c[10], c[11], 2, 0x1ffff, 1));
	for (i = 0; i < 8; i++)
		t40_wdrf_ramp(p, 0x2f6a + 8 * i, 4, t40_wdrf_step(c[14 + i], c[15 + i], 3, 0x3ffff, 2));
	t40_wdrf_ramp(p, 0x2faa, 8, t40_wdrf_step(c[22], c[23], 5, 0x7ffff, 3));
	t40_wdrf_ramp(p, 0x2fba, 8, t40_wdrf_step(c[23], c[24], 5, 0x7ffff, 3));
	for (i = 0; i < 8; i++)
		t40_wdrf_ramp(p, 0x2fca + 8 * i, 4, t40_wdrf_step(c[24 + i], c[25 + i], 3, 0x3ffff, 2));
	for (i = 0; i < 99; i++)
		if (t40_wdrf_r16(p, 0x2f46 + 2 * i) > 0xfff)
			t40_wdrf_w16(p, 0x2f46 + 2 * i, 0xfff);

	/* 33 entry tone curve +0x300c from the 5 fix_y knots (x +0x35ac.. in 1/128) */
	for (i = 0; i < 4; i++) {
		u32 a = t40_wdrf_r16(p, 0x35ae + 2 * i);

		q[i + 1] = (u16)((int)(a + 0x40) >> 7);
		if (a == t40_wdrf_r16(p, 0x35ac + 2 * i)) {
			sl[i] = 0;
		} else {
			int dq = (int)q[i + 1] - (int)q[i];

			sl[i] = (s16)((int)((t40_wdrf_r16(p, 0x35ba + 2 * i) - t40_wdrf_r16(p, 0x35b8 + 2 * i)) * 16 +
					    (u32)(dq / 2)) / dq);
		}
	}
	t40_wdrf_w16(p, 0x300c, t40_wdrf_r16(p, 0x35b8));
	for (i = 1; i < 33; i++)
		t40_wdrf_w16(p, 0x300c + 2 * i, t40_wdrf_r16(p, 0x300a + 2 * i) +
			     (!(q[0] < i) ? 0 : !(q[1] < i) ? sl[0] : !(q[2] < i) ? sl[1] : !(q[3] < i) ? sl[2] : sl[3]));
	for (i = 1; i < 33; i++)
		t40_wdrf_w16(p, 0x300c + 2 * i, t40_wdrf_r16(p, 0x300c + 2 * i) >> 4);

	/* slopes and widths */
	{
		int d;
		u32 l16 = t40_wdrf_r16(p, 0x30e6), l1, dw;

		d = (int)t40_wdrf_r16(p, 0x30e2) - (int)t40_wdrf_r16(p, 0x30e0);
		if (d < 0)
			d = 1;
		t40_wdrf_w32(p, 0x2e48, (u32)((int)((t40_wdrf_r16(p, 0x30de) - t40_wdrf_r16(p, 0x30dc)) * 0x400 + (u32)(d >> 1)) / d));
		d = (int)t40_wdrf_r16(p, 0x30bc) - (int)t40_wdrf_r16(p, 0x30ba);
		if (d < 1)
			d = 1;
		l1 = l16 ? l16 : 1;
		t40_wdrf_w32(p, 0x2e4c, (u32)((int)(t40_wdrf_r16(p, 0x30be) * 0x1000 + (u32)(d >> 1)) / d));
		t40_wdrf_w32(p, 0x2e50, (u32)(((int)l1 >> 1) + 0x4000000) / l1);
		d = (int)t40_wdrf_r16(p, 0x30f2) - (int)t40_wdrf_r16(p, 0x30f0);
		if (d < 1)
			d = 1;
		t40_wdrf_w32(p, 0x2e54, (u32)((int)((t40_wdrf_r16(p, 0x30f8) - t40_wdrf_r16(p, 0x30f6)) * 0x4000 + (u32)(d >> 1)) / d));
		d = (int)t40_wdrf_r16(p, 0x30f4) - (int)t40_wdrf_r16(p, 0x30f2);
		if (d < 1)
			d = 1;
		t40_wdrf_w32(p, 0x2e58, (u32)((int)((t40_wdrf_r16(p, 0x30fa) - t40_wdrf_r16(p, 0x30f8)) * 0x4000 + (u32)(d >> 1)) / d));
		d = (int)t40_wdrf_r16(p, 0x3100) - (int)t40_wdrf_r16(p, 0x30fe);
		if (d < 1)
			d = 1;
		dw = (u32)d;
		d = (int)t40_wdrf_r16(p, 0x3102) - (int)t40_wdrf_r16(p, 0x3100);
		if (d < 1)
			d = 1;
		t40_wdrf_w32(p, 0x2e5c, (u32)((((int)dw >> 1) + 0x80000) / (int)dw));
		t40_wdrf_w32(p, 0x2e60, (u32)(((d >> 1) + 0x80000) / d));
		t40_wdrf_w32(p, 0x2e64, (u32)((int)((t40_wdrf_r16(p, 0x3106) - t40_wdrf_r16(p, 0x3104)) * 0x4000 + (u32)((int)dw >> 1)) /
					      (int)dw));
		t40_wdrf_w32(p, 0x2e68, (u32)((int)((t40_wdrf_r16(p, 0x3108) - t40_wdrf_r16(p, 0x3106)) * 0x4000 + (u32)(d >> 1)) / d));
		d = (int)t40_wdrf_r16(p, 0x30c4) - (int)t40_wdrf_r16(p, 0x30c2);
		if (d < 1)
			d = 1;
		t40_wdrf_w32(p, 0x2e6c, (u32)(((d >> 1) + 0x1000000) / d));
		mode = t40_wdrf_r8(p, 0x3142);
		x = mode == 3 ? t40_wdrf_r16(p, 0x30e8) : l16;
	}

	/* line-to-log and log-to-line reciprocals */
	{
		const u16 *lab = (const u16 *)label_line2log, *val = (const u16 *)value_line2log;
		const u16 *l2l = (const u16 *)value_log2line;
		u32 idx = 0, r, k = l50 >> 6;

		if (x >= 2)
			idx = x < 0x100 ? x >> 4 : x < 0x200 ? (x >> 5) + 8 : (s16)x < 0 ? (x >> 9) + 0x56 : (x >> 8) + 0x16;
		r = (u32)tisp_wdr_interplate(lab[idx], lab[idx + 1], val[idx], val[idx + 1], x) & 0xffff;
		if (r == 0)
			t40_wdrf_w32(p, 0x2e70, (u32)(0x40000000 / 1));
		else
			t40_wdrf_w32(p, 0x2e70, (u32)(((int)r >> 1) + 0x40000000) / r);
		r = (u32)tisp_wdr_interplate(k * 64, k * 64 + 64, l2l[k], l2l[k + 1], l50) & 0xffff;
		t40_wdrf_w32(p, 0x2e74, r ? (u32)(((int)r >> 1) + 0x1000000) / r : 0x1000000);
	}
	t40_wdrf_w32(p, 0x2e80, mode);
	t40_wdrf_w32(p, 0x2e78, t40_wdrf_r16(p, 0x3138));
	t40_wdrf_w32(p, 0x2e7c, t40_wdrf_r16(p, 0x313a));

	/* register mirror */
	for (i = 0; i < 5; i++)
		t40_wdrf_w16(p, 0x3092 + 2 * i, t40_wdrf_r16(p, 0x311a + 2 * i));
	t40_wdrf_w16(p, 0x312a, (u32)tisp_wdr_log2(t40_wdrf_r16(p, 0x3128) - t40_wdrf_r16(p, 0x3126)));
	t40_wdrf_w16(p, 0x3134, (u32)tisp_wdr_log2(t40_wdrf_r16(p, 0x3132) - t40_wdrf_r16(p, 0x3130)));
	for (i = 0; i < 9; i++)
		t40_wdrf_w16(p, 0x30a0 + 2 * i, t40_wdrf_r16(p, 0x3126 + 2 * i));
	{
		static const u16 mir[][2] = {
			{ 0x309c, 0x30be }, { 0x309e, 0x30e4 }, { 0x30b2, 0x30e0 }, { 0x30b4, 0x30e2 }, { 0x30b6, 0x313c },
			{ 0x30b8, 0x313e }, { 0x3070, 0x30f0 }, { 0x3072, 0x30f2 }, { 0x3074, 0x30f6 }, { 0x3076, 0x30f8 },
			{ 0x3078, 0x30fe }, { 0x307a, 0x3100 }, { 0x307c, 0x3102 }, { 0x307e, 0x3104 }, { 0x3080, 0x3106 },
			{ 0x3082, 0x3108 },
		};
		u32 A, B, C, D, width_ab, width_cd;	/* log2 widths of the A - B and C - D knot spans */

		for (i = 0; i < ARRAY_SIZE(mir); i++)
			t40_wdrf_w16(p, mir[i][0], t40_wdrf_r16(p, mir[i][1]));
		t40_wdrf_w16(p, 0x3084, t40_wdrf_r8(p, 0x310c));
		t40_wdrf_w16(p, 0x308e, t40_wdrf_r16(p, 0x3114));
		t40_wdrf_w16(p, 0x3086, t40_wdrf_r8(p, 0x310d));
		t40_wdrf_w16(p, 0x3088, t40_wdrf_r8(p, 0x310e));
		t40_wdrf_w16(p, 0x308a, t40_wdrf_r8(p, 0x310f));
		t40_wdrf_w16(p, 0x308c, t40_wdrf_r16(p, 0x3112));
		v = (u32)tisp_wdr_log2(t40_wdrf_r16(p, 0x3114) - t40_wdrf_r16(p, 0x3112));
		t40_wdrf_w16(p, 0x3116, v);
		t40_wdrf_w16(p, 0x3090, v);
		A = t40_wdrf_r16(p, 0x30ca);
		B = t40_wdrf_r16(p, 0x30c8);
		t40_wdrf_w16(p, 0x304e, t40_wdrf_r16(p, 0x30ba));
		t40_wdrf_w16(p, 0x3050, t40_wdrf_r16(p, 0x30bc));
		width_ab = (u32)tisp_wdr_log2(A - B);
		C = t40_wdrf_r16(p, 0x30d6);
		D = t40_wdrf_r16(p, 0x30d4);
		t40_wdrf_w16(p, 0x30d0, width_ab);
		width_cd = (u32)tisp_wdr_log2(C - D);
		t40_wdrf_w16(p, 0x30d8, width_cd);
		t40_wdrf_w16(p, 0x3052, t40_wdrf_r16(p, 0x30c2));
		t40_wdrf_w16(p, 0x3056, B);
		t40_wdrf_w16(p, 0x3058, A);
		t40_wdrf_w16(p, 0x3054, t40_wdrf_r16(p, 0x30c4));
		t40_wdrf_w16(p, 0x305e, D);
		t40_wdrf_w16(p, 0x3060, C);
		t40_wdrf_w16(p, 0x305a, t40_wdrf_r16(p, 0x30cc));
		t40_wdrf_w16(p, 0x305c, t40_wdrf_r16(p, 0x30ce));
		t40_wdrf_w16(p, 0x3062, t40_wdrf_r16(p, 0x30dc));
		t40_wdrf_w16(p, 0x3064, t40_wdrf_r16(p, 0x30dc));
		t40_wdrf_w16(p, 0x3066, t40_wdrf_r16(p, 0x30de));
		t40_wdrf_w16(p, 0x306c, width_ab);
		t40_wdrf_w16(p, 0x306e, width_cd);
		t40_wdrf_w16(p, 0x3068, t40_wdrf_r16(p, 0x30e6));
		t40_wdrf_w16(p, 0x306a, t40_wdrf_r16(p, 0x30e8));
	}
	private_kfree(a8);
	private_kfree(a4);
	private_kfree(s);
	private_kfree(s00);
	private_kfree(tb);
	private_kfree(t90);
	return 0;
}

#endif
