/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T30 oimp_gamma_plus (openimp #1337, beyond vendor, default = vendor LUT): glue to driver/common/tx_isp_gamma_plus_apical.h.
 * Parameters and state live in tx_isp_t30_gamma_plus.c (own unit: the lifted unit's data does not move).  Call sites:
 * ae_calculate_exposure (EV event), apical_switch_wdr_mode (LUT writer), apical_isp_gamma_s_attr (user curve).
 */
#ifndef TX_ISP_T30_GAMMA_PLUS_H
#define TX_ISP_T30_GAMMA_PLUS_H
#include <linux/types.h>

/* LUT writer: NULL = the vendor table; else the transformed 129 points in buf */
const u16 *t30_gamma_plus_lut(const u16 *lut, u32 len, u32 wdr_mode, u16 *buf);
/* EV event (AE exposure_log2, Q16): 1 = the strength changed, rewrite the LUT */
int t30_gamma_plus_ev(s32 exposure_log2);
void t30_gamma_plus_fix(void);
#endif
