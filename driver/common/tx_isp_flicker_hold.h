/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_flicker_plus (openimp #1161), third part, default off: what to do when the lamp flickers and the scene needs less
 * than one flicker period of exposure.
 *
 * Stock decides this by the sensor file, whatever the light is: gain mode 0 (sc4336p, sc2336) takes the short exposure
 * and gets bands, gain mode 1 always stays at one period and overexposes, by any amount.  Here one period is held only
 * while the detector has seen flicker and the picture gets at most enter / 256 too bright; beyond that the stock split
 * stays (bands cost less than a washed-out picture).
 *
 * At one period there are no bands, so the detector goes quiet and cannot say whether the lamp still flickers.  After
 * `wait` runs the hold is opened for a look; flicker seen again within LOOK runs closes it and doubles the wait (up to
 * x8), so a room with mains light shows bands for about 2 s, rarer each time.
 * excess = brightness at one period / target in Q8 (first node x luma / (EV x target)).
 */
#ifndef TX_ISP_FLICKER_HOLD_H
#define TX_ISP_FLICKER_HOLD_H

#define TX_ISP_FLK_HOLD_ENTER	384U	/* 1.5: about half a stop */
#define TX_ISP_FLK_HOLD_LOOK	250U
#define TX_ISP_FLK_HOLD_WAIT	1500U

struct tx_isp_flicker_hold {
	unsigned int on;	/* hold one period in this run */
	unsigned int run;	/* runs since the last change */
	unsigned int factor;	/* on wait: 1, 2, 4, 8 */
	unsigned int known;	/* runs for which the last sighting still counts */
	unsigned int excess;	/* read-only figures */
	unsigned int holds, looks, left;
};

static inline unsigned int tx_isp_flicker_excess(unsigned int first, unsigned int ev_lines, unsigned int luma,
		unsigned int target)
{
	unsigned int need;

	if (!luma || !first || !target)
		return 0;
	while (ev_lines > 0xffffU) {	/* far above one period: the result only has to stay small */
		ev_lines >>= 1;
		first >>= 1;
	}
	need = ((ev_lines * (target & 0xffffU)) + luma / 2) / luma;
	if (!need)
		return ~0U;
	return first > 0xffffU ? ~0U : (first << 8) / need;
}

/* one AE run; seen = detector flag.  Returns 1 when the state changed (the exposure must be split again). */
static inline int tx_isp_flicker_hold_step(struct tx_isp_flicker_hold *h, int enabled, int seen, unsigned int excess,
		unsigned int enter, unsigned int wait)
{
	unsigned int was = h->on, leave = enter + enter / 6;	/* 1.75 for 1.5 */

	if (!enabled) {
		h->on = h->run = h->factor = h->known = 0;
		return was;
	}
	if (!h->factor)
		h->factor = 1;
	if (h->run < ~0U)
		h->run++;
	if (seen)
		h->known = wait;
	else if (!h->on && h->known)
		h->known--;
	h->excess = excess;
	if (h->on) {
		if (excess <= 256U) {			/* one period or more is needed anyway: the stock nodes do it */
			h->on = 0;
			h->known = wait;
		} else if (excess > leave) {
			h->on = 0;
			h->known = wait;
			h->left++;
		} else if (h->run >= wait * h->factor) {
			h->on = 0;			/* look */
			h->known = 0;
			h->looks++;
		}
	} else if (h->known && excess > 256U && excess <= enter) {
		if (h->looks && seen && h->run <= TX_ISP_FLK_HOLD_LOOK)
			h->factor = h->factor < 8 ? h->factor * 2 : 8;
		else if (seen)
			h->factor = 1;
		h->on = 1;
		h->holds++;
	}
	if (h->on != was)
		h->run = 0;
	return h->on != was;
}
#endif
