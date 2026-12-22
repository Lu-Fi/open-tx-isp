/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) demosaic refresh: tisp_dmsc_par_refresh(ch, gain, threshold).
 *
 * The vendor skips the work when a previous gain is stored (state word 671, -1 = none)
 * and the new gain is closer than the threshold.  Otherwise: bin copy, gain
 * interpolation, tisp_ratio on five words, func_dmsc_para_update, and, unless
 * tisp_rcfg_get_dma_state(9) reports busy, the register writes of list 9
 * (slot index, or the register address when dmscCfgMode is 0), the 0x8010 trigger
 * and tispDmscRefresh = 1 (2 when busy).  The new gain is stored in both cases.
 */
#ifndef TX_ISP_T33_I9N_H
#define TX_ISP_T33_I9N_H

#include "tx_isp_t33_dmsc.h"

#ifndef T33_I9N_GLUE
extern u32 *dmscInfo[4];
extern u8 dmscCfgMode;
extern u8 tispDmscRefresh;
extern u32 tisp_ratio(u32 r, u32 v, u32 limit);
extern int tisp_rcfg_get_dma_state(u32 id);
extern int tisp_reg_write_t33(u32 ch, u32 blk, u32 reg, u32 val);
#endif

static const u16 t33_dmsc_ratio_w[5] = { 42, 43, 64, 65, 179 };

/* one store: the register (mode 0) or the list slot */
static inline void t33_dmsc_wr_slot(u32 ch, const u32 *v, u32 s)
{
	tisp_reg_write_t33(ch, T33_DMSC_LIST, dmscCfgMode ? s : t33_dmsc_reg[s].reg, t33_dmsc_val(v, s));
}

/* tisp_dmsc_par_refresh */
static inline void t33_dmsc_par_step(u32 ch, u32 gain, u32 thr)
{
	u32 *v = dmscInfo[ch];
	u32 last = v[671], ch8 = ch & 0xff, diff, i, f, sharp;
	const u8 *sec;
	unsigned int k;

	if (last != 0xffffffffU) {
		diff = gain < last ? last - gain : gain - last;
		if (diff < thr)
			return;
	}
	v = dmscInfo[ch8];
	sec = (const u8 *)(unsigned long)v[670];
	t33_vb_bin(v, sec, t33_dmsc_bin, ARRAY_SIZE(t33_dmsc_bin));
	i = (u32)((int)gain >> 16);
	f = gain & 0xffff;
	for (k = 0; k < ARRAY_SIZE(t33_dmsc_intp); k++)
		v[t33_dmsc_intp[k].word] = t33_dmsc_intp[k].bits == 8 ?
			t32_tp_intp_u8(i, f, sec + t33_dmsc_intp[k].off) :
			t32_tp_intp_u16(i, f, sec + t33_dmsc_intp[k].off);
	for (k = 0; k < 5; k++) {
		sharp = ((const u8 *)v)[2688];
		v[t33_dmsc_ratio_w[k]] = tisp_ratio(sharp, v[t33_dmsc_ratio_w[k]], 600);
	}
	t33_vb_copy(v, t33_dmsc_copy, ARRAY_SIZE(t33_dmsc_copy));
	t33_dmsc_para(v);
	if (tisp_rcfg_get_dma_state(9)) {
		tispDmscRefresh = 2;
	} else {
		for (k = 0; k < ARRAY_SIZE(t33_dmsc_pass1); k++)
			t33_dmsc_wr_slot(ch8, v, t33_dmsc_pass1[k]);
		for (k = 0; k < ARRAY_SIZE(t33_dmsc_pass2); k++)
			t33_dmsc_wr_slot(ch8, v, t33_dmsc_pass2[k]);
		tisp_reg_write_t33(ch8, T33_DMSC_LIST, dmscCfgMode ? T33_DMSC_TRIG_SLOT : T33_DMSC_TRIG_REG, 1);
		tispDmscRefresh = 1;
	}
	v = dmscInfo[ch];
	v[671] = gain;
}

/*
 * tisp_dmsc_sharpness_set (vendor 0x66fd8, from tisp_set_sharpness, openimp #707): the level byte goes into
 * state word 672 (the tisp_ratio byte of the five sharpness words), then the refresh runs at the stored gain
 * (word 671) without the gain gate: threshold 0, the gain word keeps its value.
 */
static inline void t33_dmsc_sharpness_set(u32 ch, u32 level)
{
	u32 *v = dmscInfo[ch];
	u32 gain = v[671];

	v[672] = level & 0xff;
	t33_dmsc_par_step(ch, gain, 0);
}

#endif /* TX_ISP_T33_I9N_H */
