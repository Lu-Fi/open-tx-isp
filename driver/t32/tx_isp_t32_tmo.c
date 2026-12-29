// SPDX-License-Identifier: GPL-2.0
/*
 * T32 TMO / ADR in the driver (openimp #234): the vendor's tisp_tmo_init and
 * its two block interrupts, composed from the oracle-proven ports
 * (tx_isp_t32_tmoblk.h, oracle t32_tmoblk_oracle).
 *
 *  - Stream-on (tx_isp_t32_hw.c, after the LCE block): the TMO section of the
 *    IQ bin (section 4, 11000 bytes, the vendor's tuning base + 11976) is
 *    copied (the vendor edits it in place) and tisp_tmo_init runs on it with
 *    the sensor size and the first gamma record (adr_gamma_refresh): the
 *    statistics DMA buffer (kmalloc 0x10000, registers 0x7100 ..), the
 *    channel record and its buffers, the default register refreshes, the
 *    ramY / ramV tables, then interrupt bits 9 and 31.
 *  - ISP interrupt (status word 0x30028): bits 9 / 31 run in the hard
 *    interrupt through the ported lib_tisp_intp_process of
 *    tx_isp_t32_blkirq.c, as in the vendor: bit 9 tisp_tmo_interrupt_static
 *    (statistics, tmo2fbf or the ADR soft process), bit 31
 *    tisp_tmo_fbf_interrupt_calc (tmo_soft_process: stat_limit, ramY / ramV).
 *  - Per frame: tisp_tmo_tgain_update from tisp_long_tgain_update
 *    (tx_isp_t32_tisp.c).  tisp_tmo_ev_update (tisp_long_ev_update) is not
 *    called yet: the driver does not run the vendor's long ev update.
 *  - Stream-off / next stream-on: the bits are dropped, tisp_tmo_deinit frees
 *    the buffers.  The y filter table d88d4 keeps its value (module .data).
 * Behind t32_ported_paths bit 13 (T32_PP_TMO).  Direct register mode
 * (d03a0 = 0): tisp_reg_write and tisp_reg_lut_write are system writes.
 */
#include "tx_isp_t32_tmoblk.h"

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/vmalloc.h>
#include <linux/spinlock.h>
#include <asm/io.h>

#include "tx_isp_t32.h"
#include "tx_isp_t32_iq.h"

int isp_printf(unsigned int level, const char *fmt, ...);

struct t32_tmo_drv_stats t32_tmo_stats;

static DEFINE_SPINLOCK(tmo_lock);	/* the module state: interrupt bits against tgain_update / detach */
static bool tmo_on;
static u8 *tmo_ctx;			/* the copy of the TMO section */
static u8 *tmo_gamma;			/* the first gamma record (258 bytes) */

/*
 * Every buffer of tisp_tmo_init is allocated before it runs: the init writes through its pointers unchecked, as the
 * vendor's (openimp #2185, beyond vendor).  vm: vmalloc, else kmalloc.
 */
static struct tmo_buf { u32 size; bool vm; void *p; } tmo_pre[] = {
	{ 64, true }, { 1176, true }, { 0x8530, true }, { 402, true }, { 20, true }, { 12, true }, { 20, true },
	{ 0x10000 }, { 15040 }, { 20 }, { 800 }, { 1140 }, { 10056 },
};

static void tmo_pre_free(void)
{
	u32 i;

	for (i = 0; i < ARRAY_SIZE(tmo_pre); i++) {
		if (tmo_pre[i].vm)
			vfree(tmo_pre[i].p);
		else
			kfree(tmo_pre[i].p);
		tmo_pre[i].p = NULL;
	}
}

static bool tmo_pre_alloc(void)
{
	u32 i;

	for (i = 0; i < ARRAY_SIZE(tmo_pre); i++) {
		tmo_pre[i].p = tmo_pre[i].vm ? vmalloc(tmo_pre[i].size) : kmalloc(tmo_pre[i].size, GFP_KERNEL);
		if (!tmo_pre[i].p) {
			tmo_pre_free();
			return false;
		}
	}
	return true;
}

