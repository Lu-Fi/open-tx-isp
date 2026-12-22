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
	int32_t state;				/* 0xe4: 1 = slaked */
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
/* tparams block read by tiziano_sharpen_params_refresh (tparams + 0xfbf4) */
struct t21_tp_sharpen_view {
	uint8_t sharpen_uu_np_array[0x40];	/* 0x0 */
	uint8_t sharpen_v1_sigma_np_array[0x40];	/* 0x40 */
	uint8_t sharpen_w_wei_np_array[0x40];	/* 0x80 */
	uint8_t sharpen_b_wei_np_array[0x40];	/* 0xc0 */
	uint8_t sharpen_uu_thres_array[0x24];	/* 0x100 */
	uint8_t sharpen_uu_stren_array[0x24];	/* 0x124 */
	uint8_t sharpen_uu_par_array[0xc];	/* 0x148 */
	uint8_t sharpen_pixel_thres_array[0x24];	/* 0x154 */
	uint8_t sharpen_w_stren_array[0x24];	/* 0x178 */
	uint8_t sharpen_b_stren_array[0x24];	/* 0x19c */
	uint8_t sharpen_brig_thres_array[0x24];	/* 0x1c0 */
	uint8_t sharpen_dark_thres_array[0x24];	/* 0x1e4 */
	uint8_t sharpen_con_par_array[0x20];	/* 0x208 */
};
_Static_assert(offsetof(struct t21_tp_sharpen_view, sharpen_uu_np_array) == 0x0, "t21_tp_sharpen_view");
_Static_assert(offsetof(struct t21_tp_sharpen_view, sharpen_v1_sigma_np_array) == 0x40, "t21_tp_sharpen_view");
_Static_assert(offsetof(struct t21_tp_sharpen_view, sharpen_w_wei_np_array) == 0x80, "t21_tp_sharpen_view");
_Static_assert(offsetof(struct t21_tp_sharpen_view, sharpen_b_wei_np_array) == 0xc0, "t21_tp_sharpen_view");
_Static_assert(offsetof(struct t21_tp_sharpen_view, sharpen_uu_thres_array) == 0x100, "t21_tp_sharpen_view");
_Static_assert(offsetof(struct t21_tp_sharpen_view, sharpen_uu_stren_array) == 0x124, "t21_tp_sharpen_view");
_Static_assert(offsetof(struct t21_tp_sharpen_view, sharpen_uu_par_array) == 0x148, "t21_tp_sharpen_view");
_Static_assert(offsetof(struct t21_tp_sharpen_view, sharpen_pixel_thres_array) == 0x154, "t21_tp_sharpen_view");
_Static_assert(offsetof(struct t21_tp_sharpen_view, sharpen_w_stren_array) == 0x178, "t21_tp_sharpen_view");
_Static_assert(offsetof(struct t21_tp_sharpen_view, sharpen_b_stren_array) == 0x19c, "t21_tp_sharpen_view");
_Static_assert(offsetof(struct t21_tp_sharpen_view, sharpen_brig_thres_array) == 0x1c0, "t21_tp_sharpen_view");
_Static_assert(offsetof(struct t21_tp_sharpen_view, sharpen_dark_thres_array) == 0x1e4, "t21_tp_sharpen_view");
_Static_assert(offsetof(struct t21_tp_sharpen_view, sharpen_con_par_array) == 0x208, "t21_tp_sharpen_view");
/* tparams block read by tiziano_dmsc_params_refresh (tparams + 0xf4d8) */
struct t21_tp_dmsc_view {
	uint8_t dmsc_uu_np_array[0x40];	/* 0x0 */
	uint8_t dmsc_sp_d_sigma_3_np_array[0x40];	/* 0x40 */
	uint8_t dmsc_sp_d_w_wei_np_array[0x40];	/* 0x80 */
	uint8_t dmsc_sp_d_b_wei_np_array[0x40];	/* 0xc0 */
	uint8_t dmsc_sp_ud_w_wei_np_array[0x40];	/* 0x100 */
	uint8_t dmsc_sp_ud_b_wei_np_array[0x40];	/* 0x140 */
	uint8_t dmsc_out_opt[0x4];	/* 0x180 */
	uint8_t dmsc_hv_thres_1_array[0x24];	/* 0x184 */
	uint8_t dmsc_hv_stren_array[0x24];	/* 0x1a8 */
	uint8_t dmsc_aa_thres_1_array[0x24];	/* 0x1cc */
	uint8_t dmsc_aa_stren_array[0x24];	/* 0x1f0 */
	uint8_t dmsc_hvaa_thres_1_array[0x24];	/* 0x214 */
	uint8_t dmsc_hvaa_stren_array[0x24];	/* 0x238 */
	uint8_t dmsc_dir_par_array[0x24];	/* 0x25c */
	uint8_t dmsc_uu_thres_array[0x24];	/* 0x280 */
	uint8_t dmsc_uu_stren_array[0x24];	/* 0x2a4 */
	uint8_t dmsc_uu_par_array[0xc];	/* 0x2c8 */
	uint8_t dmsc_alias_stren_array[0x24];	/* 0x2d4 */
	uint8_t dmsc_alias_thres_1_array[0x24];	/* 0x2f8 */
	uint8_t dmsc_alias_thres_2_array[0x24];	/* 0x31c */
	uint8_t dmsc_alias_dir_thres_array[0x24];	/* 0x340 */
	uint8_t dmsc_alias_par_array[0x10];	/* 0x364 */
	uint8_t dmsc_nor_alias_thres_array[0x24];	/* 0x374 */
	uint8_t dmsc_nor_par_array[0x10];	/* 0x398 */
	uint8_t dmsc_sp_d_w_stren_array[0x24];	/* 0x3a8 */
	uint8_t dmsc_sp_d_b_stren_array[0x24];	/* 0x3cc */
	uint8_t dmsc_sp_d_brig_thres_array[0x24];	/* 0x3f0 */
	uint8_t dmsc_sp_d_dark_thres_array[0x24];	/* 0x414 */
	uint8_t dmsc_sp_d_par_array[0x20];	/* 0x438 */
	uint8_t dmsc_sp_ud_w_stren_array[0x24];	/* 0x458 */
	uint8_t dmsc_sp_ud_b_stren_array[0x24];	/* 0x47c */
	uint8_t dmsc_sp_ud_brig_thres_array[0x24];	/* 0x4a0 */
	uint8_t dmsc_sp_ud_dark_thres_array[0x24];	/* 0x4c4 */
	uint8_t dmsc_sp_ud_par_array[0x20];	/* 0x4e8 */
	uint8_t dmsc_sp_alias_thres_array[0x24];	/* 0x508 */
	uint8_t dmsc_sp_alias_par_array[0x8];	/* 0x52c */
	uint8_t dmsc_rgb_dir_thres_array[0x24];	/* 0x534 */
	uint8_t dmsc_rgb_alias_stren_array[0x24];	/* 0x558 */
	uint8_t dmsc_rgb_alias_par_array[0x8];	/* 0x57c */
	uint8_t dmsc_fc_alias_stren_array[0x24];	/* 0x584 */
	uint8_t dmsc_fc_t1_thres_array[0x24];	/* 0x5a8 */
	uint8_t dmsc_fc_t1_stren_array[0x24];	/* 0x5cc */
	uint8_t dmsc_fc_t2_stren_array[0x24];	/* 0x5f0 */
	uint8_t dmsc_fc_t3_stren_array[0x24];	/* 0x614 */
	uint8_t dmsc_fc_par_array[0x24];	/* 0x638 */
};
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_uu_np_array) == 0x0, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_d_sigma_3_np_array) == 0x40, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_d_w_wei_np_array) == 0x80, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_d_b_wei_np_array) == 0xc0, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_ud_w_wei_np_array) == 0x100, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_ud_b_wei_np_array) == 0x140, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_out_opt) == 0x180, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_hv_thres_1_array) == 0x184, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_hv_stren_array) == 0x1a8, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_aa_thres_1_array) == 0x1cc, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_aa_stren_array) == 0x1f0, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_hvaa_thres_1_array) == 0x214, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_hvaa_stren_array) == 0x238, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_dir_par_array) == 0x25c, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_uu_thres_array) == 0x280, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_uu_stren_array) == 0x2a4, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_uu_par_array) == 0x2c8, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_alias_stren_array) == 0x2d4, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_alias_thres_1_array) == 0x2f8, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_alias_thres_2_array) == 0x31c, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_alias_dir_thres_array) == 0x340, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_alias_par_array) == 0x364, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_nor_alias_thres_array) == 0x374, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_nor_par_array) == 0x398, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_d_w_stren_array) == 0x3a8, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_d_b_stren_array) == 0x3cc, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_d_brig_thres_array) == 0x3f0, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_d_dark_thres_array) == 0x414, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_d_par_array) == 0x438, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_ud_w_stren_array) == 0x458, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_ud_b_stren_array) == 0x47c, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_ud_brig_thres_array) == 0x4a0, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_ud_dark_thres_array) == 0x4c4, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_ud_par_array) == 0x4e8, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_alias_thres_array) == 0x508, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_sp_alias_par_array) == 0x52c, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_rgb_dir_thres_array) == 0x534, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_rgb_alias_stren_array) == 0x558, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_rgb_alias_par_array) == 0x57c, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_fc_alias_stren_array) == 0x584, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_fc_t1_thres_array) == 0x5a8, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_fc_t1_stren_array) == 0x5cc, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_fc_t2_stren_array) == 0x5f0, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_fc_t3_stren_array) == 0x614, "t21_tp_dmsc_view");
_Static_assert(offsetof(struct t21_tp_dmsc_view, dmsc_fc_par_array) == 0x638, "t21_tp_dmsc_view");
/* tparams block read by tiziano_defog_params_refresh (tparams + 0x13cb8) */
struct t21_tp_defog_view {
	uint8_t param_defog_weightlut20[0x80];	/* 0x0 */
	uint8_t param_defog_weightlut02[0x80];	/* 0x80 */
	uint8_t param_defog_weightlut12[0x80];	/* 0x100 */
	uint8_t param_defog_weightlut22[0x80];	/* 0x180 */
	uint8_t param_defog_weightlut21[0x80];	/* 0x200 */
	uint8_t param_defog_ct_par_array[0x10];	/* 0x280 */
	uint8_t param_defog_dark_ct_array[0x38];	/* 0x290 */
	uint8_t param_defog_over_expo_w_array[0x2c];	/* 0x2c8 */
	uint8_t param_defog_dark_spe_w_array[0x2c];	/* 0x2f4 */
	uint8_t param_defog_col_ct_array[0x38];	/* 0x320 */
	uint8_t param_defog_cent3_w_dis_array[0x60];	/* 0x358 */
	uint8_t param_defog_cent5_w_dis_array[0x7c];	/* 0x3b8 */
	uint8_t param_defog_blk_trans_array[0x28];	/* 0x434 */
	uint8_t param_defog_detail_ct_array[0x28];	/* 0x45c */
	uint8_t param_defog_col_var_array[0x28];	/* 0x484 */
	uint8_t param_defog_soft_ct_par_array[0x18];	/* 0x4ac */
	uint8_t defog_ev_list[0x24];	/* 0x4c4 */
	uint8_t defog_trsy0_list[0x24];	/* 0x4e8 */
	uint8_t defog_trsy1_list[0x24];	/* 0x50c */
	uint8_t defog_trsy2_list[0x24];	/* 0x530 */
	uint8_t defog_trsy3_list[0x24];	/* 0x554 */
	uint8_t defog_trsy4_list[0x24];	/* 0x578 */
	uint8_t defog_rgbra_list[0x24];	/* 0x59c */
};
_Static_assert(offsetof(struct t21_tp_defog_view, param_defog_weightlut20) == 0x0, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, param_defog_weightlut02) == 0x80, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, param_defog_weightlut12) == 0x100, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, param_defog_weightlut22) == 0x180, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, param_defog_weightlut21) == 0x200, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, param_defog_ct_par_array) == 0x280, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, param_defog_dark_ct_array) == 0x290, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, param_defog_over_expo_w_array) == 0x2c8, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, param_defog_dark_spe_w_array) == 0x2f4, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, param_defog_col_ct_array) == 0x320, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, param_defog_cent3_w_dis_array) == 0x358, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, param_defog_cent5_w_dis_array) == 0x3b8, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, param_defog_blk_trans_array) == 0x434, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, param_defog_detail_ct_array) == 0x45c, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, param_defog_col_var_array) == 0x484, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, param_defog_soft_ct_par_array) == 0x4ac, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, defog_ev_list) == 0x4c4, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, defog_trsy0_list) == 0x4e8, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, defog_trsy1_list) == 0x50c, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, defog_trsy2_list) == 0x530, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, defog_trsy3_list) == 0x554, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, defog_trsy4_list) == 0x578, "t21_tp_defog_view");
_Static_assert(offsetof(struct t21_tp_defog_view, defog_rgbra_list) == 0x59c, "t21_tp_defog_view");
/* tparams-style object: the pointer stored at byte offset slot points at byte offset target of the same object */
#define T21_TP_FIXUP(obj, slot, target) \
	(*(const void **)((char *)(obj) + (slot)) = (const void *)((char *)(obj) + (target)))
