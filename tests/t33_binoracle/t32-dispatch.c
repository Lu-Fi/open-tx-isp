/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-dispatch": the update fan-outs of the vendor tx-isp-t32.ko (tisp_ct_update 0x24d34,
 * tisp_short_tgain_update 0x24918, tisp_short_ev_update 0x24ce0, tisp_lcac_no_refresh 0x90190) vs
 * driver/t32/tx_isp_t32_dispatch.h with the vendor calling convention (openimp #539).
 * The vendor passes 64-bit values in $a2:$a3 ($a1 is the o32 alignment hole); tisp_ct_update has one more unused
 * 64-bit argument before force / keep.  cfgMode 0: register addresses, as the driver's reg_read / reg_write ops.
 * tisp_short_ev_update reads the WDR flag from stIspInitPar[ch] (904 B per channel, byte 36); tisp_lcac_no_refresh
 * its parameter block through tmo_info[ch] -> first word.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_dispatch.h"

extern u32 tisp_reg_read(u32 ch, u32 reg);
extern void tisp_reg_write(u32 ch, u32 reg, u32 val);
extern void tisp_ccm_ct_update(u32 ch, u64 ct);
extern void tisp_lsc_ct_update(u32 ch, u64 ct);
extern void tisp_bcsh_ct_update(u32 ch, u64 ct);
extern void tisp_clm_ct_update(u32 ch, u64 ct);
extern void tisp_gib_again_s_update(u32 ch, u32 gain);
extern void tisp_dpc_s_gain_update(u32 ch, u64 gain);
extern void tisp_lsc_tgain_update_s(u32 ch, u64 gain);
extern void tisp_wdr_short_ev_update(u32 ch, u64 ev);

u8 cfgMode;
u8 stIspInitPar[4 * 904];
u8 **tmo_info[4];

/* filled at run time (no data relocations) */
static const struct t32_dispatch_ops *ops(struct t32_dispatch_ops *o)
{
	o->reg_read = tisp_reg_read;
	o->reg_write = tisp_reg_write;
	o->ccm_ct_update = tisp_ccm_ct_update;
	o->lsc_ct_update = tisp_lsc_ct_update;
	o->bcsh_ct_update = tisp_bcsh_ct_update;
	o->clm_ct_update = tisp_clm_ct_update;
	o->gib_again_s_update = tisp_gib_again_s_update;
	o->dpc_s_gain_update = tisp_dpc_s_gain_update;
	o->lsc_tgain_update_s = tisp_lsc_tgain_update_s;
	o->wdr_short_ev_update = tisp_wdr_short_ev_update;
	return o;
}

int bo_tisp_ct_update(u32 ch, u64 ct, u64 unused, u32 force, u32 keep)
{
	struct t32_dispatch_ops o;

	(void)unused;
	return t32_ct_update(ops(&o), ch, ct, force, keep);
}

int bo_tisp_short_tgain_update(u32 ch, u64 gain)
{
	struct t32_dispatch_ops o;

	return t32_short_tgain_update(ops(&o), ch, gain);
}

int bo_tisp_short_ev_update(u32 ch, u64 ev)
{
	struct t32_dispatch_ops o;

	return t32_short_ev_update(ops(&o), ch, stIspInitPar[ch * 904 + 36], ev);
}

void bo_tisp_lcac_no_refresh(u32 ch)
{
	struct t32_dispatch_ops o;

	t32_lcac_no_refresh(ops(&o), ch, tmo_info[ch][0]);
}
