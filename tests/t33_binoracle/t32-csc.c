/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-csc": the CSC context functions of the vendor tx-isp-t32.ko (T32_OEM_KO) vs
 * the T32 ports in driver/t32/tx_isp_t32_front.h (openimp #1808): para_refresh_by_mode 0x8df50,
 * update_para 0x8e0e0, sync_api_para 0x8e4f4, write_reg 0x8e76c, api_set 0x8ed18, api_get 0x8edd4.
 * csc_para[ch] holds the three block pointers { section, working block, API image } (struct t32_csc_ctx);
 * register stores go through tisp_reg_write (recorded as calls, in order).
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_front.h"

u8 *csc_para[1];
u8 cfgMode;
extern void tisp_reg_write(u32 ch, u32 reg, u32 val);

static struct t32_front_write bo_w[16];

static void bo_flush(u32 ch, unsigned int n)
{
	unsigned int i;

	for (i = 0; i < n; i++)
		tisp_reg_write(ch, bo_w[i].reg, bo_w[i].val);
}

void bo_tisp_csc_para_refresh_by_mode(u32 mode, u32 refresh, u8 *dst)
{
	t32_csc_refresh_by_mode(mode, refresh, dst);
}

void bo_tisp_csc_update_para(u32 ch)
{
	t32_csc_update_para((struct t32_csc_ctx *)csc_para[ch & 0xff]);
}

void bo_tisp_csc_sync_api_para(u32 ch, u32 dir)
{
	t32_csc_sync_api_para((struct t32_csc_ctx *)csc_para[ch & 0xff], dir);
}

void bo_tisp_csc_write_reg(u32 ch)
{
	bo_flush(ch & 0xff, t32_csc_write_reg((struct t32_csc_ctx *)csc_para[ch & 0xff], bo_w));
}

int bo_tisp_csc_api_set(u32 ch, const u8 *buf)
{
	bo_flush(ch & 0xff, (unsigned int)t32_csc_api_set((struct t32_csc_ctx *)csc_para[ch & 0xff], buf, bo_w));
	return 0;
}

int bo_tisp_csc_api_get(u32 ch, u8 *out)
{
	return t32_csc_api_get((struct t32_csc_ctx *)csc_para[ch & 0xff], out);
}
