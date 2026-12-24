/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T32 defective pixel correction (DPC, blocks 0x2000 and 0x29000) from the IQ
 * bin at AddSensor (S4 step 6): tisp_dpc_init -> tisp_dpc_gain_interp (the
 * long exposure values, then the short exposure values) and
 * tisp_dpc_write_reg (tisp_dpc_write_reg_long, _short, _other), then the
 * block id.
 *
 * IQ bin section 5 (2304 bytes).  The interpolation reads point tables (u8 or
 * u16, 11 entries) of the section at the first gain index (the vendor's
 * state is all zero at init) into a 0xb4 byte value block; the register
 * functions combine section bytes and values (limit and mode words, field
 * tables); the tables come from the bin.  "wide" selects the extra
 * 0x2144.. / 0x29144.. words (the vendor tests the ISP top
 * format register, bit field above 4).
 *
 * Checked bit-exact against the vendor flow (Matt Davis' recovered C, PR #15)
 * by tests/t32_oracle (t32_dpc_oracle, t32_dpcf_oracle); the three register
 * functions also against the instructions of the vendor module
 * (tests/t33_binoracle block t32-dpcreg).
 */
#ifndef TX_ISP_T32_DPC_H
#define TX_ISP_T32_DPC_H

#include "tx_isp_t32_tp.h"

#define T32_SEC_DPC		5
#define T32_DPC_SEC_BYTES	2304U
#define T32_DPC_VALUES		0xb4U
#define T32_DPC_ID		0x0134da11U
#define T32_DPC_MAX_WRITES	160
#define T32_DPC_TABLES		106U	/* t32_dpc_map entries: the long exposure ones, then the short ones */
#define T32_DPC_SHORT_FIRST	53U	/* first short exposure entry of t32_dpc_map */
#define T32_DPC_TBL_BYTES	22U	/* one 11 point u16 table */

/* { kind (8: u8, 16: u16), table offset in the section, byte offset in the value block } */
static const u16 t32_dpc_map[106][3] = {
	{16, 0x6, 0x0}, {16, 0x1c, 0x2}, {8, 0x38a, 0x4}, {16, 0x32, 0x6}, {16, 0x48, 0x8}, {16, 0x5e, 0xa},
	{16, 0x74, 0xc}, {16, 0x8a, 0xe}, {16, 0xa0, 0x10}, {16, 0xb6, 0x12}, {16, 0xcc, 0x14}, {16, 0xe2, 0x16},
	{16, 0xf8, 0x18}, {16, 0x10e, 0x1a}, {16, 0x124, 0x1c}, {16, 0x13a, 0x1e}, {16, 0x150, 0x20}, {16, 0x166, 0x22},
	{16, 0x17c, 0x24}, {16, 0x192, 0x26}, {16, 0x1a8, 0x28}, {8, 0x3bc, 0x2a}, {8, 0x3c7, 0x2b}, {16, 0x1be, 0x2c},
	{16, 0x1d4, 0x2e}, {16, 0x1ea, 0x30}, {16, 0x200, 0x32}, {16, 0x216, 0x34}, {16, 0x22c, 0x36}, {8, 0x3d2, 0x71},
	{8, 0x3dd, 0x72}, {8, 0x3e8, 0x73}, {8, 0x3f3, 0x74}, {16, 0x24a, 0x76}, {16, 0x260, 0x78}, {16, 0x276, 0x7a},
	{16, 0x28c, 0x7c}, {16, 0x2a2, 0x7e}, {16, 0x2b8, 0x80}, {16, 0x2ce, 0x82}, {16, 0x2e4, 0x84}, {8, 0x3fe, 0x86},
	{8, 0x409, 0x87}, {8, 0x414, 0x88}, {8, 0x41f, 0x89}, {8, 0x42a, 0x8a}, {8, 0x435, 0x8b}, {8, 0x440, 0x8c},
	{8, 0x44b, 0x8d}, {8, 0x456, 0x8e}, {8, 0x461, 0x8f}, {8, 0x46c, 0x90}, {8, 0x477, 0x91}, {16, 0x484, 0x38},
	{16, 0x49a, 0x3a}, {8, 0x808, 0x3c}, {16, 0x4b0, 0x3e}, {16, 0x4c6, 0x40}, {16, 0x4dc, 0x42}, {16, 0x4f2, 0x44},
	{16, 0x508, 0x46}, {16, 0x51e, 0x48}, {16, 0x534, 0x4a}, {16, 0x54a, 0x4c}, {16, 0x560, 0x4e}, {16, 0x576, 0x50},
	{16, 0x58c, 0x52}, {16, 0x5a2, 0x54}, {16, 0x5b8, 0x56}, {16, 0x5ce, 0x58}, {16, 0x5e4, 0x5a}, {16, 0x5fa, 0x5c},
	{16, 0x610, 0x5e}, {16, 0x626, 0x60}, {8, 0x83a, 0x62}, {8, 0x845, 0x63}, {16, 0x63c, 0x64}, {16, 0x652, 0x66},
	{16, 0x668, 0x68}, {16, 0x67e, 0x6a}, {16, 0x694, 0x6c}, {16, 0x6aa, 0x6e}, {8, 0x850, 0x93}, {8, 0x85b, 0x94},
	{8, 0x866, 0x95}, {8, 0x871, 0x96}, {16, 0x6c8, 0x98}, {16, 0x6de, 0x9a}, {16, 0x6f4, 0x9c}, {16, 0x70a, 0x9e},
	{16, 0x720, 0xa0}, {16, 0x736, 0xa2}, {16, 0x74c, 0xa4}, {16, 0x762, 0xa6}, {8, 0x87c, 0xa8}, {8, 0x887, 0xa9},
	{8, 0x892, 0xaa}, {8, 0x89d, 0xab}, {8, 0x8a8, 0xac}, {8, 0x8b3, 0xad}, {8, 0x8be, 0xae}, {8, 0x8c9, 0xaf},
	{8, 0x8d4, 0xb0}, {8, 0x8df, 0xb1}, {8, 0x8ea, 0xb2}, {8, 0x8f5, 0xb3}
};

/*
 * tisp_dpc_write_reg_long / _short / _other: the register words of the two exposures (block 0x2000 long,
 * 0x29000 short) and the words that come from the section alone.
 *
 * One exposure has 0x38 value bytes (the short ones follow the long ones): u16 limits with shared margins
 * (seven limit words), a mode byte, and the words listed in t32_dpc_long_fields / t32_dpc_short_fields
 * (struct t32_tp_field, tx_isp_t32_tp.h; each table ends with the block trigger).
 */
#define R	T32_TP_R
#define V	T32_TP_V
#define S	T32_TP_S
#define K	T32_TP_K
#define END	T32_TP_END

static const struct t32_tp_field t32_dpc_long_fields[] = {
	R(0x2094), V(0x1e, 16, 16), S(0x395, 8, 0),
	R(0x2098), V(0x20, 16, 16), S(0x397, 8, 8), S(0x396, 8, 0),
	R(0x20a0), V(0x22, 32, 0),
	R(0x216c), V(0x2a, 8, 16), V(0x26, 16, 0),
	R(0x2170), V(0x28, 16, 16), V(0x2b, 8, 0),
	R(0x20c8), V(0x71, 32, 0),
	R(0x2160), V(0x86, 32, 0),
	R(0x2164), V(0x8a, 32, 0),
	R(0x2168), V(0x8e, 32, 0),
	R(0x20dc), V(0x78, 12, 16), V(0x76, 12, 0),
	R(0x20e0), V(0x7c, 12, 16), V(0x7a, 12, 0),
	R(0x20e4), V(0x80, 10, 16), V(0x7e, 10, 0),
	R(0x20e8), V(0x84, 10, 16), V(0x82, 10, 0),
	R(0x2010), K(0x1, 0),
	END,
};

static const struct t32_tp_field t32_dpc_short_fields[] = {
	R(0x29094), V(0x56, 16, 16), S(0x813, 8, 0),
	R(0x29098), V(0x58, 16, 16), S(0x815, 8, 8), S(0x814, 8, 0),
	R(0x290a0), V(0x5a, 32, 0),
	R(0x2916c), V(0x62, 8, 16), V(0x5e, 16, 0),
	R(0x29170), V(0x60, 16, 16), V(0x63, 8, 0),
	R(0x290c8), V(0x93, 32, 0),
	R(0x29160), V(0xa8, 32, 0),
	R(0x29164), V(0xac, 32, 0),
	R(0x29168), V(0xb0, 32, 0),
	R(0x290dc), V(0x9a, 12, 16), V(0x98, 12, 0),
	R(0x290e0), V(0x9e, 12, 16), V(0x9c, 12, 0),
	R(0x290e4), V(0xa2, 10, 16), V(0xa0, 10, 0),
	R(0x290e8), V(0xa6, 10, 16), V(0xa4, 10, 0),
	R(0x29010), K(0x1, 0),
	END,
};

/* tisp_dpc_write_reg_other: the main words of both blocks (three runs) ... */
static const struct t32_tp_field t32_dpc_other_fields[] = {
	R(0x2040), S(4, 16, 16), S(0x389, 8, 12), S(0x388, 8, 8), S(0x386, 8, 0),
	R(0x2044), S(0x385, 8, 24), S(0x384, 8, 16), S(0x383, 8, 8), S(0x387, 8, 0),
	R(0x2048), S(0x37a, 8, 24), S(0x376, 8, 16), S(0x375, 8, 8), S(0x374, 8, 0),
	R(0x2050), S(0x382, 8, 24), S(0x381, 8, 20), S(0x380, 8, 16), S(0x37f, 8, 8), S(0x37e, 8, 0),
	R(0x2054), S(0x37d, 8, 24), S(0x37c, 8, 16), S(0x378, 8, 0),
	R(0x2058), S(0x37b, 8, 16), S(0x379, 8, 0),
	R(0x209c), S(0x39a, 8, 16), S(0x399, 8, 8), S(0x398, 8, 0),
	R(0x20a4), S(0x39c, 32, 0),
	R(0x20a8), S(0x3a0, 32, 0),
	R(0x20ac), S(0x3a4, 32, 0),
	R(0x20b0), S(0x3a8, 32, 0),
	R(0x20b4), S(0x3ac, 32, 0),
	R(0x20b8), S(0x3b0, 32, 0),
	R(0x20bc), S(0x3b4, 32, 0),
	R(0x20c0), S(0x3b8, 32, 0),
	R(0x2010), K(0x1, 0),
	R(0x29040), S(0x482, 16, 16), S(0x807, 8, 12), S(0x806, 8, 8), S(0x804, 8, 0),
	R(0x29044), S(0x803, 8, 24), S(0x802, 8, 16), S(0x801, 8, 8), S(0x805, 8, 0),
	R(0x29048), S(0x7f8, 8, 24), S(0x7f4, 8, 16), S(0x7f3, 8, 8), S(0x7f2, 8, 0),
	R(0x29050), S(0x800, 8, 24), S(0x7ff, 8, 20), S(0x7fe, 8, 16), S(0x7fd, 8, 8), S(0x7fc, 8, 0),
	R(0x29054), S(0x7fb, 8, 24), S(0x7fa, 8, 16), S(0x7f6, 8, 0),
	R(0x29058), S(0x7f9, 8, 16), S(0x7f7, 8, 0),
	R(0x2909c), S(0x818, 8, 16), S(0x817, 8, 8), S(0x816, 8, 0),
	R(0x290a4), S(0x81a, 32, 0),
	R(0x290a8), S(0x81e, 32, 0),
	R(0x290ac), S(0x822, 32, 0),
	R(0x290b0), S(0x826, 32, 0),
	R(0x290b4), S(0x82a, 32, 0),
	R(0x290b8), S(0x82e, 32, 0),
	R(0x290bc), S(0x832, 32, 0),
	R(0x290c0), S(0x836, 32, 0),
	R(0x29010), K(0x1, 0),
	R(0x20c4), S(0x36b, 3, 0),
	R(0x20cc), S(0x36f, 2, 24), S(0x36e, 2, 16), S(0x36d, 2, 8), S(0x36c, 2, 0),
	R(0x20d0), S(0x373, 1, 16), S(0x372, 1, 12), S(0x371, 1, 8), S(0x370, 1, 4), S(0x36a, 1, 0),
	R(0x20d4), S(0x244, 12, 16), S(0x242, 12, 0),
	R(0x20d8), S(0x242, 12, 16), S(0x242, 12, 0),
	R(0x20ec), S(0x2fc, 11, 16), S(0x2fa, 11, 0),
	R(0x20f0), S(0x300, 11, 16), S(0x2fe, 11, 0),
	R(0x20f4), S(0x304, 11, 16), S(0x302, 11, 0),
	R(0x20f8), S(0x308, 11, 16), S(0x306, 11, 0),
	R(0x20fc), S(0x30c, 11, 16), S(0x30a, 11, 0),
	R(0x2100), S(0x310, 11, 16), S(0x30e, 11, 0),
	R(0x2104), S(0x314, 11, 16), S(0x312, 11, 0),
	R(0x2108), S(0x318, 11, 16), S(0x316, 11, 0),
	R(0x210c), S(0x31c, 11, 16), S(0x31a, 11, 0),
	R(0x2110), S(0x320, 11, 16), S(0x31e, 11, 0),
	R(0x2114), S(0x324, 11, 16), S(0x322, 11, 0),
	R(0x211c), S(0x328, 11, 16), S(0x326, 11, 0),
	R(0x2120), S(0x32c, 11, 16), S(0x32a, 11, 0),
	R(0x2124), S(0x330, 11, 16), S(0x32e, 11, 0),
	R(0x2128), S(0x334, 11, 16), S(0x332, 11, 0),
	R(0x212c), S(0x338, 11, 16), S(0x336, 11, 0),
	R(0x2130), S(0x33c, 11, 16), S(0x33a, 11, 0),
	R(0x2134), S(0x340, 11, 16), S(0x33e, 11, 0),
	R(0x2138), S(0x344, 11, 16), S(0x342, 11, 0),
	R(0x213c), S(0x348, 11, 16), S(0x346, 11, 0),
	R(0x2140), S(0x34c, 11, 16), S(0x34a, 11, 0),
	END,
	R(0x2010), K(0x1, 0),
	R(0x290c4), S(0x7e9, 3, 0),
	R(0x290cc), S(0x7ed, 2, 24), S(0x7ec, 2, 16), S(0x7eb, 2, 8), S(0x7ea, 2, 0),
	R(0x290d0), S(0x7f1, 1, 16), S(0x7f0, 1, 12), S(0x7ef, 1, 8), S(0x7ee, 1, 4), S(0x7e8, 1, 0),
	R(0x290d4), S(0x6c2, 12, 16), S(0x6c0, 12, 0),
	R(0x290d8), S(0x6c0, 12, 16), S(0x6c0, 12, 0),
	R(0x290ec), S(0x77a, 11, 16), S(0x778, 11, 0),
	R(0x290f0), S(0x77e, 11, 16), S(0x77c, 11, 0),
	R(0x290f4), S(0x782, 11, 16), S(0x780, 11, 0),
	R(0x290f8), S(0x786, 11, 16), S(0x784, 11, 0),
	R(0x290fc), S(0x78a, 11, 16), S(0x788, 11, 0),
	R(0x29100), S(0x78e, 11, 16), S(0x78c, 11, 0),
	R(0x29104), S(0x792, 11, 16), S(0x790, 11, 0),
	R(0x29108), S(0x796, 11, 16), S(0x794, 11, 0),
	R(0x2910c), S(0x79a, 11, 16), S(0x798, 11, 0),
	R(0x29110), S(0x79e, 11, 16), S(0x79c, 11, 0),
	R(0x29114), S(0x7a2, 11, 16), S(0x7a0, 11, 0),
	R(0x2911c), S(0x7a6, 11, 16), S(0x7a4, 11, 0),
	R(0x29120), S(0x7aa, 11, 16), S(0x7a8, 11, 0),
	R(0x29124), S(0x7ae, 11, 16), S(0x7ac, 11, 0),
	R(0x29128), S(0x7b2, 11, 16), S(0x7b0, 11, 0),
	R(0x2912c), S(0x7b6, 11, 16), S(0x7b4, 11, 0),
	R(0x29130), S(0x7ba, 11, 16), S(0x7b8, 11, 0),
	R(0x29134), S(0x7be, 11, 16), S(0x7bc, 11, 0),
	R(0x29138), S(0x7c2, 11, 16), S(0x7c0, 11, 0),
	R(0x2913c), S(0x7c6, 11, 16), S(0x7c4, 11, 0),
	R(0x29140), S(0x7ca, 11, 16), S(0x7c8, 11, 0),
	END,
	R(0x29010), K(0x1, 0),
	END,
};

/* ... and the seven extra words per block of the wide mode (one run per block) */
static const struct t32_tp_field t32_dpc_wide_fields[] = {
	R(0x2144), S(0x350, 11, 16), S(0x34e, 11, 0),
	R(0x2148), S(0x354, 11, 16), S(0x352, 11, 0),
	R(0x214c), S(0x358, 11, 16), S(0x356, 11, 0),
	R(0x2150), S(0x35c, 11, 16), S(0x35a, 11, 0),
	R(0x2154), S(0x360, 11, 16), S(0x35e, 11, 0),
	R(0x2158), S(0x364, 11, 16), S(0x362, 11, 0),
	R(0x215c), S(0x368, 11, 16), S(0x366, 11, 0),
	END,
	R(0x29144), S(0x7ce, 11, 16), S(0x7cc, 11, 0),
	R(0x29148), S(0x7d2, 11, 16), S(0x7d0, 11, 0),
	R(0x2914c), S(0x7d6, 11, 16), S(0x7d4, 11, 0),
	R(0x29150), S(0x7da, 11, 16), S(0x7d8, 11, 0),
	R(0x29154), S(0x7de, 11, 16), S(0x7dc, 11, 0),
	R(0x29158), S(0x7e2, 11, 16), S(0x7e0, 11, 0),
	R(0x2915c), S(0x7e6, 11, 16), S(0x7e4, 11, 0),
	END,
};

#undef R
#undef V
#undef S
#undef K
#undef END

/*
 * A threshold word: the upper limit (value + margin, capped at 0xfff) in the high half, the lower limit
 * (value - margin) below it.  A lower limit under 0 fills the high half with ones, as in the vendor's word.
 */
static inline u32 t32_dpc_limits(const u8 *upper, const u8 *upper_margin, const u8 *lower, const u8 *lower_margin)
{
	u32 top = t32_tp_le16(upper) + t32_tp_le16(upper_margin);

	if (top > 0xfff)
		top = 0xfff;
	return top << 16 | (t32_tp_le16(lower) - t32_tp_le16(lower_margin));
}

/*
 * The detection mode word: modes 1, 2, 3 and above each switch one more group of enable bits on; the same
 * pattern in both halves of the word.
 */
static inline u32 t32_dpc_mode_word(u8 mode)
{
	u32 half = 0;

	if (mode >= 1)
		half |= 0x0001;
	if (mode >= 2)
		half |= 0x0012;
	if (mode >= 3)
		half |= 0x0124;
	if (mode >= 4)
		half |= 0x1248;
	return half | half << 16;
}

/* the words of one exposure: v = its part of the value block, base = its register block, tail = its table */
static inline void t32_dpc_exposure(const u8 *sec, const u8 *o, const u8 *v, u32 base,
				    const struct t32_tp_field *tail, struct t32_front_write *w, unsigned int *np)
{
	unsigned int n = *np, k;

	T32_FWR(w, n, base + 0x78, t32_front_le32(v));
	T32_FWR(w, n, base + 0x5c, t32_dpc_limits(v + 2, v + 46, v, v + 44));
	T32_FWR(w, n, base + 0x4c, t32_dpc_mode_word(v[4]));
	T32_FWR(w, n, base + 0x7c, t32_tp_le16(v + 6) << 16 | t32_tp_le16(v + 8));
	T32_FWR(w, n, base + 0x60, t32_dpc_limits(v + 6, v + 50, v + 8, v + 48));
	for (k = 0; k < 4; k++) {
		const u8 *pair = v + 10 + 4 * k;	/* lower, upper */

		T32_FWR(w, n, base + 0x80 + 4 * k, t32_front_le32(pair));
		T32_FWR(w, n, base + 0x64 + 4 * k, t32_dpc_limits(pair + 2, v + 50, pair, v + 48));
	}
	T32_FWR(w, n, base + 0x90, t32_front_le32(v + 26));
	T32_FWR(w, n, base + 0x74, t32_dpc_limits(v + 28, v + 54, v + 26, v + 52));
	t32_tp_put_fields(tail, sec, o, w, &n);
	*np = n;
}

/* tisp_dpc_write_reg_long: register writes */
static inline void t32_dpc_long(const u8 *sec, const u8 *o, struct t32_front_write *w, unsigned int *np)
{
	t32_dpc_exposure(sec, o, o, 0x2000, t32_dpc_long_fields, w, np);
}

/* tisp_dpc_write_reg_short: register writes */
static inline void t32_dpc_short(const u8 *sec, const u8 *o, struct t32_front_write *w, unsigned int *np)
{
	t32_dpc_exposure(sec, o, o + 0x38, 0x29000, t32_dpc_short_fields, w, np);
}

/* tisp_dpc_write_reg_other: per block the main words, the wide-mode words when set, and the trigger */
static inline void t32_dpc_other(const u8 *sec, int wide, struct t32_front_write *w, unsigned int *np)
{
	const struct t32_tp_field *f = t32_dpc_other_fields, *x = t32_dpc_wide_fields;

	f = t32_tp_put_fields(f, sec, sec, w, np);
	if (wide)
		x = t32_tp_put_fields(x, sec, sec, w, np);
	f = t32_tp_put_fields(f, sec, sec, w, np);
	if (wide)
		t32_tp_put_fields(x, sec, sec, w, np);
	t32_tp_put_fields(f, sec, sec, w, np);
}

/*
 * sec: section 5 (T32_DPC_SEC_BYTES, read only); wide: see above; the writes
 * go to w (T32_DPC_MAX_WRITES entries).  Returns their number.
 */
static inline int t32_dpc_init(const u8 *sec, int wide, struct t32_front_write *w)
{
	u8 o[T32_DPC_VALUES];
	unsigned int n = 0, k;

	for (k = 0; k < T32_DPC_VALUES; k++)
		o[k] = 0;
	for (k = 0; k < 106; k++) {
		if (t32_dpc_map[k][0] == 16)
			t32_tp_put16(o + t32_dpc_map[k][2], t32_tp_intp_u16(0, 0, sec + t32_dpc_map[k][1]));
		else
			o[t32_dpc_map[k][2]] = t32_tp_intp_u8(0, 0, sec + t32_dpc_map[k][1]);
	}
	t32_dpc_long(sec, o, w, &n);
	t32_dpc_short(sec, o, w, &n);
	t32_dpc_other(sec, wide, w, &n);
	T32_FWR(w, n, 0x2000, T32_DPC_ID);
	return (int)n;
}

/*
 * Per-frame path: tisp_dpc_dn_params_refresh re-reads section 5, interpolates
 * the 106 point tables at the fixed point gain and runs the three register
 * functions; tisp_dpc_wake_up replays the value block without interpolating.
 * The vendor keeps the section pointer, the gain, the value of the refresh
 * and the 0xb4 byte value block in its context; those are the fields here.
 */
struct t32_dpc_ctx {
	u8 *sec;		/* IQ bin section 5 (vendor ctx +0) */
	u8 *o;			/* interpolated value block, T32_DPC_VALUES bytes (+4) */
	u32 rsvd0;		/* +8, not touched here */
	u32 gain;		/* fixed point gain index of the long exposure tables (+12) */
	u32 gain1;		/* the same for the short exposure tables (+16) */
	u32 arg;		/* stored by tisp_dpc_write_reg (+20) */
	u8 wdr;			/* WDR enable byte, tisp_dpc_wdr_en (+8) */
	u8 wide;		/* +9: vendor tisp_dpc_write_reg_other writes the extra words when set */
	u8 tbl[88];		/* 4 x 22 byte copies (map index 0 / 13 / 1 / 14) for tisp_dpc_gain_interp (+24) */
};

/*
 * tisp_dpc_gain_interp: sel 0 the long exposure tables, sel 1 the short ones.
 * The tables of map index 0, 13, 1 and 14 come from the context copies that
 * t32_dpc_dn_params_refresh makes in that order, not from the section.
 */
static inline void t32_dpc_gain_interp(struct t32_dpc_ctx *ctx, int sel)
{
	u32 gain = sel ? ctx->gain1 : ctx->gain;
	u32 gain_int = gain >> 16, gain_frac = gain & 0xffff;
	unsigned int k = sel ? T32_DPC_SHORT_FIRST : 0;
	unsigned int end = sel ? T32_DPC_TABLES : T32_DPC_SHORT_FIRST;

	for (; k < end; k++) {
		const u8 *src = ctx->sec + t32_dpc_map[k][1];

		/* the vendor reads these four tables from its context, not from the section */
		if (k == 0)
			src = ctx->tbl;
		else if (k == 13)
			src = ctx->tbl + T32_DPC_TBL_BYTES;
		else if (k == 1)
			src = ctx->tbl + 2 * T32_DPC_TBL_BYTES;
		else if (k == 14)
			src = ctx->tbl + 3 * T32_DPC_TBL_BYTES;
		if (t32_dpc_map[k][0] == 16)
			t32_tp_put16(ctx->o + t32_dpc_map[k][2],
				     t32_tp_intp_u16(gain_int, gain_frac, src));
		else
			ctx->o[t32_dpc_map[k][2]] =
				t32_tp_intp_u8(gain_int, gain_frac, src);
	}
}

/* tisp_dpc_write_reg: the long, the short and the "other" register function from the value block */
static inline void t32_dpc_write_reg(struct t32_dpc_ctx *ctx, int wide,
				     struct t32_front_write *w, unsigned int *n)
{
	t32_dpc_long(ctx->sec, ctx->o, w, n);
	t32_dpc_short(ctx->sec, ctx->o, w, n);
	t32_dpc_other(ctx->sec, wide, w, n);
}

/*
 * tisp_dpc_dn_params_refresh: section 5 of the tuning base, the gain
 * interpolation of both halves, tisp_dpc_write_reg (= the long, the short and
 * the "other" register function); the vendor stores its second argument in the
 * context.  wide is the ISP top format test of t32_dpc_other (see above), read
 * once by the caller.
 */
static inline int t32_dpc_dn_params_refresh(struct t32_dpc_ctx *ctx, u8 ch,
					    u8 *tuning_base, int wide, u32 arg,
					    struct t32_front_write *w)
{
	unsigned int n = 0;

	(void)ch;
	ctx->sec = tuning_base + 0x59c0;
	memcpy(ctx->tbl, ctx->sec + 6, 22);
	memcpy(ctx->tbl + 22, ctx->sec + 270, 22);
	memcpy(ctx->tbl + 44, ctx->sec + 28, 22);
	memcpy(ctx->tbl + 66, ctx->sec + 292, 22);
	t32_dpc_gain_interp(ctx, 0);
	t32_dpc_gain_interp(ctx, 1);
	t32_dpc_write_reg(ctx, wide, w, &n);
	ctx->arg = arg;
	return (int)n;
}

/*
 * tisp_dpc_wake_up: the value block as it is.  The vendor's copy of the
 * "other" register function never writes the extra 0x2144.. / 0x29144.. words
 * on this path (they belong to the long-exposure refresh), so only the base
 * set goes out here.
 */
static inline int t32_dpc_wake_up(struct t32_dpc_ctx *ctx, u8 ch,
				  struct t32_front_write *w)
{
	unsigned int n = 0;

	(void)ch;
	t32_dpc_long(ctx->sec, ctx->o, w, &n);
	t32_dpc_short(ctx->sec, ctx->o, w, &n);
	t32_dpc_other(ctx->sec, 0, w, &n);
	return (int)n;
}

/*
 * tisp_dpc_l_gain_update: store the gain in the long exposure slot, interpolate
 * the long exposure tables and write the long register set.
 */
static inline int t32_dpc_l_gain_update(struct t32_dpc_ctx *ctx, u8 ch, u32 gain,
					struct t32_front_write *w)
{
	unsigned int n = 0;

	(void)ch;
	ctx->gain = gain;
	t32_dpc_gain_interp(ctx, 0);
	t32_dpc_long(ctx->sec, ctx->o, w, &n);
	return (int)n;
}

/*
 * tisp_dpc_s_gain_update: store the gain in the short exposure slot,
 * interpolate the short exposure tables and write the short register set.
 */
static inline int t32_dpc_s_gain_update(struct t32_dpc_ctx *ctx, u8 ch, u32 gain,
					struct t32_front_write *w)
{
	unsigned int n = 0;

	(void)ch;
	ctx->gain1 = gain;
	t32_dpc_gain_interp(ctx, 1);
	t32_dpc_short(ctx->sec, ctx->o, w, &n);
	return (int)n;
}

/*
 * tisp_dpc_wdr_en: store the WDR enable byte, interpolate the long exposure
 * tables and write the long register set; when the enable is 1 also
 * interpolate the short exposure tables and write the short register set;
 * then the "other" register set (without the extra wide words).
 */
static inline int t32_dpc_wdr_en(struct t32_dpc_ctx *ctx, u8 ch, u8 en,
				 struct t32_front_write *w)
{
	unsigned int n = 0;

	(void)ch;
	ctx->wdr = en;
	t32_dpc_gain_interp(ctx, 0);
	t32_dpc_long(ctx->sec, ctx->o, w, &n);
	if (en == 1) {
		t32_dpc_gain_interp(ctx, 1);
		t32_dpc_short(ctx->sec, ctx->o, w, &n);
	}
	t32_dpc_other(ctx->sec, ctx->wide, w, &n);
	return (int)n;
}

/*
 * Parameter accessors (tisp_dpc_param_array_get / _set / _deinit).  The vendor
 * indexes the context array t32_data_e35f0 by channel; the port takes the
 * context (or its slot) directly.
 */

/* tisp_dpc_param_array_get: the section is copied out whole */
static inline int t32_dpc_param_array_get(const struct t32_dpc_ctx *ctx, u8 *buf, u32 *len)
{
	memcpy(buf, ctx->sec, T32_DPC_SEC_BYTES);
	*len = T32_DPC_SEC_BYTES;
	return 0;
}

/*
 * tisp_dpc_param_array_set: replace the section, interpolate both halves at the
 * stored gain and write the registers (tisp_dpc_write_reg); the saved argument stays.
 * wide: see t32_dpc_dn_params_refresh.
 */
static inline int t32_dpc_param_array_set(struct t32_dpc_ctx *ctx, const u8 *buf, int wide,
					  struct t32_front_write *w)
{
	unsigned int n = 0;

	memcpy(ctx->sec, buf, T32_DPC_SEC_BYTES);
	t32_dpc_gain_interp(ctx, 0);
	t32_dpc_gain_interp(ctx, 1);
	t32_dpc_write_reg(ctx, wide, w, &n);
	return (int)n;
}

/*
 * tisp_dpc_deinit: free the value block (if any, the pointer stays) and the
 * context, clear the slot.
 */
static inline int t32_dpc_deinit(void (*kfree)(void *p), struct t32_dpc_ctx **slot)
{
	struct t32_dpc_ctx *ctx = *slot;

	if (ctx) {
		if (ctx->o)
			kfree(ctx->o);
		kfree(*slot);
		*slot = NULL;
	}
	return 0;
}

#endif /* TX_ISP_T32_DPC_H */
