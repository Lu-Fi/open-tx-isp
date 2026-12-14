// SPDX-License-Identifier: GPL-2.0
/*
 * T32 block interrupts in the driver (openimp #234): the vendor's LCE
 * per-frame path, which runs from ISP core interrupt bits and an event, not
 * from the AE process (tx_isp_t32_blkirq.h, oracle t32_blkirq_oracle).
 *
 *  - Stream-on: tx_isp_t32_hw.c allocates the three LCE DMA buffers of
 *    tisp_lce_malloc_cfg (statistics banks 0x26400, curve 0x5a00, histogram
 *    0x9000) and programs them (t32_lce_init); tx_isp_t32_tisp.c builds the
 *    LCE state (t32_lce_state_init) and hands it here (t32_blk_lce_attach):
 *    buffer set, band table, interrupt bits 8 / 30 and event 14 as the
 *    vendor's tisp_lce_init registers them.
 *  - ISP interrupt (status word 0x30028): the registered bits run in the hard
 *    interrupt through the ported lib_tisp_intp_process, as in the vendor:
 *    bit 8 tisp_lce_interrupt_static (zone sums, statistics bank, curve
 *    buffer), bit 30 tisp_lsf_interrupt_static (histogram, event 14).
 *  - Event 14 goes through the ported tisp event queue (tx_isp_t32_event.h)
 *    to a work item that runs tisp_lce_par (the vendor's event thread):
 *    Tisp_lce_soft_t41_simd / _simd_v4 and tisp_lce_write_curve; the next
 *    bit 8 hands the new curve to the hardware.
 * Behind t32_ported_paths bit 12 (T32_PP_LCE).  Direct register mode.
 * The v4 soft path runs its 16 tile groups with MXU2 between kernel_mxu_begin_partial (0) / kernel_mxu_end, as the
 * vendor's tisp_lce_par (openimp #1322, t32_lce_v4_mx_grp), after a selftest before the stream's first soft path (in
 * the event work): the state's parameters on two synthetic frames, scalar and MXU2, must give the same bytes, else the
 * scalar path stays (lce_mxu=0 forces it).
 * The TMO bits 9 / 31 (tx_isp_t32_tmo.c, behind bit 13) share the table and
 * the dispatch (t32_blk_tmo_set), so all block bits run in the vendor's order.
 */
#include "tx_isp_t32_blkirq.h"	/* first: blkrest.h has a member named wake_up */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/completion.h>
#include <linux/workqueue.h>
#include <linux/vmalloc.h>
#include <asm/io.h>

#include "tx_isp_t32.h"
#include "tx_isp_t32_lcetcs.h"

int isp_printf(unsigned int level, const char *fmt, ...);
extern u8 t32_data_d03a0[4];

struct t32_blk_drv_stats t32_blk_stats;

static DEFINE_SPINLOCK(blk_lock);	/* dispatch against attach / detach */
static DEFINE_SPINLOCK(blk_par_lock);	/* the lock of tisp_lce_par */
static DEFINE_SPINLOCK(blk_ev_lock);	/* the event queue lock (vendor t32_small_bss) */
static bool blk_lce_on, blk_tmo_on, blk_defog_on;
static t32_intp_fn blk_irq[T32_INTP_BITS];	/* vendor t32_data_e3b50 (system_irq_func_set) */
static struct t32_intp_glob blk_g;
static struct t32_event_q *blk_q;
static struct completion blk_done[T32_EV_CHANS];
static void *blk_buf[3];			/* curve, statistics, histogram (cached kernel addresses) */

static unsigned int lce_mxu = 1;
module_param(lce_mxu, uint, 0644);
MODULE_PARM_DESC(lce_mxu, "1 (default): LCE v4 tile groups with MXU2 like the vendor (after a bit-exact selftest per stream); 0: scalar C");

#ifdef CONFIG_MIPS
/* the Ingenic 3.10 kernel (arch/mips/xburst/common/mxu.c), as imported by the vendor ko */
void kernel_mxu_begin_partial(unsigned int num_regs);
void kernel_mxu_end(void);
static void drv_mxu_begin(void) { kernel_mxu_begin_partial(0); }
static void drv_mxu_end(void) { kernel_mxu_end(); }
#define DRV_MXU drv_mxu_begin, drv_mxu_end
#else
#define DRV_MXU NULL, NULL
#endif

static u32 drv_rd(u32 reg) { return t32_hw_rd(reg); }
static void drv_wr(u32 ch, u32 reg, u32 val) { (void)ch; t32_hw_wr(reg, val); }

