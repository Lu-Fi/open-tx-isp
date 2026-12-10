/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_awb_plus on T32 / T33 (openimp #1341, beyond vendor, default 0 = the bin word = vendor): awb_sat_weight
 * selects the saturation weighting of the AWB zone weights per frame instead of by the tuning bin, as T41
 * (t41_awb_plus_enter, tx_isp_t41_awb_plus.h).  1 = min / max, 2 = min / mean of R, G, B on RAW colour (the vendor
 * tisp_awb_sat_weight: t32_awb_sat_weight, T33 t33_awbL_sat_weight, both read par word 3438, 1 = max, other = mean,
 * and run for words 1 and 2 only).  The word is patched for the frame and restored before the lock is dropped, so
 * GetAwbAttr and the bin copy never see it.  The T41 modes 3 / 4 (white-balanced space) are not on T32 / T33.
 * awb_gw_fallback / awb_hold_last / awb_ev_blend are the T32 / T33 vendor path already (gray world on a failed CT
 * detection: t32_awb_ct_detect_fallback, hold of the last gains: t32_awb_lg_apply, EV blend of the inner / outer
 * weights: tx_isp_t32_awb.h at "ev_hi + span"): no switch, as on T41.
 */
#ifndef TX_ISP_T32_AWB_PLUS_H
#define TX_ISP_T32_AWB_PLUS_H
#include "tx_isp_t32_awb.h"

#define T32_AWB_SAT_MAX 2U

extern unsigned int awb_sat_weight;

/* returns 1 when the word was patched (call t32_awb_plus_leave with the same save), 0 = vendor, nothing touched */
static inline int t32_awb_plus_enter(struct t32_awb_par *par, unsigned int sel, u16 *save)
{
	if (sel == 0 || sel > T32_AWB_SAT_MAX)
		return 0;
	*save = par->sat_mode;
	par->sat_mode = (u16)sel;
	return 1;
}

static inline void t32_awb_plus_leave(struct t32_awb_par *par, int active, u16 save)
{
	if (active)
		par->sat_mode = save;
}

#endif
