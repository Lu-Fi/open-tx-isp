// SPDX-License-Identifier: GPL-2.0
/*
 * T32 per-frame vendor AE in the driver (openimp #234): the AE chain of
 * tx_isp_t32_aechain.h (oracle t32_aechain_oracle) on the AE context that
 * tx_isp_t32_tisp.c builds at stream-on (t32_pf_attach_ae), behind
 * t32_ported_paths bit 10 (T32_PP_AE).
 *
 * Every AE zone statistics interrupt (system irq 4, ISP status bit 4)
 * schedules one AE frame: tisp_ae_interrupt_static (with
 * tisp_ae_long_ev_alloc once the AE tune ran: e1510 = 1) and then the AE
 * process the vendor runs from event 1 (tisp_ae_calc_process).  Their
 * register writes go out in order (direct mode).  The sensor entries of the
 * dd2d4 block go to the sensor driver as the ISP core's ops do:
 * +124 alloc again -> the sensor's alloc_again callback, +168 / +184 set the
 * integration time / gain register value of the packed word
 * it | again << 16, which is queued once per change and handed to the sensor
 * (TX_ISP_EVENT_SENSOR_EXPO) at the next frame start (openimp #1327, below);
 * +212 the frame rate.  Event 4 (the long
 * total gain, log2 Q16) is kept for the per-frame block refresh
 * (t32_long_tgain_update in tx_isp_t32_tisp.c), which used the fixed
 * tisp_tgain before; on a change it also goes to the AWB (tisp_awb_tgain_update,
 * t32_awbc_tgain).  Event 6 (the long EV) runs tisp_long_ev_update
 * (t32_ctup_ev: AWB, CCM, BCSH; gamma / defog / TMO / WDR not wired); event 5
 * (again) is not wired yet.
 *
 * The vendor runs the interrupt part in the IRQ and the process in its event
 * thread; here both run in one work item (the sensor calls sleep on I2C).
 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/mutex.h>
#include <linux/workqueue.h>
#include <linux/sched.h>
#include <linux/wait.h>
#include <linux/delay.h>
#include <linux/kthread.h>
#include <linux/completion.h>
#include <linux/spinlock.h>
#include <linux/ktime.h>

#include "tx_isp_t32.h"
#include "tx_isp_t32_aespeed.h"
#include "tx_isp_t32_aekeep.h"
#include "tx_isp_t32_aestart.h"
#include "tx_isp_t32_flkplus.h"
#include "tx_isp_t32_aechain.h"
#include "tx_isp_t32_libwrap.h"
#include "tx_isp_t32_aesns.h"
#include "tx_isp_t32_abi.h"

int isp_printf(unsigned int level, const char *fmt, ...);

struct t32_aec_drv_stats t32_aec_stats;

static struct t32_aec aec;
static DEFINE_MUTEX(aec_lock);
static bool aec_ready;
static u32 aec_it, aec_ag, aec_sent;
static u32 aec_last_expo;	/* the last word the sensor took (#2533) */
#define T32_AEC_HOLD	3U	/* frames until a new exposure shows in the statistics */
static u32 aec_tgain;
static bool aec_tgain_valid;
static u32 aec_last_tg;		/* vendor tisp_long_tgain_update's last low gain word */
static u8 aec_wsel[2];			/* vendor e1570[ch]: the two AE weight selectors */
static unsigned int aec_api_busy;	/* tuning API calls on the blocks (t32_aec_api_get .. _put) */
static DECLARE_WAIT_QUEUE_HEAD(aec_api_wq);
/*
 * The live sensor block for TX_ISP_EVENT_SYNC_SENSOR_ATTR (t32_aec_sensor_sync).  Its own lock, not aec_lock:
 * the sync comes from the sensor's set_fps, which the AE work and t32_aec_tisp_set_fps call under aec_lock.
 */
#define T32_AEC_R_PAR_TRIG	1285U
/*
 * The AE histogram block (vendor .data tisp_ae_hist, tx-isp-t32.ko .data + 0x37a0) is not zero at load: bytes 1044..1051
 * hold the 5-bin thresholds 13 / 64 / 144 / 192 and 15 / 15 (tisp_ae_get_hist_bin / set_hist_bin, api_ae_long_process).
 * A zeroed block put the whole 5-bin histogram of GetAeStatistics into the last bin until SetStatisConfig (#859).
 */
#define T32_AEC_HIST_BIN_OFF	1044U
static u8 aec_hist_bin[8] = { 13, 64, 144, 192, 15, 15, 0, 0 };
static DEFINE_MUTEX(aec_sync_lock);
static u8 *aec_sync_S, *aec_sync_R;

static u32 drv_rd(u32 ch, u32 reg) { (void)ch; return t32_hw_rd(reg); }
static u32 drv_sys(u32 reg) { return t32_hw_rd(reg); }

static void aec_expo_update(void);

