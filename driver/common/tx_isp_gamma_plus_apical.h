/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_gamma_plus on the Apical SoCs (T10 / T20 / T30, openimp #1337 follow-up of #1163, beyond vendor, default = vendor
 * LUT): the T41 EV law (tx_isp_gamma_plus.h) on the Apical gamma LUT.
 *
 * The Apical firmware keeps one 129-point, 12-bit gamma curve per WDR mode (calibration table 11 / 0x0b), written into
 * the three LUT register blocks 0x10400 / 0x11000 / 0x12000 (apical_switch_wdr_mode, also run by a user SetGammaAttr).
 * Only the linear mode (wdr_mode 0) is transformed, as the T21 / T23 / T31 writers do.  EV unit: exp2(exposure_log2)
 * of the AE state (integration lines x linear gain, Q16 log2 of the Apical AE), handed to the core as the Q10 event.
 * Default: every strength 255 -> the writer gets NULL and programs the vendor table pointer (identical registers), the EV
 * hook never asks for a rewrite.  A user curve (SetGammaAttr with a table) fixes the gamma until gamma_ev_fixed is 0.
 */
#ifndef TX_ISP_GAMMA_PLUS_APICAL_H
#define TX_ISP_GAMMA_PLUS_APICAL_H
#include "tx_isp_gamma_plus.h"

#define TX_ISP_GAMMA_PLUS_APICAL_LEN	129U

/* EV event from the linear exposure (lines x gain, >= 0): 1 = the LUT must be rewritten */
static inline int tx_isp_gamma_plus_apical_ev(struct tx_isp_gamma_plus *st, const unsigned int *knot,
		const unsigned int *str, unsigned int ev_lin)
{
	unsigned long long q = (unsigned long long)ev_lin << 10;

	return tx_isp_gamma_plus_ev(st, knot, str, (unsigned int)q, (unsigned int)(q >> 32));
}

/* LUT writer: NULL = program the vendor table unchanged; else buf holding the transformed 129 points */
static inline const unsigned short *tx_isp_gamma_plus_apical_lut(const struct tx_isp_gamma_plus *st,
		const unsigned short *lut, unsigned int len, unsigned int wdr_mode, unsigned short *buf)
{
	if (!lut || len != TX_ISP_GAMMA_PLUS_APICAL_LEN)
		return 0;
	return tx_isp_gamma_plus_lut(st, lut, 0, wdr_mode == 0, buf);
}
#endif
