/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Stock T23 AE0 chain lifted instruction for instruction from tx-isp-t23.ko
 * (audit/dolift_ae.py -> tx_isp_t23_ae_oem.inc), with the glue it needs in
 * this driver.  On by default (source_ae_oem=1); with source_ae_oem=0 nothing
 * here runs and the HLIL substitute in tx_isp_t23_ae_runtime.inc is in
 * charge.
 *
 * The lifted code keeps private copies of every stock object it touches
 * (oem_*), only tparams (the active IQ bank, same layout) is shared.  The
 * stock side effects are routed here:
 *  - system_reg_write/read: the ISP registers, unchanged;
 *  - sensor_ctrl callbacks (oem_sensor_ctrl, filled like stock sensor_init):
 *    alloc_* call the sensor attribute allocators, set_* only latch the new
 *    integration time / analog gain like stock does, the latched pair is
 *    sent to the sensor after the AE run (stock: next frame interrupt);
 *  - tisp_event_push: event 1 (AE0 histogram ready) schedules the AE run,
 *    the gain events the AE run emits are applied after it.
 *
 * Verified in the MIPS emulator (register writes, events and sensor calls
 * identical to stock for the scene set in audit/aelift_emu.py) and on
 * cam-B (sc2336): startup, AE comp / backlight / highlight, day/night and
 * stream restarts.
 */

module_param_named(source_ae_oem, regtrace_t23_source_ae_oem, bool, 0444);
MODULE_PARM_DESC(source_ae_oem,
		 "run the stock AE0 algorithm lifted from the OEM module (default 1); 0 = the HLIL AE substitute (needs reload)");

static bool t23_aelift_debug;
module_param_named(ae_oem_debug, t23_aelift_debug, bool, 0644);
MODULE_PARM_DESC(ae_oem_debug, "log the lifted stock AE0's exposure and gain changes");

static noinline __attribute__((noipa)) uint32_t t23_aelift_event_push(uint32_t channel, uint32_t event);
static void *t23_aelift_buf;
static uint32_t t23_aelift_show[0x3580 / 4];

/* lifted entry: the caller's outgoing argument area (stock 16(sp)..) */
#define T23_AELIFT_CALL(fn, a0, a1, a2, a3) ({			\
	uint32_t stk_[8] = { 0 };				\
	fn((a0), (a1), (a2), (a3), (uint32_t)(uintptr_t)stk_);	\
})

static noinline __attribute__((noipa)) void *t23_aelift_kmalloc(uint32_t size)
{
	/* only tiziano_ae_init allocates (0x3580 bytes); static, because stock only logs a failed kmalloc and then
	 * clears NULL (beyond vendor, openimp #1704) */
	if (size > sizeof(t23_aelift_show))
		return NULL;
	t23_aelift_buf = t23_aelift_show;
	return t23_aelift_buf;
}

static noinline __attribute__((noipa)) void t23_aelift_reg_write(uint32_t reg, uint32_t value)
{
	if (t23_aelift_debug) {
		static uint32_t regs[32], vals[32];
		static unsigned int used;
		unsigned int i;

		for (i = 0; i < used && regs[i] != reg; i++)
			;
		if (i == used && used < ARRAY_SIZE(regs))
			regs[used++] = reg;
		if (i < ARRAY_SIZE(regs) && vals[i] != value) {
			vals[i] = value;
			printk_ratelimited(KERN_WARNING
			       "t23: ae-oem reg 0x%x=0x%x\n",
			       reg, value);
		}
	}
	system_reg_write(reg, value);
}

static noinline __attribute__((noipa)) uint32_t t23_aelift_reg_read(uint32_t reg)
{
	return (uint32_t)system_reg_read(reg);
}

/* stock code calling through a function pointer that is not lifted code */
static uint64_t t23_aelift_call(uint32_t fn, uint32_t ctx, uint32_t value,
				uint32_t direction, uint32_t result)
{
	if (!fn) {
		WARN_ONCE(1, "aelift: NULL call\n");
		return 0;
	}
	return ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))
		(uintptr_t)fn)(ctx, value, direction, result);
}

/* only their addresses appear in the lifted code (calls go to the glue) */
int tisp_event_set_cb(uint32_t channel, uint32_t event_id, void *callback);
int32_t tisp_event_push(uint32_t channel, const void *event);
int32_t system_irq_func_set(int32_t arg1, int32_t arg2, int32_t arg3);
/* openimp #1157: ae_speed set-2 hooks at two stock sites of ae0_tune2 (the rewritten LA_ae0_tune2, openimp #539;
 * audit/dolift_ae.py inserts them into a regenerated lift; defined below next to the ae_speed parameters) */
static uint64_t t23_ae_speed_tune(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp, uint32_t sel);
static void t23_ae_speed_floor(uint32_t qm, uint32_t *hi, uint32_t *lo);

#include "tx_isp_t23_ae_oem.inc"

/* ---- runtime (source_ae_oem=1) ---------------------------------------- */

#define T23_AELIFT_EVENTS 16U
struct t23_aelift_event {
	uint32_t id;
	uint32_t args[8];
};
static DEFINE_SPINLOCK(t23_aelift_ev_lock);
static struct t23_aelift_event t23_aelift_ev[T23_AELIFT_EVENTS];
static unsigned int t23_aelift_ev_count;
static bool t23_aelift_ready;
static uint32_t t23_aelift_it, t23_aelift_again;   /* latched by set_* */
static bool t23_aelift_expo_dirty;

static void t23_aelift_work_fn(struct work_struct *work);
TX_LS_TIMED_WORK(t23_aelift_work_timed, t23_aelift_work_fn, T23_LS_WORK_AE_LIFT)
static DECLARE_WORK(t23_aelift_work, t23_aelift_work_timed);

/*
 * openimp #988: the sensor gets the exposure of an AE run at the stock time.
 * Stock sensor_set_integration_time / _analog_gain (@0x1fdfc / @0x1fe80)
 * only latch the value in the ispcore object (+0x19c / +0x184 flag, +0x1b4
 * flag + 0x1b8 packed word); it reaches the sensor (0x2000007 / 0x2000005 /
 * 0x2000016) from
 *  - sensor attr expo_fs (+0xf4) == 1: ispcore_irq_fs_work (@0x781c8), the
 *    work the frame-start interrupt (status bit 12) schedules
 *    (ispcore_interrupt_service_routine @0x7b6b4);
 *  - expo_fs == 0 (sc2336p and most T23 sensors): ispcore_irq_thread_handle
 *    (@0x78bb0), the threaded core IRQ handler; isp_irq_handle (@0x1b0c0)
 *    wakes it when an irq_func_cb returns 2: tisp_ipc_frame_done_interrupt_
 *    static (bit 13, @0x749e0) and ae0_interrupt_hist (bit 27, @0x54cf8,
 *    which also queues the AE run itself, so its own exposure goes out at
 *    the next wake-up).
 * The stock AE models the sensor apply delays of the attribute (sc2336p:
 * integration time 2, again 2 frames) on that timing.  Writing at once from
 * the AE work made the new exposure visible one frame early: smaller steps,
 * an early slow phase (comp 40 -> 200 settled in 11 s instead of 6 s).
 * Counters (t23_ae_fs_counts): wake-ups with an exposure pending, writes
 * from them, fallback writes (no wake-up between two AE runs).
 */
static DEFINE_SPINLOCK(t23_aelift_fs_lock);
static bool t23_aelift_expo_fs;
static uint32_t t23_aelift_fs_packed;
static bool t23_aelift_fs_pending;
static unsigned int t23_aelift_fs_seen, t23_aelift_fs_seen_latch;
static unsigned int t23_aelift_fs_counts[3];
module_param_array_named(t23_ae_fs_counts, t23_aelift_fs_counts, uint, NULL,
			 0444);
MODULE_PARM_DESC(t23_ae_fs_counts,
		 "AE exposure at the stock time: wake-ups with a pending exposure, writes from them, fallback writes");

static void t23_aelift_fs_work_fn(struct work_struct *work)
{
	unsigned long flags;
	uint32_t packed;
	bool go;

	spin_lock_irqsave(&t23_aelift_fs_lock, flags);
	go = t23_aelift_fs_pending;
	packed = t23_aelift_fs_packed;
	t23_aelift_fs_pending = false;
	spin_unlock_irqrestore(&t23_aelift_fs_lock, flags);
	if (!go || !ACCESS_ONCE(t23_aelift_ready))
		return;
	t23_aelift_fs_counts[1]++;
	regtrace_t23_call_sensor_exposure(packed, "ae-oem-fs");
}
TX_LS_TIMED_WORK(t23_aelift_fs_work_timed, t23_aelift_fs_work_fn, T23_LS_WORK_FS)
static DECLARE_WORK(t23_aelift_fs_work, t23_aelift_fs_work_timed);

/* AE work: latch the exposure for the next frame start (stock sensor_set_*) */
static void t23_aelift_fs_latch(uint32_t packed)
{
	unsigned long flags;
	bool now;

	spin_lock_irqsave(&t23_aelift_fs_lock, flags);
	/* still pending and no frame start since the last latch: none comes */
	now = t23_aelift_fs_pending &&
	      t23_aelift_fs_seen == t23_aelift_fs_seen_latch;
	t23_aelift_fs_seen_latch = t23_aelift_fs_seen;
	t23_aelift_fs_packed = packed;
	t23_aelift_fs_pending = !now;
	spin_unlock_irqrestore(&t23_aelift_fs_lock, flags);
	if (now) {
		t23_aelift_fs_counts[2]++;
		regtrace_t23_call_sensor_exposure(packed, "ae-oem");
	}
}

/* a direct exposure write (resume, stream start) supersedes a latched one */
static void t23_aelift_fs_drop(void)
{
	unsigned long flags;

	spin_lock_irqsave(&t23_aelift_fs_lock, flags);
	t23_aelift_fs_pending = false;
	spin_unlock_irqrestore(&t23_aelift_fs_lock, flags);
}

/* core ISR: stock fs_work (expo_fs 1) / IRQ thread wake-up (expo_fs 0) */
static void t23_aelift_fs_irq(uint32_t status)
{
	if (!(status & (t23_aelift_expo_fs ? BIT(12) : BIT(13) | BIT(27))))
		return;
	spin_lock(&t23_aelift_fs_lock);
	t23_aelift_fs_seen++;
	if (t23_aelift_fs_pending) {
		t23_aelift_fs_counts[0]++;
		schedule_work(&t23_aelift_fs_work);
	}
	spin_unlock(&t23_aelift_fs_lock);
}
/*
 * Process-context users of the lifted AE state: the AE work
 * (tisp_ae0_process), stream start (tiziano_ae_init, state copy), the
 * setters (max gain, anti-flicker, compensation), the day/night refresh and
 * the read-backs.  Stock has the same two contexts unlocked (ioctl vs the
 * event thread); here a setter can no longer tear a LUT the process run is
 * reading.  The interrupt-side statistics copy is not under it (as stock).
 */
static DEFINE_MUTEX(t23_aelift_mutex);
/*
 * Review2 L1: the AE0 statistics handlers run in the core ISR; the day/night
 * refresh and the anti-flicker rewrite (process context, under the mutex)
 * take them off with this busy flag, as the ADR/defog lift does.
 */
static DEFINE_SPINLOCK(t23_aelift_irq_lock);
static bool t23_aelift_busy;

static void t23_aelift_set_busy(bool busy)
{
	unsigned long flags;

	spin_lock_irqsave(&t23_aelift_irq_lock, flags);
	t23_aelift_busy = busy;
	spin_unlock_irqrestore(&t23_aelift_irq_lock, flags);
}

