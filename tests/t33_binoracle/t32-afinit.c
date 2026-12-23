/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-afinit": tisp_af_init (0x39c68, with the vendor's own tisp_af_malloc_cfg,
 * tisp_af_par_init and tisp_af_all_reg_write) of the vendor tx-isp-t32.ko vs t32_af_init
 * (driver/t32/tx_isp_t32_af.h) with the vendor calling convention (ch, pointer to { width, height }),
 * openimp #539.
 * Vendor state: af_info[ch] (context: +0 statistics block, +4 register image, +12 parameters, +16 width,
 * +18 height), af_buf_info[ch] (DMA record), total_gain[ch], the filter tables iir (rows of 12 words) and fir
 * (rows of 5 words), the tuning block tparamsP[ch] (AF parameters at +0xec30).
 * Ours queues the register writes and its caller sends them afterwards; the vendor writes while it runs.  To
 * compare one call sequence the wrapper sends the writes queued so far before every recorded call of ours.
 */
#include <stdint.h>
#include <string.h>
#ifndef T32_HOST_U64
#define T32_HOST_U64
typedef uint64_t u64;
#endif
#include "tx_isp_t32_front.h"
#include "tx_isp_t32_af.h"

extern void *private_vmalloc(u32 size);
extern void *private_kmalloc(u32 size, u32 flags);
extern void tisp_reg_write(u32 ch, u32 reg, u32 val);
extern void system_irq_func_set(u32 ch, u32 irq, void *handler);
extern void tisp_event_set_cb(u32 ch, u32 ev, void *cb);

u32 af_info[4], af_buf_info[4], total_gain[4], tparamsP[4];
u8 iir[1008], fir[900];
u8 cfgMode;

#define BO_W	(T32_AF_MAX_WRITES + 16)
#define BO_FREE	0xffffffffU
static struct t32_front_write bo_w[BO_W];
static u32 bo_ch, bo_sent;

static void flush(void)
{
	for (; bo_sent < BO_W && bo_w[bo_sent].reg != BO_FREE; bo_sent++)
		tisp_reg_write(bo_ch, bo_w[bo_sent].reg, bo_w[bo_sent].val);
}

static void *op_vmalloc(u32 size)
{
	flush();
	return private_vmalloc(size);
}

static void *op_kmalloc(u32 size, u32 flags)
{
	flush();
	return private_kmalloc(size, flags);
}

static void op_irq_set(u32 ch, u32 irq, void *handler)
{
	flush();
	system_irq_func_set(ch, irq, handler);
}

static void op_event_set_cb(u32 ch, u32 ev, void *cb)
{
	flush();
	tisp_event_set_cb(ch, ev, cb);
}

int bo_tisp_af_init(u32 ch, const u32 *dim)
{
	static struct t32_af_state st;
	struct t32_af_ops o;
	u32 i;

	/* filled at run time (no data relocations) */
	memset(&o, 0, sizeof(o));
	memset(&st, 0, sizeof(st));
	o.vmalloc = op_vmalloc;
	o.kmalloc = op_kmalloc;
	o.irq_set = op_irq_set;
	o.event_set_cb = op_event_set_cb;
	st.ops = &o;
	st.tbl_row12 = iir;
	st.tbl_row5 = fir;
	for (i = 0; i < 4; i++) {
		st.ctx[i] = (struct t32_af_ctx *)(uintptr_t)af_info[i];
		st.dma[i] = (struct t32_af_dma *)(uintptr_t)af_buf_info[i];
		st.tgain[i] = total_gain[i];
	}
	for (i = 0; i < BO_W; i++)
		bo_w[i].reg = BO_FREE;
	bo_ch = ch;
	bo_sent = 0;
	t32_af_init(&st, ch, dim[0], dim[1], (const u8 *)(uintptr_t)tparamsP[ch], bo_w);
	flush();
	for (i = 0; i < 4; i++) {
		af_info[i] = (u32)(uintptr_t)st.ctx[i];
		af_buf_info[i] = (u32)(uintptr_t)st.dma[i];
		total_gain[i] = st.tgain[i];
	}
	return 0;
}
