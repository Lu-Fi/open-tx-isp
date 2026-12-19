/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_gamma_plus on T33 (openimp #1581, beyond vendor, default = vendor): the T32 / T10 / T20 / T30 EV gamma
 * strength law (common tx_isp_gamma_plus.h, parameters gamma_ev_knot / gamma_ev_str / gamma_ev_fixed of the shared
 * unit tx_isp_t32_gamma_plus.c) on the T33 vendor gamma block (tx_isp_t33_gammav.h).  Same rule as T32
 * (t32_gamma_plus_update): while all strengths are 255 and no plus strength is in the registers, nothing here
 * runs and the vendor tisp_gamma_ev_update (t33_gv_ev_update) is called.  Armed, the strength byte cp[0] comes
 * from the plus law instead of tisp_gamma_interp_by_ev; curve, strength transform and LUT write are the vendor's.
 * A bin switch (tisp_gamma_switch_para) or the vendor path may leave its own strength in cp[0]: the next EV event
 * puts the plus strength back (cp[0] != cur), unless a user curve stopped the law (fixed).
 */
#ifndef TX_ISP_T33_GAMMA_PLUS_H
#define TX_ISP_T33_GAMMA_PLUS_H
#include "../common/tx_isp_gamma_plus.h"
#include "tx_isp_t33_gammav.h"

extern unsigned int t32_gamma_ev_knot[TX_ISP_GAMMA_PLUS_KNOTS], t32_gamma_ev_str[TX_ISP_GAMMA_PLUS_KNOTS];
extern struct tx_isp_gamma_plus t32_gamma_plus_st;

/* the plus law is armed: a strength below 255 is asked for, or one is still in the registers (= t32_gamma_plus_armed) */
static inline int t33_gamma_plus_armed(const struct tx_isp_gamma_plus *p, const unsigned int *str)
{
	unsigned int i;

	for (i = 0; i < TX_ISP_GAMMA_PLUS_KNOTS; i++)
		if (str[i] != 255)
			return 1;
	return p->set && p->cur != 255;
}

/*
 * tisp_gamma_ev_update with the plus law.  Returns 2 when not armed (the caller runs t33_gv_ev_update), else as
 * t33_gv_ev_update: 0 written (transform, LUT, *refresh), 1 unchanged.
 */
static inline int t33_gamma_plus_ev_update(u32 ch, unsigned long *g, u8 *tab, u32 lo, u32 hi, u8 cfg,
					   t33_gv_wr_fn wr, t33_gv_dma_fn dma, u8 *refresh,
					   struct tx_isp_gamma_plus *p, const unsigned int *knot, const unsigned int *str)
{
	u32 *ip = (u32 *)(void *)T33_GV_P(g, 2);
	u8 *cp = T33_GV_P(g, 1);

	if (!t33_gamma_plus_armed(p, str))
		return 2;
	if (hi > 0x100 || (hi == 0x100 && lo)) {	/* the vendor limit of tisp_gamma_ev_update */
		lo = 0;
		hi = 0x100;
	}
	ip[0] = lo;	/* the EV point as tisp_gamma_interp_by_ev keeps it (switch_para, api_set mode 0) */
	ip[1] = hi;
	t33_gv_update_curve(g, tab, lo, hi);
	if (!tx_isp_gamma_plus_ev(p, knot, str, lo, hi) && (p->fixed || !p->set || cp[0] == (u8)p->cur))
		return 1;
	cp[0] = (u8)p->cur;
	t33_gv_transform(g, tab);
	t33_gv_write_lut(ch, g, cfg, wr);
	*refresh = dma(T33_MOD_GAMMA) ? 2 : 1;
	return 0;
}
#endif