static noinline __attribute__((noipa)) uint32_t t23_aelift_event_push(uint32_t channel, uint32_t event)
{
	const uint32_t *rec = (const uint32_t *)(uintptr_t)event;
	unsigned long flags;

	(void)channel;
	if (!rec)
		return (uint32_t)-EINVAL;
	/* stock record: id at +8, arguments from +0x10 */
	if (rec[2] == 1U) {
		if (t23_aelift_ready)
			schedule_work(&t23_aelift_work);
		return 0;
	}
	spin_lock_irqsave(&t23_aelift_ev_lock, flags);
	if (t23_aelift_ev_count < T23_AELIFT_EVENTS) {
		struct t23_aelift_event *e = &t23_aelift_ev[t23_aelift_ev_count++];

		e->id = rec[2];
		memcpy(e->args, &rec[4], sizeof(e->args));
	}
	spin_unlock_irqrestore(&t23_aelift_ev_lock, flags);
	return 0;
}

static unsigned char *t23_aelift_attr(void)
{
	return regtrace_t23_sensor_owned_attr();
}

typedef uint32_t (*t23_aelift_alloc_fn)(uint32_t value, uint32_t shift,
					 uint32_t *sensor_value);

static uint32_t t23_aelift_alloc(unsigned int attr_off, uint32_t value,
				 uint32_t shift, uint16_t *out)
{
	unsigned char *attr = t23_aelift_attr();
	t23_aelift_alloc_fn fn;
	uint32_t sensor_value = 0;
	uint32_t ret;

	fn = attr ? *(t23_aelift_alloc_fn *)(void *)(attr + attr_off) : NULL;
	if (!fn) {
		*out = (uint16_t)value;
		return value;
	}
	ret = fn(value, shift, &sensor_value);
	*out = (uint16_t)sensor_value;
	return ret;
}

/*
 * Stock sensor_alloc_analog_gain(): call the sensor attribute's alloc_again
 * hook (+0xc4) with LOG2_GAIN_SHIFT and store its 16-bit register code
 * through the caller's output pointer.  The callback ABI's last two words
 * are unused here.
 */
static uint32_t t23_aelift_alloc_again(uint32_t gain, uint16_t *sensor_code,
				       uint32_t unused1, uint32_t unused2)
{
	return t23_aelift_alloc(0xc4, gain, 16, sensor_code);
}

/*
 * The sensor-context words the stock sensor_alloc_* helpers fill in: the
 * sensor register codes for digital gain (+2) and integration time (+0x10).
 * Only the alloc_dgain/alloc_it callbacks ever touch this object.
 */
struct t23_aelift_sensor_ctx {
	uint16_t unknown0;          /* +0x00 */
	uint16_t dgain;             /* +0x02 */
	uint8_t reserved[0x0c];     /* +0x04 */
	uint16_t integration_time;  /* +0x10 */
};

/*
 * Stock sensor_alloc_digital_gain(): call the sensor attribute's alloc_dgain
 * hook (+0xcc) with LOG2_GAIN_SHIFT and store its 16-bit register code in
 * the dgain word of the sensor context.  The callback ABI's last two words
 * are unused here.
 */
static uint32_t t23_aelift_alloc_dgain(uint32_t gain,
				       struct t23_aelift_sensor_ctx *ctx,
				       uint32_t unused1, uint32_t unused2)
{
	return t23_aelift_alloc(0xcc, gain, 16, &ctx->dgain);
}

/*
 * Stock sensor_alloc_integration_time(): call the sensor attribute's
 * alloc_it hook (+0xd4) with shift 0 and store its 16-bit register code in
 * the integration-time word of the sensor context.  t23_aelift_alloc()'s
 * missing-hook fallback returns the requested value unchanged.
 */
static uint32_t t23_aelift_alloc_it(uint32_t int_time,
				    struct t23_aelift_sensor_ctx *ctx,
				    uint32_t unused1, uint32_t unused2)
{
	return t23_aelift_alloc(0xd4, int_time, 0, &ctx->integration_time);
}

static uint32_t t23_aelift_set_it(uint32_t v, uint32_t value, uint32_t direction, uint32_t result)
{
	v &= 0xffffU;
	if (v != t23_aelift_it) {
		t23_aelift_it = v;
		t23_aelift_expo_dirty = true;
	}
	return 0;
}

static uint32_t t23_aelift_set_again(uint32_t v, uint32_t value, uint32_t direction, uint32_t result)
{
	v &= 0xffffU;
	if (v != t23_aelift_again) {
		t23_aelift_again = v;
		t23_aelift_expo_dirty = true;
	}
	return 0;
}

/*
 * Placeholder installed for every sensor-attribute hook the OEM sensor driver
 * leaves unimplemented (the 0x5c..0xb0 slots).  The callback ABI differs per
 * slot, so all arguments are ignored; report success.
 */
static uint32_t t23_aelift_nop(uint32_t unused0, uint32_t unused1,
			       uint32_t unused2, uint32_t unused3)
{
	return 0;
}

static void t23_aelift_put(unsigned int off, const void *fn)
{
	*(uint32_t *)(void *)(oem_sensor_ctrl + off) = (uint32_t)(uintptr_t)fn;
}

/*
 * The 0xb4-byte sensor-control block filled by stock sensor_init() and the
 * sensor-attribute fields it copies.  Same layout as the T31
 * `struct tisp_sensor_ctrl_state` / `struct tx_isp_sensor_attribute`.
 * The attribute is a packed wire copy: the 32-bit fields stay on
 * regtrace_t23_get_le32(), the apply delays are read as bytes.
 */
struct t23_aelift_sensor_ctrl {
	uint8_t reserved_000[0x20];
	uint32_t max_again;                     /* 0x20 */
	uint32_t max_dgain;                     /* 0x24 */
	uint32_t min_integration_time;          /* 0x28 */
	uint32_t max_integration_time;          /* 0x2c */
	uint8_t reserved_030[0x0a];
	uint8_t integration_time_apply_delay;   /* 0x3a */
	uint8_t again_apply_delay;              /* 0x3b */
	uint8_t dgain_apply_delay;              /* 0x3c */
	uint8_t reserved_03d[0x13];
	uint32_t min_integration_time_short;    /* 0x50 */
	uint32_t max_integration_time_short;    /* 0x54 */
	uint32_t max_again_short;               /* 0x58 */
	uint32_t hw_reset_disable;              /* 0x5c */
	uint32_t hw_reset_enable;               /* 0x60 */
	uint32_t alloc_again;                   /* 0x64 */
	uint32_t alloc_again_short;             /* 0x68 */
	uint32_t alloc_dgain;                   /* 0x6c */
	uint32_t alloc_integration_time;        /* 0x70 */
	uint32_t alloc_integration_time_short;  /* 0x74 */
	uint32_t set_integration_time;          /* 0x78 */
	uint32_t set_integration_time_short;    /* 0x7c */
	uint32_t start_changes;                 /* 0x80 */
	uint32_t end_changes;                   /* 0x84 */
	uint32_t set_again;                     /* 0x88 */
	uint32_t set_again_short;               /* 0x8c */
	uint32_t set_dgain;                     /* 0x90 */
	uint32_t get_normal_fps;                /* 0x94 */
	uint32_t read_black_pedestal;           /* 0x98 */
	uint32_t set_mode;                      /* 0x9c */
	uint32_t set_wdr_mode;                  /* 0xa0 */
	uint32_t fps_control;                   /* 0xa4 */
	uint32_t get_id;                        /* 0xa8 */
	uint32_t disable_isp;                   /* 0xac */
	uint32_t get_lines_per_second;          /* 0xb0 */
};

struct t23_aelift_sensor_attr {
	uint8_t reserved_000[0x98];
	uint8_t max_again[4];                   /* 0x98 */
	uint8_t max_dgain[4];                   /* 0x9c */
	uint32_t again;                         /* 0xa0 */
	uint32_t dgain;                         /* 0xa4 */
	uint16_t min_integration_time;          /* 0xa8 */
	uint16_t min_integration_time_native;   /* 0xaa */
	uint16_t max_integration_time_native;   /* 0xac */
	uint16_t integration_time_limit;        /* 0xae */
	uint32_t integration_time;              /* 0xb0 */
	uint16_t total_width;                   /* 0xb4 */
	uint16_t total_height;                  /* 0xb6 */
	uint16_t max_integration_time;          /* 0xb8 */
	uint16_t integration_time_apply_delay;  /* 0xba */
	uint16_t again_apply_delay;             /* 0xbc */
	uint16_t dgain_apply_delay;             /* 0xbe */
	uint16_t one_line_expr_in_us;           /* 0xc0 */
	uint8_t reserved_0c2[2];
	uint8_t sensor_ctrl[6 * 4];             /* 0xc4: six alloc callbacks */
	uint16_t min_integration_time_short;    /* 0xdc */
	uint16_t max_integration_time_short;    /* 0xde */
	uint32_t integration_time_short;        /* 0xe0 */
	uint32_t max_again_short;               /* 0xe4 */
	uint32_t again_short;                   /* 0xe8 */
};

/* stock sensor_init(&sensor_ctrl) */
static int t23_aelift_sensor_init(void)
{
	unsigned char *attr = t23_aelift_attr();
	struct t23_aelift_sensor_ctrl *sc =
		(struct t23_aelift_sensor_ctrl *)(void *)oem_sensor_ctrl;
	const struct t23_aelift_sensor_attr *sa =
		(const struct t23_aelift_sensor_attr *)(const void *)attr;
	unsigned int off;

	if (!attr)
		return -ENODEV;
	BUILD_BUG_ON(offsetof(struct t23_aelift_sensor_ctrl, max_again) != 0x20);
	BUILD_BUG_ON(offsetof(struct t23_aelift_sensor_ctrl,
			      integration_time_apply_delay) != 0x3a);
	BUILD_BUG_ON(offsetof(struct t23_aelift_sensor_ctrl,
			      min_integration_time_short) != 0x50);
	BUILD_BUG_ON(offsetof(struct t23_aelift_sensor_ctrl,
			      max_again_short) != 0x58);
	BUILD_BUG_ON(offsetof(struct t23_aelift_sensor_ctrl,
			      hw_reset_disable) != 0x5c);
	BUILD_BUG_ON(offsetof(struct t23_aelift_sensor_ctrl,
			      get_lines_per_second) != 0xb0);
	BUILD_BUG_ON(offsetof(struct t23_aelift_sensor_attr, max_again) != 0x98);
	BUILD_BUG_ON(offsetof(struct t23_aelift_sensor_attr,
			      min_integration_time) != 0xa8);
	BUILD_BUG_ON(offsetof(struct t23_aelift_sensor_attr,
			      max_integration_time) != 0xb8);
	BUILD_BUG_ON(offsetof(struct t23_aelift_sensor_attr,
			      integration_time_apply_delay) != 0xba);
	BUILD_BUG_ON(offsetof(struct t23_aelift_sensor_attr,
			      min_integration_time_short) != 0xdc);
	BUILD_BUG_ON(offsetof(struct t23_aelift_sensor_attr,
			      max_again_short) != 0xe4);

	sc->max_again = regtrace_t23_get_le32(
		attr + offsetof(struct t23_aelift_sensor_attr, max_again));
	sc->max_dgain = regtrace_t23_get_le32(
		attr + offsetof(struct t23_aelift_sensor_attr, max_dgain));
	sc->integration_time_apply_delay = attr[offsetof(
		struct t23_aelift_sensor_attr, integration_time_apply_delay)];
	sc->again_apply_delay = attr[offsetof(
		struct t23_aelift_sensor_attr, again_apply_delay)];
	sc->dgain_apply_delay = attr[offsetof(
		struct t23_aelift_sensor_attr, dgain_apply_delay)];
	sc->min_integration_time = sa->min_integration_time;
	sc->max_integration_time = sa->max_integration_time;
	sc->min_integration_time_short = sa->min_integration_time_short;
	sc->max_integration_time_short = sa->max_integration_time_short;
	sc->max_again_short = regtrace_t23_get_le32(
		attr + offsetof(struct t23_aelift_sensor_attr, max_again_short));
	for (off = offsetof(struct t23_aelift_sensor_ctrl, hw_reset_disable);
	     off <= offsetof(struct t23_aelift_sensor_ctrl,
			     get_lines_per_second); off += 4)
		t23_aelift_put(off, t23_aelift_nop);
	t23_aelift_put(offsetof(struct t23_aelift_sensor_ctrl, alloc_again),
		       t23_aelift_alloc_again);
	t23_aelift_put(offsetof(struct t23_aelift_sensor_ctrl, alloc_dgain),
		       t23_aelift_alloc_dgain);
	t23_aelift_put(offsetof(struct t23_aelift_sensor_ctrl,
				alloc_integration_time), t23_aelift_alloc_it);
	t23_aelift_put(offsetof(struct t23_aelift_sensor_ctrl,
				set_integration_time), t23_aelift_set_it);
	t23_aelift_put(offsetof(struct t23_aelift_sensor_ctrl, set_again),
		       t23_aelift_set_again);
	return 0;
}

