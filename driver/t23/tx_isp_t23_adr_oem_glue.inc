/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Stock T23 dynamic ADR (tone mapping / DRC) and defog lifted instruction
 * for instruction from tx-isp-t23.ko (audit/dolift_adr.py ->
 * tx_isp_t23_adr_oem.inc), with the glue it needs in this driver.  On by
 * default (source_adr_oem=1); with source_adr_oem=0 the source-derived C
 * ADR/defog of this driver (static curves) is in charge as before.
 *
 * The lifted code keeps private copies of every stock object it touches
 * (oemd_*); only tparams (the active IQ bank, same layout) is shared, and
 * the gamma LUT is read through tisp_gamma_param_array_get.  Side effects:
 *  - system_reg_write/read: the ISP registers, unchanged;
 *  - statistics: tispinfo carries the ADR (0x4494) and defog (0x5b84) DMA
 *    rings of this driver like stock tisp_init;
 *  - interrupts: core status bit 18 (ADR) / 20 (defog) run the lifted
 *    tiziano_*_interrupt_static in the core ISR, as stock irq_func_cb;
 *  - events 2 (ADR) and 3 (defog) the interrupt handlers push run the
 *    lifted tisp_adr_process / tisp_defog_process from a work item (stock:
 *    the tisp event thread).
 *
 * Verified in the MIPS emulator against the stock module
 * (audit/adrlift_emu.py: register writes and events identical frame by
 * frame for day/night, EV, strength and tuning get/set sequences).
 */

module_param_named(source_adr_oem, regtrace_t23_source_adr_oem, bool, 0444);
MODULE_PARM_DESC(source_adr_oem,
		 "run the stock dynamic ADR and defog lifted from the OEM module (default 1); 0 = the static C ADR/defog");

static noinline __attribute__((noipa)) uint32_t t23_adrlift_event_push(uint32_t channel, uint32_t event);

#define T23_ADRLIFT_CALL(fn, a0, a1, a2, a3) ({			\
	uint32_t stk_[8] = { 0 };				\
	fn((a0), (a1), (a2), (a3), (uint32_t)(uintptr_t)stk_);	\
})

static noinline __attribute__((noipa)) void *t23_adrlift_kmalloc(uint32_t size)
{
	return kzalloc(size, GFP_KERNEL);
}

static noinline __attribute__((noipa)) void t23_adrlift_reg_write(uint32_t reg, uint32_t value)
{
	system_reg_write(reg, value);
}

static noinline __attribute__((noipa)) uint32_t t23_adrlift_reg_read(uint32_t reg)
{
	return (uint32_t)system_reg_read(reg);
}

/* the ISR below dispatches by status bit; nothing to register */
static uint32_t t23_adrlift_irq_set(uint32_t ch, uint32_t idx, uint32_t fn)
{
	return 0;
}

static uint32_t t23_adrlift_event_set_cb(uint32_t ch, uint32_t id, uint32_t fn)
{
	return 0;
}

static uint64_t t23_adrlift_call(uint32_t fn, uint32_t ctx, uint32_t value,
				 uint32_t direction, uint32_t result)
{
	if (!fn) {
		WARN_ONCE(1, "adrlift: NULL call\n");
		return 0;
	}
	return ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))
		(uintptr_t)fn)(ctx, value, direction, result);
}

int32_t tisp_gamma_param_array_get(int32_t arg1, int32_t *arg2, int32_t *arg3);

/*
 * Defog scratch.  Stock tisp_defog_soft_process takes seven buffers per run
 * with kmem_cache_alloc(kmalloc_caches[7..10], GFP_ATOMIC) (128..1024
 * bytes), dereferences them unchecked and kfrees them at its end.  Here
 * they come from a fixed pool: no allocation that can fail on the work
 * path, no slab traffic per defog event.  One defog run at a time (the work
 * item, under t23_adrlift_mutex; the emulator calls it directly).  Slab
 * memory is not zeroed either; the lifted code clears what it reads.
 * The slots are the seven classes of one run (0x35b7c..0x35c28: 256, 512,
 * 1024, 1024, 128, 128, 256), smallest first (openimp #2505).  Anything the
 * pool cannot serve (larger class, pool exhausted) still goes to the slab,
 * as stock.
 */
