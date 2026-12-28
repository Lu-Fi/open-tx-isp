/* SPDX-License-Identifier: GPL-2.0 */
/*
 * openimp #2533 (beyond vendor): a new session starts with the exposure the last one ended with.  Pure state, host-tested
 * (tests/t21_ae_session_2533.py).  Exposure words as in the stock _ae_result: { -, ISP digital gain, lines, analog gain }.
 */
#ifndef TX_ISP_T21_AE_KEEP_H
#define TX_ISP_T21_AE_KEEP_H

#define T21_AEK_HOLD	4U	/* statistics frames until a new exposure shows */

struct t21_ae_keep {
	u32 w, h, lps;		/* picture size, sensor lines per second at the last session start */
	u32 res[4];		/* last automatic exposure; lines 0 = none */
};

/* Session start: true = same sensor mode as the last session and its AE ran.  Remembers the new mode. */
static inline bool t21_ae_keep_start(struct t21_ae_keep *k, u32 w, u32 h, u32 lps, bool on)
{
	u32 d = lps > k->lps ? lps - k->lps : k->lps - lps;
	bool same = k->res[2] && k->res[3] && k->res[1] && lps && w == k->w && h == k->h && d <= lps / 64;

	if (!same)
		k->res[2] = 0;
	k->w = w;
	k->h = h;
	k->lps = lps;
	return on && same;
}

/* the kept exposure inside the limits of this session */
static inline void t21_ae_keep_load(const struct t21_ae_keep *k, u32 *res, u32 max_it, u32 max_ag, u32 max_dg)
{
	res[1] = min(k->res[1], max_dg);
	res[2] = min(k->res[2], max_it);
	res[3] = min(k->res[3], max_ag);
}

#endif