/*
 * The 156-byte tisp_init argument built by stock ispcore_core_ops_init and
 * copied into sensor_info by tisp_init; the AE reads the sensor fields
 * (deflicker: fps, total_width/total_height; ae_init: min_integration_time).
 */
struct t23_aelift_sensor_init_arg {
	uint32_t width;                         /* 0x00 */
	uint32_t height;                        /* 0x04 */
	uint8_t reserved_008[0x18];
	uint32_t max_again;                     /* 0x20 */
	uint32_t max_dgain;                     /* 0x24 */
	uint32_t again;                         /* 0x28 */
	uint32_t dgain;                         /* 0x2c */
	uint32_t fps;                           /* 0x30 */
	uint8_t reserved_034[0x08];
	uint16_t min_integration_time;          /* 0x3c */
	uint16_t min_integration_time_native;   /* 0x3e */
	uint16_t max_integration_time_native;   /* 0x40 */
	uint16_t integration_time_limit;        /* 0x42 */
	uint32_t integration_time;              /* 0x44 */
	uint16_t total_width;                   /* 0x48 */
	uint16_t total_height;                  /* 0x4a */
	uint16_t max_integration_time;          /* 0x4c */
	uint16_t integration_time_apply_delay;  /* 0x4e */
	uint16_t again_apply_delay;             /* 0x50 */
	uint16_t dgain_apply_delay;             /* 0x52 */
	uint16_t one_line_expr_in_us;           /* 0x54 */
	uint16_t min_integration_time_short;    /* 0x56 */
	uint16_t max_integration_time_short;    /* 0x58 */
	uint32_t integration_time_short;        /* 0x5c */
	uint32_t max_again_short;               /* 0x60 */
	uint32_t again_short;                   /* 0x64 */
	uint8_t reserved_068[0x34];             /* up to the 156-byte size */
};

/*
 * Stock ispcore_core_ops_init builds the 156-byte tisp_init argument that
 * tisp_init copies into sensor_info; the AE reads its sensor fields
 * (deflicker: +0x30 fps, +0x48/+0x4a; ae_init: +0x3c).  Same fields here.
 */
static void t23_aelift_fill_sensor_info(unsigned char *attr, uint32_t width,
					uint32_t height, uint32_t fps)
{
	struct t23_aelift_sensor_init_arg *si =
		(struct t23_aelift_sensor_init_arg *)(void *)oem_sensor_info;
	const struct t23_aelift_sensor_attr *sa =
		(const struct t23_aelift_sensor_attr *)(const void *)attr;
	static const unsigned short u16map[][2] = {
		{ offsetof(struct t23_aelift_sensor_init_arg,
			   min_integration_time),
		  offsetof(struct t23_aelift_sensor_attr, min_integration_time) },
		{ offsetof(struct t23_aelift_sensor_init_arg,
			   min_integration_time_native),
		  offsetof(struct t23_aelift_sensor_attr,
			   min_integration_time_native) },
		{ offsetof(struct t23_aelift_sensor_init_arg,
			   max_integration_time_native),
		  offsetof(struct t23_aelift_sensor_attr,
			   max_integration_time_native) },
		{ offsetof(struct t23_aelift_sensor_init_arg,
			   integration_time_limit),
		  offsetof(struct t23_aelift_sensor_attr,
			   integration_time_limit) },
		{ offsetof(struct t23_aelift_sensor_init_arg, total_width),
		  offsetof(struct t23_aelift_sensor_attr, total_width) },
		{ offsetof(struct t23_aelift_sensor_init_arg, total_height),
		  offsetof(struct t23_aelift_sensor_attr, total_height) },
		{ offsetof(struct t23_aelift_sensor_init_arg,
			   max_integration_time),
		  offsetof(struct t23_aelift_sensor_attr,
			   max_integration_time) },
		{ offsetof(struct t23_aelift_sensor_init_arg,
			   integration_time_apply_delay),
		  offsetof(struct t23_aelift_sensor_attr,
			   integration_time_apply_delay) },
		{ offsetof(struct t23_aelift_sensor_init_arg,
			   again_apply_delay),
		  offsetof(struct t23_aelift_sensor_attr, again_apply_delay) },
		{ offsetof(struct t23_aelift_sensor_init_arg,
			   dgain_apply_delay),
		  offsetof(struct t23_aelift_sensor_attr, dgain_apply_delay) },
		{ offsetof(struct t23_aelift_sensor_init_arg,
			   min_integration_time_short),
		  offsetof(struct t23_aelift_sensor_attr,
			   min_integration_time_short) },
		{ offsetof(struct t23_aelift_sensor_init_arg,
			   max_integration_time_short),
		  offsetof(struct t23_aelift_sensor_attr,
			   max_integration_time_short) },
	};
	static const unsigned short u32map[][2] = {
		{ offsetof(struct t23_aelift_sensor_init_arg, max_again),
		  offsetof(struct t23_aelift_sensor_attr, max_again) },
		{ offsetof(struct t23_aelift_sensor_init_arg, max_dgain),
		  offsetof(struct t23_aelift_sensor_attr, max_dgain) },
		{ offsetof(struct t23_aelift_sensor_init_arg, again),
		  offsetof(struct t23_aelift_sensor_attr, again) },
		{ offsetof(struct t23_aelift_sensor_init_arg, dgain),
		  offsetof(struct t23_aelift_sensor_attr, dgain) },
		{ offsetof(struct t23_aelift_sensor_init_arg,
			   integration_time),
		  offsetof(struct t23_aelift_sensor_attr, integration_time) },
		{ offsetof(struct t23_aelift_sensor_init_arg,
			   integration_time_short),
		  offsetof(struct t23_aelift_sensor_attr,
			   integration_time_short) },
		{ offsetof(struct t23_aelift_sensor_init_arg, max_again_short),
		  offsetof(struct t23_aelift_sensor_attr, max_again_short) },
		{ offsetof(struct t23_aelift_sensor_init_arg, again_short),
		  offsetof(struct t23_aelift_sensor_attr, again_short) },
	};
	unsigned int i;
	uint32_t vts = sa->total_height;

	BUILD_BUG_ON(sizeof(*si) != 156);
	BUILD_BUG_ON(offsetof(struct t23_aelift_sensor_init_arg, fps) != 0x30);
	BUILD_BUG_ON(offsetof(struct t23_aelift_sensor_init_arg,
			      one_line_expr_in_us) != 0x54);
	BUILD_BUG_ON(offsetof(struct t23_aelift_sensor_attr, total_height) != 0xb6);

	memset(si, 0, sizeof(*si));
	si->width = width;
	si->height = height;
	si->fps = fps;
	for (i = 0; i < ARRAY_SIZE(u16map); i++)
		*(uint16_t *)(void *)((uint8_t *)si + u16map[i][0]) =
			*(uint16_t *)(void *)(attr + u16map[i][1]);
	for (i = 0; i < ARRAY_SIZE(u32map); i++)
		*(uint32_t *)(void *)((uint8_t *)si + u32map[i][0]) =
			regtrace_t23_get_le32(attr + u32map[i][1]);
	/* stock: line time, 1000000 * (fps & 0xffff) / (fps >> 16) / vts (u16) */
	if ((fps >> 16) && vts)
		si->one_line_expr_in_us = (uint16_t)
			(((fps & 0xffffU) * 1000000U / (fps >> 16)) / vts);
}

/*
 * Process context, after the AE statistics grid is programmed and tparams
 * holds the active bank.  Stock tisp_init calls
 * tiziano_ae_init(tispinfo[1], tispinfo[0], u16 sensor_info+0x3c, ...);
 * only the third argument is used (stored as the first IspAeExp word).
 */
static uint32_t regtrace_t23_sensor_held_fps(void);

static int t23_aelift_init(uint32_t width, uint32_t height, uint32_t fps)
{
	uint32_t *info = (uint32_t *)(void *)oem_tispinfo;
	unsigned char *attr = t23_aelift_attr();
	int ret;

	t23_aelift_ready = false;
	if (!regtrace_t23_core_dma_bufs[0].virt || !attr)
		return -ENODEV;
	ret = t23_aelift_sensor_init();
	if (ret)
		return ret;
	/* stock tisp_init: AE0 statistics ring, then the histogram ring */
	info[3] = (uint32_t)(uintptr_t)regtrace_t23_core_dma_bufs[0].virt;
	info[6] = info[3] + 0x4000U;
	t23_aelift_fill_sensor_info(attr, width, height, fps);
	/* stock: sensor attribute expo_fs (+0xf4) picks the exposure writer */
	t23_aelift_expo_fs = regtrace_t23_get_le32(attr + 0xf4) == 1U;
	if (t23_aelift_expo_fs)
		ACCESS_ONCE(t23_isr_enable) |= BIT(12);
	T23_AELIFT_CALL(LA_tiziano_ae_init, 0, 0,
			*(uint16_t *)(void *)(oem_sensor_info + 0x3c), 0);
	t23_aelift_ready = true;
	return 0;
}

/*
 * Stream restarts.  The stock module runs tiziano_ae_init once in tisp_init
 * and keeps the AE state and the sensor exposure across FrameSource
 * restarts; this driver starts the core (and calls t23_aelift_init) at
 * every stream start.  So a restart with the same picture size and frame
 * rate keeps the AE: the lifted state (every writable stock object but the
 * sensor callbacks, the sensor info and the DMA ring pointers, and the AE
 * buffer tiziano_ae_init allocates) is taken before tiziano_ae_init writes
 * the AE hardware registers again and is put back afterwards, then the
 * last exposure and total gain go to the sensor and the ISP at once.
 * Without it the first pictures after a restart are taken at the
 * tiziano_ae_init start exposure (measured on cam-B at night: mean luma 1
 * instead of 19 in the first snapshot).
 */