static u32 drv_sensor(u32 off, u32 arg, u8 *info)
{
	u32 reg, r;

	switch (off) {
	case T32_SNS_ALLOC_AGAIN:
		r = t32_core_sensor_alloc_again(arg, &reg);
		t32_wr16(info, 4, (u16)reg);
		return r;
	case T32_SNS_SET_AGAIN:
		aec_ag = arg & 0xffff;
		aec_expo_update();	/* queued here, as the vendor setters do (#1327) */
		return 0;
	case T32_AEC_SNS_SET_IT:
		aec_it = arg & 0xffff;
		return 0;
	case T32_SNS_SET_FPS:
		t32_aec_stats.fps_sets++;
		return (u32)t32_core_sensor_set_fps(arg);
	}
	return 0;
}

/*
 * The AE events as the vendor's event thread dispatches them (handler words:
 * 64-bit value = ev[4] | ev[5] << 32, then ev[6], ev[7]): event 6 ->
 * tisp_long_ev_update (t32_ctup_ev); event 4 -> tisp_long_tgain_update, whose
 * AWB part runs when the low gain word changed or the high one is set.
 */
static void drv_event_run(const u32 *ev)
{
	t32_aec_stats.events++;
	if (ev[2] == 6)		/* tisp_long_ev_update: AWB / CCM / BCSH (tx_isp_t32_ctup.c) */
		t32_ctup_ev(ev[4], ev[5], ev[6], ev[7]);
	if (ev[2] == 4) {
		aec_tgain = ev[4];
		aec_tgain_valid = true;
		if (ev[4] != aec_last_tg || ev[5]) {
			aec_last_tg = ev[4];
			t32_awbc_tgain(ev[4]);	/* tisp_awb_tgain_update */
		}
		t32_pf_kick();	/* tisp_long_tgain_update of this event: the block refresh sees the new gain */
	}
}

/*
 * The vendor pushes the AE events (tisp_event_push) from the interrupt to its event thread
 * (isp_fw_process -> tisp_event_process), FIFO after the AWB event of the same interrupt.  Here
 * they are kept while the AE frame runs (aec_in_work) and run by aec_ev_work on the system
 * workqueue, i.e. after the AWB work queued by the same interrupt (openimp #1327).
 */
#define AEC_EV_MAX 16
static DEFINE_SPINLOCK(aec_ev_lock);
static u32 aec_ev[AEC_EV_MAX][8];
static unsigned int aec_ev_n;
static bool aec_in_work;

static void drv_event(u32 ch, const u32 *ev)
{
	unsigned long fl;

	(void)ch;
	if (!aec_in_work) {
		drv_event_run(ev);
		return;
	}
	spin_lock_irqsave(&aec_ev_lock, fl);
	if (aec_ev_n < AEC_EV_MAX)
		memcpy(aec_ev[aec_ev_n++], ev, sizeof(aec_ev[0]));
	else
		t32_aec_stats.ev_full++;
	spin_unlock_irqrestore(&aec_ev_lock, fl);
	t32_aec_stats.ev_deferred++;
}

static void aec_ev_work_fn(struct work_struct *w)
{
	u32 ev[AEC_EV_MAX][8];
	unsigned long fl;
	unsigned int i, n;

	(void)w;
	spin_lock_irqsave(&aec_ev_lock, fl);
	n = aec_ev_n;
	memcpy(ev, aec_ev, n * sizeof(ev[0]));
	aec_ev_n = 0;
	spin_unlock_irqrestore(&aec_ev_lock, fl);
	mutex_lock(&aec_lock);
	for (i = 0; i < n && aec_ready; i++)
		drv_event_run(ev[i]);
	mutex_unlock(&aec_lock);
}
static DECLARE_WORK(aec_ev_work, aec_ev_work_fn);

static void drv_warn(u32 line)
{
	isp_printf(2, "tx-isp-t32: AE sensor ratio word without integer part, vendor default (line %u)\n", line);
}

static void drv_done(void *d) { (void)d; }

static void drv_sync(const u8 *p, u32 len) { t32_hw_stat_sync(p, len); }

static const struct t32_aec_ops drv_ops = { drv_rd, drv_sys, drv_sensor, drv_event, drv_warn, drv_done, drv_sync };

static void aec_flush(void)
{
	unsigned int i;

	for (i = 0; i < aec.n; i++)
		t32_hw_wr(aec.w[i].reg, aec.w[i].val);
	t32_aec_stats.writes += aec.n;
}

/*
 * Sensor exposure at the frame start (openimp #1327), as the module vendor tx-isp-t32.ko (md5 71bfc866)
 * does it: sensor_set_integration_time (0x13b48) / sensor_set_analog_gain (0x13c6c) only store the packed
 * word it | again << 16 in the core's sensor control list (entry 6, +1328 flag / +1332 value; entries 0 / 3
 * carry again / it for events the gc4653 ko ignores); isp_vic_interrupt_service_routine (0x1da8) completes
 * fs_work_comp on a VIC 0 frame start (0x1e0 bit 4, frame index 0x20c & 7 == 0); fs_work_kthread
 * (0xb693c, SCHED_FIFO 99, wait_for_completion_timeout 200; here a wait queue) runs ispcore_irq_fs_work0
 * (0xb66c8), which sends each pending entry through ispcore_sensor_ops_ioctl (entry 6: 0x2000017) and clears it.  Writing in the AE
 * work instead put the sensor write before or after the next frame start, depending on the work latency:
 * the AE's exposure list then disagreed with the frame that got the exposure (box: overshoot 3-5 % vs 2 %,
 * gain rebound during a lamp fade).
 */
