/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_ae_plus ae_speed=4 on the T40 (openimp #1127 / #1158, OIMP Plus, beyond vendor, default off).
 *
 * The stock step (tisp_ae_long_tune2 0x35b58) scales the newest exposure by a luma that belongs to the exposure decided
 * three AE runs ago, so it has to stay small: after a lamp goes on, the last stop takes 2 s at the minimum step.
 * Here a large light change starts an attack: every run computes the exposure at which the picture the statistics show
 * would sit on the target (its own exposure x target / luma) and goes there, at most 0.5..1.5 x per run.  While the
 * picture is more than twice too bright it stops half above that: the bin's highlight term (tisp_ae_long_alogrithm)
 * overstates such a luma, and the exact exposure would be a dark dip.  When the picture is on the target the stock law
 * goes on, stable.
 * Everything else (small errors, noise, a mains beat) is the stock law with the stock words:
 *   start: error > 1/4 in two runs in a row, budget of three attacks, one more every T40_AEF_COST runs (television light);
 *   end:   on the target with the statistics caught up, or after T40_AEF_MAX runs.
 */
#ifndef TX_ISP_T40_AE_FAST_H
#define TX_ISP_T40_AE_FAST_H

#define T40_AEF_HIST	8U
#define T40_AEF_COST	100U	/* AE runs that pay for one attack */
#define T40_AEF_BUDGET	300U
#define T40_AEF_MAX	40U	/* longest attack, AE runs */

struct t40_ae_fast {
	uint32_t ev[T40_AEF_HIST];	/* exposure at the start of the last runs, [0] = this run (Q10) */
	uint32_t n;			/* valid entries */
	uint32_t run;			/* run of the attack, 0 = none */
	uint32_t conf;			/* runs in a row with a large error */
	uint32_t used;			/* spent budget (0 = full, so a zeroed state is ready) */
	uint32_t attacks;		/* diagnostic */
};

/* exposure (Q10) at which the frame taken with eff would have the luma of the target; *tgt = that target */
static inline uint32_t t40_aef_aim(const uint32_t *evl, const uint32_t *tgl, uint32_t eff, uint32_t luma, uint32_t *tgt)
{
	uint32_t t = t40_ae_long_target(eff, evl, tgl, T40_AET_Q) & 0xffffU, i;
	uint64_t aim = eff;

	for (i = 0; i < 3U; i++) {
		aim = t40_aet_div64((uint64_t)eff * t, (uint64_t)luma);
		if (aim > 0xffffffffULL)
			aim = 0xffffffffULL;
		if (aim < 1024U)
			aim = 1024U;
		*tgt = t;
		t = t40_ae_long_target((uint32_t)aim, evl, tgl, T40_AET_Q) & 0xffffU;
	}
	return (uint32_t)aim;
}

/*
 * One AE run, in place of t40_aet_tune2 (same arguments and result); lag = AE runs between a decided exposure and the
 * statistics that show it, minus one (the bank depth mp48[10], 2 on sc830ai).
 */
static inline uint32_t t40_ae_fast_step(struct t40_ae_fast *f, const struct t40_aet_bank *p, const uint32_t *evl,
					const uint32_t *tgl, struct t40_aet_tune *st, uint32_t ev, uint32_t luma,
					const uint32_t *band, uint32_t lag)
{
	uint32_t eff, aim, tgt = 0, d, s, i;
	uint64_t r;

	for (i = T40_AEF_HIST - 1U; i; i--)
		f->ev[i] = f->ev[i - 1U];
	f->ev[0] = ev;
	if (f->n < T40_AEF_HIST)
		f->n++;
	if (f->used)
		f->used--;
	if (lag >= T40_AEF_HIST)
		lag = T40_AEF_HIST - 1U;
	if (st->refresh == 1U || lag >= f->n || !luma || ev < 1024U) {	/* new bank / target, or no history: stock run */
		f->run = 0;
		f->conf = 0;
		return t40_aet_tune2(p, evl, tgl, st, ev, luma, band);
	}
	eff = f->ev[lag];
	aim = t40_aef_aim(evl, tgl, eff, luma, &tgt);
	if (aim < ev && luma > 2U * tgt)	/* the highlight term overstates a bright luma by up to 1.4: no dark dip */
		aim += aim / 2U;
	d = aim > ev ? aim - ev : ev - aim;
	if (!f->run) {
		f->conf = d > (aim > ev ? aim : ev) / 4U ? f->conf + 1U : 0;
		if (f->conf < 2U || f->used > T40_AEF_BUDGET - T40_AEF_COST)
			return t40_aet_tune2(p, evl, tgl, st, ev, luma, band);
		f->used += T40_AEF_COST;
		f->conf = 0;
		f->attacks++;
	}
	if (++f->run > T40_AEF_MAX) {
		f->run = 0;
		return t40_aet_tune2(p, evl, tgl, st, ev, luma, band);
	}
	for (i = 0; i < 14U; i++)
		st->lh[i] = st->lh[i + 1U];
	st->lh[14] = luma;
	st->stable = 0;
	st->ftune = 0;
	if (eff == ev && (d <= ev / 48U || (tgt <= luma + 1U && luma <= tgt + 1U))) {	/* arrived: hold like the stock law */
		st->stable = 1;
		st->tgt = tgt;
		f->run = 0;
		return ev;
	}
	if (d <= ev / 48U)
		return ev;	/* wait for the statistics */
	s = d > ev / 4U ? d - ev / 8U : d / 2U;		/* the last quarter in halves */
	if (s < ev / 256U)
		s = ev / 256U;
	if (aim > ev) {
		r = (uint64_t)ev + s;
		if (r > (uint64_t)ev + ev / 2U)
			r = (uint64_t)ev + ev / 2U;
		if (r > 0xffffffffULL)
			r = 0xffffffffULL;
	} else {
		r = ev - s;
		if (r < ev / 2U)
			r = ev / 2U;
	}
	return r < 1024U ? 1024U : (uint32_t)r;
}

#endif /* TX_ISP_T40_AE_FAST_H */
