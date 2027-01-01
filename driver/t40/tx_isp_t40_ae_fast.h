/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_ae_plus ae_speed=4 on the T40 (openimp #1127 / #1158, OIMP Plus, beyond vendor, default off).
 *
 * The stock step (tisp_ae_long_tune2 0x35b58) scales the newest exposure by a luma that belongs to the exposure decided
 * three AE runs ago, so it has to stay small: after a lamp goes on, the last stop takes 2 s at the minimum step.
 * Here a large light change starts an attack: every run computes the exposure at which the picture the statistics show
 * would sit on the target (its own exposure x target / luma) and goes there, at most 0.5..1.5 x per run.  While the
 * picture is more than three times (twice) too bright it stops 1/2 (1/8) above that: the bin's highlight term (tisp_ae_long_alogrithm)
 * overstates such a luma, and the exact exposure would be a dark dip.  When the picture is on the target the stock law
 * goes on, stable.
 *
 * Which exposure the picture has is a matter of the loop delay, and one run too few is up to 33 % too dark.  So
 * the delay is not trusted: the target is an interval over the exposures of T40_AEF_SPAN runs
 * (one run less to two more than the bank says), the step goes to its near end and stands still inside it.  Every
 * attack measures the delay (luma over exposure changes least with the right one).  A step to a shorter exposure uses it as
 * soon as it is clear, in the same attack only: the light box saw a step down swing by 16 % with the delay of the step up.
 *
 * Everything else (small errors, noise, a mains beat) is the stock law with the stock words:
 *   start: error > 1/4 in two runs in a row, budget of three attacks, one more every T40_AEF_COST runs (television light);
 *   end:   on the target with the statistics caught up, at the limit of the exposure, or after T40_AEF_MAX runs.
 */
#ifndef TX_ISP_T40_AE_FAST_H
#define TX_ISP_T40_AE_FAST_H

#define T40_AEF_HIST	8U
#define T40_AEF_SPAN	4U	/* loop delays considered */
#define T40_AEF_COST	100U	/* AE runs that pay for one attack */
#define T40_AEF_BUDGET	300U
#define T40_AEF_MAX	40U	/* longest attack, AE runs */

struct t40_ae_fast {
	uint32_t ev[T40_AEF_HIST];	/* exposure at the start of the last runs, [0] = this run (Q10) */
	uint32_t n;			/* valid entries */
	uint32_t run;			/* run of the attack, 0 = none */
	uint32_t cut;			/* 1: the attack started towards a shorter exposure (a lamp went on) */
	uint32_t conf;			/* runs in a row with a large error */
	uint32_t used;			/* spent budget (0 = full, so a zeroed state is ready) */
	uint32_t attacks;		/* diagnostic */
	uint32_t luma;			/* luma of the last run */
	uint32_t err[T40_AEF_SPAN];	/* change of luma / exposure in this attack, per delay */
	uint32_t delay;			/* measured loop delay in runs, 0 = not known */
	uint32_t want;			/* exposure the last attack run asked for */
	uint32_t pin;			/* exposure that did not follow (its limit) */
};

/* out of line, called from several places: inlined, each copy takes 2-3 KB (openimp #2505) */
static __attribute__((__noinline__)) uint32_t t40_aef_stock(const struct t40_aet_bank *p, const uint32_t *evl, const uint32_t *tgl,
							struct t40_aet_tune *st, uint32_t ev, uint32_t luma, const uint32_t *band)
{
	return t40_aet_tune2(p, evl, tgl, st, ev, luma, band);
}

/* exposure (Q10) at which the frame taken with eff would have the luma of the target; *tgt = that target */
static __attribute__((__noinline__)) uint32_t t40_aef_aim(const uint32_t *evl, const uint32_t *tgl, uint32_t eff, uint32_t luma, uint32_t *tgt)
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

/* the loop delay (runs) with the smallest error, 0 = no clear winner; first = delay of err[0], least = error the others need */
static inline uint32_t t40_aef_measure(const uint32_t *err, uint32_t first, uint32_t least)
{
	uint32_t i, b = 0, second = 0xffffffffU;

	for (i = 1; i < T40_AEF_SPAN; i++)
		if (err[i] < err[b])
			b = i;
	for (i = 0; i < T40_AEF_SPAN; i++)
		if (i != b && err[i] < second)
			second = err[i];
	if (second <= least)
		return 0U;
	return second / (least ? 2U : 3U) > (least ? err[b] : err[b] / 2U) ? first + b : 0U;
}

/*
 * One AE run, in place of t40_aet_tune2 (same arguments and result); lag = AE runs between a decided exposure and the
 * statistics that show it, minus one (the bank depth mp48[10], 2 on sc830ai).
 */
static inline uint32_t t40_ae_fast_step(struct t40_ae_fast *f, const struct t40_aet_bank *p, const uint32_t *evl,
					const uint32_t *tgl, struct t40_aet_tune *st, uint32_t ev, uint32_t luma,
					const uint32_t *band, uint32_t lag)
{
	uint32_t lo, hi, aim, tgt = 0, d, s, i, first, last, prev = f->luma;
	uint64_t r;

	for (i = T40_AEF_HIST - 1U; i; i--)
		f->ev[i] = f->ev[i - 1U];
	f->ev[0] = ev;
	f->luma = luma;
	if (f->n < T40_AEF_HIST)
		f->n++;
	if (f->used)
		f->used--;
	first = lag ? lag - 1U : 0U;
	if (first > T40_AEF_HIST - T40_AEF_SPAN - 1U)
		first = T40_AEF_HIST - T40_AEF_SPAN - 1U;
	if (st->refresh == 1U || first + T40_AEF_SPAN >= f->n || !luma || ev < 1024U) {
		f->run = 0;	/* new bank / target, or no history: stock run */
		f->conf = 0;
		return t40_aef_stock(p, evl, tgl, st, ev, luma, band);
	}
	if (f->run)
		for (i = 0; i < T40_AEF_SPAN; i++) {
			uint64_t a = (uint64_t)luma * f->ev[first + i + 1U], b = (uint64_t)prev * f->ev[first + i];

			d = (uint32_t)t40_aet_div64(a > b ? a - b : b - a, ((a > b ? a : b) >> 10) + 1U);
			f->err[i] += d;
		}
	last = first + T40_AEF_SPAN - 1U;
	if (f->run && f->cut && luma < 230U) {
		i = t40_aef_measure(f->err, 1U, 60U);
		if (i)	/* this very attack shows the delay: no need to wait for the others */
			first = last = first + i - 1U;
	}
	lo = hi = f->ev[first];
	for (i = first + 1U; i <= last; i++) {
		lo = f->ev[i] < lo ? f->ev[i] : lo;
		hi = f->ev[i] > hi ? f->ev[i] : hi;
	}
	aim = t40_aef_aim(evl, tgl, lo, luma, &tgt);
	if (aim < ev) {
		if (hi != lo)
			aim = t40_aef_aim(evl, tgl, hi, luma, &tgt);
		if (luma > 2U * tgt)	/* the highlight term overstates a bright luma by up to 1.4: no dark dip */
			aim += luma > 3U * tgt || !f->run || !f->cut ? aim / 2U : aim / 8U;
		if (aim > ev)
			aim = ev;
	}
	d = aim > ev ? aim - ev : ev - aim;
	if (!f->run) {
		if (f->pin != ev)
			f->pin = 0;
		f->conf = !f->pin && d > (aim > ev ? aim : ev) / 4U ? f->conf + 1U : 0;
		if (f->conf < 2U || f->used > T40_AEF_BUDGET - T40_AEF_COST)
			return t40_aef_stock(p, evl, tgl, st, ev, luma, band);
		f->used += T40_AEF_COST;
		f->conf = 0;
		f->attacks++;
		f->cut = aim < ev;
		for (i = 0; i < T40_AEF_SPAN; i++)
			f->err[i] = 0;
	} else if (f->ev[1] == ev && (f->want > ev ? f->want - ev : ev - f->want) > ev / 16U) {
		f->pin = ev;	/* the exposure is at its limit: not an attack, and none until it moves */
		f->used -= f->used < T40_AEF_COST ? f->used : T40_AEF_COST;
		f->run = 0;
		return t40_aef_stock(p, evl, tgl, st, ev, luma, band);
	}
	if (++f->run > T40_AEF_MAX) {
		f->run = 0;
		return t40_aef_stock(p, evl, tgl, st, ev, luma, band);
	}
	f->want = ev;
	for (i = 0; i < 14U; i++)
		st->lh[i] = st->lh[i + 1U];
	st->lh[14] = luma;
	st->stable = 0;
	st->ftune = 0;
	if (lo == ev && hi == ev && (d <= ev / 48U || (tgt <= luma + 1U && luma <= tgt + 1U))) {
		st->stable = 1;		/* arrived: hold like the stock law */
		st->tgt = tgt;
		f->run = 0;
		s = t40_aef_measure(f->err, lag ? lag : 1U, 0U);
		if (s)
			f->delay = !f->delay || f->delay == s ? s : 0U;	/* two measurements that differ: not known */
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
	f->want = r < 1024U ? 1024U : (uint32_t)r;
	return f->want;
}

#endif /* TX_ISP_T40_AE_FAST_H */
