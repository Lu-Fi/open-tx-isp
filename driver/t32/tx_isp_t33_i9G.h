/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) tisp_dpc_init on the vendor's dpcInfo layout: module list registration, the block state
 * (bin copy, gain interpolation, DPC / CTR / CAC updates from tx_isp_t33_dpcpar.h) and the 37 slot / register
 * stores (t33_dpc_regs in tx_isp_t33_dpcreg.h), then the refresh mode and the
 * frame-done interrupt.  Kernel services are passed in as callbacks.
 * Oracle block i9G (tests/t33_binoracle/i9G.conf).
 */
#ifndef TX_ISP_T33_I9G_H
#define TX_ISP_T33_I9G_H

#include "tx_isp_t33_blk.h"
#include "tx_isp_t33_dpc.h"
#include "tx_isp_t33_dpcpar.h"
#include "tx_isp_t33_dpcreg.h"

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
	t33_dpc_regs(o->reg_write, ch, mode, v);
	*refresh = o->dma_state(2) ? 2 : 1;
	o->irq_set(ch, 38);
	return 0;
}

#endif /* TX_ISP_T33_I9G_H */
