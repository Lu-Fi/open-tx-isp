/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) YSP per-frame refresh: tisp_ysp_par_refresh.  When the gain moved by at least a
 * threshold, the block state (the vendor's yspInfo[ch], a word array) is refreshed: the 16.16 gain is
 * interpolated over the section tables (section pointer in state word 543), tisp_ysp_reg_data_refresh
 * derives the register values, and they are written (list 14) either as register addresses
 * (yspCfgMode 0) or as list slots (yspCfgMode != 0).
 */
#ifndef TX_ISP_T33_I9M_H
#define TX_ISP_T33_I9M_H

#include "tx_isp_t33_ysp.h"

#ifndef T33_YSPPR_GLUE
extern u32 *yspInfo[4];
extern u8 yspCfgMode;
extern u8 tispYspRefresh;
extern void tisp_ysp_bin_data_refresh(u32 ch);
extern void tisp_ysp_reg_data_refresh(u32 ch);
extern int tisp_rcfg_get_dma_state(u32 id);
extern void tisp_reg_write_t33(u32 ch, u32 id, u32 where, u32 val);
extern void tisp_mdns_decode_reg_write(u32 ch, u32 *p);
extern u32 tisp_simple_intp_uint8_t(u32 i, u32 f, const u8 *s);
extern u32 tisp_simple_intp_uint16_t(u32 i, u32 f, const u8 *s);
#endif

/* one store: the register (mode 0) or the list slot */
static inline void t33_ysp_wr(u32 ch, u32 slot, u32 reg, u32 val)
{
	tisp_reg_write_t33(ch, T33_YSP_LIST, yspCfgMode ? slot : reg, val);
}

/* the register program (tx_isp_t33_yspprog.h), the MDNS decode stores and the trigger */
static inline void t33_ysp_prog_wr(u32 c)
{
	const u32 *v = yspInfo[c];
	unsigned int k;

	for (k = 0; k < ARRAY_SIZE(t33_ysp_prog); k++)
		t33_ysp_wr(c, t33_ysp_prog[k].slot, t33_ysp_prog[k].reg, t33_ysp_pack(v, &t33_ysp_prog[k]));
	tisp_mdns_decode_reg_write(c, yspInfo[c] + 1068 / 4);
	t33_ysp_wr(c, T33_YSP_TRIG_SLOT, T33_YSP_TRIG_REG, 1);
}

static inline void t33_ysp_pr_intp(u32 *v, u32 gain)
{
	const u8 *sec = (const u8 *)(unsigned long)v[2172 / 4];
	u32 i = gain >> 16, f = gain & 0xffff;
	unsigned int k;

	for (k = 0; k < ARRAY_SIZE(t33_ysp_intp); k++)
		v[t33_ysp_intp[k].word] = t33_ysp_intp[k].bits == 8 ?
			tisp_simple_intp_uint8_t(i, f, sec + t33_ysp_intp[k].off) :
			tisp_simple_intp_uint16_t(i, f, sec + t33_ysp_intp[k].off);
}

/* tisp_ysp_par_refresh */
static inline void t33_ysp_par_refresh(u32 ch, u32 gain, u32 thr)
{
	u32 *v = yspInfo[ch];
	u32 old = v[2176 / 4], diff;
	u32 c = ch & 0xff;

	if (old != 0xffffffffU) {
		diff = gain > old ? gain - old : old - gain;
		if (diff < thr)
			return;
	}
	v[2176 / 4] = gain;
	tisp_ysp_bin_data_refresh(c);
	v = yspInfo[c];
	t33_ysp_pr_intp(v, v[2176 / 4]);
	tisp_ysp_reg_data_refresh(c);
	if (tisp_rcfg_get_dma_state(14)) {
		tispYspRefresh = 2;
		return;
	}
	t33_ysp_prog_wr(c);
	tispYspRefresh = 1;
}

#endif /* TX_ISP_T33_I9M_H */
