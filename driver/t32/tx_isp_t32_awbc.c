// SPDX-License-Identifier: GPL-2.0
/*
 * T32 per-frame vendor AWB in the driver (openimp #234), behind
 * t32_ported_paths bit 14 (T32_PP_AWB).
 *
 * Stream-on (after the AWB statistics init, t32_awb_stats_init: the vendor
 * tisp_awb_malloc_cfg and tisp_awb_set_hardware_param): the AWB context as
 * tisp_awb_init leaves it (t32_awb_init, tx_isp_t32_awbinit.h, oracle
 * t32_awbinit_oracle) on a copy of the IQ bin AWB section, and its
 * tisp_awb_set_gain register writes.
 *
 * Every AWB statistics interrupt (system irq 3, ISP status bit 3) schedules
 * one AWB frame: tisp_awb_interrupt_static (the buffer the hardware filled,
 * unpacked into the run state) and tisp_awb_process, which the vendor runs
 * from event 12: long_par_update, spec_calculate, long_alogrithm, set_gain
 * (tx_isp_t32_awbproc.h, oracles t32_awbpr1..3).  Its register writes go
 * out in order (direct mode).  The colour temperature of the vendor's
 * event 11 goes to the ct fan-out (tisp_ct_update, tx_isp_t32_ctup.c,
 * behind bit 15) after the frame, and stays readable: t32_awbc_ct().
 *
 * The AE inputs (vendor event thread): t32_awbc_ev (AE event 6 ->
 * tisp_long_ev_update -> tisp_awb_ev_update: st ev = EV >> 10) and
 * t32_awbc_tgain (AE event 4 -> tisp_long_tgain_update ->
 * tisp_awb_tgain_update: st tgain and the regional / luma thresholds,
 * tx_isp_t32_awbtg.h, oracle t32_awbtg_oracle), called by the AE work
 * (tx_isp_t32_ae.c) on a change, as the vendor dispatchers do.  Until the
 * first AE frame they keep their init values (ev 400, tgain 1024).
 * Not wired: the RISC-V AWB (f0900 = 0).
 *
 * MXU2 (openimp #1342, #1322): the candidate refinement and the weighted zone sums of the colour temperature
 * detection (phases 5 and 11 of tx_isp_t32_awbdet.h) run with MXU2 between kernel_mxu_begin_partial(0) / kernel_mxu_end, as the vendor's
 * tisp_awb_ct_detect_simd_3, once a selftest in the AWB work (a kernel thread) gave the same bytes as the scalar
 * port; awb_mxu=0 forces the scalar code (also at run time).
 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/vmalloc.h>
#include <linux/mutex.h>
#include <linux/workqueue.h>
#include "tx_isp_t32.h"
#include "tx_isp_t32_awbtg.h"
#include "tx_isp_t32_dn_vis.h"
#include "tx_isp_t32_awb_plus.h"

int isp_printf(unsigned int level, const char *fmt, ...);

struct t32_awbc_drv_stats t32_awbc_stats;

static struct t32_awb_init ai;
static struct t32_awb_ctd *ctd;
static struct t32_awb_proc proc;
static u8 *par_copy;
static struct t32_awb_lumov lumov;	/* the vendor e16c4 words (word 0 = a custom AWB library is open, awbc_calgo) */
static bool awbc_calgo;		/* #2516; survives a stream restart, as the library does */
static const u8 *stat_bufs;
static u16 counter;
static u32 last_ct;
static bool ready, ct_valid;
static DEFINE_MUTEX(awbc_lock);

static unsigned int awb_mxu = 1;
module_param(awb_mxu, uint, 0644);
MODULE_PARM_DESC(awb_mxu, "1 (default): AWB ct detection candidate refinement and weighted sums with MXU2 like the vendor (after a bit-exact selftest per stream); 0: scalar C");
static bool mx_tested, mx_ok;	/* selftest of this stream run / passed (#1342) */

#ifdef CONFIG_MIPS
/* the Ingenic 3.10 kernel (arch/mips/xburst/common/mxu.c), as imported by the vendor ko */
void kernel_mxu_begin_partial(unsigned int num_regs);
void kernel_mxu_end(void);
static void awbc_mxu_begin(void) { kernel_mxu_begin_partial(0); }
static void awbc_mxu_end(void) { kernel_mxu_end(); }
#define AWBC_MXU_BEGIN awbc_mxu_begin
#define AWBC_MXU_END awbc_mxu_end
#else
#define AWBC_MXU_BEGIN NULL
#define AWBC_MXU_END NULL
#endif