static DEFINE_SPINLOCK(aec_fs_lock);
static u32 aec_fs_val;
static bool aec_fs_pend;
static bool aec_fs_kick;
static struct task_struct *aec_fs_task;
static DECLARE_WAIT_QUEUE_HEAD(aec_fs_wq);	/* the vendor's fs_work_comp */

static u32 aec_kick_fs;		/* fs_wakes at the AE interrupt: the AE frame must finish before the next one */
static ktime_t aec_kick_t;

static void aec_fs_queue(u32 packed)
{
	unsigned long fl;

	spin_lock_irqsave(&aec_fs_lock, fl);
	aec_fs_val = packed;
	aec_fs_pend = true;
	spin_unlock_irqrestore(&aec_fs_lock, fl);
	t32_aec_stats.expo_queued++;
	if (aec_in_work && READ_ONCE(t32_aec_stats.fs_wakes) != READ_ONCE(aec_kick_fs))
		t32_aec_stats.late_expo++;	/* goes out one frame later than the vendor's (queued in its IRQ) */
}

/* the packed word of the last tisp_ae_long_set_sensor_integration_time / tisp_set_ae_long_ag */
static void aec_expo_update(void)
{
	u32 packed = aec_it | aec_ag << 16;

	if (aec.mode == 1 && aec_it && packed != aec_sent) {
		aec_fs_queue(packed);	/* written at the next frame start (#1327) */
		aec_sent = packed;
	}
}

static int aec_fs_thread(void *d)
{
	struct sched_param rt_param = { .sched_priority = 99 };
	unsigned long fl;
	bool pend;
	u32 v;

	(void)d;
	sched_setscheduler(current, SCHED_FIFO, &rt_param);
	while (!kthread_should_stop()) {
		wait_event_interruptible_timeout(aec_fs_wq, READ_ONCE(aec_fs_kick) || kthread_should_stop(), 200);
		if (kthread_should_stop())
			break;
		spin_lock_irqsave(&aec_fs_lock, fl);
		aec_fs_kick = false;
		pend = aec_fs_pend;
		v = aec_fs_val;
		aec_fs_pend = false;
		spin_unlock_irqrestore(&aec_fs_lock, fl);
		if (!pend)
			continue;
		if (!t32_core_sensor_expo(v)) {
			t32_aec_stats.expo_sets++;
			aec_last_expo = v;
		} else
			t32_aec_stats.expo_fail++;
	}
	return 0;
}

/* VIC 0 frame start with frame index 0 (interrupt context) */
void t32_aec_frame_start(void)
{
	if (READ_ONCE(aec_fs_task)) {
		t32_aec_stats.fs_wakes++;
		WRITE_ONCE(aec_fs_kick, true);
		wake_up(&aec_fs_wq);
	}
}

/*
 * One AE frame.  The module vendor ko runs all of it in the hard IRQ: ispcore_interrupt_service_routine
 * (0xb24c4) -> lib_tisp_intp_process (0xa7abc, irq_func_cb[bit]) -> tisp_ae_interrupt_static (0x3270c,
 * system irq 4, set at 0x2e7a0): tisp_ae_long_ev_alloc (sensor words queued, ISP gain words written),
 * tisp_ae_get_statistics and tisp_ae_calc_process (called directly at 0x32818).  Here the sensor calls may
 * sleep, so it runs in the isp_ae_work kthread (SCHED_FIFO 98, below the frame-start sender) that the
 * interrupt wakes.  Before (system workqueue, behind the AWB work of the same interrupt) the frame often
 * ended after the next frame start: exposure and ISP gain one frame late (lamp-on overshoot, #1327).
 */
