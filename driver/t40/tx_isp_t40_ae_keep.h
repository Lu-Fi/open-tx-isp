/* SPDX-License-Identifier: GPL-2.0 */
/*
 * openimp #2533 (beyond vendor): a new session starts with the exposure the last one ended with.  Pure state, host-tested
 * (tests/t40_ae_session_2533.py).
 *
 * The AE state (IT / analog index / ISP dgain) outlives the session, the sensor does not: its stream on writes the mode
 * table again.  The AE took the pictures of the table for its own exposure, stepped away from a right value and climbed
 * back.  Now the sensor gets the AE's exposure at the stream on and the AE waits until the statistics show it.
 */
#ifndef TX_ISP_T40_AE_KEEP_H
#define TX_ISP_T40_AE_KEEP_H

#define T40_AEK_HOLD	4U	/* AE statistics frames until the new exposure shows */
#define T40_AEK_START_IT 1919U	/* exposure of the first start after insmod */

struct t40_ae_keep {
	uint32_t w, h, lps;	/* picture size, sensor lines per second at the last session start */
	uint32_t ran;		/* the AE stepped in this session */
	uint32_t hold, irqs, passes;
	uint32_t judge;		/* 1: the first step after the hold checks for a much brighter scene, 2: after the restart, 3: night start */
	uint32_t kept;		/* night start: the EV (Q10) that was held back */
	bool open;		/* the last session ended before its night start was judged: kept still counts */
	unsigned long off;	/* jiffies of the last stream-off */
	bool off_valid;
};

/*
 * Session start: true = same sensor mode as the last session, and its AE ran or it still waited with a kept exposure
 * (openimp #2630).  Remembers the new mode.
 */
static inline bool t40_ae_keep_start(struct t40_ae_keep *k, uint32_t w, uint32_t h, uint32_t lps, uint32_t irqs, bool on)
{
	uint32_t d = lps > k->lps ? lps - k->lps : k->lps - lps;
	bool same = (k->ran || k->judge) && lps && w == k->w && h == k->h && d <= lps / 64U;

	k->open = on && same && !k->ran && k->judge == 3U;
	k->w = w;
	k->h = h;
	k->lps = lps;
	k->ran = 0;
	k->hold = on && same ? T40_AEK_HOLD : 0U;
	k->judge = on && same;
	k->irqs = irqs;
	k->passes = 0;
	return on && same;
}

/*
 * openimp #2591, as on the other SoCs: a night exposure (ev, Q10, more than T40_AEK_NIGHT x lines at gain 1) is not sent after a
 * pause of more than T40_AEK_PAUSE s, the light may be on by now.  True: start with lines at gain 1, the first statistics tell
 * which exposure fits (t40_ae_keep_night_ev).  A shorter pause most likely finds the same room and keeps the exact exposure.
 */
#define T40_AEK_PAUSE	5UL
#define T40_AEK_NIGHT	8U
static inline bool t40_ae_keep_night(struct t40_ae_keep *k, unsigned long now, unsigned long hz, uint32_t lines, uint32_t ev)
{
	bool quick = k->off_valid && now - k->off <= T40_AEK_PAUSE * hz;

	k->off_valid = false;
	if (k->open) {	/* ev is the short start: start short again */
		k->open = false;
		quick = false;
		ev = k->kept;
	}
	if (quick || !lines || (ev >> 10) / T40_AEK_NIGHT <= lines)
		return false;
	k->judge = 3;
	k->kept = ev;
	return true;
}

/* The exposure after a night start: for this scene, or the one held back if the room is still (nearly) as dark. */
static inline uint32_t t40_ae_keep_night_ev(const struct t40_ae_keep *k, uint32_t ev0, uint32_t luma, uint32_t target)
{
	uint64_t need = (uint64_t)ev0 * target;	/* EV x luma */

	/* a black picture tells nothing more */
	if (luma <= 1U || !target || need + need / 2U >= (uint64_t)k->kept * luma)
		return k->kept;
	need = div64_u64(need, luma);
	return need > 1024U ? (uint32_t)need : 1024U;
}

/* One AE pass: true = wait.  Without statistics interrupts the pass count ends the hold. */
static inline bool t40_ae_keep_wait(struct t40_ae_keep *k, uint32_t irqs)
{
	if (!k->hold)
		return false;
	if (irqs != k->irqs) {
		k->irqs = irqs;
		k->hold--;
	} else if (++k->passes >= 4U * T40_AEK_HOLD) {
		k->hold = 0;
	}
	return true;
}

/*
 * First step after the hold.  The light came on since the last session (luma at least 3x the target, both linear in the
 * exposure): the step law needs seconds from a night exposure, so take the start exposure (T40_AEK_RESTART), wait again and
 * then go straight to the exposure of the target (T40_AEK_JUMP); both wait for their pictures.
 */
enum { T40_AEK_STEP, T40_AEK_RESTART, T40_AEK_JUMP, T40_AEK_DAWN };	/* DAWN: t40_ae_keep_night_ev() */
static inline int t40_ae_keep_judge(struct t40_ae_keep *k, uint32_t luma, uint32_t target, uint32_t *it, uint32_t *again,
				    uint32_t *dgain)
{
	uint32_t judge = k->judge;

	k->judge = 0;
	if (judge == 3U) {
		k->hold = T40_AEK_HOLD;
		k->passes = 0;
		k->judge = 2;	/* still too bright (clipped before): once more */
		return T40_AEK_DAWN;
	}
	if (!judge || !target || (judge == 2U ? luma - luma / 5U : luma / 3U) < target)
		return T40_AEK_STEP;
	k->hold = T40_AEK_HOLD;
	k->passes = 0;
	if (judge == 2U || (*it <= T40_AEK_START_IT && !*again && *dgain <= 1024U))
		return T40_AEK_JUMP;
	if (*it > T40_AEK_START_IT)
		*it = T40_AEK_START_IT;
	*again = 0;
	*dgain = 1024U;
	k->judge = 2;
	return T40_AEK_RESTART;
}

/*
 * Tone curve at a session start: the ADR rate limit (OEM soft[35]) starts from the identity curve in every session and
 * needs about 100 frames, the picture brightens all that time.  While the AE settles the curve follows at once; then
 * T40_AEK_TONE_TAIL more passes, at most T40_AEK_TONE.  One call per ADR pass; true = no rate limit in this pass.
 */
#define T40_AEK_TONE		60U
#define T40_AEK_TONE_TAIL	3U
static inline bool t40_ae_keep_tone(uint32_t *left, bool settled)
{
	if (!*left)
		return false;
	if (settled && *left > T40_AEK_TONE_TAIL)
		*left = T40_AEK_TONE_TAIL;
	--*left;
	return true;
}

#endif