/* private_dma_cache_sync (0, p, len, DMA_BIDIRECTIONAL): write back and invalidate */
static void drv_sync(void *p, u32 len)
{
#ifdef CONFIG_MIPS
	dma_cache_wback_inv((unsigned long)p, len);
#else
	(void)p; (void)len;
#endif
}

static u32 drv_lock(void)
{
	unsigned long f;

	spin_lock_irqsave(&blk_par_lock, f);
	return (u32)f;
}

static void drv_unlock(u32 f) { spin_unlock_irqrestore(&blk_par_lock, (unsigned long)f); }

static void blk_ev_work_fn(struct work_struct *w);
static DECLARE_WORK(blk_ev_work, blk_ev_work_fn);

static void drv_push(u32 ch, const struct t32_event *ev)
{
	if (t32_event_push(blk_q, ch, ev))
		t32_blk_stats.ev_full++;
	else
		schedule_work(&blk_ev_work);
}

static const struct t32_blk_ops drv_ops = { drv_rd, drv_wr, drv_sync, drv_lock, drv_unlock, drv_push, DRV_MXU };

/* ---- the event queue's OS calls ---- */
static void ev_lock_init(void) { }
static void ev_lock(unsigned long *f) { spin_lock_irqsave(&blk_ev_lock, *f); }
static void ev_unlock(unsigned long f) { spin_unlock_irqrestore(&blk_ev_lock, f); }
static void ev_comp_init(u32 ch) { init_completion(&blk_done[ch]); }
static void ev_complete(u32 ch) { complete(&blk_done[ch]); }
static long ev_wait(u32 ch, u32 t) { return (long)wait_for_completion_timeout(&blk_done[ch], t); }
static void ev_restart(void) { isp_printf(2, "tx-isp-t32: block event wait interrupted\n"); }

static const struct t32_event_ops ev_ops = {
	ev_lock_init, ev_lock, ev_unlock, ev_comp_init, ev_complete, ev_wait, ev_restart,
};

/* the vendor's event thread for the block events: drain channel 0 */
static bool blk_mx_pending;	/* MXU2 selftest due (set at attach, run by the event work) */
static void blk_mx_check(void);

static void blk_ev_work_fn(struct work_struct *w)
{
	(void)w;
	if (READ_ONCE(blk_mx_pending) && READ_ONCE(blk_lce_on)) {
		blk_mx_pending = false;
		blk_mx_check();
	}
	while (READ_ONCE(blk_lce_on) && !t32_event_work_empty(blk_q, 0)) {
		t32_event_process(blk_q, 0);
		t32_blk_stats.events++;
	}
}

/* status word 0x30028 of the ISP interrupt: the registered block bits, in the hard interrupt */
void t32_blk_irq(u32 sta)
{
	unsigned long f;
	u32 on = 0;

	if (!(sta & T32_BLK_IRQ_MASK))
		return;
	spin_lock_irqsave(&blk_lock, f);
	if (blk_lce_on && t32_pp_on(T32_PP_LCE)) {
		on |= T32_BLK_IRQ_LCE_BITS;
		if (sta & (1U << T32_BLK_IRQ_LCE))
			t32_blk_stats.lce_irqs++;
		if (sta & (1U << T32_BLK_IRQ_LSF))
			t32_blk_stats.lsf_irqs++;
	}
	if (blk_tmo_on && t32_pp_on(T32_PP_TMO))
		on |= T32_BLK_IRQ_TMO_BITS;
	if (blk_defog_on && t32_pp_on(T32_PP_DEFOG))
		on |= T32_BLK_IRQ_DEFOG_BITS;
	if (sta & on)
		t32_blk_dispatch(&blk_g, blk_irq, sta & on, 0);
	spin_unlock_irqrestore(&blk_lock, f);
}

/* tx_isp_t32_hw.c: the three LCE DMA buffers (kept until module exit) */
void t32_blk_lce_bufs(void *curve, void *stat, void *hist)
{
	blk_buf[0] = curve;
	blk_buf[1] = stat;
	blk_buf[2] = hist;
}

/* stop the LCE block paths (state about to be freed); process context */
void t32_blk_lce_detach(void)
{
	unsigned long f;

	spin_lock_irqsave(&blk_lock, f);
	blk_lce_on = false;
	blk_irq[T32_BLK_IRQ_LCE] = NULL;
	blk_irq[T32_BLK_IRQ_LSF] = NULL;
	spin_unlock_irqrestore(&blk_lock, f);
	cancel_work_sync(&blk_ev_work);
	if (blk_q)
		t32_event_init(blk_q, 0);	/* drop events of the old state */
}

