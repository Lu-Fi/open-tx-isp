/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-mdnscmp": tisp_mdns_cmp_par_calc (0x5fe60) and tisp_mdns_cmp_reg_write (0x60020) of
 * the vendor tx-isp-t32.ko (T32_OEM_KO) vs t32_mdns_cmp_par_calc / t32_mdns_cmp_reg_write of
 * driver/t32/tx_isp_t32_mdns.h (openimp #539).  The vendor keeps the ten compression words in mdns_info[ch] + 48
 * (struct t32_mdns_cmp_par has that layout) and the ratio (setting * 100) as u16 at + 88; par_calc takes
 * (ch, height, width).  cfgMode 0: the vendor passes register addresses.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_mdns.h"

extern void tisp_reg_write(u32 ch, u32 reg, u32 val);

u8 *mdns_info[4];
u8 cfgMode;
static struct t32_front_write bo_w[40];

void bo_tisp_mdns_cmp_par_calc(u32 ch, u32 height, u32 width)
{
	u8 *info = mdns_info[ch & 0xff];

	t32_mdns_cmp_par_calc((struct t32_mdns_cmp_par *)(void *)(info + 48), width, height, t32_tp_le16(info + 88));
}

void bo_tisp_mdns_cmp_reg_write(u32 ch)
{
	unsigned int n = 0, i;

	t32_mdns_cmp_reg_write((const struct t32_mdns_cmp_par *)(void *)(mdns_info[ch] + 48), bo_w, &n);
	for (i = 0; i < n; i++)
		tisp_reg_write(ch, bo_w[i].reg, bo_w[i].val);
}
