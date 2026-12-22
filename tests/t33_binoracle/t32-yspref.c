/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-yspref": tisp_ysp_ref_reg_cfg of the vendor tx-isp-t32.ko (T32_OEM_KO) vs
 * t32_ysp_ref (driver/t32/tx_isp_t32_ysp.h, openimp #539).  The vendor reads the per-channel block ysp_info[ch]
 * (+0 section 21, +4 value block of tisp_ysp_intp) and stores every register through tisp_reg_write (recorded as
 * calls, in order); the wrapper hands our write list to the same callee.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_ysp.h"

struct bo_ysp_blk {
	u8 *sec;
	u8 *val;
};

struct bo_ysp_blk *ysp_info[4];
u8 cfgMode;
extern void tisp_reg_write(u32 ch, u32 reg, u32 val);

static struct t32_front_write bo_w[T32_YSP_MAX_WRITES + 8];

void bo_tisp_ysp_ref_reg_cfg(u32 ch)
{
	struct bo_ysp_blk *b = ysp_info[ch];
	unsigned int n = 0, i;

	t32_ysp_ref(b->sec, b->val, bo_w, &n);
	for (i = 0; i < n; i++)
		tisp_reg_write(ch, bo_w[i].reg, bo_w[i].val);
}
