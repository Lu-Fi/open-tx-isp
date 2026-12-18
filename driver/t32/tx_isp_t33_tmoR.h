/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 TMO block init: tisp_tmo_init (binary oracle block "tmoR").
 *
 * Registers list 8, allocates the block state (tmoInfo[ch], 10848 bytes) and
 * the V table buffer, interpolates the section values (EV or BV tables),
 * writes the block registers (list slot when tmoCfgMode, else the register)
 * and installs the interrupt handlers.  Everything the function calls that
 * is ported elsewhere or touches hardware is reached through t33_tmoR_ops.
 */
#ifndef TX_ISP_T33_TMOR_H
#define TX_ISP_T33_TMOR_H

#ifdef __KERNEL__
#include <linux/string.h>
#else
#include <string.h>
#endif
#include "tx_isp_t33_blk.h"

struct t33_tmoR_ops {
	int (*module_register)(u32 ch, u32 id);			/* tisp_rcfg_module_register */
	void (*warn_register)(void);				/* printk of a failed register */
	void *(*kmalloc)(u32 size, u32 flags);			/* private_kmalloc */
	void (*warn_alloc)(void);				/* isp_printf of a failed alloc */
	void (*reg_write)(u32 ch, u32 blk, u32 reg, u32 val);	/* tisp_reg_write_t33 */
	void (*sys_write)(u32 reg, u32 val);			/* system_reg_write */
	void (*size_update)(u32 ch);				/* tisp_tmo_tmo_size_update */
	void (*modechange)(u32 ch);				/* tisp_tmo_modechange_stat_refresh */
	void (*bin_update)(u32 ch);				/* func_bin_para_update */
	u32 (*intp[2][3])(u32 x, const u8 *knots, const u8 *tab); /* [bv][u8, s8, u16] */
	void (*lumcurve)(u32 ch);
	void (*satcurve)(u32 ch);
	void (*ic_para)(u32 ch);				/* func_tmo_ic_para_update */
	void (*ramy)(u32 ch);					/* tisp_tmo_ramY_vi0_reg_refresh */
	void (*ddrv_init)(u32 ch);				/* tisp_tmo_s2s3_ddrV_init */
	void (*vi23_ctrl)(u32 ch);
	void (*vi23_refresh)(u32 ch);
	void (*disv)(u32 ch);					/* tisp_tmo_rcfg_reg_num_disV */
	void (*vi0_refresh)(u32 ch);
	void (*irq_set)(u32 ch, u32 irq);			/* system_irq_func_set */
};

static inline u32 t33_tmoR_pair(const u32 *st, u32 lo, u32 hi, u32 m)
{
	return ((st[hi / 4] & m) << 16) | (st[lo / 4] & m);
}

/*
 * TMO init block sizes, section / mode word offsets and tmoInfo state
 * byte offsets.  The grid words are filled by tmo size update; SEC and V
 * are the section pointer and the V table buffer the init stores.
 */
#define T33_TMOR_KSEG0		0x80000000U	/* added for the V table DMA address */

enum {
	T33_TMOR_MOD = 8,		/* TMO module id */
	T33_TMOR_SEC_OFF = 10140,	/* TMO bin section offset in tparamsP */
	T33_TMOR_INIT_MODE = 904,	/* stIspInitPar mode word */
	T33_TMOR_ST_BYTES = 10848,	/* tmoInfo state block */
	T33_TMOR_V_BYTES = 6000,	/* V table buffer (1500 words) */
	T33_TMOR_ST_ROWS = 0,		/* grid rows / columns / reciprocal / shift */
	T33_TMOR_ST_COLS = 4,
	T33_TMOR_ST_RECIP = 8,
	T33_TMOR_ST_SHIFT = 12,
	T33_TMOR_ST_ROWS_COPY = 1368,	/* copies of the four grid words */
	T33_TMOR_ST_COLS_COPY = 1372,
	T33_TMOR_ST_RECIP_COPY = 1376,
	T33_TMOR_ST_SHIFT_COPY = 1380,
	T33_TMOR_ST_SEC_PTR = 2732,	/* bin section pointer */
	T33_TMOR_ST_EV = 10808,		/* EV word */
	T33_TMOR_ST_EV_HI = 10812,	/* second EV word */
	T33_TMOR_ST_BV_IN = 10816,	/* interpolation input on the BV path */
	T33_TMOR_ST_V_PTR = 10832,	/* V table buffer pointer */
	T33_TMOR_ST_V_DMA = 10836,	/* V table buffer physical address */
	T33_TMOR_ST_FLAG = 10844,	/* byte flag: no 0x100 defaults when set */
};

