/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-lceirq": the LCE interrupt path of the vendor tx-isp-t32.ko: tisp_lce_interrupt_static
 * (0x583fc), tisp_lsf_interrupt_static (0x582f8) and tisp_lce_wake_up (0x596b4) vs t32_lce_interrupt_static /
 * t32_lce_wake_up (driver/t32/tx_isp_t32_blkrest.h) and t32_lsf_interrupt_static (driver/t32/tx_isp_t32_lsf.h)
 * with the vendor calling convention (openimp #539).
 * Vendor state: lceBuffInfo[ch] (36 B: curve / statistics / histogram buffers, virtual +12 .. +20, physical +24 ..
 * +32), lce_num_aov (the statistics bank the hardware filled), lce_lsf_vinum (the channel byte the histogram
 * interrupt reads), lce_info[ch] (LCE state, geometry bytes at +0x20000 + 9944 ..), block_area_correct_aov (ten
 * geometry words), cfgMode (register address / shadow index).
 */
#include <stdint.h>
#include <string.h>
#ifndef T32_HOST_U64
#define T32_HOST_U64
typedef uint64_t u64;	/* the header takes u64 from the kernel / its includer */
#endif
#include "tx_isp_t32_blkrest.h"
#include "tx_isp_t32_lsf.h"

extern u32 system_reg_read(u32 reg);
extern void tisp_reg_write(u32 ch, u32 reg, u32 val);
extern void private_dma_cache_sync(void *dev, void *p, u32 len, int dir);
extern void tisp_lce_get_sum_data(u32 ch, u8 *stat);
extern void tisp_lce_get_hist_data(u32 ch, u32 buf);
extern int tisp_event_push(u32 ch, const u32 *ev);
extern void tisp_lce_write_curve(u32 ch);
extern u32 tisp_lce_write_ctrl_reg(u32 ch);

u8 cfgMode;
u8 lceBuffInfo[4 * 36];
u32 lce_num_aov;
u8 lce_lsf_vinum;
u32 lce_info[4];
u32 block_area_correct_aov[10];

static void op_sync(void *p, u32 len) { private_dma_cache_sync(0, p, len, 0); }
static void op_sync4(void *dev, u32 addr, u32 size, int dir) { private_dma_cache_sync(dev, (void *)(uintptr_t)addr, size, dir); }
static void op_push(u32 ch, const u32 *ev) { tisp_event_push(ch, ev); }

int bo_tisp_lce_interrupt_static(u32 ch)
{
	struct t32_lci_ops o;
	struct t32_lci l;

	o.reg_read = system_reg_read;		/* filled at run time (no data relocations) */
	o.reg_write = tisp_reg_write;
	o.cache_sync = op_sync;
	o.get_sum_data = tisp_lce_get_sum_data;
	l.ops = &o;
	l.buf = (const struct t32_lci_buf *)lceBuffInfo;
	l.shadow = &cfgMode;
	l.bank = &lce_num_aov;
	l.last_ch = &lce_lsf_vinum;
	return t32_lce_interrupt_static(&l, ch);
}

int bo_tisp_lsf_interrupt_static(void)
{
	struct t32_lsf_ops o;

	o.dma_cache_sync = op_sync4;
	o.get_hist_data = tisp_lce_get_hist_data;
	o.event_push = op_push;
	return t32_lsf_interrupt_static(&o, lce_lsf_vinum, lceBuffInfo);
}

u32 bo_tisp_lce_wake_up(u32 ch)
{
	struct t32_lcw_ops o;
	struct t32_lcw w;

	o.reg_write = tisp_reg_write;
	o.write_curve = tisp_lce_write_curve;
	o.write_ctrl_reg = tisp_lce_write_ctrl_reg;
	w.ops = &o;
	w.buf = (const struct t32_lci_buf *)lceBuffInfo;
	w.lce_st = lce_info;
	w.shadow = &cfgMode;
	w.bank = &lce_num_aov;
	w.geom = block_area_correct_aov;
	return t32_lce_wake_up(&w, ch);
}
