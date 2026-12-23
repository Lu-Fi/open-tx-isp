/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) DPC / CTR / CAC block parameter updates on the vendor's dpcInfo layout (openimp #99 group 13c):
 * tisp_dpc_bin_para_update, func_dpc_para_update, func_ctr_para_update and func_cac_para_update, each on the
 * 0x2b0-byte word array v (dpcInfo[ch]).  Word 0xaa holds the IQ section (604 bytes; the vendor: tparamsP +
 * 0x3e2c), word 0xab the 16.16 total gain.  tisp_dpc_init, tisp_dpc_l_gain_update and tisp_dpc_switch_para
 * call them in this order: bin, (gain interpolations), dpc, ctr, cac.
 * Oracle block dpcpar (tests/t33_binoracle/dpcpar.conf): the whole block equal to the vendor's.
 */
#ifndef TX_ISP_T33_DPCPAR_H
#define TX_ISP_T33_DPCPAR_H

#include "tx_isp_t33_blk.h"

#define T33_DPC_SEC_WORD	0xaaU
#define T33_DPC_GAIN_WORD	0xabU

#define T33_DPC_SEC_CFG		0x4	/* 10 enable / mode bytes -> words 0x0..0x9 */
#define T33_DPC_SEC_MODE	0x19	/* 7 CTR / CAC mode bytes -> words 0xb..0x11 */
#define T33_DPC_SEC_LIMIT0	0x1c2	/* limit byte -> word 0x26, the low field of the 0x1c4 pair */
#define T33_DPC_SEC_LIMIT1	0x1da	/* limit byte -> word 0x28, the low field of the 0x1dc pair */
#define T33_DPC_SEC_LIMIT2	0x1f2	/* limit byte -> word 0x2a, the low field of the 0x1f4 pair */
#define T33_DPC_SEC_CTR_CFG	0x20a	/* 3 CTR mode bytes -> words 0x2c..0x2e */
#define T33_DPC_SEC_CAC_CFG	0x23a	/* 10 CAC bytes -> words 0x31..0x3a */
#define T33_DPC_SEC_CAC_KNEE	0x244	/* 6 s16 CAC knee values -> words 0x3b..0x40 */
#define T33_DPC_SEC_CAC_TAIL	0x250	/* u16, u16, 2 bytes, u16, byte -> words 0x41..0x46 */

#define T33_DPC_W_CFG		0x0
#define T33_DPC_W_MODE		0xb
#define T33_DPC_W_LIMIT0	0x26
#define T33_DPC_W_LIMIT1	0x28
#define T33_DPC_W_LIMIT2	0x2a
#define T33_DPC_W_CTR_CFG	0x2c
#define T33_DPC_W_CAC_CFG	0x31
#define T33_DPC_W_CAC_KNEE	0x3b
#define T33_DPC_W_CAC_TAIL	0x41

/*
 * tisp_dpc_bin_para_update: the section's enable / mode bytes and the CTR / CAC words (bytes, s16, u16).
 * The destination words are the dpcInfo block words the DPC / CTR / CAC parameter updates consume
 * (the same mapping as the t33_dpc_bin table of tx_isp_t33_dpc.h).
 */
