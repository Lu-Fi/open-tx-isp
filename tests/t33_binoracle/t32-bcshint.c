/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-bcshint": tisp_bcsh_interp_by_ev (0x7d6a4), tisp_bcsh_interp_by_ct (0x7dff4) and
 * tisp_bcsh_calc_para_refresh (0x7d0d4) of the vendor tx-isp-t32.ko (T32_OEM_KO) called directly, vs
 * t32_bcsh_ev_interp / t32_bcsh_ct_interp / t32_bcsh_calc of driver/t32/tx_isp_t32_bcsh.h (openimp #539).
 * Vendor arguments: interp_by_ev(ch, -, exposure lo, exposure hi, force byte on the stack),
 * interp_by_ct(ch, -, ct, -, force byte on the stack), calc_para_refresh(ch, mode byte).  The block state is
 * the one of t32-bcshapi.c (bcsh_para[ch]); the colour temperature knots are the pointer at stLutInfo[ch] + 28.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_bcsh.h"
#include "t32-bcshapi.c"	/* bo_in / bo_out: the vendor block state <-> struct t32_bcsh */

u8 *stLutInfo[4];

u32 bo_tisp_bcsh_interp_by_ev(u32 ch, u32 pad, u32 lo, u32 hi, u32 force)
{
	u32 rc;

	(void)pad;
	bo_in(ch);
	rc = t32_bcsh_ev_interp(&bo_st, lo, hi, force);
	bo_out(ch);
	return rc;
}

u32 bo_tisp_bcsh_interp_by_ct(u32 ch, u32 pad, u32 ct, u32 pad2, u32 force)
{
	u32 rc;

	(void)pad;
	(void)pad2;
	bo_in(ch);
	bo_st.lut = (const u8 *)(uintptr_t)bo_r32(stLutInfo[ch] + 28);
	rc = t32_bcsh_ct_interp(&bo_st, ct, force);
	bo_out(ch);
	return rc;
}

void bo_tisp_bcsh_calc_para_refresh(u32 ch, u32 mode)
{
	bo_in(ch);
	t32_bcsh_calc(&bo_st, mode);
	bo_out(ch);
}