static void aec_frame(void)
{
	u32 cur;
	s64 us;

	mutex_lock(&aec_lock);
	if (!aec_ready || !t32_pp_on(T32_PP_AE)) {
		mutex_unlock(&aec_lock);
		return;
	}
	/*
	 * tisp_ae_interrupt_hist (vendor tx-isp-t32.ko 0x2ab70, system irq 5): the histogram buffer
	 * 0x1708c & 3 (2 KiB each behind the four zone buffers) unpacked by tisp_ae_get_hist (0x2a9e4)
	 * into the AE block B + 0 (long) / + 1024 (short), as selected by bits 1 / 2 of top register
	 * 0x60.  Not wired before openimp #859: B stayed zero, GetAeStatistics showed one bin.  Run
	 * here, in the AE work, so it never races the AE frame (the vendor takes its spin lock).
	 */
	us = ktime_us_delta(ktime_get(), READ_ONCE(aec_kick_t));
	if (us > t32_aec_stats.lat_max_us && us < 1000000)
		t32_aec_stats.lat_max_us = (u32)us;
	aec_in_work = true;
	cur = t32_hw_rd(T32_AE_CUR);
	t32_hw_stat_sync(aec.zones + 0x4000 + ((cur & 3) << 11), 2048);	/* tisp_ae_interrupt_hist (#1322) */
	t32_ae_interrupt_hist(aec.zones + 0x4000, cur, aec.b.B, t32_hw_rd(0x60), t32_hw_rd(0x60));
	t32_aec_stats.hists++;
	t32_aec_irq(&aec);
	aec_flush();
	if (aec.n && READ_ONCE(t32_aec_stats.fs_wakes) != READ_ONCE(aec_kick_fs))
		t32_aec_stats.late_isp++;	/* ISP gain words after the next frame start (vendor: in its IRQ) */
	t32_aec_calc(&aec);
	aec_flush();
	aec_in_work = false;
	if (READ_ONCE(aec_ev_n))
		schedule_work(&aec_ev_work);	/* the vendor's event thread, after the AWB work of this interrupt */
	t32_aec_stats.frames++;
	t32_aec_stats.mean = t32_st16(aec.b.B, 12366);
	t32_aec_stats.target = t32_st16(aec.b.B, 8570);
	t32_aec_stats.it = t32_ld32(aec.b.R, 576);
	t32_aec_stats.again = t32_ld32(aec.b.R, 580);
	t32_aec_stats.dgain = t32_ld32(aec.b.R, 588);
	t32_aec_stats.tgain = aec_tgain;
	aec_expo_update();	/* normally already queued by the setter */
	mutex_unlock(&aec_lock);
	t33_calgo_ae_tick();	/* a custom AE library (#2516): the statistics of this frame are ready */
}

static bool aec_kick_pend;
static struct task_struct *aec_task;
static DECLARE_WAIT_QUEUE_HEAD(aec_wq);

static int aec_thread(void *d)
{
	struct sched_param rt_param = { .sched_priority = 98 };

	(void)d;
	sched_setscheduler(current, SCHED_FIFO, &rt_param);
	while (!kthread_should_stop()) {
		wait_event_interruptible(aec_wq, READ_ONCE(aec_kick_pend) || kthread_should_stop());
		if (kthread_should_stop())
			break;
		WRITE_ONCE(aec_kick_pend, false);
		aec_frame();
	}
	return 0;
}

/* the AE zone statistics interrupt (interrupt context) */
void t32_aec_kick(void)
{
	if (READ_ONCE(aec_ready) && READ_ONCE(aec_task)) {
		aec_kick_fs = READ_ONCE(t32_aec_stats.fs_wakes);
		aec_kick_t = ktime_get();
		WRITE_ONCE(aec_kick_pend, true);
		wake_up(&aec_wq);
	}
}

/* the live anti-flicker words for the proc line: after the attach, a set and a day/night refresh (#2388) */
static void aec_af_stat(void)
{
	t32_aec_stats.af_en = t32_st16(aec.b.T, T32_AEA_T_AFEN);
	t32_aec_stats.af_step = t32_ld32(aec.b.R, T32_AEA_ST_AFSTEP);
}

/* stream-on, after t32_ae_ctx_init: the blocks stay owned by the caller until t32_aec_detach */
/* attached since t32_aec_attach, until the next t32_aec_detach (the second detach of a stop is a no-op) */
static bool aec_attached;

/* the sensor stops: the pause until the next stream decides how that one starts (openimp #2591) */
void t32_ae_session_off(void)
{
	tx_isp_ae_start_off(&t32_aes, jiffies);
}

/* before the stream-on init (t32_ae_session_expo): the exposure of this stream, to the sensor at once (openimp #2591) */
u32 t32_aec_start_expo(struct t32_ae_keep *k, u32 width, u32 height)
{
	u32 again, v, fps = t32_core_sensor_fps(), us = t32_ae_start_frame_us(fps);

	t32_core_sensor_alloc_again(0, &again);	/* log2: gain 1 */
	mutex_lock(&aec_lock);
	v = t32_ae_start_expo(k, width, height, fps, t32_core_sensor_max_it(), aec_last_expo, again & 0xffff,
			      T32_AEC_HOLD, jiffies, HZ);
	if (v && !t32_core_sensor_expo(v))
		aec_last_expo = v;
	mutex_unlock(&aec_lock);
	if (v)
		usleep_range(us, us + 1000);
	return v;
}