#define BLK_MX_FRAMES		2
#define BLK_MX_HIST_BYTES	(576 * 64)	/* histogram area: 576 tiles x 32 u16 bins */
#define BLK_MX_WORK		(T32_LCE_V4_PREV + 576 * 20)
#define BLK_MX_SEED		0x1322u
#define BLK_MX_PEAK		3000		/* the mixed frame adds this to one bin per tile */

/*
 * MXU2 selftest of the v4 groups (#1322): t32_lce_v4 on the state's parameters and band table, two synthetic frames
 * (frame 0 mixed: 10-bit bins plus a peak in the tile-diagonal bin; frame 1 full 16-bit saturating; random bytes
 * outside the histograms / previous rows), scalar and MXU2; 1 when every work byte and the scratch match.
 */
static int blk_mx_selftest(const u8 *st)
{
	const u8 *par = st + T32_LCP_PARAMS;
	u8 *work_scalar = vmalloc(BLK_MX_WORK), *work_mxu = vmalloc(BLK_MX_WORK);
	struct t32_lce_v4_st *st_scalar = vmalloc(sizeof(*st_scalar));
	struct t32_lce_v4_st *st_mxu = vmalloc(sizeof(*st_mxu));
	u32 rng = BLK_MX_SEED, off, frame;
	int ok = !!(work_scalar && work_mxu && st_scalar && st_mxu) && t32_lce_v4_mx_ok(&t32_blk_tab) &&
		 t32_blk.ops->mxu_begin;

	for (frame = 0; ok && frame < BLK_MX_FRAMES; frame++) {
		int rc_scalar, rc_mxu;

		for (off = 0; off < BLK_MX_WORK; off += 2) {
			u32 val;

			rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
			val = off < BLK_MX_HIST_BYTES ? (frame ? rng & 0xffff :
				(rng & 0x3ff) + ((off >> 1) % 32 == (off >> 6) % 32 ? BLK_MX_PEAK : 0)) : rng;
			work_scalar[off] = (u8)val;
			work_scalar[off + 1] = (u8)(val >> 8);
		}
		memcpy(work_mxu, work_scalar, BLK_MX_WORK);
		rc_scalar = t32_lce_v4(par, work_scalar, frame ? 1 : 0, t32_blk.band, &t32_blk_v4_ops, st_scalar);
		t32_blk.ops->mxu_begin();
		rc_mxu = t32_lce_v4(par, work_mxu, frame ? 1 : 0, t32_blk.band, &t32_blk_v4_ops_mx, st_mxu);
		t32_blk.ops->mxu_end();
		ok = rc_scalar == rc_mxu && !memcmp(work_scalar, work_mxu, BLK_MX_WORK) &&
		     !memcmp(&st_scalar->s, &st_mxu->s, sizeof(st_scalar->s));
	}
	vfree(work_scalar);
	vfree(work_mxu);
	vfree(st_scalar);
	vfree(st_mxu);
	return ok;
}

/*
 * The selftest runs in the event work (a kernel thread, like the vendor's isp_fw_process), not in the stream-on
 * ioctl: kernel_mxu_begin_partial saves the current task's live MXU registers into that task, which in a user task
 * with a lazily saved MXU state would overwrite its saved registers.  Before the first soft path of the stream.
 */
static void blk_mx_check(void)
{
	if (blk_mx_selftest(t32_br_ptr(t32_blk.lce_st[0]))) {
		t32_blk.mx = 1;
	} else {
		t32_blk_stats.mx_fail++;
		isp_printf(2, "tx-isp-t32: LCE MXU2 selftest mismatch, scalar LCE path\n");
	}
	t32_blk_stats.mx = t32_blk.mx;
}