/* VIC (isp-w02) and ISP core (isp-m0) register offsets used by the irq quiesce path */
#define T21_VIC_REG_CMD		0x0	/* 2 = reset, 1 = start */
#define T21_VIC_REG_INT_MASK	0x104
#define T21_VIC_REG_INT_ACK	0x108
#define T21_CORE_REG_INT_EN	0x80
#define T21_CORE_REG_INT_ACK	0x88
/* 0.5 in 10-bit fixed point (rounding term of the adr piecewise interpolation) */
#define T21_FP10_HALF		(1u << 9)
/* gain key bump that forces a module refresh past its cached gain_old (0x100 = 1.0 gain step) */
#define T21_GAIN_KEY_BUMP	(2u << 8)
/* byte address inside the active tparams object (tparams is defined in tx_isp_t21_recovered.c) */
#define T21_TP_BYTES(off) ((char *)tparams + (off))
/* one registered sensor on the VIN sensor list (list node at +0xe4, see struct t21_vin_view.sensors) */
struct t21_vin_sensor_entry_view {
	uint8_t pad_00[0x08];
	const char *subdev_name;		/* 0x08 */
	uint8_t pad_0c[0x78 - 0x0c];
	void *parent;				/* 0x78 */
	uint8_t pad_7c[0x8c - 0x7c];
	uint8_t chip[0xc4 - 0x8c];		/* 0x8c: chip ident */
	const struct t21_subdev_ops_view *ops;	/* 0xc4 */
	uint8_t pad_c8[0xd4 - 0xc8];
	struct i2c_client *client;		/* 0xd4: i2c sensors */
	void *host_data;			/* 0xd8 */
	int32_t index;				/* 0xdc: position in the list, set by enum_input */
	int32_t id;				/* 0xe0 */
	struct list_head link;			/* 0xe4 */
	char name[32];				/* 0xec */
	int32_t bus_type;			/* 0x10c: 1 = i2c, 2 = spi */
};
/* VIDIOC_ENUMINPUT-style record handed to subdev_sensor_ops_enum_input */
struct t21_enum_input_view {
	int32_t index;				/* 0x0 */
	char name[32];				/* 0x4 */
	int32_t id;				/* 0x24 */
};
_Static_assert(offsetof(struct t21_vin_sensor_entry_view, name) == 0xec, "t21_vin_sensor_entry_view");
_Static_assert(offsetof(struct t21_vin_sensor_entry_view, link) == 0xe4, "t21_vin_sensor_entry_view link");
_Static_assert(offsetof(struct t21_vin_sensor_entry_view, bus_type) == 0x10c && offsetof(struct t21_vin_sensor_entry_view, client) == 0xd4, "t21_vin_sensor_entry_view bus");
_Static_assert(offsetof(struct t21_enum_input_view, id) == 0x24, "t21_enum_input_view");
/* ISP core host object: table of 16 child subdev pointers at +0x38 (walked by notify/ioctl/release loops) */
struct t21_core_children_view {
	uint8_t pad_a[0x38];
	const struct t21_sensor_subdev_view *child[16];	/* 0x38 */
};
_Static_assert(offsetof(struct t21_core_children_view, child) == 0x38, "t21_core_children_view");
/* ISP device (file->private_data) */
struct t21_subdev_view;
struct t21_isp_dev_view {
	u8 pad_submods[0x2c];
	struct t21_subdev_view *submods[16];	/* 0x2c: 16 module slots */
	u8 pad_refcnt[0x108 - 0x6c];
	int32_t refcnt;				/* 0x108: open refcount */
	int32_t active_link;			/* 0x10c: selected link config */
};
/* ISP output channel attribute record (tisp_channel_attr_set / _crop_scaler argument) */
struct t21_chan_attr_view {
	uint32_t pad_0;				/* 0x0 */
	uint32_t out_w;				/* 0x4: scaler output width */
	uint32_t out_h;				/* 0x8: scaler output height */
	uint32_t pad_c;				/* 0xc */
	uint32_t crop_x;			/* 0x10 */
	uint32_t crop_y;			/* 0x14 */
	uint32_t crop_w;			/* 0x18 */
	uint32_t crop_h;			/* 0x1c */
};
_Static_assert(offsetof(struct t21_chan_attr_view, crop_h) == 0x1c, "t21_chan_attr_view");
/* per-channel scaler registers: block (channel + 0x23) << 8, size register at (channel + 0x24) << 8 */
#define T21_CHN_REG_SCALE_RATIO	0x104	/* (horizontal << 16) | vertical, 9-bit fixed point */
#define T21_CHN_REG_CROP_ORIGIN	0x128	/* (crop_x << 16) | crop_y */
#define T21_CHN_REG_CROP_SIZE	0x12c	/* (crop_w << 16) | crop_h */
#define T21_CHN_REG_CROP_W_A	0x180
#define T21_CHN_REG_CROP_W_B	0x198
#endif
