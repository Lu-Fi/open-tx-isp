/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 binary oracle, block "afinit": tisp_af_par_init and tisp_af_t33_all_reg_write with the vendor
 * calling convention (spec: afinit.conf).  The vendor's af_info[ch] holds the parameter block at +1028,
 * the section pointer at +1256 and the sensor size at +1260 / +1262.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t33_af.h"

extern int tisp_reg_write_t33(u32 ch, u32 module, u32 reg, u32 val);
extern int tisp_rcfg_get_dma_state(u32 id);

u8 *af_info[4];
u8 afCfgMode;

void bo_tisp_af_par_init(u32 ch)
{
	u8 *info = af_info[ch], *s;

	memcpy(&s, info + 1256, sizeof(s));
	if (t33_af_par_ok(s, t33_af_g16(info, 1260), t33_af_g16(info, 1262)))
		t33_af_par(s, t33_af_g16(info, 1260), t33_af_g16(info, 1262), info + 1028);
}

/*
 * The list t33_af_regs fills, replayed as the vendor's stores (list slot or register by afCfgMode).  A store
 * that a later row repeats (0x18124 / 0x18128) is not in the list any more: its value comes from the row.
 */
void bo_tisp_af_t33_all_reg_write(u32 ch, const u8 *par)
{
	static u32 l[64];
	unsigned int k, j;

	tisp_rcfg_get_dma_state(T33_MOD_AF);
	memset(l, 0, sizeof(l));
	t33_af_regs(par, l);
	for (k = 0; k <= ARRAY_SIZE(t33_af_prog); k++) {
		u32 reg = k < ARRAY_SIZE(t33_af_prog) ? t33_af_prog[k].reg : T33_AF_TRIG_REG;
		u32 val = l[t33_af_slot(reg) + 1];

		for (j = k + 1; j < ARRAY_SIZE(t33_af_prog); j++)
			if (t33_af_prog[j].reg == reg)
				val = t33_af_pack(par, &t33_af_prog[k]);
		tisp_reg_write_t33(ch, T33_MOD_AF, afCfgMode ? t33_af_slot(reg) : reg, val);
	}
}
