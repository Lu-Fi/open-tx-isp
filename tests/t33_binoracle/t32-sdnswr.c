/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-sdnswr": tisp_sdns_write_all_reg of the vendor tx-isp-t32.ko (T32_OEM_KO) vs
 * t32_sdns_write_all_reg (driver/t32/tx_isp_t32_sdns.h, openimp #539).  The vendor reads the per-channel block
 * sdns_info[ch] (+0 section 22, +4 the 55 interpolated bytes), runs its own tisp_sdns_param_scale and stores every register through tisp_reg_write (recorded as calls,
 * in order); the wrapper hands our write list to the same callee.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_sdns.h"

u8 **sdns_info[4];
u8 cfgMode;
extern void tisp_reg_write(u32 ch, u32 reg, u32 val);

static struct t32_front_write bo_w[T32_SDNS_WRITES + 8];

void bo_tisp_sdns_write_all_reg(u32 ch)
{
	struct t32_sdns_ctx ctx;
	unsigned int n = 0, i;

	memset(&ctx, 0, sizeof(ctx));
	ctx.sec = sdns_info[ch][0];
	ctx.param = sdns_info[ch][1];
	t32_sdns_write_all_reg(&ctx, (u8)ch, bo_w, &n);
	for (i = 0; i < n; i++)
		tisp_reg_write(ch, bo_w[i].reg, bo_w[i].val);
}