static const struct {
	void *p;
	size_t n;
} t23_aelift_state[] = {
	{ oem_EffectCount0, sizeof(oem_EffectCount0) },
	{ oem_EffectFrame, sizeof(oem_EffectFrame) },
	{ oem_IspAe0WmeanParam, sizeof(oem_IspAe0WmeanParam) },
	{ oem_IspAe1WmeanParam, sizeof(oem_IspAe1WmeanParam) },
	{ oem_IspAeExp, sizeof(oem_IspAeExp) },
	{ oem_IspAeFlag, sizeof(oem_IspAeFlag) },
	{ oem_IspAeStatic, sizeof(oem_IspAeStatic) },
	{ oem_IspAeTuneParam, sizeof(oem_IspAeTuneParam) },
	{ oem__AePointPos, sizeof(oem__AePointPos) },
	{ oem__ae_ev, sizeof(oem__ae_ev) },
	{ oem__ae_parameter, sizeof(oem__ae_parameter) },
	{ oem__ae_reg, sizeof(oem__ae_reg) },
	{ oem__ae_result, sizeof(oem__ae_result) },
	{ oem__ae_stat, sizeof(oem__ae_stat) },
	{ oem__ae_wm_q, sizeof(oem__ae_wm_q) },
	{ oem__ae_zone_weight, sizeof(oem__ae_zone_weight) },
	{ oem__at_list, sizeof(oem__at_list) },
	{ oem__at_list_wdr, sizeof(oem__at_list_wdr) },
	{ oem__deflick_lut, sizeof(oem__deflick_lut) },
	{ oem__deflicker_para, sizeof(oem__deflicker_para) },
	{ oem__exp_parameter, sizeof(oem__exp_parameter) },
	{ oem__flicker_t, sizeof(oem__flicker_t) },
	{ oem__log2_lut, sizeof(oem__log2_lut) },
	{ oem__lum_list, sizeof(oem__lum_list) },
	{ oem__lum_list_wdr, sizeof(oem__lum_list_wdr) },
	{ oem__nodes_num, sizeof(oem__nodes_num) },
	{ oem__scene_para, sizeof(oem__scene_para) },
	{ oem__scene_para_wdr, sizeof(oem__scene_para_wdr) },
	{ oem__scene_roi_weight, sizeof(oem__scene_roi_weight) },
	{ oem__scene_roui_weight, sizeof(oem__scene_roui_weight) },
	{ oem__weight_lut, sizeof(oem__weight_lut) },
	{ oem_ad0_cache, sizeof(oem_ad0_cache) },
	{ oem_ae0_ev_list, sizeof(oem_ae0_ev_list) },
	{ oem_ae0_ev_list_wdr, sizeof(oem_ae0_ev_list_wdr) },
	{ oem_ae1_comp_ev_list, sizeof(oem_ae1_comp_ev_list) },
	{ oem_ae1_ev_list, sizeof(oem_ae1_ev_list) },
	{ oem_ae_algo_comp, sizeof(oem_ae_algo_comp) },
	{ oem_ae_comp_at_list, sizeof(oem_ae_comp_at_list) },
	{ oem_ae_comp_default, sizeof(oem_ae_comp_default) },
	{ oem_ae_comp_ev_list, sizeof(oem_ae_comp_ev_list) },
	{ oem_ae_comp_param, sizeof(oem_ae_comp_param) },
	{ oem_ae_comp_param_wdr, sizeof(oem_ae_comp_param_wdr) },
	{ oem_ae_comp_x, sizeof(oem_ae_comp_x) },
	{ oem_ae_ctrls, sizeof(oem_ae_ctrls) },
	{ oem_ae_ev_init_en, sizeof(oem_ae_ev_init_en) },
	{ oem_ae_ev_init_strict, sizeof(oem_ae_ev_init_strict) },
	{ oem_ae_ev_step, sizeof(oem_ae_ev_step) },
	{ oem_ae_exp_th, sizeof(oem_ae_exp_th) },
	{ oem_ae_extra_at_list, sizeof(oem_ae_extra_at_list) },
	{ oem_ae_extra_at_list_wdr, sizeof(oem_ae_extra_at_list_wdr) },
	{ oem_ae_scene_mode_th, sizeof(oem_ae_scene_mode_th) },
	{ oem_ae_scene_mode_th_wdr, sizeof(oem_ae_scene_mode_th_wdr) },
	{ oem_ae_show_info, sizeof(oem_ae_show_info) },
	{ oem_ae_stable_tol, sizeof(oem_ae_stable_tol) },
	{ oem_ag0_cache, sizeof(oem_ag0_cache) },
	{ oem_ag_new, sizeof(oem_ag_new) },
	{ oem_again_new, sizeof(oem_again_new) },
	{ oem_again_old, sizeof(oem_again_old) },
	{ oem_dg0_cache, sizeof(oem_dg0_cache) },
	{ oem_dg_new, sizeof(oem_dg_new) },
	{ oem_ev0_cache, sizeof(oem_ev0_cache) },
	{ oem_frameNum, sizeof(oem_frameNum) },
	{ oem_frame_cunt, sizeof(oem_frame_cunt) },
	{ oem_ftune_wmeans_36425, sizeof(oem_ftune_wmeans_36425) },
	{ oem_scene_luma_old, sizeof(oem_scene_luma_old) },
	{ oem_scene_luma_weight, sizeof(oem_scene_luma_weight) },
	{ oem_scene_luma_wmean, sizeof(oem_scene_luma_wmean) },
	{ oem_ta_custom_en, sizeof(oem_ta_custom_en) },
	{ oem_tisp_ae_ctrls, sizeof(oem_tisp_ae_ctrls) },
	{ oem_tisp_ae_hist, sizeof(oem_tisp_ae_hist) },
	{ oem_tisp_ae_hist_last, sizeof(oem_tisp_ae_hist_last) },
	{ oem_total_gain_new, sizeof(oem_total_gain_new) },
	{ oem_total_gain_old, sizeof(oem_total_gain_old) },
};
#define T23_AELIFT_BUF_SIZE 0x3580U
#define T23_AELIFT_STATE_BYTES (37752U)
static uint8_t *t23_aelift_saved;
static bool t23_aelift_inited;
/*
 * openimp #1014: set by the first /dev/tx-isp open of an IMP session
 * (regtrace_tx_isp_open).  Stock runs tisp_init -> tiziano_ae_init once per
 * session (ispcore_core_ops_init(sd, 1), vendor 1.3.0 tx-isp-t23.ko .text
 * 0x6a7d8; tisp_init 0x16ef0 calls tiziano_ae_init), which clears the AE
 * control block and histories (memset tisp_ae_ctrls 0xb0, ae_ctrls 0x10,
 * tisp_ae_hist 0x41c -> tisp_ae_hist_last, a zeroed ae_show_info) and
 * re-derives the parameters from tparams; the exposure (_ae_result) and the
 * other AE objects stay.  So the first stream start of a session is a fresh
 * tiziano_ae_init on the kept objects (no state restore); later stream
 * restarts inside the session keep the whole AE state as before.
 */
/*
 * openimp #1462 (beyond vendor, user OK 2026-12-14): the vendor keeps total_gain_old / again_old across streams
 * (tx-isp-t23.ko .bss 0x1af64 / 0x1af5c, written only by tisp_ae0_process_impl; tiziano_ae_init leaves them) while
 * tisp_init rebuilds the gain blocks at their init gain, so a new streamer session that stays on the previous
 * session's gain never refreshes them.  A fresh start invalidates the gates (gains are << 6, ~0 never matches; a
 * resumed stream re-applies its last gain already).  tgain_keep=1 keeps the vendor gates.
 */
static unsigned int t23_tgain_keep;
module_param_named(tgain_keep, t23_tgain_keep, uint, 0644);
MODULE_PARM_DESC(tgain_keep, "1: keep the vendor last-gain / EV gates across streamer sessions (openimp #1462; default 0)");
static bool t23_aelift_new_session;
static bool t23_aelift_flicker_pend;	/* a set while the lift was not running (#1357) */
static uint32_t t23_aelift_max_set[4];	/* value + 1 per slot, 0 = unset */

/*
 * openimp #2529 (beyond vendor): stock tiziano_ae_init reloads _ae_result (1 line), _ae_wm_q and _ae_stat from the bin
 * (tiziano_ae_params_refresh, vendor 0x487bc) while IspAeFlag[0], the one-shot fast approach, is 1 only after insmod
 * and a day/night switch.  A second session thus turns the sensor dark and waits until the 15 frame luma history has
 * forgotten the mode-table pictures (40 pictures until the right one).  Default: a new session goes on from the
 * exposure the last one ended with and approaches the target like the first start after insmod.
 */
static unsigned int t23_ae_session_keep = 1;
module_param_named(ae_session_keep, t23_ae_session_keep, uint, 0644);
MODULE_PARM_DESC(ae_session_keep, "1: a new streamer session starts from the exposure of the last one (openimp #2529; default), 0: vendor start from the bin");

/* the sensor stops: the pause until the next session decides how that one starts (#2591) */
static void t23_aelift_stream_off(void)
{
	tx_isp_ae_start_off(&t23_ae_start, jiffies);
}

/* the longest integration time of this sensor mode */
static uint32_t t23_aelift_max_it(void)
{
	return *(const uint16_t *)(const void *)(oem_sensor_info + 0x4c);
}

/* after the init of a new session; carry = the last _ae_result (it, again, dgain long / short) or NULL */
static void t23_aelift_session_keep(const uint32_t *carry)
{
	uint32_t q = ((const uint32_t *)(const void *)oem__AePointPos)[0] & 31, *res = (uint32_t *)(void *)oem__ae_result;
	uint32_t lines = t23_aelift_max_it() / T23_AES_SHORT;
	uint16_t code = 0;

	((uint32_t *)(void *)oem_IspAeFlag)[0] = 1;	/* stock fast approach (ae0_tune2: ftune_wmeans) */
	/*
	 * #2650: fill the gain and EV delay lines on the first AE run (tisp_ae0_process_impl; stock only after insmod, a
	 * day / night or a WDR switch).
	 * Else the ISP digital gain of the last session (x 4 at night) is on the first pictures of this one.
	 */
	((uint32_t *)(void *)oem_IspAeFlag)[9] = 1;
	if (!carry)
		return;
	tx_isp_ae_start_arm(&t23_ae_start, T23_AES_WAIT);	/* #2593: the light may have come on */
	memcpy(oem__ae_result, carry, sizeof(oem__ae_result));
	t23_aelift_it = t23_aelift_last[0];	/* sent after the stream on (t23_aelift_stream_packed) */
	t23_aelift_again = t23_aelift_last[1];
	/* #2591: a night exposure after a long pause: half of the longest lines at gain 1, the first AE run decides */
	if (tx_isp_ae_start_probe(&t23_ae_start, lines, 1, (uint32_t)((((uint64_t)carry[0] * carry[1] >> q) * carry[2]) >> q))) {
		t23_aelift_alloc_again(0, &code, 0, 0);
		res[0] = lines;
		res[1] = res[2] = 1U << q;
		t23_aelift_it = lines;
		t23_aelift_again = code;
	}
}

static void t23_aelift_session_open(void)
{
	t23_aelift_new_session = true;
	if (t23_aelift_it && t23_aelift_again) {	/* #2529 */
		t23_aelift_last[0] = t23_aelift_it;
		t23_aelift_last[1] = t23_aelift_again;
	}
	/* #2530: the maximum gains and the antiflicker mode of an ended session (stock reads the bin again) */
	memset(t23_aelift_max_set, 0, sizeof(t23_aelift_max_set));
	regtrace_t23_ae_flicker_mode = 0;
	t23_aelift_flicker_pend = false;
	/* #1014: the sensor gets its mode table again; as stock nothing sends
	 * the previous session's exposure after the stream on
	 * (t23_aelift_stream_packed = 0 until the AE writes one) */
	if (regtrace_t23_sensor_session_reinit) {
		t23_aelift_it = 0;
		t23_aelift_again = 0;
	}
}
static uint32_t t23_aelift_init_w, t23_aelift_init_h, t23_aelift_init_fps;
static uint32_t t23_aelift_tgain;		/* last event-4 total gain, Q16 */
static uint32_t t23_aelift_ev_q10;		/* last event-6 scene EV, Q10 */
static uint32_t t23_aelift_ev_hi;
static bool t23_aelift_ev_seen;

