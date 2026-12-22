/* SPDX-License-Identifier: MIT */
/*
 * OIMP Plus on T41 (openimp #1164 oimp_mix_plus, #1133 oimp_awb_plus): switchable choices between AWB
 * paths the T41 vendor estimator already has, selected per frame instead of by the tuning bin.
 * Default 0 = the bin word = vendor behaviour (the frame is not touched at all).
 *
 * awb_mix (oimp_mix_plus): detector mode 2 "ranked illuminants" (tisp_awb_long_alogrithm callee, our port
 *   t41_awb_cluster_select, vendor-checked for modes 0/1/2, policies 0-3 and pair 0/1 in
 *   tests/t41_awb_detect_oracle_check.c).  No stock T41 bin enables it (estimator word +0x120 is 0 or 1 in
 *   all 56 SDK bins); every bin carries the calibrated curves it needs (CT knots +0x11d4 / weights +0x11dc,
 *   count knots +0x11ec / weights +0x11f0, cluster radii +0x124..+0x12c).
 *   The vendor mode 2 only adds to its cluster scratch (histogram s+0xccd8, R / B sums s+0xc6b8 / s+0xc9c8,
 *   peak / seed / cluster tables) and never clears it, so its answer depends on the scene history
 *   (openimp #1164: 2987 K lock on a static scene).  Every awb_mix value clears s+0xc6b8..s+0xea97 before
 *   the detector, so mode 2 sees the current frame only.
 *     1 = mode 2 with the bin's policy (+0x138) and pair flag (+0x13c)
 *     2 = mode 2, pair blend: the two largest illuminants mixed by their zone counts (policy 2, pair 1)
 *     3, 4 = retired 2026-12-07 (were policy 0 / 1 with pair 0: on policy-1 bins the same as 1, and
 *       "largest" picked the coldest cluster with >= 20 zones); now treated as 0
 *     5 = mode 2, all ranked illuminants blended by grey share x CT weight x count weight (policy 2, pair 0):
 *       the only mode-2 variant that keeps the grey likelihood
 * awb_sat_weight (oimp_awb_plus item C): saturation weighting of the zone weights (+0xd56).
 *     1 = min / max, 2 = min / mean of R, G, B on RAW colour (vendor tisp_awb_sat_weight, unity gains: a
 *       neutral grey under 3000 K counts as saturated, openimp #1133); most bins (sc5336, gc5603) have 0.
 *     3 = min / max, 4 = min / mean in white-balanced space: R and B scaled by the previous frame's applied
 *       gains (p+0x14 / p+0x18 times the bin's R / B factors p+0x30 / p+0x34), 64-bit products (the vendor
 *       truncates R * gain to 32 bits: with zone sums >= 2^16 its unity-gain values wrap).
 * The words are patched in the private candidate copy for the frame only and restored before the caller
 * publishes it, so GetAwbAttr / the bin copy never see them.
 * awb_band_freeze (openimp #1273): 1 = freeze the long-term history only when the averaged answer is inside the
 *   dead band (t41_awb_long_history), 0 = vendor (freeze on two repeated raw ratios, can stop short for good).
 * gray world / hold on a failed detection (awb_gw_fallback / awb_hold_last) and the EV-blended CT prior
 * (awb_ev_blend) are the T41 vendor path already (t41_awb_detect_fallback, t41_awb_long_history,
 * t41_awb_prior_prepare): no switch on T41.
 */
#ifndef TX_ISP_T41_AWB_PLUS_H
#define TX_ISP_T41_AWB_PLUS_H
#include "tx_isp_t41_awb_frame.h"

#define T41_AWB_MIX_MAX 5U
#define T41_AWB_SAT_MAX 4U
/* detector cluster scratch: R / B bin sums, histogram, peaks, seeds, clusters, zone weights, zone choice */
#define T41_AWB_SCRATCH_START 0xc6b8U
#define T41_AWB_SCRATCH_END 0xea98U

struct t41_awb_plus_save {
	unsigned int mode, policy, pair;
	unsigned short sat;
	unsigned char active, clear, sat_wb, dim;
};

static inline unsigned int t41_awb_plus_mix(unsigned int mix)
{
	return mix > T41_AWB_MIX_MAX || mix == 3 || mix == 4 ? 0 : mix;
}

