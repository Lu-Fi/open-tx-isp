/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-gibwr": tisp_gib_write_reg (0x40380) of the vendor tx-isp-t32.ko (T32_OEM_KO), modes 0
 * (all words) and 1 (gain update), vs t32_gib_write_reg_mode of driver/t32/tx_isp_t32_gib.h (openimp #539).
 * The vendor keeps the block in gib_para[ch] -> { section, gain block (byte 16: the WDR flag), working block };
 * the working block starts with the pointers to its black level words, which our port takes as byte offsets
 * (a row of t32_gib_ptr_tab).  cfgMode 0: the vendor passes register addresses.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_gib.h"

extern void tisp_reg_write(u32 ch, u32 reg, u32 val);

u8 **gib_para[4];
u8 cfgMode;
static struct t32_front_write bo_w[128];

void bo_tisp_gib_write_reg(u32 ch, u32 mode)
{
	const u8 *sec = gib_para[ch][0], *ip = gib_para[ch][1], *cp = gib_para[ch][2];
	unsigned int n = 0, i;
	u8 pt[16];

	for (i = 0; i < 16; i++)
		pt[i] = (u8)((cp[4 * i] | (u32)cp[4 * i + 1] << 8) - (u32)(uintptr_t)cp);
	t32_gib_write_reg_mode(sec, cp, pt, mode, ip[16], bo_w, &n);
	for (i = 0; i < n; i++)
		tisp_reg_write(ch, bo_w[i].reg, bo_w[i].val);
}