/*
 * Scene EV for AWB (indoor/outdoor weights) and the CCM saturation.  Stock
 * gets it from AE event 6 (tisp_long_ev_update -> tisp_awb_ev_update,
 * tisp_ccm_ev_update); with the HLIL substitute it is its rung EV.
 */
static uint32_t regtrace_t23_ae_ev_q10(void)
{
	if (regtrace_t23_source_ae_oem && t23_aelift_ev_seen)
		return t23_aelift_ev_q10;
	return regtrace_t23_source_ae_hlil_ev;
}

static void t23_aelift_state_copy(bool save)
{
	uint8_t *q = t23_aelift_saved;
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(t23_aelift_state); i++) {
		if (save)
			memcpy(q, t23_aelift_state[i].p, t23_aelift_state[i].n);
		else
			memcpy(t23_aelift_state[i].p, q, t23_aelift_state[i].n);
		q += t23_aelift_state[i].n;
	}
	if (t23_aelift_buf) {
		if (save)
			memcpy(q, t23_aelift_buf, T23_AELIFT_BUF_SIZE);
		else
			memcpy(t23_aelift_buf, q, T23_AELIFT_BUF_SIZE);
	}
}

static void t23_aelift_s_max_gain_locked(unsigned int slot,
					 unsigned int flag_off, uint32_t value);
static int t23_aelift_s_antiflick_locked(uint32_t hz);

static void t23_aelift_start(void)
{
	uint32_t fps = regtrace_t23_sensor_held_fps();
	uint32_t width = regtrace_t23_source_sensor_width;
	uint32_t height = regtrace_t23_source_sensor_height;
	uint32_t it = t23_aelift_it, again = t23_aelift_again;
	struct regtrace_t23_ev_info evi = { 0 };
	uint32_t carry[ARRAY_SIZE(oem__ae_result) / 4];
	unsigned long flags;
	bool resume, fresh, same;
	int ret;

	if (!regtrace_t23_source_ae_oem)
		return;
	tx_isp_ae_start_on(&t23_ae_start, jiffies, HZ);
	/* no AE run of the previous stream is left over */
	flush_work(&t23_aelift_work);
	if (!t23_aelift_saved)
		t23_aelift_saved = kmalloc(T23_AELIFT_STATE_BYTES, GFP_KERNEL);
	fresh = t23_aelift_new_session;	/* first start after the first open of a session (#749) */
	if (fresh)
		t23_ae_start.armed = 0;	/* t23_aelift_session_keep arms it */
	same = t23_aelift_inited &&
	       width == t23_aelift_init_w && height == t23_aelift_init_h &&
	       fps == t23_aelift_init_fps;
	resume = !t23_aelift_new_session &&
		 same && t23_aelift_saved && it && again;
	mutex_lock(&t23_aelift_mutex);
	memcpy(carry, oem__ae_result, sizeof(carry));
	if (resume)
		t23_aelift_state_copy(true);
	ret = t23_aelift_init(width, height, fps);
	if (!ret) {
		t23_aelift_inited = true;
		t23_aelift_new_session = false;
		t23_aelift_init_w = width;
		t23_aelift_init_h = height;
		t23_aelift_init_fps = fps;
	}
	if (!ret && resume)
		t23_aelift_state_copy(false);
	/* stock: a frame rate set before the stream start keeps its limit, its only tiziano_ae_init ran before (#2739) */
	if (!ret && !resume && regtrace_t23_sensor_fps_request) {
		T23_AE_WORDS(oem_tisp_ae_ctrls)[7] = T23_AE_WORDS(oem_sensor_ctrl)[11];
		T23_AE_WORDS(oem_tisp_ae_ctrls)[23] = T23_AE_WORDS(oem_sensor_ctrl)[21];
	}
	if (!ret && fresh && t23_ae_session_keep)
		t23_aelift_session_keep(same && t23_aelift_last[0] && t23_aelift_last[1] && carry[0] ? carry : NULL);
	/* #1462: a fresh start rebuilt the gain blocks at their init gain; the first gain / EV event must reach them */
	if (!ret && !resume && !t23_tgain_keep) {
		memset(oem_total_gain_old, 0xff, sizeof(oem_total_gain_old));
		memset(oem_again_old, 0xff, sizeof(oem_again_old));
		t23_aelift_ev_seen = false;
		t23_algo_gates_open();	/* openimp #2708: the same for a custom AE library */
	}
	/* #749 (beyond vendor, user decisions 2026-11-21 / 2026-12-12): the first stream start of a NEW tx-isp
	 * session (first open after the last close: a new or restarted streamer process) runs the AE in auto.
	 * The resumed state would bring back a manual AE (SetAeAttr / SetAeFreeze) of the previous, possibly
	 * crashed streamer run: clear the freeze / it / again / dgain / ISP-dgain manual words of the long
	 * (0, 15, 16, 17, 38) and the short frame (26, 18, 19, 28, 39), see t23x_ae_manual_set; the manual
	 * values stay (unused).  A stream restart inside the same session keeps the manual AE. */
	if (!ret && fresh) {
		static const uint8_t man[] = { 0, 15, 16, 17, 38, 26, 18, 19, 28, 39 };
		uint32_t *c = (uint32_t *)(void *)oem_tisp_ae_ctrls;
		unsigned int k;

		for (k = 0; k < sizeof(man); k++)
			c[man[k]] = 0;
	}
	mutex_unlock(&t23_aelift_mutex);
	if (!ret && resume) {
		spin_lock_irqsave(&t23_aelift_ev_lock, flags);
		t23_aelift_ev_count = 0;	/* tiziano_ae_init's start gain */
		spin_unlock_irqrestore(&t23_aelift_ev_lock, flags);
		t23_aelift_it = it;
		t23_aelift_again = again;
		t23_aelift_expo_dirty = false;
		t23_aelift_fs_drop();
		regtrace_t23_call_sensor_exposure((again << 16) | it,
						  "ae-oem-resume");
		if (t23_aelift_tgain)
			regtrace_t23_source_apply_total_gain_value(
				t23_aelift_tgain, 0, false, false);
		printk(KERN_WARNING
		       "t23: stock AE0 resumed it=%u again=%u tgain=0x%x\n",
		       it, again, t23_aelift_tgain);
	}
	/* the line time of the new mode for a replayed exposure set (#1358);
	 * regtrace_t23_ev_info_get takes t23_aelift_mutex */
	if (!ret && !resume)
		regtrace_t23_ev_info_get(&evi);
	/* maximum gains set before the lift ran (fresh start only: a resumed
	 * state already holds them) */
	mutex_lock(&t23_aelift_mutex);
	if (!ret && !resume) {
		if (t23_aelift_max_set[1])
			t23_aelift_s_max_gain_locked(1U, 0x14U,
						     t23_aelift_max_set[1] - 1U);
		if (t23_aelift_max_set[3])
			t23_aelift_s_max_gain_locked(3U, 0x1cU,
						     t23_aelift_max_set[3] - 1U);
	}
	/* an anti-flicker mode set before the lift ran: on a fresh start,
	 * and any set (off too) made while the lift was stopped (#1357) */
	if (!ret && ((!resume && regtrace_t23_ae_flicker_mode) || t23_aelift_flicker_pend))
		t23_aelift_s_antiflick_locked(
			regtrace_t23_ae_flicker_mode == 1U ? 50U :
			regtrace_t23_ae_flicker_mode == 2U ? 60U : 0U);
	if (!ret)
		t23_aelift_flicker_pend = false;
	/* an AE compensation set before the lift ran (it is stored only) */
	if (!ret && regtrace_t23_source_ae_compensation != 128U)
		T23_AELIFT_CALL(LA_tisp_ae_s_comp,
				regtrace_t23_source_ae_compensation, 0, 0, 0);
	/* AE attribute / freeze / exposure, histogram bounds, target list and
	 * AE minimum of this session: stock sets them after its only
	 * tiziano_ae_init (tisp_init); here a fresh start's init clears or
	 * reloads them (#1358).  A resumed state already holds them. */
	if (!ret && !resume)
		t23x_rec_ae_replay_locked(evi.line_us);
	mutex_unlock(&t23_aelift_mutex);
	printk(KERN_WARNING
	       "t23: stock AE0 (lifted) %s ret=%d fps=0x%x\n",
	       ret ? "NOT started" : "active", ret, fps);
}

/*
 * Stock tiziano_ae_s_max_again / tiziano_ae_s_max_isp_dgain on the lifted
 * copies: the reload flag in ae_extra_at_list_wdr (+0x14 again, +0x1c ISP
 * dgain), ae_exp_th[slot] = 2^(value/32) in Q10, IspAeFlag[7] = 0.  The
 * values are kept across a stream restart's tiziano_ae_init by the state
 * copy (t23_aelift_start).
 */
static void t23_aelift_s_max_gain_locked(unsigned int slot,
					 unsigned int flag_off, uint32_t value)
{
	if (!regtrace_t23_source_ae_oem)
		return;
	t23_aelift_max_set[slot & 3U] = value + 1U;
	*(uint32_t *)(void *)(oem_ae_extra_at_list_wdr + flag_off) = 1;
	((uint32_t *)(void *)oem_ae_exp_th)[slot] =
		tisp_math_exp2(value, 5, 10);
	((uint32_t *)(void *)oem_IspAeFlag)[7] = 0;
}

static void t23_aelift_s_max_gain(unsigned int slot, unsigned int flag_off,
				  uint32_t value)
{
	mutex_lock(&t23_aelift_mutex);
	t23_aelift_s_max_gain_locked(slot, flag_off, value);
	mutex_unlock(&t23_aelift_mutex);
}

/*
 * Stock tisp_s_antiflick (0x658c4) for the lifted AE.  hz is 0 (off), 50 or
 * 60 (the 0x980918 power line control maps 0/1/2 through the same table).
 * The deflicker parameters (12 bytes, word 0 = enable) and the flicker
 * timing (24 bytes: hz, fps, VTS, sensor+0x48) come from the active bank
 * (tparams+0x13348/+0x13354); tiziano_deflicker_expt_tune rebuilds the
 * deflicker LUT for hz; both blocks go back into tparams and the day and
 * night banks (+584/+596, so a day/night refresh keeps them), into the AE's
 * copies with the reload flags (tisp_api_ae_deflick_para_set /
 * tisp_api_ae_flick_t_set) and tisp_ae_trig reloads the AE hardware
 * parameters.  Off keeps the last frequency, as stock; the start value is
 * the stock one (.data 0x34a80 = 50).
 */
static uint32_t t23_aelift_flicker_hz = 50;

