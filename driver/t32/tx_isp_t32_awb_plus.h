/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_awb_plus on T32 / T33 (openimp #1341, beyond vendor, default 0 = the bin word = vendor): awb_sat_weight
 * selects the saturation weighting of the AWB zone weights per frame instead of by the tuning bin, as T41
 * (t41_awb_plus_enter, tx_isp_t41_awb_plus.h).  1 = min / max, 2 = min / mean of R, G, B on RAW colour (the vendor
 * tisp_awb_sat_weight: t32_awb_sat_weight, T33 t33_awbL_sat_weight, both read par word 3438, 1 = max, other = mean,
 * and run for words 1 and 2 only).  The word is patched for the frame and restored before the lock is dropped, so
 * GetAwbAttr and the bin copy never see it.  T32 also has the T41 modes 3 / 4 (white-balanced space) and 5 (off),
 * see t32_awb_plus_enter_wb; T33 has 1 .. 4 (t33_awb_plus_enter).
 * awb_gw_fallback / awb_hold_last / awb_ev_blend are the T32 / T33 vendor path already (gray world on a failed CT
 * detection: t32_awb_ct_detect_fallback, hold of the last gains: t32_awb_lg_apply, EV blend of the inner / outer
 * weights: tx_isp_t32_awb.h at "ev_hi + span"): no switch, as on T41.
 */
#ifndef TX_ISP_T32_AWB_PLUS_H
#define TX_ISP_T32_AWB_PLUS_H
#include "tx_isp_t32_awb.h"

#define T32_AWB_SAT_MAX 2U

extern unsigned int awb_sat_weight, awb_recover, awb_recover_fired;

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

/*
 * T32 (openimp #1341, beyond vendor): awb_sat_weight 1 / 2 as above (RAW colour, the vendor rule), 3 / 4 the same
 * rules in white-balanced space (t32_awb_sat_weight_wb: R / B times the applied gains, 64 bit), 5 = no saturation
 * weighting for the frame (word 0).  The PRJ007 gc4653 bin already has word 3438 = 2: there OFF = 2 (no-op), and
 * 5 is the only way to switch the bin's weighting off.  T33: t33_awb_plus_enter (1 .. 4).
 */
#define T32_AWB_SAT_MAX_WB 5U

static inline int t32_awb_plus_enter_wb(struct t32_awb_par *par, unsigned int sel, u16 *save, unsigned int *wb)
{
	*wb = 0;
	if (sel == 0 || sel > T32_AWB_SAT_MAX_WB)
		return 0;
	*save = par->sat_mode;
	par->sat_mode = (u16)(sel == 5 ? 0 : sel > 2 ? sel - 2 : sel);
	*wb = sel == 3 || sel == 4;
	return 1;
}

static inline void t32_awb_plus_leave_wb(struct t32_awb_par *par, int active, u16 save, unsigned int *wb)
{
	if (active)
		par->sat_mode = save;
	*wb = 0;
}

/* T33 (openimp #1341): 1 / 2 as t32_awb_plus_enter, 3 / 4 in white-balanced space (*wb set), 5 and above = vendor */
static inline int t33_awb_plus_enter(struct t32_awb_par *par, unsigned int sel, u16 *save, unsigned int *wb)
{
	if (sel > 4) {
		*wb = 0;
		return 0;
	}
	return t32_awb_plus_enter_wb(par, sel, save, wb);
}

/* openimp #1348: one AWB frame as the diagnostic ring keeps it (tx_isp_t32_awb_plus.c, parameter awb_diag_ring) */
struct t32_awb_diagrec {
	u32 frame;
	signed char rc, path;
	u8 valid0, cnt, have, calm, ringeq;
	u16 avg_r, avg_b, ct, gain_r, gain_b;
	u32 d, gr, gb, wb_r, wb_b;
};

extern unsigned int awb_sat_bin, awb_diag, awb_recover, awb_recover_fired;
void t32_awb_diag_push(const struct t32_awb_diagrec *r);

/*
 * openimp #1348 awb_recover, shared by T32 (tx_isp_t32_awbc.c awbc_recover) and T33 (openimp #1581,
 * tx_isp_t33_awbc.c): one AWB frame's decision.  n = awb_recover (0 = vendor: only the counters are cleared),
 * refused = the frame was refused, *rcp / *pathp = what the long algorithm did (rc 1 the still gate, 0 it ran with
 * apply path 1 calm / 2 held / 3 .. 6 gains changed, 2 dropped buffer).  ref_r / ref_b / cnt / armed: the caller's
 * state.  Returns 1 when it acted (lg_calm or lg_have cleared), for awb_recover_fired.  The rule: see awbc_recover.
 */
#define T32_AWB_RECOVER_THR 24U
struct t32_awb_rec {	/* the caller's awb_recover state (T33: in the awb_plus unit, no data of the AWB unit moves) */
	u16 ref_r, ref_b;
	unsigned int cnt, armed;
};
#ifdef TX_ISP_T33
extern struct t32_awb_rec t33_awb_rec;
extern u32 t33_awb_ct_runs;
#endif
static inline int t32_awb_recover_step(unsigned int n, int refused, const int *rcp, const int *pathp, struct t32_awb *a,
				       u16 *ref_r, u16 *ref_b, unsigned int *cnt, unsigned int *armed)
{
	struct t32_awb_state *st = a->st;
	u32 dr, db;

	if (!n || refused) {
		*cnt = *armed = 0;
		return 0;
	}
	if (!*armed || (*rcp == 0 && *pathp >= 3)) {	/* gains changed: new reference */
		*ref_r = st->avg[0];
		*ref_b = st->avg[1];
		*armed = 1;
		*cnt = 0;
		return 0;
	}
	dr = st->avg[0] > *ref_r ? st->avg[0] - *ref_r : *ref_r - st->avg[0];
	db = st->avg[1] > *ref_b ? st->avg[1] - *ref_b : *ref_b - st->avg[1];
	/* still gate with an unfinished gain transition (lg_cnt_a != 0), or a scene colour change the gate / a hold ignores */
	if (!((*rcp == 1 && a->par->lg_cnt_a) ||
	      (dr + db > T32_AWB_RECOVER_THR && (*rcp == 1 || (*rcp == 0 && *pathp == 2))))) {
		*cnt = 0;
		return 0;
	}
	if (++*cnt < n)
		return 0;
	if (*rcp == 1)
		st->lg_calm = 0;	/* still gate: let the next frame run the detection */
	else
		st->lg_have = 0;	/* detection held: restart the history (window 1) */
	*ref_r = st->avg[0];
	*ref_b = st->avg[1];
	*cnt = 0;
	return 1;
}

#endif