/* Patch the estimator words for one frame; returns 1 when anything was changed. */
static inline int t41_awb_plus_enter(unsigned char *p, unsigned int mix, unsigned int sat,
		struct t41_awb_plus_save *save)
{
	save->active = save->clear = save->sat_wb = save->dim = 0;
	mix = t41_awb_plus_mix(mix);
	if (sat > T41_AWB_SAT_MAX) sat = 0;
	if (!mix && !sat) return 0;
	save->mode = t41_tmo_le32(p + 0x120);
	save->policy = t41_tmo_le32(p + 0x138);
	save->pair = t41_tmo_le32(p + 0x13c);
	save->sat = t41_tmo_le16(p + 0xd56);
	save->active = 1;
	if (mix) {
		t41_ae_put32(p + 0x120, 2);
		if (mix == 2) { t41_ae_put32(p + 0x138, 2); t41_ae_put32(p + 0x13c, 1); }
		else if (mix == 5) { t41_ae_put32(p + 0x138, 2); t41_ae_put32(p + 0x13c, 0); }
		save->clear = 1;
	}
	if (sat) {
		t41_awb_gain_put16(p + 0xd56, sat > 2 ? sat - 2 : sat);
		save->sat_wb = sat > 2;
	}
	return 1;
}

static inline void t41_awb_plus_leave(unsigned char *p, const struct t41_awb_plus_save *save)
{
	if (!save->active) return;
	t41_ae_put32(p + 0x120, save->mode);
	t41_ae_put32(p + 0x138, save->policy);
	t41_ae_put32(p + 0x13c, save->pair);
	t41_awb_gain_put16(p + 0xd56, save->sat);
}

/* Zone saturation (s+0x3138) in white-balanced space: the t41_awb_saturation_weights formula with R / B
 * scaled by the applied gains p+0x14 / p+0x18 (Q(precision - fraction), 0 = not yet set = unity). */
static inline int t41_awb_plus_sat_wb(const unsigned char *p, unsigned char *s)
{
	unsigned int rows = t41_tmo_le16(p + 0xc6e), cols = t41_tmo_le16(p + 0xc72);
	unsigned int precision = t41_tmo_le16(p + 0xcd2) & 31, fraction = t41_tmo_le16(p + 0xcd4);
	unsigned int mode = t41_tmo_le16(p + 0xd56), threshold = t41_tmo_le32(p), r, c, f;
	unsigned long long gain[2];
	if (!rows || rows > 15 || !cols || cols > 15 || fraction > precision) return -1;
	/* the estimator works on R / G and B / G scaled by p+0x30 / p+0x34 (Q10, t41_awb_long_prepare), the
	 * gains p+0x14 / p+0x18 (Q(precision - fraction)) apply to that: raw gain = factor * gain */
	for (f = 0; f < 2; ++f) {
		unsigned long long g = t41_tmo_le32(p + 0x14 + f * 4);
		gain[f] = g ? ((g << fraction) * t41_tmo_le32(p + 0x30 + f * 4)) >> 10 : 1ULL << precision;
	}
	for (r = 0; r < rows; ++r) for (c = 0; c < cols; ++c) {
		unsigned int i = r * 15 + c, value = 1;
		unsigned int red = t41_tmo_le32(s + i * 4), green = t41_tmo_le32(s + 0x708 + i * 4);
		unsigned int blue = t41_tmo_le32(s + 0xe10 + i * 4), count = t41_tmo_le32(s + 0x1518 + i * 4);
		if (green && count > threshold) {
			unsigned long long rv = ((unsigned long long)red * gain[0]) >> precision;
			unsigned long long bv = ((unsigned long long)blue * gain[1]) >> precision;
			unsigned long long lo = rv < bv ? rv : bv, den;
			if (green < lo) lo = green;
			if (lo) {
				den = rv > bv ? rv : bv;
				if (green > den) den = green;
				if (mode != 1) den = t41_tmo_div(rv + bv + green, 3ULL);
				if (!den) return -1;
				value = (unsigned int)t41_tmo_div(lo << precision, den);
			}
		}
		t41_ae_put32(s + 0x3138 + i * 4, value);
	}
	return 0;
}

/* awb_dim (openimp #1271): at high sensor gain the dark zones' R / G and B / G drift towards the noise / black-level
 * floor while the bright zones keep the light's ratios (box dumps, 3000 K: bright third R/G 1.35 B/G 0.72 at 100 / 35 /
 * 15 %, darkest fifth 1.33 / 0.73 -> 1.20 / 0.84, i.e. a per-channel offset of ~4 / G in the estimator domain:
 * black level at high gain).  Scale each zone's count (s+0x2a30, the count factor of the zone weight) by a
 * luminance ramp: 0 at half, full at the reference level (90th percentile of the zone green means), blended in from
 * gain index 2 (no change) to 5 (full) of the gain the hardware thresholds use (s+0xea9c, Q16). */
