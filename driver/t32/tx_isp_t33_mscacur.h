/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 MSCA channel configuration callees of tisp_msca_t33_chx_cfg_load (hand port, vendor form; binary oracle
 * blocks "mscacur" and "mscanorm"; openimp #99, #643):
 *
 *  - tisp_msca_t33_scaling_algorithm (id): the scaler filter enables (param block bytes 211..216, bit 0 each)
 *    to slot 6 (mscaCfgMode 0: 0xf004c), then slot 1 = 1 (0xf0010) as a tail call;
 *  - tisp_msca_t33_curve_calc (id, ch): the channel's steps in << 14 / out into the param block
 *    (words 0x1c / 0x20 + 0x20 * ch), the ratios out << 14 / in (crop size of the param block when its flag
 *    halfword 0xb8 + 2 * ch is set; at most 0x6aaa), tisp_sin and the 2/3/4/6-point normalisation of the four
 *    coefficient sets in msca_info[id] (bytes 8.., 0x70.., 0xf0..);
 *  - tisp_msca_t33_ch_curve_write (id, ch): the four sets packed two 13-bit taps per word into the channel's
 *    slots (0xcc.. / 0xe9.. / 0x10c.., mscaCfgMode 0: port 0xf0560 + 0x10 * ch); the first words of each set
 *    come from the user curve of the param block (bytes 100.. / 124.. / 154..) when the set's flag byte is 1,
 *    and are not written at all while the channel's custom flag (byte 202 + ch) is not 1;
 *  - tisp_msca_t33_ctrl_reg_write (id, ch): the channel's sizes from stMscaAttr[id] (22 bytes per channel),
 *    its steps, 0xf0128, the strides (16-aligned crop width, 0x1000 for channel 0 when register 0x100 reads
 *    5; written direct with stIspInitPar word 226 == 1), slot 1 = 1; with word 226 == 1 then
 *    tisp_msca_t33_chx_en (id, ch, 1) and, when list 23 is idle, tisp_rcfg_module_cfg_trig (id, 23) as a tail
 *    call, else tispMscaRefresh = 1;
 *  - tisp_msca_t33_two_point_normalized / _thr_point_ / _four_ponit_ / _six_point_normalized (n, taps, c):
 *    8-phase normalisation of c[] in place (taps of phase p at |pos[t] - p|, each phase summing to 2048, the
 *    rounding error added / taken in the vendor's tap order), then the vendor's sum check (isp_printf).
 *
 * Callees and module state are passed in struct t33_mscacur.  All four vendor functions end in tail calls
 * (tisp_reg_write_t33, tisp_rcfg_module_cfg_trig, tisp_msca_t33_two_point_normalized), here plain calls.
 * The return value of ctrl_reg_write is not meaningful in the vendor code (the refresh path returns the high
 * half of tispMscaRefresh's address); here it is the trigger's value or 1.
 */
#ifndef TX_ISP_T33_MSCACUR_H
#define TX_ISP_T33_MSCACUR_H

#include "tx_isp_t33_blk.h"

int isp_printf(unsigned int level, const char *fmt, ...);

struct t33_mscacur {
	u8 *const *msca_info;	/* msca_info[]: the info block (word 0 = the MSCA parameter block, curves at 8..) */
	u8 *const *attr;	/* stMscaAttr[]: 22 bytes per channel */
	const u8 *cfg_mode;	/* mscaCfgMode */
	const u8 *init_par;	/* stIspInitPar (word 226 at byte 904) */
	u8 *refresh;		/* tispMscaRefresh */
	int (*reg_write)(u32 id, u32 mod, u32 reg, u32 val);	/* tisp_reg_write_t33 */
	void (*sin)(u32 n, u32 cnt, short *out);		/* tisp_sin */
	void (*two)(u32 n, u32 taps, short *c);			/* tisp_msca_t33_two_point_normalized */
	void (*thr)(u32 n, u32 taps, short *c);			/* tisp_msca_t33_thr_point_normalized */
	void (*four)(u32 n, u32 taps, short *c);		/* tisp_msca_t33_four_ponit_normalized */
	void (*six)(u32 n, u32 taps, short *c);			/* tisp_msca_t33_six_point_normalized */
	void (*sys_write)(u32 reg, u32 val);			/* system_reg_write */
	u32 (*sys_read)(u32 reg);				/* system_reg_read */
	void (*chx_en)(u32 id, u32 ch, u32 en);			/* tisp_msca_t33_chx_en */
	int (*dma_state)(u32 mod);				/* tisp_rcfg_get_dma_state */
	int (*cfg_trig)(u32 id, u32 mod);			/* tisp_rcfg_module_cfg_trig */
};

static inline u32 t33_mc_h(const u8 *p, u32 off)
{
	return *(const u16 *)(p + off);
}

static inline u32 t33_mc_w(const u8 *p, u32 off)
{
	return *(const u32 *)(p + off);
}

static inline u8 *t33_mc_par(const struct t33_mscacur *m, u32 id)
{
	return *(u8 **)m->msca_info[id];
}

/* tisp_msca_t33_scaling_algorithm */
static inline void t33_msca_scaling_algorithm_v(const struct t33_mscacur *m, u32 id)
{
	const u8 *p = t33_mc_par(m, id);
	u32 v = (p[211] & 1) | (p[213] & 1) << 1 | (p[215] & 1) << 2 | (p[212] & 1) << 4 | (p[214] & 1) << 5 |
		(p[216] & 1) << 6;

	m->reg_write(id, 23, *m->cfg_mode ? 6 : 0xf004c, v);
	m->reg_write(id, 23, *m->cfg_mode ? 1 : 0xf0010, 1);
}

/*
 * One channel of stMscaAttr (22 bytes), as tisp_msca_t33_channel_attr_set fills it.  The names are the vendor's:
 * ispcore_pad_event_handle (tx-isp-t33.ko 0x1002d4..0x10048c) prints its channel block with "scaler_enable /
 * scaler_out_width / scaler_out_height", "crop_enable / crop_top / crop_left / crop_width / crop_height" and
 * "fcrop_enable / fcrop_top / fcrop_left / fcrop_width / fcrop_height" and passes the same words on to the attr
 * setter.  A disabled stage carries the size of the stage before it (no front crop: the input size).  Halfword
 * 0 is not used here (no name known).
 */
struct t33_msca_ch_attr {
	u16 h0;
	u16 fcrop_width, fcrop_height;
	u16 fcrop_left, fcrop_top;
	u16 scaler_out_width, scaler_out_height;
	u16 crop_width, crop_height;
	u16 crop_left, crop_top;
};

static inline const struct t33_msca_ch_attr *t33_mc_attr(const struct t33_mscacur *m, u32 id, u32 ch)
{
	return (const struct t33_msca_ch_attr *)(const void *)m->attr[id] + ch;
}

/*
 * The MSCA parameter block (word 0 of msca_info[id]).  Names by what the code does with the fields; the vendor
 * module has no names for them.
 */
enum {
	T33_MSCA_PAR_STEP = 0x1c,	/* per channel: the vertical and the horizontal step (words) */
	T33_MSCA_PAR_STEP_CH = 0x20,	/* bytes per channel */
	T33_MSCA_PAR_CH0_W4 = 0x2c,	/* word 4 of channel 0's block: to register +0x74 of channels 1 and 2 */
	T33_MSCA_PAR_SIZE_EN = 0xb8,	/* halfword per channel: take the curve ratio from PAR_SIZE */
	T33_MSCA_PAR_SIZE = 0xbe,	/* per channel: width, height (halfwords) */
};

/*
 * one coefficient set: n entries (n - 1 = 4 x its 2 / 3 / 4 / 6 taps) in the info block at byte info, written by
 * ch_curve_write to the slots slot.., the first head words from the user curve at param byte cust (ncust taps)
 * when the set's flag is 1; the last word of an odd tap count carries its low tap only.  Sets 0 and 2 of a
 * channel take the vertical ratio, sets 1 and 3 the horizontal one.
 */
struct t33_msca_cset {
	u16 slot, info;
	u8 n, head, cust, ncust;
};

static const struct t33_msca_cset t33_msca_csets[3][4] = {
	{ { 0xcc, 0x08, 17, 2, 100, 4 }, { 0xd5, 0x2a, 17, 2, 112, 4 },
	  { 0xde, 0x4c, 9, 1, 108, 2 }, { 0xe3, 0x5e, 9, 1, 120, 2 } },
	{ { 0xe9, 0x70, 17, 2, 124, 4 }, { 0xf2, 0x92, 25, 3, 136, 6 },
	  { 0xff, 0xc4, 9, 1, 132, 2 }, { 0x104, 0xd6, 13, 2, 148, 3 } },
	{ { 0x10c, 0xf0, 17, 2, 154, 4 }, { 0x115, 0x112, 25, 3, 166, 6 },
	  { 0x122, 0x144, 9, 1, 162, 2 }, { 0x127, 0x156, 13, 2, 178, 3 } },
};

/* the sine curve of one set for ratio, then the normalisation of its tap count */
static inline void t33_msca_cset_calc(const struct t33_mscacur *m, const struct t33_msca_cset *q, u8 *inf,
				      u32 ratio)
{
	short *coef = (short *)(inf + q->info);
	u32 taps = (q->n - 1U) / 4;

	m->sin(ratio, q->n - 1U, coef);
	if (taps == 2)
		m->two(8, 2, coef);
	else if (taps == 3)
		m->thr(8, 3, coef);
	else if (taps == 4)
		m->four(8, 4, coef);
	else
		m->six(8, 6, coef);
}

/* tisp_msca_t33_curve_calc */
static inline void t33_msca_curve_calc_v(const struct t33_mscacur *m, u32 id, u32 ch)
{
	u32 i = id & 0xff, c = ch & 0xff, rh, rv, k;
	const struct t33_msca_ch_attr *e;
	u32 in_w, in_h, out_w, out_h;
	u32 *step;
	u8 *p;

	if (c > 2)
		return;
	e = t33_mc_attr(m, i, c);
	in_w = e->fcrop_width;
	in_h = e->fcrop_height;
	out_w = e->scaler_out_width;
	out_h = e->scaler_out_height;
	step = (u32 *)(t33_mc_par(m, i) + T33_MSCA_PAR_STEP + T33_MSCA_PAR_STEP_CH * c);
	step[0] = (in_h << 14) / out_h;
	step[1] = (in_w << 14) / out_w;
	p = t33_mc_par(m, i);
	if (t33_mc_h(p, T33_MSCA_PAR_SIZE_EN + 2 * c)) {
		rh = (t33_mc_h(p, T33_MSCA_PAR_SIZE + 4 * c) << 14) / in_w;
		rv = (t33_mc_h(p, T33_MSCA_PAR_SIZE + 4 * c + 2) << 14) / in_h;
	} else {
		rv = (out_h << 14) / in_h;
		rh = (out_w << 14) / in_w;
	}
	if (rv > 0x6aaa)
		rv = 0x6aaa;
	if (rh > 0x6aaa)
		rh = 0x6aaa;
	for (k = 0; k < 4; k++) {	/* the vendor's order: the horizontal set of each pair first */
		u32 s = k ^ 1;

		t33_msca_cset_calc(m, &t33_msca_csets[c][s], m->msca_info[i], s & 1 ? rh : rv);
	}
}

static inline u32 t33_msca_cword(const u8 *src, u32 k, u32 n)
{
	u32 lo = t33_mc_h(src, 4 * k) & 0x1fff;

	return 2 * k + 1 < n ? (t33_mc_h(src, 4 * k + 2) & 0x1fff) << 16 | lo : lo;
}

/* tisp_msca_t33_ch_curve_write */
static inline void t33_msca_ch_curve_write_v(const struct t33_mscacur *m, u32 id, u32 ch)
{
	const u8 *inf = m->msca_info[id], *p;
	u32 c = ch & 0xff, s, k, slot, port = 0xf0560 + 0x10 * c;

	if (c > 2)
		return;
	for (s = 0; s < 4; s++) {
		const struct t33_msca_cset *q = &t33_msca_csets[c][s];

		slot = q->slot;
		for (k = 0; k < (q->n + 1U) / 2; k++, slot++) {
			u32 v;

			p = t33_mc_par(m, id);
			if (k < q->head) {
				if (p[202 + c] != 1)
					continue;
				v = p[211 + 2 * c + (s & 1)] == 1 ? t33_msca_cword(p + q->cust, k, q->ncust) :
								     t33_msca_cword(inf + q->info, k, q->n);
			} else {
				v = t33_msca_cword(inf + q->info, k, q->n);
			}
			m->reg_write(id, 23, *m->cfg_mode ? slot : port, v);
		}
	}
}

/*
 * The registers of one output channel that ctrl_reg_write sets: byte offset from the channel's base
 * 0xf0100 + (ch << 8) and list 23 slot (+ 30 * ch).  The vendor module has no names for them (dump_msca_regs
 * prints none, the SDK headers and documents list none): these are named by the values written here, R24 / R28 /
 * R74 by position.
 */
enum t33_msca_chreg_id {
	T33_MSCA_CH_FCROP_POS,		/* fcrop_left << 16 | fcrop_top */
	T33_MSCA_CH_SCALER_OUT,		/* scaler_out_width << 16 | scaler_out_height */
	T33_MSCA_CH_CROP_POS,		/* crop_left << 16 | crop_top */
	T33_MSCA_CH_CROP_SIZE,		/* crop_width << 16 | crop_height */
	T33_MSCA_CH_STEP_V,
	T33_MSCA_CH_STEP_H,
	T33_MSCA_CH_R24,		/* 0xffffffff */
	T33_MSCA_CH_R28,		/* 0 */
	T33_MSCA_CH_STRIDE_A,		/* the stride of the first address FIFO (0xf0130) */
	T33_MSCA_CH_STRIDE_B,		/* the stride of the second address FIFO (0xf0150) */
	T33_MSCA_CH_FCROP_WIDTH,
	T33_MSCA_CH_R74,		/* channels 1 and 2: word 4 of channel 0's parameter block */
};

static const struct {
	u8 off, slot;
} t33_msca_chregs[] = {
	[T33_MSCA_CH_FCROP_POS] = { 0x00, 0x1a },
	[T33_MSCA_CH_SCALER_OUT] = { 0x04, 0x1b },
	[T33_MSCA_CH_CROP_POS] = { 0x08, 0x1c },
	[T33_MSCA_CH_CROP_SIZE] = { 0x0c, 0x1d },
	[T33_MSCA_CH_STEP_V] = { 0x10, 0x1e },
	[T33_MSCA_CH_STEP_H] = { 0x14, 0x1f },
	[T33_MSCA_CH_R24] = { 0x24, 0x22 },
	[T33_MSCA_CH_R28] = { 0x28, 0x23 },
	[T33_MSCA_CH_STRIDE_A] = { 0x40, 0x29 },
	[T33_MSCA_CH_STRIDE_B] = { 0x60, 0x31 },
	[T33_MSCA_CH_FCROP_WIDTH] = { 0x70, 0x35 },
	[T33_MSCA_CH_R74] = { 0x74, 0x36 },
};

/* the list slot (cfg mode) or the register address of channel register r */
static inline u32 t33_msca_chreg(u32 cfg, u32 ch, enum t33_msca_chreg_id r)
{
	return cfg ? 30 * ch + t33_msca_chregs[r].slot : 0xf0100 + (ch << 8) + t33_msca_chregs[r].off;
}

static inline u32 t33_mc_pair(u32 hi, u32 lo)
{
	return hi << 16 | lo;
}

/* tisp_msca_t33_ctrl_reg_write */
static inline int t33_msca_ctrl_reg_write_v(const struct t33_mscacur *m, u32 id, u32 ch)
{
	u32 i = id & 0xff, c = ch & 0xff, cfg = *m->cfg_mode, multi, stride;
	const struct t33_msca_ch_attr *e = t33_mc_attr(m, i, c);

	multi = t33_mc_w(m->init_par, 904) == 1;
	m->reg_write(i, 23, t33_msca_chreg(cfg, c, T33_MSCA_CH_FCROP_POS), t33_mc_pair(e->fcrop_left, e->fcrop_top));
	/* with the direct mode the vendor's list slot of this one is 2 * (ch + 202), not 30 * ch + 0x35 */
	m->reg_write(i, 23, cfg && multi ? 2 * (c + 0xca) : t33_msca_chreg(cfg, c, T33_MSCA_CH_FCROP_WIDTH),
		     e->fcrop_width);
	m->reg_write(i, 23, t33_msca_chreg(cfg, c, T33_MSCA_CH_SCALER_OUT),
		     t33_mc_pair(e->scaler_out_width, e->scaler_out_height));
	m->reg_write(i, 23, t33_msca_chreg(cfg, c, T33_MSCA_CH_CROP_POS), t33_mc_pair(e->crop_left, e->crop_top));
	m->reg_write(i, 23, t33_msca_chreg(cfg, c, T33_MSCA_CH_CROP_SIZE), t33_mc_pair(e->crop_width, e->crop_height));
	if (c <= 2) {
		m->reg_write(i, 23, t33_msca_chreg(cfg, c, T33_MSCA_CH_STEP_V),
			     t33_mc_w(t33_mc_par(m, i), T33_MSCA_PAR_STEP + T33_MSCA_PAR_STEP_CH * c));
		m->reg_write(i, 23, t33_msca_chreg(cfg, c, T33_MSCA_CH_STEP_H),
			     t33_mc_w(t33_mc_par(m, i), T33_MSCA_PAR_STEP + T33_MSCA_PAR_STEP_CH * c + 4));
		if (c)
			m->reg_write(i, 23, t33_msca_chreg(cfg, c, T33_MSCA_CH_R74),
				     t33_mc_w(t33_mc_par(m, i), T33_MSCA_PAR_CH0_W4));
	}
	if (multi)
		m->sys_write(t33_msca_chreg(0, c, T33_MSCA_CH_R28), 0);
	else
		m->reg_write(i, 23, t33_msca_chreg(cfg, c, T33_MSCA_CH_R28), 0);
	m->reg_write(i, 23, t33_msca_chreg(cfg, c, T33_MSCA_CH_R24), 0xffffffff);
	stride = t33_msca_stride(c, e->crop_width, c == 0 ? m->sys_read(0x100) : 0);
	if (multi) {
		m->sys_write(t33_msca_chreg(0, c, T33_MSCA_CH_STRIDE_A), stride);
		m->sys_write(t33_msca_chreg(0, c, T33_MSCA_CH_STRIDE_B), stride);
	} else {
		m->reg_write(i, 23, t33_msca_chreg(cfg, c, T33_MSCA_CH_STRIDE_A), stride);
		m->reg_write(i, 23, t33_msca_chreg(cfg, c, T33_MSCA_CH_STRIDE_B), stride);
	}
	m->reg_write(i, 23, cfg ? 1 : 0xf0010, 1);
	if (!multi)
		return 1;
	m->chx_en(i, c, 1);
	if (!m->dma_state(23))
		return m->cfg_trig(i, 23);
	*m->refresh = 1;
	return 1;
}

/*
 * tisp_msca_t33_{two,thr,four,six}_point_normalized core: taps positions pos[], the vendor's add / sub tap
 * orders, out + 1 output entries (at most 25: n <= 8), the function name and line of the sum check message.
 */
static inline void t33_msca_norm_v(u32 n, short *c, const int *pos, int taps, const int *add, const int *sub,
				   int out, const char *fn, int line)
{
	int tmp[25] = { 0 }, tap[6], k[6], p, t, s, err;

	for (p = 0; p != (int)n; p++) {
		s = 0;
		for (t = 0; t < taps; t++) {
			k[t] = pos[t] - p < 0 ? p - pos[t] : pos[t] - p;
			s += c[k[t]];
		}
		err = 0;
		for (t = 0; t < taps; t++) {
			int v = c[k[t]], hv = v < 0 ? -(s / 2) : s / 2;

			tap[t] = (v * 0x800 + hv) / s;
			tmp[k[t]] = tap[t];
			err += tap[t];
		}
		err -= 0x800;
		if (err < 0) {
			for (t = 0; t < -err; t++)
				tap[add[t]]++;
		} else {
			for (t = 0; t < err; t++)
				tap[sub[t]]--;
		}
		for (t = 0; t < taps; t++)
			tmp[k[t]] = tap[t];
	}
	for (p = 0; p != (int)n; p++) {
		s = 0;
		for (t = 0; t < taps; t++)
			s += tmp[pos[t] - p < 0 ? p - pos[t] : pos[t] - p];
		if (((p != 0 && p != (int)n) || ((u32)(s - 0x7ff) & ~2U)) && s != 0x800)
			isp_printf(0, "[ISP][%s, %d]: === error : data_sum = %d; === \n", fn, line, s);
	}
	for (t = 0; t <= out; t++)
		c[t] = (short)tmp[t];
}

/* tisp_msca_t33_two_point_normalized: taps at 0, n */
static inline void t33_msca_two_point_v(u32 n, u32 taps, short *c)
{
	static const int add[2] = { 0, 1 }, sub[2] = { 1, 0 };
	int pos[2] = { 0, (int)n };

	(void)taps;
	t33_msca_norm_v(n, c, pos, 2, add, sub, (int)(n & 0x7fffffff), "tisp_msca_t33_two_point_normalized", 199);
}

/* tisp_msca_t33_thr_point_normalized: taps at n - 3n/2, 2n - 3n/2, 3n - 3n/2 */
static inline void t33_msca_thr_point_v(u32 n, u32 taps, short *c)
{
	static const int add[3] = { 1, 0, 2 }, sub[3] = { 2, 0, 1 };
	u32 h = (n * 3) >> 1;
	int pos[3] = { (int)(n - h), (int)(2 * n - h), (int)(3 * n - h) };

	(void)taps;
	t33_msca_norm_v(n, c, pos, 3, add, sub, (int)h, "tisp_msca_t33_thr_point_normalized", 0x11c);
}

/* tisp_msca_t33_four_ponit_normalized: taps at -n, 0, n, 2n */
static inline void t33_msca_four_point_v(u32 n, u32 taps, short *c)
{
	static const int add[4] = { 1, 2, 0, 3 }, sub[4] = { 3, 0, 2, 1 };
	int pos[4] = { -(int)n, 0, (int)n, (int)(n << 1) };

	(void)taps;
	t33_msca_norm_v(n, c, pos, 4, add, sub, (int)((n & 0x3fffffff) << 1), "tisp_msca_t33_four_ponit_normalized",
			0x170);
}

/* tisp_msca_t33_six_point_normalized: taps at -2n .. 3n */
static inline void t33_msca_six_point_v(u32 n, u32 taps, short *c)
{
	static const int add[6] = { 2, 3, 1, 4, 0, 5 }, sub[6] = { 5, 0, 4, 1, 3, 2 };
	int pos[6] = { -2 * (int)n, -(int)n, 0, (int)n, 2 * (int)n, 3 * (int)n };

	(void)taps;
	t33_msca_norm_v(n, c, pos, 6, add, sub, (int)((n * 6) >> 1), "tisp_msca_t33_six_point_normalized", 0x1c4);
}

#endif /* TX_ISP_T33_MSCACUR_H */