static void *tmo_pre_take(u32 size, bool vm)
{
	void *p;
	u32 i;

	for (i = 0; i < ARRAY_SIZE(tmo_pre); i++) {
		if (tmo_pre[i].p && tmo_pre[i].size == size && tmo_pre[i].vm == vm) {
			p = tmo_pre[i].p;
			tmo_pre[i].p = NULL;
			return p;
		}
	}
	return NULL;
}

static void *drv_vm(u32 size) { return tmo_pre_take(size, true); }
static void *drv_km(u32 size, u32 flags) { (void)flags; return tmo_pre_take(size, false); }
static void drv_vf(void *p) { vfree(p); }
static void drv_kf(void *p) { kfree(p); }
static u32 drv_rd(u32 reg) { return t32_hw_rd(reg); }
static void drv_sysw(u32 reg, u32 val) { t32_hw_wr(reg, val); }
static void drv_regw(u32 ch, u32 reg, u32 val) { (void)ch; t32_hw_wr(reg, val); }
static void drv_lutw(u32 ch, u32 reg, u32 val, u32 idx) { (void)ch; (void)idx; t32_hw_wr(reg, val); }

/* private_dma_cache_sync (0, p, len, DMA_BIDIRECTIONAL): write back and invalidate */
static void drv_sync(void *p, u32 len)
{
#ifdef CONFIG_MIPS
	dma_cache_wback_inv((unsigned long)p, len);
#else
	(void)p; (void)len;
#endif
}

/* the handlers in the block dispatch (hard interrupt, tx_isp_t32_blkirq.c) */
static u32 drv_irq_tmo(u32 ch)
{
	u32 r;

	spin_lock(&tmo_lock);
	t32_tmo_stats.tmo_irqs++;
	r = tmo_on ? t32_tmob_irq_tmo(ch) : 1;
	spin_unlock(&tmo_lock);
	return r;
}

static u32 drv_irq_fbf(u32 ch)
{
	u32 r;

	spin_lock(&tmo_lock);
	t32_tmo_stats.fbf_irqs++;
	r = tmo_on ? t32_tmob_irq_fbf(ch) : 1;
	spin_unlock(&tmo_lock);
	return r;
}

static t32_intp_fn drv_bits[2];

/* system_irq_func_set: our locked wrappers of the two handlers, set into the block table at the end of the init */
static void drv_irq_set(u32 ch, u32 bit, t32_intp_fn fn)
{
	(void)ch;
	if (bit == T32_TMOB_IRQ_TMO && fn == t32_tmob_irq_tmo)
		drv_bits[0] = drv_irq_tmo;
	else if (bit == T32_TMOB_IRQ_FBF && fn == t32_tmob_irq_fbf)
		drv_bits[1] = drv_irq_fbf;
}

static const struct t32_tmob_ops drv_ops = {
	drv_vm, drv_km, drv_vf, drv_kf, drv_rd, drv_sysw, drv_regw, drv_lutw, drv_sync, drv_irq_set,
};

/* stream-off / before the next init: drop the bits, tisp_tmo_deinit; process context */
void t32_tmo_detach(void)
{
	unsigned long f;
	bool was;

	t32_blk_tmo_set(NULL, NULL);
	spin_lock_irqsave(&tmo_lock, f);
	was = tmo_on;
	tmo_on = false;
	spin_unlock_irqrestore(&tmo_lock, f);
	if (was)
		t32_tmob_deinit(0);	/* vfree / kfree: outside the lock, the handlers are gone */
	kfree(tmo_ctx);
	kfree(tmo_gamma);
	tmo_ctx = tmo_gamma = NULL;
}

