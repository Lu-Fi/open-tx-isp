/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 DMSC frame-done handler (vendor tisp_dmsc_t33_frame_done_interrupt).
 *
 * State 1: trigger the module list refresh.  State 2: when the DMA of the
 * module is idle, write the DMSC parameter words (from the per-channel info
 * struct) to the register list: pass 1, pass 2 (a repeated subset) and the
 * trigger of the register program (tx_isp_t33_dmscprog.h).  In list mode (cfg mode
 * non-zero) the register argument is the list slot index, else the address.
 */
#ifndef TX_ISP_T33_FD_DMSC_H
#define TX_ISP_T33_FD_DMSC_H

#include "tx_isp_t33_blk.h"
#include "tx_isp_t33_dmscprog.h"

#define T33_DMSC_MOD 9

extern int tisp_reg_write_t33(u32 ch, u32 mod, u32 reg, u32 val);
extern int tisp_rcfg_get_dma_state(u32 mod);
extern int tisp_rcfg_module_cfg_trig(u32 ch, u32 mod);

static inline void t33_dmsc_wr(u32 ch, u32 mode, u32 idx, u32 addr, u32 val)
{
	tisp_reg_write_t33(ch, T33_DMSC_MOD, mode ? idx : addr, val);
}

/* list slot s of the DMSC register program (tx_isp_t33_dmscprog.h) */
static inline void t33_dmsc_put(u32 ch, u32 m, const u32 *v, u32 s)
{
	t33_dmsc_wr(ch, m, s, t33_dmsc_reg[s].reg, t33_dmsc_val(v, s));
}

/* tisp_dmsc_t33_frame_done_interrupt */
static inline int t33_dmsc_frame_done(u32 ch, u32 initpar904, u8 *const *infos, const u8 *cfg_mode,
				      u8 *refresh)
{
	const u32 *v;
	u32 c = ch & 0xff, m;
	unsigned int k;

	if (initpar904 != 1)
		return 1;
	if (*refresh == 1) {
		tisp_rcfg_module_cfg_trig(c, T33_DMSC_MOD);
		*refresh = 0;
	} else if (*refresh == 2) {
		if (tisp_rcfg_get_dma_state(T33_DMSC_MOD)) {
			*refresh = 2;
			return 1;
		}
		v = (const u32 *)infos[c];
		m = *cfg_mode;
		for (k = 0; k < ARRAY_SIZE(t33_dmsc_pass1); k++)
			t33_dmsc_put(c, m, v, t33_dmsc_pass1[k]);
		for (k = 0; k < ARRAY_SIZE(t33_dmsc_pass2); k++)
			t33_dmsc_put(c, m, v, t33_dmsc_pass2[k]);
		t33_dmsc_wr(c, m, T33_DMSC_TRIG_SLOT, T33_DMSC_TRIG_REG, 1);
		*refresh = 1;
	}
	return 1;
}

#endif /* TX_ISP_T33_FD_DMSC_H */
