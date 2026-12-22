/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T41 Tiziano_wdr_fusion_fpga (openimp #1407): per frame WDR fusion parameters,
 * readable C of the vendor function (tx-isp-t41.ko a7149dfe 0x37c20, 0x2254 bytes;
 * same body in 4bf4e6fb).  Included once by tx_isp_t41_recovered.c (uses its
 * statics wdr_info, FrameSize, WDRMODE, wdr_frm_num).
 * Also tisp_wdr_interplate and tisp_wdr_get_lum_s (its helpers, vendor 0x370bc / 0x37990).
 * Oracle-proven, not bit-exact: tools/ko_emu/oracle_t41_wdr_fusion_1407.py (Unicorn, vendor ko),
 * tests/t41_wdr_fusion_1407 (host, frozen vendor results).
 *
 * Record wdr_info[ch] (tisp_wdr_init): +0x0c par (tparams + 0x1d0c, 0x72c bytes,
 * the tuning bin WDR block), +0x10 ext (0x70 bytes, ext[0] short / ext[1] long
 * exposure), +0x14 hw (0x40c byte hardware image: fusion curve +0x370, tone curve
 * +0x3a2), +0x18 work (0x27d8 byte statistics area).  The layout matches T32
 * (driver/t32/tx_isp_t32_wdrfpga.h) with the par offsets 4 lower, except the
 * TMO hook arguments.
 *
 * Vendor quirks kept: the knot interpolations divide without zero checks (the
 * kernel is built with -mno-check-zero-division like the vendor ko, no trap);
 * off_a uses 16 bit negations; the long-exposure mode switch reads WDRMODE as a byte.
 * Differences (documented in driver/t41/README.md): the two statistics buffers are
 * allocated and cleared with 510 bytes (vendor: kmalloc 450, memset 510 on the first,
 * 450 on the second, so sort lengths 226..255 sum stale slab bytes there: here zeros,
 * as T32 #279); a failed kmalloc returns before any write (vendor: NULL dereference).
 */
#ifndef TX_ISP_T41_WDR_FUSION_H
#define TX_ISP_T41_WDR_FUSION_H

/* OEM tisp_wdr_interplate (a7149dfe 0x370bc, openimp #1407): y at x on the line (x0,y0)-(x1,y1), signed,
 * rounded: ((y1 - y0)(x - x0) + (x1 - x0) / 2) / (x1 - x0) + y0 (sra, div; no zero check like the vendor, the
 * module is built with -mno-check-zero-division).  (The old body returned 0.) */
int32_t tisp_wdr_interplate(uint32_t x0, uint32_t x1, uint32_t y0, uint32_t y1,
							uint32_t x)
{
	int span = (int)(x1 - x0);

	return (int)((y1 - y0) * (x - x0) + (uint32_t)(span >> 1)) / span + (int)y0;
}

/*
 * OEM tisp_wdr_get_lum_s (a7149dfe 0x37990, openimp #1407): luminance levels of the 160 bin histogram h.
 * From the top bin down, the 16 bit running sum reaches thr[0] at bin i (lum[0] = lut[i]), then from
 * i - 1 down thr[1] (lum[1]), then thr[2] (lum[2]); a level not reached keeps its old value and ends
 * the search.  lum[3] = (w[0] lum[0] + w[1] lum[1] + w[2] lum[2] + 5) / 10.  (The old lifted body
 * dereferenced stale registers.)
 */
int64_t tisp_wdr_get_lum_s(uintptr_t a0, uintptr_t a1, uintptr_t a2, uintptr_t a3, uintptr_t arg4)
{
	const uint32_t *h = (const uint32_t *)a0;
	const uint16_t *thr = (const uint16_t *)a1, *lut = (const uint16_t *)arg4;
	uint16_t *lum = (uint16_t *)a2;
	const uint8_t *w = (const uint8_t *)a3;
	uint32_t sum = 0, k;
	int i = 160, q;

	for (k = 0; k < 3; k++) {
		for (i--; i >= 0; i--) {
			sum = (sum + h[i]) & 0xffff;
			if (sum >= thr[k]) {
				lum[k] = lut[i];
				break;
			}
		}
		if (i < 0)
			break;
	}
	q = (int)((uint32_t)w[1] * lum[1] + (uint32_t)w[0] * lum[0] + (uint32_t)w[2] * lum[2] + 5) / 10;
	lum[3] = (uint16_t)q;
	return (uint32_t)q;
}

#define T41_WDRF_BUF_SZ		510	/* statistics buffers: 255 u16 (sort length up to 255) */
#define T41_WDRF_CURVE_SZ	50	/* 25 u16 fusion curve */
/* hardware image (wdr_info[ch] + 0x14) */
#define T41_WDRF_HW_FUSION	0x370	/* 25 u16 fusion curve */
#define T41_WDRF_HW_TONE	0x3a2	/* 33 u16 tone curve */
/* tuning block (wdr_info[ch] + 0x0c), byte members read as flags */
#define T41_WDRF_P_MODE_SW	0x64	/* 1: output mode switch on exposure change */
#define T41_WDRF_P_OUT_MODE	0x112	/* output mode, first TMO hook argument */
#define T41_WDRF_P_TMO_ARG	0x644	/* four u16 TMO hook arguments (low bytes used) */
#define T41_WDRF_P_THR_EN	0x725	/* 1: exposure dependent threshold pair */
#define T41_WDRF_Q7_HALF	0x40	/* rounding of the x knots (1/128 units) */

/* fusion state kept across frames (vendor .bss a7149dfe: thr_maxvalue_tmp 0x3f64, fix_y_tmp 0x3f58,
 * ev_last_switch 0x3f72, frameSum 0x3f74).  The vendor's diff_thr_maxvalue (0x3f62) and diff_fix_y
 * (0x3f4c) are written before every read in this function only: locals here. */
static u16 thr_maxvalue_tmp, ev_last_switch, fix_y_tmp[5];
static u8 frameSum;

/* vendor .rodata+7776: default fusion curve */
static const u16 t41_wdrf_defc[25] = {
	0, 0xff, 0x1ff, 0x3ff, 0x7ff, 0xbff, 0xfff, 0xfff, 0xfff, 0xfff, 0xfff, 0xfff, 0xfff,
	0xfff, 0xfff, 0xfff, 0xfff, 0xfff, 0xfff, 0xfff, 0xfff, 0xfff, 0xfff, 0xfff, 0xfff,
};

static inline u32 t41_wdrf_r16(const u8 *p, u32 off)
{
	return *(const u16 *)(p + off);
}

static inline int t41_wdrf_s16(const u8 *p, u32 off)
{
	return *(const s16 *)(p + off);
}

static inline u32 t41_wdrf_r32(const u8 *p, u32 off)
{
	return *(const u32 *)(p + off);
}

static inline void t41_wdrf_w16(u8 *p, u32 off, u32 v)
{
	*(u16 *)(p + off) = (u16)v;
}

/* knot table x[n] at xo, y[n] at yo: y0 below x0, y[n-1] from x[n-1] on, else the vendor's
 * inline rounding y0 + (span / 2 + (y1 - y0)(v - x0)) / span (signed division) */
static inline u32 t41_wdrf_knots(const u8 *par, u32 xo, u32 yo, u32 n, u32 v)
{
	u32 i;

	if (v < t41_wdrf_r16(par, xo))
		return t41_wdrf_r16(par, yo);
	if (!(v < t41_wdrf_r16(par, xo + 2 * (n - 1))))
		return t41_wdrf_r16(par, yo + 2 * (n - 1));
	for (i = 1; i < n; i++)
		if (v < t41_wdrf_r16(par, xo + 2 * i)) {
			u32 x0 = t41_wdrf_r16(par, xo + 2 * i - 2), y0 = t41_wdrf_r16(par, yo + 2 * i - 2);
			int span = (int)(t41_wdrf_r16(par, xo + 2 * i) - x0);

			return y0 + (u32)((int)((u32)(span / 2) + (t41_wdrf_r16(par, yo + 2 * i) - y0) * (v - x0)) / span);
		}
	return 0;
}

/* knot table through tisp_wdr_interplate, 16 bit result */
static inline u32 t41_wdrf_iknots(const u8 *par, u32 xo, u32 yo, u32 n, u32 v)
{
	u32 i;

	if (v < t41_wdrf_r16(par, xo))
		return t41_wdrf_r16(par, yo);
	if (!(v < t41_wdrf_r16(par, xo + 2 * (n - 1))))
		return t41_wdrf_r16(par, yo + 2 * (n - 1));
	for (i = 1; i < n; i++)
		if (v < t41_wdrf_r16(par, xo + 2 * i))
			return (u32)tisp_wdr_interplate(t41_wdrf_r16(par, xo + 2 * i - 2), t41_wdrf_r16(par, xo + 2 * i),
							t41_wdrf_r16(par, yo + 2 * i - 2), t41_wdrf_r16(par, yo + 2 * i), v) & 0xffff;
	return 0;
}

/* 5 values at v: set lo (5 u16 at lo) up to x0, set hi (lo + 10) above x1, interpolated between */
static inline void t41_wdrf_set5(const u8 *par, u32 xo, u32 lo, u16 *out, u32 v)
{
	u32 x0 = t41_wdrf_r16(par, xo), x1 = t41_wdrf_r16(par, xo + 2), i;

	for (i = 0; i < 5; i++) {
		u32 a = t41_wdrf_r16(par, lo + 2 * i), b = t41_wdrf_r16(par, lo + 10 + 2 * i);

		out[i] = (u16)(!(x0 < v) ? a : !(x1 < v) ? (u32)tisp_wdr_interplate(x0, x1, a, b, v) : b);
	}
}

/* curve segment: c[i] = a + ((b - a) d + 2^(sh-1)) >> sh, a and b signed */
static inline void t41_wdrf_seg(u16 *c, const u8 *a, const u8 *b, u32 d, u32 sh)
{
	u32 i;

	for (i = 0; i < 25; i++) {
		int y0 = t41_wdrf_s16(a, 2 * i), y1 = t41_wdrf_s16(b, 2 * i);

		c[i] = (u16)(((int)((u32)(y1 - y0) * d + (1U << (sh - 1))) >> sh) + y0);
	}
}

/* first segment from an unsigned base curve: c[i] = base + ((b - base) d + 16) >> 5 */
static inline void t41_wdrf_seg0(u16 *c, const u16 *base, const u8 *b, u32 d)
{
	u32 i;

	for (i = 0; i < 25; i++) {
		u32 y0 = base[i];

		c[i] = (u16)(((int)(((u32)t41_wdrf_s16(b, 2 * i) - y0) * d + 16) >> 5) + y0);
	}
}

/* last segment: c[i] = a + ((b - a) d + span / 2) / span, signed */
static inline void t41_wdrf_segn(u16 *c, const u8 *a, const u8 *b, u32 d, int span)
{
	u32 i;

	for (i = 0; i < 25; i++) {
		int y0 = t41_wdrf_s16(a, 2 * i), y1 = t41_wdrf_s16(b, 2 * i);

		c[i] = (u16)((int)((u32)(y1 - y0) * d + (u32)(span >> 1)) / span + y0);
	}
}

/*
 * Fusion curve at u (6 knots par + 0x3cc, 6 curves of 25 u16 from set): from base to
 * set[0] up to knot 1, then set[k - 1] to set[k] per knot interval, set[5] above the
 * last knot.  Returns 0 when u is at or below knot 0 (no curve).  base may be c.
 */
static inline int t41_wdrf_curve(const u8 *par, u16 *c, const u16 *base, u32 set, u32 u)
{
	u32 k[6], i;

	for (i = 0; i < 6; i++)
		k[i] = t41_wdrf_r16(par, 0x3cc + 2 * i);
	if (!(k[0] < u))
		return 0;
	if (u <= k[1])
		t41_wdrf_seg0(c, base, par + set, (u - k[0]) & 0xffff);
	else if (u <= k[2])
		t41_wdrf_seg(c, par + set, par + set + 0x32, (u - k[1]) & 0xffff, 6);
	else if (u <= k[3])
		t41_wdrf_seg(c, par + set + 0x32, par + set + 0x64, (u - k[2]) & 0xffff, 7);
	else if (u <= k[4])
		t41_wdrf_seg(c, par + set + 0x64, par + set + 0x96, (u - k[3]) & 0xffff, 7);
	else if (u <= k[5])
		t41_wdrf_segn(c, par + set + 0x96, par + set + 0xc8, (u - k[4]) & 0xffff, (int)(k[5] - k[4]));
	else
		memcpy(c, par + set + 0xc8, T41_WDRF_CURVE_SZ);
	return 1;
}

/* luminance levels lum[0..3] of the 160 bin histogram work + 0x1f58 (par + 0x31e levels, + 0x727 weights) */
static inline void t41_wdrf_lum(const u8 *par, const u8 *work, u16 *lum, const u16 *lut)
{
	tisp_wdr_get_lum_s((uintptr_t)(work + 0x1f58), (uintptr_t)(par + 0x31e), (uintptr_t)lum,
			   (uintptr_t)(par + 0x727), (uintptr_t)lut);
}

/*
 * Tiziano_wdr_fusion_fpga (ch).  In vendor order:
 *  - optional exposure dependent threshold pair (par + 0x6f2..) -> par + 0xfc / 0xfe;
 *  - exposure ratio long / short (8.8), TMO hook, ratio clamp, two knot offsets -> ext[4], ext[5];
 *  - 15 x 15 block statistics (work + 0x1850 / 0x1bd4) by the block sizes, sorted, mean
 *    of the first n and of the top 10;
 *  - five weighted terms -> the maximum value (moved by at most 50 per frame) and its limit;
 *  - tone curve y knots par + 0x5e8 (moved by at most 1 per frame), output mode switch;
 *  - fusion curve hw + 0x370 by the scaled limit between the exposure knots, luminance
 *    blend, 33 entry tone curve hw + 0x3a2, slopes ext[6], ext[7] and four log2 widths.
 */
/* member off of the record wdr_info[ch] (a pointer; tests/t41_wdr_fusion_1407 overrides it on the host) */
#ifndef t41_wdrf_rec
#define t41_wdrf_rec(ch, off) (*(u8 *const *)((const u8 *)(uintptr_t)wdr_info[ch] + (off)))
#endif

int64_t Tiziano_wdr_fusion_fpga(uint32_t ch)
{
	u8 *par = t41_wdrf_rec(ch, 0x0c), *ext8 = t41_wdrf_rec(ch, 0x10);
	u8 *hw = t41_wdrf_rec(ch, 0x14), *work = t41_wdrf_rec(ch, 0x18);
	u32 *ext = (u32 *)ext8;
	u16 *cur = (u16 *)(hw + T41_WDRF_HW_FUSION), *tone = (u16 *)(hw + T41_WDRF_HW_TONE);
	u32 exp = ext[1], lexp = ext[0], g4 = FrameSize[4], maxv = t41_wdrf_r32(work, 0x184c);
	u32 nsort = t41_wdrf_r16(par, 0x2f0) & 0xff, ratio, t, top, avg, peak, peakc, maxc, thr, lim, gain, sc, u, i;
	int off_a = 0, off_b, ws[5];
	u16 lum[4] = { 0, 0, 0, 0 }, lut[160], dc[5], e8[5], f4[5], q[5] = { 0, 0, 0, 0, 0 };
	s16 sl[4];
	u16 *a8, *a4, *s, *s00, *tb, *t90;

	a8 = private_kmalloc(T41_WDRF_BUF_SZ, GFP_ATOMIC);
	a4 = private_kmalloc(T41_WDRF_BUF_SZ, GFP_ATOMIC);
	for (i = 0; i < 160; i++)	/* vendor .rodata+7456 */
		lut[i] = (u16)(i < 32 ? 64 * i + 63 : 16 * i + 1551);
	s = private_kmalloc(T41_WDRF_CURVE_SZ, GFP_ATOMIC);
	s00 = private_kmalloc(T41_WDRF_CURVE_SZ, GFP_ATOMIC);
	tb = private_kmalloc(T41_WDRF_CURVE_SZ, GFP_ATOMIC);
	t90 = private_kmalloc(T41_WDRF_CURVE_SZ, GFP_ATOMIC);
	if (!a8 || !a4 || !s || !s00 || !tb || !t90)
		goto out;
	memset(tb, 0, T41_WDRF_CURVE_SZ);
	memcpy(t90, t41_wdrf_defc, T41_WDRF_CURVE_SZ);
	memset(a8, 0, T41_WDRF_BUF_SZ);
	memset(a4, 0, T41_WDRF_BUF_SZ);
	memset(s, 0, T41_WDRF_CURVE_SZ);
	memset(s00, 0, T41_WDRF_CURVE_SZ);

	/* exposure dependent threshold pair */
	if (par[T41_WDRF_P_THR_EN] == 1) {
		u32 e0 = t41_wdrf_r32(par, 0x8c), e1 = t41_wdrf_r32(par, 0x90), te[3];
		s16 b0[3], b8[3], c0[3];
		int v;

		for (i = 0; i < 3; i++) {
			u32 k;

			for (k = 0; k < 3; k++) {
				u32 lo = 0x6f2 + 6 * k + 2 * i;
				s16 y = !(exp < e0) && exp < e1 ?
					(s16)tisp_wdr_interplate(e0, e1, t41_wdrf_s16(par, lo), t41_wdrf_s16(par, lo + 18), exp) :
					(s16)t41_wdrf_r16(par, exp < e0 ? lo : lo + 18);

				(k == 0 ? b0 : k == 1 ? b8 : c0)[i] = y;
			}
			te[i] = (u32)b0[i] * g4;
		}
		if (te[0] < maxv) {
			t41_wdrf_w16(par, 0xfc, (u16)b8[0]);
			v = c0[0];
		} else if (te[2] < maxv) {
			u32 a = !(maxv > te[1]), b = a + 1, span = te[a] - te[b], n = te[a] - maxv;

			t41_wdrf_w16(par, 0xfc, ((u32)(b8[b] - b8[a]) * n + (span >> 1)) / span + (u32)b8[a]);
			v = (int)(((u32)(c0[b] - c0[a]) * n + (span >> 1)) / span + (u32)c0[a]);
		} else {
			t41_wdrf_w16(par, 0xfc, (u16)b8[2]);
			v = c0[2];
		}
		t41_wdrf_w16(par, 0xfe, (u32)v);
	}

	/* exposure ratio (8.8) and the two knot offsets */
	ratio = (exp * 256 + (lexp >> 1)) / lexp;
	tisp_tmo_timeratio_curve_adjust(ch, ratio & 0xffff, par[T41_WDRF_P_OUT_MODE], par[T41_WDRF_P_TMO_ARG], par[T41_WDRF_P_TMO_ARG + 2], par[T41_WDRF_P_TMO_ARG + 4],
					par[T41_WDRF_P_TMO_ARG + 6], t41_wdrf_r16(par, 0x64c));
	t = t41_wdrf_r16(par, 0x2ea) << 8;
	t = (t < (ratio & 0xffff) ? t : ratio) & 0xffff;
	if (t41_wdrf_r16(par, 0x2fc) == 1) {
		off_a = (s16)t41_wdrf_knots(par, 0x2f2, 0x2fe, 5, t);
		if (t41_wdrf_r16(par, 0x680) == 1) {
			u32 l;

			t41_wdrf_lum(par, work, lum, lut);
			if (off_a < (int)t41_wdrf_r16(par, 0x690))
				t41_wdrf_w16(par, 0x690, (u32)off_a);
			l = lum[3];
			if (l < t41_wdrf_r16(par, 0x682))
				off_a = (s16)-t41_wdrf_r16(par, 0x68c);
			else if (l < t41_wdrf_r16(par, 0x684))
				off_a = (s16)-tisp_wdr_interplate(t41_wdrf_r16(par, 0x682), t41_wdrf_r16(par, 0x684),
								  t41_wdrf_r16(par, 0x68c), t41_wdrf_r16(par, 0x68e), l);
			else if (l < t41_wdrf_r16(par, 0x686))
				off_a = (s16)tisp_wdr_interplate(t41_wdrf_r16(par, 0x684), t41_wdrf_r16(par, 0x686),
								 (s16)-t41_wdrf_r16(par, 0x68e), t41_wdrf_r16(par, 0x690), l);
			else if (l < t41_wdrf_r16(par, 0x688))
				off_a = (s16)tisp_wdr_interplate(t41_wdrf_r16(par, 0x686), t41_wdrf_r16(par, 0x688),
								 t41_wdrf_r16(par, 0x690), t41_wdrf_r16(par, 0x692), l);
			else
				off_a = t41_wdrf_s16(par, 0x692);
		}
	}
	off_b = t41_wdrf_r16(par, 0x312) == 1 ? (s16)t41_wdrf_knots(par, 0x308, 0x314, 5, t) : off_a;
	ext[4] = t - (u32)off_a;
	ext[5] = t - (u32)off_b;
	gain = 0xfff;
	if (t41_wdrf_r16(par, 0x2ee) == 1)
		gain = ((t41_wdrf_r32(work, 0x1838) + t41_wdrf_r32(work, 0x183c) + t41_wdrf_r32(work, 0x1840) +
			 t41_wdrf_r32(work, 0x1844)) & 0x3ffff) >> 2;

	/* 15 x 15 block statistics: inner blocks / last row / last column / corner by their sizes */
	for (i = 0; i < 225; i++) {
		u32 row = i / 15, col = i % 15,
		    g = row == 14 ? (col == 14 ? FrameSize[2] : FrameSize[1]) : col == 14 ? FrameSize[0] : FrameSize[3];

		a8[i] = (u16)((int)(t41_wdrf_r32(work, 0x1850 + 4 * i) * 16 + (g >> 1)) / (int)g);
		a4[i] = (u16)((int)(t41_wdrf_r32(work, 0x1bd4 + 4 * i) * 16 + (g >> 1)) / (int)g);
	}
	tisp_wdr_paixu((uintptr_t)a8, nsort, 1);
	tisp_wdr_paixu_part_1((uintptr_t)a4, 10);
	for (i = 0, avg = 0, top = 0; i < nsort; i++) {
		avg += a8[i];
		top += a4[i];
	}
	avg = (((nsort >> 1) + avg) / nsort + 1) & 0xffff;
	top = ((top + 5) / 10) & 0xffff;
	peak = (u32)(((int)(t * top) / (int)avg) >> 8);
	if (t41_wdrf_r16(par, 0x694) == 1)
		t41_wdrf_w16(par, 0x69e, t41_wdrf_iknots(par, 0x696, 0x6a0, 4, peak));
	maxc = maxv > 0xffff ? 0xffff : maxv;
	peakc = peak < 0x10000 ? peak : 0xffff;
	t41_wdrf_w16(ext8, 0x66, top);
	t41_wdrf_w16(ext8, 0x68, avg);
	t41_wdrf_w16(ext8, 0x6c, peakc);
	t41_wdrf_w16(ext8, 0x6a, maxc / g4);

	/* five weighted terms of the maximum value */
	{
		u32 w1, w2, w3, w4, w5, e0, e1;

		w1 = t41_wdrf_r16(par, 0x6a8) == 1 ? t41_wdrf_iknots(par, 0x6aa, 0x6be, 9, peakc) : t41_wdrf_r16(par, 0x6bc);
		if (t41_wdrf_r16(par, 0x324) == 1) {
			if (t41_wdrf_r16(par, 0x680) == 0)
				t41_wdrf_lum(par, work, lum, lut);
			w2 = t41_wdrf_knots(par, 0x326, 0x33e, 11, lum[3]) & 0xffff;
		} else {
			w2 = t41_wdrf_r16(par, 0x33c);
		}
		w3 = t41_wdrf_r16(par, 0x354) == 1 ? t41_wdrf_knots(par, 0x356, 0x36e, 11, top) & 0xffff :
						     t41_wdrf_r16(par, 0x36c);
		w4 = t41_wdrf_r16(par, 0x384) == 1 ? t41_wdrf_knots(par, 0x386, 0x39e, 11, avg) & 0xffff :
						     t41_wdrf_r16(par, 0x39c);
		if (t41_wdrf_r16(par, 0x3b4) == 1) {
			u32 kn[5];

			for (i = 0; i < 5; i++)
				kn[i] = t41_wdrf_r16(par, 0x3b6 + 2 * i) * g4;
			if (kn[0] < maxc) {
				w5 = t41_wdrf_r16(par, 0x3c2);
			} else if (kn[4] < maxc) {
				for (i = 1, w5 = 0; i < 5; i++)
					if (kn[i] < maxc) {
						u32 y = t41_wdrf_r16(par, 0x3c2 + 2 * i);

						w5 = (y + ((t41_wdrf_r16(par, 0x3c0 + 2 * i) - y) * (maxc - kn[i])) /
							  (kn[i - 1] - kn[i])) & 0xffff;
						break;
					}
			} else {
				w5 = t41_wdrf_r16(par, 0x3ca);
			}
		} else {
			w5 = t41_wdrf_r16(par, 0x3c0);
		}
		e0 = t41_wdrf_r32(par, 0x94);
		e1 = t41_wdrf_r32(par, 0x98);
		for (i = 0; i < 5; i++)
			ws[i] = exp < e0 ? t41_wdrf_s16(par, 0x6da + 2 * i) : exp < e1 ?
				tisp_wdr_interplate(e0, e1, t41_wdrf_s16(par, 0x6da + 2 * i), t41_wdrf_s16(par, 0x6e4 + 2 * i), exp) :
				t41_wdrf_s16(par, 0x6e4 + 2 * i);
		thr = (w1 * (u32)ws[4] + 8 + w2 * (u32)ws[0] + w3 * (u32)ws[1] + w4 * (u32)ws[2] + w5 * (u32)ws[3]) >> 4;
	}
	if (*(u8 *)&wdr_frm_num) {
		u32 prev = thr_maxvalue_tmp;
		u16 step;	/* vendor diff_thr_maxvalue: at most 50 per frame */

		if (prev < thr) {
			step = ((thr - prev) & 0xffff) < 51 ? (u16)(thr - prev) : 50;
			thr = step + prev;
		} else {
			step = ((prev - thr) & 0xffff) < 51 ? (u16)(prev - thr) : 50;
			thr = prev - step;
		}
	}
	thr_maxvalue_tmp = (u16)thr;
	if (t41_wdrf_r16(par, 0xfc) < 0x1000) {
		lim = (gain * ext[4] + 0x80) >> 8;
		if (thr <= lim)
			lim = thr;
	} else {
		lim = gain = 0xfff;
	}

	/* tone curve y knots */
	if (!*(u8 *)&wdr_frm_num)
		for (i = 0; i < 5; i++)
			fix_y_tmp[i] = (u16)t41_wdrf_r16(par, 0x5e8 + 2 * i);
	if (t41_wdrf_r16(par, 0x5e6) == 1) {
		t41_wdrf_set5(par, 0x5fc, 0x608, dc, top);
		t41_wdrf_set5(par, 0x600, 0x630, e8, peakc);
		t41_wdrf_set5(par, 0x604, 0x658, f4, t41_wdrf_r16(ext8, 0x6a));
		for (i = 0; i < 5; i++)
			t41_wdrf_w16(par, 0x5e8 + 2 * i, (e8[i] * t41_wdrf_r16(par, 0x624) + dc[i] * t41_wdrf_r16(par, 0x622) +
							   f4[i] * t41_wdrf_r16(par, 0x626)) >> 4);
		for (i = 0; i < 5; i++) {
			u16 f = fix_y_tmp[i], y = (u16)t41_wdrf_r16(par, 0x5e8 + 2 * i);

			/* vendor diff_fix_y[i]: at most 1 per frame */
			fix_y_tmp[i] = (u16)(f < y ? f + 1 : f - ((u16)(f - y) < 2 ? (u16)(f - y) : 1));
		}
		for (i = 0; i < 5; i++)
			t41_wdrf_w16(par, 0x5e8 + 2 * i, fix_y_tmp[i]);
	}

	/* output mode switch on exposure change */
	if (par[T41_WDRF_P_MODE_SW] == 1) {
		u32 e = ext[1], d;

		if (!*(u8 *)&wdr_frm_num)
			ev_last_switch = (u16)e;
		d = ev_last_switch <= e ? e - ev_last_switch : ev_last_switch - e;
		if (t41_wdrf_r32(par, 0x6c) < (d & 0xffff) || frameSum == 0) {
			t41_wdrf_w16(par, T41_WDRF_P_OUT_MODE, exp < t41_wdrf_r32(par, 0x70) ? *(u8 *)&WDRMODE : 1);
			ev_last_switch = (u16)ext[1];
		}
		frameSum++;
		if (t41_wdrf_r32(par, 0x68) < frameSum)
			frameSum = 0;
	}

	/* limit outputs, scale */
	sc = lim > 0xfff ? ((lim * 32 + (gain >> 1)) / gain) & 0xffff : 0x20;
	t41_wdrf_w16(ext8, 0x5a, lim);
	t41_wdrf_w16(ext8, 0x5c, gain);
	t41_wdrf_w16(ext8, 0x60, lum[0]);
	t41_wdrf_w16(ext8, 0x5e, thr);
	t41_wdrf_w16(ext8, 0x64, lum[3]);
	{
		u32 x0 = t41_wdrf_r16(par, 0x5cc), x3 = t41_wdrf_r16(par, 0x5d2), v;

		if (lim < x0) {
			v = t41_wdrf_r16(par, 0x5d4);
		} else if (lim < x3) {
			u32 k = lim < t41_wdrf_r16(par, 0x5ce) ? 0 : lim < t41_wdrf_r16(par, 0x5d0) ? 1 : 2;
			u32 xa = t41_wdrf_r16(par, 0x5cc + 2 * k), ya = t41_wdrf_r16(par, 0x5d4 + 2 * k),
			    span = t41_wdrf_r16(par, 0x5ce + 2 * k) - xa;

			v = (ya + ((u32)((int)span / 2) + (t41_wdrf_r16(par, 0x5d6 + 2 * k) - ya) * (lim - xa)) / span) & 0xffff;
		} else {
			v = t41_wdrf_r16(par, 0x5da);
		}
		u = (sc - v) & 0xffff;
		t41_wdrf_w16(ext8, 0x62, sc - v);
		ext[8] = ((u * 256 + (sc >> 1)) / sc) & 0xffff;
	}

	/* fusion curve by u between the exposure knots: low set par + 0x3d8, high set par + 0x4d2 */
	{
		u32 e0 = t41_wdrf_r32(par, 0x9c), e1 = t41_wdrf_r32(par, 0xa0);

		if (e0 < exp && exp <= e1) {
			if (!t41_wdrf_curve(par, s, cur, 0x3d8, u)) {
				memcpy(s, t41_wdrf_defc, T41_WDRF_CURVE_SZ);
				memcpy(s00, t41_wdrf_defc, T41_WDRF_CURVE_SZ);
			} else {
				int span = (int)(e1 - e0);

				t41_wdrf_curve(par, s00, cur, 0x4d2, u);
				for (i = 0; i < 25; i++)
					cur[i] = (u16)((int)((u32)((s16)s00[i] - (s16)s[i]) * ((exp - e0) & 0xffff) +
							     (u32)(span >> 1)) / span + (s16)s[i]);
			}
		} else if (!t41_wdrf_curve(par, cur, e0 < exp ? cur : t41_wdrf_defc, e0 < exp ? 0x4d2 : 0x3d8, u)) {
			memcpy(cur, t41_wdrf_defc, T41_WDRF_CURVE_SZ);
		}
	}

	/* luminance blend of the fusion curve towards the default curve */
	if (t41_wdrf_r16(par, 0x6d0) == 1) {
		u32 l2;

		if (t41_wdrf_r16(par, 0x680) == 0 && t41_wdrf_r16(par, 0x324) == 0)
			t41_wdrf_lum(par, work, lum, lut);
		l2 = lum[2];
		if (lum[0] > 0xf3c) {
			l2 = (u32)((int)(l2 + lum[1]) >> 1);
			lum[2] = (u16)l2;
		}
		if (l2 <= t41_wdrf_r16(par, 0x6d4)) {
			for (i = 0; i < 25; i++)
				tb[i] = t90[i] > 0xfff ? 0xfff : t90[i];
			if (t41_wdrf_r16(par, 0x6d2) < lum[2]) {
				u32 k = (u32)tisp_wdr_interplate(t41_wdrf_r16(par, 0x6d2), t41_wdrf_r16(par, 0x6d4),
								 t41_wdrf_r16(par, 0x6d6), t41_wdrf_r16(par, 0x6d8), lum[2]) & 0xffff;

				for (i = 0; i < 25; i++) {
					u16 v = (u16)((int)(tb[i] * k + (0x80 - k) * cur[i]) >> 7);

					tb[i] = v > 0xfff ? 0xfff : v;
				}
			}
			memcpy(cur, tb, T41_WDRF_CURVE_SZ);
		}
	}

	/* 33 entry tone curve from the 5 fix_y knots (x par + 0x5dc.. in 1/128) */
	for (i = 0; i < 4; i++) {
		u32 a = t41_wdrf_r16(par, 0x5de + 2 * i);

		q[i + 1] = (u16)((int)(a + T41_WDRF_Q7_HALF) >> 7);
		if (a == t41_wdrf_r16(par, 0x5dc + 2 * i)) {
			sl[i] = 0;
		} else {
			int dq = (int)q[i + 1] - (int)q[i];

			sl[i] = (s16)((int)((t41_wdrf_r16(par, 0x5ea + 2 * i) - t41_wdrf_r16(par, 0x5e8 + 2 * i)) * 16 +
					    (u32)(dq / 2)) / dq);
		}
	}
	tone[0] = (u16)(t41_wdrf_r16(par, 0x5e8) << 4);
	for (i = 1; i < 33; i++)
		tone[i] = (u16)(tone[i - 1] + (!(q[0] < i) ? 0 : !(q[1] < i) ? sl[0] : !(q[2] < i) ? sl[1] :
					       !(q[3] < i) ? sl[2] : sl[3]));
	for (i = 0; i < 33; i++)
		tone[i] >>= 4;

	/* slopes and widths */
	{
		u32 d = t41_wdrf_r32(par, 4) - t41_wdrf_r32(par, 0);
		int e;

		if ((int)d < 0)
			d = 1;
		ext[6] = ((ext[5] - ext[4]) * 1024 + (u32)((int)d >> 1)) / d;
		e = (int)t41_wdrf_r16(par, 0xfe) - (int)t41_wdrf_r16(par, 0xfc);
		if (e < 1)
			e = 1;
		ext[7] = (u32)((int)(t41_wdrf_r16(par, 0x100) * 4096 + (u32)(e >> 1)) / e);
		t41_wdrf_w16(par, 0x122, tisp_wdr_log2(t41_wdrf_r16(par, 0x120) - t41_wdrf_r16(par, 0x11e)));
		t41_wdrf_w16(par, 0x12c, tisp_wdr_log2(t41_wdrf_r16(par, 0x12a) - t41_wdrf_r16(par, 0x128)));
		t41_wdrf_w16(par, 0x110, tisp_wdr_log2(t41_wdrf_r16(par, 0x10a) - t41_wdrf_r16(par, 0x108)));
		t41_wdrf_w16(par, 0x106, tisp_wdr_log2(t41_wdrf_r16(par, 0x104) - t41_wdrf_r16(par, 0x102)));
	}
out:
	private_kfree(a8);
	private_kfree(a4);
	private_kfree(s);
	private_kfree(s00);
	private_kfree(tb);
	private_kfree(t90);
	return 0;
}

#endif