static inline void t33_dpc_bin_para_v(u32 *v)
{
	const u8 *s = (const u8 *)(unsigned long)v[T33_DPC_SEC_WORD];
	unsigned int k;

	for (k = 0; k < 10; k++)
		v[T33_DPC_W_CFG + k] = s[T33_DPC_SEC_CFG + k];
	for (k = 0; k < 7; k++)
		v[T33_DPC_W_MODE + k] = s[T33_DPC_SEC_MODE + k];
	v[T33_DPC_W_LIMIT0] = s[T33_DPC_SEC_LIMIT0];
	v[T33_DPC_W_LIMIT1] = s[T33_DPC_SEC_LIMIT1];
	v[T33_DPC_W_LIMIT2] = s[T33_DPC_SEC_LIMIT2];
	v[T33_DPC_W_CTR_CFG] = s[T33_DPC_SEC_CTR_CFG];
	v[T33_DPC_W_CTR_CFG + 1] = s[T33_DPC_SEC_CTR_CFG + 1];
	v[T33_DPC_W_CTR_CFG + 2] = s[T33_DPC_SEC_CTR_CFG + 2];
	for (k = 0; k < 10; k++)
		v[T33_DPC_W_CAC_CFG + k] = s[T33_DPC_SEC_CAC_CFG + k];
	for (k = 0; k < 6; k++)
		v[T33_DPC_W_CAC_KNEE + k] = (u32)(int)(s16)(s[T33_DPC_SEC_CAC_KNEE + 2 * k] |
							  s[T33_DPC_SEC_CAC_KNEE + 1 + 2 * k] << 8);
	v[T33_DPC_W_CAC_TAIL] = s[T33_DPC_SEC_CAC_TAIL] | s[T33_DPC_SEC_CAC_TAIL + 1] << 8;
	v[T33_DPC_W_CAC_TAIL + 1] = s[T33_DPC_SEC_CAC_TAIL + 2] | s[T33_DPC_SEC_CAC_TAIL + 3] << 8;
	v[T33_DPC_W_CAC_TAIL + 2] = s[T33_DPC_SEC_CAC_TAIL + 4];
	v[T33_DPC_W_CAC_TAIL + 3] = s[T33_DPC_SEC_CAC_TAIL + 5];
	v[T33_DPC_W_CAC_TAIL + 4] = s[T33_DPC_SEC_CAC_TAIL + 6] | s[T33_DPC_SEC_CAC_TAIL + 7] << 8;
	v[T33_DPC_W_CAC_TAIL + 5] = s[T33_DPC_SEC_CAC_TAIL + 8];
}

/*
 * dpcInfo block words t33_dpc_para_v reads and writes: the same vendor layout
 * as the T33_DPC_V_* words of t33_dpc_para in tx_isp_t33_dpc.h.  The bin copy
 * and gain interpolation fill the threshold words; this combines them into
 * the seven range pairs and the correction level enables (with their packing
 * copies) that tisp_dpc_store packs into list words 3..13, 36..40.
 */
