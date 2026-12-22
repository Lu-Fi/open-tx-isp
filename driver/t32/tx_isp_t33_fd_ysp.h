/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 ysp block, frame-done handler (vendor tisp_ysp_t33_frame_done_interrupt).
 *
 * Refresh state 1: trigger the module list; state 2: when the module DMA is idle
 * reprogram the registers from the per-channel yspInfo struct (the register
 * program of tx_isp_t33_yspprog.h), run the mdns decode write and arm state 1.
 * Hardware access goes through the ops table (register write, rcfg trigger /
 * DMA state, mdns decode).
 */
#ifndef TX_ISP_T33_FD_YSP_H
#define TX_ISP_T33_FD_YSP_H

#include "tx_isp_t33_blk.h"
#include "tx_isp_t33_yspprog.h"

#define T33_YSP_MODULE	14

struct t33_ysp_ops {
	void (*reg_write)(u32 ch, u32 module, u32 reg, u32 val);
	void (*mdns_decode)(u32 ch, const u8 *par);
	void (*cfg_trig)(u32 ch, u32 module);
	u32 (*dma_state)(u32 module);
};

struct t33_ysp_ctx {
	const struct t33_ysp_ops *ops;
	const u8 *info;
	u32 ch;
	u32 mode;	/* yspCfgMode: 0 = absolute register, else slot index */
};

static inline void t33_ysp_wr(const struct t33_ysp_ctx *c, u32 slot, u32 reg, u32 val)
{
	c->ops->reg_write(c->ch, T33_YSP_MODULE, c->mode ? slot : reg, val);
}

/* tisp_ysp_t33_frame_done_interrupt: info[] = yspInfo (per-channel struct pointers) */
static inline u32 t33_ysp_frame_done(const struct t33_ysp_ops *ops, u32 ch_arg, u32 init_flag, u8 *refresh,
				     u8 cfg_mode, u8 *const *info)
{
	struct t33_ysp_ctx c;
	u32 ch = ch_arg & 0xff;
	unsigned int k;

	if (init_flag != 1)
		return 1;
	if (*refresh == 1) {
		ops->cfg_trig(ch, T33_YSP_MODULE);
		*refresh = 0;
		return 1;
	}
	if (*refresh != 2)
		return 1;
	if (ops->dma_state(T33_YSP_MODULE))
		return 1;
	c.ops = ops;
	c.info = info[ch];
	c.ch = ch;
	c.mode = cfg_mode;
	for (k = 0; k < ARRAY_SIZE(t33_ysp_prog); k++)
		t33_ysp_wr(&c, t33_ysp_prog[k].slot, t33_ysp_prog[k].reg,
			   t33_ysp_pack((const u32 *)c.info, &t33_ysp_prog[k]));
	ops->mdns_decode(ch, c.info + 1068);
	t33_ysp_wr(&c, T33_YSP_TRIG_SLOT, T33_YSP_TRIG_REG, 1);
	*refresh = 1;
	return 1;
}

#endif /* TX_ISP_T33_FD_YSP_H */
