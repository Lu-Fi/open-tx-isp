/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_gamma_plus on T32 (openimp #1341, beyond vendor, default = vendor): the EV gamma strength law of the
 * common T10 / T20 / T30 core (gamma_ev_knot / gamma_ev_str / gamma_ev_fixed) in place of the bin's knots.
 * Same strength transform as the vendor (t32_gamma_transform = tisp_gamma_strength_transform), so only the
 * strength byte gs[0] differs.  While all strengths are 255 and no law ran, nothing here runs and the vendor
 * tisp_gamma_ev_update (t32_gamma_ev_update) is called.
 */
#ifndef TX_ISP_T32_GAMMA_PLUS_H
#define TX_ISP_T32_GAMMA_PLUS_H
#include "../common/tx_isp_gamma_plus.h"
#include "tx_isp_t32_gamma.h"

extern unsigned int t32_gamma_ev_knot[TX_ISP_GAMMA_PLUS_KNOTS], t32_gamma_ev_str[TX_ISP_GAMMA_PLUS_KNOTS];
extern struct tx_isp_gamma_plus t32_gamma_plus_st;

/* the plus law is armed: a strength below 255 is asked for, or one is still in the registers */
static inline int t32_gamma_plus_armed(const struct tx_isp_gamma_plus *p, const unsigned int *str)
{
	unsigned int i;

	for (i = 0; i < TX_ISP_GAMMA_PLUS_KNOTS; i++)
		if (str[i] != 255)
			return 1;
	return p->set && p->cur != 255;
}

/* returns 1 when the plus law handled the event (the vendor update must not run), 0 = vendor path */
static inline int t32_gamma_plus_update(struct t32_gamma *st, struct tx_isp_gamma_plus *p, const unsigned int *knot,
					const unsigned int *str, u32 lo, u32 hi)
{
	if (!t32_gamma_plus_armed(p, str))
		return 0;
	if (hi > 256 || (hi == 256 && lo != 0)) {	/* the vendor limit of tisp_gamma_ev_update */
		lo = 0;
		hi = 256;
	}
	if (tx_isp_gamma_plus_ev(p, knot, str, lo, hi)) {
		t32_gamma_update_curve(st, lo, hi);
		st->gs[0] = (u8)p->cur;
		t32_gamma_transform(st);
		st->pending++;
	}
	return 1;
}
#endif
