/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) lens shading (LSC), module list 6, IQ bin section 7 (0x98
 * bytes) and its payload (sec[0x94] tables of 0x3602 bytes: u16 colour
 * temperature, three planes of 0x900 u16): tisp_lsc_init with
 * tisp_lsc_lut_valid_check (mesh from the sensor size and the cell size
 * sec[0x58] x sec[0x59]), tisp_lsc_interp_by_tgain (strength),
 * tisp_lsc_interp_by_ct (tisp_look_up_ct_list, blend of two tables,
 * tisp_lsc_lut_update_by_strength, tisp_lsc_lut_update_by_distance, the
 * 9-byte packing of two cells into the DMA table), func_lsc_para_update
 * (tisp_lsc_bin2user) and the tisp_lsc_write_reg(0) slot stores.
 *
 * The mesh table is not in the list: the block reads it by DMA from the
 * address in 0x5078 (slot 16; the vendor's kmalloc'ed table, rows padded
 * to 8 bytes, stride 0x5074).  0x507c (slot 17) is never stored by the
 * vendor: its list buffer is one word short (count 0x12 for 0x13 words),
 * the engine reads slab slack there (0x400 in the QEMU trace); ours is 0.
 * QEMU trace of the vendor module (openimp #388): list 6 word-equal but
 * for these two words.  Binary oracle of the whole init against the vendor
 * tisp_lsc_init and its callees: tests/t33_binoracle/lscinit.conf.
 */
#ifndef TX_ISP_T33_LSC_H
#define TX_ISP_T33_LSC_H

#include "tx_isp_t33_blk.h"

#define T33_MOD_LSC		6
#define T33_SEC_LSC		7
#define T33_LSC_SEC_BYTES	0x98U
#define T33_LSC_TABLE_BYTES	0x3602U
#define T33_LSC_TABLE_CT_BYTES	2U		/* a table starts with its u16 colour temperature */
#define T33_LSC_PLANE		0x900U		/* u16 per plane */
#define T33_LSC_PLANE_BYTES	(2 * T33_LSC_PLANE)
#define T33_LSC_MAX_TABLES	8U
#define T33_LSC_LUT_BYTES	0x6000U		/* the vendor's DMA table */
#define T33_LSC_PACK_BYTES	9U		/* two cells of three 12-bit planes */
#define T33_LSC_WORDS		0x31U
#define T33_LSC_CELL_FALLBACK	80		/* cell size the vendor takes when the section's gives too many columns */
#define T33_LSC_STR_FULL	0xffU		/* strength byte: 1.0 */

/* section 7 (bytes unless noted); the fields without a name of their own are called after their register */
#define T33_LSC_SEC_MODE	0x04	/* u32: where the strengths come from, T33_LSC_MODE_* */
#define T33_LSC_SEC_AUX5064	0x08	/* u32: 0x5064, 23 bits */
#define T33_LSC_SEC_CT_STEP	0x0c	/* s32: CT change between two tables below which the mesh stays */
#define T33_LSC_SEC_VEC0	0x10	/* u32: 0x5054 high half */
#define T33_LSC_SEC_VEC1	0x14	/* u32: 0x5054 low half; 0x5058 = VEC0^2 + VEC1^2 */
#define T33_LSC_SEC_DIST_KNOT	0x18	/* u16[8]: distance knots, rising; 4096 = the corner of the image */
#define T33_LSC_SEC_CT_HYST	0x28	/* u16 hysteresis of every CT table */
#define T33_LSC_SEC_STR_GAIN	0x48	/* gain strength over the sensor gain (mode 2) */
#define T33_LSC_SEC_RNG1_EN	0x54	/* 0x5070: bit 31, bounds, slope */
#define T33_LSC_SEC_RNG1_LO	0x55
#define T33_LSC_SEC_RNG1_HI	0x56
#define T33_LSC_SEC_DIST_OFF	0x57	/* not 0: no distance gain */
#define T33_LSC_SEC_CELL_H	0x58	/* u8 mesh cell height */
#define T33_LSC_SEC_CELL_W	0x59	/* u8 mesh cell width */
#define T33_LSC_SEC_AUX5060	0x5a	/* 0x5060 bit 16 */
#define T33_LSC_SEC_SHIFT	0x5b	/* mesh shift: a plane value of 0x800 >> shift is gain 1.0 */
#define T33_LSC_SEC_AUX4	0x5c	/* 0x5044 bits 4..5 */
#define T33_LSC_SEC_AUX8	0x5d	/* 0x5044 bits 8..9 */
#define T33_LSC_SEC_DIST_GAIN	0x6d	/* u8[3][8]: gain of the planes D, E, F at every knot, 256 = 1.0 */
#define T33_LSC_DIST_KNOTS	8
#define T33_LSC_SEC_STR_CT	0x85	/* CT strength over the sensor gain (mode 0) */
#define T33_LSC_SEC_STR_FIXED	0x90	/* the fixed strength (modes 1, 3) */
#define T33_LSC_SEC_RNG0_EN	0x91	/* 0x5048: bit 31, bounds, slope */
#define T33_LSC_SEC_RNG0_LO	0x92
#define T33_LSC_SEC_RNG0_HI	0x93
#define T33_LSC_SEC_TABLES	0x94	/* number of CT tables */

/* sec[T33_LSC_SEC_MODE]; any other value: the gain strength fixed */
#define T33_LSC_MODE_CT_BY_GAIN		0U	/* CT strength from the gain, gain strength 1.0 */
#define T33_LSC_MODE_CT_FIXED		1U
#define T33_LSC_MODE_GAIN_BY_GAIN	2U	/* gain strength from the gain, CT strength 1.0 */

/*
 * The block's words (the vendor's lsc_para words 7..48): B what tisp_lsc_bin2user takes from the section,
 * R what func_lsc_para_update derives and tisp_lsc_write_reg stores.
 */
enum {
	T33_LSC_B_STR0 = 7, T33_LSC_B_STR1,			/* the CT strength, twice */
	T33_LSC_B_RNG0_EN, T33_LSC_B_RNG1_EN,
	T33_LSC_B_RNG0_LO, T33_LSC_B_RNG0_HI, T33_LSC_B_RNG1_LO, T33_LSC_B_RNG1_HI,
	T33_LSC_B_AUX5060, T33_LSC_B_AUX5064,
	T33_LSC_B_CELL_W, T33_LSC_B_CELL_H, T33_LSC_B_SHIFT, T33_LSC_B_AUX4, T33_LSC_B_AUX8,
	T33_LSC_B_VEC0, T33_LSC_B_VEC1,
	T33_LSC_R_STR0, T33_LSC_R_STR1,				/* 24 */
	T33_LSC_R_RNG0_EN, T33_LSC_R_RNG1_EN,
	T33_LSC_R_RNG0_LO, T33_LSC_R_RNG0_HI, T33_LSC_R_RNG1_LO, T33_LSC_R_RNG1_HI,
	T33_LSC_R_RNG0_SLOPE, T33_LSC_R_RNG1_SLOPE,		/* 32 */
	T33_LSC_R_AUX5060, T33_LSC_R_AUX5064,
	T33_LSC_R_REM_W, T33_LSC_R_REM_H, T33_LSC_R_CELL_W, T33_LSC_R_CELL_H, T33_LSC_R_COLS, T33_LSC_R_ROWS,
	T33_LSC_R_SHIFT, T33_LSC_R_AUX4, T33_LSC_R_AUX8,		/* 42 */
	T33_LSC_R_VEC_SQ, T33_LSC_R_VEC0, T33_LSC_R_VEC1,
	T33_LSC_R_STRIDE,					/* 48 */
};

/* list 6 slots of t33_lsc_tmpl and their registers */
enum {
	T33_LSC_L_ENABLE = 1,	/* 0x5010 */
	T33_LSC_L_MESH = 3,	/* 0x5040: cell size and remainders */
	T33_LSC_L_SHIFT,	/* 0x5044 */
	T33_LSC_L_RNG0,		/* 0x5048 */
	T33_LSC_L_START,	/* 0x504c */
	T33_LSC_L_STRENGTH,	/* 0x5050 */
	T33_LSC_L_VEC,		/* 0x5054 */
	T33_LSC_L_VEC_SQ,	/* 0x5058 */
	T33_LSC_L_AUX5060 = 11,	/* 0x5060 */
	T33_LSC_L_AUX5064,	/* 0x5064 */
	T33_LSC_L_RNG1 = 14,	/* 0x5070 */
	T33_LSC_L_STRIDE,	/* 0x5074: bytes a mesh table row */
	T33_LSC_L_TABLE,	/* 0x5078: physical address of the mesh table */
};

static const struct t33_tcmd t33_lsc_tmpl[] = {
	{ 0x05010, 1, 0 }, { 0x05040, 10, 0 }, { 0x05070, 4, 0 },
};

/* mesh state (the vendor's 0x34-byte lsc info) and the six planes */
struct t33_lsc {
	u32 cells, stride;
	u8 rem_h, rem_w, rows, cols, str_ct, str, str_last, shift, valid;
	u16 ct[8];
	u16 pl[6][T33_LSC_PLANE];	/* A B C: CT blend, D E F: after strength / distance */
};

/* tisp_lsc_lut_valid_check (h, w: sensor height, width; mh, mw: cell size) */
static inline void t33_lsc_mesh(struct t33_lsc *m, int h, int w, int mh, int mw)
{
	int a = (h >> 1) + (mh >> 1), b = (w >> 1) + (mw >> 1), r;

	r = a % mh;
	m->rem_h = r > 0 ? (u8)(mh - r) : 0;
	r = b % mw;
	m->rem_w = r > 0 ? (u8)(mw - r) : 0;
	m->cols = (u8)(((m->rem_w != 0) + b / mw) * 2);
	m->rows = (u8)(((m->rem_h != 0) + a / mh) * 2);
	m->cells = (u32)m->rows * m->cols;
	m->valid = m->cols < 0x5d;
	m->stride = (((u32)m->cols * 0x24 + 0x3f) & ~0x3fU) >> 3;
	if (!m->cols)
		m->cols = 1;
	if (m->cells > 0x900) {
		m->cells = 0x900;
		m->rows = (u8)(0x900 / m->cols);
	}
}

/* tisp_look_up_ct_list */
static inline u32 t33_lsc_ct_part(u32 ct, u32 n, const u16 *c, const u8 *hy)
{
#define HY(i)	t32_tp_le16(hy + 2 * (i))
	u32 i;

	if (!(c[0] + HY(0) < ct))
		return 0;
	if ((int)(c[n - 1] - HY(n - 1)) <= (int)ct)
		return (n - 1) * 2;
	for (i = 0; i + 1 < n; i++) {
		if ((int)(c[i] - HY(i)) <= (int)ct && ct <= c[i] + HY(i))
			return i * 2;
		if (c[i] + HY(i) <= ct && (int)ct <= (int)(c[i + 1] - HY(i + 1)))
			return i * 2 + 1;
	}
	return 0;
#undef HY
}

/*
 * Integer square root of 4 x, halved and rounded (tisp_sqrt_round -> tisp_sqrt).  The vendor's tisp_sqrt starts
 * its bit at 1 << 30 (not 1 << 62), so it is exact only for 4 x < 2^32 and saturates near 0xffff above; kept
 * (binary oracle tests/t33_binoracle leaf, openimp #99; the LSC callers stay below 2^30).
 */
static inline u32 t33_sqrt_round(unsigned long long x)
{
	unsigned long long r = 0, bit = 1ULL << 30;

	x <<= 2;
	while (bit > x)
		bit >>= 2;
	while (bit) {
		if (x >= r + bit) {
			x -= r + bit;
			r = (r >> 1) + bit;
		} else {
			r >>= 1;
		}
		bit >>= 2;
	}
	return (u32)((r >> 1) + (r & 1));
}

/* tisp_lsc_lut_update_by_strength: A B C -> D E F */
static inline void t33_lsc_strength(struct t33_lsc *m)
{
	int s = (m->str == 0xff) + m->str;
	u32 i, a, b, c, lo, k, q;

	if (s == 0x100) {
		for (i = 0; i < m->cells; i++) {
			m->pl[3][i] = m->pl[0][i];
			m->pl[4][i] = m->pl[1][i];
			m->pl[5][i] = m->pl[2][i];
		}
		return;
	}
	for (i = 0; i < m->cells; i++) {
		a = m->pl[0][i];
		b = m->pl[1][i];
		c = m->pl[2][i];
		lo = a < b ? a : b;
		if (c <= lo)
			lo = c;
		if (lo < (0x800U >> (m->shift & 0x1f)))
			break;	/* the vendor stops here */
		k = (u32)s * lo + ((u32)(0x100 - s) << ((0xb - m->shift) & 0x1f));
		q = a * k / lo;
		m->pl[3][i] = (u16)((q >> 8) + ((q & 0xff) >> 7));
		q = b * k / lo;
		m->pl[4][i] = (u16)((q >> 8) + ((q & 0xff) >> 7));
		q = c * k / lo;
		m->pl[5][i] = (u16)((q >> 8) + ((q & 0xff) >> 7));
	}
}

/* distance knot i of the section */
static inline u32 t33_lsc_knot(const u8 *sec, int i)
{
	return t32_tp_le16(sec + T33_LSC_SEC_DIST_KNOT + 2 * i);
}

/*
 * tisp_lsc_lut_update_by_distance on D E F (in place): the gain of every plane over the distance from the
 * image centre (linear between the knots), worked out for one quadrant and applied to the four mirrored
 * cells.  Nothing is done when the knots do not rise.
 */
static inline void t33_lsc_distance(struct t33_lsc *m, const u8 *sec)
{
	int half_rows = m->rows / 2, half_cols = m->cols / 2;
	int cell_h = sec[T33_LSC_SEC_CELL_H], cell_w = sec[T33_LSC_SEC_CELL_W];
	int base = 0x800 >> (m->shift & 0x1f), x, y, k, down, right, cy, cx;
	const u8 *gain = sec + T33_LSC_SEC_DIST_GAIN;
	u32 corner, d, g[3], q, j;
	u16 *p;

	corner = t33_sqrt_round((unsigned long long)(long long)(half_rows * cell_h * half_rows * cell_h +
								half_cols * cell_w * half_cols * cell_w));
	for (k = 0; k + 1 < T33_LSC_DIST_KNOTS; k++)
		if (t33_lsc_knot(sec, k + 1) <= t33_lsc_knot(sec, k))
			return;
	if (!corner)
		return;
	for (y = 0, cy = cell_h >> 1; y < half_rows; y++, cy += cell_h) {
		k = 0;
		for (x = 0, cx = cell_w >> 1; x < half_cols; x++, cx += cell_w) {
			d = (t33_sqrt_round((unsigned long long)(u32)(cx * cx + cy * cy)) << 12) / corner;
			for (; k != T33_LSC_DIST_KNOTS; k++)
				if (d < t33_lsc_knot(sec, k))
					break;
			for (j = 0; j < 3; j++) {
				const u8 *t = gain + T33_LSC_DIST_KNOTS * j;

				if (k == T33_LSC_DIST_KNOTS) {
					g[j] = t[T33_LSC_DIST_KNOTS - 1];
				} else if (!k) {
					g[j] = t[0];
				} else {
					int span = (int)(t33_lsc_knot(sec, k) - t33_lsc_knot(sec, k - 1));
					int in = (int)(d - t33_lsc_knot(sec, k - 1));

					g[j] = (u32)(((int)t[k - 1] * (span - in) + (int)t[k] * in) / span);
				}
				g[j] += (g[j] >> 7) & 1;
			}
			for (down = 0; down < 2; down++)
				for (right = 0; right < 2; right++) {
					int r = down ? half_rows + y : half_rows - y - 1;
					int c = right ? half_cols + x : half_cols - x - 1;
					unsigned int idx = (unsigned int)(c + r * m->cols);

					for (j = 0; j < 3; j++) {
						p = &m->pl[3 + j][idx];
						q = ((u32)*p - (u32)base) * g[j];
						*p = (u16)(base + (q >> 8) + ((q & 0xff) >> 7));
					}
				}
		}
	}
}

/*
 * The CT blend of tisp_lsc_interp_by_ct into the planes A B C: an even zone is table zone / 2, an odd one
 * lies between that table and the next (factor 4096 = the next table).  A zone of width 0 (the vendor
 * divides by it) blends with factor 0.
 */
static inline void t33_lsc_blend(struct t33_lsc *m, const u8 *sec, const u8 *tab, u32 ct)
{
	const u8 *hyst = sec + T33_LSC_SEC_CT_HYST, *a, *b;
	u32 zone = t33_lsc_ct_part(ct, sec[T33_LSC_SEC_TABLES], m->ct, hyst), t = zone / 2, i, f = 0, lo, hi;
	unsigned int k;

	a = tab + t * T33_LSC_TABLE_BYTES + T33_LSC_TABLE_CT_BYTES;
	if (!(zone & 1)) {
		for (k = 0; k < 3; k++)
			for (i = 0; i < m->cells; i++)
				m->pl[k][i] = (u16)t32_tp_le16(a + T33_LSC_PLANE_BYTES * k + 2 * i);
		return;
	}
	lo = m->ct[t] + t32_tp_le16(hyst + 2 * t);
	hi = m->ct[t + 1] - t32_tp_le16(hyst + 2 * t + 2);
	if (ct >= lo && (int)ct <= (int)hi && hi != lo)
		f = (u32)(((int)(ct - lo) * 0x1000 + (int)(hi - lo) / 2) / (int)(hi - lo)) & 0xffff;
	b = a + T33_LSC_TABLE_BYTES;
	for (k = 0; k < 3; k++)
		for (i = 0; i < m->cells; i++) {
			u32 x = t32_tp_le16(a + T33_LSC_PLANE_BYTES * k + 2 * i);
			u32 y = t32_tp_le16(b + T33_LSC_PLANE_BYTES * k + 2 * i);

			m->pl[k][i] = (u16)((((y - x) * f) >> 12) + x);
		}
}

/* the cells i and i + 1 of the planes D E F, 12 bits each, as T33_LSC_PACK_BYTES bytes of the mesh table */
static inline void t33_lsc_pack2(u8 *p, const struct t33_lsc *m, unsigned int i)
{
	const u16 *d = m->pl[3], *e = m->pl[4], *g = m->pl[5];

	p[0] = (u8)d[i];
	p[1] = (u8)((d[i] >> 8 & 0xf) | e[i] << 4);
	p[2] = (u8)(e[i] >> 4);
	p[3] = (u8)g[i];
	p[4] = (u8)((g[i] >> 8 & 0xf) | d[i + 1] << 4);
	p[5] = (u8)(d[i + 1] >> 4);
	p[6] = (u8)e[i + 1];
	p[7] = (u8)((e[i + 1] >> 8 & 0xf) | g[i + 1] << 4);
	p[8] = (u8)(g[i + 1] >> 4);
}

/*
 * tisp_lsc_interp_by_ct (init: force) and the packing into the DMA table
 * lut (T33_LSC_LUT_BYTES; cells 2 per 9 bytes, rows padded to 8 bytes).
 * The mesh limits keep the table inside lut; the bound is ours (the vendor does not check).
 */
static inline void t33_lsc_ct(struct t33_lsc *m, const u8 *sec, const u8 *tab, u32 ct, u8 *lut)
{
	u32 off = 0, r, c;

	ct &= 0xffff;
	t33_lsc_blend(m, sec, tab, ct);
	t33_lsc_strength(m);
	m->str_last = m->str;
	if (!sec[T33_LSC_SEC_DIST_OFF])
		t33_lsc_distance(m, sec);
	for (r = 0; r < m->rows; r++) {
		for (c = 0; c < m->cols; c += 2) {
			if (off + T33_LSC_PACK_BYTES > T33_LSC_LUT_BYTES)
				return;
			t33_lsc_pack2(lut + off, m, c + m->cols * r);
			off += T33_LSC_PACK_BYTES;
		}
		while ((off & 7) && off < T33_LSC_LUT_BYTES)
			lut[off++] = 0;
	}
}

/* tisp_lsc_bin2user: block word <- section field of 1 byte or an LE u32 */
static const struct t33_lsc_field {
	u8 word, off, bytes;
} t33_lsc_bin_map[] = {
	{ T33_LSC_B_RNG0_EN, T33_LSC_SEC_RNG0_EN, 1 }, { T33_LSC_B_RNG1_EN, T33_LSC_SEC_RNG1_EN, 1 },
	{ T33_LSC_B_AUX5060, T33_LSC_SEC_AUX5060, 1 }, { T33_LSC_B_AUX5064, T33_LSC_SEC_AUX5064, 4 },
	{ T33_LSC_B_CELL_W, T33_LSC_SEC_CELL_W, 1 }, { T33_LSC_B_CELL_H, T33_LSC_SEC_CELL_H, 1 },
	{ T33_LSC_B_SHIFT, T33_LSC_SEC_SHIFT, 1 }, { T33_LSC_B_AUX4, T33_LSC_SEC_AUX4, 1 },
	{ T33_LSC_B_AUX8, T33_LSC_SEC_AUX8, 1 }, { T33_LSC_B_VEC0, T33_LSC_SEC_VEC0, 4 },
	{ T33_LSC_B_VEC1, T33_LSC_SEC_VEC1, 4 }, { T33_LSC_B_RNG0_LO, T33_LSC_SEC_RNG0_LO, 1 },
	{ T33_LSC_B_RNG0_HI, T33_LSC_SEC_RNG0_HI, 1 }, { T33_LSC_B_RNG1_LO, T33_LSC_SEC_RNG1_LO, 1 },
	{ T33_LSC_B_RNG1_HI, T33_LSC_SEC_RNG1_HI, 1 },
};

/* func_lsc_para_update: register word <- bin2user word */
static const u8 t33_lsc_reg_map[][2] = {
	{ T33_LSC_R_STR0, T33_LSC_B_STR0 }, { T33_LSC_R_STR1, T33_LSC_B_STR1 },
	{ T33_LSC_R_RNG0_EN, T33_LSC_B_RNG0_EN }, { T33_LSC_R_RNG1_EN, T33_LSC_B_RNG1_EN },
	{ T33_LSC_R_RNG0_LO, T33_LSC_B_RNG0_LO }, { T33_LSC_R_RNG0_HI, T33_LSC_B_RNG0_HI },
	{ T33_LSC_R_RNG1_LO, T33_LSC_B_RNG1_LO }, { T33_LSC_R_RNG1_HI, T33_LSC_B_RNG1_HI },
	{ T33_LSC_R_AUX5060, T33_LSC_B_AUX5060 }, { T33_LSC_R_AUX5064, T33_LSC_B_AUX5064 },
	{ T33_LSC_R_CELL_W, T33_LSC_B_CELL_W }, { T33_LSC_R_CELL_H, T33_LSC_B_CELL_H },
	{ T33_LSC_R_SHIFT, T33_LSC_B_SHIFT }, { T33_LSC_R_AUX4, T33_LSC_B_AUX4 }, { T33_LSC_R_AUX8, T33_LSC_B_AUX8 },
	{ T33_LSC_R_VEC0, T33_LSC_B_VEC0 }, { T33_LSC_R_VEC1, T33_LSC_B_VEC1 },
};

/* the slope of a range for its register: 1024 / width, 0x3ff for a width below 2 */
static inline u32 t33_lsc_slope(u32 lo, u32 hi)
{
	return (int)lo + 1 < (int)hi ? 0x400 / (hi - lo) : 0x3ff;
}

/* tisp_lsc_bin2user + func_lsc_para_update into v (the vendor's 0x31 words) */
static inline void t33_lsc_para(u32 *v, const u8 *sec, const struct t33_lsc *m)
{
	unsigned int k;

	for (k = 0; k < ARRAY_SIZE(t33_lsc_bin_map); k++) {
		const struct t33_lsc_field *f = &t33_lsc_bin_map[k];

		v[f->word] = f->bytes == 4 ? t33_le32(sec + f->off) : sec[f->off];
	}
	v[T33_LSC_B_STR0] = v[T33_LSC_B_STR1] = m->str_ct;
	for (k = 0; k < ARRAY_SIZE(t33_lsc_reg_map); k++)
		v[t33_lsc_reg_map[k][0]] = v[t33_lsc_reg_map[k][1]];
	v[T33_LSC_R_REM_H] = m->rem_h;
	v[T33_LSC_R_REM_W] = m->rem_w;
	v[T33_LSC_R_ROWS] = m->rows;
	v[T33_LSC_R_COLS] = m->cols;
	v[T33_LSC_R_STRIDE] = m->stride;
	v[T33_LSC_R_RNG0_SLOPE] = t33_lsc_slope(v[T33_LSC_B_RNG0_LO], v[T33_LSC_B_RNG0_HI]);
	v[T33_LSC_R_RNG1_SLOPE] = t33_lsc_slope(v[T33_LSC_B_RNG1_LO], v[T33_LSC_B_RNG1_HI]);
	v[T33_LSC_R_VEC_SQ] = v[T33_LSC_B_VEC1] * v[T33_LSC_B_VEC1] + v[T33_LSC_B_VEC0] * v[T33_LSC_B_VEC0];
}

/* a range register: bounds, slope (10 bits) and the enable in bit 31 */
static inline u32 t33_lsc_range_word(u32 en, u32 lo, u32 hi, u32 slope)
{
	return (lo & 0xff) | en << 31 | (hi & 0xff) << 8 | (slope & 0x3ff) << 16;
}

/* tisp_lsc_write_reg(0) + the two init stores: list slots of t33_lsc_tmpl */
static inline void t33_lsc_store(const u32 *v, u32 *l, u32 lut_phys)
{
	T33_SW(l, T33_LSC_L_RNG0, t33_lsc_range_word(v[T33_LSC_R_RNG0_EN], v[T33_LSC_R_RNG0_LO], v[T33_LSC_R_RNG0_HI],
						     v[T33_LSC_R_RNG0_SLOPE]));
	T33_SW(l, T33_LSC_L_STRENGTH, (v[T33_LSC_R_STR1] & 0xff) << 16 | (v[T33_LSC_R_STR0] & 0xff));
	T33_SW(l, T33_LSC_L_RNG1, t33_lsc_range_word(v[T33_LSC_R_RNG1_EN], v[T33_LSC_R_RNG1_LO], v[T33_LSC_R_RNG1_HI],
						     v[T33_LSC_R_RNG1_SLOPE]));
	T33_SW(l, T33_LSC_L_SHIFT, (v[T33_LSC_R_AUX4] & 3) << 4 | (v[T33_LSC_R_AUX8] & 3) << 8 | (v[T33_LSC_R_SHIFT] & 3));
	T33_SW(l, T33_LSC_L_MESH, (v[T33_LSC_R_REM_W] & 0x7f) << 8 | (v[T33_LSC_R_CELL_H] & 0x7f) << 16 |
				  (v[T33_LSC_R_CELL_W] & 0x7f) | (v[T33_LSC_R_REM_H] & 0x7f) << 24);
	T33_SW(l, T33_LSC_L_VEC, (v[T33_LSC_R_VEC1] & 0xffff) | v[T33_LSC_R_VEC0] << 16);
	T33_SW(l, T33_LSC_L_VEC_SQ, v[T33_LSC_R_VEC_SQ] & 0x7fffff);
	T33_SW(l, T33_LSC_L_AUX5060, (v[T33_LSC_R_AUX5060] & 1) << 16);
	T33_SW(l, T33_LSC_L_AUX5064, v[T33_LSC_R_AUX5064] & 0x7fffff);
	T33_SW(l, T33_LSC_L_STRIDE, v[T33_LSC_R_STRIDE] & 0x1ff);
	T33_SW(l, T33_LSC_L_TABLE, lut_phys);
	/* tisp_lsc_init: 0x504c = 1, 0x5010 = 1 */
	T33_SW(l, T33_LSC_L_START, 1);
	T33_SW(l, T33_LSC_L_ENABLE, 1);
}

/* tisp_lsc_interp_by_tgain: the CT strength and the gain strength the section's mode asks for */
static inline void t33_lsc_tgain(struct t33_lsc *m, const u8 *sec, u32 gain)
{
	u32 mode = t33_le32(sec + T33_LSC_SEC_MODE);

	m->str_ct = T33_LSC_STR_FULL;
	m->str = T33_LSC_STR_FULL;
	if (mode == T33_LSC_MODE_CT_BY_GAIN)
		m->str_ct = t32_tp_intp_u8(gain >> 16, gain & 0xffff, sec + T33_LSC_SEC_STR_CT);
	else if (mode == T33_LSC_MODE_CT_FIXED)
		m->str_ct = sec[T33_LSC_SEC_STR_FIXED];
	else if (mode == T33_LSC_MODE_GAIN_BY_GAIN)
		m->str = t32_tp_intp_u8(gain >> 16, gain & 0xffff, sec + T33_LSC_SEC_STR_GAIN);
	else
		m->str = sec[T33_LSC_SEC_STR_FIXED];
}

/*
 * Block init into list l (capacity cap words): sec section 7, tab its
 * payload (tabbytes), h / w the sensor size, gain 16.16, ct in K; m the
 * mesh state, lut the DMA table (T33_LSC_LUT_BYTES) at lut_phys.  Returns
 * the list length, -1 when the payload does not fit or a cell size is 0
 * (the vendor checks neither).  A cell size that gives too many mesh columns
 * falls back to 80 x 80 like the vendor's (it edits its section; here a copy).
 */
static inline int t33_lsc_init(const u8 *sec, const u8 *tab, u32 tabbytes, u32 h, u32 w, u32 gain, u32 ct,
			       u32 *v, struct t33_lsc *m, u8 *lut, u32 lut_phys, u32 *l, u32 cap)
{
	u32 n = sec[T33_LSC_SEC_TABLES], i;
	u8 own[T33_LSC_SEC_BYTES];
	int len;

	if (!n || n > T33_LSC_MAX_TABLES || tabbytes < n * T33_LSC_TABLE_BYTES || !sec[T33_LSC_SEC_CELL_H] ||
	    !sec[T33_LSC_SEC_CELL_W])
		return -1;
	len = t33_rcfg_tmpl_init(l, cap, t33_lsc_tmpl, ARRAY_SIZE(t33_lsc_tmpl));
	for (i = 0; i < T33_LSC_WORDS; i++)
		v[i] = 0;
	t33_lsc_mesh(m, (int)h, (int)w, sec[T33_LSC_SEC_CELL_H], sec[T33_LSC_SEC_CELL_W]);
	if (!m->valid) {
		memcpy(own, sec, sizeof(own));
		own[T33_LSC_SEC_CELL_H] = T33_LSC_CELL_FALLBACK;
		own[T33_LSC_SEC_CELL_W] = T33_LSC_CELL_FALLBACK;
		sec = own;
		t33_lsc_mesh(m, (int)h, (int)w, T33_LSC_CELL_FALLBACK, T33_LSC_CELL_FALLBACK);
	}
	for (i = 0; i < n; i++)
		m->ct[i] = (u16)t32_tp_le16(tab + i * T33_LSC_TABLE_BYTES);
	t33_lsc_tgain(m, sec, gain);
	m->shift = sec[T33_LSC_SEC_SHIFT];
	for (i = 0; i < T33_LSC_LUT_BYTES; i++)
		lut[i] = 0;
	t33_lsc_ct(m, sec, tab, ct, lut);
	t33_lsc_para(v, sec, m);
	if (len > 0)
		t33_lsc_store(v, l, lut_phys);
	return len;
}

#endif /* TX_ISP_T33_LSC_H */