static const uint16_t t23_adrlift_scratch_end[7] = { 128, 256, 512, 768, 1280, 2304, 3328 };
static uint8_t t23_adrlift_scratch[3328] __aligned(32);
static uint32_t t23_adrlift_scratch_used;

static noinline void *t23_adrlift_slab_alloc(struct kmem_cache *cache, gfp_t gfp)
{
	unsigned int i, at = 0, need = 1024;

	if (cache) {
		for (i = 0; i <= KMALLOC_SHIFT_HIGH; i++)
			if (kmalloc_caches[i] == cache)
				break;
		if (i > KMALLOC_SHIFT_HIGH || kmalloc_size(i) > 1024)
			return kmem_cache_alloc(cache, gfp);
		need = kmalloc_size(i);
	}
	for (i = 0; i < ARRAY_SIZE(t23_adrlift_scratch_end); i++) {
		if (!(t23_adrlift_scratch_used & BIT(i)) &&
		    t23_adrlift_scratch_end[i] - at >= need) {
			t23_adrlift_scratch_used |= BIT(i);
			return t23_adrlift_scratch + at;
		}
		at = t23_adrlift_scratch_end[i];
	}
	WARN_ONCE(1, "adrlift: defog scratch pool exhausted\n");
	return cache ? kmem_cache_alloc(cache, gfp) : NULL;
}

static noinline void t23_adrlift_slab_free(const void *p)
{
	uintptr_t off = (uintptr_t)p - (uintptr_t)t23_adrlift_scratch;
	unsigned int i;

	if (off < sizeof(t23_adrlift_scratch)) {
		for (i = 0; off >= t23_adrlift_scratch_end[i]; i++)
			;
		t23_adrlift_scratch_used &= ~BIT(i);
		return;
	}
	kfree(p);
}

#define kmem_cache_alloc(c, f)	t23_adrlift_slab_alloc((c), (f))
#define kfree(p)		t23_adrlift_slab_free(p)
#include "tx_isp_t23_adr_oem.inc"
#undef kmem_cache_alloc
#undef kfree

/*
 * Load-time pointers of the OEM .data blob (openimp #1413).  Stock
 * tx-isp-t23.ko initialises these 20 words through .rel.data (R_MIPS_32):
 * the ADR *_now / defog *_now pointers.  The byte image holds only the raw
 * addends, so they are set here once at module init like the loader does:
 * {stock word address, target} with the target a stock .data (>= 0x2c120)
 * or .bss (< 0x2c120) address inside the two blobs.
 */
static const uint32_t t23_adrlift_blob_rel[20][2] = {
	{ 0x2ee98, 0x13d4c }, { 0x2ee9c, 0x13d70 }, { 0x2eea0, 0x13d94 }, { 0x2eea4, 0x13db8 },
	{ 0x2eea8, 0x13ddc }, { 0x2eeac, 0x13e00 }, { 0x2eeb0, 0x13e24 }, { 0x2eeb4, 0x2eec4 },
	{ 0x2eeb8, 0x2eef0 }, { 0x2eebc, 0x2ef2c }, { 0x2eec0, 0x2efa0 }, { 0x2f8b0, 0x32cbc },
	{ 0x2f8b4, 0x32d60 }, { 0x2f8b8, 0x32db4 }, { 0x2f8bc, 0x13f54 }, { 0x2f8c0, 0x13f78 },
	{ 0x2f8c4, 0x13f9c }, { 0x2f8c8, 0x13fc0 }, { 0x2f8cc, 0x13fe4 }, { 0x2f8d0, 0x14008 },
};

static noinline __used void t23_adrlift_blob_relocate(void)
{
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(t23_adrlift_blob_rel); i++) {
		uint32_t at = t23_adrlift_blob_rel[i][0], to = t23_adrlift_blob_rel[i][1];
		uint8_t *dst = to >= 0x2c120U ? oemd_blob_data_2c120 + (to - 0x2c120U)
					      : oemd_blob_bss_10a30 + (to - 0x10a30U);

		*(uint32_t *)(void *)(oemd_blob_data_2c120 + (at - 0x2c120U)) =
			(uint32_t)(uintptr_t)dst;
	}
}

