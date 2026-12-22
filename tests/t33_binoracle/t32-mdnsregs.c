/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-mdnsregs": tisp_mdns_reg_cfg of the vendor tx-isp-t32.ko (T32_OEM_KO) vs
 * t32_mdns_regs (driver/t32/tx_isp_t32_mdns.h, openimp #539).  The vendor reads the per-channel block
 * mdns_info[ch] (+0 section 16, +4 value block of tisp_mdns_intp, +20 width, +24 height) and stores every
 * register through tisp_reg_write (recorded as calls, in order); the wrapper hands our write list to the
 * same callee.  The vendor's tisp_mdns_reg_cfg_equation_dif / _smp_15 run unchanged on its side.  The vendor
 * function ends with the 0xd014 trigger, which ours leaves to every caller (t32_mdns_all_reg_refresh, t32_mdns_init,
 * t32_mdns_wake_up, t32_mdns_dn_params_refresh): the wrapper adds it like they do.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_mdns.h"

struct bo_mdns_blk {
	u8 *sec;
	u8 *val;
	u32 gain, r0c, r10;
	u32 width, height;
	u32 dn_mode;
};

struct bo_mdns_blk *mdns_info[4];
u8 cfgMode;
extern void tisp_reg_write(u32 ch, u32 reg, u32 val);

static struct t32_front_write bo_w[T32_MDNS_REG_WRITES + 8];

void bo_tisp_mdns_reg_cfg(u32 ch)
{
	struct bo_mdns_blk *b = mdns_info[ch];
	unsigned int n = 0, i;

	t32_mdns_regs(b->sec, b->val, b->width, b->height, bo_w, &n);
	T32_FWR(bo_w, n, T32_MDNS_TRIGGER, 1);
	for (i = 0; i < n; i++)
		tisp_reg_write(ch, bo_w[i].reg, bo_w[i].val);
}
