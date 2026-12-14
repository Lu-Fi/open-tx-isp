/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) defect pixel correction (DPC, with CTR and CAC), module list
 * 2, IQ bin section 5 (604 bytes).
 *
 * tisp_dpc_init: tisp_dpc_bin_para_update, the gain interpolation, then
 * func_dpc_para_update, func_ctr_para_update, func_cac_para_update and the
 * slot stores.  Block state as the vendor's word array (0x2b0 bytes, see
 * tx_isp_t33_blk.h).  QEMU trace of the vendor module (openimp #388): list 2
 * word-equal.
 */
#ifndef TX_ISP_T33_DPC_H
#define TX_ISP_T33_DPC_H

#include "tx_isp_t33_blk.h"

#define T33_MOD_DPC		2
#define T33_SEC_DPC		5
#define T33_DPC_SEC_BYTES	604U
#define T33_DPC_WORDS		0xacU

static const struct t33_tcmd t33_dpc_tmpl[] = {
	{ 0x02010, 1, 0 }, { 0x02040, 9, 0 }, { 0x02074, 3, 0 }, { 0x02090, 6, 0 }, { 0x020b4, 1, 0 },
	{ 0x020c4, 3, 0 }, { 0x020e0, 3, 0 }, { 0x02170, 1, 0 }, { 0x02064, 2, 1 }, { 0x0206c, 2, 1 },
	{ 0x02080, 2, 1 }, { 0x02088, 2, 1 },
};

/* tisp_dpc_bin_para_update: { bits, section offset, word } */
static const struct t33_vmap t33_dpc_bin[] = {
	{ 8, 0x4, 0x0 }, { 8, 0x5, 0x1 }, { 8, 0x6, 0x2 }, { 8, 0x7, 0x3 },
	{ 8, 0x8, 0x4 }, { 8, 0x9, 0x5 }, { 8, 0xa, 0x6 }, { 8, 0xb, 0x7 },
	{ 8, 0xc, 0x8 }, { 8, 0xd, 0x9 }, { 8, 0x19, 0xb }, { 8, 0x1a, 0xc },
	{ 8, 0x1b, 0xd }, { 8, 0x1c, 0xe }, { 8, 0x1d, 0xf }, { 8, 0x1e, 0x10 },
	{ 8, 0x1f, 0x11 }, { 8, 0x1c2, 0x26 }, { 8, 0x1da, 0x28 }, { 8, 0x1f2, 0x2a },
	{ 8, 0x20a, 0x2c }, { 8, 0x20b, 0x2d }, { 8, 0x20c, 0x2e }, { 8, 0x23a, 0x31 },
	{ 8, 0x23b, 0x32 }, { 8, 0x23c, 0x33 }, { 8, 0x23d, 0x34 }, { 8, 0x23e, 0x35 },
	{ 8, 0x23f, 0x36 }, { 8, 0x240, 0x37 }, { 8, 0x241, 0x38 }, { 8, 0x242, 0x39 },
	{ 8, 0x243, 0x3a }, { 0x90, 0x244, 0x3b }, { 0x90, 0x246, 0x3c }, { 0x90, 0x248, 0x3d },
	{ 0x90, 0x24a, 0x3e }, { 0x90, 0x24c, 0x3f }, { 0x90, 0x24e, 0x40 }, { 16, 0x250, 0x41 },
	{ 16, 0x252, 0x42 }, { 8, 0x254, 0x43 }, { 8, 0x255, 0x44 }, { 16, 0x256, 0x45 },
	{ 8, 0x258, 0x46 },
};

/* tisp_simple_intp_uint8_t / _uint16_t of tisp_dpc_init */
static const struct t33_vmap t33_dpc_intp[] = {
	{ 8, 0xe, 0xa }, { 16, 0x20, 0x12 }, { 16, 0x36, 0x13 }, { 16, 0x4c, 0x14 },
	{ 16, 0x62, 0x15 }, { 8, 0x78, 0x16 }, { 8, 0x83, 0x17 }, { 16, 0x8e, 0x18 },
	{ 16, 0xa4, 0x19 }, { 16, 0xba, 0x1a }, { 16, 0xd0, 0x1b }, { 16, 0xe6, 0x1c },
	{ 16, 0xfc, 0x1d }, { 16, 0x112, 0x1e }, { 16, 0x128, 0x1f }, { 16, 0x13e, 0x20 },
	{ 16, 0x154, 0x21 }, { 16, 0x16a, 0x22 }, { 16, 0x180, 0x23 }, { 16, 0x196, 0x24 },
	{ 16, 0x1ac, 0x25 }, { 16, 0x1c4, 0x27 }, { 16, 0x1dc, 0x29 }, { 16, 0x1f4, 0x2b },
	{ 16, 0x20e, 0x2f }, { 16, 0x224, 0x30 },
};

/* func_dpc_para_update, func_ctr_para_update, func_cac_para_update copies */
static const struct t33_vcopy t33_dpc_copy[] = {
	{ 0x47, 0x0, 0, 0 }, { 0x48, 0x1, 0, 0 }, { 0x49, 0x2, 0, 0 }, { 0x4a, 0x3, 0, 0 },
	{ 0x4b, 0x4, 0, 0 }, { 0x4c, 0x5, 0, 0 }, { 0x4d, 0x6, 0, 0 }, { 0x4e, 0x7, 0, 0 },
	{ 0x4f, 0x8, 0, 0 }, { 0x50, 0x9, 0, 0 }, { 0x65, 0xb, 0, 0 }, { 0x66, 0xc, 0, 0 },
	{ 0x67, 0xd, 0, 0 }, { 0x68, 0xe, 0, 0 }, { 0x69, 0xf, 0, 0 }, { 0x6a, 0x10, 0, 0 },
	{ 0x79, 0x11, 0, 0 }, { 0x7a, 0x12, 0, 0 }, { 0x7b, 0x13, 0, 0 }, { 0x7e, 0x18, 0, 0 },
	{ 0x7f, 0x19, 0, 0 }, { 0x80, 0x1a, 0, 0 }, { 0x81, 0x1b, 0, 0 }, { 0x82, 0x1c, 0, 0 },
	{ 0x83, 0x1d, 0, 0 }, { 0x84, 0x1e, 0, 0 }, { 0x85, 0x1f, 0, 0 }, { 0x86, 0x22, 0, 0 },
	{ 0x87, 0x23, 0, 0 }, { 0x7c, 0x16, 0, 0 }, { 0x7d, 0x17, 0, 0 }, { 0x88, 0x26, 0, 0 },
	{ 0x89, 0x27, 0, 0 }, { 0x55, 0x51, 0, 0 }, { 0x56, 0x52, 0, 0 }, { 0x57, 0x53, 0, 0 },
	{ 0x58, 0x54, 0, 0 }, { 0x5c, 0x59, 0, 0 }, { 0x5d, 0x5a, 0, 0 }, { 0x5e, 0x5b, 0, 0 },
	{ 0x61, 0x5f, 0, 0 }, { 0x62, 0x60, 0, 0 }, { 0x64, 0x63, 0, 0 }, { 0x8a, 0x46, 0, 0 },
	{ 0x8c, 0x28, 0, 0 }, { 0x8d, 0x29, 0, 0 }, { 0x8e, 0x2a, 0, 0 }, { 0x8f, 0x2b, 0, 0 },
	{ 0x90, 0x2c, 0, 0 }, { 0x91, 0x2d, 0, 0 }, { 0x92, 0x2e, 0, 0 }, { 0x93, 0x2f, 0, 0 },
	{ 0x94, 0x30, 0, 0 }, { 0x95, 0x31, 0, 0 }, { 0x96, 0x32, 0, 0 }, { 0x97, 0x33, 0, 0 },
	{ 0x98, 0x34, 0, 0 }, { 0x99, 0x35, 0, 0 }, { 0x9a, 0x36, 0, 0 }, { 0x9b, 0x37, 0, 0 },
	{ 0x9c, 0x38, 0, 0 }, { 0x9d, 0x39, 0, 0 }, { 0x9e, 0x3a, 0, 0 }, { 0x9f, 0x3b, 0, 0 },
	{ 0xa0, 0x3c, 0, 0 }, { 0xa1, 0x3d, 0, 0 }, { 0xa2, 0x3e, 0, 0 }, { 0xa3, 0x3f, 0, 0 },
	{ 0xa4, 0x40, 0, 0 }, { 0xa5, 0x41, 0, 0 }, { 0xa6, 0x42, 0, 0 }, { 0xa7, 0x43, 0, 0 },
	{ 0xa8, 0x44, 0, 0 }, { 0xa9, 0x45, 0, 0 },
};

/*
 * dpcInfo block words t33_dpc_para reads and writes (u32 words of the
 * T33_DPC_WORDS state).  t33_dpc_bin / t33_dpc_intp fill the interpolated
 * threshold tables and the lower / upper range limits; t33_dpc_para combines
 * them into the seven range pairs whose low / high halves t33_dpc_store packs
 * into list words 10, 11, 36, 37, 39, 40 and 13, and into the correction
 * level enables (bits of list word 6).
 */
enum {
	T33_DPC_V_LEVEL		= 10,	/* correction level (section byte 0xe, 0..5) */
	T33_DPC_V_RANGE_LO	= 0x20,	/* lower range limit */
	T33_DPC_V_RANGE_HI	= 0x21,	/* upper range limit */
	T33_DPC_V_R0_LO_BASE	= 0x12,
	T33_DPC_V_R0_LO_OFF	= 0x14,
	T33_DPC_V_R0_HI_BASE	= 0x15,
	T33_DPC_V_R0_HI_OFF	= 0x13,
	T33_DPC_V_R1_LO_BASE	= 0x16,
	T33_DPC_V_R1_HI_BASE	= 0x17,
	T33_DPC_V_R2_LO_BASE	= 0x18,
	T33_DPC_V_R2_HI_BASE	= 0x19,
	T33_DPC_V_R3_LO_BASE	= 0x1a,
	T33_DPC_V_R3_HI_BASE	= 0x1b,
	T33_DPC_V_R4_LO_BASE	= 0x1c,
	T33_DPC_V_R4_HI_BASE	= 0x1d,
	T33_DPC_V_R5_LO_BASE	= 0x1e,
	T33_DPC_V_R5_HI_BASE	= 0x1f,
	T33_DPC_V_R6_LO_BASE	= 0x22,
	T33_DPC_V_R6_LO_OFF	= 0x24,
	T33_DPC_V_R6_HI_BASE	= 0x25,
	T33_DPC_V_R6_HI_OFF	= 0x23,
	T33_DPC_V_R0_LO		= 0x6b,	/* list word 10 low 12 bits */
	T33_DPC_V_R0_HI		= 0x6c,	/* list word 10 high 12 bits */
	T33_DPC_V_R1_LO		= 0x6d,	/* list word 11 low 8 bits */
	T33_DPC_V_R1_HI		= 0x6e,	/* list word 11 high 8 bits */
	T33_DPC_V_R2_LO		= 0x6f,	/* list word 36 low 12 bits */
	T33_DPC_V_R2_HI		= 0x70,	/* list word 36 high 12 bits */
	T33_DPC_V_R3_LO		= 0x71,	/* list word 37 low 12 bits */
	T33_DPC_V_R3_HI		= 0x72,	/* list word 37 high 12 bits */
	T33_DPC_V_R4_LO		= 0x73,	/* list word 39 low 12 bits */
	T33_DPC_V_R4_HI		= 0x74,	/* list word 39 high 12 bits */
	T33_DPC_V_R5_LO		= 0x75,	/* list word 40 low 12 bits */
	T33_DPC_V_R5_HI		= 0x76,	/* list word 40 high 12 bits */
	T33_DPC_V_R6_LO		= 0x77,	/* list word 13 low 12 bits */
	T33_DPC_V_R6_HI		= 0x78,	/* list word 13 high 12 bits */
	T33_DPC_V_EN_L1		= 0x51,	/* list word 6 bit 0, at level >= 1 */
	T33_DPC_V_EN_L2		= 0x52,	/* bit 1, at level >= 2 */
	T33_DPC_V_EN_L3		= 0x53,	/* bit 2, at level >= 3 */
	T33_DPC_V_EN_L4		= 0x54,	/* bit 3, at level >= 4 */
	T33_DPC_V_EN_L2B	= 0x59,	/* bit 4, at level >= 2 */
	T33_DPC_V_EN_L3B	= 0x5a,	/* bit 5, at level >= 3 */
	T33_DPC_V_EN_L4B	= 0x5b,	/* bit 6, at level >= 4 */
	T33_DPC_V_EN_L3C	= 0x5f,	/* bit 8, at level >= 3 */
	T33_DPC_V_EN_L4C	= 0x60,	/* bit 9, at level >= 4 */
	T33_DPC_V_EN_L4D	= 0x63,	/* bit 12, at level >= 4 */
	T33_DPC_V_RANGE_BIAS	= 0x8b,	/* fixed 0x200 */
};

/* func_dpc_para_update: range limits and the correction level enables */
static inline void t33_dpc_para(u32 *v)
{
	u32 limit_lo = v[T33_DPC_V_RANGE_LO], limit_hi = v[T33_DPC_V_RANGE_HI];
	u32 level = v[T33_DPC_V_LEVEL];

	v[T33_DPC_V_R3_HI] = v[T33_DPC_V_R3_HI_BASE] - limit_lo;
	v[T33_DPC_V_R5_HI] = v[T33_DPC_V_R5_HI_BASE] + limit_hi;
	v[T33_DPC_V_R1_HI] = v[T33_DPC_V_R1_HI_BASE] + limit_hi;
	v[T33_DPC_V_R0_LO] = v[T33_DPC_V_R0_LO_BASE] - v[T33_DPC_V_R0_LO_OFF];
	v[T33_DPC_V_R1_LO] = v[T33_DPC_V_R1_LO_BASE] - limit_lo;
	v[T33_DPC_V_R2_LO] = v[T33_DPC_V_R2_LO_BASE] - limit_lo;
	v[T33_DPC_V_R2_HI] = v[T33_DPC_V_R2_HI_BASE] - limit_lo;
	v[T33_DPC_V_R3_LO] = v[T33_DPC_V_R3_LO_BASE] - limit_lo;
	v[T33_DPC_V_R4_LO] = v[T33_DPC_V_R4_LO_BASE] + limit_hi;
	v[T33_DPC_V_R4_HI] = v[T33_DPC_V_R4_HI_BASE] + limit_hi;
	v[T33_DPC_V_R5_LO] = v[T33_DPC_V_R5_LO_BASE] + limit_hi;
	v[T33_DPC_V_R0_HI] = v[T33_DPC_V_R0_HI_BASE] + v[T33_DPC_V_R0_HI_OFF];
	v[T33_DPC_V_R6_LO] = v[T33_DPC_V_R6_LO_BASE] - v[T33_DPC_V_R6_LO_OFF];
	v[T33_DPC_V_R6_HI] = v[T33_DPC_V_R6_HI_BASE] + v[T33_DPC_V_R6_HI_OFF];
	/* level 0..4 enables (bits 0..3, 4..6, 8, 9, 12 of list word 6) */
	v[T33_DPC_V_EN_L1] = level >= 1;
	v[T33_DPC_V_EN_L2] = level >= 2;
	v[T33_DPC_V_EN_L3] = level >= 3;
	v[T33_DPC_V_EN_L4] = level >= 4;
	v[T33_DPC_V_EN_L2B] = level >= 2;
	v[T33_DPC_V_EN_L3B] = level >= 3;
	v[T33_DPC_V_EN_L4B] = level >= 4;
	v[T33_DPC_V_EN_L3C] = level >= 3;
	v[T33_DPC_V_EN_L4C] = level >= 4;
	v[T33_DPC_V_EN_L4D] = level >= 4;
	v[T33_DPC_V_RANGE_BIAS] = 0x200;
}

/* tisp_dpc_init list stores (slots of t33_dpc_tmpl) */
static inline void t33_dpc_store(const u32 *v, u32 *l)
{
	T33_SW(l, 6, ((v[0x52] & 1) << 1) | ((v[0x53] & 1) << 2) | (v[0x51] & 1) | ((v[0x54] & 1) << 3) | ((v[0x59] & 1) << 4) | ((v[0x5a] & 1) << 5) | ((v[0x5b] & 1) << 6) | ((v[0x5f] & 1) << 8) | ((v[0x60] & 1) << 9) | ((v[0x63] & 1) << 0xc) | ((v[0x55] & 1) << 0x10) | ((v[0x56] & 1) << 0x11) | ((v[0x57] & 1) << 0x12) | ((v[0x58] & 1) << 0x13) | ((v[0x5c] & 1) << 0x14) | ((v[0x5d] & 1) << 0x15) | ((v[0x5e] & 1) << 0x16) | ((v[0x61] & 1) << 0x18) | ((v[0x62] & 1) << 0x19) | ((v[0x64] & 1) << 0x1c));
	T33_SW(l, 10, ((v[0x6c] & 0xfff) << 0x10) | (v[0x6b] & 0xfff));
	T33_SW(l, 11, ((v[0x6e] & 0xff) << 8) | (v[0x6d] & 0xff));
	T33_SW(l, 36, ((v[0x70] & 0xfff) << 0x10) | (v[0x6f] & 0xfff));
	T33_SW(l, 37, ((v[0x72] & 0xfff) << 0x10) | (v[0x71] & 0xfff));
	T33_SW(l, 39, ((v[0x74] & 0xfff) << 0x10) | (v[0x73] & 0xfff));
	T33_SW(l, 40, ((v[0x76] & 0xfff) << 0x10) | (v[0x75] & 0xfff));
	T33_SW(l, 13, ((v[0x78] & 0xfff) << 0x10) | (v[0x77] & 0xfff));
	T33_SW(l, 14, ((v[0x7b] & 0xfff) << 0x10) | (v[0x7a] & 0xfff));
	T33_SW(l, 15, ((v[0x7d] & 0xff) << 8) | (v[0x7c] & 0xff));
	T33_SW(l, 42, ((v[0x7f] & 0xfff) << 0x10) | (v[0x7e] & 0xfff));
	T33_SW(l, 43, ((v[0x81] & 0xfff) << 0x10) | (v[0x80] & 0xfff));
	T33_SW(l, 45, ((v[0x83] & 0xfff) << 0x10) | (v[0x82] & 0xfff));
	T33_SW(l, 46, ((v[0x85] & 0xfff) << 0x10) | (v[0x84] & 0xfff));
	T33_SW(l, 17, ((v[0x87] & 0xfff) << 0x10) | (v[0x86] & 0xfff));
	T33_SW(l, 18, ((v[0x8d] & 0x1ff) << 0x10) | (v[0x8c] & 1));
	T33_SW(l, 19, ((v[0x90] & 3) << 8) | ((v[0x8f] & 0xfff) << 0x10) | (v[0x8e] & 1));
	T33_SW(l, 21, ((v[0x94] & 0xfff) << 0x10) | (v[0x93] & 0xfff));
	T33_SW(l, 34, ((v[0x89] & 0x1ff) << 0x10) | (v[0x88] & 3));
	T33_SW(l, 3, ((v[0x4a] & 1) << 8) | ((v[0x4b] & 1) << 0xc) | (v[0x48] & 1) | ((v[0x8a] & 0x7ff) << 0x10));
	T33_SW(l, 4, ((v[0x4c] & 0x1f) << 8) | ((v[0x6a] & 0x3f) << 0x10) | (v[0x49] & 0x1f) | ((v[0x79] & 0x3f) << 0x18));
	T33_SW(l, 5, ((v[0x4e] & 1) << 8) | ((v[0x4f] & 1) << 0x10) | (v[0x4d] & 1) | ((v[0x50] & 3) << 0x18));
	T33_SW(l, 8, ((v[0x66] & 3) << 4) | ((v[0x67] & 3) << 8) | (v[0x65] & 3));
	T33_SW(l, 9, ((v[0x69] & 3) << 4) | (v[0x68] & 3));
	T33_SW(l, 18, ((v[0x8d] & 0x1ff) << 0x10) | (v[0x8c] & 1));
	T33_SW(l, 19, ((v[0x90] & 3) << 8) | ((v[0x8f] & 0xfff) << 0x10) | (v[0x8e] & 1));
	T33_SW(l, 20, ((v[0x92] & 3) << 8) | ((v[0x95] & 0x3f) << 0x10) | (v[0x91] & 3));
	T33_SW(l, 22, (v[0x96] & 0xff) | (v[0x99] << 0x18) | ((v[0x97] & 0xff) << 8) | ((v[0x98] & 0xff) << 0x10));
	T33_SW(l, 24, ((v[0x9b] & 0x3f) << 8) | ((v[0x9c] & 0x3f) << 0x10) | (v[0x9a] & 0x3f) | ((v[0x9d] & 0x3f) << 0x18));
	T33_SW(l, 26, v[0x47] & 7);
	T33_SW(l, 27, ((v[0x9f] & 0x1ff) << 4) | ((v[0xa0] & 0x1ff) << 0x10) | (v[0x9e] & 1));
	T33_SW(l, 28, ((v[0xa2] & 0x1ff) << 0xc) | (v[0xa1] & 0x1ff));
	T33_SW(l, 30, ((v[0xa4] & 0x1ff) << 0xc) | (v[0xa3] & 0x1ff));
	T33_SW(l, 31, ((v[0xa6] & 0x7ff) << 0xc) | ((v[0xa7] & 0x1f) << 0x18) | (v[0xa5] & 0xfff));
	T33_SW(l, 32, ((v[0xa9] & 0xfff) << 8) | (v[0xa8] & 0x1f));
	T33_SW(l, 34, ((v[0x89] & 0x1ff) << 0x10) | (v[0x88] & 3));
	T33_SW(l, 1, 1);
}

/*
 * tisp_dpc_init at gain (16.16) into list l (capacity cap words);
 * v: T33_DPC_WORDS words of block state.  Returns the list length.
 */
static inline int t33_dpc_init(const u8 *sec, u32 gain, u32 *v, u32 *l, u32 cap)
{
	int len = t33_rcfg_tmpl_init(l, cap, t33_dpc_tmpl, ARRAY_SIZE(t33_dpc_tmpl));
	unsigned int k;

	for (k = 0; k < T33_DPC_WORDS; k++)
		v[k] = 0;
	t33_vb_bin(v, sec, t33_dpc_bin, ARRAY_SIZE(t33_dpc_bin));
	t33_vb_intp(v, sec, gain, t33_dpc_intp, ARRAY_SIZE(t33_dpc_intp));
	t33_dpc_para(v);
	t33_vb_copy(v, t33_dpc_copy, ARRAY_SIZE(t33_dpc_copy));
	if (len > 0)
		t33_dpc_store(v, l);
	return len;
}

#endif /* TX_ISP_T33_DPC_H */