/*
 * tmoInfo register image words: func_tmo_ic_para_update copies the
 * interpolated / parameter words into these state words, which the init
 * then packs into the TMO list slot / register writes below.  Each name
 * gives the slot the group feeds and the fields packed from it.
 */
enum {
	T33_TMOR_ST_S5 = 1384,		/* slot 5: two 8-bit fields */
	T33_TMOR_ST_S6 = 1392,		/* slot 6: two 8-bit fields */
	T33_TMOR_ST_S7 = 1400,		/* slot 7: four 8-bit fields */
	T33_TMOR_ST_S8 = 1416,		/* slot 8: two 13-bit fields */
	T33_TMOR_ST_S9 = 1424,		/* slot 9: 7 / 7 / 8 / 8-bit fields */
	T33_TMOR_ST_S10 = 1440,		/* slot 10: two 8-bit fields */
	T33_TMOR_ST_S11 = 1448,		/* slot 11: two 16-bit fields */
	T33_TMOR_ST_S12 = 1456,		/* slot 12: two 16-bit fields */
	T33_TMOR_ST_S13 = 1464,		/* slot 13: two 12-bit fields */
	T33_TMOR_ST_S14 = 1476,		/* slot 14: two 12-bit fields */
	T33_TMOR_ST_S15 = 1484,		/* slot 15: one 12-bit field */
	T33_TMOR_ST_S16 = 1472,		/* slot 16: one 2-bit field */
	T33_TMOR_ST_S17 = 1488,		/* slot 17: one 2-bit field */
	T33_TMOR_ST_S18 = 1492,		/* slot 18: two 12-bit fields */
	T33_TMOR_ST_S19 = 1500,		/* slot 19: one 10-bit field */
	T33_TMOR_ST_S20 = 1504,		/* slot 20: one 3-bit field */
	T33_TMOR_ST_S22 = 1700,		/* slot 22: 1 / 1 / 1 / 12-bit fields */
	T33_TMOR_ST_S24 = 2620,		/* slot 24: one 1-bit field */
	T33_TMOR_ST_S25 = 2624,		/* slot 25: 12 / 12 / 4-bit fields */
	T33_TMOR_ST_S26 = 2632,		/* slot 26: one 1-bit field */
	T33_TMOR_ST_S28 = 2720,		/* slot 28: two 4-bit fields */
	T33_TMOR_ST_S29 = 2728,		/* slot 29: one 1-bit field */
	T33_TMOR_ST_S36 = 1508,		/* slots 36..47: 12 pairs of 11-bit fields */
	T33_TMOR_ST_S48 = 1604,		/* slot 48: one 11-bit field */
	T33_TMOR_ST_S50 = 1608,		/* slots 50..53: 4 pairs of 13-bit fields */
	T33_TMOR_ST_S55 = 1640,		/* slots 55..58: 4 pairs of 9-bit fields (0x100 defaults) */
	T33_TMOR_ST_S60 = 1672,		/* slot 60: four 4-bit fields */
	T33_TMOR_ST_S61 = 1688,		/* slot 61: three 4-bit fields */
	T33_TMOR_ST_S63 = 1716,		/* slots 63..74: 12 pairs of 12-bit fields */
	T33_TMOR_ST_S75 = 1812,		/* slot 75: one 12-bit field */
	T33_TMOR_ST_S77 = 2640,		/* slots 77..86: 10 pairs of 12-bit fields */
};