int t32_aec_attach(const struct t32_ae_blk *b, u8 *S, const u8 *zones, bool keep)
{
	int ret = 0;

	u8 roi[4];

	mutex_lock(&aec_lock);
	aec_attached = true;
	if (aec.hist)	/* vendor .data tisp_ae_hist: the histogram thresholds survive tisp_ae_init (#859) */
		memcpy(aec_hist_bin, aec.hist + T32_AEC_HIST_BIN_OFF, sizeof(aec_hist_bin));
	kfree(aec.hist); kfree(aec.comp); kfree(aec.lum);
	memcpy(roi, aec.roi, sizeof(roi));	/* vendor .bss: the face ROI bounds survive tisp_ae_init */
	memset(&aec, 0, sizeof(aec));
	memcpy(aec.roi, roi, sizeof(roi));
	aec.b = *b;
	aec.S = S;
	aec.zones = zones;
	aec.dcw = 1;		/* one pipeline, as t32_pf_attach_ae passes to t32_ae_ctx_init */
	aec.ops = &drv_ops;
	aec.hist = kzalloc(T32_AEC_HIST_BYTES, GFP_KERNEL);
	aec.comp = kzalloc(T32_AEC_COMP_BYTES, GFP_KERNEL);
	aec.lum = kzalloc(T32_AEC_HIST_BYTES, GFP_KERNEL);
	if (aec.hist)
		memcpy(aec.hist + T32_AEC_HIST_BIN_OFF, aec_hist_bin, sizeof(aec_hist_bin));
	aec_it = aec_ag = 0;
	aec_wsel[0] = aec_wsel[1] = 0;
	aec_sent = ~0U;
	if (!keep)
		t32_aes.armed = 0;
	aec_tgain_valid = false;
	aec_last_tg = 0;
	memset(&t32_aec_stats, 0, sizeof(t32_aec_stats));
	if (!zones || !aec.hist || !aec.comp || !aec.lum)
		ret = -ENOMEM;
	if (!ret && !aec_fs_task) {
		struct task_struct *t;

		aec_fs_kick = aec_fs_pend = false;
		t = kthread_run(aec_fs_thread, NULL, "isp_fs_work");
		if (IS_ERR(t))
			ret = PTR_ERR(t);
		else
			WRITE_ONCE(aec_fs_task, t);
	}
	if (!ret && keep && aec_last_expo) {	/* #2533: the last exposure with the first frame start */
		aec_last_expo = t32_ae_keep_expo(aec_last_expo, t32_ld32(S, 72));
		aec_it = aec_last_expo & 0xffff;
		aec_ag = aec_last_expo >> 16;
		aec_sent = aec_last_expo;
		/* its digital gain too: the registers still have the one of the last stream (openimp #2591) */
		t32_hw_wr(T32_AE_REG_A, t32_ae_pair(t32_ld32(b->R, 588)));
		t32_hw_wr(T32_AE_REG_B, t32_ae_pair(t32_ld32(b->R, 588)));
		t32_hw_wr(T32_AE_REG_E, 0xffffffffU);
		aec_fs_queue(aec_last_expo);
	}
	if (!ret && !aec_task) {
		struct task_struct *t;

		aec_kick_pend = false;
		t = kthread_run(aec_thread, NULL, "isp_ae_work");
		if (IS_ERR(t))
			ret = PTR_ERR(t);
		else
			WRITE_ONCE(aec_task, t);
	}
	aec_af_stat();
	WRITE_ONCE(aec_ready, !ret);
	mutex_lock(&aec_sync_lock);
	aec_sync_S = ret ? NULL : S;
	aec_sync_R = ret ? NULL : b->R;
	mutex_unlock(&aec_sync_lock);
	mutex_unlock(&aec_lock);
	return ret;
}

/*
 * Must not run with pf_lock held when the AE is attached: aec_ev_work runs the AE events under aec_lock and
 * their fan-out (tisp_gamma_ev_update -> t32_pf_gamma_ev, the block refreshes) takes pf_lock, so the
 * cancel_work_sync below would wait for a work that waits for pf_lock (stream-stop deadlock, openimp #1352).
 * The stop / reset / attach paths of tx_isp_t32_tisp.c detach first, outside pf_lock; the call from
 * ae_free (under pf_lock) is then a no-op.
 */
void t32_aec_detach(void)
{
	u8 roi[4];

	if (!READ_ONCE(aec_attached))
		return;
	WRITE_ONCE(aec_ready, false);
	mutex_lock(&aec_sync_lock);
	aec_sync_S = aec_sync_R = NULL;
	mutex_unlock(&aec_sync_lock);
	if (aec_task) {		/* the AE frame takes aec_lock: not held here */
		struct task_struct *t = aec_task;

		WRITE_ONCE(aec_task, NULL);
		kthread_stop(t);
	}
	cancel_work_sync(&aec_ev_work);
	aec_ev_n = 0;
	if (aec_fs_task) {	/* after the AE work: nothing queues any more; a pending word is dropped */
		struct task_struct *t = aec_fs_task;

		WRITE_ONCE(aec_fs_task, NULL);
		kthread_stop(t);
		aec_fs_pend = false;
	}
	wait_event(aec_api_wq, !READ_ONCE(aec_api_busy));	/* a tuning call may be in t32_aec_api_sleep */
	mutex_lock(&aec_lock);
	kfree(aec.hist); kfree(aec.comp); kfree(aec.lum);
	memcpy(roi, aec.roi, sizeof(roi));
	memset(&aec, 0, sizeof(aec));
	memcpy(aec.roi, roi, sizeof(roi));
	aec_tgain_valid = false;
	aec_attached = false;
	mutex_unlock(&aec_lock);
}

