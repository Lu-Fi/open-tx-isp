/* SPDX-License-Identifier: GPL-2.0 */
/*
 * openimp #2591 / #2593 (beyond vendor): a session that starts with the exposure of the last one (ae_session_keep) finds a
 * much brighter scene (the light came on in between).
 *
 * The stock step laws lower the exposure by a limited share per run (tiziano: at most ae_ev_step[0], 15 % in the bins,
 * because the error (mean - target) / mean ends at 1).  From a night exposure that is 40 and more white pictures.  Stock
 * never gets there: it starts from a short exposure and climbs.
 *
 * Here the first runs of such a session scale the exposure by target / mean.  The statistics are linear in the exposure
 * and end at the clip level, so the true mean is at least the measured one and this never ends below the target.  A
 * clipped mean says nothing about the distance: there another TX_ISP_AES_CLIP.  A cut that went too far is scaled back
 * the same way.  Then the stock law runs.  Pure state, no division: the caller scales by num / den.
 */
#ifndef TX_ISP_AE_START_H
#define TX_ISP_AE_START_H

#define TX_ISP_AES_CUTS	6U	/* scale steps per session start at most */
#define TX_ISP_AES_CLIP	2U	/* extra factor for a clipped mean */
#define TX_ISP_AES_PAUSE	5U	/* s: a session after a longer pause does not trust a night exposure */

struct tx_isp_ae_start {
	unsigned int armed;
	unsigned int wait;	/* runs until the statistics show the last exposure */
	unsigned int cuts;
	unsigned int probe;	/* the session started with this exposure, 0 = with the kept one */
	unsigned int kept;	/* and this is the kept one (lines x gain) */
	unsigned long off;	/* jiffies of the last stream-off */
	unsigned int live;	/* the sensor streams */
	unsigned int off_valid;
	unsigned int quick;	/* this session follows the last one after a short pause */
	unsigned int brief;	/* and kept a night exposure: the short one in case the picture is white */
	unsigned int black;	/* the short start saw nothing: the kept exposure is only taken back, never raised */
	unsigned int open;	/* the last session ended before its short start was judged: the exposure it held back */
};

enum { TX_ISP_AES_LAW, TX_ISP_AES_HOLD, TX_ISP_AES_SCALE };

static inline void tx_isp_ae_start_arm(struct tx_isp_ae_start *s, unsigned int wait)
{
	s->armed = 1;
	s->wait = wait;
	s->cuts = 0;
	s->probe = 0;
	s->brief = 0;
	s->black = 0;
}

/*
 * The sensor stops / starts to stream (now: jiffies).  A restart after a short pause most likely finds the same room: it
 * keeps the exact exposure, dark or lit.  Without a stream-off seen the pause counts as long.
 */
static inline void tx_isp_ae_start_off(struct tx_isp_ae_start *s, unsigned long now)
{
	if (!s->live)
		return;
	s->live = 0;
	s->open = s->armed && s->probe ? s->kept : 0;
	s->off = now;
	s->off_valid = 1;
}

static inline void tx_isp_ae_start_on(struct tx_isp_ae_start *s, unsigned long now, unsigned int hz)
{
	s->quick = s->off_valid && now - s->off <= (unsigned long)TX_ISP_AES_PAUSE * hz;
	s->off_valid = 0;
	s->live = 1;
}

/*
 * A night exposure (more than TX_ISP_AES_NIGHT x the longest integration time at gain 1) is not sent at the session
 * start after a longer pause: every picture until the first correction arrives would be white if the light came on, and a
 * clipped mean does not tell how far to go.  The session starts with lines x gain (1 or 2); its first statistics tell
 * which one fits.  After a short pause that exposure is only noted: the first cut goes to it if the picture is white
 * all over (tx_isp_ae_start_step).
 *
 * A session can end before the first statistics of its short start.  The driver's last exposure is the short one then: the
 * next session starts short again, whatever the pause, and its first statistics decide about the exposure held back.
 */
#ifndef TX_ISP_AES_NIGHT	/* T32 / T33 have their own */
#define TX_ISP_AES_NIGHT	8U
#endif
/*
 * What a black short start (mean 0 or 1) leads to.  0: the kept exposure, white if the room is only dim.  1: the exposure
 * for mean 1, never too bright; a dark room gets there in one or two more steps.
 */
#ifndef TX_ISP_AES_CLIMB
#define TX_ISP_AES_CLIMB	0
#endif

static inline int tx_isp_ae_start_probe(struct tx_isp_ae_start *s, unsigned int lines, unsigned int gain,
					unsigned int kept)
{
	unsigned int open = s->open;

	s->open = 0;
	if (open)
		kept = open;
	if (!s->armed || s->cuts || !lines || kept / TX_ISP_AES_NIGHT <= lines)
		return 0;
	s->kept = kept;
	if (s->quick && !open) {
		s->brief = lines * gain;
		return 0;
	}
	s->probe = lines * gain;
	return 1;
}

/* First AE run after a probe start: the exposure for this scene (lines x gain), the kept one if the room is still dark. */
static inline unsigned int tx_isp_ae_start_judge(struct tx_isp_ae_start *s, unsigned int mean, unsigned int target,
						 unsigned int clip, unsigned int wait)
{
	unsigned int ev;

	if (!mean)
		mean = 1;
	ev = s->probe * target / (mean >= clip ? mean * TX_ISP_AES_CLIP : mean);
	s->probe = 0;
	s->wait = wait;
	s->cuts = 1;
	if (!target || ev + ev / 2 >= s->kept) {
		s->cuts = TX_ISP_AES_CUTS;	/* no further step: the stock law goes on from it */
		return s->kept;
	}
	if (mean == 1 && !TX_ISP_AES_CLIMB) {	/* black, tells nothing more: the kept exposure, a white picture still takes it back */
		s->black = 1;
		return s->kept;
	}
	return ev ? ev : 1;
}

/*
 * One AE run.  over = the kept exposure is at least the longest one at gain 1, so not below the sensor's mode table: a
 * picture that is too bright during the first wait is too bright with the kept exposure as well.  clip = mean from which
 * the picture counts as clipped.  LAW: the stock step; HOLD: keep the exposure; SCALE: exposure x num / den.
 */
static inline int tx_isp_ae_start_step(struct tx_isp_ae_start *s, unsigned int mean, unsigned int target,
				       unsigned int clip, unsigned int over, unsigned int wait,
				       unsigned int *num, unsigned int *den)
{
	if (!s->armed)
		return TX_ISP_AES_LAW;
	if (!mean)
		mean = 1;
	if (s->wait) {
		s->wait--;
		if (s->cuts || !over || mean / 2 < target)
			return TX_ISP_AES_HOLD;
	}
	/* first look: 1.5 x the target; after a cut: 1.25 x to both sides */
	if (!target || s->cuts >= TX_ISP_AES_CUTS ||
	    (s->cuts && !s->black ? mean - mean / 5 <= target && mean + mean / 4 >= target : mean - mean / 3 <= target)) {
		s->armed = 0;
		return TX_ISP_AES_LAW;
	}
	s->black = 0;
	*num = target;
	*den = mean;
	if (mean >= clip) {
		*den *= TX_ISP_AES_CLIP;
		if (s->brief && !s->cuts && mean - mean / 8 >= clip && s->kept / *den * target > s->brief) {
			*num = s->brief;
			*den = s->kept;
		}
	} else if (mean < target / 8)
		*den = target / 8;
	s->cuts++;
	s->wait = wait;
	return TX_ISP_AES_SCALE;
}

#endif
