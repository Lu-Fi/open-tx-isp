/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) channel context set-up: tisp_awb_init and tisp_defog_init.
 *
 * Both functions allocate their state blocks, fill the defaults, derive a few
 * geometry values and call out to other blocks.  The allocations, memset /
 * memcpy and every call to another function go through t33_i9_ops, so the
 * caller (driver or binary oracle) supplies them.
 *
 * Note: MIPS div / divu by zero is undefined; the emulated core divides by 1,
 * which the helpers below mirror.
 */
#ifndef TX_ISP_T33_I9F_H
#define TX_ISP_T33_I9F_H

#include "tx_isp_t33_blk.h"

enum {
	T33_I9_RCFG,		/* tisp_rcfg_module_register(ch, module) */
	T33_I9_ERR,		/* isp_printf(2, ...) */
	T33_I9_AWB_MALLOC_INFO,	/* tisp_awb_malloc_info(ch) */
	T33_I9_AWB_PARAMS,	/* tisp_awb_params_refresh(ch, par) */
	T33_I9_AWB_SHOW,	/* tisp_awb_show_para_update(ch) */
	T33_I9_EVENT,		/* tisp_event_set_cb(ch, ev) */
	T33_I9_RISCV,		/* tisp_awb_set_riscv_param(ch) */
	T33_I9_HW,		/* tisp_awb_set_hardware_param(ch) */
	T33_I9_GAIN,		/* tisp_awb_set_gain(ch) */
	T33_I9_IRQ,		/* system_irq_func_set(ch, irq) */
	T33_I9_REGW,		/* tisp_reg_write_t33(ch, 12, reg, val) */
	T33_I9_CNT_WEIGHT,	/* defog_count_weight35abc(ch, h, w, byte) */
	T33_I9_PARA1,		/* tisp_defog_write_reg_para1(ch) */
	T33_I9_INTERP_K,	/* tisp_defog_interp_trans_k(ch, ...) */
	T33_I9_PARA2_UPD,	/* tisp_defog_update_reg_para2(ch) */
	T33_I9_PARA2_WR,	/* tisp_defog_write_reg_para2(ch) */
	T33_I9_PARA3		/* tisp_defog_write_reg_para3(ch) */
};

struct t33_i9_ops {
	void *(*kmalloc)(u32 size, u32 flags);	/* private_kmalloc */
	void *(*vmalloc)(u32 size);		/* private_vmalloc */
	void (*fill)(void *p, u32 c, u32 n);	/* memset */
	void (*copy)(void *d, const void *s, u32 n);	/* memcpy */
	void (*hook)(u32 id, u32 a, u32 b, u32 c, u32 d);
};

#define T33_I9_ADDR(p)	((u32)(uintptr_t)(p))

static inline u32 t33_i9_le16(const u8 *p)
{
	return p[0] | (u32)p[1] << 8;
}

static inline void t33_i9_put16(u8 *p, u32 v)
{
	p[0] = (u8)v;
	p[1] = (u8)(v >> 8);
}

static inline void t33_i9_put32(u8 *p, u32 v)
{
	t33_i9_put16(p, v);
	t33_i9_put16(p + 2, v >> 16);
}

static inline int t33_i9_sdiv(int a, int b)
{
	return b ? a / b : a;
}

static inline u32 t33_i9_udiv(u32 a, u32 b)
{
	return b ? a / b : a;
}

/* mode block byte offsets for the 30 zone values par[3192 + 2k] */
static const u8 t33_awb_mode_off[30] = {
	104, 121, 112, 110, 148, 91, 141, 129, 134, 89, 88, 122, 109, 125, 147,
	128, 145, 94, 113, 144, 105, 98, 118, 130, 149, 142, 133, 99, 119, 93,
};

/*
 * tisp_awb_init block layout: the 24 byte awbInfo context, the allocation
 * sizes, the T33 run state fields, the AWB section zone grid / long
 * algorithm / gray world fields and the parameter block zone bytes.
 */
