// SPDX-License-Identifier: GPL-2.0
/* T30 AWB study item A' (openimp #1133): switch and counters, see tx_isp_t30_awb_x.h (default 0 = stock). */
#include <linux/module.h>
#include <linux/moduleparam.h>
#include "tx_isp_t30_awb_x.h"

unsigned int awb_hold_last;
module_param(awb_hold_last, uint, 0644);
MODULE_PARM_DESC(awb_hold_last, "oimp_awb_plus: T30: AWB frame without weighted zone: 0 = vendor calibrated fallback point (default), 1 = hold the last good point (beyond vendor)");
struct tx_isp_awb_hold t30_awb_hold;
module_param_named(awb_hold_fallback, t30_awb_hold.fallback, uint, 0444);
module_param_named(awb_hold_held, t30_awb_hold.held, uint, 0444);
