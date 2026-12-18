/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 MSCA block init (vendor tisp_msca_t33_init): per-channel attribute and
 * info blocks, then the register defaults of the three output channels, either
 * as list slots (cfg mode != 0) or as register addresses (cfg mode 0), written
 * through tisp_reg_write_t33 (module 23).
 * The callees keep their vendor symbol names (asm labels), so no prototype of
 * another header can clash with these declarations.
 */
#ifndef TX_ISP_T33_MSCAINIT_H
#define TX_ISP_T33_MSCAINIT_H

#include "tx_isp_t33_blk.h"
#include "tx_isp_t33_msca.h"

extern void *t33_msca_kmalloc(u32 size, u32 flags) __asm__("private_kmalloc");
extern int t33_msca_isp_printf(int lvl, const char *fmt, ...) __asm__("isp_printf");
extern int t33_msca_printk(const char *fmt, ...) __asm__("printk");
extern int t33_msca_reg_module(u32 chn, u32 mod, void *reg_init) __asm__("tisp_rcfg_module_register");
extern int t33_msca_regw(u32 chn, u32 mod, u32 slot_or_addr, u32 val) __asm__("tisp_reg_write_t33");
extern int t33_msca_sysw(u32 addr, u32 val) __asm__("system_reg_write");
extern int t33_msca_irq_set(u32 chn, u32 irq, void *fn) __asm__("system_irq_func_set");

static inline u32 t33_msca_h(const u8 *p)
{
	return *(const u16 *)p;
}

static inline void t33_msca_sh(u8 *p, u32 v)
{
	*(u16 *)p = (u16)v;
}

/* one register default: list slot in cfg mode, register address otherwise */
static inline void t33_msca_wr(u8 chn, u8 cfg, u32 slot, u32 addr, u32 val)
{
	t33_msca_regw(chn, T33_MOD_MSCA, cfg ? slot : addr, val);
}

/* coefficient port list: n writes to one port, two big and two small defaults */
static inline void t33_msca_coef(u8 chn, u8 cfg, u32 slot, u32 addr, u32 n, u32 big0, u32 big1,
				 u32 sm0, u32 sm1)
{
	u32 k, v;

	for (k = 0; k < n; k++) {
		v = 0;
		if (k == big0 || k == big1)
			v = 0x8000000;
		else if (k == sm0 || k == sm1)
			v = 0x800;
		t33_msca_wr(chn, cfg, slot + k, addr, v);
	}
}

/* block sizes and the init parameter / attr / info layout the init fills */
#define T33_MSCAINIT_ATTR_BYTES	6036
#define T33_MSCAINIT_INFO_BYTES	368

enum {
	T33_MSCAINIT_PAR_W = 16,	/* input width u16 in par */
	T33_MSCAINIT_PAR_H = 18,	/* input height u16 in par */
	T33_MSCAINIT_ENTRY_STRIDE = 22,	/* per output channel zoom / crop entry */
	T33_MSCAINIT_ZOOM_W = 2,	/* zoom window width / height (default input) */
	T33_MSCAINIT_ZOOM_H = 4,
	T33_MSCAINIT_ZOOM_X = 6,	/* zoom window origin, cleared at init */
	T33_MSCAINIT_ZOOM_Y = 8,
	T33_MSCAINIT_SCALE_W = 10,	/* scaled channel size */
	T33_MSCAINIT_SCALE_H = 12,
	T33_MSCAINIT_CROP_W = 14,	/* channel crop size */
	T33_MSCAINIT_CROP_H = 16,
	T33_MSCAINIT_CROP_X = 18,	/* channel crop origin, cleared at init */
	T33_MSCAINIT_CROP_Y = 20,
	T33_MSCAINIT_ATTR_IN_W = 66,	/* input image width / height */
	T33_MSCAINIT_ATTR_IN_H = 68,
	T33_MSCAINIT_ATTR_CROP_W = 70,	/* default crop / scale width / height */
	T33_MSCAINIT_ATTR_CROP_H = 72,
	T33_MSCAINIT_ATTR_CROP_X = 74,	/* default crop origin, cleared at init */
	T33_MSCAINIT_ATTR_CROP_Y = 76,
	T33_MSCAINIT_ATTR_STREAM_FLAG = 6032,	/* per channel stream-on flag */
	T33_MSCAINIT_INFO_CURVE_PTR = 4,	/* info word 1: second section part */
	T33_MSCAINIT_SEC_U32 = 44,	/* u32 word 44 of the section 25 copy */
	T33_MSCAINIT_TPARAM_MSCA = 0xa30c,	/* tparamsP offset: MSCA parameters */
	T33_MSCAINIT_TPARAM_CURVE = 0xa3e8,	/* tparamsP offset: second part */
	T33_MSCAINIT_CH_SLOT_STRIDE = 30,	/* list 23 slot stride per channel */
	T33_MSCAINIT_CH_REG_STRIDE = 256,	/* direct register stride per channel */
};

