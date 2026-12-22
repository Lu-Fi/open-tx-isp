/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 TMO block Q: tisp_tmo_ev_update, tisp_tmo_deinit and
 * tisp_tmo_tmo_soft_process (the per-frame soft process).
 *
 * The block state is the vendor's tmoInfo[ch] byte block; its word at 2732
 * points at the bin section, section + 5640 / 5732 are the BV / EV knot
 * tables.  The register writes go through tisp_reg_write_t33 (list 8; the
 * tmoCfgMode path picks the list slot instead of the register).
 */
#ifndef TX_ISP_T33_TMOQ_H
#define TX_ISP_T33_TMOQ_H

#include "tx_isp_t33_blk.h"
#include "tx_isp_t33_regprog.h"
#include "tx_isp_t33_intp.h"
#include "tx_isp_t33_intp2.h"

/* tmoInfo[ch] byte offsets */
#define T33_TMOQ_SEC_OFF	2732	/* bin section pointer */
#define T33_TMOQ_SEL		5728	/* section byte: non-zero selects BV, zero EV */
#define T33_TMOQ_EVKNOT		5732
#define T33_TMOQ_BVKNOT		5640
#define T33_TMOQ_EV		10808
#define T33_TMOQ_BV		10812
#define T33_TMOQ_GAIN		10816
#define T33_TMOQ_DDRV		10832	/* V table buffer pointer */
#define T33_TMOQ_FLAG		10844	/* soft process "done" flag */

/* hardware / other-block callees */
struct t33_tmoq_ops {
	int (*reg_write)(u32 ch, u32 a1, u32 reg, u32 val);	/* tisp_reg_write_t33 */
	void (*sys_write)(u32 addr, u32 val);			/* system_reg_write */
	void (*lumcurve)(u32 ch);				/* tisp_tmo_tmo_lumcurve_ev_interp */
	void (*satcurve)(u32 ch);				/* tisp_tmo_tmo_satcurve_ev_interp */
	void (*ramy)(u32 ch);					/* tisp_tmo_ramY_vi0_reg_refresh */
	void (*ic_para)(u32 ch);				/* func_tmo_ic_para_update */
	void (*kfree)(void *p);					/* private_kfree */
	int (*module_release)(u32 ch, u32 n);			/* tisp_rcfg_module_release */
	void (*release_err)(int ret);				/* printk of the failed release */
	void (*ramv)(u32 ch);					/* tisp_tmo_ramV_vi0_reg_refresh */
	int (*cfg_trig)(u32 ch, u32 mod);			/* tisp_rcfg_module_cfg_trig */
};

static inline u32 t33_tmoq_w(const u8 *v, u32 off)
{
	return *(const u32 *)(v + off);
}

/* ((hi & m) << 16) | (lo & m) with the words at byte offsets lo / lo + 4 */
static inline u32 t33_tmoq_pair(const u8 *v, u32 lo, u32 m)
{
	return ((t33_tmoq_w(v, lo + 4) & m) << 16) | (t33_tmoq_w(v, lo) & m);
}

/* the EV / BV interpolated words: { block word, section offset, table type } */
enum { T33_TMOQ_U8, T33_TMOQ_S8, T33_TMOQ_U16 };

struct t33_tmoq_ip {
	u16 word;
	u16 off;
	u8 type;
};

static const struct t33_tmoq_ip t33_tmoq_ips[] = {
	{ 4, 12, T33_TMOQ_U8 }, { 5, 23, T33_TMOQ_U8 }, { 6, 34, T33_TMOQ_U8 },
	{ 7, 45, T33_TMOQ_U8 }, { 8, 56, T33_TMOQ_U8 }, { 9, 67, T33_TMOQ_U8 },
	{ 10, 78, T33_TMOQ_S8 }, { 11, 89, T33_TMOQ_S8 }, { 12, 100, T33_TMOQ_U16 },
	{ 13, 122, T33_TMOQ_U16 }, { 14, 144, T33_TMOQ_U8 }, { 15, 155, T33_TMOQ_U8 },
	{ 16, 166, T33_TMOQ_U8 }, { 17, 177, T33_TMOQ_U8 }, { 18, 188, T33_TMOQ_U8 },
	{ 19, 199, T33_TMOQ_U8 }, { 20, 210, T33_TMOQ_U16 }, { 21, 232, T33_TMOQ_U16 },
	{ 22, 254, T33_TMOQ_U16 }, { 23, 276, T33_TMOQ_U16 }, { 24, 298, T33_TMOQ_U16 },
	{ 25, 320, T33_TMOQ_U16 }, { 31, 352, T33_TMOQ_U16 }, { 32, 374, T33_TMOQ_U16 },
	{ 33, 396, T33_TMOQ_U16 }, { 314, 5488, T33_TMOQ_U16 }, { 315, 5510, T33_TMOQ_U16 },
	{ 317, 5533, T33_TMOQ_U8 }, { 338, 5584, T33_TMOQ_U8 }, { 339, 5595, T33_TMOQ_U8 },
	{ 340, 5606, T33_TMOQ_U8 }, { 341, 5618, T33_TMOQ_U16 },
};

