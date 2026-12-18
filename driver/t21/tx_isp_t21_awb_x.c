// SPDX-License-Identifier: GPL-2.0
/* T21 AWB study items B / C (openimp #1133): switches and counters, see tx_isp_t21_awb_x.h (default 0 = stock). */
#include <linux/module.h>
#include <linux/moduleparam.h>
#include "tx_isp_t21_awb_x.h"

unsigned int awb_ev_blend;
module_param(awb_ev_blend, uint, 0644);
MODULE_PARM_DESC(awb_ev_blend, "oimp_awb_plus: T21: AWB EV blend of the CT tables (0 = vendor hard switch + awb_lux_hyst, default; 1 = T23-vendor blend + mesh blend, beyond vendor)");
unsigned int awb_sat_weight;
module_param(awb_sat_weight, uint, 0644);
MODULE_PARM_DESC(awb_sat_weight, "oimp_awb_plus: T21: AWB saturation weighting of the zones (0 = vendor, default; 1 = min/max, 2 = min/mean, beyond vendor)");
struct tx_isp_awb_t1x_state t21_awb_t1x_state;
module_param_named(awb_t1x_blend_frames, t21_awb_t1x_state.blend_frames, uint, 0444);
module_param_named(awb_t1x_satw_frames, t21_awb_t1x_state.satw_frames, uint, 0444);
module_param_named(awb_t1x_restore_skip, t21_awb_t1x_state.restore_skip, uint, 0444);

/* item A: gray world / hold on a failed CT detection (see tx_isp_t21_awb_x.h; 0 = vendor static point) */
unsigned int awb_gw_fallback;
module_param(awb_gw_fallback, uint, 0644);
MODULE_PARM_DESC(awb_gw_fallback, "oimp_awb_plus: T21: AWB on a failed CT detection: 0 = vendor static point (default), 1 = gray world, 2 = hold last, 3 = gray world then hold (1-3 beyond vendor)");
struct t31_awb_gwfb_stat t21_awb_gwfb_stats;
struct t31_awb_gwfb_ws t21_awb_gwfb_ws;
module_param_named(awb_gwfb_detect_fail, t21_awb_gwfb_stats.detect_fail, uint, 0444);
module_param_named(awb_gwfb_used, t21_awb_gwfb_stats.used, uint, 0444);
module_param_named(awb_gwfb_gw_fail, t21_awb_gwfb_stats.gw_fail, uint, 0444);
module_param_named(awb_gwfb_shifted, t21_awb_gwfb_stats.shifted, uint, 0444);
module_param_named(awb_gwfb_held, t21_awb_gwfb_stats.held, uint, 0444);

#define T21_CTDET_ARG(sp, n) (*(const uint32_t *)(uintptr_t)((sp) + 4U * ((n) - 1U)))	/* o32 stack argument n >= 5 */
#define T21_CTDET_PTR(sp, n) ((unsigned int *)(uintptr_t)T21_CTDET_ARG(sp, n))

uint64_t t21_awb_ctdet_post(uint64_t ret, uint32_t rgbg_va, uint32_t pix_cnt_va, uint32_t stk)
{
	unsigned int *status = T21_CTDET_PTR(stk, 19), *rgbg = T21_CTDET_PTR(stk, 18), *ct = T21_CTDET_PTR(stk, 15);
	const unsigned int *pp = T21_CTDET_PTR(stk, 17);
	struct t31_awb_gwfb_in in;

	if (!status || !rgbg || !ct || !pp)
		return ret;
	in.rgbg = (const unsigned int *)(uintptr_t)rgbg_va;
	in.pix_cnt = (const unsigned int *)(uintptr_t)pix_cnt_va;
	in.rg_pos = T21_CTDET_PTR(stk, 10);
	in.bg_pos = T21_CTDET_PTR(stk, 11);
	in.ct_mesh = T21_CTDET_PTR(stk, 12);
	in.wght = T21_CTDET_PTR(stk, 13);
	in.lut = T21_CTDET_PTR(stk, 16);
	in.q = pp[0] & 0x1f;
	in.refine = 1;
	t31_awb_gwfb_apply(ACCESS_ONCE(awb_gw_fallback), &in, status, rgbg, ct, &t21_awb_gwfb_stats, &t21_awb_gwfb_ws);
	return ret;
}

/* #1162 oimp_dn_plus: visible-light figure from the AWB zone sums (driver/common/tx_isp_dn_vis_mod.h), default off */
TX_ISP_DN_VIS_MODULE("T21")