/*
 * tisp_msca_t33_init: par = size block (u16 width at T33_MSCAINIT_PAR_W,
 * height at T33_MSCAINIT_PAR_H), init_flag = stIspInitPar word 904,
 * cfg = mscaCfgMode.
 */
static inline int t33_msca_t33_init(u8 chn, const u8 *par, u8 **attr_tab, u8 **info_tab, u32 *osd_info,
				    u8 *const *tparams, u32 init_flag, u8 cfg, void *reg_init,
				    void *frame_irq)
{
	u8 *attr, *info, *b;
	u32 i, slot_off, reg_off, width_sel, w = t33_msca_h(par + T33_MSCAINIT_PAR_W),
	    h = t33_msca_h(par + T33_MSCAINIT_PAR_H);
	int ret;

	attr = t33_msca_kmalloc(T33_MSCAINIT_ATTR_BYTES, 208);
	attr_tab[chn] = attr;
	if (!attr) {
		t33_msca_isp_printf(2, "%s: msca attr alloc failed\n", __func__, 1500);
		return -12;
	}
	memset(attr, 0, T33_MSCAINIT_ATTR_BYTES);
	t33_msca_sh(attr + T33_MSCAINIT_ATTR_IN_W, w);
	t33_msca_sh(attr + T33_MSCAINIT_ATTR_IN_H, h);
	*osd_info = 0;
	t33_msca_isp_printf(0, "%s: msca size %u x %u\n", __func__, 1508, w, h);
	ret = t33_msca_reg_module(chn, T33_MOD_MSCA, reg_init);
	if (ret < 0)
		t33_msca_printk("%s[%d]: msca rcfg register failed %d\n", __func__, 1513, ret);
	t33_msca_sh(attr + T33_MSCAINIT_ATTR_CROP_X, 0);
	t33_msca_sh(attr + T33_MSCAINIT_ATTR_CROP_Y, 0);
	t33_msca_sh(attr + T33_MSCAINIT_ATTR_CROP_W, w);
	t33_msca_sh(attr + T33_MSCAINIT_ATTR_CROP_H, h);
	t33_msca_wr(chn, cfg, 23, 0xf0090, 0);
	t33_msca_wr(chn, cfg, 24, 0xf0094, t33_msca_h(attr + T33_MSCAINIT_ATTR_CROP_W) << 16 |
		    t33_msca_h(attr + T33_MSCAINIT_ATTR_CROP_H));

	info = t33_msca_kmalloc(T33_MSCAINIT_INFO_BYTES, 208);
	info_tab[chn] = info;
	if (!info) {
		t33_msca_isp_printf(2, "%s: msca info alloc failed\n", __func__, 1528);
		return -12;
	}
	memset(info, 0, T33_MSCAINIT_INFO_BYTES);
	*(u8 **)info = tparams[chn] + 0xa30c;
	*(u8 **)(info + T33_MSCAINIT_INFO_CURVE_PTR) = tparams[chn] + T33_MSCAINIT_TPARAM_CURVE;

	for (i = 0; i < 3; i++) {
		slot_off = T33_MSCAINIT_CH_SLOT_STRIDE * i;
		reg_off = T33_MSCAINIT_CH_REG_STRIDE * i;
		b = attr + T33_MSCAINIT_ENTRY_STRIDE * i;
		t33_msca_sh(b + T33_MSCAINIT_ZOOM_W, w);
		t33_msca_sh(b + T33_MSCAINIT_ZOOM_H, h);
		t33_msca_sh(b + T33_MSCAINIT_ZOOM_X, 0);
		t33_msca_sh(b + T33_MSCAINIT_ZOOM_Y, 0);
		t33_msca_sh(b + T33_MSCAINIT_SCALE_W, w);
		t33_msca_sh(b + T33_MSCAINIT_SCALE_H, h);
		t33_msca_sh(b + T33_MSCAINIT_CROP_W, w);
		t33_msca_sh(b + T33_MSCAINIT_CROP_H, h);
		t33_msca_sh(b + T33_MSCAINIT_CROP_X, 0);
		t33_msca_sh(b + T33_MSCAINIT_CROP_Y, 0);
		attr[T33_MSCAINIT_ATTR_STREAM_FLAG + i] = 1;

		t33_msca_wr(chn, cfg, 26 + slot_off, 0xf0100 + reg_off, 0);
		if (init_flag == 1 && cfg)
			width_sel = 2 * (i + 202);
		else
			width_sel = cfg ? 53 + slot_off : 0xf0170 + reg_off;
		t33_msca_regw(chn, T33_MOD_MSCA, width_sel, t33_msca_h(b + T33_MSCAINIT_ZOOM_W));
		t33_msca_wr(chn, cfg, 27 + slot_off, 0xf0104 + reg_off, t33_msca_h(b + 10) << 16 | t33_msca_h(b + 12));
		t33_msca_wr(chn, cfg, 28 + slot_off, 0xf0108 + reg_off, 0);
		t33_msca_wr(chn, cfg, 29 + slot_off, 0xf010c + reg_off, t33_msca_h(b + T33_MSCAINIT_CROP_W) << 16 |
			    t33_msca_h(b + T33_MSCAINIT_CROP_H));
		t33_msca_wr(chn, cfg, 30 + slot_off, 0xf0110 + reg_off, 16384);
		t33_msca_wr(chn, cfg, 31 + slot_off, 0xf0114 + reg_off, 16384);
		if (i != 0)
			t33_msca_wr(chn, cfg, 54 + slot_off, 0xf0174 + reg_off,
				    *(const u32 *)(*(u8 **)info_tab[chn] + T33_MSCAINIT_SEC_U32));
		if (init_flag != 1)
			t33_msca_wr(chn, cfg, 35 + slot_off, 0xf0128 + reg_off, 0);
		else
			t33_msca_sysw(0xf0128 + reg_off, 0);
		t33_msca_wr(chn, cfg, 34 + slot_off, 0xf0124 + reg_off, 0xffffffff);
		t33_msca_wr(chn, cfg, 6, 0xf004c, 0x77);

		if (i == 0)
			t33_msca_coef(chn, cfg, 204, 0xf0560, 28, 0, 9, 18, 23);
		else if (i == 1)
			t33_msca_coef(chn, cfg, 233, 0xf0570, 34, 0, 27, 10, 22);
		else
			t33_msca_coef(chn, cfg, 268, 0xf0580, 34, 0, 27, 10, 22);

		if (init_flag == 1) {
			t33_msca_wr(chn, cfg, 44 + slot_off, 0xf014c + reg_off, 0);
			t33_msca_wr(chn, cfg, 52 + slot_off, 0xf016c + reg_off, 0);
		}
		if (init_flag != 1) {
			t33_msca_wr(chn, cfg, 44 + slot_off, 0xf014c + reg_off, 2);
			t33_msca_wr(chn, cfg, 52 + slot_off, 0xf016c + reg_off, 2);
		}
	}
	t33_msca_wr(chn, cfg, 3, 0xf0040, 0);
	t33_msca_wr(chn, cfg, 1, 0xf0010, 1);
	t33_msca_irq_set(chn, 33, frame_irq);
	return 0;
}

#endif /* TX_ISP_T33_MSCAINIT_H */
