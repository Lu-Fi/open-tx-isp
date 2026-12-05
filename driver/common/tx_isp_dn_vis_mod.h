/* SPDX-License-Identifier: GPL-2.0 */
/*
 * openimp #1162 oimp_dn_plus (OIMP Plus, beyond vendor, default off): the module parameter block and the frame call
 * of the visible-light figure (driver/common/tx_isp_dn_vis.h) for the drivers that keep it in a side unit (T21 / T23:
 * tx_isp_t2x_awb_x.c), with the T31 names and defaults (driver/t31/tx_isp_tuning.c), so timps reads the same sysfs
 * words on every SoC.  Figure only: the decision stays in user space.
 * TX_ISP_DN_VIS_MODULE(soc) defines dn_vis, dn_vis_min_g / _sat_g / _ir_rg / _ir_bg (0644) and the read-only results
 * dn_vis_figure / _spread / _offset / _rg / _bg / _zones / _frames / _empty, plus
 *   void tx_isp_dn_vis_mod_frame(r, g, b, pix, pix_th, n): zone sums + pixel counts of one statistics frame;
 *   the caller tests dn_vis first (nothing runs while it is 0).
 */
#ifndef TX_ISP_DN_VIS_MOD_H
#define TX_ISP_DN_VIS_MOD_H
#include "tx_isp_dn_vis.h"

extern unsigned int dn_vis;
void tx_isp_dn_vis_mod_frame(const unsigned int *r, const unsigned int *g, const unsigned int *b,
			     const unsigned int *pix, unsigned int pix_th, unsigned int n);

#define TX_ISP_DN_VIS_MODULE(soc)									\
unsigned int dn_vis;											\
module_param(dn_vis, uint, 0644);									\
MODULE_PARM_DESC(dn_vis, "oimp_dn_plus: " soc ": 1 = compute the IR-corrected visible-light figure from the AWB zones (default 0 = off, beyond vendor)"); \
static struct tx_isp_dn_vis_cfg dn_vis_cfg = { 0, 4, 250, 0, 0 };					\
static struct tx_isp_dn_vis dn_vis_st;									\
module_param_named(dn_vis_min_g, dn_vis_cfg.min_g, uint, 0644);					\
MODULE_PARM_DESC(dn_vis_min_g, "oimp_dn_plus: zone green mean floor (8-bit zone mean unit, default 4)");	\
module_param_named(dn_vis_sat_g, dn_vis_cfg.sat_g, uint, 0644);					\
MODULE_PARM_DESC(dn_vis_sat_g, "oimp_dn_plus: zone green mean ceiling (default 250, 0 = none)");	\
module_param_named(dn_vis_ir_rg, dn_vis_cfg.ir_rg, uint, 0644);					\
MODULE_PARM_DESC(dn_vis_ir_rg, "oimp_dn_plus: IR point raw R/G, Q10 (0 with dn_vis_ir_bg 0 = not set, offset 0)"); \
module_param_named(dn_vis_ir_bg, dn_vis_cfg.ir_bg, uint, 0644);					\
MODULE_PARM_DESC(dn_vis_ir_bg, "oimp_dn_plus: IR point raw B/G, Q10");				\
module_param_named(dn_vis_figure, dn_vis_st.figure, uint, 0444);					\
module_param_named(dn_vis_spread, dn_vis_st.spread, uint, 0444);					\
module_param_named(dn_vis_offset, dn_vis_st.offset, uint, 0444);					\
module_param_named(dn_vis_rg, dn_vis_st.mean_rg, uint, 0444);					\
module_param_named(dn_vis_bg, dn_vis_st.mean_bg, uint, 0444);					\
module_param_named(dn_vis_zones, dn_vis_st.zones, uint, 0444);					\
module_param_named(dn_vis_frames, dn_vis_st.frames, uint, 0444);					\
module_param_named(dn_vis_empty, dn_vis_st.empty, uint, 0444);					\
MODULE_PARM_DESC(dn_vis_empty, "oimp_dn_plus: frames without a valid zone (figure kept from an earlier frame)");	\
void tx_isp_dn_vis_mod_frame(const unsigned int *r, const unsigned int *g, const unsigned int *b,	\
			     const unsigned int *pix, unsigned int pix_th, unsigned int n)		\
{													\
	struct tx_isp_dn_vis_cfg cfg = dn_vis_cfg;							\
													\
	if (cfg.min_pix < pix_th)									\
		cfg.min_pix = pix_th;	/* the stock AWB pixel threshold */				\
	tx_isp_dn_vis_frame(&dn_vis_st, &cfg, r, g, b, pix, n);					\
}

#endif