/* stream-on: tisp_tmo_init (ch 0) on the IQ bin's TMO section */
void t32_tmo_attach(const u8 *bin, u32 bytes, u32 width, u32 height)
{
	u32 off, len = 0, goff, glen = 0, info[10];
	unsigned long f;

	t32_tmo_detach();
	if (!t32_pp_on(T32_PP_TMO))
		return;
	off = t32_iq_section(bin, bytes, T32_TMOB_SEC, &len);
	if (!off || len < T32_TMOB_SEC_BYTES)
		return;
	goff = t32_iq_section(bin, bytes, 13, &glen);
	tmo_ctx = kmemdup(bin + off, T32_TMOB_SEC_BYTES, GFP_KERNEL);
	tmo_gamma = kzalloc(T32_TMOB_GAMMA_BYTES, GFP_KERNEL);
	if (!tmo_ctx || !tmo_gamma) {
		t32_tmo_detach();
		return;
	}
	if (goff && goff + glen + T32_TMOB_GAMMA_BYTES <= bytes)
		memcpy(tmo_gamma, bin + goff + glen, T32_TMOB_GAMMA_BYTES);	/* dc274[0] + 32: the gamma payload */
	memset(info, 0, sizeof(info));
	info[0] = width;
	info[1] = height;		/* byte 36 (WDR) 0: linear */
	if (!t32_tmob.ops) {
		t32_tmob_load(&t32_tmob);	/* the .data value of d88d4, once (module lifetime) */
		t32_tmob.ops = &drv_ops;
		t32_tmob.d03a0 = 0;
	}
	drv_bits[0] = drv_bits[1] = NULL;
	if (!tmo_pre_alloc()) {
		isp_printf(1, "tx-isp-t32: no memory for the TMO, it stays off\n");
		t32_tmo_detach();
		return;
	}
	t32_tmob_init(0, info, tmo_ctx, tmo_gamma);
	tmo_pre_free();		/* nothing left when the sizes match */
	if (!t32_tmob.e35e0[0] || !t32_tmob.e35b0[0] || !((u32 *)(uintptr_t)t32_tmob.e35d0[0])[1]) {
		isp_printf(1, "tx-isp-t32: TMO init without its buffers\n");
		tmo_on = true;		/* deinit frees what was allocated */
		t32_tmo_detach();
		return;
	}
	spin_lock_irqsave(&tmo_lock, f);
	tmo_on = true;
	spin_unlock_irqrestore(&tmo_lock, f);
	t32_blk_tmo_set(drv_bits[0], drv_bits[1]);
	t32_tmo_stats.attaches++;
}

/* tisp_long_tgain_update -> tisp_tmo_tgain_update (ch, gain): low / high word */
void t32_tmo_tgain(u32 ch, u64 gain)
{
	unsigned long f;

	if (ch)
		return;
	spin_lock_irqsave(&tmo_lock, f);
	if (tmo_on && t32_pp_on(T32_PP_TMO)) {
		t32_tmob_tgain_update(0, (u32)gain, (u32)(gain >> 32));
		t32_tmo_stats.tgains++;
	}
	spin_unlock_irqrestore(&tmo_lock, f);
}

/*
 * tisp_long_ev_update -> tisp_tmo_ev_update (vendor tx-isp-t32.ko 71bfc866: 0x21ca4 calls 0x9a4a0 on every EV
 * change while the TMO is not bypassed): the EV-indexed detail / dark / saturation tables and the default
 * register refresh follow the exposure (openimp #1321; before, the EV point stayed 0).
 */
void t32_tmo_ev(u32 ch, u32 lo, u32 hi, u32 x)
{
	unsigned long f;

	if (ch)
		return;
	spin_lock_irqsave(&tmo_lock, f);
	if (tmo_on && t32_pp_on(T32_PP_TMO) && t32_pp_on(T32_PP_EV)) {
		t32_tmob_ev_update(0, lo, hi, x);
		t32_tmo_stats.evs++;
	}
	spin_unlock_irqrestore(&tmo_lock, f);
}

/*
 * tisp_tmo_dn_params_refresh (vendor tx-isp-t32.ko, Ghidra t32 0xae2c8; openimp #534) on the live TMO, through the
 * ported t32_tmo_dn_params_refresh: the vendor copies 258 bytes of the gamma payload (stLutInfo[ch] + 0x20, the
 * parse table's, i.e. the new bin's) to old context + 9272 and re-points the record at tparamsP + 0x2ec8.  Both are
 * the same tparamsP bytes, which tisp_bin_data_parse rewrote in place: here the new section is copied over the
 * TMO's context copy first (same address, as the vendor).  Then the setters' refresh t32_tmo_set_refresh:
 * params_hard_refresh, dark_ctr_interp, satcurve_ev_interp, tmoadr_default_reg_refresh, lcac_no_refresh, and
 * for the TMO mode (ctx byte 10042 == 1) ev_interp, tmo_default_reg_refresh, ramY (vi0, direct mode).  The ADR
 * mode (byte 0) needs the vendor tables bff90 / c00bc this driver does not carry: such a bin is not refreshed
 * (counted, the TMO keeps the stream-on context).  Under tmo_lock, as the interrupt handlers.  Returns 1 when refreshed.
 */
