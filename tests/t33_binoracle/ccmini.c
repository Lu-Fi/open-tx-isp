/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 binary oracle, block "ccmini": tisp_ccm_init with the vendor calling convention (spec: ccmini.conf).
 * The vendor registers list 10, takes a 656-byte block state (ccm_para[ch], word 0 = section 12 at
 * tparamsP[ch] + 0x5420), loads its three defaults, takes the colour temperature (+976) and the EV (+920 /
 * +924) of the init parameters, clears the two API bytes of the section and runs its five steps; those are
 * CALLS here (their ports have their own blocks), so the compared part is the state t33_ccm_reset builds.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t33_ccm.h"

extern int tisp_rcfg_module_register(u32 ch, u32 id, void *fn);
extern int printk(const char *fmt, ...);
extern void isp_printf(u32 lvl, const char *fmt, ...);
extern void *private_vmalloc(u32 n);
extern int tisp_ccm_interp_by_ct(u32 ch, u32 ct, u32 force);
extern int tisp_ccm_interp_by_ev(u32 ch, u32 ct, u32 ev_lo, u32 ev_hi, u32 force);
extern int tisp_ccm_no_interp(u32 ch);
extern int tisp_ccm_calc_para_refresh(u32 ch);
extern int tisp_ccm_write_reg(u32 ch, u32 direct);
extern void system_irq_func_set(u32 ch, u32 irq, void *fn);

u8 *ccm_para[4];
u8 *tparamsP[4];

static u32 le32(const u8 *p)
{
	return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

int bo_tisp_ccm_init(u32 ch, const u8 *par)
{
	u8 *sec = tparamsP[ch] + 0x5420;
	u32 *v;

	if (tisp_rcfg_module_register(ch & 0xff, T33_MOD_CCM, 0) < 0)
		printk("ccm: register failed\n");
	v = private_vmalloc(4 * T33_CCM_WORDS);
	ccm_para[ch] = (u8 *)v;
	t33_ccm_reset(v, le32(par + 976), le32(par + 920), le32(par + 924));
	memcpy(v, &sec, sizeof(sec));
	sec[0x75a] = 0;
	sec[0x75b] = 0;
	tisp_ccm_interp_by_ct(ch, v[T33_CCM_V_CT], 1);
	tisp_ccm_interp_by_ev(ch, v[T33_CCM_V_CT], v[T33_CCM_V_EV_LO], v[T33_CCM_V_EV_HI], 1);
	tisp_ccm_no_interp(ch & 0xff);
	tisp_ccm_calc_para_refresh(ch);
	tisp_ccm_write_reg(ch, 0);
	isp_printf(0, "ccm: init\n");
	system_irq_func_set(ch & 0xff, 45, 0);
	return 0;
}
