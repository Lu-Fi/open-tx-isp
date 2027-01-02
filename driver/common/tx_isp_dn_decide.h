/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_dn_plus part 2 (openimp #1162, beyond vendor, default off): a day / night proposal from two inputs, the exposure
 * and the colour of the light.  Nothing in the driver acts on it; the streamer may read it.
 *
 * The figure of tx_isp_dn_vis.h alone cannot tell dark from light (T31 sc4336p, light box 2027-01-02: 79 in full light,
 * 210 at 2 %, 66 in the dark).  The exposure alone cannot tell IR light from visible light.  So:
 *   eff   = ev x luma_ref / luma: the exposure this scene would need to reach the AE target.  Below the exposure limit
 *           it equals ev; at the limit it goes on rising while the picture gets darker.
 *   share = distance of the mean colour point from the IR point (silicon at 850 nm: R = G = B, 1024 / 1024 in Q10)
 *           over the distance of visible light, 0..1; the first ir_tol do not count (the IR point of a sensor is only
 *           known that well), else a strong IR lamp on a near wall would pass as light.  No valid zone = no visible light seen (the AWB colour window of
 *           the ISP drops R = G = B pixels).
 *   night when eff > night_ev, day when eff / share < day_ev (or eff < day_ev / 64: daylight, whatever the
 *   open filter does to the colours).
 * night_ev is a multiple of day_ev (hysteresis).  A change needs night_dwell / day_dwell frames in a row.  A return to
 * night within back_frames of a change to day doubles the next day dwell (up to x8): no pumping when the filter or the IR
 * lamp changes the scene itself.
 */
#ifndef TX_ISP_DN_DECIDE_H
#define TX_ISP_DN_DECIDE_H

struct tx_isp_dn_decide_cfg {
	unsigned int night_ev, day_ev;		/* integration lines x gain */
	unsigned int luma_ref;			/* AE zone mean of a settled picture */
	unsigned int min_zones;
	unsigned int vis_dist, ir_tol;		/* colour distance of plain visible light / uncertainty, Q10 */
	unsigned int night_dwell, day_dwell, back_frames;
};

#define TX_ISP_DN_DECIDE_INIT	{ 300000, 100000, 50, 23, 800, 120, 125, 250, 3000 }

struct tx_isp_dn_decide {
	unsigned int night;	/* 0 day, 1 night */
	unsigned int known;	/* a first frame was seen */
	unsigned int run;	/* frames in a row that ask for the other state */
	unsigned int since;	/* frames since the last change */
	unsigned int hold;	/* factor on day_dwell: 1, 2, 4, 8 */
	unsigned int eff, share;	/* last frame: share in 1/256 */
	unsigned int changes;
};

static inline unsigned int tx_isp_dn_decide_dist(unsigned int v, unsigned int ir)
{
	return v > ir ? v - ir : ir - v;
}

/* saturating a * b / c in 32 bit, c > 0 */
static inline unsigned int tx_isp_dn_decide_scale(unsigned int a, unsigned int b, unsigned int c)
{
	while (b && a > ~0U / b) {
		a >>= 1;
		c >>= 1;
		if (!c)
			return ~0U;
	}
	return a * b / c;
}

static inline unsigned int tx_isp_dn_decide_frame(struct tx_isp_dn_decide *st, const struct tx_isp_dn_decide_cfg *c,
		unsigned int ev, unsigned int luma, unsigned int zones, unsigned int rg, unsigned int bg,
		unsigned int ir_rg, unsigned int ir_bg)
{
	unsigned int d, vis, want, dwell, ref = c->luma_ref ? c->luma_ref : 1;

	if (!ir_rg && !ir_bg)
		ir_rg = ir_bg = 1024;
	/* luma above the reference is AE still settling or a bright target, not less light */
	st->eff = luma >= ref ? ev : tx_isp_dn_decide_scale(ev, ref, luma ? luma : 1);
	d = zones < c->min_zones ? 0 : tx_isp_dn_decide_dist(rg, ir_rg) + tx_isp_dn_decide_dist(bg, ir_bg);
	if (d >= c->vis_dist)
		st->share = 256;
	else
		st->share = d <= c->ir_tol ? 0 : ((d - c->ir_tol) << 8) / (c->vis_dist - c->ir_tol);
	vis = st->share ? tx_isp_dn_decide_scale(st->eff, 256, st->share) : ~0U;
	if (!st->known) {
		st->known = 1;
		st->hold = 1;
		st->since = c->back_frames;
		st->night = st->eff > c->night_ev;
		return st->night;
	}
	if (st->since < ~0U)
		st->since++;
	want = st->night;
	if (!st->night && st->eff > c->night_ev)
		want = 1;
	else if (st->night && (vis < c->day_ev || st->eff < c->day_ev / 64))
		want = 0;
	if (want == st->night) {
		st->run = 0;
		if (!st->night && st->since > c->back_frames)
			st->hold = 1;
		return st->night;
	}
	dwell = st->night ? c->day_dwell * st->hold : c->night_dwell;
	if (++st->run < dwell)
		return st->night;
	if (want)	/* back to night soon after a change to day */
		st->hold = st->changes && st->since < c->back_frames ? (st->hold < 8 ? st->hold * 2 : 8) : 1;
	st->night = want;
	st->run = 0;
	st->since = 0;
	st->changes++;
	return st->night;
}
#endif
