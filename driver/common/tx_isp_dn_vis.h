/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_dn_plus (openimp #1162, OIMP Plus, beyond vendor, default off): an IR-corrected visible-light figure for the
 * day/night decision, computed from the AWB zone sums the driver already has every statistics frame.
 *
 * Idea: under IR illumination alone (night, IR-cut filter out, IR LEDs on) every zone sees the same near-infrared
 * spectrum, so the raw zone ratios R/G and B/G collapse to one sensor-specific "IR point", whatever the materials.
 * Visible light adds colour: zones lit by it move away from that point (coloured objects scatter, a lamp's own
 * colour shifts the whole cloud).  The figures (all Q10, 1024 = 1.0 in R/G or B/G units):
 *   spread: luma-weighted mean |rg - mean_rg| + |bg - mean_bg| over the valid zones (IR point cancels: no
 *           calibration needed; rises when visible light lights coloured parts of the scene),
 *   offset: |mean_rg - ir_rg| + |mean_bg - ir_bg| against a configured IR point (0 / 0 = not configured -> 0),
 *   figure: max(spread, offset).
 * Zones count only with pix > min_pix, a green mean of at least min_g and below sat_g (both in the caller's mean
 * unit), so dark noise and clipped highlights do not create colour.  The decision itself (hysteresis, dwell,
 * anti-pumping) is NOT here: see audit/issue1162/DESIGN.md (user-space side, timps).
 * Cost: one pass over the zones (two divisions per zone) per statistics frame, only while switched on.
 */
#ifndef TX_ISP_DN_VIS_H
#define TX_ISP_DN_VIS_H

#ifdef __KERNEL__
#include <linux/math64.h>
#define TX_ISP_DN_VIS_DIV64(a, b)	div64_u64((a), (b))
#define TX_ISP_DN_VIS_WMB()		smp_wmb()
#define TX_ISP_DN_VIS_RMB()		smp_rmb()
#else
#define TX_ISP_DN_VIS_DIV64(a, b)	((a) / (b))
#define TX_ISP_DN_VIS_WMB()		__asm__ __volatile__("" ::: "memory")
#define TX_ISP_DN_VIS_RMB()		__asm__ __volatile__("" ::: "memory")
#endif
#define TX_ISP_DN_VIS_RATIO_MAX		0xffffU	/* 64.0 in Q10: clamp of one zone ratio */

struct tx_isp_dn_vis_cfg {
	unsigned int min_pix;	/* zone pixel count must exceed this */
	unsigned int min_g;	/* zone green mean floor (dark noise) */
	unsigned int sat_g;	/* zone green mean ceiling (clipping), 0 = none */
	unsigned int ir_rg;	/* IR point, Q10 (0 / 0 = not configured) */
	unsigned int ir_bg;
};

struct tx_isp_dn_vis {
	unsigned int figure;	/* max(spread, offset), Q10 */
	unsigned int spread;
	unsigned int offset;
	unsigned int mean_rg;	/* luma-weighted zone mean R/G, Q10 */
	unsigned int mean_bg;
	unsigned int zones;	/* valid zones of the last frame */
	unsigned int frames;	/* frames evaluated */
	unsigned int empty;	/* frames without a valid zone (figures kept) */
	unsigned int seq;	/* odd while a frame writes the words (review 2 D2: tx_isp_dn_vis_read) */
};

static inline unsigned int tx_isp_dn_vis_absdiff(unsigned int a, unsigned int b)
{
	return a > b ? a - b : b - a;
}

/* zone ratio x / gm in Q10 on the zone sums, clamped to 64.0 (32-bit only: no 64-bit division in the kernel) */
static inline unsigned int tx_isp_dn_vis_ratio(unsigned int x, unsigned int gm)
{
	unsigned int q;

	while (gm >= (1U << 21)) {
		x >>= 1;
		gm >>= 1;
	}
	if (!gm)
		return 0;
	q = x / gm;
	if (q >= (TX_ISP_DN_VIS_RATIO_MAX >> 10))
		return TX_ISP_DN_VIS_RATIO_MAX;
	return (q << 10) + (((x - q * gm) << 10) / gm);
}

/*
 * r / g / b: per-zone sums, pix: per-zone pixel counts (NULL: the sums are already means, every zone valid),
 * n zones.  Means are sum / pix.  Returns the number of valid zones (0: figures unchanged).
 */
static inline unsigned int tx_isp_dn_vis_frame_calc(struct tx_isp_dn_vis *st, const struct tx_isp_dn_vis_cfg *cfg,
		const unsigned int *r, const unsigned int *g, const unsigned int *b, const unsigned int *pix,
		unsigned int n)
{
	unsigned long long wsum = 0, srg = 0, sbg = 0, sdev = 0;
	unsigned int i, valid = 0, mrg, mbg;

	st->frames++;
	for (i = 0; i < n; ++i) {
		unsigned int p = pix ? pix[i] : 1, gm, w;

		if (!p || p <= cfg->min_pix)
			continue;
		gm = g[i] / p;
		if (!gm || gm < cfg->min_g || (cfg->sat_g && gm >= cfg->sat_g))
			continue;
		w = gm > 0xffff ? 0xffff : gm;
		srg += (unsigned long long)w * tx_isp_dn_vis_ratio(r[i], g[i]);
		sbg += (unsigned long long)w * tx_isp_dn_vis_ratio(b[i], g[i]);
		wsum += w;
		valid++;
	}
	st->zones = valid;
	if (!valid || !wsum) {
		st->empty++;
		return 0;
	}
	mrg = (unsigned int)TX_ISP_DN_VIS_DIV64(srg, wsum);
	mbg = (unsigned int)TX_ISP_DN_VIS_DIV64(sbg, wsum);
	for (i = 0; i < n; ++i) {
		unsigned int p = pix ? pix[i] : 1, gm, w, rg, bg;

		if (!p || p <= cfg->min_pix)
			continue;
		gm = g[i] / p;
		if (!gm || gm < cfg->min_g || (cfg->sat_g && gm >= cfg->sat_g))
			continue;
		w = gm > 0xffff ? 0xffff : gm;
		rg = tx_isp_dn_vis_ratio(r[i], g[i]);
		bg = tx_isp_dn_vis_ratio(b[i], g[i]);
		sdev += (unsigned long long)w * (tx_isp_dn_vis_absdiff(rg, mrg) + tx_isp_dn_vis_absdiff(bg, mbg));
	}
	st->mean_rg = mrg;
	st->mean_bg = mbg;
	st->spread = (unsigned int)TX_ISP_DN_VIS_DIV64(sdev, wsum);
	st->offset = (cfg->ir_rg || cfg->ir_bg) ?
		tx_isp_dn_vis_absdiff(mrg, cfg->ir_rg) + tx_isp_dn_vis_absdiff(mbg, cfg->ir_bg) : 0;
	st->figure = st->spread > st->offset ? st->spread : st->offset;
	return valid;
}

/* one statistics frame; seq is odd while the result words change */
static inline unsigned int tx_isp_dn_vis_frame(struct tx_isp_dn_vis *st, const struct tx_isp_dn_vis_cfg *cfg,
		const unsigned int *r, const unsigned int *g, const unsigned int *b, const unsigned int *pix,
		unsigned int n)
{
	unsigned int v;

	st->seq++;
	TX_ISP_DN_VIS_WMB();
	v = tx_isp_dn_vis_frame_calc(st, cfg, r, g, b, pix, n);
	TX_ISP_DN_VIS_WMB();
	st->seq++;
	return v;
}

/*
 * Review 2 D1 / D2: a consistent copy for a getter (figure, spread, zones, frames and empty of the same frame).
 * zones == 0 in the copy = the last frame had no valid zone (very dark or all clipped): the figure is the value of an
 * earlier frame and carries no information about this one; empty counts those frames.  Returns 0, or -1 when a frame
 * was being written on every try.
 */
static inline int tx_isp_dn_vis_read(const struct tx_isp_dn_vis *st, struct tx_isp_dn_vis *out)
{
	int t;

	for (t = 0; t < 4; t++) {
		unsigned int seq0 = *(const volatile unsigned int *)&st->seq;

		TX_ISP_DN_VIS_RMB();
		if (seq0 & 1)
			continue;
		*out = *st;
		TX_ISP_DN_VIS_RMB();
		if (*(const volatile unsigned int *)&st->seq == seq0)
			return 0;
	}
	return -1;
}
#endif
