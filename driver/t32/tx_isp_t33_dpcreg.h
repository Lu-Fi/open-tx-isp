/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) DPC / CTR / CAC register writer: the 37 slot / register stores
 * of tisp_dpc_init (tisp_reg_write_t33: slot in list mode, register
 * otherwise) from the dpcInfo block words named in tx_isp_t33_dpcpar.h.
 * Used by the kernel init (tx_isp_t33_i9G.h, oracle block i9G) and by the
 * host list model (t33_dpc_store in tx_isp_t33_dpc.h).
 */
#ifndef TX_ISP_T33_DPCREG_H
#define TX_ISP_T33_DPCREG_H

#include "tx_isp_t33_blk.h"
#include "tx_isp_t33_dpcpar.h"

typedef void (*t33_dpc_regw_fn)(u8 ch, u32 mod, u32 where, u32 val);	/* tisp_reg_write_t33 */

/* mode: 1 = list slots (CfgMode), 0 = registers; v: the dpcInfo block words */
static inline void t33_dpc_regs(t33_dpc_regw_fn regw, u8 ch, u8 mode, const u32 *v)
{
#define W(slot, reg, val) regw(ch, 2, mode ? (slot) : (reg), (val))
	W(6, 0x204c, ((v[T33_DPC_W_EN_L2] & 1) << 1) | ((v[T33_DPC_W_EN_L3] & 1) << 2) | (v[T33_DPC_W_EN_L1] & 1) |
	    ((v[T33_DPC_W_EN_L4] & 1) << 3) | ((v[T33_DPC_W_EN_L2B] & 1) << 4) | ((v[T33_DPC_W_EN_L3B] & 1) << 5) |
	    ((v[T33_DPC_W_EN_L4B] & 1) << 6) | ((v[T33_DPC_W_EN_L3C] & 1) << 8) | ((v[T33_DPC_W_EN_L4C] & 1) << 9) |
	    ((v[T33_DPC_W_EN_L4D] & 1) << 0xc) | ((v[T33_DPC_W_EN_L1_COPY] & 1) << 0x10) |
	    ((v[T33_DPC_W_EN_L2_COPY] & 1) << 0x11) | ((v[T33_DPC_W_EN_L3_COPY] & 1) << 0x12) |
	    ((v[T33_DPC_W_EN_L4_COPY] & 1) << 0x13) | ((v[T33_DPC_W_EN_L2B_COPY] & 1) << 0x14) |
	    ((v[T33_DPC_W_EN_L3B_COPY] & 1) << 0x15) | ((v[T33_DPC_W_EN_L4B_COPY] & 1) << 0x16) |
	    ((v[T33_DPC_W_EN_L3C_COPY] & 1) << 0x18) | ((v[T33_DPC_W_EN_L4C_COPY] & 1) << 0x19) |
	    ((v[T33_DPC_W_EN_L4D_COPY] & 1) << 0x1c));
	W(10, 0x205c, ((v[T33_DPC_W_R0_HI] & 0xfff) << 0x10) | (v[T33_DPC_W_R0_LO] & 0xfff));
	W(11, 0x2060, ((v[T33_DPC_W_R1_HI] & 0xff) << 8) | (v[T33_DPC_W_R1_LO] & 0xff));
	W(36, 0x2064, ((v[T33_DPC_W_R2_HI] & 0xfff) << 0x10) | (v[T33_DPC_W_R2_LO] & 0xfff));
	W(37, 0x2064, ((v[T33_DPC_W_R3_HI] & 0xfff) << 0x10) | (v[T33_DPC_W_R3_LO] & 0xfff));
	W(39, 0x206c, ((v[T33_DPC_W_R4_HI] & 0xfff) << 0x10) | (v[T33_DPC_W_R4_LO] & 0xfff));
	W(40, 0x206c, ((v[T33_DPC_W_R5_HI] & 0xfff) << 0x10) | (v[T33_DPC_W_R5_LO] & 0xfff));
	W(13, 0x2074, ((v[T33_DPC_W_R6_HI] & 0xfff) << 0x10) | (v[T33_DPC_W_R6_LO] & 0xfff));
	W(14, 0x2078, ((v[T33_DPC_W_R0_HI_OFF_COPY] & 0xfff) << 0x10) | (v[T33_DPC_W_R0_LO_BASE_COPY] & 0xfff));
	W(15, 0x207c, ((v[T33_DPC_W_R1_HI_BASE_COPY] & 0xff) << 8) | (v[T33_DPC_W_R1_LO_BASE_COPY] & 0xff));
	W(42, 0x2080, ((v[T33_DPC_W_R2_HI_BASE_COPY] & 0xfff) << 0x10) | (v[T33_DPC_W_R2_LO_BASE_COPY] & 0xfff));
	W(43, 0x2080, ((v[T33_DPC_W_R3_HI_BASE_COPY] & 0xfff) << 0x10) | (v[T33_DPC_W_R3_LO_BASE_COPY] & 0xfff));
	W(45, 0x2088, ((v[T33_DPC_W_R4_HI_BASE_COPY] & 0xfff) << 0x10) | (v[T33_DPC_W_R4_LO_BASE_COPY] & 0xfff));
	W(46, 0x2088, ((v[T33_DPC_W_R5_HI_BASE_COPY] & 0xfff) << 0x10) | (v[T33_DPC_W_R5_LO_BASE_COPY] & 0xfff));
	W(17, 0x2090, ((v[T33_DPC_W_R6_HI_OFF_COPY] & 0xfff) << 0x10) | (v[T33_DPC_W_R6_LO_BASE_COPY] & 0xfff));
	W(18, 0x2094, ((v[T33_DPC_W_CTR_WORD + 1] & 0x1ff) << 0x10) | (v[T33_DPC_W_CTR_WORD] & 1));
	W(19, 0x2098, ((v[T33_DPC_W_CTR_WORD + 4] & 3) << 8) | ((v[T33_DPC_W_CTR_WORD + 3] & 0xfff) << 0x10) |
	    (v[T33_DPC_W_CTR_WORD + 2] & 1));
	W(21, 0x20a0, ((v[T33_DPC_W_CTR_WORD + 8] & 0xfff) << 0x10) | (v[T33_DPC_W_CTR_WORD + 7] & 0xfff));
	W(34, 0x2170, ((v[T33_DPC_W_LIMIT0_HI_COPY] & 0x1ff) << 0x10) | (v[T33_DPC_W_LIMIT0_COPY] & 3));
	W(3, 0x2040, ((v[T33_DPC_W_CFG_COPY + 3] & 1) << 8) | ((v[T33_DPC_W_CFG_COPY + 4] & 1) << 0xc) |
	    (v[T33_DPC_W_CFG_COPY + 1] & 1) | ((v[T33_DPC_W_CAC_TAIL_COPY] & 0x7ff) << 0x10));
	W(4, 0x2044, ((v[T33_DPC_W_CFG_COPY + 5] & 0x1f) << 8) | ((v[T33_DPC_W_MODE_COPY + 5] & 0x3f) << 0x10) |
	    (v[T33_DPC_W_CFG_COPY + 2] & 0x1f) | ((v[T33_DPC_W_MODE_LAST_COPY] & 0x3f) << 0x18));
	W(5, 0x2048, ((v[T33_DPC_W_CFG_COPY + 7] & 1) << 8) | ((v[T33_DPC_W_CFG_COPY + 8] & 1) << 0x10) |
	    (v[T33_DPC_W_CFG_COPY + 6] & 1) | ((v[T33_DPC_W_CFG_COPY + 9] & 3) << 0x18));
	W(8, 0x2054, ((v[T33_DPC_W_MODE_COPY + 1] & 3) << 4) | ((v[T33_DPC_W_MODE_COPY + 2] & 3) << 8) |
	    (v[T33_DPC_W_MODE_COPY] & 3));
	W(9, 0x2058, ((v[T33_DPC_W_MODE_COPY + 4] & 3) << 4) | (v[T33_DPC_W_MODE_COPY + 3] & 3));
	W(18, 0x2094, ((v[T33_DPC_W_CTR_WORD + 1] & 0x1ff) << 0x10) | (v[T33_DPC_W_CTR_WORD] & 1));
	W(19, 0x2098, ((v[T33_DPC_W_CTR_WORD + 4] & 3) << 8) | ((v[T33_DPC_W_CTR_WORD + 3] & 0xfff) << 0x10) |
	    (v[T33_DPC_W_CTR_WORD + 2] & 1));
	W(20, 0x209c, ((v[T33_DPC_W_CTR_WORD + 6] & 3) << 8) | ((v[T33_DPC_W_CTR_WORD + 9] & 0x3f) << 0x10) |
	    (v[T33_DPC_W_CTR_WORD + 5] & 3));
	W(22, 0x20a4, (v[T33_DPC_W_CTR_WORD + 10] & 0xff) | (v[T33_DPC_W_CTR_WORD + 13] << 0x18) |
	    ((v[T33_DPC_W_CTR_WORD + 11] & 0xff) << 8) | ((v[T33_DPC_W_CTR_WORD + 12] & 0xff) << 0x10));
	W(24, 0x20b4, ((v[T33_DPC_W_CTR_WORD + 15] & 0x3f) << 8) | ((v[T33_DPC_W_CTR_WORD + 16] & 0x3f) << 0x10) |
	    (v[T33_DPC_W_CTR_WORD + 14] & 0x3f) | ((v[T33_DPC_W_CTR_WORD + 17] & 0x3f) << 0x18));
	W(26, 0x20c4, v[T33_DPC_W_CFG_COPY] & 7);
	W(27, 0x20c8, ((v[T33_DPC_W_CAC_WORD + 1] & 0x1ff) << 4) | ((v[T33_DPC_W_CAC_WORD + 2] & 0x1ff) << 0x10) |
	    (v[T33_DPC_W_CAC_WORD] & 1));
	W(28, 0x20cc, ((v[T33_DPC_W_CAC_WORD + 4] & 0x1ff) << 0xc) | (v[T33_DPC_W_CAC_WORD + 3] & 0x1ff));
	W(30, 0x20e0, ((v[T33_DPC_W_CAC_WORD + 6] & 0x1ff) << 0xc) | (v[T33_DPC_W_CAC_WORD + 5] & 0x1ff));
	W(31, 0x20e4, ((v[T33_DPC_W_CAC_WORD + 8] & 0x7ff) << 0xc) | ((v[T33_DPC_W_CAC_WORD + 9] & 0x1f) << 0x18) |
	    (v[T33_DPC_W_CAC_WORD + 7] & 0xfff));
	W(32, 0x20e8, ((v[T33_DPC_W_CAC_WORD + 11] & 0xfff) << 8) | (v[T33_DPC_W_CAC_WORD + 10] & 0x1f));
	W(34, 0x2170, ((v[T33_DPC_W_LIMIT0_HI_COPY] & 0x1ff) << 0x10) | (v[T33_DPC_W_LIMIT0_COPY] & 3));
	W(1, 0x2010, 1);
#undef W
}

#endif /* TX_ISP_T33_DPCREG_H */
