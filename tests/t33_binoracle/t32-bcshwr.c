/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-bcshwr": tisp_bcsh_write_reg of the vendor tx-isp-t32.ko (T32_OEM_KO) vs
 * t32_bcsh_write (driver/t32/tx_isp_t32_bcsh.h, openimp #539).  The vendor reads the per-channel block
 * bcsh_para[ch] (+0 section 19, +8 the parameter block cp) and stores every register through tisp_reg_write (recorded as calls,
 * in order); the wrapper hands our write list to the same callee.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_bcsh.h"

u8 **bcsh_para[4];
u8 cfgMode;
extern void tisp_reg_write(u32 ch, u32 reg, u32 val);

static struct t32_bcsh bo_st;
static struct t32_front_write bo_w[T32_BCSH_MAX_WRITES + 8];

void bo_tisp_bcsh_write_reg(u32 ch)
{
	unsigned int n, i;

	bo_st.sec = bcsh_para[ch][0];
	memcpy(bo_st.cp, bcsh_para[ch][2], sizeof(bo_st.cp));
	n = t32_bcsh_write(&bo_st, bo_w);
	for (i = 0; i < n; i++)
		tisp_reg_write(ch, bo_w[i].reg, bo_w[i].val);
}
