/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 binary oracle, block "ccmct": tisp_ccm_interp_by_ct, the forced path from the CT knots, with the vendor
 * calling convention (spec: ccmct.conf).  The vendor's ccm_para[ch] is the block state (word 0 = section 12),
 * stLutInfo[ch] + 24 points at the knots.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t33_ccm.h"

u8 *ccm_para[4];
u8 *stLutInfo[4];

int bo_tisp_ccm_interp_by_ct(u32 ch, u32 ct, u32 force)
{
	u32 *v = (u32 *)ccm_para[ch];
	const u8 *sec, *lut;

	(void)force;
	memcpy(&sec, v, sizeof(sec));
	memcpy(&lut, stLutInfo[ch] + 24, sizeof(lut));
	t33_ccm_ct(v, sec, lut, ct);
	return 0;
}