/* one point of a section table t (knots e) at x, by EV (bv 0) or by BV */
static inline u32 t33_tmoq_intp(int bv, u32 x, const u8 *e, const u8 *t, u8 type)
{
	switch (type) {
	case T33_TMOQ_U8:
		return bv ? t33_bv_intp_u8(x, e, t) : t33_ev_intp_u8(x, e, t);
	case T33_TMOQ_S8:
		return (u32)(bv ? t33_bv_intp_s8(x, e, t) : t33_ev_intp_s8(x, e, t));
	default:
		return bv ? t33_bv_intp_u16(x, e, t) : t33_ev_intp_u16(x, e, t);
	}
}

/*
 * The TMO register stores of tisp_tmo_ev_update (list 8): list slot, register
 * (cfgmode 0), fields of the block words; register 0x7068 takes 13 values
 * in a row (slots 36..48).
 */
struct t33_tmoq_reg {
	u8 slot;
	u16 reg;
	struct t33_rfld f[4];
};

#define F	T33_F

static const struct t33_tmoq_reg t33_tmoq_regs[] = {
	{  5, 0x7028, { F(0x15a, 7, 0), F(0x15b, 7, 16) } },
	{  6, 0x702c, { F(0x15c, 7, 0), F(0x15d, 7, 16) } },
	{  7, 0x7030, { F(0x15e, 8, 0), F(0x15f, 8, 8), F(0x160, 7, 16), F(0x161, 7, 24) } },
	{  8, 0x7034, { F(0x163, 13, 0), F(0x162, 13, 16) } },
	{  9, 0x7038, { F(0x164, 7, 0), F(0x165, 7, 8), F(0x166, 8, 16), F(0x167, 8, 24) } },
	{ 10, 0x703c, { F(0x168, 8, 0), F(0x169, 8, 8) } },
	{ 11, 0x7040, { F(0x16a, 16, 0), F(0x16b, 16, 16) } },
	{ 12, 0x7044, { F(0x16c, 16, 0), F(0x16d, 16, 16) } },
	{ 13, 0x7048, { F(0x16e, 12, 0), F(0x16f, 12, 16) } },
	{ 18, 0x705c, { F(0x175, 12, 0), F(0x176, 12, 12) } },
	{ 19, 0x7060, { F(0x177, 10, 0) } },
	{ 36, 0x7068, { F(0x179, 11, 0), F(0x17a, 11, 16) } },
	{ 37, 0x7068, { F(0x17b, 11, 0), F(0x17c, 11, 16) } },
	{ 38, 0x7068, { F(0x17d, 11, 0), F(0x17e, 11, 16) } },
	{ 39, 0x7068, { F(0x17f, 11, 0), F(0x180, 11, 16) } },
	{ 40, 0x7068, { F(0x181, 11, 0), F(0x182, 11, 16) } },
	{ 41, 0x7068, { F(0x183, 11, 0), F(0x184, 11, 16) } },
	{ 42, 0x7068, { F(0x185, 11, 0), F(0x186, 11, 16) } },
	{ 43, 0x7068, { F(0x187, 11, 0), F(0x188, 11, 16) } },
	{ 44, 0x7068, { F(0x189, 11, 0), F(0x18a, 11, 16) } },
	{ 45, 0x7068, { F(0x18b, 11, 0), F(0x18c, 11, 16) } },
	{ 46, 0x7068, { F(0x18d, 11, 0), F(0x18e, 11, 16) } },
	{ 47, 0x7068, { F(0x18f, 11, 0), F(0x190, 11, 16) } },
	{ 48, 0x7068, { F(0x191, 11, 0) } },
	{ 25, 0x7084, { F(0x290, 12, 0), F(0x291, 12, 16), F(0x293, 4, 28) } },
	{ 28, 0x7090, { F(0x2a8, 4, 0), F(0x2a9, 4, 4) } },
	{ 29, 0x7094, { F(0x2aa, 1, 0) } },
};

