/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 ysp day/night parameter switch: port of the vendor's tisp_ysp_switch_para.
 *
 * The ysp section of the IQ bin (tparamsP[ch] plus T33_YSP_SEC) is copied, interpolated by the
 * gain word of the block state into the ysp info words and written to the ISP register
 * list (slot number with the list config mode, register offset without).
 */
#ifndef TX_ISP_T33_SWYSP_H
#define TX_ISP_T33_SWYSP_H

#include "tx_isp_t33_blk.h"
#include "tx_isp_t33_yspprog.h"

#define T33_YSP_SEC	0x907c
#define T33_YSP_SEC_LEN	2724

struct t33_swysp_ops {
	void (*copy)(void *dst, const void *src, u32 n);
	void (*bin_refresh)(u32 ch);
	void (*reg_refresh)(u32 ch);
	int (*dma_state)(u32 id);
	void (*reg_write)(u32 ch, u32 id, u32 slot, u32 val);
	void (*mdns_decode)(u32 ch, u32 *info);
};

struct t33_ysp_ent {
	u16 tp;		/* byte offset in the section */
	u16 info;	/* byte offset in the info block */
	u8 wide;	/* 16 bit table */
};

static inline void t33_ysp_put(u32 *v, const u8 *s, u32 i, u32 f, u32 tp, u32 info, int wide)
{
	v[info / 4] = wide ? t32_tp_intp_u16(i, f, s + tp) : t32_tp_intp_u8(i, f, s + tp);
}

/* the interpolation part of tisp_ysp_switch_para */
static inline void t33_ysp_interp(u32 *v, const u8 *s, u32 gain)
{
	static const struct t33_ysp_ent ent[] = {
		{ 6, 8, 0 }, { 18, 16, 0 }, { 31, 28, 0 }, { 42, 32, 0 }, { 53, 36, 0 }, { 64, 40, 0 },
		{ 76, 48, 1 }, { 98, 52, 0 }, { 109, 56, 0 }, { 122, 68, 1 }, { 144, 72, 0 }, { 155, 76, 0 },
		{ 168, 88, 1 }, { 190, 92, 0 }, { 201, 96, 0 }, { 219, 128, 0 }, { 230, 132, 0 },
		{ 1637, 680, 0 }, { 1648, 684, 0 }, { 1659, 688, 0 },
		{ 1868, 728, 0 }, { 1879, 732, 0 }, { 1890, 736, 0 },
		{ 2688, 1048, 0 }, { 2699, 1052, 0 }, { 2710, 1056, 0 },
	};
	u32 i = (u32)((int)gain >> 16), f = gain & 0xffff;
	unsigned int k;

	for (k = 0; k < ARRAY_SIZE(ent); k++)
		t33_ysp_put(v, s, i, f, ent[k].tp, ent[k].info, ent[k].wide);
	for (k = 0; k <= 125; k++)
		t33_ysp_put(v, s, i, f, 250 + 11 * k, 172 + 4 * k, 0);
	for (k = 0; k < 9; k++)
		t33_ysp_put(v, s, i, f, 1670 + 22 * k, 692 + 4 * k, 1);
	for (k = 0; k <= 70; k++)
		t33_ysp_put(v, s, i, f, 1903 + 11 * k, 748 + 4 * k, 0);
}

/*
 * tisp_ysp_switch_para: v = yspInfo[ch] (word array), tp = tparamsP[ch], params = ysp_paramsP[ch],
 * mode = yspCfgMode, refresh = tispYspRefresh.  Returns 0.
 */
static inline int t33_ysp_switch_para(const struct t33_swysp_ops *o, u32 ch, u8 *tp, u8 *params, u32 *v,
				      u32 mode, u8 *refresh)
{
	const u8 *sec = tp + T33_YSP_SEC;
	unsigned int k;

	v[2172 / 4] = (u32)(unsigned long)sec;
	o->copy(params, sec, T33_YSP_SEC_LEN);
	o->bin_refresh(ch);
	t33_ysp_interp(v, sec, v[2176 / 4]);
	o->reg_refresh(ch);
	if (o->dma_state(14)) {
		*refresh = 2;
		return 0;
	}
	for (k = 0; k < ARRAY_SIZE(t33_ysp_prog); k++)
		o->reg_write(ch, T33_YSP_LIST, mode ? t33_ysp_prog[k].slot : t33_ysp_prog[k].reg,
			     t33_ysp_pack(v, &t33_ysp_prog[k]));
	o->mdns_decode(ch, v + 1068 / 4);
	o->reg_write(ch, T33_YSP_LIST, mode ? T33_YSP_TRIG_SLOT : T33_YSP_TRIG_REG, 1);
	*refresh = 1;
	return 0;
}

#endif /* TX_ISP_T33_SWYSP_H */
