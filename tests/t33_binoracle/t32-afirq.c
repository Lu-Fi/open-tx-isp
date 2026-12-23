/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-afirq": tisp_af_interrupt_static (0x37ed4, with the vendor's own
 * tisp_af_get_statistics), tisp_af_malloc_cfg (0x37970) and tisp_gsm_init (0x8dd04) of the vendor
 * tx-isp-t32.ko vs t32_af_interrupt_static / t32_af_malloc_cfg (driver/t32/tx_isp_t32_af.h) and t32_gsm_init
 * (driver/t32/tx_isp_t32_gsm.h) with the vendor calling convention (openimp #539).
 * Vendor state: af_info[ch] (context: +0 statistics block, +4 register block whose bytes 0 / 1 are the zone
 * columns / rows) and af_buf_info[ch] (DMA record: +0 count, +4 buffer, +8 bus address); cfgMode.
 * Ours queues the register writes; the wrapper sends them to tisp_reg_write in order.
 */
#include <stdint.h>
#include <string.h>
#ifndef T32_HOST_U64
#define T32_HOST_U64
typedef uint64_t u64;	/* tx_isp_t32_gsm.h takes u64 from the kernel / its includer */
#endif
#include "tx_isp_t32_front.h"
#include "tx_isp_t32_af.h"
#include "tx_isp_t32_gsm.h"

extern void *private_vmalloc(u32 size);
extern void *private_kmalloc(u32 size, u32 flags);
extern u32 system_reg_read(u32 reg);
extern void private_dma_cache_sync(void *dev, void *p, u32 len, int dir);
extern int tisp_event_push(u32 ch, const u32 *ev);
extern void tisp_reg_write(u32 ch, u32 reg, u32 val);

u32 af_info[4], af_buf_info[4];
u8 cfgMode;
u32 s_gsm_image_area_div[2], s_gsm_image_area;
u8 gsm_hist_para[3076];

static void op_sync(u32 dev, void *addr, u32 size, u32 dir)
{
	private_dma_cache_sync((void *)(uintptr_t)dev, addr, size, (int)dir);
}

static void op_push(u32 ch, const u32 *ev)
{
	tisp_event_push(ch, ev);
}

/* filled at run time (no data relocations) */
static void setup(struct t32_af_state *st, struct t32_af_ops *o)
{
	u32 i;

	memset(o, 0, sizeof(*o));
	o->vmalloc = private_vmalloc;
	o->kmalloc = private_kmalloc;
	o->reg_read = system_reg_read;
	o->dma_sync = op_sync;
	o->event_push = op_push;
	st->ops = o;
	for (i = 0; i < 4; i++) {
		st->ctx[i] = (struct t32_af_ctx *)(uintptr_t)af_info[i];
		st->dma[i] = (struct t32_af_dma *)(uintptr_t)af_buf_info[i];
	}
}

int bo_tisp_af_interrupt_static(u32 ch)
{
	struct t32_af_ops o;
	struct t32_af_state st;

	setup(&st, &o);
	return t32_af_interrupt_static(&st, ch);
}

void bo_tisp_af_malloc_cfg(u32 ch)
{
	static struct t32_front_write w[16];
	struct t32_af_ops o;
	struct t32_af_state st;
	int n, i;

	setup(&st, &o);
	n = t32_af_malloc_cfg(&st, ch, w);
	for (i = 0; i < 4; i++)
		af_buf_info[i] = (u32)(uintptr_t)st.dma[i];
	for (i = 0; i < n; i++)
		tisp_reg_write(ch, w[i].reg, w[i].val);
}

/*
 * tisp_gsm_init: the vendor's GSM state is s_gsm_image_area_div (scale, 8 B), s_gsm_image_area (pixels),
 * gsm_ae_hist and gsm_hist_para (the configuration word for 0x1904c at +3072); ours is one struct.  The
 * vendor's lock / interrupt / event registrations are done by our caller (t32_afgsm_attach_gsm), not here.
 */
int bo_tisp_gsm_init(u32 ch, const u32 *dim)
{
	static struct t32_front_write w[4];
	static struct t32_gsm_ctx ctx;
	unsigned int n = 0, i;
	int r;

	memcpy(&ctx.cfg, gsm_hist_para + 3072, 2);
	ctx.scale = s_gsm_image_area_div[0];
	ctx.scale_hi = s_gsm_image_area_div[1];
	ctx.pixels = s_gsm_image_area;
	r = t32_gsm_init(&ctx, dim[0], dim[1], w, &n);
	s_gsm_image_area_div[0] = ctx.scale;
	s_gsm_image_area_div[1] = ctx.scale_hi;
	s_gsm_image_area = ctx.pixels;
	for (i = 0; i < n; i++)
		tisp_reg_write(ch, w[i].reg, w[i].val);
	return r;
}