static int t23_aelift_s_antiflick_locked(uint32_t hz)
{
	uint32_t *flags = (uint32_t *)(void *)oem_IspAeFlag;
	uint32_t para[3];
	uint32_t ft[6];
	uint32_t stk[8] = { 0 };
	uint32_t fps;
	uint32_t vts;
	uint32_t u48;

	if (hz != 0 && hz != 50U && hz != 60U)
		return -EINVAL;
	if (hz)
		t23_aelift_flicker_hz = hz;
	if (!t23_aelift_ready) {
		t23_aelift_flicker_pend = true;
		return 0;	/* t23_aelift_start replays it */
	}
	memcpy(para, tparams + 0x13348, sizeof(para));
	memcpy(ft, tparams + 0x13354, sizeof(ft));
	para[0] = hz ? 1U : 0U;
	fps = *(uint32_t *)(void *)(oem_sensor_info + 0x30);
	vts = *(uint16_t *)(void *)(oem_sensor_info + 0x4a);
	u48 = *(uint16_t *)(void *)(oem_sensor_info + 0x48);
	/* stock outgoing argument area: 16(sp) LUT, 20(sp) node count */
	stk[4] = (uint32_t)(uintptr_t)oem__deflick_lut;
	stk[5] = (uint32_t)(uintptr_t)oem__nodes_num;
	LA_tiziano_deflicker_expt(t23_aelift_flicker_hz, fps, vts, u48,
				  (uint32_t)(uintptr_t)stk);
	ft[0] = t23_aelift_flicker_hz;
	ft[1] = fps;
	ft[2] = vts;
	ft[3] = u48;
	memcpy(tparams + 0x13348, para, sizeof(para));
	memcpy(oem__deflicker_para, para, sizeof(para));
	memcpy(tparams + 0x13354, ft, sizeof(ft));
	memcpy(oem__flicker_t, ft, sizeof(ft));
	if (tparams_day) {
		memcpy((void *)(tparams_day + 584), para, sizeof(para));
		memcpy((void *)(tparams_day + 596), ft, sizeof(ft));
	}
	if (tparams_night) {
		memcpy((void *)(tparams_night + 584), para, sizeof(para));
		memcpy((void *)(tparams_night + 596), ft, sizeof(ft));
	}
	/* tisp_ae_trig on the lifted copies */
	flags[4] = 1;
	flags[5] = 1;
	flags[6] = 1;
	flags[7] = 0;
	T23_AELIFT_CALL(LA_tiziano_ae_set_hardware_param, 0,
			(uint32_t)(uintptr_t)oem__ae_parameter, 1, 0);
	printk(KERN_INFO
	       "t23: stock AE0 antiflicker %u Hz (enable %u) fps=0x%x vts=%u\n",
	       t23_aelift_flicker_hz, para[0], fps, vts);
	return 0;
}

/*
 * Runtime frame rate change (#2089), after the sensor took the new rate and
 * its attributes were synced.  Stock tisp_set_fps (0x655f8) calls
 * sensor_ctrl.fps_control = sensor_fps_control (0x100c0), which copies from
 * the sensor attributes: u16 +0xb4 / +0xb6 -> sensor_ctrl u16 +0x02 / +0x04,
 * +0xa8 -> +0x28, +0xb8 -> +0x2c and +0x30, +0xae -> +0x34, +0xdc -> +0x50,
 * +0xde -> +0x54 (all u16 -> u32), and returns the core's fps word.  Then:
 * sensor_info +0x30 = fps, +0x3c/+0x3e = (u16)ctrl+0x28, +0x40/+0x4c =
 * (u16)ctrl+0x2c, +0x42 = ctrl+0x34, +0x56 = ctrl+0x50, +0x58 = ctrl+0x54,
 * +0x48/+0x4a = ctrl u16 +0x02/+0x04; tisp_ae_ctrls word 7 (it max) =
 * ctrl+0x2c, word 23 = ctrl+0x54; with flicker_hz != 0 (50 from the start,
 * then the last antiflicker frequency) tiziano_deflicker_expt_tune(hz, fps,
 * VTS, HTS) rebuilds the deflicker LUT.  Before the lift runs,
 * t23_aelift_init fills all of it from the attributes anyway.
 * Beyond vendor: ae0_tune2 keeps its it / gain pair while the EV is stable,
 * so a pair made for a lower rate would hold the sensor at that rate; the
 * stock one-shot IspAeFlag[6] makes it split the same EV again.
 */
static void t23_aelift_fps_sync(uint32_t fps)
{
	uint8_t *sc = oem_sensor_ctrl;
	uint8_t *si = oem_sensor_info;
	uint32_t *c = (uint32_t *)(void *)oem_tisp_ae_ctrls;
	unsigned char *attr;
	uint32_t stk[8] = { 0 };

	if (!regtrace_t23_source_ae_oem)
		return;
	mutex_lock(&t23_aelift_mutex);
	attr = t23_aelift_attr();
	if (!t23_aelift_ready || !attr)
		goto out;
	/* stock sensor_fps_control */
	*(uint16_t *)(void *)(sc + 0x02) = regtrace_t23_get_le16(attr + 0xb4);
	*(uint16_t *)(void *)(sc + 0x04) = regtrace_t23_get_le16(attr + 0xb6);
	*(uint32_t *)(void *)(sc + 0x28) = regtrace_t23_get_le16(attr + 0xa8);
	*(uint32_t *)(void *)(sc + 0x2c) = regtrace_t23_get_le16(attr + 0xb8);
	*(uint32_t *)(void *)(sc + 0x50) = regtrace_t23_get_le16(attr + 0xdc);
	*(uint32_t *)(void *)(sc + 0x54) = regtrace_t23_get_le16(attr + 0xde);
	*(uint32_t *)(void *)(sc + 0x30) = regtrace_t23_get_le16(attr + 0xb8);
	*(uint32_t *)(void *)(sc + 0x34) = regtrace_t23_get_le16(attr + 0xae);
	/* stock tisp_set_fps */
	*(uint32_t *)(void *)(si + 0x30) = fps;
	*(uint16_t *)(void *)(si + 0x3c) = (uint16_t)*(uint32_t *)(void *)(sc + 0x28);
	*(uint16_t *)(void *)(si + 0x3e) = (uint16_t)*(uint32_t *)(void *)(sc + 0x28);
	*(uint16_t *)(void *)(si + 0x40) = (uint16_t)*(uint32_t *)(void *)(sc + 0x2c);
	*(uint16_t *)(void *)(si + 0x4c) = (uint16_t)*(uint32_t *)(void *)(sc + 0x2c);
	c[7] = *(uint32_t *)(void *)(sc + 0x2c);
	c[23] = *(uint32_t *)(void *)(sc + 0x54);
	*(uint16_t *)(void *)(si + 0x42) = (uint16_t)*(uint32_t *)(void *)(sc + 0x34);
	*(uint16_t *)(void *)(si + 0x56) = (uint16_t)*(uint32_t *)(void *)(sc + 0x50);
	*(uint16_t *)(void *)(si + 0x48) = *(uint16_t *)(void *)(sc + 0x02);
	*(uint16_t *)(void *)(si + 0x58) = (uint16_t)*(uint32_t *)(void *)(sc + 0x54);
	*(uint16_t *)(void *)(si + 0x4a) = *(uint16_t *)(void *)(sc + 0x04);
	if (t23_aelift_flicker_hz) {
		/* stock tiziano_deflicker_expt_tune: 16(sp) LUT, 20(sp) node count */
		stk[4] = (uint32_t)(uintptr_t)oem__deflick_lut;
		stk[5] = (uint32_t)(uintptr_t)oem__nodes_num;
		LA_tiziano_deflicker_expt(t23_aelift_flicker_hz,
					  *(uint32_t *)(void *)(si + 0x30),
					  *(uint16_t *)(void *)(si + 0x4a),
					  *(uint16_t *)(void *)(si + 0x48),
					  (uint32_t)(uintptr_t)stk);
	}
	if (!c[15])	/* not with a manual integration time */
		((uint32_t *)(void *)oem_IspAeFlag)[6] = 1;
out:
	mutex_unlock(&t23_aelift_mutex);
}

static int t23_aelift_s_antiflick(uint32_t hz)
{
	int ret;

	mutex_lock(&t23_aelift_mutex);
	t23_aelift_set_busy(true);
	ret = t23_aelift_s_antiflick_locked(hz);
	t23_aelift_set_busy(false);
	mutex_unlock(&t23_aelift_mutex);
	return ret;
}

/* the sensor runs with the kept exposure of the last session and the AE did not step yet (#2593) */
static bool t23_aelift_start_pending(void)
{
	return regtrace_t23_source_ae_oem && t23_ae_start.armed && t23_aelift_stream_packed();
}

/* one sensor frame, at most 100 ms */
static unsigned int t23_aelift_frame_ms(void)
{
	uint32_t fps = t23_aelift_init_fps;	/* num << 16 | den */

	return fps >> 16 ? min(1000U * (fps & 0xffffU) / (fps >> 16), 100U) : 0;
}

/* Sensor stream on: the exposure the lifted AE set last (0 = none yet). */
static uint32_t t23_aelift_stream_packed(void)
{
	if (!t23_aelift_ready || !t23_aelift_it || !t23_aelift_again)
		return 0;
	return (t23_aelift_again << 16) | t23_aelift_it;
}

/* core interrupt: status bits 26 (AE0 statistics) and 27 (histogram) */
static bool t23_aelift_irq(uint32_t status)
{
	if (!regtrace_t23_source_ae_oem || !t23_aelift_ready)
		return false;
	t23_aelift_fs_irq(status);
	spin_lock(&t23_aelift_irq_lock);
	if (!t23_aelift_busy) {
		if (status & BIT(26))
			T23_AELIFT_CALL(LA_ae0_interrupt_static, 0, 0, 0, 0);
		if (status & BIT(27))
			T23_AELIFT_CALL(LA_ae0_interrupt_hist, 0, 0, 0, 0);
	}
	spin_unlock(&t23_aelift_irq_lock);
	return true;
}

/*
 * Stock tisp_ae_mean_update (tiziano_awb_set_lum_th_freq, hard IRQ) on the
 * objects of the running stock AE: the AE0 zone means behind
 * IspAe0WmeanParam +0x1c (stock tiziano_ae_para_addr: IspAeStatic +0x32ac),
 * the zone grid _ae_parameter u16 +4 (rows) and u16 +12 (columns), _ae_reg
 * +8.  As stock, the sum starts from the last wmean_new (stock .data 0x400)
 * and a frame without zones keeps it.  False (no update, the caller keeps
 * its register) when the AE is not running, the zone pointer is not inside
 * IspAeStatic, or _ae_reg +8 is still 0 (stock would divide by it).
 */
static uint32_t t23_aelift_wmean_new = 0x400U;

static noinline bool t23_aelift_mean_update(uint32_t *mean, uint32_t *scale)
{
	const uint32_t *zones;
	uint32_t rows, cols, div, sum, r, c;
	uintptr_t z, base = (uintptr_t)oem_IspAeStatic;
	bool any = false;

	if (!regtrace_t23_source_ae_oem || !t23_aelift_ready)
		return false;
	spin_lock(&t23_aelift_irq_lock);
	if (t23_aelift_busy) {
		spin_unlock(&t23_aelift_irq_lock);
		return false;
	}
	rows = *(const uint16_t *)(oem__ae_parameter + 4);
	cols = *(const uint16_t *)(oem__ae_parameter + 12);
	div = *(const uint32_t *)(oem__ae_reg + 8);
	z = *(const uint32_t *)(oem_IspAe0WmeanParam + 0x1c);
	if (!div || !rows || !cols || rows > 15U || cols > 15U ||
	    z < base || z + rows * 60U > base + sizeof(oem_IspAeStatic)) {
		spin_unlock(&t23_aelift_irq_lock);
		return false;
	}
	sum = t23_aelift_wmean_new;
	for (r = 0; r < rows; r++) {
		zones = (const uint32_t *)(z + r * 60U);
		for (c = 0; c < cols; c++) {
			sum += zones[c];
			any = true;
		}
	}
	if (any)
		t23_aelift_wmean_new = sum;
	t23_aelift_wmean_new = ((t23_aelift_wmean_new / (rows * cols)) << 10) / div;
	*mean = t23_aelift_wmean_new;
	*scale = div;
	spin_unlock(&t23_aelift_irq_lock);
	return true;
}

