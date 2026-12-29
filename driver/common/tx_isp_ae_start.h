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

struct tx_isp_ae_start {
	unsigned int armed;
	unsigned int wait;	/* runs until the statistics show the last exposure */
	unsigned int cuts;
	unsigned int probe;	/* the session started with this exposure, 0 = with the kept one */
	unsigned int kept;	/* and this is the kept one (lines x gain) */
};

enum { TX_ISP_AES_LAW, TX_ISP_AES_HOLD, TX_ISP_AES_SCALE };

static inline void tx_isp_ae_start_arm(struct tx_isp_ae_start *s, unsigned int wait)
{
	s->armed = 1;
	s->wait = wait;
	s->cuts = 0;
	s->probe = 0;
}

/*
 * A night exposure (more than TX_ISP_AES_NIGHT x the longest integration time at gain 1) is not sent at the session
 * start: every picture until the first correction arrives would be white if the light came on, and a clipped mean does
 * not tell how far to go.  The session starts with lines x gain (1 or 2); its first statistics tell which one fits.
 */
#define TX_ISP_AES_NIGHT	8U

static inline int tx_isp_ae_start_probe(struct tx_isp_ae_start *s, unsigned int lines, unsigned int gain,
					unsigned int kept)
{
	if (!s->armed || s->cuts || !lines || kept / TX_ISP_AES_NIGHT <= lines)
		return 0;
	s->probe = lines * gain;
	s->kept = kept;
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
	if (!target || mean == 1 || ev + ev / 2 >= s->kept) {	/* 1: black, tells nothing more */
		s->cuts = TX_ISP_AES_CUTS;	/* no further step: the stock law goes on from it */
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
	    (s->cuts ? mean - mean / 5 <= target && mean + mean / 4 >= target : mean - mean / 3 <= target)) {
		s->armed = 0;
		return TX_ISP_AES_LAW;
	}
	*num = target;
	*den = mean;
	if (mean >= clip)
		*den *= TX_ISP_AES_CLIP;
	else if (mean < target / 8)
		*den = target / 8;
	s->cuts++;
	s->wait = wait;
	return TX_ISP_AES_SCALE;
}

#endif
