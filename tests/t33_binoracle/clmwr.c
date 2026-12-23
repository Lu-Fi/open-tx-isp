/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 binary oracle, block "clmwr": tisp_clm_calc_para_refresh and tisp_clm_t33_write_reg (with its
 * tisp_clm_t33_write_lut) with the vendor calling convention (spec: clmwr.conf).  The vendor's clm_info[ch]
 * holds the section pointer at +0, the CSC set of tisp_csc_get at +4, the 1050 u16 / byte entries of the
 * CT interpolation at +100 / +2202 and the range reciprocals at +3252 (values) / +3256 (shifts).
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t33_clm.h"

extern int tisp_reg_write_t33(u32 ch, u32 module, u32 reg, u32 val);
extern int tisp_rcfg_get_dma_state(u32 id);

u8 *clm_info[4];
u8 clmCfgMode;

#define INFO_CSC	4
#define INFO_W16	100
#define INFO_B8		2202
#define INFO_DIV	3252

static void put16(u8 *p, u32 v)
{
	p[0] = (u8)v;
	p[1] = (u8)(v >> 8);
}

int bo_tisp_clm_calc_para_refresh(u32 ch)
{
	u8 *info = clm_info[ch];
	const u8 *sec;
	struct t33_clm_div d;
	unsigned int k;

	memcpy(&sec, info, sizeof(sec));
	t33_clm_calc(sec, &d);
	for (k = 0; k < 2; k++) {
		put16(info + INFO_DIV + 2 * k, d.val[k]);
		put16(info + INFO_DIV + 4 + 2 * k, d.shift[k]);
	}
	return 0;
}

static u32 l[1024];

static void replay(u32 ch, u32 slot)
{
	tisp_reg_write_t33(ch, T33_MOD_CLM, slot, l[slot + 1]);
}

/* The list t33_clm_regs / t33_clm_lut fill, replayed as the vendor's stores (list mode, clmCfgMode = 1) */
int bo_tisp_clm_t33_write_reg(u32 ch)
{
	static const u32 regs[] = {
		0x10040, 0x10044, 0x10048, 0x1004c, 0x10050, 0x10054, 0x10090, 0x10094, 0x10098, 0x1009c,
		0x100a0, 0x100a4, 0x100a8, 0x100ac, 0x10010,
	};
	const u8 *info = clm_info[ch], *sec;
	struct t33_clm_div d;
	unsigned int k, h;

	memcpy(&sec, info, sizeof(sec));
	for (k = 0; k < 2; k++) {
		d.val[k] = t33_clm_g16(info, INFO_DIV + 2 * k);
		d.shift[k] = t33_clm_g16(info, INFO_DIV + 4 + 2 * k);
	}
	memset(l, 0, sizeof(l));
	t33_clm_regs(sec, info + INFO_CSC, &d, l);
	t33_clm_lut(info + INFO_B8, (const u16 *)(info + INFO_W16), l);
	for (k = 0; k < ARRAY_SIZE(regs); k++)
		replay(ch, t33_clm_slot(regs[k]));
	for (h = 0; h < 2; h++) {
		replay(ch, T33_CLM_LUT_OPEN(h));
		for (k = 0; k < 4 * T33_CLM_ROWS * T33_CLM_GROUPS; k++)
			replay(ch, T33_CLM_LUT_DATA(h) + k);
		replay(ch, T33_CLM_LUT_CLOSE(h));
	}
	replay(ch, t33_clm_slot(0x10040));
	replay(ch, t33_clm_slot(0x10010));
	tisp_rcfg_get_dma_state(T33_MOD_CLM);
	return 0;
}
