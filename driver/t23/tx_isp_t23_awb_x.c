// SPDX-License-Identifier: GPL-2.0
/* T23 AWB study items B / C (openimp #1133): switches, buffers and counters, see tx_isp_t23_awb_x.h (default 0 = stock). */
#include <linux/module.h>
#include <linux/moduleparam.h>
#include "tx_isp_t23_awb_x.h"

unsigned int awb_ev_blend;
module_param(awb_ev_blend, uint, 0644);
MODULE_PARM_DESC(awb_ev_blend, "oimp_awb_plus: T23: AWB zone-weight mesh blend over the EV (0 = vendor mesh switch, default; 1 = blend, beyond vendor)");
unsigned int awb_sat_weight;
module_param(awb_sat_weight, uint, 0644);
MODULE_PARM_DESC(awb_sat_weight, "oimp_awb_plus: T23: AWB saturation weighting of the zones (0 = vendor, default; 1 = min/max, 2 = min/mean, beyond vendor)");
struct t23_awb_x_state t23_awb_x;
module_param_named(awb_x_blend_frames, t23_awb_x.blend_frames, uint, 0444);
module_param_named(awb_x_satw_frames, t23_awb_x.satw_frames, uint, 0444);
struct t23_awb_ctp_state t23_awb_ctp;	/* #1136 vendor CT prior state, see tx_isp_t23_awb_x.h */
module_param_named(awb_ct_prior_runs, t23_awb_ctp.runs, uint, 0444);
MODULE_PARM_DESC(awb_ct_prior_runs, "T23: AWB frames with the vendor CT prior active (bin CT-prior enable, _awb_ct_wgt_inter[0] == 1; vendor step, #1136)");
