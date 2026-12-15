/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) tisp_dpc_init on the vendor's dpcInfo layout: module list registration, the block state
 * (bin copy, gain interpolation, DPC / CTR / CAC updates from tx_isp_t33_dpcpar.h) and the 37 slot / register
 * stores (tisp_reg_write_t33: slot in list mode, register otherwise), then the refresh mode and the
 * frame-done interrupt.  Kernel services are passed in as callbacks.
 * Oracle block i9G (tests/t33_binoracle/i9G.conf).
 */
#ifndef TX_ISP_T33_I9G_H
#define TX_ISP_T33_I9G_H

#include "tx_isp_t33_blk.h"
#include "tx_isp_t33_dpc.h"
#include "tx_isp_t33_dpcpar.h"

struct t33_dpc_init_ops {
	int (*module_register)(u8 ch, u32 mod);		/* tisp_rcfg_module_register(ch, 2, dpc reg_init) */
	void (*warn)(int ret);				/* printk of the failed registration */
	void *(*alloc)(u32 size, u32 flags);		/* private_kmalloc */
	void (*zero)(void *p, u32 n);			/* memset(p, 0, n) */
	void (*reg_write)(u8 ch, u32 mod, u32 where, u32 val);	/* tisp_reg_write_t33 */
	int (*dma_state)(u32 mod);			/* tisp_rcfg_get_dma_state */
	void (*irq_set)(u8 ch, u32 irq);		/* system_irq_func_set(ch, 38, frame done) */
};

#define T33_DPC_INFO_BYTES	688U

/*
 * dpcInfo block words t33_dpc_init_vendor packs into the registers: the copies
 * t33_dpc_para_v makes (config / mode / threshold / limit words) and the CTR /
 * CAC words t33_ctr_para_v and t33_cac_para_v fill.  The range and enable
 * words are named in tx_isp_t33_dpcpar.h (T33_DPC_W_*).
 */
enum {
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
	T33_DPC_W_CTR_WORD = 0x8c,      /* 18 CTR copies 0x28..0x39 -> 0x8c..0x9d */
	T33_DPC_W_CAC_WORD = 0x9e,      /* 12 CAC copies 0x3a..0x45 -> 0x9e..0xa9 */
};

/* tisp_dpc_init: gain is the 16.16 value at +928 of the second argument */
static inline int t33_dpc_init_vendor(const struct t33_dpc_init_ops *o, u8 ch, u32 gain, u32 **info,
				      u8 **tparams, u8 cfgmode, u8 *refresh)
{
	const u8 mode = cfgmode != 0;
	u32 *v;
	int ret;

	ret = o->module_register(ch, 2);
	*refresh = 0;
	if (ret < 0)
		o->warn(ret);
	v = (u32 *)o->alloc(T33_DPC_INFO_BYTES, 208);
	info[ch] = v;
	if (!v)
		return -1;
	o->zero(v, T33_DPC_INFO_BYTES);
	v[T33_DPC_GAIN_WORD] = gain;
	v[T33_DPC_SEC_WORD] = (u32)(unsigned long)(tparams[ch] + 15916);
	t33_dpc_bin_para_v(v);
	t33_vb_intp(v, (const u8 *)(unsigned long)v[T33_DPC_SEC_WORD], gain, t33_dpc_intp, ARRAY_SIZE(t33_dpc_intp));
	t33_dpc_para_v(v);
	t33_ctr_para_v(v);
	t33_cac_para_v(v);

#define W(slot, reg, val) o->reg_write(ch, 2, mode ? (slot) : (reg), (val))
	W(6, 0x204c, ((v[0x52] & 1) << 1) | ((v[T33_DPC_W_EN_L3] & 1) << 2) | (v[T33_DPC_W_EN_L1] & 1) |
	    ((v[T33_DPC_W_EN_L4] & 1) << 3) | ((v[T33_DPC_W_EN_L2B] & 1) << 4) | ((v[T33_DPC_W_EN_L3B] & 1) << 5) |
	    ((v[T33_DPC_W_EN_L4B] & 1) << 6) | ((v[T33_DPC_W_EN_L3C] & 1) << 8) | ((v[T33_DPC_W_EN_L4C] & 1) << 9) |
	    ((v[T33_DPC_W_EN_L4D] & 1) << 0xc) | ((v[T33_DPC_W_EN_L1_COPY] & 1) << 0x10) |
	    ((v[T33_DPC_W_EN_L2_COPY] & 1) << 0x11) | ((v[T33_DPC_W_EN_L3_COPY] & 1) << 0x12) |
	    ((v[T33_DPC_W_EN_L4_COPY] & 1) << 0x13) | ((v[T33_DPC_W_EN_L2B_COPY] & 1) << 0x14) |
	    ((v[T33_DPC_W_EN_L3B_COPY] & 1) << 0x15) | ((v[T33_DPC_W_EN_L4B_COPY] & 1) << 0x16) |
	    ((v[T33_DPC_W_EN_L3C_COPY] & 1) << 0x18) | ((v[T33_DPC_W_EN_L4C_COPY] & 1) << 0x19) |
	    ((v[T33_DPC_W_EN_L4D_COPY] & 1) << 0x1c));
	W(10, 0x205c, ((v[0x6c] & 0xfff) << 0x10) | (v[T33_DPC_W_R0_LO] & 0xfff));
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
	W(26, 0x20c4, v[0x47] & 7);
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
	*refresh = o->dma_state(2) ? 2 : 1;
	o->irq_set(ch, 38);
	return 0;
}

#endif /* TX_ISP_T33_I9G_H */