/*
 * tisp_set_fps (vendor 0xc0b58, openimp #716), the tisp part of tuning id 0x08000070 after the sensor took the
 * rate: tisp_ae_api_set_fps (0x46ccc: AE tune word +0x6cc == 1, the exposure list mode, refuses with the vendor's
 * print; else, when the sensor block's fps word S +0x38 differs, its entry S +0xd4 = sensor_set_fps (0x2515c),
 * which hands the rate on only when the input's live fps word differs), then the entry S +0x90 =
 * sensor_fps_control (0x25108): its block refresh goes to the caller's stack, its result is the input word after
 * the fps word (ispcore input +0x18c, which sensor_init / lib_tisp_sync_sensor_attr copy to S +0x3c; here
 * struct tx_isp_video_in +72 next to the fps word +68, the mapping of t32_ae_sensor_blk), < 0 -> "fps get wrong!"
 * and -1; then tisp_ae_clac_deflicker_cfg (0x40400) on the AE blocks (inputs T +0x67c / +0x6c8, R +0x4ec / +0x4f0,
 * B +0x216a, output B +0x322a and R +0x6a4: the port t32_ae_clac_deflicker_cfg).  fps = num << 16 | den.
 * Without the live AE (before stream-on) nothing runs here; returns 0.
 */
int t32_aec_tisp_set_fps(u32 ch, u32 fps)
{
	const u8 *vin, *attr;
	bool bad = false;
	int r = 0;

	if (ch)
		return 0;
	mutex_lock(&aec_lock);
	if (!aec_ready) {
		mutex_unlock(&aec_lock);
		return 0;
	}
	if (t32_ld32(aec.b.T, 0x6cc) == 1) {
		isp_printf(1, "[%s, %d]:EXP LIST MODE, SET FPS FAILED \n", "tisp_ae_api_set_fps", 0x16f1);
	} else if (t32_ld32(aec.S, 0x38) != fps && t32_core_sensor_fps() != fps) {
		t32_aec_stats.fps_sets++;
		t32_core_sensor_set_fps(fps);
	}
	if (!t32_core_sensor_ae_src(&vin, &attr)) {
		bad = (int)t32_ld32(vin, 72) < 0;
		t32_core_sensor_put();
	}
	if (bad) {
		isp_printf(2, "fps get wrong!\n");
		r = -1;
	} else {
		t32_ae_clac_deflicker_cfg(&aec.b, &t32_aec_iops);
	}
	mutex_unlock(&aec_lock);
	return r;
}

/*
 * TX_ISP_EVENT_SYNC_SENSOR_ATTR after stream-on (openimp #724): the vendor ispcore_sync_sensor_attr (0xb6ac4)
 * builds the 124 B block from the sensor's struct tx_isp_video_in (the notify data) and its attribute block
 * (t32_ae_sensor_blk, the mapping of t32_ispcore_sync_sensor_attr), then lib_tisp_sync_sensor_attr (0x27f70)
 * copies its run-time fields into stSensorAttr[ch] (S: +0x24 / +0x28, +0x38 .. +0x48, +0x58 .. +0x64,
 * +0x74 .. +0x7b, t32_lib_sync_sensor_attr) and tail-calls tisp_ae_par_sensor_trig (0x305e0): ae_init_flag[ch]
 * == 1 -> ae_cache[ch] + 0x505 (R + 1285) = 1, which the next tisp_ae_calc_process turns into
 * tisp_ae_par_update_trig (t32_ae_calc_process).  Unlocked against the AE like the vendor (the sensor's set_fps
 * runs under aec_lock); aec_sync_lock only keeps the blocks from going away.  Before the attach nothing runs:
 * the stream-on sync (ae_sensor_block) covers it.
 */
static u32 aec_sns_trig(void *ctx, u32 ch)
{
	u8 *R = ctx;

	(void)ch;
	if (R)			/* ae_init_flag: the AE is attached */
		R[T32_AEC_R_PAR_TRIG] = 1;	/* ae_cache[ch] + 0x505 */
	return 0;
}

void t32_aec_sensor_sync(const u8 *vin)
{
	struct t32_lib_hooks h = { .ae_sensor_trig = aec_sns_trig };
	const u8 *si;
	u8 blk[T32_AESNS_BLK];

	mutex_lock(&aec_sync_lock);
	si = vin ? T32_AT(vin, T32_VIDEO_ATTR, const u8 *) : NULL;
	if (aec_sync_S && si) {
		h.ctx = aec_sync_R;
		t32_ae_sensor_blk(blk, vin, si);
		t32_lib_sync_sensor_attr(&h, aec_sync_S, 0, blk);
		t32_aec_stats.syncs++;
		t32_aec_stats.sync_fps = t32_ld32(aec_sync_S, 0x38);
	}
	mutex_unlock(&aec_sync_lock);
}

/* the last long total gain of the vendor AE (event 4, log2 Q16); false before the first one */
/*
 * api_ae_dn_par_refresh (vendor tx-isp-t32.ko, Ghidra t32 0x42af4; openimp #534) on the live AE: the vendor AE reads
 * its section in place in tparamsP (ae_info[ch] word 0), which tisp_bin_data_parse rewrote with the new bin; here
 * the new section is copied over the AE's copy T.  Then tisp_ae_set_hardware_param (0x3a608: the zone sizes into
 * B +0x2e14 / +0x2e32 = t32_ae_zone_sizes, the ten zone registers 0x17040 .. 0x17064, direct mode),
 * tisp_ae_clac_deflicker_cfg (t32_ae_clac_deflicker_cfg), no RISC-V AE (riscvEnable 0), ae_cache + 0x505
 * (R + 1285) = 1: the next tisp_ae_calc_process runs tisp_ae_par_update_trig on the new section.
 * Returns 1 when refreshed, 0 without the live AE or a usable section.
 */
