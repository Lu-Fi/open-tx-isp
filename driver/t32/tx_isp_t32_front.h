/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T32 ISP front end: colour space conversion (CSC), chroma range (CSCCR)
 * and the ISP top block, initialised from the IQ bin as the vendor tisp does
 * at AddSensor (S4).  Register writes in the vendor's order.
 *
 * Reverse engineered flow (PRJ007 driver): tisp_csc_init / _update_para /
 * _write_reg, tisp_csccr_init / _update_para / _write_reg, tisp_top_init and
 * tisp_top_reg_cfg.  Parameter blocks are IQ bin sections 9 (CSC, 104
 * bytes), 10 (CSCCR, 20 bytes) and 0 (top, 100 bytes; one byte per control
 * bit).  Checked against the vendor's writes in the QEMU trace (run v1, cv8001
 * PRJ007 bin, 3840x2160 SRGGB10): host test tx_isp_t32_front_test.
 *
 * Only the default parameter path is built (CSC/CSCCR taken from the bin, no
 * mode table, no day/night switch, single pipeline, no WDR).
 */
#ifndef TX_ISP_T32_FRONT_H
#define TX_ISP_T32_FRONT_H

#ifndef __KERNEL__
#ifndef T32_HOST_U32
#define T32_HOST_U32
typedef uint32_t u32;
#endif
#ifndef T32_HOST_U8
#define T32_HOST_U8
typedef uint8_t u8;
typedef uint16_t u16;
#endif
#include <string.h>
#endif

#define T32_FRONT_ID		0x0134da11U
#define T32_FRONT_MAX_WRITES	48

/* IQ bin section indexes (tx_isp_t32_iq.h walks the table) */
#define T32_IQ_SEC_TOP		0
#define T32_IQ_SEC_CSC		9
#define T32_IQ_SEC_CSCCR	10

#define T32_CSC_BYTES		104U
#define T32_CSCCR_BYTES		20U
#define T32_TOP_BYTES		100U

struct t32_front_write {
	u32 reg, val;
};

/* input_mbus_fmt of the vendor ABI (tx-isp-videodev.h) */
#define T32_MBUS_SBGGR8		0x5200U
#define T32_MBUS_SRGGB12	0x520bU

/*
 * isp_mbus_to_bayer, for the Bayer codes of 8, 10 and 12 bits (0x5200 ..
 * 0x520b): bit depth class (0, 1, 2) << 16 | colour order (BGGR 1, GBRG 3,
 * GRBG 2, RGGB 0).  -1 for codes the front end does not take here.
 */
static inline int t32_mbus_to_bayer(u32 code)
{
	static const u8 order[4] = { 1, 3, 2, 0 };

	if (code < T32_MBUS_SBGGR8 || code > T32_MBUS_SRGGB12)
		return -1;
	return (int)((((code - T32_MBUS_SBGGR8) >> 2) << 16) | order[(code - T32_MBUS_SBGGR8) & 3]);
}