#undef F

/* tisp_tmo_ev_update: ev (64 bit EV word), gain; interpolations, curves, ic update, register writes */
static inline void t33_tmo_ev_update(u8 *const *info, u8 cfgmode, u8 *refresh, u32 ch, unsigned long long ev,
				     u32 gain, const struct t33_tmoq_ops *o)
{
	u8 *v0 = info[ch];
	u32 c = ch & 0xff;
	u8 *v, *s;
	const u8 *k;
	u32 x, y;
	unsigned int n;
	int sel;

	*(u32 *)(v0 + T33_TMOQ_GAIN) = gain;
	*(u32 *)(v0 + T33_TMOQ_EV) = (u32)(ev >> 10);
	*(u32 *)(v0 + T33_TMOQ_BV) = (u32)(ev >> 42);
	v = info[c];
	s = *(u8 **)(v + T33_TMOQ_SEC_OFF);
	x = t33_tmoq_w(v, T33_TMOQ_EV);
	y = t33_tmoq_w(v, T33_TMOQ_GAIN);
	sel = s[T33_TMOQ_SEL];
	k = s + (sel ? T33_TMOQ_BVKNOT : T33_TMOQ_EVKNOT);
	for (n = 0; n < ARRAY_SIZE(t33_tmoq_ips); n++)
		((u32 *)v)[t33_tmoq_ips[n].word] = t33_tmoq_intp(sel, sel ? y : x, k, s + t33_tmoq_ips[n].off,
								 t33_tmoq_ips[n].type);
	o->lumcurve(ch);
	o->satcurve(ch);
	o->ic_para(c);
	v = info[c];
	for (n = 0; n < ARRAY_SIZE(t33_tmoq_regs); n++)
		o->reg_write(c, 8, cfgmode ? t33_tmoq_regs[n].slot : t33_tmoq_regs[n].reg,
			     t33_rpack((const u32 *)v, t33_tmoq_regs[n].f, ARRAY_SIZE(t33_tmoq_regs[n].f)));
	o->sys_write(28820, 1);
	o->reg_write(c, 8, cfgmode ? 1 : 28688, 0xffffffffU);
	o->ramy(ch);
	o->reg_write(ch, 8, cfgmode ? 1 : 28688, 0xffffffffU);
	*refresh = 1;
}

/* tisp_tmo_deinit */
static inline void t33_tmo_deinit(u8 **info, u8 *mulsensor, const struct t33_tmoq_ops *o, u32 ch)
{
	u32 c = ch & 0xff;
	u8 *v = info[c];
	int r;

	if (v) {
		if (*(void **)(v + T33_TMOQ_DDRV)) {
			o->kfree(*(void **)(v + T33_TMOQ_DDRV));
			*(void **)(info[c] + T33_TMOQ_DDRV) = 0;
		}
		o->kfree(info[c]);
		info[c] = 0;
	}
	*mulsensor = 0;
	r = o->module_release(c, 8);
	if (r < 0)
		o->release_err(r);
}

static inline void t33_tmo_list8_write(u8 *v, u8 cfgmode, const struct t33_tmoq_ops *o, u32 c, u32 ch);

/* tisp_tmo_tmo_soft_process */
static inline void t33_tmo_soft_process(u8 *const *info, u8 cfgmode, u8 *refresh, const struct t33_tmoq_ops *o,
					u32 ch)
{
	u8 *v = info[ch];
	u32 c = ch & 0xff;

	if (v[T33_TMOQ_FLAG])
		return;
	v[T33_TMOQ_FLAG] = 1;
	o->ic_para(c);
	t33_tmo_list8_write(info[c], cfgmode, o, c, ch);
	*refresh = 1;
}

