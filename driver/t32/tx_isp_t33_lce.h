/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) LCE (local contrast), module list 16, IQ bin section 15
 * (0x3dc bytes): the list part of tisp_lce_init.
 *
 *  - tisp_lce_size_para_calc: the statistics grid from the sensor size
 *    (2 * ((h / 2) / 12) rows, 2 * ((w / 2) / 24) columns, the remainders,
 *    cell counts and their reciprocals); the vendor keeps its defaults for
 *    1920x1080, which this calculation gives as well.  Written into a copy
 *    of the section (bytes 6..9, 0x0a.., 0x1c, 0x2e4.., 0x2ea.., 0x2f2..).
 *  - tisp_lce_malloc_cfg: the curve buffer (0x2d00 bytes, 0xc0a4) and the
 *    statistics buffer (0x13410 bytes in four parts, 0xc090..0xc09c).
 *  - tisp_lce_curve_init_default + tisp_lce_write_all_reg: the default
 *    curve (20 bytes 0, 8 .. 0x38, 0x40, 0x50 .. 0xf0) in both halves of
 *    the curve buffer.
 *  - tisp_lce_bin_para_update + func_lce_para_update: register fields from
 *    the section; the nine 0xc06c curve points are the 11-point u16 tables
 *    at 0x1fc interpolated over the EV (sec[0x3d9] = 0, knots 0x2fc) or the
 *    BV (knots 0x328); at init both are 0.
 *
 * Not here: the LSF list 37 (written by the same init: tx_isp_t33_lsf.h),
 * the mode with sec[0x2fb] = sec[0xc8] = 1 (0xc0a4 then takes the LSF
 * buffer: the list is not built), the per-frame soft process (openimp #444).
 * QEMU trace of the vendor module (openimp #388): list 16 word-equal but
 * for the DMA addresses.
 */
#ifndef TX_ISP_T33_LCE_H
#define TX_ISP_T33_LCE_H

#include "tx_isp_t33_blk.h"
#include "tx_isp_t33_intp2.h"

#define T33_MOD_LCE		16
#define T33_SEC_LCE		15
#define T33_LCE_SEC_BYTES	0x3dcU
#define T33_LCE_CURVE_BYTES	0x2d00U		/* two sets of 0x1680 bytes */
#define T33_LCE_STAT_BYTES	0x13410U	/* four parts 0x4d08 apart */

static const struct t33_tcmd t33_lce_tmpl[] = {
	{ 0x0c010, 1, 0 }, { 0x0c040, 13, 0 }, { 0x0c080, 2, 0 }, { 0x0c090, 6, 0 }, { 0x0c0e0, 1, 0 },
	{ 0x0c06c, 5, 1 }, { 0x0c0d8, 5, 1 },
};

static inline void t33_lce_put16(u8 *p, u32 v)
{
	p[0] = (u8)v;
	p[1] = (u8)(v >> 8);
}

/* section 15: the size fields tisp_lce_size_para_calc writes */
#define T33_LCE_S_ROWS		0x06	/* bytes: grid rows, columns, the remainders of height and width */
#define T33_LCE_S_COLS		0x07
#define T33_LCE_S_REM_H		0x08
#define T33_LCE_S_REM_W		0x09
#define T33_LCE_S_BLOCK_RCP	0x0a	/* nine u16: reciprocals of the block products */
#define T33_LCE_S_RCP_SHIFT	0x1c
#define T33_LCE_S_PIXELS	0x2e4	/* u32 width x height, then its reciprocal byte and the byte 12 */
#define T33_LCE_S_PIXEL_RCP	0x2e8
#define T33_LCE_S_CELLS		0x2ea	/* four u16 cell counts */
#define T33_LCE_S_CELL_RCP	0x2f2	/* four u16 reciprocals of them */

/* tisp_lce_size_para_calc into the section copy s */
static inline void t33_lce_size(u8 *s, u32 h, u32 w)
{
	u32 rh = (h >> 1) % 12, rw = (w >> 1) % 24, rows = ((h >> 1) / 12) * 2, cols = ((w >> 1) / 24) * 2;
	u32 n0, n1, n2, n3 = rows * cols, cells[4], nr[3], nc[3], p[9], one, sh, i, j;

	if (!rh && !rw) {
		n0 = n1 = n2 = n3;
	} else if (!rh) {
		n0 = n2 = (cols + 2) * rows;
		n1 = n3;
	} else if (!rw) {
		n0 = n1 = (rows + 2) * cols;
		n2 = n3;
	} else {
		n0 = (rows + 2) * (cols + 2);
		n1 = cols * (rows + 2);
		n2 = rows * (cols + 2);
	}
	/* the four cell counts and their reciprocals (2^25 / n, rounded) */
	cells[0] = n0;
	cells[1] = n1;
	cells[2] = n2;
	cells[3] = n3;
	for (i = 0; i < 4; i++) {
		t33_lce_put16(s + T33_LCE_S_CELLS + 2 * i, cells[i]);
		t33_lce_put16(s + T33_LCE_S_CELL_RCP + 2 * i, ((cells[i] >> 1) + 0x2000000) / cells[i]);
	}
	/* the nine block products, their reciprocals and the shift those take */
	nr[0] = rh ? rows + 2 : rows;
	nr[1] = rows + (rh != 0);
	nr[2] = rows;
	nc[0] = rw ? cols + 2 : cols;
	nc[1] = cols + (rw != 0);
	nc[2] = cols;
	for (i = 0; i < 3; i++)
		for (j = 0; j < 3; j++)
			p[3 * i + j] = nc[j] * nr[i];
	for (sh = 3, one = 0x8000000; sh < 10 && p[8] <= 0x4000U >> (sh - 3); sh++)
		one >>= 1;
	for (i = 0; i < 9; i++)
		t33_lce_put16(s + T33_LCE_S_BLOCK_RCP + 2 * i, p[i] ? ((p[i] >> 1) + one) / p[i] : 0);
	s[T33_LCE_S_RCP_SHIFT] = (u8)sh;
	s[T33_LCE_S_ROWS] = (u8)rows;
	s[T33_LCE_S_COLS] = (u8)cols;
	s[T33_LCE_S_REM_H] = (u8)rh;
	s[T33_LCE_S_REM_W] = (u8)rw;
	/* the pixel count, 2^26 / (pixels / 4) (its low byte) and the shift byte 12 */
	t33_lce_put16(s + T33_LCE_S_PIXELS, w * h);
	t33_lce_put16(s + T33_LCE_S_PIXELS + 2, (w * h) >> 16);
	s[T33_LCE_S_PIXEL_RCP] = (u8)(0x4000000 / ((w * h) >> 2));
	s[T33_LCE_S_PIXEL_RCP + 1] = 0xc;
}

/* tisp_ev_intp_uint16_t / tisp_bv_intp_uint16_t: 11 u16 points over 11 LE u32 knots (bv: falling) */
static inline u16 t33_intp_u16(u32 x, const u8 *e, const u8 *t, int bv)
{
	return bv ? t33_bv_intp_u16(x, e, t) : t33_ev_intp_u16(x, e, t);
}

/* tisp_ev_intp_uint8_t / tisp_bv_intp_uint8_t: 11 u8 points over 11 LE u32 knots (bv: falling) */
static inline u32 t33_intp_u8(u32 x, const u8 *e, const u8 *t, int bv)
{
	return bv ? t33_bv_intp_u8(x, e, t) : t33_ev_intp_u8(x, e, t);
}

/* section 15: what the init of lists 16 (LCE) and 37 (LSF) reads by name */
#define T33_LCE_S_SOFT		0x05	/* byte: soft update state; 4 clears bit 16 of 0x25074 */
#define T33_LCE_S_GAUSS		0xac	/* four byte triples scale, sigma, centre of the LSF weight sets */
#define T33_LCE_S_LSF_EN	0xc8	/* byte 1, with _LSF_MODE 1: the LSF mode (no LCE list) */
#define T33_LCE_S_CURVE_PT	0x1fc	/* nine 11-point u16 tables: the 0xc06c curve points */
#define T33_LCE_S_LSF_MODE	0x2fb
#define T33_LCE_S_EV_KNOT	0x2fc	/* 11 LE u32, rising */
#define T33_LCE_S_BV_KNOT	0x328	/* 11 LE u32, falling */
#define T33_LCE_S_BV_MODE	0x3d9	/* byte: the tables run over the BV knots */
#define T33_LCE_TABLE_U16	0x16U	/* bytes of an 11-point u16 table */

static inline int t33_lce_lsf_mode(const u8 *s)
{
	return s[T33_LCE_S_LSF_MODE] == 1 && s[T33_LCE_S_LSF_EN] == 1;
}

/*
 * A register field of the two lists: the list slot takes (value & mask)
 * << shift, the value being a byte, an LE u16 or an LE u32 of the section at
 * off, or the 11-point u8 / u16 table at off taken at the EV (BV).
 */
enum { T33_LCE_F_U8, T33_LCE_F_U16, T33_LCE_F_U32, T33_LCE_F_TAB8, T33_LCE_F_TAB16 };

struct t33_lce_field {
	u8 slot, kind, shift;
	u16 off;
	u32 mask;
};

static inline void t33_lce_fields(const u8 *s, u32 ev, u32 bv, const struct t33_lce_field *f, unsigned int n,
				  u32 *l)
{
	int isbv = s[T33_LCE_S_BV_MODE] != 0;
	const u8 *knot = s + (isbv ? T33_LCE_S_BV_KNOT : T33_LCE_S_EV_KNOT);
	u32 x = isbv ? bv : ev, val;
	unsigned int i;

	for (i = 0; i < n; i++) {
		const u8 *p = s + f[i].off;

		switch (f[i].kind) {
		case T33_LCE_F_U8:
			val = p[0];
			break;
		case T33_LCE_F_U16:
			val = t32_tp_le16(p);
			break;
		case T33_LCE_F_U32:
			val = t33_le32(p);
			break;
		case T33_LCE_F_TAB8:
			val = t33_intp_u8(x, knot, p, isbv);
			break;
		default:
			val = t33_intp_u16(x, knot, p, isbv);
			break;
		}
		l[f[i].slot + 1] |= (val & f[i].mask) << f[i].shift;
	}
}

/* list 16: slot, kind, shift, section offset, mask (tisp_lce_bin_para_update + func_lce_para_update) */
static const struct t33_lce_field t33_lce_map[] = {
	/* 0xc048 / 0xc04c: grid rows, columns, remainders, reciprocal shift */
	{ 3, T33_LCE_F_U8, 16, 0x06, 0xff }, { 3, T33_LCE_F_U8, 0, 0x07, 0x7f },
	{ 4, T33_LCE_F_U8, 8, 0x08, 0xf }, { 4, T33_LCE_F_U8, 20, 0x1c, 0xf }, { 4, T33_LCE_F_U8, 0, 0x09, 0x1f },
	/* 0xc050 .. 0xc064: the nine block reciprocals */
	{ 5, T33_LCE_F_U16, 0, 0x0a, 0x1fff }, { 5, T33_LCE_F_U16, 16, 0x0c, 0x1fff },
	{ 6, T33_LCE_F_U16, 0, 0x0e, 0x1fff },
	{ 7, T33_LCE_F_U16, 0, 0x10, 0x1fff }, { 7, T33_LCE_F_U16, 16, 0x12, 0x1fff },
	{ 8, T33_LCE_F_U16, 0, 0x14, 0x1fff },
	{ 9, T33_LCE_F_U16, 0, 0x16, 0x1fff }, { 9, T33_LCE_F_U16, 16, 0x18, 0x1fff },
	{ 10, T33_LCE_F_U16, 0, 0x1a, 0x1fff },
	/* 0xc068 .. 0xc070 */
	{ 0xb, T33_LCE_F_U16, 0, 0x2c2, 0x3ff }, { 0xb, T33_LCE_F_U16, 16, 0x2c4, 0x3ff },
	{ 0xc, T33_LCE_F_U16, 0, 0x2c6, 0x3ff }, { 0xc, T33_LCE_F_U16, 16, 0x2c8, 0x3ff },
	{ 0xd, T33_LCE_F_U8, 0, 0x1f8, 1 }, { 0xd, T33_LCE_F_U8, 8, 0x1f9, 3 }, { 0xd, T33_LCE_F_U8, 16, 0x1fa, 1 },
	/* the 0xc06c port: nine curve points at the EV */
	{ 0x1d, T33_LCE_F_TAB16, 0, T33_LCE_S_CURVE_PT + 0 * T33_LCE_TABLE_U16, 0x1ff },
	{ 0x1d, T33_LCE_F_TAB16, 16, T33_LCE_S_CURVE_PT + 1 * T33_LCE_TABLE_U16, 0x1ff },
	{ 0x1e, T33_LCE_F_TAB16, 0, T33_LCE_S_CURVE_PT + 2 * T33_LCE_TABLE_U16, 0x1ff },
	{ 0x1e, T33_LCE_F_TAB16, 16, T33_LCE_S_CURVE_PT + 3 * T33_LCE_TABLE_U16, 0x1ff },
	{ 0x1f, T33_LCE_F_TAB16, 0, T33_LCE_S_CURVE_PT + 4 * T33_LCE_TABLE_U16, 0x1ff },
	{ 0x1f, T33_LCE_F_TAB16, 16, T33_LCE_S_CURVE_PT + 5 * T33_LCE_TABLE_U16, 0x1ff },
	{ 0x20, T33_LCE_F_TAB16, 0, T33_LCE_S_CURVE_PT + 6 * T33_LCE_TABLE_U16, 0x1ff },
	{ 0x20, T33_LCE_F_TAB16, 16, T33_LCE_S_CURVE_PT + 7 * T33_LCE_TABLE_U16, 0x1ff },
	{ 0x21, T33_LCE_F_TAB16, 0, T33_LCE_S_CURVE_PT + 8 * T33_LCE_TABLE_U16, 0x1ff },
	/* 0xc080, 0xc0a0 and the 0xc0d8 port (five words of the section) */
	{ 0x11, T33_LCE_F_U8, 16, 0x2fa, 0xf }, { 0x18, T33_LCE_F_U8, 20, 0xca, 1 },
	{ 0x23, T33_LCE_F_U32, 0, 0x2cb, 0xffffffffU }, { 0x24, T33_LCE_F_U32, 0, 0x2cf, 0xffffffffU },
	{ 0x25, T33_LCE_F_U32, 0, 0x2d3, 0xffffffffU }, { 0x26, T33_LCE_F_U32, 0, 0x2d7, 0xffffffffU },
	{ 0x27, T33_LCE_F_U32, 0, 0x2db, 0xffffffffU },
};

/* the default curve (tisp_lce_curve_init_default) in both halves of the curve buffer */
static inline void t33_lce_curve_default(u8 *buf)
{
	static const u8 c[20] = { 0, 8, 0x10, 0x18, 0x20, 0x28, 0x30, 0x38, 0x40, 0x50,
				  0x60, 0x70, 0x80, 0x90, 0xa0, 0xb0, 0xc0, 0xd0, 0xe0, 0xf0 };
	u32 i;

	for (i = 0; i < T33_LCE_CURVE_BYTES; i++)
		buf[i] = c[i % 20];
}

/*
 * Block init into list l (capacity cap words): s a writable copy of section
 * 15 (the size fields are written into it), w / h the sensor size, ev / bv
 * the exposure values (0 at init), curve / stat the physical addresses of
 * the curve buffer (filled by the caller with t33_lce_curve_default) and of
 * the statistics buffer.  Returns the list length, -1 for the LSF mode.
 */
static inline int t33_lce_init(u8 *s, u32 w, u32 h, u32 ev, u32 bv, u32 curve, u32 stat, u32 *l, u32 cap)
{
	int len;

	if (!w || !h || t33_lce_lsf_mode(s))
		return -1;
	len = t33_rcfg_tmpl_init(l, cap, t33_lce_tmpl, ARRAY_SIZE(t33_lce_tmpl));
	if (len <= 0)
		return len;
	t33_lce_size(s, h, w);
	/* tisp_lce_malloc_cfg */
	T33_SW(l, 0x14, stat);
	T33_SW(l, 0x15, stat + 0x4d08);
	T33_SW(l, 0x16, stat + 0x9a10);
	T33_SW(l, 0x17, stat + 0xe718);
	/* tisp_lce_write_all_reg (default curve), then the curve buffer kept */
	T33_SW(l, 0x19, curve);
	T33_SW(l, 0xf, 0);
	T33_SW(l, 1, 1);
	T33_SW(l, 0x1b, 0);
	/* the fixed bits of 0xc080 and 0xc0a0, then every field of the section (the template values are 0) */
	T33_SW(l, 0x11, 3);
	T33_SW(l, 0x18, 0x1e0 | 0x10000);
	t33_lce_fields(s, ev, bv, t33_lce_map, ARRAY_SIZE(t33_lce_map), l);
	return len;
}

#endif /* TX_ISP_T33_LCE_H */