enum {
	T33_I9_AWB_SZ_WIDTH = 12,	/* sensor info u16 width */
	T33_I9_AWB_SZ_HEIGHT = 14,	/* sensor info u16 height */
	T33_I9_AWB_CTX_BYTES = 24,
	T33_I9_AWB_CTX_PAR = 0,		/* AWB section */
	T33_I9_AWB_CTX_ST = 4,		/* run state */
	T33_I9_AWB_CTX_AUX = 8,		/* 0x9a byte hardware parameter block */
	T33_I9_AWB_CTX_MODE = 12,	/* 28 byte mode block */
	T33_I9_AWB_CTX_HW = 16,		/* 4292 byte hardware history block */
	T33_I9_AWB_CTX_DROPS = 20,	/* tag mismatch counter */
	T33_I9_AWB_CTD_BYTES = 192,	/* ct_detect table */
	T33_I9_AWB_AUX_BYTES = 154,	/* hardware parameter block (0x9a) */
	T33_I9_AWB_AUX_Y_START = 12,	/* its u16 zone grid start y / x */
	T33_I9_AWB_AUX_X_START = 24,
	T33_I9_AWB_AUX_X_COUNT = 117,	/* its zone count bytes x / y */
	T33_I9_AWB_AUX_Y_COUNT = 140,
	T33_I9_AWB_ST_BYTES = 0x1345c,
	T33_I9_AWB_MODE_BYTES = 28,
	T33_I9_AWB_HW_BYTES = 4292,
	T33_I9_AWB_PAR_OFF = 3400,	/* T33 IQ section 2 in tparamsP */
	T33_I9_AWB_Y_START = 3184,	/* section u16 zone grid start y / x */
	T33_I9_AWB_X_START = 3188,
	T33_I9_AWB_Y_COUNT = 3186,	/* zone counts y / x */
	T33_I9_AWB_X_COUNT = 3190,
	T33_I9_AWB_ZONE_TABLE = 3192,	/* 30 zone halfwords, x first */
	T33_I9_AWB_ZONE_HALF = 15,
	T33_I9_AWB_ZONE_COUNT = 30,
	T33_I9_AWB_LG_CNT_A = 8,	/* long algorithm change state words */
	T33_I9_AWB_LG_CNT_B = 12,
	T33_I9_AWB_LG_DIM_A = 3290,	/* long algorithm zone share divisors */
	T33_I9_AWB_LG_DIM_B = 3292,
	T33_I9_AWB_OUT_W = 28676,	/* scaled out / in weights */
	T33_I9_AWB_IN_W = 28684,
	T33_I9_AWB_SENSOR_W = 28690,	/* run state sensor size u16 */
	T33_I9_AWB_SENSOR_H = 28692,
	T33_I9_AWB_SEL_PARA = 28758,	/* awb_sel_para bytes: 0, 1 at init */
	T33_I9_AWB_GW_TAB = 28764,	/* 514 u16 default gray world table */
	T33_I9_AWB_GW_TAB_BYTES = 1028,
	T33_I9_AWB_OFF_R = 29792,	/* selected gain offsets */
	T33_I9_AWB_OFF_B = 29796,
	T33_I9_AWB_LG_HAVE = 38056,	/* run state long algorithm flags */
	T33_I9_AWB_LG_RESET = 38057,
	T33_I9_AWB_UPDATE = 0x10438,
	T33_I9_AWB_FRZ = 0x10439,
	T33_I9_AWB_MODE = 0x1043a,
	T33_I9_AWB_RING_R = 38068,	/* 15 gain history entries */
	T33_I9_AWB_RING_B = 38128,
	T33_I9_AWB_RING_CT = 38188,
	T33_I9_AWB_RING_N = 15,
	T33_I9_AWB_EV = 0x10430,
	T33_I9_AWB_TGAIN = 0x10434,
	T33_I9_AWB_MAN_CT = 0x1043c,
	T33_I9_AWB_MAN_R = 0x10440,
	T33_I9_AWB_MAN_B = 0x10442,
	T33_I9_AWB_AVG = 0x10444,	/* 6 mean u16 values */
	T33_I9_AWB_AVG_N = 6,
	T33_I9_AWB_HIST = 0x10450,	/* 4 gain history u16 values */
	T33_I9_AWB_HIST_N = 4,
};