/* ---- runtime (source_adr_oem=1) --------------------------------------- */

static DEFINE_MUTEX(t23_adrlift_mutex);
/* statistics interrupts / process runs of the lifted ADR and defog */
static uint t23_adrlift_counts[4];
static int t23_adrlift_ncounts = 4;
module_param_array_named(adr_oem_runs, t23_adrlift_counts, uint,
			 &t23_adrlift_ncounts, 0444);
MODULE_PARM_DESC(adr_oem_runs, "lifted stock ADR irq,process / defog irq,process runs");
static bool t23_adrlift_adr_ready, t23_adrlift_defog_ready;
/*
 * The core ISR runs the lifted *_interrupt_static on the same objects
 * tiziano_*_init and the day/night refresh rewrite.  The ISR checks the
 * ready flags and runs the handlers under this lock; init/refresh take the
 * handlers off under it (busy), so none is running or starts while they
 * rewrite the state.  A statistics interrupt in that window is dropped, as
 * at any stream start.
 */
static DEFINE_SPINLOCK(t23_adrlift_irq_lock);
static bool t23_adrlift_busy;

static void t23_adrlift_set_busy(bool busy)
{
	unsigned long flags;

	spin_lock_irqsave(&t23_adrlift_irq_lock, flags);
	t23_adrlift_busy = busy;
	spin_unlock_irqrestore(&t23_adrlift_irq_lock, flags);
}

static void t23_adrlift_set_ready(bool *ready, bool value)
{
	unsigned long flags;

	spin_lock_irqsave(&t23_adrlift_irq_lock, flags);
	*ready = value;
	spin_unlock_irqrestore(&t23_adrlift_irq_lock, flags);
}
/* stock tisp_s_defog_str_internal(a0, const u8 *strength) */
static uint32_t t23_adrlift_adr_str = 0x80U;
static uint8_t t23_adrlift_defog_str = 0x80U;
static bool t23_adrlift_adr_str_set, t23_adrlift_defog_str_set;

static void t23_adrlift_adr_work_fn(struct work_struct *work)
{
	mutex_lock(&t23_adrlift_mutex);
	if (t23_adrlift_adr_ready) {
		T23_ADRLIFT_CALL(LD_tisp_adr_process, 0, 0, 0, 0);
		t23_adrlift_counts[1]++;
	}
	mutex_unlock(&t23_adrlift_mutex);
}

static void t23_adrlift_defog_work_fn(struct work_struct *work)
{
	mutex_lock(&t23_adrlift_mutex);
	if (t23_adrlift_defog_ready) {
		T23_ADRLIFT_CALL(LD_tisp_defog_process, 0, 0, 0, 0);
		t23_adrlift_counts[3]++;
	}
	mutex_unlock(&t23_adrlift_mutex);
}

TX_LS_TIMED_WORK(t23_adrlift_adr_work_timed, t23_adrlift_adr_work_fn, T23_LS_WORK_ADR)
TX_LS_TIMED_WORK(t23_adrlift_defog_work_timed, t23_adrlift_defog_work_fn, T23_LS_WORK_DEFOG)
static DECLARE_WORK(t23_adrlift_adr_work, t23_adrlift_adr_work_timed);
static DECLARE_WORK(t23_adrlift_defog_work, t23_adrlift_defog_work_timed);

static noinline __attribute__((noipa)) uint32_t t23_adrlift_event_push(uint32_t channel, uint32_t event)
{
	const uint32_t *rec = (const uint32_t *)(uintptr_t)event;

	(void)channel;
	if (!rec)
		return (uint32_t)-EINVAL;
	/* stock record: id at +8 */
	if (rec[2] == 2U)
		schedule_work(&t23_adrlift_adr_work);
	else if (rec[2] == 3U)
		schedule_work(&t23_adrlift_defog_work);
	return 0;
}