enum {
	T33_DPC_W_LEVEL = 10,           /* correction level (section byte 0xe, 0..5) */
	T33_DPC_W_RANGE_LO = 0x20,      /* lower range limit */
	T33_DPC_W_RANGE_HI = 0x21,      /* upper range limit */
	T33_DPC_W_R0_LO_BASE = 0x12,
	T33_DPC_W_R0_LO_OFF = 0x14,
	T33_DPC_W_R0_HI_BASE = 0x15,
	T33_DPC_W_R0_HI_OFF = 0x13,
	T33_DPC_W_R1_LO_BASE = 0x16,
	T33_DPC_W_R1_HI_BASE = 0x17,
	T33_DPC_W_R2_LO_BASE = 0x18,
	T33_DPC_W_R2_HI_BASE = 0x19,
	T33_DPC_W_R3_LO_BASE = 0x1a,
	T33_DPC_W_R3_HI_BASE = 0x1b,
	T33_DPC_W_R4_LO_BASE = 0x1c,
	T33_DPC_W_R4_HI_BASE = 0x1d,
	T33_DPC_W_R5_LO_BASE = 0x1e,
	T33_DPC_W_R5_HI_BASE = 0x1f,
	T33_DPC_W_R6_LO_BASE = 0x22,
	T33_DPC_W_R6_LO_OFF = 0x24,
	T33_DPC_W_R6_HI_BASE = 0x25,
	T33_DPC_W_R6_HI_OFF = 0x23,
	T33_DPC_W_R0_LO = 0x6b,         /* list word 10 low 12 bits */
	T33_DPC_W_R0_HI = 0x6c,         /* list word 10 high 12 bits */
	T33_DPC_W_R1_LO = 0x6d,         /* list word 11 low 8 bits */
	T33_DPC_W_R1_HI = 0x6e,         /* list word 11 high 8 bits */
	T33_DPC_W_R2_LO = 0x6f,         /* list word 36 low 12 bits */
	T33_DPC_W_R2_HI = 0x70,         /* list word 36 high 12 bits */
	T33_DPC_W_R3_LO = 0x71,         /* list word 37 low 12 bits */
	T33_DPC_W_R3_HI = 0x72,         /* list word 37 high 12 bits */
	T33_DPC_W_R4_LO = 0x73,         /* list word 39 low 12 bits */
	T33_DPC_W_R4_HI = 0x74,         /* list word 39 high 12 bits */
	T33_DPC_W_R5_LO = 0x75,         /* list word 40 low 12 bits */
	T33_DPC_W_R5_HI = 0x76,         /* list word 40 high 12 bits */
	T33_DPC_W_R6_LO = 0x77,         /* list word 13 low 12 bits */
	T33_DPC_W_R6_HI = 0x78,         /* list word 13 high 12 bits */
	T33_DPC_W_EN_L1 = 0x51,         /* list word 6 bit 0, at level >= 1 */
	T33_DPC_W_EN_L2 = 0x52,         /* bit 1, at level >= 2 */
	T33_DPC_W_EN_L3 = 0x53,         /* bit 2, at level >= 3 */
	T33_DPC_W_EN_L4 = 0x54,         /* bit 3, at level >= 4 */
	T33_DPC_W_EN_L2B = 0x59,        /* bit 4, at level >= 2 */
	T33_DPC_W_EN_L3B = 0x5a,        /* bit 5, at level >= 3 */
	T33_DPC_W_EN_L4B = 0x5b,        /* bit 6, at level >= 4 */
	T33_DPC_W_EN_L3C = 0x5f,        /* bit 8, at level >= 3 */
	T33_DPC_W_EN_L4C = 0x60,        /* bit 9, at level >= 4 */
	T33_DPC_W_EN_L4D = 0x63,        /* bit 12, at level >= 4 */
	T33_DPC_W_EN_L1_COPY = 0x55,    /* packing copies of the enables */
	T33_DPC_W_EN_L2_COPY = 0x56,
	T33_DPC_W_EN_L3_COPY = 0x57,
	T33_DPC_W_EN_L4_COPY = 0x58,
	T33_DPC_W_EN_L2B_COPY = 0x5c,
	T33_DPC_W_EN_L3B_COPY = 0x5d,
	T33_DPC_W_EN_L4B_COPY = 0x5e,
	T33_DPC_W_EN_L3C_COPY = 0x61,
	T33_DPC_W_EN_L4C_COPY = 0x62,
	T33_DPC_W_EN_L4D_COPY = 0x64,
	T33_DPC_W_CAC_TAIL_COPY = 0x8a, /* list word 3 high 11 bits (copy of word 0x46) */
	T33_DPC_W_RANGE_BIAS = 0x8b,    /* fixed 0x200 */
	/* the packing copies of the config / mode / threshold / limit words */
	T33_DPC_W_LIMIT0_HI = 0x27,     /* high word of the limit pair at 0x26 */
	T33_DPC_W_CFG_COPY = 0x47,      /* copies of the 10 cfg words 0x0..0x9 */
	T33_DPC_W_MODE_COPY = 0x65,     /* copies of mode words 0xb..0x10 */
	T33_DPC_W_MODE_LAST_COPY = 0x79,/* copy of mode word 0x11 */
	T33_DPC_W_R0_LO_BASE_COPY = 0x7a,
	T33_DPC_W_R0_HI_OFF_COPY = 0x7b,
	T33_DPC_W_R1_LO_BASE_COPY = 0x7c,
	T33_DPC_W_R1_HI_BASE_COPY = 0x7d,
	T33_DPC_W_R2_LO_BASE_COPY = 0x7e,
	T33_DPC_W_R2_HI_BASE_COPY = 0x7f,
	T33_DPC_W_R3_LO_BASE_COPY = 0x80,
	T33_DPC_W_R3_HI_BASE_COPY = 0x81,
	T33_DPC_W_R4_LO_BASE_COPY = 0x82,
	T33_DPC_W_R4_HI_BASE_COPY = 0x83,
	T33_DPC_W_R5_LO_BASE_COPY = 0x84,
	T33_DPC_W_R5_HI_BASE_COPY = 0x85,
	T33_DPC_W_R6_LO_BASE_COPY = 0x86,
	T33_DPC_W_R6_HI_OFF_COPY = 0x87,
	T33_DPC_W_LIMIT0_COPY = 0x88,
	T33_DPC_W_LIMIT0_HI_COPY = 0x89,
	T33_DPC_W_CTR_SRC = 0x28,       /* 18 CTR words 0x28..0x39 */
	T33_DPC_W_CAC_SRC = 0x3a,       /* 12 CAC words 0x3a..0x45 */
	T33_DPC_W_CTR_WORD = 0x8c,      /* 18 CTR copies 0x28..0x39 -> 0x8c..0x9d */
	T33_DPC_W_CAC_WORD = 0x9e,      /* 12 CAC copies 0x3a..0x45 -> 0x9e..0xa9 */
};