/* ---- the hooks of t32_awb_init ---- */
static void *drv_alloc(void *p, u32 size)
{
	(void)p;
	return size > 0x10000 ? vzalloc(size) : kzalloc(size, GFP_KERNEL);	/* the run state is 117 KiB */
}
static void drv_riscv(void *p, u32 ch) { (void)p; (void)ch; }		/* no RISC-V AWB (f0900 = 0) */
static void drv_hw_param(void *p, u32 ch) { (void)p; (void)ch; }	/* written by t32_awb_stats_init */
static void drv_irq_set(void *p, u32 ch, u32 irq) { (void)p; (void)ch; (void)irq; }	/* t32_isp_irq kicks */
static void drv_event_set(void *p, u32 ch, u32 ev) { (void)p; (void)ch; (void)ev; }	/* the work runs the process */
static void drv_print(void *p, int ok)
{
	(void)p;
	if (!ok)
		isp_printf(2, "tx-isp-t32: no memory for the AWB context\n");
}
static const struct t32_awb_init_ops drv_init_ops = {
	NULL, drv_alloc, drv_riscv, drv_hw_param, drv_irq_set, drv_event_set, drv_print,
};

/*
 * p = the bank register value of this frame (tisp_awb_interrupt_static reads 0x1608c once, syncs that bank and
 * parses it): handed back for 0x1608c so the parsed bank is the synced one (#1322)
 */
#define AWBC_BANK_REG 0x1608cU
static u32 drv_rd(void *p, u32 reg)
{
	if (p && reg == AWBC_BANK_REG)
		return *(const u32 *)p;
	return t32_hw_rd(reg);
}

static void awbc_free(void)
{
	kfree(ai.tbl); kfree(ai.ctx); kfree(ai.mode); kfree(ai.a.hw);
	vfree(ai.a.st);
	vfree(ctd);
	kfree(par_copy);
	memset(&ai, 0, sizeof(ai));
	ctd = NULL;
	par_copy = NULL;
	ct_valid = false;
}

/* in the AWB work (kernel thread), under awbc_lock: the MXU2 selftest once per stream, then the flag per frame */
static void awbc_mx_set(void)
{
	void (*b)(void) = AWBC_MXU_BEGIN, (*e)(void) = AWBC_MXU_END;

	if (!READ_ONCE(awb_mxu) || !b) {
		ctd->mx = 0;
		return;
	}
	if (!mx_tested) {
		struct t32_awb_par *p = vmalloc(2 * sizeof(*p));
		struct t32_awb_state *s = vmalloc(2 * sizeof(*s));

		mx_tested = true;
		mx_ok = p && s && t32_awb_refine_mx_selftest(ai.a.par, p, p + 1, s, s + 1, b, e) &&
			t32_awb_sums_mx_selftest(ai.a.par, p, s, ctd, b, e);
		vfree(p);
		vfree(s);
		if (!mx_ok) {
			t32_awbc_stats.mx_fail++;
			isp_printf(2, "tx-isp-t32: AWB MXU2 selftest mismatch, scalar AWB ct detection\n");
		}
	}
	ctd->mx = mx_ok ? T32_AWB_MX_ON : 0;
	ctd->mx_begin = b;
	ctd->mx_end = e;
	t32_awbc_stats.mx = mx_ok;
}

/* openimp #1348: one record of the AWB decision ring (proc of the frame that just ran) */
static unsigned int diag_frames;
static void awbc_diag_rec(int rc, const struct t32_awb_lgdiag *ld)
{
	struct t32_awb_diagrec r;

	r.frame = diag_frames - 1;
	r.rc = (signed char)(rc ? -1 : proc.rc);
	r.path = (signed char)proc.path;
	r.valid0 = (u8)ld->valid0;
	r.d = ld->d;
	r.gr = ld->gr;
	r.gb = ld->gb;
	r.wb_r = ai.a.par->wb_r;
	r.wb_b = ai.a.par->wb_b;
	r.cnt = (u8)ai.a.par->lg_cnt_a;
	r.have = ai.a.st->lg_have;
	r.calm = ai.a.st->lg_calm;
	r.ringeq = ai.a.st->ring_r[13] == ai.a.st->ring_r[14] && ai.a.st->ring_b[13] == ai.a.st->ring_b[14];
	r.avg_r = ai.a.st->avg[0];
	r.avg_b = ai.a.st->avg[1];
	r.ct = (u16)ai.a.par->ct;
	r.gain_r = ai.a.hw->gain_r;
	r.gain_b = ai.a.hw->gain_b;
	t32_awb_diag_push(&r);
}