/* stock tisp_init: tispinfo +72/+76 ADR ring, +84/+88 defog ring */
static void t23_adrlift_set_rings(uint32_t adr_virt, uint32_t adr_phys,
				  uint32_t defog_virt, uint32_t defog_phys)
{
	uint32_t *info = (uint32_t *)(void *)oemd_tispinfo;

	info[18] = adr_virt;
	info[19] = adr_phys;
	info[21] = defog_virt;
	info[22] = defog_phys;
}

static bool t23_adrlift_rings(void)
{
	if (!regtrace_t23_core_dma_bufs[3].virt ||
	    !regtrace_t23_core_dma_bufs[4].virt)
		return false;
	t23_adrlift_set_rings(
		(uint32_t)(uintptr_t)regtrace_t23_core_dma_bufs[3].virt,
		regtrace_t23_core_dma_bufs[3].phys,
		(uint32_t)(uintptr_t)regtrace_t23_core_dma_bufs[4].virt,
		regtrace_t23_core_dma_bufs[4].phys);
	return true;
}

/* core ISR: status bit 18 (ADR statistics), 20 (defog statistics) */
static void t23_adrlift_irq(uint32_t status)
{
	if (!regtrace_t23_source_adr_oem || !(status & (BIT(18) | BIT(20))))
		return;
	spin_lock(&t23_adrlift_irq_lock);
	if (!t23_adrlift_busy) {
		if ((status & BIT(18)) && t23_adrlift_adr_ready) {
			T23_ADRLIFT_CALL(LD_tiziano_adr_interrupt_static, 0, 0, 0, 0);
			t23_adrlift_counts[0]++;
		}
		if ((status & BIT(20)) && t23_adrlift_defog_ready) {
			T23_ADRLIFT_CALL(LD_tiziano_defog_interrupt_static, 0, 0, 0, 0);
			t23_adrlift_counts[2]++;
		}
	}
	spin_unlock(&t23_adrlift_irq_lock);
}

/*
 * Stock runs tiziano_adr_init/tiziano_defog_init once in tisp_init; this
 * driver starts the core at every stream start.  A user DRC/defog strength
 * is set again after each init, as if set after stock tisp_init.
 */
static int t23_adrlift_adr_init(uint32_t ctx, uint32_t width, uint32_t height)
{
	if (!t23_adrlift_rings())
		return -ENODEV;
	flush_work(&t23_adrlift_adr_work);
	mutex_lock(&t23_adrlift_mutex);
	t23_adrlift_set_ready(&t23_adrlift_adr_ready, false);
	T23_ADRLIFT_CALL(LD_tiziano_adr_init, ctx, width, height, 0);
	if (t23_adrlift_adr_str_set)
		T23_ADRLIFT_CALL(LD_tisp_s_adr_str_internal,
				 t23_adrlift_adr_str, 0, 0, 0);
	t23_adrlift_set_ready(&t23_adrlift_adr_ready, true);
	mutex_unlock(&t23_adrlift_mutex);
	printk(KERN_WARNING
	       "t23: stock dynamic ADR (lifted) active %ux%u\n",
	       width, height);
	return 0;
}

static int t23_adrlift_defog_init(uint32_t ctx, uint32_t width, uint32_t height)
{
	if (!t23_adrlift_rings())
		return -ENODEV;
	flush_work(&t23_adrlift_defog_work);
	mutex_lock(&t23_adrlift_mutex);
	t23_adrlift_set_ready(&t23_adrlift_defog_ready, false);
	T23_ADRLIFT_CALL(LD_tiziano_defog_init, ctx, width, height, 0);
	if (t23_adrlift_defog_str_set)
		T23_ADRLIFT_CALL(LD_tisp_s_defog_str_internal, 0,
				 (uint32_t)(uintptr_t)&t23_adrlift_defog_str, 0, 0);
	t23_adrlift_set_ready(&t23_adrlift_defog_ready, true);
	mutex_unlock(&t23_adrlift_mutex);
	printk(KERN_WARNING
	       "t23: stock defog (lifted) active %ux%u\n",
	       width, height);
	return 0;
}

/*
 * Core stop (any context): no new interrupt or process run; a queued run
 * sees !ready and returns.  After this no interrupt handler is running.
 */