static u32 aec_zone4(const u8 *B, u32 o)
{
	return t32_st16(B, o + 6) << 24 | t32_st16(B, o + 4) << 16 | t32_st16(B, o + 2) << 8 | t32_st16(B, o);
}

static u32 aec_zone3(const u8 *B, u32 o)
{
	return t32_st16(B, o + 4) << 16 | t32_st16(B, o + 2) << 8 | t32_st16(B, o);
}

static void aec_deflicker(void *priv, u32 ch);

int t32_aec_dn_refresh(const u8 *sec, u32 len)
{
	const u8 *T, *B;
	u32 lum, af[2];

	if (!sec || len < T32_AEI_T_BYTES)
		return 0;
	mutex_lock(&aec_lock);
	if (!aec_ready || !aec.b.T || !aec.b.B || !aec.b.R) {
		mutex_unlock(&aec_lock);
		return 0;
	}
	memcpy(aec.b.T, sec, T32_AEI_T_BYTES);
	if (t32_tunctl_antiflick(af)) {		/* the user's setting stays (openimp #2596, beyond vendor) */
		struct t32_aea_ctx c = { .tune = aec.b.T, .buf = aec.b.B, .st = aec.b.R };

		t32_aea_set_antiflick(&c, 0, (const u8 *)af, aec_deflicker, NULL);
	}
	T = aec.b.T;
	B = aec.b.B;
	t32_ae_zone_sizes(&aec.b);
	t32_hw_wr(0x17040, t32_st16(T, 2774) << 28 | t32_st16(T, 2772) << 16 | t32_st16(T, 2770) << 12 |
		  t32_st16(T, 2768));
	t32_hw_wr(0x17044, aec_zone4(B, 11796));
	t32_hw_wr(0x17048, aec_zone4(B, 11804));
	t32_hw_wr(0x1704c, aec_zone4(B, 11812));
	t32_hw_wr(0x17050, aec_zone3(B, 11820));
	t32_hw_wr(0x17054, aec_zone4(B, 11826));
	t32_hw_wr(0x17058, aec_zone4(B, 11834));
	t32_hw_wr(0x1705c, aec_zone4(B, 11842));
	t32_hw_wr(0x17060, aec_zone3(B, 11850));
	lum = t32_st16(T, 2778);
	if (lum < 0xff)
		lum = 0xff;
	t32_hw_wr(0x17064, (lum << 1) / 3 << 8 | t32_st16(T, 2776) | 0x110000);
	t32_ae_clac_deflicker_cfg(&aec.b, &t32_aec_iops);
	aec.b.R[T32_AEC_R_PAR_TRIG] = 1;
	aec_af_stat();
	t32_aec_stats.dn_refreshes++;
	mutex_unlock(&aec_lock);
	return 1;
}

/*
 * Lock-free: pf_work_fn calls this with pf_lock held, and aec_ev_work holds aec_lock while its events take
 * pf_lock (lock order aec_lock -> pf_lock); taking aec_lock here was the opposite order (openimp #1352).
 * aec_tgain is one word, written by the AE events.
 */
bool t32_aec_tgain(u32 *g)
{
	bool v = READ_ONCE(aec_ready) && READ_ONCE(aec_tgain_valid);

	if (v)
		*g = READ_ONCE(aec_tgain);
	return v;
}

/*
 * The tuning controls (tx_isp_t32_tunblk.c) on the live AE blocks, as the
 * vendor AE API sees them: e15a8[ch] = { T, B }, e1588[ch] = R, dd2d4 = S,
 * d0950 / d2a30 / d19c0 = the hist / comp / lum blocks, e1570 = the weight
 * selectors.  t32_aec_api_get takes the AE lock (false and unlocked when the
 * per-frame AE is not attached); the AE frames wait until t32_aec_api_put.
 */
bool t32_aec_api_get(struct t32_aea_ctx *c)
{
	mutex_lock(&aec_lock);
	if (!aec_ready) {
		mutex_unlock(&aec_lock);
		return false;
	}
	aec_api_busy++;
	memset(c, 0, sizeof(*c));
	c->tune = aec.b.T;
	c->buf = aec.b.B;
	c->st = aec.b.R;
	c->fps = aec.S;
	c->hist = aec.hist;
	c->wsel = aec_wsel;
	c->comp = aec.comp;
	c->lum = aec.lum;
	return true;
}

void t32_aec_api_put(void)
{
	aec_api_busy--;
	mutex_unlock(&aec_lock);
	wake_up(&aec_api_wq);
}

/* the msleep of api_ae_get_exprinfo_attr: the AE frames run meanwhile (they clear R + 1285) */
void t32_aec_api_sleep(u32 ms)
{
	mutex_unlock(&aec_lock);
	msleep(ms);
	mutex_lock(&aec_lock);
}

/* tisp_g_bv -> tisp_ae_get_bv on the live blocks (lock held) */
u32 t32_aec_api_bv(void)
{
	t32_aec_bind(&aec);
	return t32_aec_bv(0);
}

