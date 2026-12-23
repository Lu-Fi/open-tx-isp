/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) AWB statistics set-up (module list 29) and white balance
 * gains (AWBG, module list 7), as tisp_awb_init leaves them on the AWB
 * section (IQ bin section 2):
 *  - tisp_awb_malloc_info: four 0x7400 byte zone statistics buffers, 4 - 1
 *    in use (slots 11..15);
 *  - tisp_awb_params_refresh: zone counts from 0xc72 / 0xc76, raised until
 *    a zone is at most 0x7e pixel pairs wide / high; the zone sizes go to
 *    the section words 0xc78.. (x) and 0xc96.. (y) as the vendor keeps them;
 *  - tisp_awb_set_hardware_param: zone start / count, the statistics
 *    control word, the zone size, tisp_awb_set_regional_threshold and
 *    tisp_awb_set_lum_th_freq at the AWB's interpolation point (word
 *    0x10434 of the AWB state: 0x400 after init, i.e. point 0, 0x400/65536);
 *  - tisp_awb_set_gain on the section's start gains: R / B from 0x18 / 0x1c
 *    scaled by 0x34 / 0x38 (fix_point_mult2_32, Q from 0xcea, shift 0xcec),
 *    the CT offset pair for the start CT 0x2c (0xbf8.. thresholds 0xc10 /
 *    0xc14), clamped to 0x3fff.  The R word carries 0x4000000; the B word
 *    does not: tisp_awb_gain_reg sets the bit in both, but tisp_awb_set_gain
 *    passes the B word through a 16 bit local (vendor module: lhu of the
 *    gain_reg result's second word before tisp_reg_write_t33(7, 4)).
 *    Vendor trace 0x6044 = 0x740 confirms, so the vendor value is kept.
 * QEMU trace of the vendor module (openimp #389): lists 29 and 7 word-equal
 * on day / night / cust / dw70; 0x160fc (slot 0x2c) has no store in the
 * vendor code (stale list memory, 0x2480 / 0x80509290 in the traces).
 */
#ifndef TX_ISP_T33_AWB_H
#define TX_ISP_T33_AWB_H

#include "tx_isp_t33_blk.h"

#define T33_MOD_AWB		29
#define T33_MOD_AWBG		7
#define T33_SEC_AWB		2
#define T33_AWB_SEC_MIN		0x1598U		/* highest table read: 0x1582 + 22 */
#define T33_AWB_STAT_ONE	0x7400U		/* one zone statistics buffer */
#define T33_AWB_STAT_BYTES	(4 * T33_AWB_STAT_ONE)
#define T33_AWB_INIT_TGAIN	0x400U		/* AWB state 0x10434 after tisp_awb_init */
#define T33_AWB_CT_OFF_INIT	0x400U		/* AWB state 0x7460 / 0x7464 after init */

/* AWB section halfwords the init list reads (tisp_awb_set_hardware_param, _set_lum_th_freq) */
#define T33_AWB_SEC_WIN_Y0	0xc70U		/* statistics window start line */
#define T33_AWB_SEC_ZONES_Y	0xc72U		/* zone rows (raised until a zone is <= 0x7e high) */
#define T33_AWB_SEC_WIN_X0	0xc74U		/* statistics window start column */
#define T33_AWB_SEC_ZONES_X	0xc76U		/* zone columns */
#define T33_AWB_SEC_LTF_BYTE3	0xccaU		/* lum_th_freq: list word 10 bits 24..31 */
#define T33_AWB_SEC_LTF_BIT0	0xcceU		/* lum_th_freq: list word 0x28 bit 0 */
#define T33_AWB_SEC_LTF_SEL	0xcd0U		/* lum_th_freq: list word 0x28 bits 16..17 */
/*
 * gain-interpolated u16 table n (11 points, 22 bytes each): 0..7 the
 * regional thresholds (list words 6..9), 8..10 the three low bytes of
 * list word 10, 11..18 the nibbles of list words 0x29 and 0x2b
 */
#define T33_AWB_SEC_GTAB(n)	(0x11ecU + 22U * (n))

static const struct t33_tcmd t33_awb_tmpl[] = {
	{ 0x16010, 1, 0 }, { 0x16040, 2, 0 }, { 0x16064, 39, 0 },
};

static const struct t33_tcmd t33_awbg_tmpl[] = {
	{ 0x6010, 1, 0 }, { 0x6040, 2, 0 },
};

static inline u32 t33_awb_s16(const u8 *sec, u32 o)
{
	return sec[o] | (u32)sec[o + 1] << 8;
}

/* fix_point_mult2_32: (a * b) >> q in 32 bit pieces, as the vendor does */
static inline u32 t33_fpm2_32(u32 q, u32 a, u32 b)
{
	u32 m = 0xffffffffU >> ((0U - q) & 31), ah = a >> (q & 31), bh = b >> (q & 31);
	u32 al = a & m, bl = b & m;

	return al * bh + ah * bl + ((ah * bh) << (q & 31)) + ((al * bl) >> (q & 31));
}

/* zone count from c, raised until ((size - start + 1) / 2) / count <= 0x7e; *zs = that zone size */
static inline u32 t33_awb_zones(u32 size, u32 start, u32 c, u32 *zs)
{
	u32 z;

	if (!c)
		c = 1;
	for (;;) {
		z = (u32)(((int)(size - start + 1) / 2) / (int)c);
		if ((z & 0xffff) <= 0x7e)
			break;
		c = (c + 1) & 0xffff;
	}
	*zs = z & 0xffff;
	return c;
}

/* word of two interpolated u16 tables: lo | hi << 16 */
static inline u32 t33_awb_ip2(const u8 *sec, u32 lo, u32 hi, u32 i, u32 f)
{
	return t32_tp_intp_u16(i, f, sec + lo) | (u32)t32_tp_intp_u16(i, f, sec + hi) << 16;
}

/*
 * AWB list for a w x h picture from the AWB section sec at interpolation
 * point tgain (T33_AWB_INIT_TGAIN after init); stat: the physical address
 * of the T33_AWB_STAT_BYTES statistics buffers.  Returns the list length.
 */
static inline int t33_awb_init(const u8 *sec, u32 w, u32 h, u32 tgain, u32 stat, u32 *l, u32 cap)
{
	int len = t33_rcfg_tmpl_init(l, cap, t33_awb_tmpl, ARRAY_SIZE(t33_awb_tmpl));
	u32 y0 = t33_awb_s16(sec, T33_AWB_SEC_WIN_Y0), x0 = t33_awb_s16(sec, T33_AWB_SEC_WIN_X0), zx, zy, nx, ny, k;
	u32 i = tgain >> 16, f = tgain & 0xffff;

	if (len <= 0)
		return len;
	nx = t33_awb_zones(w, x0, t33_awb_s16(sec, T33_AWB_SEC_ZONES_X), &zx);
	ny = t33_awb_zones(h, y0, t33_awb_s16(sec, T33_AWB_SEC_ZONES_Y), &zy);
	/* tisp_awb_malloc_info */
	for (k = 0; k < 4; k++)
		T33_SW(l, 11 + k, stat + T33_AWB_STAT_ONE * k);
	/* tisp_awb_set_hardware_param */
	T33_SW(l, 3, (x0 & 0xfff) << 16 | (y0 & 0xfff));
	T33_SW(l, 4, (ny & 0x3f) << 8 | (nx & 0x3f));
	T33_SW(l, 0xf, 3 | 0x1010100);
	T33_SW(l, 0x2a, (zy & 0x7f) << 16 | (zx & 0x7f));
	/* tisp_awb_set_regional_threshold */
	T33_SW(l, 6, t33_awb_ip2(sec, T33_AWB_SEC_GTAB(0), T33_AWB_SEC_GTAB(1), i, f));
	T33_SW(l, 7, t33_awb_ip2(sec, T33_AWB_SEC_GTAB(2), T33_AWB_SEC_GTAB(3), i, f));
	T33_SW(l, 8, t33_awb_ip2(sec, T33_AWB_SEC_GTAB(4), T33_AWB_SEC_GTAB(5), i, f));
	T33_SW(l, 9, t33_awb_ip2(sec, T33_AWB_SEC_GTAB(6), T33_AWB_SEC_GTAB(7), i, f));
	/* tisp_awb_set_lum_th_freq */
	T33_SW(l, 10, t32_tp_intp_u16(i, f, sec + T33_AWB_SEC_GTAB(8)) |
		      (u32)t32_tp_intp_u16(i, f, sec + T33_AWB_SEC_GTAB(9)) << 8 |
		      (u32)t32_tp_intp_u16(i, f, sec + T33_AWB_SEC_GTAB(10)) << 16 |
		      t33_awb_s16(sec, T33_AWB_SEC_LTF_BYTE3) << 24);
	T33_SW(l, 0x28, (t33_awb_s16(sec, T33_AWB_SEC_LTF_SEL) & 3) << 16 |
			(t33_awb_s16(sec, T33_AWB_SEC_LTF_BIT0) & 1));
	T33_SW(l, 0x29, (t32_tp_intp_u16(i, f, sec + T33_AWB_SEC_GTAB(11)) & 0xf) |
			(t32_tp_intp_u16(i, f, sec + T33_AWB_SEC_GTAB(12)) & 0xf) << 8 |
			(t32_tp_intp_u16(i, f, sec + T33_AWB_SEC_GTAB(13)) & 0xf) << 16 |
			(u32)(t32_tp_intp_u16(i, f, sec + T33_AWB_SEC_GTAB(14)) & 0xf) << 24);
	T33_SW(l, 0x2b, (t32_tp_intp_u16(i, f, sec + T33_AWB_SEC_GTAB(15)) & 0xf) |
			(t32_tp_intp_u16(i, f, sec + T33_AWB_SEC_GTAB(16)) & 0xf) << 8 |
			(t32_tp_intp_u16(i, f, sec + T33_AWB_SEC_GTAB(17)) & 0xf) << 16 |
			(u32)(t32_tp_intp_u16(i, f, sec + T33_AWB_SEC_GTAB(18)) & 0xf) << 24);
	T33_SW(l, 1, 1);
	return len;
}

/*
 * AWB section words read by tisp_awb_set_gain's start path (IQ section 2):
 * the start R / B balances and their calibration words, the start CT and the
 * two CT thresholds that select one of the three offset pairs.  The T32
 * module's struct t32_awb_par names the same section words.
 */
enum {
	T33_AWB_SEC_WB_R	= 0x18,		/* start red balance */
	T33_AWB_SEC_WB_B	= 0x1c,		/* start blue balance */
	T33_AWB_SEC_CT		= 0x2c,		/* start colour temperature */
	T33_AWB_SEC_CAL_R	= 0x34,		/* red calibration gain */
	T33_AWB_SEC_CAL_B	= 0x38,		/* blue calibration gain */
	T33_AWB_SEC_HOT_R	= 0xbf8,	/* offset pair for ct >= ct_hi */
	T33_AWB_SEC_HOT_B	= 0xbfc,
	T33_AWB_SEC_MID_R	= 0xc00,	/* offset pair for ct_lo < ct < ct_hi */
	T33_AWB_SEC_MID_B	= 0xc04,
	T33_AWB_SEC_COLD_R	= 0xc08,	/* offset pair for ct <= ct_lo */
	T33_AWB_SEC_COLD_B	= 0xc0c,
	T33_AWB_SEC_CT_LO	= 0xc10,	/* lower CT threshold */
	T33_AWB_SEC_CT_HI	= 0xc14,	/* upper CT threshold */
	T33_AWB_SEC_FP_SHIFT	= 0xcea,	/* fixed point shift (Q) */
	T33_AWB_SEC_OUT_SHIFT	= 0xcec,	/* shift of the gain word */
};

/*
 * tisp_awb_set_gain's start path (AWB mode 0, no manual gain): the section's
 * start R / B gains, *r / *b in the AWBG word format.  last_ct: the CT of the
 * previous run (0 after init); the CT offsets change only on a 200 K step.
 */
static inline void t33_awb_start_gain(const u8 *sec, u32 last_ct, u32 *r, u32 *b)
{
	u32 fp_shift = t33_awb_s16(sec, T33_AWB_SEC_FP_SHIFT);
	u32 out_shift = t33_awb_s16(sec, T33_AWB_SEC_OUT_SHIFT);
	u32 ct = t33_le32(sec + T33_AWB_SEC_CT);
	u32 r_gain, b_gain, off_r = T33_AWB_CT_OFF_INIT, off_b = T33_AWB_CT_OFF_INIT;
	u32 round = 1U << ((out_shift - 1) & 31);

	r_gain = (t33_fpm2_32(fp_shift, t33_le32(sec + T33_AWB_SEC_WB_R) << (out_shift & 31),
			      t33_le32(sec + T33_AWB_SEC_CAL_R) << ((fp_shift - 10) & 31)) + round) >>
		 (out_shift & 31);
	b_gain = (t33_fpm2_32(fp_shift, t33_le32(sec + T33_AWB_SEC_WB_B) << (out_shift & 31),
			      t33_le32(sec + T33_AWB_SEC_CAL_B) << ((fp_shift - 10) & 31)) + round) >>
		 (out_shift & 31);
	if ((ct > last_ct ? ct - last_ct : last_ct - ct) >= 200) {
		if (ct >= t33_le32(sec + T33_AWB_SEC_CT_HI)) {
			off_r = t33_le32(sec + T33_AWB_SEC_HOT_R);
			off_b = t33_le32(sec + T33_AWB_SEC_HOT_B);
		} else if (t33_le32(sec + T33_AWB_SEC_CT_LO) < ct) {
			off_r = t33_le32(sec + T33_AWB_SEC_MID_R);
			off_b = t33_le32(sec + T33_AWB_SEC_MID_B);
		} else {
			off_r = t33_le32(sec + T33_AWB_SEC_COLD_R);
			off_b = t33_le32(sec + T33_AWB_SEC_COLD_B);
		}
	}
	r_gain = r_gain * 4 + off_r - 0x400;
	b_gain = b_gain * 4 + off_b - 0x400;
	*r = (r_gain > 0x3fff ? 0x3fff : r_gain) | 0x4000000;
	*b = (b_gain > 0x3fff ? 0x3fff : b_gain) & 0xffff;	/* the vendor's 16 bit B word */
}

/* AWBG list: R / B words from t33_awb_start_gain (or the AWB algorithm) */
static inline int t33_awbg_init(u32 r, u32 b, u32 *l, u32 cap)
{
	int len = t33_rcfg_tmpl_init(l, cap, t33_awbg_tmpl, ARRAY_SIZE(t33_awbg_tmpl));

	if (len <= 0)
		return len;
	T33_SW(l, 3, r);
	T33_SW(l, 4, b);
	T33_SW(l, 1, 1);
	return len;
}

#endif /* TX_ISP_T33_AWB_H */