/* the LCE part of tisp_lce_init on the state st (vmalloc'd by tx_isp_t32_tisp.c) */
void t32_blk_lce_attach(u8 *st, u32 width, u32 height)
{
	u32 va[3], pa[3];
	unsigned long f;
	int i;

	t32_blk_lce_detach();
	if (!blk_buf[0] || !blk_buf[1] || !blk_buf[2])
		return;
	if (!blk_q) {
		blk_q = kzalloc(sizeof(*blk_q), GFP_KERNEL);
		if (!blk_q)
			return;
		blk_q->ops = &ev_ops;
		t32_event_init(blk_q, 0);
	}
	for (i = 0; i < 3; i++) {
		va[i] = (u32)(uintptr_t)blk_buf[i];
		pa[i] = (u32)virt_to_phys(blk_buf[i]);
	}
	spin_lock_irqsave(&blk_lock, f);
	t32_blk.ops = &drv_ops;
	t32_blk.shadow = t32_data_d03a0;
	t32_blk.mx = 0;
	t32_blk_stats.mx = 0;
	blk_mx_pending = READ_ONCE(lce_mxu) != 0;
	t32_blk_lce_init(0, st, width, height, va, pa, blk_irq, blk_q->handler);
	blk_lce_on = true;
	spin_unlock_irqrestore(&blk_lock, f);
	t32_blk_stats.attaches++;
}

/*
 * tisp_lce_top_change_state (tisp_s_module_control, bit 4 or 10 of the top enable word changed; openimp #717) on the
 * stream's LCE state st (tx_isp_t32_lcetcs.h, oracle t32-lcetcs): mode byte, default curves into the state and the
 * second half of the curve buffer, the control registers.  lce_frame_flag is 1 here: the stream-on list of
 * t32_lce_init already pointed 0xc0a4 at the buffer, as the vendor's first tisp_lce_write_all_reg does.  No lock,
 * as the vendor (the next tisp_lce_par overwrites the curve).  Caller: tx_isp_t32_tisp.c under its lock.
 */
void t32_blk_lce_top_change_state(u8 *st)
{
	static const struct t32_lcetcs_ops ops = { drv_wr, drv_sync };
	u8 flag = 1;
	struct t32_lcetcs l = { st, blk_buf[0], 0, &flag };

	if (!st || !blk_buf[0] || !READ_ONCE(blk_lce_on))
		return;
	l.curve_pa = (u32)virt_to_phys(blk_buf[0]);
	t32_lcetcs_top_change_state(&ops, 0, &l);
}

/*
 * tisp_lce_dn_params_refresh (vendor tx-isp-t32.ko 0x694b0, openimp #534) on the stream's LCE state st with its
 * section sec (the caller copied the new bin's section over it, as tisp_bin_data_parse rewrites tparamsP in
 * place): state word 0 = the section, mode byte +0x22830 = 3, tisp_lce_par_to_used (t32_lce_par_to_used),
 * tisp_lce_curve_init_default (default curves, curve buffer second half, control registers; lce_frame_flag
 * is 1 while streaming).  No lock, as the vendor.  Caller: tx_isp_t32_tisp.c under its lock.
 */
int t32_blk_lce_dn_refresh(u8 *st, u8 *sec)
{
	static const struct t32_lcetcs_ops ops = { drv_wr, drv_sync };
	u8 flag = 1;
	struct t32_lcetcs l = { st, blk_buf[0], 0, &flag };

	if (!st || !sec || !blk_buf[0] || !READ_ONCE(blk_lce_on))
		return -ENODEV;
	l.curve_pa = (u32)virt_to_phys(blk_buf[0]);
	t32_lcetg_wr32(st, (u32)(uintptr_t)sec);
	st[T32_LCETCS_MODE] = 3;
	t32_lce_par_to_used(st, sec);
	t32_lcetcs_curve_init_default(&ops, 0, &l);
	return 0;
}

/* tx_isp_t32_tmo.c: the TMO handlers of bits 9 / 31 (system_irq_func_set of tisp_tmo_init), NULL = off */
void t32_blk_tmo_set(u32 (*tmo)(u32 ch), u32 (*fbf)(u32 ch))
{
	unsigned long f;

	spin_lock_irqsave(&blk_lock, f);
	blk_irq[T32_BLK_IRQ_TMO] = tmo;
	blk_irq[T32_BLK_IRQ_FBF] = fbf;
	blk_tmo_on = tmo || fbf;
	spin_unlock_irqrestore(&blk_lock, f);
}

/* tx_isp_t32_defogd.c: the defog handler of bit 10 (system_irq_func_set of tisp_defog_init), NULL = off */
void t32_blk_defog_set(u32 (*defog)(u32 ch))
{
	unsigned long f;

	spin_lock_irqsave(&blk_lock, f);
	blk_irq[T32_BLK_IRQ_DEFOG] = defog;
	blk_defog_on = defog != NULL;
	spin_unlock_irqrestore(&blk_lock, f);
}

void t32_blk_exit(void)
{
	t32_blk_lce_detach();
	kfree(blk_q);
	blk_q = NULL;
}