/* tisp_ae_api_set_exp_list: the pipeline word dc284 + 900 */
u32 t32_aec_api_dcw(void)
{
	return aec.dcw;
}

/*
 * Face AE (openimp #686): tisp_ae_face_set -> tisp_ae_sepc_area and
 * tisp_ae_face_get -> tisp_ae_api_get_faceae of the vendor tx-isp-t32.ko on
 * the live AE blocks.  sepc_area (t32_aea_sepc_area, oracle t32_aeae) keeps
 * the enable word R + 1520, the face zone bounds aec.roi (vendor e151c /
 * e1518 / e1524 / e1520) that tisp_ae_weight_mean reads in the next AE frame
 * (t32_aec_algorithm, oracle t32_aechain), the target R + 1296 (10..200,
 * also written back to the caller's block) and the six words R + 1500 ..;
 * its tisp_ae_roi_point (t32_ae_roi_point, oracle t32_aeroi) writes the AE
 * ROI window 0x17090 / 0x17094, the trigger 0x17010 (direct mode, cfgMode 0
 * as in this driver) and the face flag R + 1297.  Channel 0 only (the
 * per-frame AE runs on channel 0); -1 while the AE is not attached.
 */
static void aec_roi_wr(void *priv, u32 reg, u32 val)
{
	(void)priv;
	t32_hw_wr(reg, val);
}

static void aec_roi_msg(void *priv, u32 which, u32 x0, u32 x1, u32 y0, u32 y1)
{
	(void)priv;
	if (which == 0)
		isp_printf(1, "Abnormal input coordinates !!!, x0 is %d, x1 is %d, y0 is %d, y1 is %d \n",
			   (int)x0, (int)x1, (int)y0, (int)y1);
	else if (which == 1)
		isp_printf(1, "The size entered is out of range !!!\n");
	else
		isp_printf(1, "x0 is %d, x1 is %d, y0 is %d, y2 is %d\n", (int)x0, (int)x1, (int)y0, (int)y1);
}

static const struct t32_aea_roi_ops aec_roi_ops = { aec_roi_wr, aec_roi_msg };

static void aec_roi_point(void *priv, u32 ch, u32 x0, u32 y0, u32 x1, u32 y1)
{
	(void)ch;
	t32_ae_roi_point(priv, 0, x0, y0, x1, y1, &aec_roi_ops, NULL);
}

int t32_aec_face_set(u32 ch, void *buf)
{
	struct t32_aea_ctx c;

	if (ch || !t32_aec_api_get(&c))
		return -1;
	t32_aea_sepc_area(&c, 0, buf, &aec.roi[0], &aec.roi[2], &aec.roi[1], &aec.roi[3], aec_roi_point, c.st);
	t32_aec_stats.face_sets++;
	t32_aec_stats.face_en = t32_ld32(c.st, T32_AEA_ST_SEPC);
	t32_aec_stats.face_zone = aec.roi[0] | aec.roi[1] << 8 | aec.roi[2] << 16 | aec.roi[3] << 24;
	t32_aec_stats.face_target = c.st[T32_AEA_ST_SEPC_STR] | c.st[T32_AEA_ST_FACE_ON] << 8;
	t32_aec_api_put();
	return 0;
}

int t32_aec_face_get(u32 ch, void *buf)
{
	struct t32_aea_ctx c;

	if (ch || !t32_aec_api_get(&c))
		return -1;
	t32_aea_get_faceae(&c, buf);
	t32_aec_api_put();
	return 0;
}

/*
 * Anti-flicker (openimp #1355): tisp_s_antiflick (vendor tx-isp-t32.ko 71bfc866 0xac258) calls
 * tisp_ae_api_set_antiflick (0x31690: tune +2920 enable, +2922 mode, +1660 frequency,
 * tisp_ae_clac_deflicker_cfg, ae_cache + 1285 = 1) and tisp_g_antiflick (0xac230)
 * tisp_ae_api_get_antiflick (0x31624) on the live AE (ports t32_aea_set_antiflick /
 * t32_aea_get_antiflick, oracle t32_aeab).  The vendor reads the mode-1 frequency from
 * tparamsP[ch] + 1764, the same word as tune + 1660 (tune = tparams + 0x68): base is set so.
 * Channel 0 only; -1 while the per-frame AE is not attached.
 */
static void aec_deflicker(void *priv, u32 ch)
{
	(void)priv;
	(void)ch;
	t32_ae_clac_deflicker_cfg(&aec.b, &t32_aec_iops);
}

int t32_aec_antiflick(u32 ch, u32 get, void *buf)
{
	struct t32_aea_ctx c;

	if (ch || !t32_aec_api_get(&c))
		return -1;
	if (get) {
		c.base = c.tune - (T32_AEA_BASE_AF - T32_AEA_T_AFVAL);
		t32_aea_get_antiflick(&c, buf);
	} else {
		t32_aea_set_antiflick(&c, 0, buf, aec_deflicker, NULL);
		t32_aec_stats.af_sets++;
		aec_af_stat();
	}
	t32_aec_api_put();
	return 0;
}
