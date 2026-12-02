/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T30 AWB study item A' (openimp #1133, BEYOND VENDOR, default 0 = stock): awb_hold_last = 1 answers a frame
 * without any mesh-weighted zone with the last good weighted point instead of the calibrated fallback point
 * (table 224 / 228 or 256 / 256) of the vendor awb_calc_avg_weighted_gr_gb_mesh; see
 * driver/common/tx_isp_awb_hold.h for the vendor addresses (same object as T10 / T20).  Parameter and counters:
 * tx_isp_t30_awb_x.c; call site: awb_calc_avg_weighted_gr_gb_mesh in tx_isp_t30_recovered.c.
 */
#ifndef TX_ISP_T30_AWB_X_H
#define TX_ISP_T30_AWB_X_H
#include "../common/tx_isp_awb_hold.h"

extern unsigned int awb_hold_last;
extern struct tx_isp_awb_hold t30_awb_hold;
#endif