/*
 * stock tisp_long_ev_update: arg0/arg1 = scene EV, Q10, low/high word;
 * nothing happens unless it changed.  Then, in stock order: AWB takes it as
 * is (tisp_awb_ev_update); the CCM is recomputed when the EV moved by more
 * than the stock gate (tisp_ccm_ev_update; the HLIL substitute checks the
 * same on a rung change); ADR and defog when not bypassed
 * (regtrace_t23_ae_ev_adr_defog); BCSH gets tisp_bcsh_ev_update(ev, hi),
 * gated like the HLIL substitute's call.  Also the event 6 of the custom AE
 * library path (t23_algo_ae_apply, stock tisp_ae_algo_handle).
 */
static void t23_aelift_ev_event(uint32_t q10, uint32_t hi)
{
	bool changed = !t23_aelift_ev_seen || q10 != t23_aelift_ev_q10 ||
		       hi != t23_aelift_ev_hi;

	t23_aelift_ev_q10 = q10;
	t23_aelift_ev_hi = hi;
	t23_aelift_ev_seen = true;
	/* stock tisp_ccm_ev_update: EV-delta gate (#1016) */
	if (changed)
		regtrace_t23_source_ccm_ev_update(t23_aelift_ev_q10);
	if (changed)
		regtrace_t23_ae_ev_adr_defog(t23_aelift_ev_q10,
					     t23_aelift_ev_hi);
	if (changed && regtrace_t23_source_bcsh_events) {
		tisp_bcsh_ev_update(t23_aelift_ev_q10,
				    t23_aelift_ev_hi);
		regtrace_t23_source_bcsh_ev_events++;
	}
	t23_gamma_plus_ev(q10, hi);	/* #1163 oimp_gamma_plus after the stock fan-out (default: no write) */
}

#include "../common/tx_isp_ae_speed.h"

/* openimp #1104: switchable AE fall speed (beyond vendor, default 0 = the bin values; driver/common/tx_isp_ae_speed.h) */
static int t23_ae_speed;
module_param_named(ae_speed, t23_ae_speed, int, 0644);
MODULE_PARM_DESC(ae_speed, "oimp_ae_plus: AE fall speed after a brightness rise: 0 = vendor bin (default), 1 = T40-equal, 2 = fast, 3 = custom (ae_speed_dn/_dnk/_min/_boost/_hist), 4 = runs as 1 here (the latency-compensated law #1158 is T31 only), other values = 0");
static unsigned int t23_ae_speed_custom[5];
module_param_named(ae_speed_dn, t23_ae_speed_custom[0], uint, 0644);
MODULE_PARM_DESC(ae_speed_dn, "ae_speed=3: fall coefficient, Q10 (bin 0x9a), 0 = bin");
module_param_named(ae_speed_dnk, t23_ae_speed_custom[1], uint, 0644);
MODULE_PARM_DESC(ae_speed_dnk, "ae_speed=3: linear/quadratic knee, Q10 (bin 0x200), 0 = bin");
module_param_named(ae_speed_min, t23_ae_speed_custom[2], uint, 0644);
MODULE_PARM_DESC(ae_speed_min, "ae_speed=3: minimum step, Q10 (bin 4), 0 = bin");
module_param_named(ae_speed_boost, t23_ae_speed_custom[3], uint, 0644);
MODULE_PARM_DESC(ae_speed_boost, "ae_speed=3: over-exposed share boost (_exp_parameter[7]/[8], bin 1-2), 0 = bin");
module_param_named(ae_speed_hist, t23_ae_speed_custom[4], uint, 0644);
MODULE_PARM_DESC(ae_speed_hist, "ae_speed=3: luma history length (_exp_parameter[2], bin 1 or 15), 0 = bin");
static struct tx_isp_ae_speed_state t23_ae_speed_st;
static int t23_ae_speed_run;	/* ae_speed of the current AE run (read once per run) */

/* openimp #1157 / #1155 (beyond vendor, sets 1 / 2 / 4): the rise step takes min(bin boost, 2) (sel = antiflicker mode: 0 ->
 * _exp_parameter[7], else [8]: the dfk0 select before the tisp_ae_tune call of ae0_tune2) */
static uint64_t t23_ae_speed_tune(uint32_t ctx, uint32_t value, uint32_t direction, uint32_t result, uint32_t csp, uint32_t sel)
{
	return tx_isp_ae_speed_tune_split(LA_tisp_ae_tune, &t23_ae_speed_st, t23_ae_speed_run, sel ? 4 : 3,
					  ctx, value, direction, result, csp);
}

/* openimp #1157 / #1155 (beyond vendor, sets 1 / 2 / 4): step factor kept in 0.5..1.5 after the minimum step */
static void t23_ae_speed_floor(uint32_t qm, uint32_t *hi, uint32_t *lo)
{
	tx_isp_ae_speed_fall_floor_hl(t23_ae_speed_run, qm, hi, lo);
}

static void t23_ae_speed_update(void)
{
	int mode = ACCESS_ONCE(t23_ae_speed);

	t23_ae_speed_run = mode;
	if (mode == 0 && !t23_ae_speed_st.active)
		return;
	tx_isp_ae_speed_apply((uint32_t *)oem_ae_ev_step, (uint32_t *)oem__exp_parameter,
			   ((uint32_t *)oem__AePointPos)[0], mode, t23_ae_speed_custom, &t23_ae_speed_st);
}

/* openimp #1161 oimp_flicker_plus (OIMP Plus, beyond vendor, default 0 = vendor; driver/common/tx_isp_flicker.h): the T41
 * vendor flicker detector on the stock AE0 zone copy (IspAeStatic + 13872, the source of stock tisp_ae_get_y_zone
 * 0x4a300) after each lifted AE run, and antiflicker AUTO as the gain-mode word of the stock deflicker split. */
#include "../common/tx_isp_flicker.h"
#define OIMP_FLK_BSS __attribute__((section(".bss.oimp_flk")))
#define OIMP_FLK_DATA __attribute__((section(".data.oimp_flk")))
static int t23_ae_flicker_detect OIMP_FLK_BSS;
static int t23_antiflicker_auto OIMP_FLK_BSS;
static unsigned int t23_ae_flicker_para[4] OIMP_FLK_DATA = TX_ISP_FLK_PARA_INIT;
static unsigned int t23_antiflicker_auto_hold OIMP_FLK_DATA = TX_ISP_FLK_AUTO_HOLD;
static struct { uint32_t on, flag, figure, raised; } t23_flk OIMP_FLK_BSS;	/* what the parameters show */
static struct tx_isp_flicker *t23_flk_st OIMP_FLK_BSS;	/* 12 KB, from the first time a switch is set (openimp #2505) */
/* the AE run must not allocate: the state exists before a switch is on */
static int t23_flk_switch_set(const char *val, const struct kernel_param *kp)
{
	int v, ret = kstrtoint(val, 0, &v);

	if (ret)
		return ret;
	if (v && !t23_flk_st) {
		struct tx_isp_flicker *st = vzalloc(sizeof(*st));

		if (!st)
			return -ENOMEM;
		smp_wmb();
		ACCESS_ONCE(t23_flk_st) = st;
	}
	return param_set_int(val, kp);
}
static const struct kernel_param_ops t23_flk_switch_ops = { .set = t23_flk_switch_set, .get = param_get_int };
module_param_cb(ae_flicker_detect, &t23_flk_switch_ops, &t23_ae_flicker_detect, 0644);
__MODULE_PARM_TYPE(ae_flicker_detect, "int");
MODULE_PARM_DESC(ae_flicker_detect, "oimp_flicker_plus: 1 = run the T41 mains-flicker detector on the AE zone means (observer only), 0 = off (vendor)");
module_param_cb(antiflicker_auto, &t23_flk_switch_ops, &t23_antiflicker_auto, 0644);
__MODULE_PARM_TYPE(antiflicker_auto, "int");
MODULE_PARM_DESC(antiflicker_auto, "oimp_flicker_plus: 1 = antiflicker AUTO: with antiflicker 50/60 Hz on, the integration time may go below one flicker period while no flicker is detected (runs the detector), 0 = vendor");
module_param_named(ae_flicker_thr, t23_ae_flicker_para[0], uint, 0644);
MODULE_PARM_DESC(ae_flicker_thr, "oimp_flicker_plus: figure threshold (T41 vendor 20)");
module_param_named(ae_flicker_tol, t23_ae_flicker_para[1], uint, 0644);
MODULE_PARM_DESC(ae_flicker_tol, "oimp_flicker_plus: history tolerance (T41 vendor 30)");
module_param_named(ae_flicker_n, t23_ae_flicker_para[2], uint, 0644);
MODULE_PARM_DESC(ae_flicker_n, "oimp_flicker_plus: largest differences averaged per zone row, 1..15 (T41 vendor 14)");
module_param_named(ae_flicker_hist, t23_ae_flicker_para[3], uint, 0644);
MODULE_PARM_DESC(ae_flicker_hist, "oimp_flicker_plus: figure history length, 2..10 (T41 vendor 5)");
module_param_named(antiflicker_auto_hold, t23_antiflicker_auto_hold, uint, 0644);
MODULE_PARM_DESC(antiflicker_auto_hold, "oimp_flicker_plus: AE runs AUTO stays on the flicker grid after a detection (1500)");
module_param_named(ae_flicker_state, t23_flk.flag, uint, 0444);
MODULE_PARM_DESC(ae_flicker_state, "oimp_flicker_plus: 1 = mains flicker detected (read only)");
module_param_named(ae_flicker_figure, t23_flk.figure, uint, 0444);
MODULE_PARM_DESC(ae_flicker_figure, "oimp_flicker_plus: last detector figure, compared with ae_flicker_thr (read only)");
module_param_named(ae_flicker_raised, t23_flk.raised, uint, 0444);
MODULE_PARM_DESC(ae_flicker_raised, "oimp_flicker_plus: times the flag rose (read only)");

#define T23_FLK_ZONE_OFF 13872U	/* stock tisp_ae_get_y_zone: memcpy(dst, IspAeStatic + 13872, 900) */

/* the stock AE run with the AUTO word around it and the detector after it (caller holds t23_aelift_mutex) */
static noinline void t23_flicker_ae_run(void)
{
	uint32_t *para = (uint32_t *)oem__deflicker_para, saved = 0, n;
	int on = ACCESS_ONCE(t23_ae_flicker_detect) || ACCESS_ONCE(t23_antiflicker_auto);
	struct tx_isp_flicker *st = t23_flk_st;	/* set before a switch was */
	int ovr = tx_isp_flicker_auto_pre(st, ACCESS_ONCE(t23_antiflicker_auto), para, &saved);

	T23_AELIFT_CALL(LA_tisp_ae0_process, 0, 0, 0, 0);
	tx_isp_flicker_auto_post(ovr, para, saved);
	n = (uint32_t)*(const uint16_t *)(oem__ae_parameter + 4) * *(const uint16_t *)(oem__ae_parameter + 12);
	BUILD_BUG_ON(sizeof(oem_IspAeStatic) < T23_FLK_ZONE_OFF + 900U);
	tx_isp_flicker_frame(st, t23_ae_flicker_para, (const uint32_t *)(oem_IspAeStatic + T23_FLK_ZONE_OFF), n, on,
			     ACCESS_ONCE(t23_antiflicker_auto_hold));
	t23_flk.on = st->on;
	t23_flk.flag = st->flag;
	t23_flk.figure = st->figure;
	t23_flk.raised = st->raised;
}

