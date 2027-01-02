// SPDX-License-Identifier: GPL-2.0
/*
 * T31 AWB gray-world fallback switch and counters (openimp AWB study 2026-12-02, C2).
 * awb_gw_fallback: 0 = vendor behaviour (default; Tiziano_awb_fpga takes the static calibration
 * point on a failed detection), 1 = T41 gray-world estimate, 2 = hold the last good detection,
 * 3 = gray world then hold (1-3 BEYOND VENDOR, user OK needed before any default change).  The call site in Tiziano_awb_fpga is a separate, later
 * change (not part of this unit); without it the parameter has no effect.
 * Counters (read-only): Ct_Detect failures, frames answered by the gray world, gray-world failures,
 * overflow pre-shifts (see tx_isp_t31_awb_gwfb.h).
 */
#include <linux/module.h>
#include <linux/moduleparam.h>
#include "tx_isp_t31_awb_gwfb.h"

unsigned int awb_gw_fallback;
module_param(awb_gw_fallback, uint, 0644);
MODULE_PARM_DESC(awb_gw_fallback, "oimp_awb_plus: AWB on a failed CT detection: 0 = vendor static point (default), 1 = gray world, 2 = hold last, 3 = gray world then hold, 4 = hold and follow the light (1-4 beyond vendor)");

struct t31_awb_gwfb_stat t31_awb_gwfb_stats;
struct t31_awb_gwfb_ws t31_awb_gwfb_ws;
module_param_named(awb_gwfb_detect_fail, t31_awb_gwfb_stats.detect_fail, uint, 0444);
module_param_named(awb_gwfb_used, t31_awb_gwfb_stats.used, uint, 0444);
module_param_named(awb_gwfb_gw_fail, t31_awb_gwfb_stats.gw_fail, uint, 0444);
module_param_named(awb_gwfb_shifted, t31_awb_gwfb_stats.shifted, uint, 0444);
module_param_named(awb_gwfb_held, t31_awb_gwfb_stats.held, uint, 0444);
/* awb_gw_fallback 4 */
struct tx_isp_awb_follow t31_awb_follow_st;
module_param_named(awb_follow_evidence, t31_awb_follow_st.evidence, uint, 0444);
MODULE_PARM_DESC(awb_follow_evidence, "oimp_awb_plus: white evidence of the last frame (0..256, mode 4 only)");
module_param_named(awb_follow_frames, t31_awb_follow_st.frames, uint, 0444);
module_param_named(awb_follow_moved, t31_awb_follow_st.moved, uint, 0444);
module_param_named(awb_follow_given_up, t31_awb_follow_st.given_up, uint, 0444);

/*
 * AWB study items B and C (#1133, beyond vendor, default 0 = stock; driver/common/tx_isp_awb_t1x.h, call site
 * around Tiziano_awb_fpga in JZ_Isp_Awb):
 * awb_ev_blend: 1 = CT thresholds and CT-prior pair blended over the EV like the T23 vendor JZ_Isp_Awb (the T31
 *   vendor switches them hard at _awb_mode[0] / [1]), plus the zone-weight mesh blended over the same span
 *   above _awb_mode[1] (our step).
 * awb_sat_weight: 1 / 2 = saturated zones weighed down before the CT detection (T32 tisp_awb_sat_weight
 *   sat_mode 1 = min / max, 2 = min / mean, T41 normalisation by the largest zone weight).
 * Counters: frames blended / weighted, restores skipped because a refresh rewrote a table in between.
 */
unsigned int awb_ev_blend;
module_param(awb_ev_blend, uint, 0644);
MODULE_PARM_DESC(awb_ev_blend, "oimp_awb_plus: AWB EV blend of the CT tables (0 = vendor hard switch, default; 1 = T23-vendor blend + mesh blend, beyond vendor)");
unsigned int awb_sat_weight;
module_param(awb_sat_weight, uint, 0644);
MODULE_PARM_DESC(awb_sat_weight, "oimp_awb_plus: AWB saturation weighting of the zones (0 = vendor, default; 1 = min/max, 2 = min/mean, beyond vendor)");
struct tx_isp_awb_t1x_state t31_awb_t1x_state;
module_param_named(awb_t1x_blend_frames, t31_awb_t1x_state.blend_frames, uint, 0444);
module_param_named(awb_t1x_satw_frames, t31_awb_t1x_state.satw_frames, uint, 0444);
module_param_named(awb_t1x_restore_skip, t31_awb_t1x_state.restore_skip, uint, 0444);
