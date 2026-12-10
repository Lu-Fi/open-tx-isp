// SPDX-License-Identifier: GPL-2.0
/* openimp #1341 oimp_awb_plus on T32 / T33: the parameter (own unit: no data of the lifted units moves); the hook is
 * t32_awb_plus_enter / _leave (tx_isp_t32_awb_plus.h) around the AWB frame work. */
#include <linux/module.h>
#include <linux/moduleparam.h>
#include "tx_isp_t32_awb_plus.h"

unsigned int awb_sat_weight;
#ifdef TX_ISP_T33
module_param(awb_sat_weight, uint, 0644);
MODULE_PARM_DESC(awb_sat_weight, "oimp_awb_plus: T33: AWB saturation weighting of the zones (0 = tuning bin = vendor, default; 1 = min/max, 2 = min/mean, beyond vendor)");
#else
module_param(awb_sat_weight, uint, 0644);
MODULE_PARM_DESC(awb_sat_weight, "oimp_awb_plus: T32: AWB saturation weighting of the zones (0 = tuning bin = vendor, default; 1 = min/max, 2 = min/mean, beyond vendor)");
#endif