/* func_dpc_para_update: the DPC copies, range limits and the correction level enables */
static inline void t33_dpc_para_v(u32 *v)
{
	/* { copy word, source word }, in the vendor's order */
	static const u8 cp[][2] = {
		{ T33_DPC_W_CFG_COPY + 0, T33_DPC_W_CFG + 0 }, { T33_DPC_W_CFG_COPY + 1, T33_DPC_W_CFG + 1 },
		{ T33_DPC_W_CFG_COPY + 2, T33_DPC_W_CFG + 2 }, { T33_DPC_W_CFG_COPY + 3, T33_DPC_W_CFG + 3 },
		{ T33_DPC_W_CFG_COPY + 4, T33_DPC_W_CFG + 4 }, { T33_DPC_W_CFG_COPY + 5, T33_DPC_W_CFG + 5 },
		{ T33_DPC_W_CFG_COPY + 6, T33_DPC_W_CFG + 6 }, { T33_DPC_W_CFG_COPY + 7, T33_DPC_W_CFG + 7 },
		{ T33_DPC_W_CFG_COPY + 8, T33_DPC_W_CFG + 8 }, { T33_DPC_W_CFG_COPY + 9, T33_DPC_W_CFG + 9 },
		{ T33_DPC_W_MODE_COPY + 0, T33_DPC_W_MODE + 0 }, { T33_DPC_W_MODE_COPY + 1, T33_DPC_W_MODE + 1 },
		{ T33_DPC_W_MODE_COPY + 2, T33_DPC_W_MODE + 2 }, { T33_DPC_W_MODE_COPY + 3, T33_DPC_W_MODE + 3 },
		{ T33_DPC_W_MODE_COPY + 4, T33_DPC_W_MODE + 4 }, { T33_DPC_W_MODE_COPY + 5, T33_DPC_W_MODE + 5 },
		{ T33_DPC_W_MODE_LAST_COPY, T33_DPC_W_MODE + 6 },
		{ T33_DPC_W_R0_LO_BASE_COPY, T33_DPC_W_R0_LO_BASE }, { T33_DPC_W_R0_HI_OFF_COPY, T33_DPC_W_R0_HI_OFF },
		{ T33_DPC_W_R2_LO_BASE_COPY, T33_DPC_W_R2_LO_BASE }, { T33_DPC_W_R2_HI_BASE_COPY, T33_DPC_W_R2_HI_BASE },
		{ T33_DPC_W_R3_LO_BASE_COPY, T33_DPC_W_R3_LO_BASE }, { T33_DPC_W_R3_HI_BASE_COPY, T33_DPC_W_R3_HI_BASE },
		{ T33_DPC_W_R4_LO_BASE_COPY, T33_DPC_W_R4_LO_BASE }, { T33_DPC_W_R4_HI_BASE_COPY, T33_DPC_W_R4_HI_BASE },
		{ T33_DPC_W_R5_LO_BASE_COPY, T33_DPC_W_R5_LO_BASE }, { T33_DPC_W_R5_HI_BASE_COPY, T33_DPC_W_R5_HI_BASE },
		{ T33_DPC_W_R6_LO_BASE_COPY, T33_DPC_W_R6_LO_BASE }, { T33_DPC_W_R6_HI_OFF_COPY, T33_DPC_W_R6_HI_OFF },
		{ T33_DPC_W_R1_LO_BASE_COPY, T33_DPC_W_R1_LO_BASE }, { T33_DPC_W_R1_HI_BASE_COPY, T33_DPC_W_R1_HI_BASE },
		{ T33_DPC_W_LIMIT0_COPY, T33_DPC_W_LIMIT0 },
		{ T33_DPC_W_LIMIT0_HI_COPY, T33_DPC_W_LIMIT0_HI },
	};
	u32 limit_lo, limit_hi, lvl;
	unsigned int k;

	for (k = 0; k < ARRAY_SIZE(cp); k++)
		v[cp[k][0]] = v[cp[k][1]];
	limit_lo = v[T33_DPC_W_RANGE_LO];
	limit_hi = v[T33_DPC_W_RANGE_HI];
	v[T33_DPC_W_R3_HI] = v[T33_DPC_W_R3_HI_BASE] - limit_lo;
	v[T33_DPC_W_R5_HI] = v[T33_DPC_W_R5_HI_BASE] + limit_hi;
	v[T33_DPC_W_R1_HI] = v[T33_DPC_W_R1_HI_BASE] + limit_hi;
	v[T33_DPC_W_R0_LO] = v[T33_DPC_W_R0_LO_BASE] - v[T33_DPC_W_R0_LO_OFF];
	v[T33_DPC_W_R1_LO] = v[T33_DPC_W_R1_LO_BASE] - limit_lo;
	lvl = v[T33_DPC_W_LEVEL];
	v[T33_DPC_W_R2_LO] = v[T33_DPC_W_R2_LO_BASE] - limit_lo;
	v[T33_DPC_W_R2_HI] = v[T33_DPC_W_R2_HI_BASE] - limit_lo;
	v[T33_DPC_W_R3_LO] = v[T33_DPC_W_R3_LO_BASE] - limit_lo;
	v[T33_DPC_W_R4_LO] = v[T33_DPC_W_R4_LO_BASE] + limit_hi;
	v[T33_DPC_W_R4_HI] = v[T33_DPC_W_R4_HI_BASE] + limit_hi;
	v[T33_DPC_W_R5_LO] = v[T33_DPC_W_R5_LO_BASE] + limit_hi;
	v[T33_DPC_W_R0_HI] = v[T33_DPC_W_R0_HI_BASE] + v[T33_DPC_W_R0_HI_OFF];
	v[T33_DPC_W_R6_LO] = v[T33_DPC_W_R6_LO_BASE] - v[T33_DPC_W_R6_LO_OFF];
	v[T33_DPC_W_R6_HI] = v[T33_DPC_W_R6_HI_BASE] + v[T33_DPC_W_R6_HI_OFF];
	/* level 0 none, 1 .. 3 more of the enables, every other value all of them */
	v[T33_DPC_W_EN_L1] = lvl != 0;
	v[T33_DPC_W_EN_L2] = lvl != 0 && lvl != 1;
	v[T33_DPC_W_EN_L3] = lvl != 0 && lvl != 1 && lvl != 2;
	v[T33_DPC_W_EN_L4] = lvl != 0 && lvl != 1 && lvl != 2 && lvl != 3;
	v[T33_DPC_W_EN_L2B] = lvl != 0 && lvl != 1;
	v[T33_DPC_W_EN_L3B] = lvl != 0 && lvl != 1 && lvl != 2;
	v[T33_DPC_W_EN_L4B] = v[T33_DPC_W_EN_L4];
	v[T33_DPC_W_EN_L3C] = v[T33_DPC_W_EN_L3B];
	v[T33_DPC_W_EN_L4C] = v[T33_DPC_W_EN_L4];
	v[T33_DPC_W_EN_L4D] = v[T33_DPC_W_EN_L4];
	v[T33_DPC_W_EN_L1_COPY] = v[T33_DPC_W_EN_L1];
	v[T33_DPC_W_EN_L2_COPY] = v[T33_DPC_W_EN_L2];
	v[T33_DPC_W_EN_L3_COPY] = v[T33_DPC_W_EN_L3];
	v[T33_DPC_W_EN_L4_COPY] = v[T33_DPC_W_EN_L4];
	v[T33_DPC_W_EN_L2B_COPY] = v[T33_DPC_W_EN_L2B];
	v[T33_DPC_W_EN_L3B_COPY] = v[T33_DPC_W_EN_L3B];
	v[T33_DPC_W_EN_L4B_COPY] = v[T33_DPC_W_EN_L4B];
	v[T33_DPC_W_EN_L3C_COPY] = v[T33_DPC_W_EN_L3C];
	v[T33_DPC_W_EN_L4C_COPY] = v[T33_DPC_W_EN_L4C];
	v[T33_DPC_W_EN_L4D_COPY] = v[T33_DPC_W_EN_L4D];
	v[T33_DPC_W_CAC_TAIL_COPY] = v[T33_DPC_W_CAC_TAIL + 5];
	v[T33_DPC_W_RANGE_BIAS] = 0x200;
}

/* func_ctr_para_update: words 0x28..0x39 into 0x8c..0x9d */
static inline void t33_ctr_para_v(u32 *v)
{
	unsigned int k;

	for (k = 0; k < 18; k++)
		v[T33_DPC_W_CTR_WORD + k] = v[T33_DPC_W_CTR_SRC + k];
}

/* func_cac_para_update: words 0x3a..0x45 into 0x9e..0xa9 */
static inline void t33_cac_para_v(u32 *v)
{
	unsigned int k;

	for (k = 0; k < 12; k++)
		v[T33_DPC_W_CAC_WORD + k] = v[T33_DPC_W_CAC_SRC + k];
}

#endif /* TX_ISP_T33_DPCPAR_H */
