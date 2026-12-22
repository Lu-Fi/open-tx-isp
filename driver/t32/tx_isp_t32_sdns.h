/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T32 chroma denoise (SDNS, block 0x13000) from the IQ bin at AddSensor (S4
 * step 5): tisp_sdns_init -> tisp_sdns_intp_reg_refresh (55 point tables
 * interpolated at the gain index 1.0 = 0x10000, tisp_sdns_write_all_reg, the
 * 0x13010 trigger) and the block id.
 *
 * IQ bin section 22 (628 bytes): +4 / +5 enable fields, tables of 11 bytes
 * from +6 (a few are 12 or 20 bytes apart), single bytes at +0xcc, +0xe3,
 * +0x147, +0x153, +0x16a.. +0x172, +0x189.
 *
 * Checked bit-exact against the vendor flow (Matt Davis' recovered C, PR #15)
 * by tests/t32_oracle (t32_sdns_oracle, t32_sdnsf_oracle).
 */
#ifndef TX_ISP_T32_SDNS_H
#define TX_ISP_T32_SDNS_H

#include "tx_isp_t32_tp.h"
#include "tx_isp_t32_dmsc.h"

#define T32_SEC_SDNS		22
#define T32_SDNS_SEC_BYTES	628U
#define T32_SDNS_ID		0x0134da11U
#define T32_SDNS_WRITES		27

/* { table offset in the section, output byte } of tisp_sdns_intp */
static const u16 t32_sdns_map[55][2] = {
	{0x6, 0}, {0x11, 1}, {0x1c, 2}, {0x27, 3}, {0x32, 4}, {0x3d, 5}, {0x48, 6}, {0x53, 7}, 
	{0x5e, 8}, {0x69, 9}, {0x74, 10}, {0x7f, 11}, {0x8a, 12}, {0x95, 13}, {0xa0, 14}, {0xab, 
	15}, {0xb6, 16}, {0xc1, 17}, {0xcd, 18}, {0xd8, 19}, {0xe4, 20}, {0xef, 21}, {0xfa, 22}, 
	{0x105, 23}, {0x110, 24}, {0x11b, 25}, {0x126, 26}, {0x131, 27}, {0x13c, 28}, {0x148, 
	29}, {0x154, 30}, {0x15f, 31}, {0x173, 32}, {0x17e, 33}, {0x18a, 34}, {0x195, 35}, 
	{0x1a0, 36}, {0x1ab, 37}, {0x1b6, 38}, {0x1c1, 39}, {0x1cc, 40}, {0x1d7, 41}, {0x1e2, 
	42}, {0x1ed, 43}, {0x1f8, 44}, {0x203, 45}, {0x20e, 46}, {0x219, 47}, {0x224, 48}, 
	{0x22f, 49}, {0x23a, 50}, {0x245, 51}, {0x250, 52}, {0x25b, 53}, {0x266, 54}
};

/* tisp_sdns_param_scale */
static inline u32 t32_sdns_scale(u32 v)
{
	if (v > 0x40) {
		if (v < 0x81)
			return (v - 0x30) * 4;
		if (v < 0xc1)
			return (v - 0x6c) * 0x10;
		if (v < 0x100) {
			v = (v - 0x96) * 0x20;
			return v > 0xbf4 ? 0xbf4 : (v & 0xffff);
		}
	}
	return v;
}

/*
 * tisp_sdns_write_all_reg: the 25 register words in the vendor's write order.  Two table runs (struct
 * t32_tp_field, tx_isp_t32_tp.h: V = a field of the 55 interpolated bytes, S = a field of section 22) around
 * the five words of the scaled bytes 0..9 (tisp_sdns_param_scale, 12 bits each, the odd byte in the high half).
 */
#define R	T32_TP_R
#define V	T32_TP_V
#define S	T32_TP_S
#define END	T32_TP_END

static const struct t32_tp_field t32_sdns_fields[] = {
	R(0x13020), S(4, 3, 0),
	R(0x13024), S(5, 3, 0),
	END,
	R(0x1303c), V(0xa, 32, 0),
	R(0x13040), V(0xe, 32, 0),
	R(0x13044), S(0xcc, 6, 0),
	R(0x13048), V(0x12, 16, 0),
	R(0x1304c), V(0x14, 5, 8), S(0xe3, 6, 0),
	R(0x13050), V(0x18, 7, 24), V(0x17, 7, 16), V(0x16, 7, 8), V(0x15, 7, 0),
	R(0x13054), V(0x1c, 7, 24), V(0x1b, 7, 16), V(0x1a, 7, 8), V(0x19, 7, 0),
	R(0x13058), S(0x153, 6, 16), V(0x1d, 8, 8), S(0x147, 6, 0),
	R(0x1305c), S(0x16a, 2, 16), V(0x1f, 7, 8), V(0x1e, 7, 0),
	R(0x13060), S(0x16d, 3, 12), S(0x16c, 3, 8), S(0x16b, 5, 0),
	R(0x13064), S(0x172, 4, 16), S(0x171, 3, 12), S(0x170, 3, 8), S(0x16f, 3, 4), S(0x16e, 3, 0),
	R(0x13068), S(0x189, 2, 16), V(0x21, 5, 8), V(0x20, 5, 0),
	R(0x1306c), V(0x25, 5, 24), V(0x24, 5, 16), V(0x23, 5, 8), V(0x22, 5, 0),
	R(0x13070), V(0x29, 5, 24), V(0x28, 5, 16), V(0x27, 5, 8), V(0x26, 5, 0),
	R(0x13074), V(0x2a, 8, 1),
	R(0x13078), V(0x2b, 32, 0),
	R(0x1307c), V(0x2f, 32, 0),
	R(0x13080), V(0x33, 32, 0),
	END,
};

#undef R
#undef V
#undef S
#undef END

static inline void t32_sdns_put_regs(const u8 *sec, const u8 *o, struct t32_front_write *w, unsigned int *np)
{
	const struct t32_tp_field *f;
	unsigned int n, k;

	f = t32_tp_put_fields(t32_sdns_fields, sec, o, w, np);
	n = *np;
	for (k = 0; k < 10; k += 2)
		T32_FWR(w, n, 0x13028 + 2 * k,
			(t32_sdns_scale(o[k + 1]) & 0xfff) << 16 | (t32_sdns_scale(o[k]) & 0xfff));
	*np = n;
	t32_tp_put_fields(f, sec, o, w, np);
}

static inline int t32_sdns_init(const u8 *sec, struct t32_front_write *w)
{
	u8 o[55];
	unsigned int n = 0, k;

	for (k = 0; k < 55; k++)
		o[t32_sdns_map[k][1]] = t32_tp_intp_u8(1, 0, sec + t32_sdns_map[k][0]);
	t32_sdns_put_regs(sec, o, w, &n);
	T32_FWR(w, n, 0x13010, 1);
	T32_FWR(w, n, 0x13000, T32_SDNS_ID);
	return (int)n;
}

/*
 * Per-frame path: tisp_sdns_par_refresh / tisp_sdns_refresh /
 * tisp_sdns_dn_params_refresh / tisp_sdns_wake_up.
 */
struct t32_sdns_ctx {
	u8 *sec;		/* IQ bin section 22 */
	u8 *param;		/* 55 interpolated parameter bytes */
	u32 gain;		/* last accepted gain */
	u32 rsvd;
	u32 ratio;		/* vendor ctx +16: tisp_ratio byte, 128 at init (neutral) */
};

static inline void t32_sdns_intp(struct t32_sdns_ctx *ctx, u8 ch, u32 gain)
{
	unsigned int k;

	(void)ch;
	for (k = 0; k < 55; k++)
		ctx->param[t32_sdns_map[k][1]] =
			t32_tp_intp_u8(gain >> 16, gain & 0xffff,
				       ctx->sec + t32_sdns_map[k][0]);
	/*
	 * SDK 2.1.0 tisp_sdns_intp (PRJ007 drv .dis 0x75314..0x75370): the ctx
	 * ratio byte (+16, lw s5,16(v0)) scales output byte 20 (limit 16) and
	 * byte 31 with the negated ratio (limit 108) via tisp_ratio.  2.0.0
	 * ends after byte 54.  Ratio 128 (init value) leaves both unchanged.
	 */
	ctx->param[20] = t32_dmsc_ratio(ctx->ratio, ctx->param[20], 16);
	ctx->param[31] = t32_dmsc_ratio(-ctx->ratio, ctx->param[31], 108);
}

static inline void t32_sdns_write_all_reg(const struct t32_sdns_ctx *ctx, u8 ch,
					  struct t32_front_write *w, unsigned int *n)
{
	(void)ch;
	t32_sdns_put_regs(ctx->sec, ctx->param, w, n);
}

static inline void t32_sdns_reg_trig(u8 ch, struct t32_front_write *w, unsigned int *n)
{
	(void)ch;
	T32_FWR(w, *n, 0x13010, 1);
}

static inline void t32_sdns_intp_reg_refresh(struct t32_sdns_ctx *ctx, u8 ch, u32 gain,
					     struct t32_front_write *w, unsigned int *n)
{
	t32_sdns_intp(ctx, ch, gain);
	t32_sdns_write_all_reg(ctx, ch, w, n);
	t32_sdns_reg_trig(ch, w, n);
}

static inline void t32_sdns_par_refresh_impl(struct t32_sdns_ctx *ctx, u8 ch, u32 gain,
					     u32 threshold, struct t32_front_write *w,
					     unsigned int *n)
{
	u32 old = ctx->gain;

	if (old == (u32)-1) {
		ctx->gain = gain;
		t32_sdns_intp_reg_refresh(ctx, ch, gain, w, n);
	} else {
		u32 diff = gain > old ? gain - old : old - gain;

		if (diff >= threshold) {
			ctx->gain = gain;
			t32_sdns_intp_reg_refresh(ctx, ch, gain, w, n);
		}
	}
}

static inline int t32_sdns_par_refresh(struct t32_sdns_ctx *ctx, u8 ch, u32 gain,
				       u32 threshold, struct t32_front_write *w)
{
	unsigned int n = 0;

	t32_sdns_par_refresh_impl(ctx, ch, gain, threshold, w, &n);
	return (int)n;
}

static inline int t32_sdns_refresh(struct t32_sdns_ctx *ctx, u8 ch, u32 gain,
				   struct t32_front_write *w)
{
	unsigned int n = 0;

	t32_sdns_par_refresh_impl(ctx, ch, gain, 256U, w, &n);
	t32_sdns_intp_reg_refresh(ctx, ch, ctx->gain, w, &n);
	return (int)n;
}

static inline int t32_sdns_dn_params_refresh(struct t32_sdns_ctx *ctx, u8 ch,
					     u8 *tuning_base, struct t32_front_write *w)
{
	unsigned int n = 0;

	ctx->sec = tuning_base + 0xe588;
	t32_sdns_intp_reg_refresh(ctx, ch, ctx->gain, w, &n);
	return (int)n;
}

static inline int t32_sdns_wake_up(struct t32_sdns_ctx *ctx, u8 ch,
				   struct t32_front_write *w)
{
	unsigned int n = 0;

	t32_sdns_write_all_reg(ctx, ch, w, &n);
	t32_sdns_reg_trig(ch, w, &n);
	return (int)n;
}

/*
 * Parameter accessors (tisp_sdns_param_array_get / _set / _deinit /
 * _all_reg_refresh).  The vendor indexes the context array t32_data_e2410 by
 * channel; the port takes the context (or its slot) directly.
 */

/* tisp_sdns_param_array_get: the section is copied out whole */
static inline int t32_sdns_param_array_get(const struct t32_sdns_ctx *ctx, u8 *buf, u32 *len)
{
	memcpy(buf, ctx->sec, T32_SDNS_SEC_BYTES);
	*len = T32_SDNS_SEC_BYTES;
	return 0;
}

/* tisp_sdns_all_reg_refresh: the interpolate + write path of the refresh */
static inline int t32_sdns_all_reg_refresh(struct t32_sdns_ctx *ctx, u8 ch, u32 gain,
					   struct t32_front_write *w)
{
	unsigned int n = 0;

	t32_sdns_intp_reg_refresh(ctx, ch, gain, w, &n);
	return (int)n;
}

/* tisp_sdns_param_array_set: replace the section, then tisp_sdns_refresh at the stored gain */
static inline int t32_sdns_param_array_set(struct t32_sdns_ctx *ctx, u8 ch, const u8 *buf,
					   struct t32_front_write *w)
{
	memcpy(ctx->sec, buf, T32_SDNS_SEC_BYTES);
	return t32_sdns_refresh(ctx, ch, ctx->gain, w);
}

/* tisp_sdns_deinit: free the parameter block and the context, clear the slot */
static inline int t32_sdns_deinit(void (*vfree)(void *p), void (*kfree)(void *p),
				  struct t32_sdns_ctx **slot)
{
	struct t32_sdns_ctx *ctx = *slot;

	if (ctx) {
		if (ctx->param) {
			vfree(ctx->param);
			ctx->param = NULL;
		}
		kfree(*slot);
		*slot = NULL;
	}
	return 0;
}

#endif /* TX_ISP_T32_SDNS_H */