/*
 * openimp #1348 awb_recover (beyond vendor, default 0 = vendor).  Box 2026-12-11 (decision ring): st.lg_calm stays 1
 * after a calm frame (only a history start clears it, t32_awb_lg_apply), so once the zone means stop moving by
 * >= lg_still (1) per frame the still gate (t32_awb_lg_gate) returns early on every frame.  After a CT step the gains
 * then freeze wherever the last detection left them, often on a target taken while the lamps were still fading
 * (ring: rc 1, lg_cnt_a 1, gains 491/535 or 456/584 for 45 s at 3000 K, grey dE00 9-11).  Frame-noise dependent; the
 * vendor port behaves the same.  The scene colour reference = the zone means (st.avg[0] / [1]) when the gains last
 * changed (apply paths 3 .. 6) or when awb_recover last acted.  With awb_recover = N:
 *  - N frames in a row left at the still gate with an unfinished gain transition (lg_cnt_a != 0), or with the means
 *    > T32_AWB_RECOVER_THR from the reference: lg_calm is cleared once (the next frame runs the detection);
 *  - N frames in a row held by apply path 2 while the means are that far away: the history is restarted (lg_have = 0).
 * Box r1211e: 0 fired during the dimming sweep, and the sweep excursion with awb_recover 25 / 0 is the same (9.59 %):
 * the larger excursion than the vendor is the open AWB following the light while the vendor AWB stays put.
 */
static u16 rec_ref_r, rec_ref_b;
static unsigned int rec_cnt, rec_armed;
static void awbc_recover(int rc)
{
	if (t32_awb_recover_step(ACCESS_ONCE(awb_recover), rc, &proc.rc, &proc.path, &ai.a, &rec_ref_r, &rec_ref_b,
				 &rec_cnt, &rec_armed))
		awb_recover_fired++;
}

/* event 11 (tisp_ct_update) behind this frame's AE events, as in the vendor's queue: the BCSH write request depends on the order (#2702) */
static u32 ct_new;
static void awbc_ct_fn(struct work_struct *w)
{
	(void)w;
	t32_ctup_run(READ_ONCE(ct_new));
}
static DECLARE_WORK(awbc_ct_work, awbc_ct_fn);

