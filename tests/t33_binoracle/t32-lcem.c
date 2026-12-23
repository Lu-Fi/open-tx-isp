/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-lcem": tisp_lce_wdr_en (0x59460) and tisp_lce_tgain_update (0x59388) of the vendor
 * tx-isp-t32.ko vs t32_lce_wdr_en / t32_lce_tgain_update (driver/t32/tx_isp_t32_lcem.h) with the vendor calling
 * convention (tgain: ch, 64-bit gain in $a2:$a3, 64-bit EV on the stack), openimp #539.
 * Vendor state: lce_info[ch] -> LCE state (word 0 = the parameter section in use, mode byte +507; mode / WDR bytes
 * and the last gain / EV words at +0x22830 ..).
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_lcem.h"

extern void tisp_lce_par_to_used(u32 ch);
extern void tisp_lce_tgain_interp_strength(u32 ch);

u8 *lce_info[4];

/* filled at run time (no data relocations); only the two ops these functions use */
static struct t32_lcem *setup(struct t32_lcem *l, struct t32_lcem_ops *o)
{
	u32 i;

	memset(o, 0, sizeof(*o));
	memset(l, 0, sizeof(*l));
	o->par_to_used = tisp_lce_par_to_used;
	o->interp_strength = tisp_lce_tgain_interp_strength;
	l->ops = o;
	for (i = 0; i < 4; i++)
		l->st[i] = lce_info[i];
	return l;
}

u32 bo_tisp_lce_wdr_en(u32 ch, u32 en)
{
	struct t32_lcem_ops o;
	struct t32_lcem l;

	return t32_lce_wdr_en(setup(&l, &o), ch, en);
}

u32 bo_tisp_lce_tgain_update(u32 ch, uint64_t gain, uint64_t ev)
{
	struct t32_lcem_ops o;
	struct t32_lcem l;

	return t32_lce_tgain_update(setup(&l, &o), ch, (u32)gain, (u32)(gain >> 32), (u32)ev, (u32)(ev >> 32));
}