/* tisp_tmo_init: par the parameter block (words 920 / 924 = the EV start value) */
static inline int t33_tmoR_init(const struct t33_tmoR_ops *o, u32 ch, const u8 *par, u8 **info,
				u8 *const *tparams, const u8 *cfg, u8 *refresh, const u8 *initpar,
				u32 *iadam, u16 *regnum)
{
	/* destination byte offset in the state, section offset, kind 0 u8 / 1 s8 / 2 u16 */
	static const struct { u16 dst, src; u8 kind; } ip[] = {
		{ 16, 12, 0 }, { 20, 23, 0 }, { 24, 34, 0 }, { 28, 45, 0 }, { 32, 56, 0 }, { 36, 67, 0 },
		{ 40, 78, 1 }, { 44, 89, 1 }, { 48, 100, 2 }, { 52, 122, 2 }, { 56, 144, 0 }, { 60, 155, 0 },
		{ 64, 166, 0 }, { 68, 177, 0 }, { 72, 188, 0 }, { 76, 199, 0 }, { 80, 210, 2 }, { 84, 232, 2 },
		{ 88, 254, 2 }, { 92, 276, 2 }, { 96, 298, 2 }, { 100, 320, 2 }, { 124, 352, 2 },
		{ 128, 374, 2 }, { 132, 396, 2 }, { 1256, 5488, 2 }, { 1260, 5510, 2 }, { 1268, 5533, 0 },
		{ 1352, 5584, 0 }, { 1356, 5595, 0 }, { 1360, 5606, 0 }, { 1364, 5618, 2 },
	};
	u32 c = ch & 0xff, regval, interp_x, mode;
	unsigned int i, bv_sel;
	const u8 *knots;
	u8 *sec;
	u32 *st;

#define W(off)	st[(off) / 4]
#define T33_TMOR_WR(s, a, val)	o->reg_write(c, T33_TMOR_MOD, *cfg ? (s) : (a), (val))
	*iadam = 10000;
	*regnum = 1701;
	if (o->module_register(c, T33_TMOR_MOD) < 0)
		o->warn_register();
	info[c] = (u8 *)o->kmalloc(T33_TMOR_ST_BYTES, 208);
	if (!info[c])
		o->warn_alloc();
	st = (u32 *)info[c];
	memset(st, 0, T33_TMOR_ST_BYTES);	/* (the vendor's further clears of parts of it change nothing) */
	sec = tparams[c] + T33_TMOR_SEC_OFF;
	W(T33_TMOR_ST_SEC_PTR) = (u32)(unsigned long)sec;
	W(T33_TMOR_ST_EV) = t33_le32(par + 924) << 22 | t33_le32(par + 920) >> 10;
	W(T33_TMOR_ST_EV_HI) = t33_le32(par + 924) >> 10;
	o->size_update(c);
	W(T33_TMOR_ST_COLS_COPY) = W(T33_TMOR_ST_COLS);
	W(T33_TMOR_ST_SHIFT_COPY) = W(T33_TMOR_ST_SHIFT);
	W(T33_TMOR_ST_ROWS_COPY) = W(T33_TMOR_ST_ROWS);
	W(T33_TMOR_ST_RECIP_COPY) = W(T33_TMOR_ST_RECIP);
	regval = ((W(T33_TMOR_ST_COLS) << 8) & 0xffff) | ((W(T33_TMOR_ST_RECIP) & 0xfff) << 16) |
	     (W(T33_TMOR_ST_ROWS) & 0xff);
	T33_TMOR_WR(3, 28704, regval);
	T33_TMOR_WR(4, 28708, W(T33_TMOR_ST_SHIFT_COPY) & 0x1f);
	T33_TMOR_WR(1, 28688, 0xffffffffU);
	o->modechange(c);
	o->bin_update(c);

	/* EV (section byte 0x1660 clear) or BV interpolations of the 11-point tables */
	sec = (u8 *)(unsigned long)W(T33_TMOR_ST_SEC_PTR);
	if (!sec[5728]) {
		bv_sel = 0;
		interp_x = W(T33_TMOR_ST_EV);
		knots = sec + 5732;
	} else {
		bv_sel = 1;
		interp_x = W(T33_TMOR_ST_BV_IN);
		knots = sec + 5640;
	}
	for (i = 0; i < ARRAY_SIZE(ip); i++)
		W(ip[i].dst) = o->intp[bv_sel][ip[i].kind](interp_x, knots, sec + ip[i].src);
	o->lumcurve(c);
	o->satcurve(c);
	o->ic_para(c);

	regval = t33_tmoR_pair(st, T33_TMOR_ST_S5, T33_TMOR_ST_S5 + 4, 0x7f);
	T33_TMOR_WR(5, 28712, regval);
	regval = t33_tmoR_pair(st, T33_TMOR_ST_S6, T33_TMOR_ST_S6 + 4, 0x7f);
	T33_TMOR_WR(6, 28716, regval);
	regval = ((W(T33_TMOR_ST_S7 + 4) << 8) & 0xffff) | ((W(T33_TMOR_ST_S7 + 8) & 0x7f) << 16) |
	     (W(T33_TMOR_ST_S7) & 0xff) | ((W(T33_TMOR_ST_S7 + 12) & 0x7f) << 24);
	T33_TMOR_WR(7, 28720, regval);
	regval = t33_tmoR_pair(st, T33_TMOR_ST_S8 + 4, T33_TMOR_ST_S8, 0x1fff);
	T33_TMOR_WR(8, 28724, regval);
	regval = (W(T33_TMOR_ST_S9) & 0x7f) | (W(T33_TMOR_ST_S9 + 12) << 24) |
	     ((W(T33_TMOR_ST_S9 + 4) & 0x7f) << 8) | ((W(T33_TMOR_ST_S9 + 8) & 0xff) << 16);
	T33_TMOR_WR(9, 28728, regval);
	regval = (W(T33_TMOR_ST_S10) & 0xff) | ((W(T33_TMOR_ST_S10 + 4) << 8) & 0xffff);
	T33_TMOR_WR(10, 28732, regval);
	regval = (W(T33_TMOR_ST_S11) & 0xffff) | (W(T33_TMOR_ST_S11 + 4) << 16);
	T33_TMOR_WR(11, 28736, regval);
	regval = (W(T33_TMOR_ST_S12) & 0xffff) | (W(T33_TMOR_ST_S12 + 4) << 16);
	T33_TMOR_WR(12, 28740, regval);
	regval = t33_tmoR_pair(st, T33_TMOR_ST_S13, T33_TMOR_ST_S13 + 4, 0xfff);
	T33_TMOR_WR(13, 28744, regval);
	regval = ((W(T33_TMOR_ST_S18 + 4) & 0xfff) << 12) | (W(T33_TMOR_ST_S18) & 0xfff);
	T33_TMOR_WR(18, 28764, regval);
	T33_TMOR_WR(19, 28768, W(T33_TMOR_ST_S19) & 0x3ff);
	for (i = 0; i < 12; i++)
		T33_TMOR_WR(36 + i, 28776, t33_tmoR_pair(st, T33_TMOR_ST_S36 + 8 * i,
							 T33_TMOR_ST_S36 + 4 + 8 * i, 0x7ff));
	T33_TMOR_WR(48, 28776, W(T33_TMOR_ST_S48) & 0x7ff);
	regval = (W(T33_TMOR_ST_S25) & 0xfff) | (W(T33_TMOR_ST_S25 + 12) << 28) |
	     ((W(T33_TMOR_ST_S25 + 4) & 0xfff) << 16);
	T33_TMOR_WR(25, 28804, regval);
	regval = ((W(T33_TMOR_ST_S28 + 4) << 4) & 0xff) | (W(T33_TMOR_ST_S28) & 0xf);
	T33_TMOR_WR(28, 28816, regval);
	T33_TMOR_WR(29, 28820, W(T33_TMOR_ST_S29) & 1);
	o->sys_write(28820, 1);
	T33_TMOR_WR(1, 28688, 0xffffffffU);

	if (!info[c][T33_TMOR_ST_FLAG])
		for (i = 0; i < 8; i++)
			W(1640 + 4 * i) = 256;
	T33_TMOR_WR(14, 28748, t33_tmoR_pair(st, T33_TMOR_ST_S14, T33_TMOR_ST_S14 + 4, 0xfff));
	T33_TMOR_WR(15, 28752, W(T33_TMOR_ST_S15) & 0xfff);
	T33_TMOR_WR(16, 28756, W(T33_TMOR_ST_S16) & 3);
	T33_TMOR_WR(17, 28760, (W(T33_TMOR_ST_S17) & 3) << 4);
	T33_TMOR_WR(20, 28772, W(T33_TMOR_ST_S20) & 7);
	for (i = 0; i < 4; i++)
		T33_TMOR_WR(50 + i, 28780, t33_tmoR_pair(st, T33_TMOR_ST_S50 + 8 * i,
							  T33_TMOR_ST_S50 + 4 + 8 * i, 0x1fff));
	for (i = 0; i < 4; i++)
		T33_TMOR_WR(55 + i, 28784, t33_tmoR_pair(st, 1640 + 8 * i, 1644 + 8 * i, 0x1ff));
	regval = (W(T33_TMOR_ST_S60) & 0xf) | ((W(T33_TMOR_ST_S60 + 4) & 0xf) << 8) |
	     ((W(T33_TMOR_ST_S60 + 8) & 0xf) << 16) | ((W(T33_TMOR_ST_S60 + 12) & 0xf) << 23);
	T33_TMOR_WR(60, 28788, regval);
	regval = (W(T33_TMOR_ST_S61) & 0xf) | ((W(T33_TMOR_ST_S61 + 4) & 0xf) << 8) |
	     ((W(T33_TMOR_ST_S61 + 8) & 0xf) << 16);
	T33_TMOR_WR(61, 28788, regval);
	regval = (W(T33_TMOR_ST_S22) & 1) | ((W(T33_TMOR_ST_S22 + 4) & 1) << 4) |
	     ((W(T33_TMOR_ST_S22 + 8) & 1) << 8) | ((W(T33_TMOR_ST_S22 + 12) & 0xfff) << 12);
	T33_TMOR_WR(22, 28792, regval);
	T33_TMOR_WR(24, 28800, W(T33_TMOR_ST_S24) & 1);
	T33_TMOR_WR(26, 28808, W(T33_TMOR_ST_S26) & 1);
	for (i = 0; i < 10; i++)
		T33_TMOR_WR(77 + i, 28812, t33_tmoR_pair(st, T33_TMOR_ST_S77 + 8 * i,
							 T33_TMOR_ST_S77 + 4 + 8 * i, 0xfff));
	for (i = 0; i < 12; i++)
		T33_TMOR_WR(63 + i, 28796, t33_tmoR_pair(st, T33_TMOR_ST_S63 + 8 * i,
							 T33_TMOR_ST_S63 + 4 + 8 * i, 0xfff));
	T33_TMOR_WR(75, 28796, W(T33_TMOR_ST_S75) & 0xfff);
	o->ramy(c);
	T33_TMOR_WR(1, 28688, 0xffffffffU);
	*refresh = 1;

	/* the V table buffer and its DMA address */
	W(T33_TMOR_ST_V_PTR) = (u32)(unsigned long)o->kmalloc(T33_TMOR_V_BYTES, 208);
	W(T33_TMOR_ST_V_DMA) = W(T33_TMOR_ST_V_PTR) + T33_TMOR_KSEG0;
	o->ddrv_init(c);
	mode = t33_le32(initpar + T33_TMOR_INIT_MODE);
	if (mode >= 3) {
		o->vi23_ctrl(c);
		o->vi23_refresh(c);
	} else {
		o->disv(c);
		o->vi0_refresh(c);
	}
	o->ramy(c);
	o->irq_set(c, 9);
	o->irq_set(c, 42);
	o->irq_set(c, 11);
	return 0;
#undef T33_TMOR_WR
#undef W
}

#endif /* TX_ISP_T33_TMOR_H */
