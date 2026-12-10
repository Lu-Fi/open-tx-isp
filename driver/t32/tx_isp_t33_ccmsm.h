/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) CCM / CSC small helpers, from the vendor tx-isp-t33.ko:
 *  - tisp_ccm_no_interp: copy the six enable words of the CCM section
 *    (ccm_para[ch]->...) into the block state;
 *  - func_ccm_calc_single_ks.constprop.1: the largest shift 10..0 with
 *    ((a << s) + b / 2) / b < 0x100 (64 bit);
 *  - tisp_csc_get: fill the CSC output block from csc_para[ch].
 */
#ifndef TX_ISP_T33_CCMSM_H
#define TX_ISP_T33_CCMSM_H

#include "tx_isp_t33_blk.h"

/*
 * Section words (u32) of the six enables tisp_ccm_no_interp copies: the two
 * CCM enables at the start of the section and the enable word in front of
 * each of the four EV table groups (the group's tables follow it: 12 at
 * +0x6c, 8 at +0x2b0, 8 at +0x434, 8 at +0x5b8).
 */
enum {
	T33_CCM_SEC_W_EN0	= 0x001,	/* +0x04 */
	T33_CCM_SEC_W_EN1	= 0x002,	/* +0x08 */
	T33_CCM_SEC_W_EV0_EN	= 0x01a,	/* +0x68 */
	T33_CCM_SEC_W_EV1_EN	= 0x0ab,	/* +0x2ac */
	T33_CCM_SEC_W_EV2_EN	= 0x10c,	/* +0x430 */
	T33_CCM_SEC_W_EV3_EN	= 0x16d,	/* +0x5b4 */
};

/*
 * Block words the enables are kept in.  Each one is the bit the CCM store
 * reads: EN0 / EN1 reach list word 8 as bits 16 / 20 (through words 6 / 7
 * of t33_ccm_calc), EV0_EN bit 24 of the same word (through word 0x1a),
 * EV1_EN / EV2_EN / EV3_EN bits 8 / 0 / 4 of list word 0xd (through words
 * 0x27 / 0x36 / 0x45).
 */
enum {
	T33_CCM_V_EN0		= 0x5d,
	T33_CCM_V_EN1		= 0x5e,
	T33_CCM_V_EV0_EN	= 0x71,
	T33_CCM_V_EV1_EN	= 0x7e,
	T33_CCM_V_EV2_EN	= 0x87,
	T33_CCM_V_EV3_EN	= 0x90,
};

/* tisp_ccm_no_interp: the six enable words of the section into the block state */
static inline void t33_ccm_no_interp(u32 *v, const u32 *par)
{
	v[T33_CCM_V_EN0] = par[T33_CCM_SEC_W_EN0];
	v[T33_CCM_V_EN1] = par[T33_CCM_SEC_W_EN1];
	v[T33_CCM_V_EV0_EN] = par[T33_CCM_SEC_W_EV0_EN];
	v[T33_CCM_V_EV1_EN] = par[T33_CCM_SEC_W_EV1_EN];
	v[T33_CCM_V_EV2_EN] = par[T33_CCM_SEC_W_EV2_EN];
	v[T33_CCM_V_EV3_EN] = par[T33_CCM_SEC_W_EV3_EN];
}

/* func_ccm_calc_single_ks.constprop.1: the largest shift 10..0 with ((num << s) + divisor / 2) / divisor < 0x100
 * (64 bit); returns shift << 8 | quotient, 0xff when no shift fits.  num = num_hi:num_lo, divisor = div_hi:div_lo. */
static inline unsigned long long t33_ccm_single_ks(u32 num_lo, u32 num_hi, u32 div_lo, u32 div_hi)
{
	unsigned long long divisor = ((unsigned long long)div_hi << 32) | div_lo;
	unsigned long long shifted;
	unsigned long long half = divisor >> 1;
	unsigned long long num, q;
	int s;

	for (s = 10; s >= 0; s--) {
		shifted = ((unsigned long long)num_hi << 32 | num_lo) << s;
		num = shifted + half;
		q = divisor ? t32_tp_div64(num, divisor) : 0;	/* div64_u64 in the kernel */
		if ((q >> 32) == 0 && (u32)q < 0x100) {
			return ((unsigned long long)(s & 0xff) << 8) | (u32)q;
		}
	}
	return 0xff;
}

static inline int t33_csc_get(const u8 *par, const u8 *fb, u8 *out)
{
	unsigned int k;

	if (!par)
		return -1;
	if (par[98] == 1 || (par[98] == 0 && par[99] < 2)) {
		out[0] = par[91];
		for (k = 0; k < 36; k++)
			out[4 + k] = par[4 + k];
		for (k = 0; k < 6; k++)
			out[40 + k] = par[82 + k];
		for (k = 0; k < 6; k++)
			out[84 + k] = par[92 + k];
		for (k = 0; k < 36; k++)
			out[48 + k] = par[40 + k];
		return 0;
	}
	if (!fb)
		return -1;
	for (k = 0; k < 92; k++)
		out[k] = fb[k];
	return 0;
}

#endif /* TX_ISP_T33_CCMSM_H */