/*
 * tisp_tmo_s0s1_overflow_process (vendor 0xe7638; lib_tisp_intp_handler calls it when the ISP error status
 * 0x30068 is non-zero and stIspInitPar 904 < 3): for every channel below nch (stIspInitPar 904) it clears the
 * flags 10844 / 10845, runs tisp_tmo_ramV_vi0_reg_refresh, writes the tmoInfo words to list 8 as the soft
 * process does (the eight gains reset to 256 as the cleared flag asks) and, with a single channel, triggers the
 * list (tisp_rcfg_module_cfg_trig (ch, 8)).  It does not set the refresh byte.  nch is read again at the end
 * as the vendor does (stIspInitPar is a plain global).
 */
static inline void t33_tmo_overflow_process(u8 *const *info, u8 cfgmode, const volatile u32 *nch,
					    const struct t33_tmoq_ops *o)
{
	u32 ch;

	for (ch = 0; ch < *nch; ch = (ch + 1) & 0xff) {
		info[ch][T33_TMOQ_FLAG] = 0;
		info[ch][T33_TMOQ_FLAG + 1] = 0;
		o->ramv(ch);
		t33_tmo_list8_write(info[ch], cfgmode, o, ch, ch);
		if (*nch == 1)
			o->cfg_trig(ch, 8);
	}
}

