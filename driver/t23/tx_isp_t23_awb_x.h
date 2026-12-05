/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T23 AWB study items B / C (openimp #1133, BEYOND VENDOR, default 0 = stock).  The live T23 AWB is the readable
 * runtime tx_isp_t23_awb_runtime.inc (regtrace_t23_awb_hlil_calculate); the lifted JZ_Isp_Awb is not reached.
 *  awb_ev_blend   1 = the zone-weight mesh blended outdoor -> indoor over [mode1, mode1 + (mode1 - mode0) / 3), the
 *                 span the T23 vendor JZ_Isp_Awb (tx-isp-t23.ko nm 0x1f5ac) uses for its CT-threshold blend
 *                 (driver/common/tx_isp_awb_prior.h); the vendor itself still switches the mesh at mode1 (our step).
 *  awb_sat_weight 1 / 2 = zone pixel weights scaled by the saturation weight (T32 tisp_awb_sat_weight sat_mode 1 / 2
 *                 on the zone R/G, B/G against the last estimate as white reference; T41 normalisation).
 * Call sites: one line each in regtrace_t23_awb_hlil_calculate (the file keeps its line numbers).  With both
 * switches 0 t23_awb_mesh_pick returns the stock pointer and t23_awb_satw_hook writes nothing (tests/awb_ext_host.c).
 * Parameters / buffers / counters: tx_isp_t23_awb_x.c.
 */
#ifndef TX_ISP_T23_AWB_X_H
#define TX_ISP_T23_AWB_X_H
#include "../common/tx_isp_awb_prior.h"
#include "../common/tx_isp_awb_satw.h"
#include "../common/tx_isp_dn_vis_mod.h"	/* #1162 oimp_dn_plus figure */
#include "../t31/tx_isp_t31_awb_gwfb.h"	/* item A: the T31 adapter fits the tiziano-1 detector inputs */

struct t23_awb_x_state {
	unsigned int mesh[225];		/* blended mesh of this frame */
	unsigned int sat[225];		/* scratch: zone saturation weights */
	unsigned int mode0;		/* _awb_mode[0] of the loaded bin (copied by the tuning loader) */
	unsigned int ref[2];		/* last estimate R/G, B/G (0x100 = 1.0), the C white reference */
	unsigned int blend_frames, satw_frames;
};
extern unsigned int awb_ev_blend, awb_sat_weight;
extern struct t23_awb_x_state t23_awb_x;

/* #1136 vendor CT prior (not a switch): the bin's CT thresholds (lux high, lux low, indoor; 4 words each) and CT-prior
 * pairs (outdoor, indoor), the vendor _awb_ct_th_inter[4] + _awb_ct_wgt_inter[2] (.bss, kept from frame to frame), the
 * two ramp slopes of the frame and a counter.  Kept out of tx_isp_t23_core.o (its .bss layout stays as it was). */
struct t23_awb_ctp_state {
	unsigned int th[12], para[4], inter[6], slope[2], runs;
};
extern struct t23_awb_ctp_state t23_awb_ctp;

/* the mesh regtrace_t23_awb_hlil_calculate uses: stock = indoor ? in : ot */
static inline const unsigned int *t23_awb_mesh_pick(unsigned int b, int indoor, unsigned int ev, unsigned int m0,
						     unsigned int m1, const unsigned int *ot, const unsigned int *in,
						     struct t23_awb_x_state *x)
{
	unsigned int n, st, i;

	if (!indoor)
		return ot;
	if (b != 1 || tx_isp_awb_prior_region(ev, m0, m1, &n, &st) != 3 || !st)
		return in;
	for (i = 0; i < 225; ++i)
		x->mesh[i] = tx_isp_awb_prior_mix(ot[i], in[i], n, st);
	x->blend_frames++;
	return x->mesh;
}

/* scale the zone pixel weights (prec q) by the saturation weight.  ratio = 225 R/G then 225 B/G in Q q of the
 * 0x100 = 1.0 ratio unit; white reference = the last estimate x->ref (same unit), i.e. gains 0x10000 / ref as
 * regtrace_t23_awb_hlil_ratio_to_mf builds them (one frame behind the gains in effect during a ramp). */
static inline void t23_awb_satw_hook(unsigned int c, const unsigned int *ratio, unsigned int *pw, unsigned int q,
				     struct t23_awb_x_state *x)
{
	unsigned int gain[2], i, max_sat = 0;

	if ((c != 1 && c != 2) || !x->ref[0] || !x->ref[1] || q > 16)
		return;
	gain[0] = 0x10000U / x->ref[0];
	gain[1] = 0x10000U / x->ref[1];
	for (i = 0; i < 225; ++i) {
		x->sat[i] = pw[i] ? tx_isp_awb_satw_zone(c, 8, 0, ratio[i] >> q, ratio[225 + i] >> q, 0x100, pw[i], gain) : 0;
		if (x->sat[i] > max_sat)
			max_sat = x->sat[i];
	}
	if (max_sat < 2)
		return;
	for (i = 0; i < 225; ++i)
		if (pw[i])
			pw[i] = tx_isp_awb_satw_scale(q, pw[i], x->sat[i], max_sat);
	x->satw_frames++;
}
/*
 * Item A (awb_gw_fallback, BEYOND VENDOR, default 0 = vendor; same switch as T31 / T21).  Vendor T23
 * (tx-isp-t23.ko Tiziano_awb_fpga @0x2eb6c, Tiziano_Awb_Ct_Detect status 1 -> _awb_mf_para[2..5] = 0x100) =
 * our no_usable_zone exit of regtrace_t23_awb_hlil_calculate (rg = bg = 0 -> unity MF over wb_static, kept out
 * of the history).  T23_AWB_GWFB_OK refreshes the hold ring on every good detection; T23_AWB_GWFB_FAIL replaces
 * the no-zone result by the gray-world point (1, 3) or the hold point (2, 3), which then takes the normal path.
 * Inputs: the zone ratios after the pixel threshold (Q q axis units, 0 = zone cleared), pixel weights (0 =
 * cleared), the bin's rg / bg knots, CT mesh, zone weights (_awb_wght) and distance LUT (_ls_w_lut).
 */
extern unsigned int awb_gw_fallback;
extern struct t31_awb_gwfb_stat t23_awb_gwfb_stats;
extern struct t31_awb_gwfb_ws t23_awb_gwfb_ws;
#define T23_AWB_GWFB_OK(res) do {								\
		unsigned int st_ = 0, o_[2], ct_ = (res)->ct;					\
		o_[0] = (res)->rg;								\
		o_[1] = (res)->bg;								\
		t31_awb_gwfb_apply(0, NULL, &st_, o_, &ct_, NULL, &t23_awb_gwfb_ws);		\
	} while (0)
#define T23_AWB_GWFB_FAIL(res, ratio, pixw, rgp, bgp, ctm, wght, lut, q) do {			\
		unsigned int st_ = 1, o_[2] = { 0, 0 }, ct_ = 5000U;				\
		const struct t31_awb_gwfb_in gin_ = { (ratio), (pixw), (rgp), (bgp), (ctm),	\
						      (wght), (lut), (q), 1 };			\
		if (t31_awb_gwfb_apply(ACCESS_ONCE(awb_gw_fallback), &gin_, &st_, o_, &ct_,	\
				       &t23_awb_gwfb_stats, &t23_awb_gwfb_ws) == 1 && !st_) {	\
			(res)->rg = o_[0];							\
			(res)->bg = o_[1];							\
			(res)->ct = ct_;							\
		}										\
	} while (0)

#endif