#define T41_AWB_DIM_G0 (2U << 16)
#define T41_AWB_DIM_G1 (5U << 16)
static inline int t41_awb_plus_dim(const unsigned char *p, unsigned char *s)
{
	unsigned int rows = t41_tmo_le16(p + 0xc6e), cols = t41_tmo_le16(p + 0xc72), gain = t41_tmo_le32(s + 0xea9c);
	static unsigned int g[225], sorted[225];	/* caller holds the AWB lock; off the work stack */
	unsigned int n = 0, r, c, i, j, ref, lo, hi, k;
	if (!rows || rows > 15 || !cols || cols > 15) return -1;
	if (gain <= T41_AWB_DIM_G0) return 0;
	k = gain >= T41_AWB_DIM_G1 ? 256 : ((gain - T41_AWB_DIM_G0) >> 8) / ((T41_AWB_DIM_G1 - T41_AWB_DIM_G0) >> 16);
	for (r = 0; r < rows; ++r) for (c = 0; c < cols; ++c) {
		unsigned int pos = r * cols + c, at = (r * 15 + c) * 4, cnt = t41_tmo_le32(s + 0x1518 + at);
		g[pos] = cnt && t41_tmo_le32(s + 0x2a30 + pos * 4) ? (unsigned int)(t41_tmo_div((unsigned long long)t41_tmo_le32(s + 0x708 + at) << 4, cnt)) : 0;
		if (g[pos]) {	/* insertion sort of the active zones' green means (Q4) */
			for (j = n; j && sorted[j - 1] > g[pos]; --j) sorted[j] = sorted[j - 1];
			sorted[j] = g[pos]; ++n;
		}
	}
	if (n < 4) return 0;
	ref = sorted[(n * 9) / 10];
	lo = ref / 2; hi = ref;
	if (hi <= lo) return 0;
	for (i = 0; i < rows * cols; ++i) {
		unsigned int f = 256, cnt = t41_tmo_le32(s + 0x2a30 + i * 4);
		if (!g[i] || g[i] >= hi) continue;
		f = g[i] <= lo ? 0 : ((g[i] - lo) << 8) / (hi - lo);
		f = 256 - ((256 - f) * k >> 8);
		t41_ae_put32(s + 0x2a30 + i * 4, (unsigned int)(((unsigned long long)cnt * f) >> 8));
	}
	return 0;
}

struct t41_awb_plus_ctx {
	struct t41_awb_frame_buffers *b;
	const struct t41_awb_plus_save *save;
};

/* Detector callback: frame-local cluster scratch and the white-balanced saturation, then the vendor detector. */
static inline int t41_awb_plus_detect(void *context, void **view, unsigned int *out, unsigned int *failed)
{
	struct t41_awb_plus_ctx *x = context;
	if (x->save->clear)
		memset(x->b->s + T41_AWB_SCRATCH_START, 0, T41_AWB_SCRATCH_END - T41_AWB_SCRATCH_START);
	if (x->save->sat_wb && t41_awb_plus_sat_wb(x->b->p, x->b->s)) return -1;
	if (x->save->dim && t41_awb_plus_dim(x->b->p, x->b->s)) return -1;
	return t41_awb_frame_detect(x->b, view, out, failed);
}

/* t41_awb_frame with the OIMP Plus words; mix = sat = dim = band = 0 is exactly t41_awb_frame. */
static inline int t41_awb_frame_plus(struct t41_awb_frame_buffers *b,
		unsigned short red[6], unsigned short blue[6],
		const unsigned char *dma, unsigned int bytes, const unsigned int rgb[3],
		struct t41_awb_register words[T41_AWB_FRAME_WORDS], unsigned int *count,
		unsigned int mix, unsigned int sat, unsigned int dim,
		unsigned int band)
{
	struct t41_awb_plus_save save = {0};
	struct t41_awb_plus_ctx ctx;
	int ret;
	if (!b || !b->p) return -1;
	band = band == 1;
	if (!t41_awb_plus_enter(b->p, mix, sat, &save) && dim != 1)
		return t41_awb_frame_band(b, red, blue, dma, bytes, rgb, words, count, t41_awb_frame_detect, b, band);
	save.dim = dim == 1;
	ctx.b = b; ctx.save = &save;
	ret = t41_awb_frame_band(b, red, blue, dma, bytes, rgb, words, count, t41_awb_plus_detect, &ctx, band);
	t41_awb_plus_leave(b->p, &save);
	return ret;
}
#endif
