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
MODULE_PARM_DESC(awb_gw_fallback, "AWB on a failed CT detection: 0 = vendor static point (default), 1 = gray world, 2 = hold last, 3 = gray world then hold (1-3 beyond vendor)");

struct t31_awb_gwfb_stat t31_awb_gwfb_stats;
struct t31_awb_gwfb_ws t31_awb_gwfb_ws;
module_param_named(awb_gwfb_detect_fail, t31_awb_gwfb_stats.detect_fail, uint, 0444);
module_param_named(awb_gwfb_used, t31_awb_gwfb_stats.used, uint, 0444);
module_param_named(awb_gwfb_gw_fail, t31_awb_gwfb_stats.gw_fail, uint, 0444);
module_param_named(awb_gwfb_shifted, t31_awb_gwfb_stats.shifted, uint, 0444);
module_param_named(awb_gwfb_held, t31_awb_gwfb_stats.held, uint, 0444);
