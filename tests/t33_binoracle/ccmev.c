/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 binary oracle, block "ccmev": tisp_ccm_interp_by_ev, the forced path, with the vendor calling convention
 * (spec: ccmev.conf).  The vendor's ccm_para[ch] is the block state (word 0 = section 12); the EV comes as the
 * two words of the 64-bit value, the force flag on the stack.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t33_ccm.h"

u8 *ccm_para[4];

int bo_tisp_ccm_interp_by_ev(u32 ch, u32 unused, u32 ev_lo, u32 ev_hi, u32 force)
{
	u32 *v = (u32 *)ccm_para[ch];
	const u8 *sec;

	(void)unused;
	(void)force;
	memcpy(&sec, v, sizeof(sec));
	return t33_ccm_ev(v, sec, ev_lo, ev_hi);
}