static inline u32 t32_front_le32(const u8 *p)
{
	return p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

static inline int t32_front_s16(const u8 *p)
{
	return (short)(p[0] | p[1] << 8);
}

/* tisp_round_int64(x, sign, 6): arithmetic shift with the bit below rounding up */
static inline int t32_front_round6(int x)
{
	return (x >> 6) + ((x >> 5) & 1);
}

#define T32_FW(w, n, r, v) do { (w)[(n)].reg = (r); (w)[(n)].val = (v); (n)++; } while (0)

/* IQ section 9 (colour space conversion, 104 bytes; the BCSH block keeps a copy): byte offsets */
enum {
	T32_CSC_SEC_MAT		= 0x04,		/* nine s32: RGB -> YCbCr matrix */
	T32_CSC_SEC_INV		= 0x28,		/* nine s32: the inverse matrix */
	T32_CSC_SEC_OFFS	= 0x4c,		/* three s16 offsets, 9 bits each in 0xb040 / 0xb044 */
	T32_CSC_SEC_AUX		= 0x52,		/* six bytes the BCSH block takes over with the matrices */
	T32_CSC_SEC_CTRL	= 0x58,		/* three control bytes of 0xb040: bit 0, bits 4..6, bits 8..10 */
	T32_CSC_SEC_MODE	= 0x5b,		/* colour space mode 0..5 (t32_csc_modes) */
	T32_CSC_SEC_AUX2	= 0x5c,		/* six more such bytes */
	T32_CSC_SEC_PATH	= 0x62,		/* two path bytes, cleared by tisp_csc_init in its copy */
};
/* the vendor's working bytes in tisp_csc_init: the three control bytes first, the six bytes of 0xb054 / 0xb058 at 28 */
#define T32_CSC_B_TAIL		28
#define T32_CSC_B_BYTES		34

/*
 * The vendor loads the matrix of the selected mode (byte 0x5b of the section:
 * BT.601, BT.709, BT.2020, each full or limited range) into its working copy
 * at init, over the bin's own values; the bin supplies the mode and a few
 * offsets.  Rows are Y, Cb, Cr coefficients in Q16 (Y row sums to 65536),
 * then the offset and clip bytes of the mode.
 */
struct t32_csc_mode {
	int m[9];
	u8 tail[5];
};
static const struct t32_csc_mode t32_csc_modes[6] = {
	{ { 19595, 38470, 7471, -11058, -21710, 32768, 32768, -27439, -5329 }, { 0x80, 0x00, 0xff, 0x00, 0xff } },
	{ { 16829, 33039, 6416, -9714, -19071, 28784, 28784, -24103, -4681 }, { 0x80, 0x10, 0xeb, 0x10, 0xf0 } },
	{ { 13933, 46871, 4732, -7509, -25259, 32768, 32768, -29763, -3005 }, { 0x80, 0x00, 0xff, 0x00, 0xff } },
	{ { 11966, 40254, 4064, -6596, -22189, 28784, 28784, -26145, -2639 }, { 0x80, 0x10, 0xeb, 0x10, 0xf0 } },
	{ { 17216, 44433, 3886, -9151, -23617, 32768, 32768, -30133, -2635 }, { 0x80, 0x00, 0xff, 0x00, 0xff } },
	{ { 14786, 38160, 3338, -8038, -20746, 28784, 28784, -26469, -2315 }, { 0x80, 0x10, 0xeb, 0x10, 0xf0 } },
};

/*
 * tisp_csc_init: sec = IQ section 9 (104 bytes); 8 writes plus the block id, 0 for a mode above 5.
 * Checked bit-exact against the vendor flow (Matt Davis' recovered C, PR #15) by
 * tests/t32_oracle (t32_csc_oracle).
 */
static inline unsigned int t32_csc_init(const u8 *sec, struct t32_front_write *w)
{
	short p[14];	/* the vendor's csc_cp: s16 at byte offsets 0 .. 0x1a */
	u8 b[T32_CSC_B_BYTES];
	unsigned int n = 0, i;

	const struct t32_csc_mode *md;

	if (sec[T32_CSC_SEC_MODE] > 5)
		return 0;
	md = &t32_csc_modes[sec[T32_CSC_SEC_MODE]];
	for (i = 0; i < sizeof(b); i++)
		b[i] = 0;
	b[0] = sec[T32_CSC_SEC_CTRL];
	b[1] = sec[T32_CSC_SEC_CTRL + 1];
	b[2] = sec[T32_CSC_SEC_CTRL + 2];
	p[0] = p[1] = 0;
	p[2] = (short)t32_front_s16(sec + T32_CSC_SEC_OFFS);
	p[3] = (short)t32_front_s16(sec + T32_CSC_SEC_OFFS + 2);
	p[4] = (short)t32_front_s16(sec + T32_CSC_SEC_OFFS + 4);
	p[5] = (short)t32_front_round6(md->m[0]);
	p[6] = (short)t32_front_round6(md->m[1]);
	p[7] = (short)t32_front_round6(md->m[2]);
	p[8] = (short)-t32_front_round6(md->m[3]);
	p[9] = (short)-t32_front_round6(md->m[4]);
	p[10] = (short)t32_front_round6(md->m[5]);
	p[11] = (short)t32_front_round6(md->m[6]);
	p[12] = (short)-t32_front_round6(md->m[7]);
	p[13] = (short)-t32_front_round6(md->m[8]);
	for (i = 0; i < 5; i++)
		b[T32_CSC_B_TAIL + 1 + i] = md->tail[i];

	T32_FW(w, n, 0xb040, (b[1] & 7U) << 4 | (b[2] & 7U) << 8 | (b[0] & 1U) |
	       ((u32)p[2] & 0x1ff) << 16);
	T32_FW(w, n, 0xb044, ((u32)p[4] & 0x1ff) << 12 | ((u32)p[3] & 0x1ff));
	T32_FW(w, n, 0xb048, ((u32)p[6] & 0x3ff) << 10 | ((u32)p[7] & 0xff) << 20 | ((u32)p[5] & 0x1ff));
	T32_FW(w, n, 0xb04c, ((u32)p[9] & 0x1ff) << 10 | ((u32)p[10] & 0x3ff) << 20 | ((u32)p[8] & 0x1ff));
	T32_FW(w, n, 0xb050, ((u32)p[12] & 0x1ff) << 10 | ((u32)p[13] & 0x1ff) << 20 | ((u32)p[11] & 0x3ff));
	T32_FW(w, n, 0xb054, b[T32_CSC_B_TAIL] | (u32)b[T32_CSC_B_TAIL + 1] << 8);
	T32_FW(w, n, 0xb058, b[T32_CSC_B_TAIL + 2] | (u32)b[T32_CSC_B_TAIL + 3] << 8 | (u32)b[T32_CSC_B_TAIL + 4] << 16 |
	       (u32)b[T32_CSC_B_TAIL + 5] << 24);
	T32_FW(w, n, 0xb010, 0xffffffff);
	T32_FW(w, n, 0xb000, T32_FRONT_ID);
	return n;
}

/* CSCCR range pairs per mode (default, stretch, compress): min/max Y in, out, min/max C in, out */
static const u8 t32_csccr_modes[3][8] = {
	{ 0x00, 0xff, 0x00, 0xff, 0x00, 0xff, 0x00, 0xff },
	{ 0x10, 0xeb, 0x00, 0xff, 0x10, 0xf0, 0x00, 0xff },
	{ 0x00, 0xff, 0x10, 0xeb, 0x00, 0xff, 0x10, 0xf0 },
};

/*
 * tisp_csccr_init: sec = IQ section 10 (20 bytes, mode in byte 4); -1 for modes not built / bad ranges.
 * Checked bit-exact against the vendor flow (Matt Davis' recovered C, PR #15) by
 * tests/t32_oracle (t32_csccr_oracle).
 */
static inline int t32_csccr_init(const u8 *sec, struct t32_front_write *w)
{
	const u8 *m;
	int y_in, y_out, c_in, c_out, k_y, k_c;
	unsigned int n = 0;

	/* tisp_csccr_para_refresh_by_mode: modes above 2 keep the section's own ranges +5 .. +12 (openimp #534) */
	m = sec[4] <= 2 ? t32_csccr_modes[sec[4]] : sec + 5;
	if (m[1] < m[0] || m[3] < m[2] || m[5] < m[4] || m[7] < m[6] || m[1] == m[0] || m[5] == m[4])
		return -1;
	y_in = m[1] - m[0];
	y_out = m[3] - m[2];
	c_in = m[5] - m[4];
	c_out = m[7] - m[6];
	k_y = (y_out * 0x400 + y_in / 2) / y_in;
	k_c = (c_out * 0x400 + c_in / 2) / c_in;
	if (k_y > 0x7ff)
		k_y = 0x7ff;
	if (k_c > 0x7ff)
		k_c = 0x7ff;
	T32_FW(w, n, 0x14040, (u32)k_y & 0x7ff);
	T32_FW(w, n, 0x14044, ((u32)y_out & 0xff) << 8 | (u32)m[2] << 16 | m[0]);
	T32_FW(w, n, 0x14050, (u32)k_c & 0x7ff);
	T32_FW(w, n, 0x14054, ((u32)(m[7] - 0x80) & 0x1ff) << 16 | ((u32)(m[6] - 0x80) & 0x1ff));
	T32_FW(w, n, 0x14010, 0xffffffff);
	T32_FW(w, n, 0x14000, T32_FRONT_ID);
	return (int)n;
}

#ifdef TX_ISP_T33
/*
 * Vendor T33 tisp_csccr_init (tx-isp-t33.ko 3028d4ac 0xed408): csccrInfo bytes 0..0xb are a memcpy of
 * csccr_cp (u16 C gain 0x400, UV max 0x7f, Y gain 0x400, UV min -0x80; Y out min 0, Y in min 0, Y out
 * range 0xff) and the list 22 slots are written from them whatever the section's mode byte 4 or ranges
 * (tisp_csccr_bin_par_update only prints the range error); no T33 path recomputes them from the mode
 * (#536).  The T32 module computes them from the mode (t32_csccr_init).  Mode 0 gives the same words.
 */
static inline int t33_csccr_cp_init(struct t32_front_write *w)
{
	static const u8 cp[12] = { 0x00, 0x04, 0x7f, 0x00, 0x00, 0x04, 0x80, 0xff, 0x00, 0x00, 0xff, 0x00 };
	u32 c_gain = cp[0] | (u32)cp[1] << 8, uv_max = cp[2] | (u32)cp[3] << 8;
	u32 y_gain = cp[4] | (u32)cp[5] << 8, uv_min = cp[6] | (u32)cp[7] << 8;
	unsigned int n = 0;

	T32_FW(w, n, 0x14040, y_gain & 0x7ff);
	T32_FW(w, n, 0x14044, (u32)cp[10] << 8 | (u32)cp[8] << 16 | cp[9]);
	T32_FW(w, n, 0x14050, c_gain & 0x7ff);
	T32_FW(w, n, 0x14054, (uv_max & 0x1ff) << 16 | (uv_min & 0x1ff));
	T32_FW(w, n, 0x14010, 0xffffffff);	/* T33_CSCCR_EN below, as for the T32 writes */
	T32_FW(w, n, 0x14000, T32_FRONT_ID);
	return (int)n;
}
#endif

/*
 * tisp_top_init (+ tisp_top_reg_cfg): sec = IQ section 0 (100 bytes), bayer
 * from t32_mbus_to_bayer (colour order in bits 0..4, depth class in bits
 * 16..17), info36 = bit 0 of byte 36 of the sensor info the vendor passes
 * (bit 16 of the two Bayer registers).  Pipeline 0, single pipeline, direct
 * register path, no WDR (info byte 39 = 0).  The vendor maps the colour order
 * through a table (identity below 4, +4 up to 19, 0 above) and flags the
 * DE-IR variants (order >= 4).
 *
 * dm = info byte 39 (0x27), which ispcore_core_ops_init fills with the
 * direct_mode (IVDC): 0x100 of sensor 0 is 5 for any non-zero mode
 * (1: sensor 0, 2: sensors < 2, 3: sensors < 3, else all), 4 otherwise
 * (openimp #687; T33: byte 0x2b, #680).
 *
 * Checked bit-exact against the vendor flow (Matt Davis' recovered C, PR #15)
 * by tests/t32_oracle (t32_top_oracle).
 */
static inline unsigned int t32_top_init(const u8 *sec, u32 width, u32 height, u32 bayer, u32 info36,
					u32 dm, struct t32_front_write *w)
{
	u32 size = width << 16 | height, en = 0, ctl = 0, sta = 0;
	u32 idx = bayer & 0x1f, deir = idx < 4 ? 0 : 1;
	u32 order = idx < 4 ? idx : idx < 20 ? idx + 4 : 0;
	u32 depth = (bayer >> 16 & 3) << 8, bit16 = (info36 & 1) << 16;
	unsigned int n = 0, i;

	/* tisp_top_reg_cfg: module enables (+4), control (+0x24), state (+0x44) */
	for (i = 0; i < 32; i++) {
		en |= (u32)(sec[4 + i] & 1) << i;
		ctl |= (u32)(sec[0x24 + i] & 1) << i;
	}
	for (i = 0; i < 10; i++)
		sta |= (u32)sec[0x44 + i] << i;
	if (deir)
		sta |= 4;
	T32_FW(w, n, 0x70, size);
	T32_FW(w, n, 0x80, size);
	T32_FW(w, n, 0x78, deir << 20 | bit16 | depth | order);
	T32_FW(w, n, 0x88, deir << 20 | bit16 | depth);
	T32_FW(w, n, 0x48, 0xffffffff);
	T32_FW(w, n, 0x48, 0xfff7ffff);
	T32_FW(w, n, 0x100, dm ? 5 : 4);
	T32_FW(w, n, 0x40, en);
	T32_FW(w, n, 0x60, sta);
	T32_FW(w, n, 0x6c, ctl);
	return n;
}

/*
 * CSCCR per-frame paths (tisp_csccr_switch_params_write_reg, _sync_api_para,
 * _deinit, _set_uv_clip, _param_array_get/_set, _api_set/_get, _wake_up,
 * _dn_params_refresh).  The vendor context t32_data_e3120[ch] holds three
 * pointers: +0 the 20 byte parameter section (mode byte 4, ranges 5..12,
 * flags 14 source, 15 / 16 sync gates), +4 the derived register block and
 * +8 the 12 byte API block (u32 mode, 8 range bytes).  Aux layout used here:
 * u16 +0 Y gain, +2 Y in min, u16 +4 Y out range, +6 Y out min, u16 +8 C gain,
 * s16 +10 / +12 C out min / max minus 0x80 (as the vendor stores them).
 * Checked bit-exact against the vendor flow (Matt Davis' recovered C, PR #15)
 * by tests/t32_oracle (t32_csccrx_oracle).
 */
struct t32_csccr_ctx {
	u8 *param;
	u8 *aux;
	u8 *api;
};

static inline u32 t32_csccr_le16(const u8 *p)
{
	return p[0] | (u32)p[1] << 8;
}

/* tisp_csccr_para_refresh_by_mode: the range table of the mode, modes above 2 leave the ranges alone */
static inline void t32_csccr_para_refresh_by_mode(u32 mode, u8 *ranges)
{
	if (mode <= 2)
		memcpy(ranges, t32_csccr_modes[mode], 8);
}

/*
 * tisp_csccr_update_para: derived block from the ranges of the parameter
 * section.  Open item: when the API block is not synced (gate byte 15 != 1)
 * the vendor may take the API ranges instead (seen with byte 16 = 0); the
 * selector is not built here, the oracle keeps both copies equal.
 */
static inline int t32_csccr_update_para(struct t32_csccr_ctx *ctx)
{
	const u8 *m = ctx->param + 5;
	u8 *a = ctx->aux;
	u32 y_in, y_out, c_in, c_out, ky, kc;

	/* vendor: only reversed ranges fail; a zero input range divides by zero (-1, not
	 * clamped: the vendor compare is signed), the register masks it with 0x7ff */
	if (m[1] < m[0] || m[3] < m[2] || m[5] < m[4] || m[7] < m[6])
		return -1;
	y_in = m[1] - m[0];
	y_out = m[3] - m[2];
	c_in = m[5] - m[4];
	c_out = m[7] - m[6];
	ky = y_in ? (y_out * 0x400 + y_in / 2) / y_in : 0xffffffffU;
	kc = c_in ? (c_out * 0x400 + c_in / 2) / c_in : 0xffffffffU;
	if ((int)ky > 0x7ff)
		ky = 0x7ff;
	if ((int)kc > 0x7ff)
		kc = 0x7ff;
	a[0] = ky & 0xff;
	a[1] = ky >> 8;
	a[2] = m[0];
	a[4] = y_out & 0xff;
	a[5] = y_out >> 8;
	a[6] = m[2];
	a[8] = kc & 0xff;
	a[9] = kc >> 8;
	a[10] = (m[6] - 0x80) & 0xff;
	a[11] = ((m[6] - 0x80) >> 8) & 0xff;
	a[12] = (m[7] - 0x80) & 0xff;
	a[13] = ((m[7] - 0x80) >> 8) & 0xff;
	return 0;
}

/* the three Y registers shared by tisp_csccr_write_reg and the switch variant */
static inline void t32_csccr_write_yc(const u8 *a, struct t32_front_write *w, unsigned int *n)
{
	T32_FW(w, *n, 0x14040, t32_csccr_le16(a) & 0x7ff);
	T32_FW(w, *n, 0x14044, ((t32_csccr_le16(a + 4) << 8) & 0xffff) | (u32)a[6] << 16 | a[2]);
	T32_FW(w, *n, 0x14050, t32_csccr_le16(a + 8) & 0x7ff);
}

/* tisp_csccr_write_reg (also tisp_csccr_wake_up) */
static inline void t32_csccr_write_reg(const struct t32_csccr_ctx *ctx, struct t32_front_write *w,
				       unsigned int *n)
{
	const u8 *a = ctx->aux;

	t32_csccr_write_yc(a, w, n);
	T32_FW(w, *n, 0x14054, (t32_csccr_le16(a + 12) & 0x1ff) << 16 | (t32_csccr_le16(a + 10) & 0x1ff));
	T32_FW(w, *n, 0x14010, 0xffffffff);
}

/* tisp_csccr_switch_params_write_reg: no UV clip register */
static inline int t32_csccr_switch_params_write_reg(const struct t32_csccr_ctx *ctx, u8 ch,
						    struct t32_front_write *w)
{
	unsigned int n = 0;

	(void)ch;
	t32_csccr_write_yc(ctx->aux, w, &n);
	T32_FW(w, n, 0x14010, 0xffffffff);
	return (int)n;
}

/* tisp_csccr_sync_api_para: dir 1 = parameters to API (gate byte 15), else API to parameters (gate byte 16) */
static inline void t32_csccr_sync_api_para(struct t32_csccr_ctx *ctx, u32 dir)
{
	u8 *p = ctx->param;
	u8 *a = ctx->api;

	if (dir == 1) {
		if (p[15] != 1)
			return;
		a[0] = p[4];
		a[1] = a[2] = a[3] = 0;
		memcpy(a + 4, p + 5, 8);
	} else {
		if (p[16] != 1)
			return;
		p[4] = a[0];
		memcpy(p + 5, a + 4, 8);
	}
}

/* tisp_csccr_set_uv_clip: dn = tisp_day_or_night_g_ctrl (0 day, 1 night, else error without effect) */
static inline void t32_csccr_set_uv_clip(u32 dn, u32 *uv, struct t32_front_write *w, unsigned int *n)
{
	if (dn == 0) {
		T32_FW(w, *n, 0x14054, 0x7fff80);
		T32_FW(w, *n, 0x14010, 0xffffffff);
		*uv = 0x7fff80;
	} else if (dn == 1) {
		T32_FW(w, *n, 0x14054, 0);
		T32_FW(w, *n, 0x14010, 0xffffffff);
		*uv = 0;
	}
}

/* tisp_csccr_param_array_get */
static inline int t32_csccr_param_array_get(const struct t32_csccr_ctx *ctx, u8 *buf, u32 *len)
{
	memcpy(buf, ctx->param, T32_CSCCR_BYTES);
	*len = T32_CSCCR_BYTES;
	return 0;
}

/* tisp_csccr_param_array_set */
static inline int t32_csccr_param_array_set(struct t32_csccr_ctx *ctx, const u8 *buf, u32 dn,
					    u32 *uv, struct t32_front_write *w)
{
	unsigned int n = 0;

	memcpy(ctx->param, buf, T32_CSCCR_BYTES);
	ctx->param[14] = 1;
	t32_csccr_para_refresh_by_mode(ctx->param[4], ctx->param + 5);
	t32_csccr_sync_api_para(ctx, 1);
	t32_csccr_update_para(ctx);
	t32_csccr_write_reg(ctx, w, &n);
	t32_csccr_set_uv_clip(dn, uv, w, &n);
	return (int)n;
}

/* tisp_csccr_api_set: buf = 12 byte API block */
static inline int t32_csccr_api_set(struct t32_csccr_ctx *ctx, const u8 *buf, struct t32_front_write *w)
{
	unsigned int n = 0;

	ctx->param[14] = 2;
	memcpy(ctx->api, buf, 12);
	t32_csccr_para_refresh_by_mode(t32_front_le32(buf), ctx->api + 4);
	t32_csccr_sync_api_para(ctx, 0);
	t32_csccr_update_para(ctx);
	t32_csccr_write_reg(ctx, w, &n);
	return (int)n;
}

/* tisp_csccr_api_get: -1 without a context */
static inline int t32_csccr_api_get(const struct t32_csccr_ctx *ctx, u8 *buf)
{
	if (!ctx)
		return -1;
	memcpy(buf, ctx->api, 12);
	return 0;
}

/* tisp_csccr_wake_up */
static inline int t32_csccr_wake_up(const struct t32_csccr_ctx *ctx, struct t32_front_write *w)
{
	unsigned int n = 0;

	t32_csccr_write_reg(ctx, w, &n);
	return (int)n;
}

/* tisp_csccr_dn_params_refresh: the section is used in place from the tuning base */
static inline int t32_csccr_dn_params_refresh(struct t32_csccr_ctx *ctx, u8 ch, u8 *tuning_base,
					      struct t32_front_write *w)
{
	ctx->param = tuning_base + 27592;
	ctx->param[14] = 1;
	t32_csccr_para_refresh_by_mode(ctx->param[4], ctx->param + 5);
	t32_csccr_sync_api_para(ctx, 1);
	t32_csccr_update_para(ctx);
	return t32_csccr_switch_params_write_reg(ctx, ch, w);
}

/* tisp_csccr_deinit: frees the aux and API blocks and the context, clears the slot */
static inline int t32_csccr_deinit(struct t32_csccr_ctx **slot, void (*vfree)(void *p))
{
	struct t32_csccr_ctx *ctx = *slot;

	if (!ctx)
		return 0;
	if (ctx->aux) {
		vfree(ctx->aux);
		ctx->aux = NULL;
	}
	if (ctx->api) {
		vfree(ctx->api);
		ctx->api = NULL;
	}
	vfree(ctx);
	*slot = NULL;
	return 0;
}

/* tisp_top_reg_cfg: the section-dependent write part of tisp_top_init */
static inline void t32_top_reg_cfg(const u8 *sec, u32 deir, struct t32_front_write *w,
				   unsigned int *n)
{
	u32 en = 0, ctl = 0, sta = 0;
	unsigned int i;

	for (i = 0; i < 32; i++) {
		en |= (u32)(sec[4 + i] & 1) << i;
		ctl |= (u32)(sec[0x24 + i] & 1) << i;
	}
	for (i = 0; i < 10; i++)
		sta |= (u32)sec[0x44 + i] << i;
	if (deir)
		sta |= 4;
	T32_FW(w, *n, 0x40, en);
	T32_FW(w, *n, 0x60, sta);
	T32_FW(w, *n, 0x6c, ctl);
}

/*
 * Per-frame / lifecycle paths of the top block (tisp_top_api_dn_par_refresh,
 * tisp_top_deinit, tisp_top_ipc_*, tisp_top_sleep / _wake_up,
 * tisp_top_param_array_get / _set, tisp_top_frame_count).
 *
 * The vendor keeps the top parameter section (100 bytes) per channel in
 * t32_data_e1484[ch], the sensor info in t32_data_dd0a4[ch], the saved sleep
 * registers in t32_data_e1494 (14 words), the IPC memory size in
 * t32_data_dc0a8 and the IPC config in t32_data_dc074.  The frame counter,
 * the two compare values and the MDNS day/night flag (byte 37 of the channel
 * state) are plain per-channel words (t32_data_f32d8 / f32f8 / f32e8).  The
 * port takes those objects directly.  "direct" is the vendor's
 * t32_data_d03a0 byte.
 *
 * Checked bit-exact against the vendor flow (Matt Davis' recovered C, PR #15)
 * by tests/t32_oracle (t32_topx_oracle).
 */

/*
 * tisp_top_reg_cfg called outside tisp_top_init (day/night refresh, param
 * set): the vendor writes the state register 0x60 only once tisp_top_init
 * has run for the channel (inited); before that only 0x40 and 0x6c.
 */
static inline void t32_top_reg_cfg_run(const u8 *sec, u32 deir, u8 inited,
				       struct t32_front_write *w, unsigned int *n)
{
	struct t32_front_write t[3];
	unsigned int k = 0, i;

	t32_top_reg_cfg(sec, deir, t, &k);
	for (i = 0; i < k; i++)
		if (inited || t[i].reg != 0x60)
			w[(*n)++] = t[i];
}

/* tisp_top_api_dn_par_refresh: copy the day/night section into the channel's
 * parameter block, then re-run tisp_top_reg_cfg */
static inline unsigned int t32_top_api_dn_par_refresh(u8 ch, u8 *param, const u8 *dn_sec,
						      u32 deir, u8 inited, struct t32_front_write *w)
{
	unsigned int n = 0;

	(void)ch;
	memcpy(param, dn_sec, T32_TOP_BYTES);
	t32_top_reg_cfg_run(param, deir, inited, w, &n);
	return n;
}

/* tisp_top_deinit: clear the channel's deinit flag byte */
static inline int t32_top_deinit(u8 ch, u8 *flag)
{
	flag[ch] = 0;
	return 0;
}

/* tisp_top_ipc_get_mem_size: (w & 0xffff) * (h & 0xffff) * 3, + 1, signed
 * divide by 2, stored in the IPC memory size word; returns the size */
static inline u32 t32_top_ipc_get_mem_size(u32 width, u32 height, u32 *mem_size)
{
	u32 v = (width & 0xffff) * (height & 0xffff);

	v = v * 3 + 1;
	v = (u32)((int)v / 2);
	*mem_size = v;
	return v;
}

/* tisp_top_ipc_set_mem_cfg: cfg = the IPC config words (t32_data_dc074).
 * Width goes to word 9; the memory size word 13 selects the registers. */
static inline unsigned int t32_top_ipc_set_mem_cfg(u32 *cfg, u32 width,
						   struct t32_front_write *w)
{
	u32 v = cfg[13] >> 13;
	unsigned int n = 0;

	cfg[9] = width;
	T32_FW(w, n, 4244, width);
	T32_FW(w, n, 4248, v);
	T32_FW(w, n, 4292, (cfg[13] << 1) / 9);
	T32_FW(w, n, 4296, (cfg[13] << 1) / 9);
	if (!v) {
		T32_FW(w, n, 4284, 0);
		T32_FW(w, n, 4288, 0);
	}
	return n;
}

/* tisp_top_ipc_init: info = the channel's sensor info / state block: width
 * +0, height +4, byte 36 bit 0 (IR), byte 41, pipeline mode word +900
 * (1 = single, 3 = dual, else the other dual form) */
static inline unsigned int t32_top_ipc_init(const u8 *info, struct t32_front_write *w)
{
	u32 width = t32_front_le32(info), height = t32_front_le32(info + 4);
	u32 state = t32_front_le32(info + 900);
	u32 size = width << 16 | height;
	unsigned int n = 0;

	if (state == 1) {
		int ir = info[36] & 1;
		u32 area = width * height / 6;

		T32_FW(w, n, 4224, 0);
		T32_FW(w, n, 4228, 0);
		T32_FW(w, n, 4240, 1);
		T32_FW(w, n, 4256, 0xffffffffU);
		T32_FW(w, n, 4260, ir ? 17476 : 4);
		T32_FW(w, n, 4264, 0);
		T32_FW(w, n, 4272, 0xffffffffU);
		T32_FW(w, n, 4276, 0);
		T32_FW(w, n, 4280, 0);
		T32_FW(w, n, 4284, ir ? 0x3ff0000U | 0xf000U : 0xffffffffU);
		T32_FW(w, n, 4288, ir ? 0 : 0xffffffffU);
		T32_FW(w, n, 4292, area);
		T32_FW(w, n, 4296, area);
	} else {
		T32_FW(w, n, 4224, state == 3 ? 2 : 3);
		T32_FW(w, n, 4228, state == 3 ? 2 : 10);
		T32_FW(w, n, 4240, 1);
		T32_FW(w, n, 4256, 0xffffffffU);
		T32_FW(w, n, 4260, (info[41] == 1 || state == 4) ? 17476 : 8196);
		T32_FW(w, n, 4264, 0);
		T32_FW(w, n, 4272, 0xffffffffU);
		T32_FW(w, n, 4276, 0);
		T32_FW(w, n, 4280, 0);
		T32_FW(w, n, 4284, 0xffffffffU);
		T32_FW(w, n, 4288, 0xffffffffU);
		T32_FW(w, n, 128, size);
		T32_FW(w, n, 384, size);
	}
	return n;
}

/* registers saved / restored by sleep and wake_up; the 14th is 120 (9 on the direct path) */
static const u16 t32_top_sleep_regs[13] = {
	144, 528, 532, 536, 540, 736, 740, 744, 752, 1040, 44, 756, 760
};

static inline u32 t32_top_sleep_reg(unsigned int i, u8 direct)
{
	if (i == 13)
		return direct ? 9 : 120;
	return direct ? 16384 : t32_top_sleep_regs[i];
}

/* tisp_top_sleep: save the top registers into the sleep block (14 words) */
static inline void t32_top_sleep(u8 ch, u32 *saved, u8 direct,
				 u32 (*reg_read)(u32 reg))
{
	unsigned int i;

	(void)ch;
	for (i = 0; i < 14; i++)
		saved[i] = reg_read(t32_top_sleep_reg(i, direct));
}

/* tisp_top_wake_up: restore the saved top registers */
static inline unsigned int t32_top_wake_up(u8 ch, const u32 *saved, u8 direct,
					   struct t32_front_write *w)
{
	unsigned int n = 0, i;

	(void)ch;
	for (i = 0; i < 14; i++)
		T32_FW(w, n, t32_top_sleep_reg(i, direct), saved[i]);
	return n;
}

/* tisp_top_param_array_set: replace the channel's parameter block, then
 * re-run tisp_top_reg_cfg */
static inline unsigned int t32_top_param_array_set(u8 ch, u8 *param, const u8 *buf,
						   u32 deir, u8 inited, struct t32_front_write *w)
{
	unsigned int n = 0;

	(void)ch;
	memcpy(param, buf, T32_TOP_BYTES);
	t32_top_reg_cfg_run(param, deir, inited, w, &n);
	return n;
}

/* tisp_top_param_array_get: copy the channel's parameter block out */
static inline int t32_top_param_array_get(u8 ch, const u8 *param, u8 *buf, u32 *len)
{
	(void)ch;
	memcpy(buf, param, T32_TOP_BYTES);
	*len = T32_TOP_BYTES;
	return 0;
}

/*
 * tisp_top_frame_count: count = the channel's 24-bit frame counter,
 * thr_cfg / thr_api = its two compare words.  When the counter reaches
 * thr_cfg: MDNS api2, then (unless the channel is in the MDNS day/night
 * state) the two frame-count registers, and thr_cfg is disarmed (-1).
 * When it equals thr_api: MDNS api, thr_api disarmed.
 */
static inline unsigned int t32_top_frame_count(u8 ch, u32 *count, u32 *thr_cfg, u32 *thr_api,
					       u8 mdns_dn, u8 direct,
					       void (*mdns_api2)(u8 ch),
					       void (*mdns_api)(u8 ch),
					       struct t32_front_write *w)
{
	unsigned int n = 0;
	u32 v = (*count + 1) & 0xffffff;

	*count = v;
	if (v == *thr_cfg) {
		mdns_api2(ch);
		if (!mdns_dn) {
			T32_FW(w, n, direct ? 777 : 0x10000 + 16468, 0x7f0000 | 0xff80);
			T32_FW(w, n, direct ? 771 : 0x10000 + 16400, 0xffffffffU);
		}
		*thr_cfg = 0xffffffffU;
	}
	if (*thr_api == *count) {
		mdns_api(ch);
		*thr_api = 0xffffffffU;
	}
	return n;
}

/*
 * The vendor's six built-in CSC sets (.data CSC_BT601_FULL .. CSC_BT2020_LIMITED,
 * 92 bytes each, byte-equal in tx-isp-t32.ko 3de22982 and tx-isp-t33.ko 3028d4ac):
 * mode word, RGB -> YCbCr matrix (+4), ranges (+40), inverse matrix (+48),
 * second ranges (+84).  Set 0 is also the API template csc_ap; t32_csc_cp0 is
 * the working block template csc_cp.
 */
static const u8 t32_csc_tab[6][92] = {
	{	/* CSC_BT601_FULL */
		0x00, 0x00, 0x00, 0x00, 0x8b, 0x4c, 0x00, 0x00, 0x46, 0x96, 0x00, 0x00, 0x2f, 0x1d, 0x00, 0x00,
		0xce, 0xd4, 0xff, 0xff, 0x32, 0xab, 0xff, 0xff, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00,
		0xd1, 0x94, 0xff, 0xff, 0x2f, 0xeb, 0xff, 0xff, 0x00, 0x80, 0x00, 0xff, 0x00, 0xff, 0x00, 0x00,
		0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0xe9, 0x66, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00,
		0xe7, 0xa7, 0xff, 0xff, 0x2e, 0x49, 0xff, 0xff, 0x00, 0x00, 0x01, 0x00, 0xa2, 0xc5, 0x01, 0x00,
		0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x00, 0xff, 0x00, 0xff, 0x00, 0x00,
	},
	{	/* CSC_BT601_LIMITED */
		0x01, 0x00, 0x00, 0x00, 0xbd, 0x41, 0x00, 0x00, 0x0f, 0x81, 0x00, 0x00, 0x10, 0x19, 0x00, 0x00,
		0x0e, 0xda, 0xff, 0xff, 0x81, 0xb5, 0xff, 0xff, 0x70, 0x70, 0x00, 0x00, 0x70, 0x70, 0x00, 0x00,
		0xd9, 0xa1, 0xff, 0xff, 0xb7, 0xed, 0xff, 0xff, 0x10, 0x80, 0x10, 0xeb, 0x10, 0xf0, 0x00, 0x00,
		0x15, 0x2a, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x95, 0x98, 0x01, 0x00, 0x15, 0x2a, 0x01, 0x00,
		0xb5, 0x9b, 0xff, 0xff, 0xe1, 0x2f, 0xff, 0xff, 0x15, 0x2a, 0x01, 0x00, 0x69, 0x04, 0x02, 0x00,
		0x00, 0x00, 0x00, 0x00, 0x10, 0x80, 0x10, 0xeb, 0x10, 0xf0, 0x00, 0x00,
	},
	{	/* CSC_BT709_FULL */
		0x02, 0x00, 0x00, 0x00, 0x6d, 0x36, 0x00, 0x00, 0x17, 0xb7, 0x00, 0x00, 0x7c, 0x12, 0x00, 0x00,
		0xab, 0xe2, 0xff, 0xff, 0x55, 0x9d, 0xff, 0xff, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00,
		0xbd, 0x8b, 0xff, 0xff, 0x43, 0xf4, 0xff, 0xff, 0x00, 0x80, 0x00, 0xff, 0x00, 0xff, 0x00, 0x00,
		0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x26, 0x93, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00,
		0x0c, 0xd0, 0xff, 0xff, 0x29, 0x88, 0xff, 0xff, 0x00, 0x00, 0x01, 0x00, 0x09, 0xdb, 0x01, 0x00,
		0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x00, 0xff, 0x00, 0xff, 0x00, 0x00,
	},
	{	/* CSC_BT709_LIMITED */
		0x03, 0x00, 0x00, 0x00, 0xbe, 0x2e, 0x00, 0x00, 0x3e, 0x9d, 0x00, 0x00, 0xe0, 0x0f, 0x00, 0x00,
		0x3c, 0xe6, 0xff, 0xff, 0x53, 0xa9, 0xff, 0xff, 0x70, 0x70, 0x00, 0x00, 0x70, 0x70, 0x00, 0x00,
		0xdf, 0x99, 0xff, 0xff, 0xb1, 0xf5, 0xff, 0xff, 0x10, 0x80, 0x10, 0xeb, 0x10, 0xf0, 0x00, 0x00,
		0x15, 0x2a, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0xf1, 0xca, 0x01, 0x00, 0x15, 0x2a, 0x01, 0x00,
		0x69, 0xc9, 0xff, 0xff, 0x93, 0x77, 0xff, 0xff, 0x15, 0x2a, 0x01, 0x00, 0xc6, 0x1c, 0x02, 0x00,
		0x00, 0x00, 0x00, 0x00, 0x10, 0x80, 0x10, 0xeb, 0x10, 0xf0, 0x00, 0x00,
	},
	{	/* CSC_BT2020_FULL */
		0x04, 0x00, 0x00, 0x00, 0x40, 0x43, 0x00, 0x00, 0x91, 0xad, 0x00, 0x00, 0x2e, 0x0f, 0x00, 0x00,
		0x41, 0xdc, 0xff, 0xff, 0xbf, 0xa3, 0xff, 0xff, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00,
		0x4b, 0x8a, 0xff, 0xff, 0xb5, 0xf5, 0xff, 0xff, 0x00, 0x80, 0x00, 0xff, 0x00, 0xff, 0x00, 0x00,
		0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7f, 0x79, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00,
		0xe0, 0xd5, 0xff, 0xff, 0xbc, 0x6d, 0xff, 0xff, 0x00, 0x00, 0x01, 0x00, 0xa3, 0xe1, 0x01, 0x00,
		0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x00, 0xff, 0x00, 0xff, 0x00, 0x00,
	},
	{	/* CSC_BT2020_LIMITED */
		0x05, 0x00, 0x00, 0x00, 0xc2, 0x39, 0x00, 0x00, 0x10, 0x95, 0x00, 0x00, 0x0a, 0x0d, 0x00, 0x00,
		0x9a, 0xe0, 0xff, 0xff, 0xf6, 0xae, 0xff, 0xff, 0x70, 0x70, 0x00, 0x00, 0x70, 0x70, 0x00, 0x00,
		0x9b, 0x98, 0xff, 0xff, 0xf5, 0xf6, 0xff, 0xff, 0x10, 0x80, 0x10, 0xeb, 0x10, 0xf0, 0x00, 0x00,
		0x15, 0x2a, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0xbe, 0xad, 0x01, 0x00, 0x15, 0x2a, 0x01, 0x00,
		0x0b, 0xd0, 0xff, 0xff, 0x7e, 0x59, 0xff, 0xff, 0x15, 0x2a, 0x01, 0x00, 0x4b, 0x24, 0x02, 0x00,
		0x00, 0x00, 0x00, 0x00, 0x10, 0x80, 0x10, 0xeb, 0x10, 0xf0, 0x00, 0x00,
	},
};

static const u8 t32_csc_cp0[0x28] = {
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x32, 0x01, 0x59, 0x02, 0x75, 0x00,
	0xad, 0x00, 0x53, 0x01, 0x00, 0x02, 0x00, 0x02, 0xad, 0x01, 0x53, 0x00, 0x00, 0x80, 0x00, 0xff,
	0x00, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

/*
 * CSC per-frame / control paths: tisp_csc_sync_api_para, _deinit,
 * _param_array_get, _param_array_set, _api_set, _wake_up, _get_full_range.
 * The vendor keeps a context per channel (t32_data_e3110[ch]) with three
 * pointers: the 104 byte section copy (+0), the working block whose word at
 * +36 is the full-range flag (+4) and the 92 byte API image (+8).  The port
 * takes the context (or its slot) directly.
 *
 * The register path of set / api_set / wake_up is the vendor chain
 * para_refresh_by_mode -> sync_api_para -> update_para -> write_reg:
 * update_para builds the working block from section bytes 88..90 and
 * 76..81; the matrix, range bytes and mode word come from the section when
 * its byte +98 is 1 (Y offset 0, mode byte +91), else from the API image
 * (matrix +4, range +40, mode word +0).  write_reg packs the working block into
 * the 7 registers plus the 0xb010 trigger.  The inverse matrix and the
 * second range group (section +40 / 92..97, API +48 / 84..89) feed no
 * register; tisp_csc_api_get hands them to BCSH and CLM (openimp #1808).
 * Checked by tests/t32_oracle (t32_cscx_oracle) and the binary oracle
 * t32_binoracle_csc (tx-isp-t32.ko).
 */
#define T32_CSC_API_BYTES	92U

struct t32_csc_ctx {
	u8 *sec;	/* 104 byte section copy */
	u8 *full;	/* working block, full-range flag at +36 */
	u8 *api;	/* 92 byte API image */
};

static inline void t32_csc_copy(u8 *dst, const u8 *src, unsigned int n)
{
	unsigned int i;

	for (i = 0; i < n; i++)
		dst[i] = src[i];
}

/*
 * tisp_csc_sync_api_para: to_api == 1 copies section -> API image when
 * sec[100] == 1; any other value copies API image -> section when
 * sec[101] == 1.  The mode word is API byte 0 (a u32 in the vendor).
 */
static inline void t32_csc_sync_api_para(struct t32_csc_ctx *ctx, u32 to_api)
{
	u8 *sec = ctx->sec;
	u8 *api = ctx->api;
	unsigned int i;

	if (to_api == 1) {
		if (sec[100] != 1)
			return;
		api[0] = sec[91];
		api[1] = api[2] = api[3] = 0;
		for (i = 0; i < 6; i++) {
			api[40 + i] = sec[82 + i];
			api[84 + i] = sec[92 + i];
		}
		t32_csc_copy(api + 4, sec + 4, 36);
		t32_csc_copy(api + 48, sec + 40, 36);
	} else {
		if (sec[101] != 1)
			return;
		sec[91] = api[0];
		for (i = 0; i < 6; i++) {
			sec[82 + i] = api[40 + i];
			sec[92 + i] = api[84 + i];
		}
		t32_csc_copy(sec + 4, api + 4, 36);
		t32_csc_copy(sec + 40, api + 48, 36);
	}
}

/* tisp_csc_deinit: free the three blocks, then the context, clear the slot */
static inline int t32_csc_deinit(void (*vfree)(void *p), struct t32_csc_ctx **slot)
{
	struct t32_csc_ctx *ctx = *slot;

	if (!ctx)
		return 0;
	if (ctx->full) {
		vfree(ctx->full);
		ctx->full = NULL;
	}
	if (ctx->api) {
		vfree(ctx->api);
		ctx->api = NULL;
	}
	if (ctx->sec) {
		vfree(ctx->sec);
		ctx->sec = NULL;
	}
	vfree(*slot);
	*slot = NULL;
	return 0;
}

/* tisp_csc_param_array_get: the section is copied out whole */
static inline int t32_csc_param_array_get(const struct t32_csc_ctx *ctx, u8 *buf, u32 *len)
{
	t32_csc_copy(buf, ctx->sec, T32_CSC_BYTES);
	*len = T32_CSC_BYTES;
	return 0;
}

static inline void t32_csc_put16(u8 *p, u32 v)
{
	p[0] = (u8)v;
	p[1] = (u8)(v >> 8);
}

static inline void t32_csc_put32(u8 *p, u32 v)
{
	p[0] = (u8)v;
	p[1] = (u8)(v >> 8);
	p[2] = (u8)(v >> 16);
	p[3] = (u8)(v >> 24);
}

/*
 * tisp_csc_para_refresh_by_mode (0x8df50): to_api == 1 copies the whole
 * built-in set of the mode into the API image; otherwise the mode's fields
 * go into the section: mode byte +91, matrix +4, ranges +82, second ranges
 * +92, inverse matrix +40.  Modes above 5 are left unchanged.
 */
static inline void t32_csc_refresh_by_mode(u32 mode, u32 to_api, u8 *dst)
{
	const u8 *t;

	if (mode > 5)
		return;
	t = t32_csc_tab[mode];
	if ((to_api & 0xff) == 1) {
		t32_csc_copy(dst, t, T32_CSC_API_BYTES);
		return;
	}
	dst[91] = t[0];
	t32_csc_copy(dst + 82, t + 40, 6);
	t32_csc_copy(dst + 92, t + 84, 6);
	t32_csc_copy(dst + 4, t + 4, 36);
	t32_csc_copy(dst + 40, t + 48, 36);
}

/* matrix coefficients stored negated (Cb and Cr rows, second and third) */
static const u8 t32_csc_neg[9] = { 0, 0, 0, 1, 1, 0, 0, 1, 1 };

/*
 * tisp_csc_update_para: working block (ctx->full): bytes 0..2 = section
 * 88..90, s16 at 4..8 = section 76..81.  Section byte 98 == 1: s16 at
 * 10..26 = rounded section matrix (+4), byte 0x1c = 0, 0x1d..0x21 =
 * section 83..87, +36 = section mode byte 91 as a word.  Otherwise the
 * same from the API image: matrix +4, range bytes +40, mode word +0.
 */
static inline void t32_csc_update_para(struct t32_csc_ctx *ctx)
{
	u8 *w = ctx->full;
	const u8 *sec = ctx->sec;
	/* section when +98 is 1, or +98 is 0 and the last setter (+99) was not the API (< 2) */
	const int use_sec = sec[98] == 1 || (sec[98] == 0 && sec[99] < 2);
	const u8 *m = use_sec ? sec + 4 : ctx->api + 4;
	unsigned int i;
	int v;

	w[0] = sec[88];
	w[1] = sec[89];
	w[2] = sec[90];
	t32_csc_copy(w + 4, sec + 76, 6);
	for (i = 0; i < 9; i++) {
		v = t32_front_round6((int)t32_front_le32(m + 4 * i));
		if (t32_csc_neg[i])
			v = -v;
		t32_csc_put16(w + 10 + 2 * i, (u32)v);
	}
	if (use_sec) {
		w[0x1c] = 0;
		t32_csc_copy(w + 0x1d, sec + 83, 5);
		t32_csc_put32(w + 36, sec[91]);
	} else {
		t32_csc_copy(w + 0x1c, ctx->api + 40, 6);
		t32_csc_copy(w + 36, ctx->api, 4);
	}
}

/* tisp_csc_write_reg: pack the working block, then the 0xb010 trigger */
static inline unsigned int t32_csc_write_reg(const struct t32_csc_ctx *ctx,
					     struct t32_front_write *wr)
{
	const u8 *c = ctx->full;
	int p[14];
	unsigned int n = 0, i;

	for (i = 2; i < 14; i++)
		p[i] = t32_front_s16(c + 2 * i);
	T32_FW(wr, n, 0xb040, (c[1] & 7U) << 4 | (c[2] & 7U) << 8 | (c[0] & 1U) |
	       ((u32)p[2] & 0x1ff) << 16);
	T32_FW(wr, n, 0xb044, ((u32)p[4] & 0x1ff) << 12 | ((u32)p[3] & 0x1ff));
	T32_FW(wr, n, 0xb048, ((u32)p[6] & 0x3ff) << 10 | ((u32)p[7] & 0xff) << 20 | ((u32)p[5] & 0x1ff));
	T32_FW(wr, n, 0xb04c, ((u32)p[9] & 0x1ff) << 10 | ((u32)p[10] & 0x3ff) << 20 | ((u32)p[8] & 0x1ff));
	T32_FW(wr, n, 0xb050, ((u32)p[12] & 0x1ff) << 10 | ((u32)p[13] & 0x1ff) << 20 | ((u32)p[11] & 0x3ff));
	T32_FW(wr, n, 0xb054, c[0x1c] | (u32)c[0x1d] << 8);
	T32_FW(wr, n, 0xb058, t32_front_le32(c + 0x1e));
	T32_FW(wr, n, 0xb010, 0xffffffff);
	return n;
}

/* tisp_csc_param_array_set: new section, flag 1, refresh section, sync section -> API, rewrite */
static inline int t32_csc_param_array_set(struct t32_csc_ctx *ctx, const u8 *buf,
					  struct t32_front_write *w)
{
	t32_csc_copy(ctx->sec, buf, T32_CSC_BYTES);
	ctx->sec[99] = 1;
	t32_csc_refresh_by_mode(ctx->sec[91], 0, ctx->sec);
	t32_csc_sync_api_para(ctx, 1);
	t32_csc_update_para(ctx);
	return (int)t32_csc_write_reg(ctx, w);
}

/* tisp_csc_api_set: flag 2, new API image, refresh API, sync API -> section, rewrite */
static inline int t32_csc_api_set(struct t32_csc_ctx *ctx, const u8 *buf,
				  struct t32_front_write *w)
{
	ctx->sec[99] = 2;
	t32_csc_copy(ctx->api, buf, T32_CSC_API_BYTES);
	t32_csc_refresh_by_mode(t32_front_le32(buf), 1, ctx->api);
	t32_csc_sync_api_para(ctx, 0);
	t32_csc_update_para(ctx);
	return (int)t32_csc_write_reg(ctx, w);
}

/*
 * tisp_csc_api_get (0x8edd4): the CSC set BCSH and CLM read.  From the
 * section when +98 is 1, or +98 is 0 and the last setter (+99) was not the
 * API: mode word +0 = section +91, matrix +4, ranges +40 = 82..87, second
 * ranges +84 = 92..97, inverse +48 = section +40 (other bytes untouched);
 * else the API image.  -1 without a context.
 */
static inline int t32_csc_api_get(const struct t32_csc_ctx *ctx, u8 *out)
{
	const u8 *sec;

	if (!ctx)
		return -1;
	sec = ctx->sec;
	if (sec[98] == 1 || (sec[98] == 0 && sec[99] < 2)) {
		t32_csc_put32(out, sec[91]);
		t32_csc_copy(out + 40, sec + 82, 6);
		t32_csc_copy(out + 84, sec + 92, 6);
		t32_csc_copy(out + 4, sec + 4, 36);
		t32_csc_copy(out + 48, sec + 40, 36);
	} else {
		t32_csc_copy(out, ctx->api, T32_CSC_API_BYTES);
	}
	return 0;
}

/*
 * tisp_csc_api_get of the shipped T32 module (tx-isp-t32.ko 71bfc866,
 * 0x8ad54, 0x54 bytes): the 92 byte API image, always; -1 without a
 * context.  The rebuilt module above (3de22982) answers from the section
 * until the first api_set; both agree once api_set ran (+99 = 2, +98 stays
 * 0 without param_array_set).  The driver follows the shipped module, as
 * #1321 does for the BCSH / CLM init (openimp #1808).
 */
static inline int t32_csc_api_image_get(const struct t32_csc_ctx *ctx, u8 *out)
{
	const u8 *img;

	if (!ctx)
		return -1;
	img = ctx->api;
	t32_csc_copy(out, img, T32_CSC_API_BYTES);
	return 0;
}

/*
 * tisp_csc_init (0x8e9b0) after its three vmallocs, up to its write_reg:
 * section copy with the path bytes +98 / +99 cleared, working block =
 * csc_cp, API image = csc_ap (set 0), refresh the section by its mode,
 * update.  t32_csc_write_reg on the result plus the 0xb000 block id gives
 * the writes of t32_csc_init (modes 0..5, tests/t32_csc_ctx_1808.c).
 */
static inline void t32_csc_ctx_setup(struct t32_csc_ctx *ctx, const u8 *sec)
{
	t32_csc_copy(ctx->sec, sec, T32_CSC_BYTES);
	t32_csc_copy(ctx->full, t32_csc_cp0, sizeof(t32_csc_cp0));
	t32_csc_copy(ctx->api, t32_csc_tab[0], T32_CSC_API_BYTES);
	ctx->sec[98] = 0;
	ctx->sec[99] = 0;
	t32_csc_refresh_by_mode(ctx->sec[91], 0, ctx->sec);
	t32_csc_update_para(ctx);
}

/* tisp_csc_wake_up: tail call of tisp_csc_write_reg */
static inline int t32_csc_wake_up(struct t32_csc_ctx *ctx, struct t32_front_write *w)
{
	return (int)t32_csc_write_reg(ctx, w);
}

/*
 * tisp_csc_get_full_range: 0 without a context, else the word at +36 of the
 * working block (the API mode word update_para copies there)
 */
static inline u32 t32_csc_get_full_range(const struct t32_csc_ctx *ctx)
{
	if (!ctx)
		return 0;
	return t32_front_le32(ctx->full + 36);
}

#undef T32_FW

#endif /* TX_ISP_T32_FRONT_H */