static void t23_aelift_work_fn(struct work_struct *work)
{
	struct t23_aelift_event ev[T23_AELIFT_EVENTS];
	unsigned long flags;
	unsigned int n, i;

	mutex_lock(&t23_aelift_mutex);
	if (!t23_aelift_ready) {
		mutex_unlock(&t23_aelift_mutex);
		return;
	}
	t23_ae_speed_update();
	if (ACCESS_ONCE(t23_ae_flicker_detect) || ACCESS_ONCE(t23_antiflicker_auto) || t23_flk.on)
		t23_flicker_ae_run();	/* openimp #1161 */
	else
		T23_AELIFT_CALL(LA_tisp_ae0_process, 0, 0, 0, 0);
	mutex_unlock(&t23_aelift_mutex);
	/* stock tisp_ae0_process: complete(&ae_algo_comp) while ta_custom_en == 1 */
	if (ACCESS_ONCE(t23_algo_ae_on))
		complete(&t23_algo_ae_comp);
	if (t23_aelift_expo_dirty) {
		t23_aelift_expo_dirty = false;
		if (t23_aelift_debug)
			printk(KERN_WARNING
			       "t23: ae-oem exposure it=%u again=%u\n",
			       t23_aelift_it, t23_aelift_again);
		t23_aelift_fs_latch((t23_aelift_again << 16) | t23_aelift_it);
	}
	spin_lock_irqsave(&t23_aelift_ev_lock, flags);
	n = t23_aelift_ev_count;
	memcpy(ev, t23_aelift_ev, n * sizeof(ev[0]));
	t23_aelift_ev_count = 0;
	spin_unlock_irqrestore(&t23_aelift_ev_lock, flags);
	if (!n)
		return;
	t23_iq_lock();	/* #2100 */
	for (i = 0; i < n; i++) {
		/* stock tisp_long_ev_update (t23_aelift_ev_event) */
		if (ev[i].id == 6U)
			t23_aelift_ev_event(ev[i].args[0], ev[i].args[1]);
		/* stock tisp_long_tgain_update: arg0 = log2 total gain, Q16 */
		if (ev[i].id == 4U) {
			t23_aelift_tgain = tisp_math_exp2(ev[i].args[0], 16, 16);
			if (t23_aelift_debug)
				printk(KERN_WARNING
				       "t23: ae-oem total gain 0x%x\n",
				       t23_aelift_tgain);
			regtrace_t23_source_apply_total_gain_value(
				t23_aelift_tgain, 0, false, false);
		}
	}
	t23_iq_unlock();
}

/*
 * Core stop / statistics DMA free (any context): no new runs; a run that is
 * already queued sees !ready and returns before touching any state.
 */
static void t23_aelift_halt(void)
{
	t23_aelift_ready = false;
}

/*
 * Process context, before the statistics ring or the module go: no new
 * run, wait for a running one, drop a queued one.
 */
static void t23_aelift_sync(void)
{
	t23_aelift_halt();
	cancel_work_sync(&t23_aelift_work);
	cancel_work_sync(&t23_aelift_fs_work);
	t23_aelift_fs_drop();
}

/* module exit, after t23_aelift_sync */
static void t23_aelift_free(void)
{
	vfree(t23_flk_st);
	t23_aelift_buf = NULL;
	kfree(t23_aelift_saved);
	t23_aelift_saved = NULL;
	t23_aelift_inited = false;
}

/*
 * Stock tisp_g_ev_attr on the lifted copies (tisp_ae_ctrls, sensor_info),
 * same arithmetic through the lifted helpers.  The stock block (0x8c bytes,
 * word 1 and 0x40..0x77 left alone):
 *   w0 it (lines)  w2/w3 EV (64 bit Q10 >> 10)  w4/w5 exposure us
 *   w6 log2 EV Q16  w7 again  w8 ISP dgain (log2 Q5)  w9 tgain dB (u16)
 *   w10 total gain [24.8]  w11 max again  w12 max ISP dgain  w13 sensor
 *   dgain  w14 max sensor dgain  w15 AE manual  u16 0x78/0x7a it min/max
 *   u16 0x88 one line in us
 */
static noinline __used uint32_t t23_aelift_g_ev_attr(uint32_t *w)
{
	const uint32_t *c = (const uint32_t *)(void *)oem_tisp_ae_ctrls;
	uint32_t fps = *(uint32_t *)(void *)(oem_sensor_info + 0x30);
	uint32_t vts = *(uint16_t *)(void *)(oem_sensor_info + 0x4a);
	uint32_t stk[8] = { 0 };
	uint64_t num;

#define T23_AELIFT_LOG2(v, in, out) \
	((uint32_t)LA_tisp_log2_fixed_to_fixed((v), (in), (out), 0, \
					       (uint32_t)(uintptr_t)stk))
	w[0] = c[3];
	w[2] = (c[11] << 22) | (c[10] >> 10);
	w[3] = c[11] >> 10;
	w[6] = T23_AELIFT_LOG2(c[10], 10, 16);
	/* 64 bit: stock 0x66288 (mul) wraps above 4294 lines (openimp #2521) */
	num = (uint64_t)w[0] * 1000000U * (fps & 0xffffU);
	stk[4] = (fps >> 16) * vts;
	if (!stk[4]) {	/* no rate yet: 0 us, stock divides by 0 (openimp #2109) */
		num = 0;
		stk[4] = 1;
	}
	stk[5] = 0;
	w[4] = (uint32_t)LA_fix_point_div_64(0, 0, (uint32_t)num,
					     (uint32_t)(num >> 32),
					     (uint32_t)(uintptr_t)stk);
	w[5] = 0;
	w[7] = T23_AELIFT_LOG2(c[1], 10, 5);
	w[8] = T23_AELIFT_LOG2(c[4], 10, 5);
	w[9] = *(const uint16_t *)(const void *)(oem_tisp_ae_ctrls + 0x32);
	w[10] = (uint32_t)LA_fix_point_mult2_32(10, c[1], c[4], 0,
						(uint32_t)(uintptr_t)stk) >> 2;
	w[11] = T23_AELIFT_LOG2(c[5] + 4U, 10, 5);
	w[12] = T23_AELIFT_LOG2(c[8] + 4U, 10, 5);
	w[13] = T23_AELIFT_LOG2(c[2], 10, 5);
	w[14] = T23_AELIFT_LOG2(c[6], 10, 5);
#undef T23_AELIFT_LOG2
	*(uint16_t *)(void *)((uint8_t *)w + 0x78) = (uint16_t)c[32];
	*(uint16_t *)(void *)((uint8_t *)w + 0x7a) = (uint16_t)c[7];
	/* stock divides unchecked (no trap on MIPS divu) */
	*(uint16_t *)(void *)((uint8_t *)w + 0x88) = (uint16_t)
		(((fps >> 16) && vts) ?
		 (fps & 0xffffU) * 1000000U / (fps >> 16) / vts : 0U);
	w[15] = c[15];
	return 0;
}

/*
 * Read-back for GetExpr / GetEVAttr / GetTotalGain / MAX_AGAIN / MAX_DGAIN
 * and /proc/jz/isp/isp-m0 while the lifted AE runs: its live state, as the
 * stock getters report it (apical_isp_expr_g_ctrl, apical_isp_ev_g_attr,
 * the 0x8000027 total gain, apical_isp_max_*_g_ctrl, isp_info_show all take
 * tisp_g_ev_attr).  The exposure word this driver sends to the sensor is no
 * rung of the HLIL ladder, so the substitute's read-back would report unity
 * gain.  false: the lifted AE is not in charge (or never initialised); the
 * caller keeps its own read-back.
 */
static bool t23_aelift_ev_info(struct regtrace_t23_ev_info *info)
{
	uint32_t w[36];

	if (!regtrace_t23_source_ae_oem || !t23_aelift_inited)
		return false;
	memset(w, 0, sizeof(w));
	mutex_lock(&t23_aelift_mutex);
	t23_aelift_g_ev_attr(w);
	mutex_unlock(&t23_aelift_mutex);
	info->valid = w[0] != 0;
	info->manual = w[15] ? 1U : 0U;
	info->it = w[0];
	info->ev = w[2];
	info->expr_us = w[4];
	info->ev_log2 = w[6];
	info->again = w[7];
	info->isp_dgain = w[8];
	info->tgain_log2 = w[9];
	info->total_gain = w[10];
	info->max_again = w[11];
	info->max_isp_dgain = w[12];
	info->sensor_dgain = w[13];
	info->max_sensor_dgain = w[14];
	info->it_min = *(uint16_t *)(void *)((uint8_t *)w + 0x78);
	info->it_max = *(uint16_t *)(void *)((uint8_t *)w + 0x7a);
	info->line_us = *(uint16_t *)(void *)((uint8_t *)w + 0x88);
	return true;
}

/*
 * MAX_AGAIN / MAX_DGAIN read-back while the lifted AE runs: stock
 * apical_isp_max_again_g_ctrl / _max_dgain_g_ctrl return tisp_g_ev_attr
 * word 11 / 12 (the live limit from tisp_ae_ctrls, log2 Q5).
 */
static bool t23_aelift_g_max(unsigned int word, uint32_t *value)
{
	uint32_t w[36];

	if (!regtrace_t23_source_ae_oem || !t23_aelift_inited)
		return false;
	memset(w, 0, sizeof(w));
	mutex_lock(&t23_aelift_mutex);
	t23_aelift_g_ev_attr(w);
	mutex_unlock(&t23_aelift_mutex);
	*value = w[word];
	return true;
}

/*
 * AE_IT_MAX read-back while the lifted AE runs (openimp #1008): stock
 * tisp_g_ae_it_max (1.3.0 .text 0x66ffc) returns tisp_ae_ctrls word 7.
 */
static bool t23_aelift_g_it_max(uint32_t *value)
{
	if (!regtrace_t23_source_ae_oem || !t23_aelift_inited)
		return false;
	mutex_lock(&t23_aelift_mutex);
	*value = ((const uint32_t *)(const void *)oem_tisp_ae_ctrls)[7];
	mutex_unlock(&t23_aelift_mutex);
	return true;
}

/*
 * Emulator entry points (audit/aelift_emu.py drives these against the
 * stock functions of the same name); unused in the kernel.
 */
static noinline __used uint32_t t23_aelift_emu_init(uint32_t w, uint32_t h,
						     uint32_t fps)
{
	return (uint32_t)T23_AELIFT_CALL(LA_tiziano_ae_init, w, h, fps, 0);
}

static noinline __used uint32_t t23_aelift_emu_static(void)
{
	return (uint32_t)T23_AELIFT_CALL(LA_ae0_interrupt_static, 0, 0, 0, 0);
}

static noinline __used uint32_t t23_aelift_emu_hist(void)
{
	return (uint32_t)T23_AELIFT_CALL(LA_ae0_interrupt_hist, 0, 0, 0, 0);
}

static noinline __used uint32_t t23_aelift_emu_process(void)
{
	return (uint32_t)T23_AELIFT_CALL(LA_tisp_ae0_process, 0, 0, 0, 0);
}

static noinline __used uint32_t t23_aelift_emu_g_ev_attr(uint32_t ctx, uint32_t value)
{
	(void)ctx;
	return t23_aelift_g_ev_attr((uint32_t *)(uintptr_t)value);
}

/*
 * The OEM tiziano_ae_dn_params_refresh() takes no arguments, but the
 * emulator sets a0 (1 for its night scene); thread that register value
 * through so the lifted body sees the same input as the stock call.
 */
static noinline __used uint32_t t23_aelift_emu_dn(uint32_t arg)
{
	return (uint32_t)T23_AELIFT_CALL(LA_tiziano_ae_dn_params_refresh,
					 arg, 0, 0, 0);
}