static void awbc_work_fn(struct work_struct *w)
{
	unsigned int i;
	u32 bank;
	int rc, satw_on;
	u16 satw_save;
	unsigned int dg;
	struct t32_awb_lgdiag ldiag;

	(void)w;
	mutex_lock(&awbc_lock);
	if (!ready || !t32_pp_on(T32_PP_AWB)) {
		mutex_unlock(&awbc_lock);
		return;
	}
	awbc_mx_set();
	bank = t32_hw_rd(AWBC_BANK_REG);
	t32_hw_stat_sync(stat_bufs + (bank & 3) * T32_AWB_STAT_BUF_BYTES, T32_AWB_STAT_BUF_BYTES);
	satw_on = t32_awb_plus_enter_wb(ai.a.par, ACCESS_ONCE(awb_sat_weight), &satw_save, &t32_awb_lg_sat_wb);	/* oimp_awb_plus, default off */
	dg = ACCESS_ONCE(awb_diag);
	if (unlikely(dg)) {	/* openimp #1348: decision ring, read-only */
		memset(&ldiag, 0xff, sizeof(ldiag));
		t32_awb_lg_diag = &ldiag;
	}
	rc = t32_awb_frame(&ai, ctd, drv_rd, &bank, stat_bufs, &counter, &proc);
	t32_awb_lg_diag = NULL;
	t32_awb_plus_leave_wb(ai.a.par, satw_on, satw_save, &t32_awb_lg_sat_wb);
	awb_sat_bin = ai.a.par->sat_mode;
	if (unlikely(dg) && !(diag_frames++ % dg))
		awbc_diag_rec(rc, &ldiag);
	awbc_recover(rc);	/* openimp #1348, default off */
	if (rc) {
		t32_awbc_stats.refused++;	/* the vendor would read past one of its tables */
		mutex_unlock(&awbc_lock);
		return;
	}
	if (unlikely(ACCESS_ONCE(dn_vis)))	/* observer, read-only on the zone tables */
		t32_awb_dn_vis(&ai.a);
	for (i = 0; i < proc.nw; i++)
		t32_hw_wr(proc.w[i].reg, proc.w[i].val);
	last_ct = proc.ev.ct;
	ct_valid = true;
	t32_awbc_stats.frames++;
	t32_awbc_stats.writes += proc.nw;
	t32_awbc_stats.ct = proc.ev.ct;
	t32_awbc_stats.gain_r = ai.a.hw->gain_r;
	t32_awbc_stats.gain_b = ai.a.hw->gain_b;
	mutex_unlock(&awbc_lock);
	WRITE_ONCE(ct_new, proc.ev.ct);
	schedule_work(&awbc_ct_work);	/* event 11: tisp_ct_update */
	t33_calgo_awb_tick();	/* a custom AWB library (#2516): the statistics of this frame are ready */
}
static DECLARE_WORK(awbc_work, awbc_work_fn);

/* the AWB statistics interrupt */
void t32_awbc_kick(void)
{
	if (READ_ONCE(ready))
		schedule_work(&awbc_work);
}

/* stream-on, after t32_awb_stats_init: sec = the IQ bin AWB section (6740 B), bufs = the four statistics buffers */
int t32_awbc_attach(const u8 *sec, u32 width, u32 height, const u8 *bufs)
{
	struct t32_stats_write w[T32_AWB_MAX_WRITES];
	int n, i, ret = 0;

	t32_awbc_detach();
	mutex_lock(&awbc_lock);
	memset(&t32_awbc_stats, 0, sizeof(t32_awbc_stats));
	mx_tested = mx_ok = false;
	counter = 0;
	memset(&lumov, 0, sizeof(lumov));
	par_copy = kmemdup(sec, sizeof(struct t32_awb_par), GFP_KERNEL);
	ctd = vzalloc(sizeof(*ctd));
	if (!par_copy || !ctd || !bufs) {
		ret = -ENOMEM;
		goto out;
	}
	n = t32_awb_init(&ai, 0, par_copy, width, height, 0, &drv_init_ops, w);
	if (n < 0) {
		ret = n;
		goto out;
	}
	for (i = 0; i < n; i++)
		t32_hw_wr(w[i].reg, w[i].val);
	stat_bufs = bufs;
out:
	if (ret)
		awbc_free();
	WRITE_ONCE(ready, !ret);
	mutex_unlock(&awbc_lock);
	return ret;
}

void t32_awbc_detach(void)
{
	WRITE_ONCE(ready, false);
	cancel_work_sync(&awbc_work);
	cancel_work_sync(&awbc_ct_work);
	mutex_lock(&awbc_lock);
	awbc_free();
	mutex_unlock(&awbc_lock);
}

/* the colour temperature of the last AWB frame (vendor event 11); false before the first one */
bool t32_awbc_ct(u32 *ct)
{
	bool v;

	mutex_lock(&awbc_lock);
	v = ready && ct_valid;
	if (v)
		*ct = last_ct;
	mutex_unlock(&awbc_lock);
	return v;
}

/* AE event 6 (tisp_long_ev_update -> tisp_awb_ev_update): the low EV word */
void t32_awbc_ev(u32 ev)
{
	mutex_lock(&awbc_lock);
	if (ready && t32_pp_on(T32_PP_AWB)) {
		t32_awb_ev_update(&ai.a, ev);
		t32_awbc_stats.ev_updates++;
	}
	mutex_unlock(&awbc_lock);
}