/* tisp_awb_init: sz = sensor info, awb_info the per-channel awbInfo context */
static inline int t33_awb_init_ctx(u32 ch_arg, const u8 *sz, u8 **awb_info, u8 **ct_detect, u8 **tparams,
				   const u8 *lut, const u8 *riscv, u8 *awbg_refresh, u8 *awb_refresh,
				   const struct t33_i9_ops *o)
{
	u32 ch = ch_arg & 0xff, w = t33_i9_le16(sz + T33_I9_AWB_SZ_WIDTH), h = t33_i9_le16(sz + T33_I9_AWB_SZ_HEIGHT);
	u32 x_start, y_start, y_count, x_count, x_zone, y_zone, k;
	int x_span, y_span;
	u8 *ctx, *st, *par, *aux, *buf;

	o->hook(T33_I9_RCFG, ch, 29, 0, 0);
	o->hook(T33_I9_RCFG, ch, 7, 0, 0);
	*awbg_refresh = 0;
	*awb_refresh = 0;
	ctx = o->kmalloc(T33_I9_AWB_CTX_BYTES, 208);
	awb_info[ch] = ctx;
	if (!ctx)
		o->hook(T33_I9_ERR, 2, 0, 0, 0);
	buf = o->kmalloc(T33_I9_AWB_CTD_BYTES, 208);
	ct_detect[ch] = buf;
	o->fill(buf, 0, T33_I9_AWB_CTD_BYTES);
	aux = o->kmalloc(T33_I9_AWB_AUX_BYTES, 208);
	t33_i9_put32(ctx + T33_I9_AWB_CTX_AUX, T33_I9_ADDR(aux));
	if (!aux)
		o->hook(T33_I9_ERR, 2, 0, 0, 0);
	t33_i9_put32(ctx + T33_I9_AWB_CTX_DROPS, 0);
	st = o->kmalloc(T33_I9_AWB_ST_BYTES, 208);
	t33_i9_put32(ctx + T33_I9_AWB_CTX_ST, T33_I9_ADDR(st));
	o->fill(st, 0, T33_I9_AWB_ST_BYTES);
	if (!aux)	/* sic: the parameter block again, not the run state (kept as lifted) */
		o->hook(T33_I9_ERR, 2, 0, 0, 0);
	st[T33_I9_AWB_MODE] = 0;
	t33_i9_put16(st + T33_I9_AWB_SENSOR_W, w);
	t33_i9_put16(st + T33_I9_AWB_SENSOR_H, h);
	o->hook(T33_I9_AWB_MALLOC_INFO, ch, 0, 0, 0);
	par = tparams[ch] + T33_I9_AWB_PAR_OFF;
	t33_i9_put32(ctx + T33_I9_AWB_CTX_PAR, T33_I9_ADDR(par));
	t33_i9_put32(st + T33_I9_AWB_OUT_W, 512);
	t33_i9_put32(st + T33_I9_AWB_IN_W, 512);
	t33_i9_put16(st + T33_I9_AWB_SENSOR_W, w);
	t33_i9_put16(st + T33_I9_AWB_SENSOR_H, h);
	st[T33_I9_AWB_SEL_PARA] = 0;
	st[T33_I9_AWB_SEL_PARA + 1] = 1;
	o->copy(st + T33_I9_AWB_GW_TAB, lut, T33_I9_AWB_GW_TAB_BYTES);
	t33_i9_put32(st + T33_I9_AWB_OFF_R, 1024);
	t33_i9_put32(st + T33_I9_AWB_OFF_B, 1024);
	for (k = 0; k < T33_I9_AWB_RING_N; k++) {
		t33_i9_put32(st + T33_I9_AWB_RING_R + 4 * k, 1024);
		t33_i9_put32(st + T33_I9_AWB_RING_B + 4 * k, 1024);
		t33_i9_put32(st + T33_I9_AWB_RING_CT + 4 * k, 5000);
	}
	t33_i9_put32(st + T33_I9_AWB_EV, 400);
	t33_i9_put32(st + T33_I9_AWB_TGAIN, 1024);
	t33_i9_put32(st + T33_I9_AWB_MAN_CT, 5000);
	t33_i9_put16(st + T33_I9_AWB_MAN_R, 256);
	t33_i9_put16(st + T33_I9_AWB_MAN_B, 256);
	for (k = 0; k < T33_I9_AWB_AVG_N; k++)
		t33_i9_put16(st + T33_I9_AWB_AVG + 2 * k, 256);
	for (k = 0; k < T33_I9_AWB_HIST_N; k++)
		t33_i9_put16(st + T33_I9_AWB_HIST + 2 * k, 256);
	buf = o->kmalloc(T33_I9_AWB_MODE_BYTES, 208);
	t33_i9_put32(ctx + T33_I9_AWB_CTX_MODE, T33_I9_ADDR(buf));
	o->fill(buf, 0, T33_I9_AWB_MODE_BYTES);
	buf = o->kmalloc(T33_I9_AWB_HW_BYTES, 208);
	t33_i9_put32(ctx + T33_I9_AWB_CTX_HW, T33_I9_ADDR(buf));
	o->fill(buf, 0, T33_I9_AWB_HW_BYTES);
	st[T33_I9_AWB_FRZ] = 0;
	o->hook(T33_I9_AWB_PARAMS, ch, T33_I9_ADDR(tparams[ch] + T33_I9_AWB_PAR_OFF), 0, 0);
	o->hook(T33_I9_AWB_SHOW, ch, 0, 0, 0);
	o->hook(T33_I9_EVENT, ch, 12, 0, 0);

	/* zone sizes: raise the zone divisors until a zone is below 127 */
	x_start = t33_i9_le16(par + T33_I9_AWB_X_START);
	y_start = t33_i9_le16(par + T33_I9_AWB_Y_START);
	y_count = t33_i9_le16(par + T33_I9_AWB_Y_COUNT);
	x_count = t33_i9_le16(par + T33_I9_AWB_X_COUNT);
	x_span = (int)(t33_i9_le16(st + T33_I9_AWB_SENSOR_W) - x_start + 1) / 2;
	for (;;) {
		x_zone = (u32)t33_i9_sdiv(x_span, (int)x_count) & 0xffff;
		if (x_zone < 127)
			break;
		x_count = (x_count + 1) & 0xffff;
	}
	y_span = (int)(t33_i9_le16(st + T33_I9_AWB_SENSOR_H) - y_start + 1) / 2;
	for (;;) {
		y_zone = (u32)t33_i9_sdiv(y_span, (int)y_count) & 0xffff;
		if (y_zone < 127)
			break;
		y_count = (y_count + 1) & 0xffff;
	}
	t33_i9_put16(par + T33_I9_AWB_Y_COUNT, y_count);
	t33_i9_put16(par + T33_I9_AWB_X_COUNT, x_count);
	if (!st[T33_I9_AWB_LG_RESET] && !st[T33_I9_AWB_UPDATE]) {
		t33_i9_put32(par + T33_I9_AWB_LG_CNT_A, 1);
		t33_i9_put32(par + T33_I9_AWB_LG_CNT_B, 0);
	}
	st[T33_I9_AWB_LG_RESET] = 0;
	for (k = 0; k < T33_I9_AWB_ZONE_HALF; k++)
		t33_i9_put16(par + T33_I9_AWB_ZONE_TABLE + 2 * k, x_zone);
	for (k = T33_I9_AWB_ZONE_HALF; k < T33_I9_AWB_ZONE_COUNT; k++)
		t33_i9_put16(par + T33_I9_AWB_ZONE_TABLE + 2 * k, y_zone);
	t33_i9_put16(par + T33_I9_AWB_LG_DIM_A, x_zone);
	t33_i9_put16(par + T33_I9_AWB_LG_DIM_B, y_zone);
	t33_i9_put16(aux + T33_I9_AWB_AUX_X_START, x_start);
	t33_i9_put16(aux + T33_I9_AWB_AUX_Y_START, y_start);
	for (k = 0; k < T33_I9_AWB_ZONE_COUNT; k++)
		aux[t33_awb_mode_off[k]] = (u8)t33_i9_le16(par + T33_I9_AWB_ZONE_TABLE + 2 * k);
	aux[T33_I9_AWB_AUX_X_COUNT] = (u8)x_count;
	aux[T33_I9_AWB_AUX_Y_COUNT] = (u8)y_count;
	if (riscv[ch] == 1)
		o->hook(T33_I9_RISCV, ch, 0, 0, 0);
	if (!st[0x10439]) {
		o->hook(T33_I9_HW, ch, 0, 0, 0);
		o->hook(T33_I9_GAIN, ch, 0, 0, 0);
	}
	o->hook(T33_I9_IRQ, ch, 3, 0, 0);
	o->hook(T33_I9_EVENT, ch, 12, 0, 0);
	return 0;
}