/* the list 8 write sequence shared by the soft process and the overflow process */
static inline void t33_tmo_list8_write(u8 *v, u8 cfgmode, const struct t33_tmoq_ops *o, u32 c, u32 ch)
{
	u32 regval;
	unsigned int i;

	if (!v[T33_TMOQ_FLAG]) {
		for (i = 0; i < 8; i++)
			*(u32 *)(v + 1640 + 4 * i) = 256;
	}
	regval = ((t33_tmoq_w(v, 1480) & 0xfff) << 16) | (t33_tmoq_w(v, 1476) & 0xfff);
	o->reg_write(c, 8, cfgmode ? 14 : 28748, regval);
	regval = t33_tmoq_w(v, 1484) & 0xfff;
	o->reg_write(c, 8, cfgmode ? 15 : 28752, regval);
	regval = t33_tmoq_w(v, 1472) & 3;
	o->reg_write(c, 8, cfgmode ? 16 : 28756, regval);
	regval = (t33_tmoq_w(v, 1488) & 3) << 4;
	o->reg_write(c, 8, cfgmode ? 17 : 28760, regval);
	regval = t33_tmoq_w(v, 1504) & 7;
	o->reg_write(c, 8, cfgmode ? 20 : 28772, regval);
	o->reg_write(c, 8, cfgmode ? 50 : 28780, t33_tmoq_pair(v, 1608, 0x1fff) & ~0U);
	o->reg_write(c, 8, cfgmode ? 51 : 28780, ((t33_tmoq_w(v, 1620) & 0x1fff) << 16) | (t33_tmoq_w(v, 1616) & 0x1fff));
	o->reg_write(c, 8, cfgmode ? 52 : 28780, ((t33_tmoq_w(v, 1628) & 0x1fff) << 16) | (t33_tmoq_w(v, 1624) & 0x1fff));
	o->reg_write(c, 8, cfgmode ? 53 : 28780, ((t33_tmoq_w(v, 1636) & 0x1fff) << 16) | (t33_tmoq_w(v, 1632) & 0x1fff));
	o->reg_write(c, 8, cfgmode ? 55 : 28784, ((t33_tmoq_w(v, 1644) & 0x1ff) << 16) | (t33_tmoq_w(v, 1640) & 0x1ff));
	o->reg_write(c, 8, cfgmode ? 56 : 28784, ((t33_tmoq_w(v, 1652) & 0x1ff) << 16) | (t33_tmoq_w(v, 1648) & 0x1ff));
	o->reg_write(c, 8, cfgmode ? 57 : 28784, ((t33_tmoq_w(v, 1660) & 0x1ff) << 16) | (t33_tmoq_w(v, 1656) & 0x1ff));
	o->reg_write(c, 8, cfgmode ? 58 : 28784, ((t33_tmoq_w(v, 1668) & 0x1ff) << 16) | (t33_tmoq_w(v, 1664) & 0x1ff));
	regval = ((t33_tmoq_w(v, 1676) & 0xf) << 8) | ((t33_tmoq_w(v, 1680) & 0xf) << 16) | (t33_tmoq_w(v, 1672) & 0xf) |
	     ((t33_tmoq_w(v, 1684) & 0xf) << 23);
	o->reg_write(c, 8, cfgmode ? 60 : 28788, regval);
	regval = ((t33_tmoq_w(v, 1692) & 0xf) << 8) | ((t33_tmoq_w(v, 1696) & 0xf) << 16) | (t33_tmoq_w(v, 1688) & 0xf);
	o->reg_write(c, 8, cfgmode ? 61 : 28788, regval);
	regval = ((t33_tmoq_w(v, 1704) & 1) << 4) | ((t33_tmoq_w(v, 1708) & 1) << 8) | (t33_tmoq_w(v, 1700) & 1) |
	     ((t33_tmoq_w(v, 1712) & 0xfff) << 12);
	o->reg_write(c, 8, cfgmode ? 22 : 28792, regval);
	regval = t33_tmoq_w(v, 2620) & 1;
	o->reg_write(c, 8, cfgmode ? 24 : 28800, regval);
	regval = t33_tmoq_w(v, 2632) & 1;
	o->reg_write(c, 8, cfgmode ? 26 : 28808, regval);
	o->reg_write(c, 8, cfgmode ? 77 : 28812, t33_tmoq_pair(v, 2640, 0xfff) & ~0U);
	o->reg_write(c, 8, cfgmode ? 78 : 28812, ((t33_tmoq_w(v, 2652) & 0xfff) << 16) | (t33_tmoq_w(v, 2648) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 79 : 28812, ((t33_tmoq_w(v, 2660) & 0xfff) << 16) | (t33_tmoq_w(v, 2656) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 80 : 28812, ((t33_tmoq_w(v, 2668) & 0xfff) << 16) | (t33_tmoq_w(v, 2664) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 81 : 28812, ((t33_tmoq_w(v, 2676) & 0xfff) << 16) | (t33_tmoq_w(v, 2672) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 82 : 28812, ((t33_tmoq_w(v, 2684) & 0xfff) << 16) | (t33_tmoq_w(v, 2680) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 83 : 28812, ((t33_tmoq_w(v, 2692) & 0xfff) << 16) | (t33_tmoq_w(v, 2688) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 84 : 28812, ((t33_tmoq_w(v, 2700) & 0xfff) << 16) | (t33_tmoq_w(v, 2696) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 85 : 28812, ((t33_tmoq_w(v, 2708) & 0xfff) << 16) | (t33_tmoq_w(v, 2704) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 86 : 28812, ((t33_tmoq_w(v, 2716) & 0xfff) << 16) | (t33_tmoq_w(v, 2712) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 63 : 28796, ((t33_tmoq_w(v, 1720) & 0xfff) << 16) | (t33_tmoq_w(v, 1716) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 64 : 28796, ((t33_tmoq_w(v, 1728) & 0xfff) << 16) | (t33_tmoq_w(v, 1724) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 65 : 28796, ((t33_tmoq_w(v, 1736) & 0xfff) << 16) | (t33_tmoq_w(v, 1732) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 66 : 28796, ((t33_tmoq_w(v, 1744) & 0xfff) << 16) | (t33_tmoq_w(v, 1740) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 67 : 28796, ((t33_tmoq_w(v, 1752) & 0xfff) << 16) | (t33_tmoq_w(v, 1748) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 68 : 28796, ((t33_tmoq_w(v, 1760) & 0xfff) << 16) | (t33_tmoq_w(v, 1756) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 69 : 28796, ((t33_tmoq_w(v, 1768) & 0xfff) << 16) | (t33_tmoq_w(v, 1764) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 70 : 28796, ((t33_tmoq_w(v, 1776) & 0xfff) << 16) | (t33_tmoq_w(v, 1772) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 71 : 28796, ((t33_tmoq_w(v, 1784) & 0xfff) << 16) | (t33_tmoq_w(v, 1780) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 72 : 28796, ((t33_tmoq_w(v, 1792) & 0xfff) << 16) | (t33_tmoq_w(v, 1788) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 73 : 28796, ((t33_tmoq_w(v, 1800) & 0xfff) << 16) | (t33_tmoq_w(v, 1796) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 74 : 28796, ((t33_tmoq_w(v, 1808) & 0xfff) << 16) | (t33_tmoq_w(v, 1804) & 0xfff));
	o->reg_write(c, 8, cfgmode ? 75 : 28796, t33_tmoq_w(v, 1812) & 0xfff);
	o->reg_write(ch, 8, cfgmode ? 1 : 28688, 0xffffffffU);
}

#endif /* TX_ISP_T33_TMOQ_H */