/* AE event 4 (tisp_long_tgain_update -> tisp_awb_tgain_update): the low gain word, log2 Q16 */
void t32_awbc_tgain(u32 gain)
{
	struct t32_stats_write w[T32_AWBTG_MAX_WRITES];
	unsigned int n, i;

	mutex_lock(&awbc_lock);
	if (ready && t32_pp_on(T32_PP_AWB)) {
		lumov.w[0] = awbc_calgo;
		n = t32_awb_tgain_apply(&ai.a, &lumov, gain, w);
		for (i = 0; i < n; i++)
			t32_hw_wr(w[i].reg, w[i].val);
		t32_awbc_stats.tgain_updates++;
		t32_awbc_stats.writes += n;
	}
	mutex_unlock(&awbc_lock);
}

/*
 * tisp_awb_dn_params_refresh (vendor tx-isp-t32.ko, Ghidra t32 0x4f1b8; openimp #534) on the live AWB, through the
 * oracle-checked port t32_awb_dn_params_refresh: the vendor points the context at tparamsP + 0xd40, which
 * tisp_bin_data_parse rewrote with the new bin; here the new section is copied over the AWB's section copy.
 * Hooks: tisp_awb_params_refresh = t32_awbi_params_refresh (zone divisors / tables from the sensor size);
 * tisp_awb_set_hardware_param (0x4c15c, unless frozen): the zone registers 0x16040 .. 0x16060, 0x16088, 0x160f4
 * from the section (+0xc70 ..), then tisp_awb_set_regional_threshold and tisp_awb_set_lum_th_freq at the
 * block's gain (t32_awb_tgain_apply); no RISC-V AWB.  Returns 1 when refreshed.
 */
static u32 dn_h(const u8 *p, u32 o)
{
	return p[o] | (u32)p[o + 1] << 8;
}

/* four u16 fields: +6 << 24 | +4 << 16 | +2 << 8 | +0 (the vendor ORs the u16 values, no masks) */
static u32 dn_b4(const u8 *p, u32 o)
{
	return dn_h(p, o + 6) << 24 | dn_h(p, o + 4) << 16 | dn_h(p, o + 2) << 8 | dn_h(p, o);
}

static void dn_call(void *priv, u32 id, u32 ch, u32 arg, struct t32_stats_write *w, unsigned int *n)
{
	struct t32_awb *a = priv;
	const u8 *p = a->par->raw + 3184;	/* vendor par + 0xc70 */

	(void)ch;
	(void)arg;
	if (id == T32_AWB_CALL_PARAMS_REFRESH) {
		t32_awbi_params_refresh(a);
		return;
	}
	if (id != T32_AWB_CALL_SET_HARDWARE_PARAM)
		return;
	t32_awbi_w(w, n, 0x16040, dn_h(p, 4) << 16 | dn_h(p, 0));
	t32_awbi_w(w, n, 0x16044, dn_b4(p, 8));
	t32_awbi_w(w, n, 0x16048, dn_b4(p, 16));
	t32_awbi_w(w, n, 0x1604c, dn_b4(p, 24));
	t32_awbi_w(w, n, 0x16050, dn_h(p, 6) << 24 | dn_h(p, 36) << 16 | dn_h(p, 34) << 8 | dn_h(p, 32));
	t32_awbi_w(w, n, 0x16054, dn_b4(p, 38));
	t32_awbi_w(w, n, 0x16058, dn_b4(p, 46));
	t32_awbi_w(w, n, 0x1605c, dn_b4(p, 54));
	t32_awbi_w(w, n, 0x16060, dn_h(p, 2) << 24 | dn_h(p, 66) << 16 | dn_h(p, 64) << 8 | dn_h(p, 62));
	t32_awbi_w(w, n, 0x16088, 0x01010103 | (u32)p[92] << 12);
	t32_awbi_w(w, n, 0x160f4, p[106] | p[107] << 8 | p[108] << 16 | (u32)p[109] << 24);
	lumov.w[0] = awbc_calgo;
	*n += t32_awb_tgain_apply(a, &lumov, a->st->tgain, w + *n);
}