/*
 * tisp_defog_init block layout: sensor info (u16 width / height and the EV
 * words), the 56 byte info block, the 3948 byte parameter block, the 220 byte
 * register block and the IQ section 14 fields and grids.
 */
enum {
	T33_I9_SZ_WIDTH = 12,		/* sensor info u16 width */
	T33_I9_SZ_HEIGHT = 14,		/* sensor info u16 height */
	T33_I9_SZ_EV_LO = 920,		/* sensor info EV low word */
	T33_I9_SZ_EV_HI = 924,		/* sensor info EV high word */
	T33_I9_DEFOG_INFO_BYTES = 56,
	T33_I9_DEFOG_DMA_BYTES = 8192,
	T33_I9_DEFOG_PAR_BYTES = 3948,
	T33_I9_DEFOG_P2_BYTES = 220,
	T33_I9_DEFOG_PAR_OFF = 23496,	/* T33 IQ section 14 offset in tparamsP */
	T33_I9_DEFOG_INFO_NBUF = 0,	/* 4 statistics DMA areas */
	T33_I9_DEFOG_INFO_BUF = 4,	/* DMA buffer virtual address */
	T33_I9_DEFOG_INFO_PHYS = 8,	/* DMA buffer physical address */
	T33_I9_DEFOG_INFO_SEC = 12,	/* IQ section pointer */
	T33_I9_DEFOG_INFO_PAR = 16,	/* parameter block */
	T33_I9_DEFOG_INFO_P2 = 20,	/* register block */
	T33_I9_DEFOG_INFO_EV = 24,	/* EV word */
	T33_I9_DEFOG_INFO_HEIGHT = 32,
	T33_I9_DEFOG_INFO_WIDTH = 36,
	T33_I9_DEFOG_INFO_MODE = 40,
	T33_I9_DEFOG_INFO_IRQ = 44,
	T33_I9_DEFOG_INFO_GAIN = 48,	/* section zoom byte */
	T33_I9_DEFOG_PAR_INV_GRID = 2160,	/* grid reciprocals: padded grid */
	T33_I9_DEFOG_PAR_INV_COLS = 2164,	/* columns x padded rows */
	T33_I9_DEFOG_PAR_INV_ROWS = 2168,	/* rows x padded columns */
	T33_I9_DEFOG_PAR_INV_CELLS = 2172,	/* rows x columns */
	T33_I9_DEFOG_PAR_REM_H = 2455,	/* grid remainder rows / columns, class */
	T33_I9_DEFOG_PAR_REM_W = 2456,
	T33_I9_DEFOG_PAR_CLASS = 2457,
	T33_I9_DEFOG_PAR_STR0 = 2458,	/* 3 x 180 byte strength grids */
	T33_I9_DEFOG_PAR_STR1 = 2638,
	T33_I9_DEFOG_PAR_STR2 = 2818,
	T33_I9_DEFOG_PAR_TRANS = 2998,	/* 180 byte transmission grid */
	T33_I9_DEFOG_GRID_BYTES = 180,
	T33_I9_DEFOG_SEC_EV = 4,
	T33_I9_DEFOG_SEC_TBL = 8,
	T33_I9_DEFOG_SEC_WIDTH = 190,	/* section u16 size the weights were made for */
	T33_I9_DEFOG_SEC_HEIGHT = 192,
	T33_I9_DEFOG_SEC_INTERP0 = 614,	/* first of the five interpolation maps */
	T33_I9_DEFOG_SEC_ZOOM = 433,	/* gain / zoom byte */
	T33_I9_DEFOG_SEC_DESCENDING = 594,	/* descending EV flag */
};

