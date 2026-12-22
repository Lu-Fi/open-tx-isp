/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-dpcreg": tisp_dpc_write_reg_long / _short / _other of the vendor tx-isp-t32.ko
 * (T32_OEM_KO) vs t32_dpc_long / t32_dpc_short / t32_dpc_other (driver/t32/tx_isp_t32_dpc.h, openimp #539).
 * The vendor reads the per-channel context dpc_info[ch] (+0 section 5, +4 value block, +9 the wide flag) and
 * stores the words of block 0x2000 through tisp_reg_write and those of block 0x29000 directly through
 * system_reg_write (both recorded as calls, in order); the wrappers hand our write lists to the same callees.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_dpc.h"

/* the vendor's context layout (struct t32_dpc_ctx keeps the same fields in its own order) */
struct bo_dpc_ctx {
	u8 *sec;
	u8 *o;
	u8 wdr;
	u8 wide;
};

struct bo_dpc_ctx *dpc_info[4];
u8 cfgMode;
extern void tisp_reg_write(u32 ch, u32 reg, u32 val);
extern void system_reg_write(u32 reg, u32 val);

static struct t32_front_write bo_w[T32_DPC_MAX_WRITES + 8];

static void bo_flush(u32 ch, unsigned int n)
{
	unsigned int i;

	for (i = 0; i < n; i++) {
		if (bo_w[i].reg >= 0x29000)
			system_reg_write(bo_w[i].reg, bo_w[i].val);
		else
			tisp_reg_write(ch, bo_w[i].reg, bo_w[i].val);
	}
}

void bo_tisp_dpc_write_reg_long(u32 ch)
{
	unsigned int n = 0;

	t32_dpc_long(dpc_info[ch]->sec, dpc_info[ch]->o, bo_w, &n);
	bo_flush(ch, n);
}

void bo_tisp_dpc_write_reg_short(u32 ch)
{
	unsigned int n = 0;

	t32_dpc_short(dpc_info[ch]->sec, dpc_info[ch]->o, bo_w, &n);
	bo_flush(ch, n);
}

void bo_tisp_dpc_write_reg_other(u32 ch)
{
	unsigned int n = 0;

	t32_dpc_other(dpc_info[ch]->sec, dpc_info[ch]->wide, bo_w, &n);
	bo_flush(ch, n);
}
