/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) defog, module list 12, IQ bin section 14 (0x294 bytes):
 * tisp_defog_init (block geometry from the sensor size: 10 x 18 pixel
 * half-blocks, the four 2 KiB statistics DMA areas at 0xa210..0xa21c),
 * tisp_defog_write_reg_para1 (block weights of the section),
 * tisp_defog_update_reg_para2 + tisp_defog_write_reg_para2 (curves from
 * the section, the strength-scaled tables) and tisp_defog_write_reg_para3
 * (the 180 initial block entries 0x80 0x80 0x80 0 through the port
 * 0x320a4).  The weights are the section's own when it was made for the
 * sensor size (sec[0x1b1] = 0x80 and 0xbe / 0xc0 = width / height);
 * otherwise they are recomputed for the size and zoom sec[0x1b1]
 * (defog_count_weight35abc, t33_defog_count_weight on a copy of the
 * section; same algorithm and base tables as the T40 port).  tisp_defog_interp_trans_k only feeds the
 * per-frame soft path, not the init list.  QEMU trace of the vendor module
 * (openimp #388): list 12 word-equal but for the DMA addresses.
 */
#ifndef TX_ISP_T33_DEFOG_H
#define TX_ISP_T33_DEFOG_H

#include "tx_isp_t33_blk.h"

#define T33_MOD_DEFOG		12
#define T33_SEC_DEFOG		14
#define T33_DEFOG_SEC_BYTES	0x294U
#define T33_DEFOG_DMA_BYTES	0x2000U

/* section 14: the position weights defog_count_weight35abc fills and what they are for */
#define T33_DEFOG_S_W24		0x50	/* u16[24], 13 bits */
#define T33_DEFOG_S_DIST	0x80	/* u16[31], 14 bits: every second distance class */
#define T33_DEFOG_S_W		0xbe	/* u16: sensor size of the weights */
#define T33_DEFOG_S_H		0xc0
#define T33_DEFOG_S_ZOOM	0x1b1	/* byte: zoom of the weights, 0x80 = 1.0 */
#define T33_DEFOG_S_WTAB	0x1b2	/* five tables of 32 bytes */
#define T33_DEFOG_CELL_W	18U	/* pixels a weight cell */
#define T33_DEFOG_CELL_H	10U

/* section 14: what tisp_defog_update_reg_para2 takes; fields without a name of their own are called after their register */
#define T33_DEFOG_S_CTRL_24	0xc2	/* 0x0a048 bit 24 */
#define T33_DEFOG_S_CTRL_16	0x109	/* 0x0a048 bits 16..21 */
#define T33_DEFOG_S_CTRL_8	0x10a	/* 0x0a048 bits 8..13 */
#define T33_DEFOG_S_LUT_A	0x10b	/* u8[32], 7 bits: 0x0a160.. */
#define T33_DEFOG_S_LUT_B	0x12b	/* u8[32], 7 bits: 0x0a180.. */
#define T33_DEFOG_S_CTRL_0	0x14b	/* 0x0a048 bits 0..5 */
#define T33_DEFOG_S_LUT_C	0x14c	/* u8[32], 7 bits: 0x0a1c4.. */
#define T33_DEFOG_S_LUT_D_GAIN	0x16c	/* gain of LUT_D, 128 = 1.0 */
#define T33_DEFOG_S_LUT_D	0x16d	/* u8[32]: 0x0a1e4.. */
#define T33_DEFOG_S_PAIR_A_GAIN	0x18d	/* gain of PAIR_A (t33_defog_scale7) */
#define T33_DEFOG_S_PAIR_A	0x18e	/* u8[17]: 0x0a1a0.. bits 0..6 of every pair */
#define T33_DEFOG_S_PAIR_B_GAIN	0x19f
#define T33_DEFOG_S_PAIR_B	0x1a0	/* u8[17]: 0x0a1a0.. bits 7..13 of every pair */
#define T33_DEFOG_S_A220	0x253	/* 0x0a220, 5 bits */
#define T33_DEFOG_LUT_BYTES	32U
#define T33_DEFOG_PAIRS		17U

/* list 12 slots of t33_defog_tmpl and their registers */
enum {
	T33_DEFOG_L_ENABLE = 1,		/* 0x0a010 */
	T33_DEFOG_L_GRID = 3,		/* 0x0a040: block rows / columns */
	T33_DEFOG_L_REM,		/* 0x0a044: half-size remainders */
	T33_DEFOG_L_CTRL,		/* 0x0a048 */
	T33_DEFOG_L_A04C,		/* 0x0a04c */
	T33_DEFOG_L_A204 = 8,		/* 0x0a204 */
	T33_DEFOG_L_SIZE_CLASS,		/* 0x0a208: 0..3 by the number of blocks */
	T33_DEFOG_L_STAT_CTRL,		/* 0x0a20c */
	T33_DEFOG_L_STAT0,		/* 0x0a210..0x0a21c: the four statistics areas */
	T33_DEFOG_L_A220 = 15,		/* 0x0a220 */
	T33_DEFOG_L_LUT_A = 96,		/* 0x0a160, 8 words */
	T33_DEFOG_L_LUT_B = 105,	/* 0x0a180, 8 words */
	T33_DEFOG_L_PAIR = 114,		/* 0x0a1a0, 9 words */
	T33_DEFOG_L_LUT_C = 124,	/* 0x0a1c4, 8 words */
	T33_DEFOG_L_LUT_D = 133,	/* 0x0a1e4, 8 words */
};
#define T33_DEFOG_STAT_AREAS	4U

static const struct t33_tcmd t33_defog_tmpl[] = {
	{ 0x0a010, 1, 0 }, { 0x0a040, 4, 0 }, { 0x0a204, 10, 0 }, { 0x0a25c, 1, 0 }, { 0x0a050, 12, 1 },
	{ 0x0a080, 16, 1 }, { 0x0a0c0, 8, 1 }, { 0x0a0e0, 8, 1 }, { 0x0a100, 8, 1 }, { 0x0a120, 8, 1 },
	{ 0x0a140, 8, 1 }, { 0x0a160, 8, 1 }, { 0x0a180, 8, 1 }, { 0x0a1a0, 9, 1 }, { 0x0a1c4, 8, 1 },
	{ 0x0a1e4, 8, 1 }, { 0x0a228, 1, 0 }, { 0x320a0, 1, 0 }, { 0x320a4, 180, 1 }, { 0x320a0, 1, 0 },
	{ 0x0a228, 1, 0 },
};

#define S8(o)	((u32)sec[o])
#define S16(o)	t32_tp_le16(sec + (o))

/* tisp_defog_write_reg_para1: block weights (slots 21..94) */
static inline void t33_defog_para1(const u8 *sec, u32 *l)
{
	T33_SW(l, 21, ((S16(0x52) & 0x1fff) << 0x10) | (S16(0x50) & 0x1fff));
	T33_SW(l, 22, ((S16(0x56) & 0x1fff) << 0x10) | (S16(0x54) & 0x1fff));
	T33_SW(l, 23, ((S16(0x5a) & 0x1fff) << 0x10) | (S16(0x58) & 0x1fff));
	T33_SW(l, 24, ((S16(0x5e) & 0x1fff) << 0x10) | (S16(0x5c) & 0x1fff));
	T33_SW(l, 25, ((S16(0x62) & 0x1fff) << 0x10) | (S16(0x60) & 0x1fff));
	T33_SW(l, 26, ((S16(0x66) & 0x1fff) << 0x10) | (S16(0x64) & 0x1fff));
	T33_SW(l, 27, ((S16(0x6a) & 0x1fff) << 0x10) | (S16(0x68) & 0x1fff));
	T33_SW(l, 28, ((S16(0x6e) & 0x1fff) << 0x10) | (S16(0x6c) & 0x1fff));
	T33_SW(l, 29, ((S16(0x72) & 0x1fff) << 0x10) | (S16(0x70) & 0x1fff));
	T33_SW(l, 30, ((S16(0x76) & 0x1fff) << 0x10) | (S16(0x74) & 0x1fff));
	T33_SW(l, 31, ((S16(0x7a) & 0x1fff) << 0x10) | (S16(0x78) & 0x1fff));
	T33_SW(l, 32, ((S16(0x7e) & 0x1fff) << 0x10) | (S16(0x7c) & 0x1fff));
	T33_SW(l, 34, ((S16(0x82) & 0x3fff) << 0x10) | (S16(0x80) & 0x3fff));
	T33_SW(l, 35, ((S16(0x86) & 0x3fff) << 0x10) | (S16(0x84) & 0x3fff));
	T33_SW(l, 36, ((S16(0x8a) & 0x3fff) << 0x10) | (S16(0x88) & 0x3fff));
	T33_SW(l, 37, ((S16(0x8e) & 0x3fff) << 0x10) | (S16(0x8c) & 0x3fff));
	T33_SW(l, 38, ((S16(0x92) & 0x3fff) << 0x10) | (S16(0x90) & 0x3fff));
	T33_SW(l, 39, ((S16(0x96) & 0x3fff) << 0x10) | (S16(0x94) & 0x3fff));
	T33_SW(l, 40, ((S16(0x9a) & 0x3fff) << 0x10) | (S16(0x98) & 0x3fff));
	T33_SW(l, 41, ((S16(0x9e) & 0x3fff) << 0x10) | (S16(0x9c) & 0x3fff));
	T33_SW(l, 42, ((S16(0xa2) & 0x3fff) << 0x10) | (S16(0xa0) & 0x3fff));
	T33_SW(l, 43, ((S16(0xa6) & 0x3fff) << 0x10) | (S16(0xa4) & 0x3fff));
	T33_SW(l, 44, ((S16(0xaa) & 0x3fff) << 0x10) | (S16(0xa8) & 0x3fff));
	T33_SW(l, 45, ((S16(0xae) & 0x3fff) << 0x10) | (S16(0xac) & 0x3fff));
	T33_SW(l, 46, ((S16(0xb2) & 0x3fff) << 0x10) | (S16(0xb0) & 0x3fff));
	T33_SW(l, 47, ((S16(0xb6) & 0x3fff) << 0x10) | (S16(0xb4) & 0x3fff));
	T33_SW(l, 48, ((S16(0xba) & 0x3fff) << 0x10) | (S16(0xb8) & 0x3fff));
	T33_SW(l, 49, S16(0xbc) & 0x3fff);
	T33_SW(l, 51, ((S8(0x1b3) & 0x1f) << 8) | ((S8(0x1b4) & 0x1f) << 0x10) | (S8(0x1b2) & 0x1f) | ((S8(0x1b5) & 0x1f) << 0x18));
	T33_SW(l, 52, ((S8(0x1b7) & 0x1f) << 8) | ((S8(0x1b8) & 0x1f) << 0x10) | (S8(0x1b6) & 0x1f) | ((S8(0x1b9) & 0x1f) << 0x18));
	T33_SW(l, 53, ((S8(0x1bb) & 0x1f) << 8) | ((S8(0x1bc) & 0x1f) << 0x10) | (S8(0x1ba) & 0x1f) | ((S8(0x1bd) & 0x1f) << 0x18));
	T33_SW(l, 54, ((S8(0x1bf) & 0x1f) << 8) | ((S8(0x1c0) & 0x1f) << 0x10) | (S8(0x1be) & 0x1f) | ((S8(0x1c1) & 0x1f) << 0x18));
	T33_SW(l, 55, ((S8(0x1c3) & 0x1f) << 8) | ((S8(0x1c4) & 0x1f) << 0x10) | (S8(0x1c2) & 0x1f) | ((S8(0x1c5) & 0x1f) << 0x18));
	T33_SW(l, 56, ((S8(0x1c7) & 0x1f) << 8) | ((S8(0x1c8) & 0x1f) << 0x10) | (S8(0x1c6) & 0x1f) | ((S8(0x1c9) & 0x1f) << 0x18));
	T33_SW(l, 57, ((S8(0x1cb) & 0x1f) << 8) | ((S8(0x1cc) & 0x1f) << 0x10) | (S8(0x1ca) & 0x1f) | ((S8(0x1cd) & 0x1f) << 0x18));
	T33_SW(l, 58, ((S8(0x1cf) & 0x1f) << 8) | ((S8(0x1d0) & 0x1f) << 0x10) | (S8(0x1ce) & 0x1f) | ((S8(0x1d1) & 0x1f) << 0x18));
	T33_SW(l, 60, ((S8(0x1d3) & 0x1f) << 8) | ((S8(0x1d4) & 0x1f) << 0x10) | (S8(0x1d2) & 0x1f) | ((S8(0x1d5) & 0x1f) << 0x18));
	T33_SW(l, 61, ((S8(0x1d7) & 0x1f) << 8) | ((S8(0x1d8) & 0x1f) << 0x10) | (S8(0x1d6) & 0x1f) | ((S8(0x1d9) & 0x1f) << 0x18));
	T33_SW(l, 62, ((S8(0x1db) & 0x1f) << 8) | ((S8(0x1dc) & 0x1f) << 0x10) | (S8(0x1da) & 0x1f) | ((S8(0x1dd) & 0x1f) << 0x18));
	T33_SW(l, 63, ((S8(0x1df) & 0x1f) << 8) | ((S8(0x1e0) & 0x1f) << 0x10) | (S8(0x1de) & 0x1f) | ((S8(0x1e1) & 0x1f) << 0x18));
	T33_SW(l, 64, ((S8(0x1e3) & 0x1f) << 8) | ((S8(0x1e4) & 0x1f) << 0x10) | (S8(0x1e2) & 0x1f) | ((S8(0x1e5) & 0x1f) << 0x18));
	T33_SW(l, 65, ((S8(0x1e7) & 0x1f) << 8) | ((S8(0x1e8) & 0x1f) << 0x10) | (S8(0x1e6) & 0x1f) | ((S8(0x1e9) & 0x1f) << 0x18));
	T33_SW(l, 66, ((S8(0x1eb) & 0x1f) << 8) | ((S8(0x1ec) & 0x1f) << 0x10) | (S8(0x1ea) & 0x1f) | ((S8(0x1ed) & 0x1f) << 0x18));
	T33_SW(l, 67, ((S8(0x1ef) & 0x1f) << 8) | ((S8(0x1f0) & 0x1f) << 0x10) | (S8(0x1ee) & 0x1f) | ((S8(0x1f1) & 0x1f) << 0x18));
	T33_SW(l, 69, ((S8(0x1f3) & 0x1f) << 8) | ((S8(0x1f4) & 0x1f) << 0x10) | (S8(0x1f2) & 0x1f) | ((S8(0x1f5) & 0x1f) << 0x18));
	T33_SW(l, 70, ((S8(0x1f7) & 0x1f) << 8) | ((S8(0x1f8) & 0x1f) << 0x10) | (S8(0x1f6) & 0x1f) | ((S8(0x1f9) & 0x1f) << 0x18));
	T33_SW(l, 71, ((S8(0x1fb) & 0x1f) << 8) | ((S8(0x1fc) & 0x1f) << 0x10) | (S8(0x1fa) & 0x1f) | ((S8(0x1fd) & 0x1f) << 0x18));
	T33_SW(l, 72, ((S8(0x1ff) & 0x1f) << 8) | ((S8(0x200) & 0x1f) << 0x10) | (S8(0x1fe) & 0x1f) | ((S8(0x201) & 0x1f) << 0x18));
	T33_SW(l, 73, ((S8(0x203) & 0x1f) << 8) | ((S8(0x204) & 0x1f) << 0x10) | (S8(0x202) & 0x1f) | ((S8(0x205) & 0x1f) << 0x18));
	T33_SW(l, 74, ((S8(0x207) & 0x1f) << 8) | ((S8(0x208) & 0x1f) << 0x10) | (S8(0x206) & 0x1f) | ((S8(0x209) & 0x1f) << 0x18));
	T33_SW(l, 75, ((S8(0x20b) & 0x1f) << 8) | ((S8(0x20c) & 0x1f) << 0x10) | (S8(0x20a) & 0x1f) | ((S8(0x20d) & 0x1f) << 0x18));
	T33_SW(l, 76, ((S8(0x20f) & 0x1f) << 8) | ((S8(0x210) & 0x1f) << 0x10) | (S8(0x20e) & 0x1f) | ((S8(0x211) & 0x1f) << 0x18));
	T33_SW(l, 78, ((S8(0x213) & 0x1f) << 8) | ((S8(0x214) & 0x1f) << 0x10) | (S8(0x212) & 0x1f) | ((S8(0x215) & 0x1f) << 0x18));
	T33_SW(l, 79, ((S8(0x217) & 0x1f) << 8) | ((S8(0x218) & 0x1f) << 0x10) | (S8(0x216) & 0x1f) | ((S8(0x219) & 0x1f) << 0x18));
	T33_SW(l, 80, ((S8(0x21b) & 0x1f) << 8) | ((S8(0x21c) & 0x1f) << 0x10) | (S8(0x21a) & 0x1f) | ((S8(0x21d) & 0x1f) << 0x18));
	T33_SW(l, 81, ((S8(0x21f) & 0x1f) << 8) | ((S8(0x220) & 0x1f) << 0x10) | (S8(0x21e) & 0x1f) | ((S8(0x221) & 0x1f) << 0x18));
	T33_SW(l, 82, ((S8(0x223) & 0x1f) << 8) | ((S8(0x224) & 0x1f) << 0x10) | (S8(0x222) & 0x1f) | ((S8(0x225) & 0x1f) << 0x18));
	T33_SW(l, 83, ((S8(0x227) & 0x1f) << 8) | ((S8(0x228) & 0x1f) << 0x10) | (S8(0x226) & 0x1f) | ((S8(0x229) & 0x1f) << 0x18));
	T33_SW(l, 84, ((S8(0x22b) & 0x1f) << 8) | ((S8(0x22c) & 0x1f) << 0x10) | (S8(0x22a) & 0x1f) | ((S8(0x22d) & 0x1f) << 0x18));
	T33_SW(l, 85, ((S8(0x22f) & 0x1f) << 8) | ((S8(0x230) & 0x1f) << 0x10) | (S8(0x22e) & 0x1f) | ((S8(0x231) & 0x1f) << 0x18));
	T33_SW(l, 87, ((S8(0x233) & 0x1f) << 8) | ((S8(0x234) & 0x1f) << 0x10) | (S8(0x232) & 0x1f) | ((S8(0x235) & 0x1f) << 0x18));
	T33_SW(l, 88, ((S8(0x237) & 0x1f) << 8) | ((S8(0x238) & 0x1f) << 0x10) | (S8(0x236) & 0x1f) | ((S8(0x239) & 0x1f) << 0x18));
	T33_SW(l, 89, ((S8(0x23b) & 0x1f) << 8) | ((S8(0x23c) & 0x1f) << 0x10) | (S8(0x23a) & 0x1f) | ((S8(0x23d) & 0x1f) << 0x18));
	T33_SW(l, 90, ((S8(0x23f) & 0x1f) << 8) | ((S8(0x240) & 0x1f) << 0x10) | (S8(0x23e) & 0x1f) | ((S8(0x241) & 0x1f) << 0x18));
	T33_SW(l, 91, ((S8(0x243) & 0x1f) << 8) | ((S8(0x244) & 0x1f) << 0x10) | (S8(0x242) & 0x1f) | ((S8(0x245) & 0x1f) << 0x18));
	T33_SW(l, 92, ((S8(0x247) & 0x1f) << 8) | ((S8(0x248) & 0x1f) << 0x10) | (S8(0x246) & 0x1f) | ((S8(0x249) & 0x1f) << 0x18));
	T33_SW(l, 93, ((S8(0x24b) & 0x1f) << 8) | ((S8(0x24c) & 0x1f) << 0x10) | (S8(0x24a) & 0x1f) | ((S8(0x24d) & 0x1f) << 0x18));
	T33_SW(l, 94, ((S8(0x24f) & 0x1f) << 8) | ((S8(0x250) & 0x1f) << 0x10) | (S8(0x24e) & 0x1f) | ((S8(0x251) & 0x1f) << 0x18));
}

/* four section bytes from p as one word, 7 bits each */
static inline u32 t33_defog_b4(const u8 *p)
{
	return (p[1] & 0x7fU) << 8 | (p[2] & 0x7fU) << 16 | (p[0] & 0x7fU) | (p[3] & 0x7fU) << 24;
}

/*
 * a 7-bit table value under a gain byte (tisp_defog_update_reg_para2): up to
 * 0x40 (= 1.0) the gain scales the value, above it the value's distance to 0x7f
 */
static inline u32 t33_defog_scale7(u32 val, u32 gain)
{
	return gain < 0x41 ? (val * gain) >> 6 : 0x7f - (((0x7f - val) * (0x80 - gain)) >> 6);
}

/*
 * tisp_defog_update_reg_para2 + tisp_defog_write_reg_para2: the two 17 byte
 * tables T33_DEFOG_S_PAIR_A / _B scaled by their gain bytes into 7 bit
 * pairs, the 32 byte table T33_DEFOG_S_LUT_D scaled by its gain (128 =
 * 1.0), the three 32 byte 7 bit tables T33_DEFOG_S_LUT_A / _B / _C, the
 * control fields of 0x0a048 and the 0x0a220 byte.  Binary oracle with
 * t33_defog_init: tests/t33_binoracle/defoginit.conf.
 */
static inline void t33_defog_para2(const u8 *sec, u32 *l)
{
	u32 pair[T33_DEFOG_PAIRS], gain_a = sec[T33_DEFOG_S_PAIR_A_GAIN], gain_b = sec[T33_DEFOG_S_PAIR_B_GAIN], k;
	const u8 *pair_a = sec + T33_DEFOG_S_PAIR_A, *pair_b = sec + T33_DEFOG_S_PAIR_B, *in_d = sec + T33_DEFOG_S_LUT_D;
	u8 lut_d[T33_DEFOG_LUT_BYTES];

	for (k = 0; k < T33_DEFOG_PAIRS; k++)
		pair[k] = (t33_defog_scale7(pair_b[k], gain_b) & 0x7f) << 7 | (t33_defog_scale7(pair_a[k], gain_a) & 0x7f);
	for (k = 0; k < T33_DEFOG_LUT_BYTES; k++)
		lut_d[k] = (u8)(((in_d[k] * sec[T33_DEFOG_S_LUT_D_GAIN]) & 0x3fff) >> 7);
	T33_SW(l, T33_DEFOG_L_CTRL, (S8(T33_DEFOG_S_CTRL_8) & 0x3f) << 8 | (S8(T33_DEFOG_S_CTRL_16) & 0x3f) << 16 |
				    (S8(T33_DEFOG_S_CTRL_0) & 0x3f) | (S8(T33_DEFOG_S_CTRL_24) & 1) << 24);
	/* four groups of 8 words, 4 table bytes a word */
	for (k = 0; k < T33_DEFOG_LUT_BYTES / 4; k++) {
		T33_SW(l, T33_DEFOG_L_LUT_A + k, t33_defog_b4(sec + T33_DEFOG_S_LUT_A + 4 * k));
		T33_SW(l, T33_DEFOG_L_LUT_B + k, t33_defog_b4(sec + T33_DEFOG_S_LUT_B + 4 * k));
		T33_SW(l, T33_DEFOG_L_LUT_C + k, t33_defog_b4(sec + T33_DEFOG_S_LUT_C + 4 * k));
		T33_SW(l, T33_DEFOG_L_LUT_D + k, t33_defog_b4(lut_d + 4 * k));
	}
	/* eight words of two pairs and the last pair alone */
	for (k = 0; k < T33_DEFOG_PAIRS / 2; k++)
		T33_SW(l, T33_DEFOG_L_PAIR + k, (pair[2 * k + 1] & 0x3fff) << 16 | (pair[2 * k] & 0x3fff));
	T33_SW(l, T33_DEFOG_L_PAIR + T33_DEFOG_PAIRS / 2, pair[T33_DEFOG_PAIRS - 1] & 0x3fff);
	T33_SW(l, T33_DEFOG_L_A220, S8(T33_DEFOG_S_A220) & 0x1f);
	T33_SW(l, T33_DEFOG_L_ENABLE, 0xf);
}

/* tisp_defog_write_reg_para3 at init: 180 entries 0x80 0x80 0x80 0 */
static inline void t33_defog_para3(u32 *l)
{
	unsigned int k;

	T33_SW(l, 0x8e, 0);
	T33_SW(l, 0x90, 0x101);
	for (k = 0; k < 180; k++)
		T33_SW(l, 0x92 + k, 0x808080);
	T33_SW(l, 0x147, 0xb30102);
	T33_SW(l, 0x149, 1);
}

#undef S8
#undef S16

/* defog_count_weight35abc base tables (equal to the T40 module's) */
static const u16 t33_defog_w24_base[24] = {
	255, 521, 799, 1090, 1395, 1717, 2057, 2417, 2799, 3207, 3643, 4114,
	4624, 5180, 5792, 6471, 7237, 8111, 9133, 10359, 11896, 13953, 17075, 23792
};
static const u16 t33_defog_dist_base[63] = {
	133, 269, 407, 547, 689, 834, 982, 1132, 1285, 1440, 1599, 1761, 1926, 2094, 2266, 2442,
	2621, 2804, 2991, 3183, 3379, 3580, 3785, 3996, 4213, 4435, 4663, 4898, 5140, 5389, 5645, 5910,
	6183, 6465, 6758, 7061, 7375, 7702, 8042, 8397, 8767, 9155, 9562, 9989, 10440, 10916, 11421, 11959,
	12534, 13152, 13819, 14544, 15338, 16216, 17197, 18130, 19595, 21114, 22974, 25371, 28750, 34526, 40368
};

/* the section's weights are not for this size / zoom: defog_count_weight35abc needed */
static inline int t33_defog_weights_needed(const u8 *sec, u32 w, u32 h)
{
	return sec[T33_DEFOG_S_ZOOM] != 0x80 || t32_tp_le16(sec + T33_DEFOG_S_W) != w ||
	       t32_tp_le16(sec + T33_DEFOG_S_H) != h;
}

/* scratch bytes t33_defog_count_weight needs (13 maps of the cells) */
static inline u32 t33_defog_scratch_bytes(u32 w, u32 h)
{
	return 13U * ((h + T33_DEFOG_CELL_H / 2) / T33_DEFOG_CELL_H) * ((w + T33_DEFOG_CELL_W / 2) / T33_DEFOG_CELL_W);
}

static inline void t33_defog_put16(u8 *p, u16 v)
{
	p[0] = (u8)v;
	p[1] = (u8)(v >> 8);
}

/* defog_wei_interpcot: mean value per index, clipped to 31, non-decreasing */
static inline void t33_defog_wtab(u32 n, const u8 *idx, const u8 *val, u8 *out)
{
	u32 sum[32], cnt[32], i, v;

	memset(sum, 0, sizeof(sum));
	memset(cnt, 0, sizeof(cnt));
	for (i = 0; i < n; i++) {
		sum[idx[i] & 31] += val[i];
		cnt[idx[i] & 31]++;
	}
	for (i = 0; i < 32; i++) {
		v = cnt[i] ? (((cnt[i] >> 1) + sum[i]) / cnt[i]) & 0xff : 0;
		out[i] = v < 32 ? v : 31;
		if (i && out[i] < out[i - 1])
			out[i] = out[i - 1];
	}
}

/*
 * Keep an ascending table of n u16 inside its field: a top entry above max
 * becomes max and the entries below it (not entry 0) stay strictly increasing.
 */
static inline void t33_defog_cap(u8 *tab, u32 n, u32 max)
{
	u32 i, above;

	if (t32_tp_le16(tab + 2 * (n - 1)) <= max)
		return;
	t33_defog_put16(tab + 2 * (n - 1), (u16)max);
	for (i = n - 2; i > 0; i--) {
		above = t32_tp_le16(tab + 2 * (i + 1));
		if (t32_tp_le16(tab + 2 * i) < above)
			break;
		t33_defog_put16(tab + 2 * i, (u16)(above - 1));
	}
}

/*
 * defog_count_weight35abc (vendor 0x69244) on a writable copy of section 14:
 * the position weights T33_DEFOG_S_W24, _DIST and _WTAB for the size w x h
 * and the zoom; m = zeroed scratch of t33_defog_scratch_bytes(w, h).
 * Binary oracle: tests/t33_binoracle/defogcw.conf.
 */
static inline void t33_defog_weights(u8 *sec, u32 w, u32 h, u32 zoom, u8 *m)
{
	u32 rows = (h + T33_DEFOG_CELL_H / 2) / T33_DEFOG_CELL_H, cols = (w + T33_DEFOG_CELL_W / 2) / T33_DEFOG_CELL_W;
	u32 n = rows * cols, scale, i, j;
	static const u8 ref[8][2] = { { 0, 0 }, { 0, 1 }, { 0, 2 }, { 1, 0 }, { 1, 1 }, { 1, 2 }, { 2, 0 }, { 2, 1 } };
	u8 *w24 = sec + T33_DEFOG_S_W24, *dist31 = sec + T33_DEFOG_S_DIST, *wtab = sec + T33_DEFOG_S_WTAB;
	u16 dist[63];
	u8 *mm[8], *ix[5];
	int row, col, yy, xx;

	/* 1024 for 1920 x 1080 at zoom 0x80 */
	scale = ((h * w + 1012) / 2025 * zoom + 64) >> 7;
	for (i = 0; i < 24; i++)
		t33_defog_put16(w24 + 2 * i, (u16)((t33_defog_w24_base[i] * scale + (1 << 13)) >> 14));
	for (i = 0; i < 63; i++)
		dist[i] = (u16)((t33_defog_dist_base[i] * scale + (1 << 12)) >> 13);
	for (i = 0; i < 31; i++)
		t33_defog_put16(dist31 + 2 * i, dist[2 * i + 1]);
	t33_defog_cap(w24, 24, (1 << 13) - 1);
	t33_defog_cap(dist31, 31, (1 << 14) - 1);
	for (i = 0; i < 8; i++)
		mm[i] = m + i * n;
	for (i = 0; i < 5; i++)
		ix[i] = m + (8 + i) * n;
	/* distance class of each cell to eight reference points (half cells) */
	for (row = 0, yy = 5 * rows - 1; row < (int)rows; row++, yy -= 2) {
		int y2[3] = { yy * yy, (yy - 2 * (int)rows) * (yy - 2 * (int)rows),
			      (yy - 4 * (int)rows) * (yy - 4 * (int)rows) };

		for (col = 0, xx = 5 * cols - 1; col < (int)cols; col++, xx -= 2) {
			int x2[3] = { xx * xx, (xx - 2 * (int)cols) * (xx - 2 * (int)cols),
				      (xx - 4 * (int)cols) * (xx - 4 * (int)cols) };

			for (i = 0; i < 8; i++) {
				u32 d = (u32)(y2[ref[i][0]] + x2[ref[i][1]] + 32) >> 6;

				for (j = 0; j < 63; j++)
					if (d < dist[j]) {
						mm[i][row * cols + col] = (u8)(63 - j);
						break;
					}
			}
		}
	}
	for (i = 0; i < n; i++) {
		ix[0][i] = mm[4][i] >> 1;
		ix[1][i] = (mm[4][i] + mm[5][i]) >> 2;
		ix[2][i] = (mm[4][i] + mm[7][i]) >> 2;
		ix[3][i] = mm[5][i] >> 1;
		ix[4][i] = mm[7][i] >> 1;
	}
	t33_defog_wtab(n, ix[0], mm[0], wtab);
	t33_defog_wtab(n, ix[1], mm[1], wtab + 32);
	t33_defog_wtab(n, ix[2], mm[3], wtab + 2 * 32);
	t33_defog_wtab(n, ix[3], mm[2], wtab + 3 * 32);
	t33_defog_wtab(n, ix[4], mm[6], wtab + 4 * 32);
}

/* the weights for the section's own zoom; the section then names the size they are for */
static inline void t33_defog_count_weight(u8 *sec, u32 w, u32 h, u8 *m)
{
	t33_defog_weights(sec, w, h, sec[T33_DEFOG_S_ZOOM], m);
	t33_defog_put16(sec + T33_DEFOG_S_W, (u16)w);
	t33_defog_put16(sec + T33_DEFOG_S_H, (u16)h);
}

/*
 * Block init into list l (capacity cap words): sec section 14, w / h the
 * sensor size, dma the physical address of the statistics area
 * (T33_DEFOG_DMA_BYTES).  Returns the list length, -1 when the section's
 * weights are not for this size: when t33_defog_weights_needed, run
 * t33_defog_count_weight on a copy of the section first.
 */
static inline int t33_defog_init(const u8 *sec, u32 w, u32 h, u32 dma, u32 *l, u32 cap)
{
	u32 half_h = h >> 1, half_w = w >> 1;
	u32 rows = (half_h / T33_DEFOG_CELL_H) * 2, cols = (half_w / T33_DEFOG_CELL_W) * 2, n = (rows + 2) * (cols + 2);
	u32 size_class, k;
	int len;

	/* the zoom (T33_DEFOG_S_ZOOM) is the caller's: t33_defog_weights_needed */
	if (t32_tp_le16(sec + T33_DEFOG_S_W) != w || t32_tp_le16(sec + T33_DEFOG_S_H) != h)
		return -1;
	len = t33_rcfg_tmpl_init(l, cap, t33_defog_tmpl, ARRAY_SIZE(t33_defog_tmpl));
	if (len <= 0)
		return len;
	size_class = n > 0x2000 ? (n > 0x4000 ? (n > 0x8000 ? 3 : 2) : 1) : 0;
	for (k = 0; k < T33_DEFOG_STAT_AREAS; k++)
		T33_SW(l, T33_DEFOG_L_STAT0 + k, dma + k * (T33_DEFOG_DMA_BYTES / T33_DEFOG_STAT_AREAS));
	T33_SW(l, T33_DEFOG_L_GRID, (rows & 0xff) << 16 | (cols & 0xff));
	T33_SW(l, T33_DEFOG_L_REM, (half_h % T33_DEFOG_CELL_H) << 16 | (half_w % T33_DEFOG_CELL_W));
	T33_SW(l, T33_DEFOG_L_A04C, 0);
	T33_SW(l, T33_DEFOG_L_A204, 0);
	T33_SW(l, T33_DEFOG_L_SIZE_CLASS, size_class);
	T33_SW(l, T33_DEFOG_L_STAT_CTRL, 2);	/* the vendor stores 3 first, then 2 */
	T33_SW(l, T33_DEFOG_L_ENABLE, 3);
	t33_defog_para1(sec, l);
	t33_defog_para2(sec, l);
	t33_defog_para3(l);
	return len;
}

#endif /* TX_ISP_T33_DEFOG_H */
