/* Offset views of the T21 objects the lifted code reaches through raw offsets (bit-exact, offsets asserted). */
#ifndef TX_ISP_T21_VIEWS_H
#define TX_ISP_T21_VIEWS_H
typedef int32_t (*t21_gain_alloc_fn)(int32_t gain, int32_t shift, int32_t *out);

/* sensor driver object held by the ISP core (core + 0x120) */
struct t21_core_sensor_view {
	uint8_t pad_it[106];
	uint16_t min_integration_time;		/* 0x6a */
	uint16_t max_integration_time;		/* 0x6c */
	uint8_t pad_alloc[0x84 - 110];
	t21_gain_alloc_fn alloc_analog_gain;	/* 0x84 */
	t21_gain_alloc_fn alloc_digital_gain;	/* 0x88 */
};

struct t21_core_view {
	uint8_t pad_sensor[0x120];
	struct t21_core_sensor_view *sensor;	/* 0x120 */
};

/* object with the irq spinlock and the enable/disable hooks (tx_isp_enable_irq/tx_isp_disable_irq) */
struct t21_irq_hook_view {
	uint8_t pad_lock[0x80];
	uint32_t lock_word;			/* 0x80: spinlock_t is addressed here, hooks overlap it */
	void (*enable)(spinlock_t *, unsigned long);	/* 0x84 */
	void (*disable)(spinlock_t *, unsigned long);	/* 0x88 */
};

/* irq line record filled by tx_isp_request_irq */
struct t21_irq_line_view {
	int32_t irq;
	int32_t enable;
	int32_t disable;
};
_Static_assert(offsetof(struct t21_irq_hook_view, enable) == 0x84, "t21_irq_hook_view");
_Static_assert(offsetof(struct t21_core_sensor_view, alloc_analog_gain) == 0x84, "t21_core_sensor_view");

/* every T21 subdev: clock array and the owner object (subdev + 0xd4) */
struct t21_subdev_host_view {
	uint8_t pad_clk[0xbc];
	uint32_t *clks;				/* 0xbc */
	uint32_t nr_clks;			/* 0xc0 */
	uint8_t pad_host[0xd4 - 0xc4];
	void *host;				/* 0xd4 */
};

/* ISP core private object (subdev host of the core) */
struct t21_core_priv_view {
	uint8_t pad_a[0xe8];
	uint32_t state;				/* 0xe8 */
	uint8_t pad_b[0x14c - 0xec];
	void *buf;				/* 0x14c */
	uint8_t pad_c[0x154 - 0x150];
	uint32_t buf_flag;			/* 0x154 */
	uint8_t pad_d[0x19c - 0x158];
	void *tuning;				/* 0x19c */
};

/* frame-source private object */
struct t21_fs_priv_view {
	uint8_t pad_a[0xdc];
	uint8_t *channels;			/* 0xdc */
	uint32_t nr_channels;			/* 0xe0 */
};

/* VIC private object, frame-rate/debug counters */
struct t21_vic_frd_view {
	uint8_t pad_a[0x15c];
	uint32_t cnt0;				/* 0x15c */
	uint32_t cnt1;				/* 0x160 */
};
_Static_assert(offsetof(struct t21_core_priv_view, tuning) == 0x19c, "t21_core_priv_view");

/* ISP core subdev: register window base (system_reg_read/write) */
struct t21_regbase_view {
	uint8_t pad_a[0xb8];
	uintptr_t base;				/* 0xb8 */
};

/* VIC private object (0x164 bytes, allocated by tx_isp_vic_probe) */
struct t21_vic_priv_view {
	uint8_t pad_a[0x34];
	const void *debug_ops;			/* 0x34 */
	uint8_t pad_b[0x80 - 0x38];
	uint8_t irq_block[0xd4 - 0x80];		/* 0x80: irq state, see t21_vic_irq_view */
	void *self;				/* 0xd4 */
	uint8_t pad_c[0x124 - 0xd8];
	int32_t state;				/* 0x124 */
	uint8_t pad_d[0x12c - 0x128];
	uint8_t mlock[0x144 - 0x12c];		/* 0x12c: struct mutex */
	uint8_t completion[0x150 - 0x144];	/* 0x144: struct completion */
	uint8_t snap_mlock[0x164 - 0x150];	/* 0x150: struct mutex */
};
_Static_assert(sizeof(struct t21_vic_priv_view) == 0x164, "t21_vic_priv_view");
/* tparams block read by tiziano_clm_params_refresh (tparams + 0x11be4) */
struct t21_tp_clm_view {
	uint8_t tiziano_clm_h_lut[0x1068];	/* 0x0 */
	uint8_t tiziano_clm_s_lut[0x1068];	/* 0x1068 */
	uint8_t tiziano_clm_lut_shift[0x4];	/* 0x20d0 */
};
_Static_assert(offsetof(struct t21_tp_clm_view, tiziano_clm_h_lut) == 0x0, "t21_tp_clm_view");
_Static_assert(offsetof(struct t21_tp_clm_view, tiziano_clm_s_lut) == 0x1068, "t21_tp_clm_view");
_Static_assert(offsetof(struct t21_tp_clm_view, tiziano_clm_lut_shift) == 0x20d0, "t21_tp_clm_view");
/* typed view of the tparams object at a byte offset (tparams is defined in tx_isp_t21_recovered.c) */
#define T21_TP_AT(type, off) ((const type *)((const u8 *)tparams + (off)))
#endif