static void dn_hook(void *cb, int id, int ch)
{
	(void)cb;
	switch (id) {
	case 0:
		t32_tmob_tmoadr_default(ch);
		break;
	case 1:
		t32_lcac_no_refresh(&t32_tmob_lcac_ops, (u32)ch, T32_TMOB_PTR(t32_tmob_rw(ch)[0]));
		break;
	case 2:
		t32_tmob_tmo_default(ch);
		break;
	case 3:
	case 4:
		t32_tmob_ramy(ch);	/* vi1 / vi0 by t32_tmob.d03a0, as the hook ids */
		break;
	default:		/* 5 adr_reg_write_sometimes: ADR mode only, refused above */
		break;
	}
}

static void ratio_ramy(void *cb, int ch)
{
	(void)cb;
	t32_tmob_ramy(ch);	/* vi1 / vi0 by t32_tmob.d03a0 */
}

/* DRC ratio (openimp #2539): runs tisp_tmo_api_strength_ctrl; the record keeps it over a day / night switch */
void t32_tmo_ratio(u32 r)
{
	unsigned long f;

	spin_lock_irqsave(&tmo_lock, f);
	if (tmo_on && t32_tmob.e35e0[0] && t32_pp_on(T32_PP_TMO))
		t32_tmo_api_strength_ctrl((u16 *)(t32_tmob_rb(0) + 54), T32_TMOB_PTR(t32_tmob_rw(0)[0]), t32_tmob.d03a0, r,
					  ratio_ramy, ratio_ramy, NULL, 0);
	spin_unlock_irqrestore(&tmo_lock, f);
}

int t32_tmo_dn_refresh(const u8 *bin, u32 bytes)
{
	struct t32_tmo_set_env e;
	struct t32_tmo_rec r;
	u32 off, len = 0, goff, glen = 0;
	unsigned long f;
	u8 *b;

	off = t32_iq_section(bin, bytes, T32_TMOB_SEC, &len);
	if (!off || len < T32_TMOB_SEC_BYTES)
		return 0;
	if (bin[off + 10042] == 0) {
		t32_tmo_stats.dn_skipped++;
		return 0;
	}
	goff = t32_iq_section(bin, bytes, 13, &glen);
	spin_lock_irqsave(&tmo_lock, f);
	if (!tmo_on || !tmo_ctx || !tmo_gamma || !t32_tmob.e35e0[0] || !t32_pp_on(T32_PP_TMO)) {
		spin_unlock_irqrestore(&tmo_lock, f);
		return 0;
	}
	memcpy(tmo_ctx, bin + off, T32_TMOB_SEC_BYTES);
	if (goff && goff + glen + T32_TMOB_GAMMA_BYTES <= bytes)
		memcpy(tmo_gamma, bin + goff + glen, T32_TMOB_GAMMA_BYTES);
	t32_tmob_rec(0, &r);
	b = t32_tmob_rb(0);
	memset(&e, 0, sizeof(e));
	e.r = &r;
	e.rec50 = (u16 *)(b + 50);
	e.rec52 = b + 52;
	e.pend = (u16 *)&t32_tmob.e3528[0];
	e.e3520 = (u16 *)&t32_tmob.e3520[0];
	e.e3518 = &t32_tmob.e3518;
	e.exp2 = t32_aem_exp2;
	e.d03a0 = t32_tmob.d03a0;
	e.hook = dn_hook;
	t32_tmo_dn_params_refresh(&e, tmo_ctx, tmo_gamma, 0);
	t32_tmo_stats.dn_refreshes++;
	spin_unlock_irqrestore(&tmo_lock, f);
	return 1;
}
