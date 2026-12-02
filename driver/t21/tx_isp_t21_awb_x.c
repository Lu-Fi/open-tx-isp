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