/* tisp_defog_init: sz = sensor info, max_size / weight / dinfo / tparams the per-channel blocks */
static inline int t33_defog_init_ctx(u32 ch, const u8 *sz, u32 *max_size, u8 **weight, u8 **dinfo, u8 **tparams,
				     const u8 *cfg_mode, u8 *refresh, const struct t33_i9_ops *o)
{
	u32 h = t33_i9_le16(sz + T33_I9_SZ_HEIGHT), w = t33_i9_le16(sz + T33_I9_SZ_WIDTH), ch8 = ch & 0xff;
	u32 rows, cols, rh, rw, N, size_class, recip_grid, recip_col_span, recip_row_span, recip_cells, hw, grid_pack,
	    a3v;
	u8 *info, *buf, *g, *par;
	u32 m;

	max_size[ch] = ((h + 5) / 10) * ((w + 9) / 18) * 13;
	weight[ch] = o->vmalloc(max_size[ch]);
	if (!weight[ch])
		o->hook(T33_I9_ERR, 2, 0, 0, 0);
	o->fill(weight[ch], 0, max_size[ch]);
	o->hook(T33_I9_RCFG, ch8, 12, 0, 0);
	info = o->kmalloc(T33_I9_DEFOG_INFO_BYTES, 208);
	dinfo[ch] = info;
	if (!info)
		o->hook(T33_I9_ERR, 2, 0, 0, 0);
	buf = o->kmalloc(T33_I9_DEFOG_DMA_BYTES, 208);
	if (!buf)
		return -1;
	m = *cfg_mode;
	hw = T33_I9_ADDR(buf) + 0x80000000U;
	o->hook(T33_I9_REGW, ch, 12, m ? 11 : 0xa210, hw);
	o->hook(T33_I9_REGW, ch, 12, m ? 12 : 0xa214, hw + 0x800);
	o->hook(T33_I9_REGW, ch, 12, m ? 13 : 0xa218, hw + 0x1000);
	o->hook(T33_I9_REGW, ch, 12, m ? 14 : 0xa21c, hw + 0x1800);
	o->hook(T33_I9_REGW, ch, 12, m ? 10 : 0xa20c, 3);
	par = tparams[ch] + T33_I9_DEFOG_PAR_OFF;
	t33_i9_put32(info + T33_I9_DEFOG_INFO_BUF, T33_I9_ADDR(buf));
	t33_i9_put32(info + T33_I9_DEFOG_INFO_PHYS, hw);
	t33_i9_put32(info + T33_I9_DEFOG_INFO_NBUF, 4);
	t33_i9_put32(info + T33_I9_DEFOG_INFO_SEC, T33_I9_ADDR(par));
	t33_i9_put32(info + T33_I9_DEFOG_INFO_EV, t33_le32(sz + T33_I9_SZ_EV_HI) << 22 | t33_le32(sz + T33_I9_SZ_EV_LO) >> 10);
	g = o->kmalloc(T33_I9_DEFOG_PAR_BYTES, 208);
	t33_i9_put32(info + T33_I9_DEFOG_INFO_PAR, T33_I9_ADDR(g));
	o->fill(g, 0, T33_I9_DEFOG_PAR_BYTES);
	buf = o->kmalloc(T33_I9_DEFOG_P2_BYTES, 208);
	t33_i9_put32(info + T33_I9_DEFOG_INFO_P2, T33_I9_ADDR(buf));
	o->fill(buf, 0, T33_I9_DEFOG_P2_BYTES);
	t33_i9_put32(info + T33_I9_DEFOG_INFO_IRQ, 0);
	t33_i9_put32(info + T33_I9_DEFOG_INFO_HEIGHT, h);
	t33_i9_put32(info + T33_I9_DEFOG_INFO_WIDTH, w);
	t33_i9_put32(info + T33_I9_DEFOG_INFO_MODE, 0);

	if (h == 1080 && w == 1920) {
		recip_cells = 0x2dcc2;
		recip_row_span = recip_cells - 3474;
		recip_col_span = recip_cells - 3411;
		recip_grid = recip_cells - 6821;
		size_class = 1;
		rw = 6;
		rh = 0;
		cols = 106;
		rows = 108;
	} else {
		u32 row_span, cells;

		rows = ((h >> 1) / 10) * 2;
		rh = (h >> 1) % 10;
		cols = ((w >> 1) / 18) * 2;
		rw = (w >> 1) % 18;
		N = (rows + 2) * (cols + 2);
		recip_grid = t33_i9_udiv((N >> 1) + 0x80000000U, N);
		a3v = cols * (rows + 2);
		recip_col_span = t33_i9_udiv((a3v >> 1) + 0x80000000U, a3v);
		row_span = rows * (cols + 2);
		recip_row_span = t33_i9_udiv((row_span >> 1) + 0x80000000U, row_span);
		cells = rows * cols;
		recip_cells = t33_i9_udiv((cells >> 1) + 0x80000000U, cells);
		size_class = (int)N < 8193 ? 0 : (int)N < 16385 ? 1 : N < 0x8001 ? 2 : 3;
	}
	t33_i9_put32(g + T33_I9_DEFOG_PAR_INV_GRID, recip_grid);
	t33_i9_put32(g + T33_I9_DEFOG_PAR_INV_COLS, recip_col_span);
	t33_i9_put32(g + T33_I9_DEFOG_PAR_INV_ROWS, recip_row_span);
	t33_i9_put32(g + T33_I9_DEFOG_PAR_INV_CELLS, recip_cells);
	g[2455] = (u8)rh;
	g[T33_I9_DEFOG_PAR_REM_W] = (u8)rw;
	g[T33_I9_DEFOG_PAR_CLASS] = (u8)size_class;
	grid_pack = ((rows & 0xff) << 16) | (cols & 0xff);
	o->hook(T33_I9_REGW, ch, 12, m ? 3 : 0xa040, grid_pack);
	o->hook(T33_I9_REGW, ch, 12, m ? 4 : 0xa044, rh << 16 | rw);
	o->hook(T33_I9_REGW, ch, 12, m ? 6 : 0xa04c, 0);
	o->hook(T33_I9_REGW, ch, 12, m ? 8 : 0xa204, 0);
	o->hook(T33_I9_REGW, ch, 12, m ? 9 : 0xa208, size_class);
	o->hook(T33_I9_REGW, ch, 12, m ? 10 : 0xa20c, 2);
	o->hook(T33_I9_REGW, ch, 12, m ? 1 : 0xa010, 3);

	a3v = par[T33_I9_DEFOG_SEC_ZOOM];
	info[T33_I9_DEFOG_INFO_GAIN] = (u8)a3v;
	if (a3v != 128 || w != t33_i9_le16(par + T33_I9_DEFOG_SEC_WIDTH) || h != t33_i9_le16(par + T33_I9_DEFOG_SEC_HEIGHT)) {
		o->hook(T33_I9_CNT_WEIGHT, ch8, h, w, a3v);
		t33_i9_put16(par + 190, w);
		t33_i9_put16(par + T33_I9_DEFOG_SEC_HEIGHT, h);
	}
	o->hook(T33_I9_PARA1, ch, 0, 0, 0);
	if (!par[594])
		t33_i9_put32(par + T33_I9_DEFOG_SEC_EV, t33_le32(info + T33_I9_DEFOG_INFO_EV));
	o->hook(T33_I9_INTERP_K, ch8, t33_le32(par + T33_I9_DEFOG_SEC_EV),
		T33_I9_ADDR(par + T33_I9_DEFOG_SEC_TBL), T33_I9_ADDR(par + T33_I9_DEFOG_SEC_INTERP0));
	o->hook(T33_I9_PARA2_UPD, ch, 0, 0, 0);
	o->hook(T33_I9_PARA2_WR, ch, 0, 0, 0);
	o->fill(g + T33_I9_DEFOG_PAR_STR0, 128, T33_I9_DEFOG_GRID_BYTES);
	o->fill(g + T33_I9_DEFOG_PAR_STR1, 128, T33_I9_DEFOG_GRID_BYTES);
	o->fill(g + T33_I9_DEFOG_PAR_STR2, 128, T33_I9_DEFOG_GRID_BYTES);
	o->fill(g + T33_I9_DEFOG_PAR_TRANS, 0, T33_I9_DEFOG_GRID_BYTES);
	o->hook(T33_I9_PARA3, ch, 0, 0, 0);
	*refresh = 1;
	o->hook(T33_I9_IRQ, ch8, 10, 0, 0);
	o->hook(T33_I9_EVENT, ch, 3, 0, 0);
	o->hook(T33_I9_IRQ, ch8, 47, 0, 0);
	return 0;
}

#endif /* TX_ISP_T33_I9F_H */