static void t23_adrlift_halt(void)
{
	unsigned long flags;

	spin_lock_irqsave(&t23_adrlift_irq_lock, flags);
	t23_adrlift_adr_ready = false;
	t23_adrlift_defog_ready = false;
	spin_unlock_irqrestore(&t23_adrlift_irq_lock, flags);
}

/*
 * Process context, before the statistics rings or the module go: wait for
 * a running process call and drop a queued one.
 */
static void t23_adrlift_sync(void)
{
	t23_adrlift_halt();
	cancel_work_sync(&t23_adrlift_adr_work);
	cancel_work_sync(&t23_adrlift_defog_work);
}

/* stock tisp_day_or_night_s_ctrl: ADR then defog from the new bank */
static void t23_adrlift_dn_refresh(void)
{
	mutex_lock(&t23_adrlift_mutex);
	t23_adrlift_set_busy(true);
	if (t23_adrlift_adr_ready)
		T23_ADRLIFT_CALL(LD_tiziano_adr_dn_params_refresh, 0, 0, 0, 0);
	if (t23_adrlift_defog_ready)
		T23_ADRLIFT_CALL(LD_tiziano_defog_dn_params_refresh, 0, 0, 0, 0);
	t23_adrlift_set_busy(false);
	mutex_unlock(&t23_adrlift_mutex);
}

/* plain entries: EV, strength, tuning get/set, WDR, gamma refresh */
static uint32_t t23_adrlift_entry(uint64_t (*fn)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t),
				  uint32_t ctx, uint32_t value, uint32_t direction, uint32_t result,
				  bool sleep)
{
	uint32_t ret;

	if (sleep)
		mutex_lock(&t23_adrlift_mutex);
	ret = (uint32_t)T23_ADRLIFT_CALL(fn, ctx, value, direction, result);
	if (sleep)
		mutex_unlock(&t23_adrlift_mutex);
	return ret;
}

static uint32_t t23_adrlift_s_adr_str(uint32_t v)
{
	t23_adrlift_adr_str = v;
	t23_adrlift_adr_str_set = true;
	return t23_adrlift_entry(LD_tisp_s_adr_str_internal, v, 0, 0, 0, true);
}

static uint32_t t23_adrlift_s_defog_str(uint32_t v)
{
	t23_adrlift_defog_str = (uint8_t)v;
	t23_adrlift_defog_str_set = true;
	return t23_adrlift_entry(LD_tisp_s_defog_str_internal, 0,
				 (uint32_t)(uintptr_t)&t23_adrlift_defog_str, 0, 0, true);
}

/* ---- emulator entries (audit/adrlift_emu.py) -------------------------- */

static noinline __used uint32_t t23_adrlift_emu_rings(uint32_t av, uint32_t ap,
						      uint32_t dv, uint32_t dp)
{
	t23_adrlift_set_rings(av, ap, dv, dp);
	return 0;
}

static noinline __used uint32_t t23_adrlift_emu_call(uint32_t which, uint32_t ctx,
						     uint32_t value, uint32_t direction)
{
	static uint64_t (*const fns[])(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) T23_DEAD_RODATA(adr_emu) = {
		LD_tiziano_adr_init, LD_tiziano_defog_init,
		LD_tiziano_adr_interrupt_static, LD_tiziano_defog_interrupt_static,
		LD_tisp_adr_process, LD_tisp_defog_process,
		LD_tisp_adr_ev_update, LD_tisp_defog_ev_update,
		LD_tiziano_adr_dn_params_refresh, LD_tiziano_defog_dn_params_refresh,
		LD_tisp_s_adr_str_internal, LD_tisp_s_defog_str_internal,
		LD_tisp_g_adr_str_internal, LD_tisp_g_defog_str_internal,
		LD_tisp_adr_param_array_get, LD_tisp_defog_param_array_get,
		LD_tisp_adr_param_array_set, LD_tisp_defog_param_array_set,
		LD_tisp_adr_wdr_en, LD_tisp_defog_wdr_en,
	};

	if (which >= ARRAY_SIZE(fns))
		return 0;
	return (uint32_t)T23_ADRLIFT_CALL(fns[which], ctx, value, direction, 0);
}