int t32_awbc_dn_refresh(const u8 *sec, u32 len)
{
	struct t32_stats_write w[16 + T32_AWBTG_MAX_WRITES];
	struct t32_awb_ops ops = { NULL, dn_call };
	unsigned int n, i;

	if (!sec || len < sizeof(struct t32_awb_par))
		return 0;
	mutex_lock(&awbc_lock);
	if (!ready || !par_copy) {
		mutex_unlock(&awbc_lock);
		return 0;
	}
	ops.priv = &ai.a;
	memcpy(par_copy, sec, sizeof(struct t32_awb_par));
	n = t32_awb_dn_params_refresh(&ai.a, &ops, 0, par_copy - T32_AWBI_PAR_OFF, 0, w);
	for (i = 0; i < n; i++)
		t32_hw_wr(w[i].reg, w[i].val);
	t32_awbc_stats.writes += n;
	t32_awbc_stats.dn_refreshes++;
	mutex_unlock(&awbc_lock);
	return 1;
}

/*
 * The tuning controls (tx_isp_t32_tunblk.c) on the live AWB blocks, as the
 * vendor AWB API sees them: e16b4[ch] words 0 / 1 / 2 = par (the IQ bin
 * section copy), run state, mode block; dd0a4[ch] = par - 3392 (the API
 * reaches the tuning copy only at +3408 .. +3420, i.e. par + 16 .. + 28).
 * t32_awbc_api_get takes the AWB lock (false and unlocked when the per-frame
 * AWB is not attached).
 */
bool t32_awbc_api_get(struct t32_awb_ctx *c)
{
	mutex_lock(&awbc_lock);
	if (!ready) {
		mutex_unlock(&awbc_lock);
		return false;
	}
	c->tune = (u8 *)ai.a.par;
	c->sec = ai.a.st->raw;
	c->mode = (u32 *)ai.mode;
	c->base = (u8 *)ai.a.par - T32_AWBI_PAR_OFF;
	return true;
}

void t32_awbc_api_put(void)
{
	mutex_unlock(&awbc_lock);
}

/*
 * #2516: the red / blue gain the AWB applies now, as on the T33.  The vendor hands a library the measured gain also
 * while the library's own result is applied (0x3fd6c: state + 0x1a464).  Caller holds the API lock.
 */
void t33_awbc_cur_gain(u32 *r, u32 *b)
{
	const struct t32_awb *a = &ai.a;

	if (a->hw->fixed == 1) {
		*r = a->hw->fixed_r;
		*b = a->hw->fixed_b;
	} else if (a->st->mode >= 1 && a->st->mode <= 8) {
		*r = a->st->man_r;
		*b = a->st->man_b;
	} else {
		*r = a->hw->gain_r;
		*b = a->hw->gain_b;
	}
}

static void awbc_lum_apply(void)
{
	struct t32_stats_write w[T32_AWBTG_MAX_WRITES];
	unsigned int i, n;

	lumov.w[0] = awbc_calgo;
	n = t32_awb_set_lum_th_freq(&ai.a, &lumov, w);
	for (i = 0; i < n; i++)
		t32_hw_wr(w[i].reg, w[i].val);
}

/*
 * #2516: the brightness window of a custom AWB library (vendor tisp_awb_algo_getinfo 0x3fd6c, words +0x18 / +0x1c of
 * the request): a new minimum / maximum goes to tisp_awb_set_lum_th_freq, th gets the window in use { min, max, mid }.
 * Caller holds the API lock.
 */
void t32_awbc_calgo_lum(u32 *th)
{
	if (th[0] != lumov.w[1] || th[1] != lumov.w[3]) {
		lumov.w[1] = th[0];
		lumov.w[3] = th[1];
		awbc_lum_apply();
	}
	th[0] = lumov.w[1];
	th[1] = lumov.w[3];
	th[2] = lumov.w[2];
}

/* the library opens / closes; the close puts the window of the tuning bin back (the vendor keeps the last one) */
void t32_awbc_calgo_open(bool on)
{
	mutex_lock(&awbc_lock);
	awbc_calgo = on;
	if (!on && ready)
		awbc_lum_apply();
	mutex_unlock(&awbc_lock);
}

/* tisp_awb_set_start's tail call tisp_awb_set_gain (lock held): the gains from the new start values */
void t32_awbc_api_set_gain(void)
{
	struct t32_stats_write w[T32_AWB_MAX_WRITES];
	unsigned int i, n = t32_awb_set_gain(&ai.a, w);

	for (i = 0; i < n; i++)
		t32_hw_wr(w[i].reg, w[i].val);
}
