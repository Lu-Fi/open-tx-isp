/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) AF statistics, module list 31, IQ bin section 24 (0x320
 * bytes): tisp_af_init -> tisp_af_malloc_cfg (statistics buffer 0x6000
 * bytes in four parts at 0x18108..0x18114, 0x18118 = 0x100df),
 * tisp_af_par_init (window sizes from the sensor size, the IIR / FIR filter
 * sets picked by the section's indices, clamped as the vendor does, into
 * the vendor's parameter block) and tisp_af_t33_all_reg_write.  The block
 * is kept in the vendor's byte layout (a[], offsets of the vendor's
 * af_info + 0x404) so each store can be compared with the decompile.
 * Only the path with sec[0x300] = 0 (indices from the section); the
 * gain-indexed path is refused (list not built).  QEMU trace of the vendor
 * module (openimp #388): list 31 word-equal but for the DMA addresses.
 */
#ifndef TX_ISP_T33_AF_H
#define TX_ISP_T33_AF_H

#include "tx_isp_t33_blk.h"

#define T33_MOD_AF		31
#define T33_SEC_AF		24
#define T33_AF_SEC_BYTES	0x320U
#define T33_AF_DMA_BYTES	0x6000U

static const struct t33_tcmd t33_af_tmpl[] = {
	{ 0x18010, 1, 0 }, { 0x18040, 2, 0 }, { 0x18074, 42, 0 }, { 0x18124, 3, 0 },
};

/* tisp_af_par_init filter tables (vendor iir: 21 x 12, fir: 45 x 5; as u16) */
static const u16 t33_af_iir[21][12] = {
	{ 33, 256, 0, 65280, 501, 65291, 256, 0, 65280, 417, 65357, 33 },
	{ 36, 256, 0, 65280, 444, 65275, 256, 0, 65280, 378, 65341, 36 },
	{ 36, 256, 0, 65280, 367, 65326, 256, 0, 65280, 286, 65336, 36 },
	{ 36, 256, 0, 65280, 257, 65328, 256, 0, 65280, 162, 65334, 36 },
	{ 36, 256, 0, 65280, 21, 65332, 256, 0, 65280, 123, 65330, 36 },
	{ 36, 256, 0, 65280, 65515, 65332, 256, 0, 65280, 65413, 65430, 36 },
	{ 66, 256, 0, 65280, 511, 65281, 256, 0, 65280, 294, 65429, 66 },
	{ 66, 256, 0, 65280, 422, 65342, 256, 0, 65280, 262, 65397, 66 },
	{ 66, 236, 0, 65280, 335, 65357, 256, 0, 65280, 162, 65384, 66 },
	{ 66, 256, 0, 65280, 244, 65365, 256, 0, 65280, 37, 65377, 66 },
	{ 66, 256, 0, 65280, 65440, 65375, 256, 0, 65280, 96, 65372, 66 },
	{ 92, 256, 0, 65280, 511, 65281, 256, 0, 65280, 192, 65466, 92 },
	{ 93, 256, 0, 65280, 410, 65355, 256, 0, 65280, 148, 65438, 93 },
	{ 93, 256, 0, 65280, 313, 65381, 256, 0, 65280, 46, 65421, 93 },
	{ 93, 256, 0, 65280, 200, 65396, 256, 0, 65280, 65459, 65408, 93 },
	{ 116, 256, 0, 65280, 511, 65281, 256, 0, 65280, 95, 65486, 116 },
	{ 116, 256, 0, 65280, 404, 65362, 256, 0, 65280, 37, 65462, 116 },
	{ 116, 256, 0, 65280, 298, 65400, 256, 0, 65280, 65470, 65422, 116 },
	{ 138, 256, 0, 65280, 511, 65281, 256, 0, 65280, 0, 65492, 138 },
	{ 139, 256, 0, 65280, 400, 65367, 256, 0, 65280, 65464, 65470, 139 },
	{ 160, 256, 0, 65280, 511, 65281, 256, 0, 65280, 65422, 65486, 160 },
};
static const u16 t33_af_fir[45][5] = {
	{ 56, 126, 158, 126, 56 },
	{ 44, 145, 201, 145, 44 },
	{ 0, 162, 283, 162, 0 },
	{ 65465, 118, 322, 118, 65465 },
	{ 65430, 38, 298, 38, 65430 },
	{ 65430, 65498, 298, 65498, 65430 },
	{ 65465, 65418, 322, 65418, 65465 },
	{ 0, 65374, 283, 65374, 0 },
	{ 44, 65391, 201, 65391, 44 },
	{ 51, 134, 176, 134, 51 },
	{ 27, 157, 242, 157, 27 },
	{ 65501, 148, 316, 148, 65501 },
	{ 65445, 78, 316, 78, 65445 },
	{ 65430, 0, 299, 0, 65430 },
	{ 65445, 65458, 316, 65458, 65445 },
	{ 65501, 65388, 316, 65388, 65501 },
	{ 27, 65379, 242, 65379, 27 },
	{ 40, 145, 208, 145, 40 },
	{ 0, 159, 287, 159, 0 },
	{ 65473, 117, 331, 117, 65473 },
	{ 65438, 38, 314, 38, 65438 },
	{ 65438, 65498, 314, 65498, 65438 },
	{ 65473, 65419, 331, 65419, 65473 },
	{ 0, 65377, 287, 65377, 0 },
	{ 22, 154, 250, 154, 22 },
	{ 65507, 145, 324, 145, 65507 },
	{ 65458, 79, 336, 79, 65458 },
	{ 65442, 0, 325, 0, 65442 },
	{ 65458, 65457, 336, 65457, 65458 },
	{ 65507, 65391, 324, 65391, 65507 },
	{ 0, 153, 296, 153, 0 },
	{ 65486, 116, 349, 116, 65486 },
	{ 65456, 40, 347, 40, 65456 },
	{ 65456, 65496, 347, 65496, 65456 },
	{ 65486, 65420, 349, 65420, 65486 },
	{ 65516, 138, 337, 138, 65516 },
	{ 65479, 80, 370, 80, 65479 },
	{ 65465, 0, 370, 0, 65465 },
	{ 65479, 65456, 370, 65456, 65479 },
	{ 65505, 112, 374, 112, 65505 },
	{ 65483, 41, 398, 41, 65483 },
	{ 65483, 65495, 398, 65495, 65483 },
	{ 65506, 78, 415, 78, 65506 },
	{ 65497, 0, 435, 0, 65497 },
	{ 65517, 41, 464, 41, 65517 },
};

/* list slot of an AF register (layout above) */
static inline unsigned int t33_af_slot(u32 reg)
{
	if (reg == 0x18010)
		return 1;
	if (reg < 0x18074)
		return 3 + (reg - 0x18040) / 4;
	if (reg < 0x18124)
		return 6 + (reg - 0x18074) / 4;
	return 49 + (reg - 0x18124) / 4;
}

#define T33_AF_W(l, reg, x)	T33_SW(l, t33_af_slot(reg), x)

/* section 24 fields (LE u16 unless noted) */
#define T33_AF_S_Y0		0x50	/* window grid: top, rows, left, columns */
#define T33_AF_S_NY		0x52
#define T33_AF_S_X0		0x54
#define T33_AF_S_NX		0x56
#define T33_AF_S_XW		0x58	/* column widths */
#define T33_AF_S_YH		0x76	/* row heights */
#define T33_AF_S_FIR0		0x11c	/* FIR set 0 / 1: pass band lo, hi; the taps 2..4 are written back */
#define T33_AF_S_FIR1		0x146
#define T33_AF_S_IIR0		0x170	/* IIR set 0 / 1: pass band lo, hi; the coefficients 2..11 are written back */
#define T33_AF_S_IIR1		0x1a8
#define T33_AF_S_BYGAIN		0x300	/* u8: filter sets by total gain (not built) */
#define T33_AF_GRID		15	/* widths / heights the section holds */

/* the vendor's parameter block (af_info + 0x404, T33_AF_PAR_BYTES): the fields t33_af_par computes */
#define T33_AF_PAR_BYTES	0xe0U
#define T33_AF_P_NX		0x00	/* u8 */
#define T33_AF_P_NY		0x01	/* u8 */
#define T33_AF_P_X0		0x02
#define T33_AF_P_XW		0x04	/* 15 u16 */
#define T33_AF_P_Y0		0x22
#define T33_AF_P_YH		0x24	/* 15 u8 */
#define T33_AF_P_FIR0		0x34	/* 5 u16 each */
#define T33_AF_P_FIR1		0x3e
#define T33_AF_P_EN		0x48	/* u8: 0xf */
#define T33_AF_P_IIR0		0x4a	/* 10 u16 each */
#define T33_AF_P_IIR1		0x5e
#define T33_AF_P_ON		0xdc	/* u8: 1, then u8 0 */

static inline u32 t33_af_g16(const u8 *p, u32 o)
{
	return (u32)p[o] | (u32)p[o + 1] << 8;
}

static inline void t33_af_p16(u8 *p, u32 o, u32 v)
{
	p[o] = (u8)v;
	p[o + 1] = (u8)(v >> 8);
}

/*
 * Row of a filter table: the pass bands (lo, hi) with lo < hi <= n are stored
 * lo-major, so the row is lo + the sum of (n - i) for i < hi - lo - 1 (16 bit).
 */
static inline u32 t33_af_row(u32 lo, u32 hi, u32 n)
{
	u32 v = 0;
	int i, k = (int)((hi - lo) & 0xffff);

	for (i = 0; i < k - 1; i++)
		v = (v + n - (u32)i) & 0xffff;
	return (v + lo) & 0xffff;
}

/* parameter block bytes / LE u16 copied from the section: { block, section } */
static const u16 t33_af_par8[][2] = {
	{ 0x72, 0x20b }, { 0x73, 0x126 }, { 0x74, 0x128 }, { 0x78, 0x12c }, { 0x79, 0x12e }, { 0x7a, 0x130 },
	{ 0x7e, 0x134 }, { 0x7f, 0x20c }, { 0x80, 0x150 }, { 0x81, 0x152 }, { 0x84, 0x156 }, { 0x85, 0x158 },
	{ 0x86, 0x15a }, { 0x8a, 0x15e }, { 0x8b, 0x20d }, { 0x8c, 0x188 }, { 0x8d, 0x18a }, { 0x90, 0x18e },
	{ 0x91, 0x190 }, { 0x92, 0x192 }, { 0x96, 0x196 }, { 0x97, 0x20e }, { 0x98, 0x1c0 }, { 0x99, 0x1c2 },
	{ 0x9c, 0x1c6 }, { 0x9d, 0x1c8 }, { 0x9e, 0x1ca }, { 0xa2, 0x1ce }, { 0xa3, 0x20f }, { 0xa4, 0x136 },
	{ 0xa5, 0x138 }, { 0xa6, 0x13a }, { 0xa7, 0x13c }, { 0xa8, 0x210 }, { 0xa9, 0x160 }, { 0xaa, 0x162 },
	{ 0xab, 0x164 }, { 0xac, 0x166 }, { 0xad, 0x211 }, { 0xae, 0x198 }, { 0xaf, 0x19a }, { 0xb0, 0x19c },
	{ 0xb1, 0x19e }, { 0xb2, 0x212 }, { 0xb3, 0x1d0 }, { 0xb4, 0x1d2 }, { 0xb5, 0x1d4 }, { 0xb6, 0x1d6 },
	{ 0xb7, 0x213 }, { 0xb8, 0x214 }, { 0xb9, 0x215 }, { 0xba, 0x216 }, { 0xbb, 0x217 }, { 0xbc, 0x218 },
	{ 0xbd, 0x13e }, { 0xbe, 0x140 }, { 0xc4, 0x219 }, { 0xc5, 0x168 }, { 0xc6, 0x16a }, { 0xcc, 0x21a },
	{ 0xcd, 0x1a0 }, { 0xce, 0x1a2 }, { 0xd4, 0x21b }, { 0xd5, 0x1d8 }, { 0xd6, 0x1da },
};

static const u16 t33_af_par16[][2] = {
	{ 0x76, 0x12a }, { 0x7c, 0x132 }, { 0x82, 0x154 }, { 0x88, 0x15c }, { 0x8e, 0x18c }, { 0x94, 0x194 },
	{ 0x9a, 0x1c4 }, { 0xa0, 0x1cc }, { 0xc0, 0x142 }, { 0xc2, 0x144 }, { 0xc8, 0x16c }, { 0xca, 0x16e },
	{ 0xd0, 0x1a4 }, { 0xd2, 0x1a6 }, { 0xd8, 0x1dc }, { 0xda, 0x1de },
};

/* IIR coefficients the parameter block takes (1 and 6 are constant in the hardware) */
static const u8 t33_af_iir_used[10] = { 0, 2, 3, 4, 5, 7, 8, 9, 10, 11 };

/*
 * What tisp_af_par_init cannot take: the vendor would divide by zero, take a
 * negative size or read past its filter tables (its clamps never touch IIR
 * set 1's lo), and the path with the filter sets by total gain is not built.
 */
static inline int t33_af_par_ok(const u8 *s, u32 w, u32 h)
{
	u32 lo1 = t33_af_g16(s, T33_AF_S_IIR1), hi1 = t33_af_g16(s, T33_AF_S_IIR1 + 2);

	if (!t33_af_g16(s, T33_AF_S_NX) || !t33_af_g16(s, T33_AF_S_NY) || s[T33_AF_S_BYGAIN])
		return 0;
	if (w < t33_af_g16(s, T33_AF_S_X0) + 14 || h < t33_af_g16(s, T33_AF_S_Y0) + 2)
		return 0;
	return lo1 < ARRAY_SIZE(t33_af_iir) &&
	       t33_af_row(lo1, lo1 >= hi1 ? lo1 + 1 : hi1, 6) < ARRAY_SIZE(t33_af_iir);
}

/*
 * tisp_af_par_init (vendor 0x343ac), the path with the filter sets from the
 * section (t33_af_par_ok holds): window sizes (even) from the sensor size
 * w x h into the section s, the pass bands clamped as the vendor does, the
 * picked FIR / IIR sets written back into s, then the parameter block a.
 */
static inline void t33_af_par(u8 *s, u32 w, u32 h, u8 *a)
{
	const u16 *fir0, *fir1, *iir0, *iir1;
	u32 nx = t33_af_g16(s, T33_AF_S_NX), ny = t33_af_g16(s, T33_AF_S_NY);
	u32 x0 = t33_af_g16(s, T33_AF_S_X0), y0 = t33_af_g16(s, T33_AF_S_Y0);
	u32 lo1 = t33_af_g16(s, T33_AF_S_IIR1), hi1 = t33_af_g16(s, T33_AF_S_IIR1 + 2);
	u32 v, k, lo0;
	u8 *fir_s0 = s + T33_AF_S_FIR0, *fir_s1 = s + T33_AF_S_FIR1;
	u8 *iir_s0 = s + T33_AF_S_IIR0, *iir_s1 = s + T33_AF_S_IIR1;

	v = ((w - x0 - 14) / nx) & ~1U;
	for (k = 0; k < nx && k < T33_AF_GRID; k++)
		t33_af_p16(s, T33_AF_S_XW + 2 * k, v);
	v = ((h - y0 - 2) / ny) & ~1U;
	for (k = 0; k < ny && k < T33_AF_GRID; k++)
		t33_af_p16(s, T33_AF_S_YH + 2 * k, v);

	/* pass bands: lo below 6 (IIR) / 9 (FIR), hi below 7 / 10; IIR set 1 is clamped into set 0's fields */
	if (t33_af_g16(iir_s0, 0) >= 6 || lo1 >= 6)
		t33_af_p16(iir_s0, 0, 5);
	if (t33_af_g16(fir_s0, 0) >= 9)
		t33_af_p16(fir_s0, 0, 8);
	if (t33_af_g16(fir_s1, 0) >= 9)
		t33_af_p16(fir_s1, 0, 8);
	if (t33_af_g16(iir_s0, 2) >= 7 || hi1 >= 7)
		t33_af_p16(iir_s0, 2, 6);
	if (t33_af_g16(fir_s0, 2) >= 10)
		t33_af_p16(fir_s0, 2, 9);
	if (t33_af_g16(fir_s1, 2) >= 10)
		t33_af_p16(fir_s1, 2, 9);
	/* hi above lo */
	lo0 = t33_af_g16(iir_s0, 0);
	if (t33_af_g16(iir_s0, 2) <= lo0)
		t33_af_p16(iir_s0, 2, lo0 + 1);
	if (lo1 >= hi1)
		t33_af_p16(iir_s1, 2, lo1 + 1);
	if (t33_af_g16(fir_s0, 0) >= t33_af_g16(fir_s0, 2))
		t33_af_p16(fir_s0, 2, t33_af_g16(fir_s0, 0) + 1);
	if (t33_af_g16(fir_s1, 0) >= t33_af_g16(fir_s1, 2))
		t33_af_p16(fir_s1, 2, t33_af_g16(fir_s1, 0) + 1);

	/* rows: in the tables by the clamps (sets 0, FIR) and t33_af_par_ok (IIR set 1) */
	iir0 = t33_af_iir[t33_af_row(lo0, t33_af_g16(iir_s0, 2), 6)];
	iir1 = t33_af_iir[t33_af_row(lo1, t33_af_g16(iir_s1, 2), 6)];
	fir0 = t33_af_fir[t33_af_row(t33_af_g16(fir_s0, 0), t33_af_g16(fir_s0, 2), 9)];
	fir1 = t33_af_fir[t33_af_row(t33_af_g16(fir_s1, 0), t33_af_g16(fir_s1, 2), 9)];
	for (k = 2; k < 5; k++) {
		t33_af_p16(fir_s0, 2 * k, fir0[k]);
		t33_af_p16(fir_s1, 2 * k, fir1[k]);
	}
	for (k = 2; k < 12; k++) {
		t33_af_p16(iir_s0, 2 * k, iir0[k]);
		t33_af_p16(iir_s1, 2 * k, iir1[k]);
	}

	a[T33_AF_P_NX] = (u8)nx;
	a[T33_AF_P_NY] = (u8)ny;
	t33_af_p16(a, T33_AF_P_X0, x0);
	t33_af_p16(a, T33_AF_P_Y0, y0);
	for (k = 0; k < T33_AF_GRID; k++) {
		u32 from = k == 7 ? 6 : k;	/* the vendor copies entry 6 twice, never entry 7 */

		t33_af_p16(a, T33_AF_P_XW + 2 * k, t33_af_g16(s, T33_AF_S_XW + 2 * from));
		a[T33_AF_P_YH + k] = s[T33_AF_S_YH + 2 * from];
	}
	for (k = 0; k < 5; k++) {
		t33_af_p16(a, T33_AF_P_FIR0 + 2 * k, fir0[k]);
		t33_af_p16(a, T33_AF_P_FIR1 + 2 * k, fir1[k]);
	}
	a[T33_AF_P_EN] = 0xf;
	for (k = 0; k < ARRAY_SIZE(t33_af_iir_used); k++) {
		t33_af_p16(a, T33_AF_P_IIR0 + 2 * k, iir0[t33_af_iir_used[k]]);
		t33_af_p16(a, T33_AF_P_IIR1 + 2 * k, iir1[t33_af_iir_used[k]]);
	}
	for (k = 0; k < ARRAY_SIZE(t33_af_par8); k++)
		a[t33_af_par8[k][0]] = s[t33_af_par8[k][1]];
	for (k = 0; k < ARRAY_SIZE(t33_af_par16); k++)
		t33_af_p16(a, t33_af_par16[k][0], t33_af_g16(s, t33_af_par16[k][1]));
	a[T33_AF_P_ON] = 1;
	a[T33_AF_P_ON + 1] = 0;
}

/*
 * tisp_af_t33_all_reg_write (vendor 0x34dd8): 43 stores packed from the
 * parameter block, in the vendor's order (0x18124 / 0x18128 twice, the last
 * store counts), then the trigger.  A field is `bits`
 * bits of the byte / LE u16 / LE u32 at `off`, placed at `shift`.
 */
struct t33_af_fld {
	u8 off, bytes, bits, shift;
};

struct t33_af_reg {
	u32 reg;
	struct t33_af_fld f[8];	/* bytes 0 = unused */
};

#define F8(o, b, s)	{ o, 1, b, s }
#define F16(o, b, s)	{ o, 2, b, s }
#define F32(o, b, s)	{ o, 4, b, s }

static const struct t33_af_reg t33_af_prog[] = {
	{ 0x18040, { F16(0x22, 12, 0), F16(0x02, 12, 16) } },
	{ 0x18044, { F16(0x04, 9, 0), F8(0x24, 8, 16) } },
	{ 0x18074, { F8(0xdc, 4, 0), F8(0x48, 4, 4), F8(0xb7, 8, 8), F8(0xdd, 1, 16) } },
	{ 0x18078, { F8(0x72, 1, 0), F8(0x7f, 1, 4), F8(0x8b, 1, 8), F8(0x97, 1, 12), F8(0xa3, 1, 16), F8(0xa8, 1, 20), F8(0xad, 1, 24), F8(0xb2, 1, 28) } },
	{ 0x1807c, { F16(0x34, 11, 0), F16(0x36, 11, 16) } },
	{ 0x18080, { F16(0x38, 11, 0), F16(0x3a, 11, 16) } },
	{ 0x18084, { F16(0x3c, 11, 0) } },
	{ 0x18088, { F16(0x3e, 11, 0), F16(0x40, 11, 16) } },
	{ 0x1808c, { F16(0x42, 11, 0), F16(0x44, 11, 16) } },
	{ 0x18090, { F16(0x46, 11, 0) } },
	{ 0x18094, { F16(0x4a, 9, 0), F16(0x4c, 11, 16) } },
	{ 0x18098, { F16(0x4e, 11, 0), F16(0x50, 11, 16) } },
	{ 0x1809c, { F16(0x52, 11, 0), F16(0x54, 11, 16) } },
	{ 0x180a0, { F16(0x56, 11, 0), F16(0x58, 11, 16) } },
	{ 0x18124, { F16(0x5a, 11, 0), F16(0x5c, 11, 16) } },	/* first store; the last two rows store 9 bits */
	{ 0x180a4, { F16(0x5e, 9, 0), F16(0x60, 11, 16) } },
	{ 0x180a8, { F16(0x62, 11, 0), F16(0x64, 11, 16) } },
	{ 0x180ac, { F16(0x66, 11, 0), F16(0x68, 11, 16) } },
	{ 0x180b0, { F16(0x6a, 11, 0), F16(0x6c, 11, 16) } },
	{ 0x18128, { F16(0x6e, 11, 0), F16(0x70, 11, 16) } },
	{ 0x180b4, { F16(0x73, 16, 0), F16(0x76, 12, 16) } },
	{ 0x180b8, { F16(0x79, 16, 0), F16(0x7c, 12, 16) } },
	{ 0x180bc, { F16(0x80, 16, 0), F16(0x82, 12, 16) } },
	{ 0x180c0, { F16(0x85, 16, 0), F16(0x88, 12, 16) } },
	{ 0x180c4, { F16(0x8c, 16, 0), F16(0x8e, 12, 16) } },
	{ 0x180c8, { F16(0x91, 16, 0), F16(0x94, 12, 16) } },
	{ 0x180cc, { F16(0x98, 16, 0), F16(0x9a, 12, 16) } },
	{ 0x180d0, { F16(0x9d, 16, 0), F16(0xa0, 12, 16) } },
	{ 0x180d4, { F8(0x78, 8, 0), F8(0x7e, 8, 8), F8(0x84, 8, 16), F8(0x8a, 8, 24) } },
	{ 0x180d8, { F8(0x90, 8, 0), F8(0x96, 8, 8), F8(0x9c, 8, 16), F8(0xa2, 8, 24) } },
	{ 0x180dc, { F32(0xa4, 32, 0) } },
	{ 0x180e0, { F32(0xa9, 32, 0) } },
	{ 0x180e4, { F32(0xae, 32, 0) } },
	{ 0x180e8, { F32(0xb3, 32, 0) } },
	{ 0x180ec, { F8(0xb8, 4, 0), F8(0xb9, 4, 4), F8(0xba, 4, 8), F8(0xbb, 4, 12), F8(0xbc, 1, 16), F8(0xc4, 1, 20), F8(0xcc, 1, 24), F8(0xd4, 1, 28) } },
	{ 0x180f0, { F8(0xbd, 8, 0), F8(0xbe, 8, 8), F8(0xc5, 8, 16), F8(0xc6, 8, 24) } },
	{ 0x180f4, { F8(0xcd, 8, 0), F8(0xce, 8, 8), F8(0xd5, 8, 16), F8(0xd6, 8, 24) } },
	{ 0x180f8, { F16(0xc0, 13, 0), F16(0xc2, 13, 16) } },
	{ 0x180fc, { F16(0xc8, 13, 0), F16(0xca, 13, 16) } },
	{ 0x18100, { F16(0xd0, 13, 0), F16(0xd2, 13, 16) } },
	{ 0x18104, { F16(0xd8, 13, 0), F16(0xda, 13, 16) } },
	{ 0x18124, { F16(0x5a, 11, 0), F16(0x5c, 9, 16) } },
	{ 0x18128, { F16(0x6e, 11, 0), F16(0x70, 9, 16) } },
};

#undef F8
#undef F16
#undef F32

#define T33_AF_TRIG_REG		0x18010U

static inline u32 t33_af_pack(const u8 *a, const struct t33_af_reg *r)
{
	u32 val = 0, v;
	unsigned int k, i;

	for (k = 0; k < ARRAY_SIZE(r->f) && r->f[k].bytes; k++) {
		const struct t33_af_fld *f = &r->f[k];

		for (v = 0, i = 0; i < f->bytes; i++)
			v |= (u32)a[f->off + i] << (8 * i);
		if (f->bits < 32)
			v &= (1U << f->bits) - 1;
		val |= v << f->shift;
	}
	return val;
}

static inline void t33_af_regs(const u8 *a, u32 *l)
{
	unsigned int k;

	for (k = 0; k < ARRAY_SIZE(t33_af_prog); k++)
		T33_AF_W(l, t33_af_prog[k].reg, t33_af_pack(a, &t33_af_prog[k]));
	T33_AF_W(l, T33_AF_TRIG_REG, 1);
}

/*
 * Block init into list l: s a writable copy of section 24 (the window sizes
 * and clamped pass bands are written into it), w / h the sensor size, dma the
 * physical address of the statistics buffer (T33_AF_DMA_BYTES, 8-byte
 * aligned, four parts of 0x1800 bytes: tisp_af_malloc_cfg).  Returns the list
 * length, -1 when not built.
 */
static inline int t33_af_init(u8 *s, u32 w, u32 h, u32 dma, u32 *l, u32 cap)
{
	static u8 a[T33_AF_PAR_BYTES];
	unsigned int k;
	int len;

	if (!t33_af_par_ok(s, w, h))
		return -1;
	len = t33_rcfg_tmpl_init(l, cap, t33_af_tmpl, ARRAY_SIZE(t33_af_tmpl));
	if (len <= 0)
		return len;
	for (k = 0; k < 4; k++)
		T33_AF_W(l, 0x18108 + 4 * k, dma + k * (T33_AF_DMA_BYTES / 4));
	T33_AF_W(l, 0x18118, 0x100df);
	memset(a, 0, sizeof(a));
	t33_af_par(s, w, h, a);
	t33_af_regs(a, l);
	return len;
}

/*
 * tisp_af_api_set_attr / _get_attr (vendor 0x36288 / 0x361b4; oracle block afattr) on the section copy s (the vendor's
 * af_info + 0x4e8 block): the 24 B attribute a { u32 .., u32 .., u8 @8, u8 shift @9, u16 @10, u16 @12,
 * u16 @14 (low byte stored), u16 @16, u8 @18 .. @21, u16 @22 }.  set patches the section words, the
 * caller then runs t33_af_init (tisp_af_par_init + tisp_af_t33_all_reg_write) again; get answers the
 * section words (0x44 / 0x40 shifted by the attribute's @9) and the attribute's own bytes 8, 9.
 */
#define T33_AF_ATTR_BYTES	24U
#define T33_AF_ATTR_SHIFT	9U	/* attribute byte: shift of the two result words */
#define T33_AF_S_RES1		0x40U	/* section words the attribute answers at +4 / +0 */
#define T33_AF_S_RES0		0x44U
#define T33_AF_S_ATTR14		0x213U	/* section byte behind the attribute's u16 at +14 */

/* attribute fields kept in u16 section fields: attribute offset, its bytes (1: the section's high byte is 0) */
static const struct t33_af_attr_field {
	u8 attr;
	u8 bytes;
	u16 sec;
} t33_af_attr_map[] = {
	{ 10, 2, 0x1e4 }, { 12, 2, 0x1e6 }, { 16, 2, 0x1e0 }, { 18, 1, T33_AF_S_X0 }, { 19, 1, T33_AF_S_Y0 },
	{ 20, 1, T33_AF_S_NX }, { 21, 1, T33_AF_S_NY }, { 22, 2, 0x1e2 },
};

static inline void t33_af_attr_patch(u8 *s, const u8 *a)
{
	unsigned int k;

	for (k = 0; k < ARRAY_SIZE(t33_af_attr_map); k++) {
		const struct t33_af_attr_field *f = &t33_af_attr_map[k];

		s[f->sec] = a[f->attr];
		s[f->sec + 1] = f->bytes == 2 ? a[f->attr + 1] : 0;
	}
	s[T33_AF_S_ATTR14] = a[14];
}

static inline u32 t33_af_le32(const u8 *p)
{
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
	struct t33_af_w { u32 v; } __attribute__((packed, may_alias));

	return ((const struct t33_af_w *)(p))->v;	/* one load in line (openimp #1322) */
#else
	return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
#endif
}

static inline void t33_af_attr_read(const u8 *s, const u8 *par, u8 *o)
{
	u32 shift = par[T33_AF_ATTR_SHIFT] & 0x1f, res;
	unsigned int k;

	res = t33_af_le32(s + T33_AF_S_RES0) >> shift;
	for (k = 0; k < 4; k++)
		o[k] = (u8)(res >> (8 * k));
	res = t33_af_le32(s + T33_AF_S_RES1) >> shift;
	for (k = 0; k < 4; k++)
		o[4 + k] = (u8)(res >> (8 * k));
	o[8] = par[8];
	o[T33_AF_ATTR_SHIFT] = par[T33_AF_ATTR_SHIFT];
	for (k = 0; k < ARRAY_SIZE(t33_af_attr_map); k++) {
		const struct t33_af_attr_field *f = &t33_af_attr_map[k];

		o[f->attr] = s[f->sec];
		if (f->bytes == 2)
			o[f->attr + 1] = s[f->sec + 1];
	}
	o[14] = s[T33_AF_S_ATTR14];
	o[15] = 0;
}

#endif /* TX_ISP_T33_AF_H */
