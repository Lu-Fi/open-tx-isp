/* ISP core of the SDK of the T10 / T20: what more than one tx_isp_t20_core_<theme>.c uses.  Made by tools/driver_split. */
#ifndef TX_ISP_T20_CORE_INT_H
#define TX_ISP_T20_CORE_INT_H

/* A function that was static in the SDK file: static again when the themes are one compile unit (T20_CORE_FN), see docs/DRIVER_LAYOUT.md */
#ifdef TX_ISP_ONE_UNIT
#define T20_CORE_FN static
#else
#define T20_CORE_FN extern
#endif

#include <linux/module.h>
#include "tx_isp_t20_osdep.h"
#include "../include/tx_isp/tx_isp_load_stats.h"
#include <linux/delay.h>
#include <linux/sched.h>
#include <media/v4l2-common.h>
#include <linux/v4l2-mediabus.h>
#include <asm/mipsregs.h>
#include <linux/mm.h>
#include <linux/clk.h>
#include "tx-isp-core.h"
#include "sdk/source/tx-isp-t2x-fifo.h"
#include "../tx-isp-video-in.h"
#include <apical-isp/apical_math.h>
#include "system_i2c.h"
#include <apical-isp/apical_isp_io.h>
#include <apical-isp/system_io.h>
#include <apical-isp/apical_configuration.h>
#include <apical-isp/system_interrupts.h>
#include <apical-isp/apical_isp_config.h>
#include "system_semaphore.h"
#include "apical_command_api.h"
#include <apical-isp/apical_isp_core_nomem_settings.h>
#include "sensor_drv.h"
#include <apical-isp/apical_firmware_config.h>
#include "tx-isp-core-tuning.h"
#if ISP_HAS_CONNECTION_DEBUG
#include "apical_cmd_interface.h"
#endif
#define ISP_CHAN_DMA_STAT (1<<16)
/*
 * Beyond vendor: front crop / ePTZ on the DS channels (FRONT_CROP
 * 0x80000e3, see ../common/tx_isp_csc.h).  The DS pipes crop
 * before their scaler (firmware _update_ds: crop 0x604..0x610, scaler
 * input = crop size), so the window becomes the DS crop and the scaler
 * keeps the configured output.  Only DS channels with the scaler on, no
 * channel crop of their own and an output that fits into the window are
 * zoomed; the FR channel has no scaler behind its crop and always shows
 * the full frame.  The commands are the ones isp_core_frame_channel_set_crop
 * issues; the firmware applies them through crop_resolution_changed().
 */
#include "../common/tx_isp_csc.h"
/* cmd */
#define ISP_CMD_BUF_SIZE 100
#include <linux/videodev2.h>
#include <linux/vmalloc.h>
#include "../tx-isp-debug.h"
#include <tx_isp/tx_isp_t2x_awb_zone.h>
struct isp_table_info {
	unsigned int id;
	unsigned int rows;
	unsigned int cols;
	unsigned int width;
	unsigned int tsource;
	void *ptr;
};

/* tx_isp_t20_core_ae.c */
T20_CORE_FN int apical_isp_ae_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_g_totalgain(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_flicker_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_ae_strategy_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_ae_strategy_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_fps_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_fps_g_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_ae_weight_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_ae_weight_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_ae_hist_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_ae_hist_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_ae_comp_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_ae_comp_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_expr_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_expr_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_ae_g_roi(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_ae_s_roi(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_max_again_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_max_again_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_max_dgain_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_max_dgain_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_ev_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN unsigned short t20_core_fallback_one_line_expr_in_us(struct tx_isp_core_device *core);

/* tx_isp_t20_core_af.c */
T20_CORE_FN int apical_isp_af_g_status(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_af_hist_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_af_hist_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);

/* tx_isp_t20_core_awb.c */
T20_CORE_FN int apical_isp_awb_cwf_g_shift(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_awb_cwf_s_shift(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_awb_hist_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_awb_hist_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_awb_weight_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_awb_weight_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_wb_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_wb_statis_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_rgb_coefft_wb_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_rgb_coefft_wb_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_wb_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int t2x_awb_zone_g_ctrl(struct v4l2_control *ctrl);

/* tx_isp_t20_core_chan.c */
T20_CORE_FN int isp_enable_dma_transfer(struct tx_isp_frame_channel *chan, int onoff);
T20_CORE_FN int isp_configure_base_addr(struct tx_isp_core_device *core);
T20_CORE_FN int isp_modify_dma_direction(struct tx_isp_frame_channel *chan);
extern spinlock_t t20_isp_top_lock;
extern struct frame_channel_format isp_output_fmt[APICAL_ISP_FMT_MAX_INDEX];
T20_CORE_FN int isp_core_frame_channel_enum_fmt (struct tx_isp_core_device *core, int value);
T20_CORE_FN int isp_core_frame_channel_try_fmt (struct tx_isp_core_device *core, int value);
T20_CORE_FN int isp_core_frame_channel_set_fmt(struct tx_isp_core_device *core, int value);
T20_CORE_FN int isp_core_frame_channel_crop_capture(struct tx_isp_core_device *core, int value);
T20_CORE_FN int isp_core_frame_channel_set_crop(struct tx_isp_core_device *core, int value);
T20_CORE_FN int isp_core_frame_channel_scaler_capture(struct tx_isp_core_device *core, int value);
T20_CORE_FN int isp_core_frame_channel_set_scaler(struct tx_isp_core_device *core, int value);
T20_CORE_FN void t2x_fcrop_chan_changed(struct tx_isp_core_device *core, int index);
extern void t2x_fcrop_release(struct tx_isp_core_device *core);
T20_CORE_FN int isp_core_frame_channel_streamon(struct tx_isp_core_device *core, int value);
T20_CORE_FN int isp_core_frame_channel_streamoff(struct tx_isp_core_device *core, int value);
T20_CORE_FN int isp_core_frame_channel_queue_buffer(struct tx_isp_core_device *core, int value);
T20_CORE_FN int isp_core_frame_channel_free_buffer(struct tx_isp_core_device *core, int value);
T20_CORE_FN void isp_core_config_frame_channel_attr(struct tx_isp_core_device *core);
T20_CORE_FN int isp_core_frame_channel_init(struct tx_isp_core_device *core);
T20_CORE_FN int isp_core_frame_channel_deinit(struct tx_isp_core_device *core);
T20_CORE_FN int t2x_csc_fcrop_ctrl(struct tx_isp_core_device *core,
			      struct v4l2_control *ctrl, int set, int *ret);

/* tx_isp_t20_core_color.c */
T20_CORE_FN int apical_isp_scene_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_colorfx_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN void t2x_csc_reapply(struct tx_isp_core_device *core);
T20_CORE_FN int t2x_csc_s_ctrl(struct tx_isp_core_device *core,
			  struct v4l2_control *ctrl);
T20_CORE_FN int t2x_csc_g_ctrl(struct tx_isp_core_device *core,
			  struct v4l2_control *ctrl);
T20_CORE_FN int apical_isp_sat_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);

/* tx_isp_t20_core_debug.c */
T20_CORE_FN int dump_isp_info_open(struct inode *inode, struct file *file);
T20_CORE_FN int isp_m0_open(struct inode *inode, struct file *file);
T20_CORE_FN int isp_frames_open(struct inode *inode, struct file *file);
T20_CORE_FN int dump_isp_gamma_open(struct inode *inode, struct file *file);
T20_CORE_FN ssize_t isp_gamma_put(struct file *file, const char __user *buffer, size_t count, loff_t *f_pos);
T20_CORE_FN ssize_t isp_de_hilight_strength_set(struct file *file, const char __user *buffer, size_t count, loff_t *f_pos);
T20_CORE_FN int dump_isp_de_hilight_open(struct inode *inode, struct file *file);
T20_CORE_FN ssize_t isp_cmd_set(struct file *file, const char __user *buffer, size_t count, loff_t *f_pos);
T20_CORE_FN int isp_cmd_open(struct inode *inode, struct file *file);

/* tx_isp_t20_core_iqbin.c */
extern system_tab stab;
T20_CORE_FN int apical_isp_day_or_night_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
extern int apical_isp_day_or_night_switch(struct tx_isp_core_device *core);
T20_CORE_FN int apical_isp_day_or_night_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_stab_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_stab_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN LookupTable **apical_isp_table_current(struct tx_isp_core_device *core);
T20_CORE_FN int apical_isp_table_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_table_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);

/* tx_isp_t20_core_irq.c */
extern struct v4l2_subdev *use_to_intc_sd;
extern void system_program_interrupt_event(uint8_t event, uint8_t id);
T20_CORE_FN int isp_core_interrupt_service_routine(struct v4l2_subdev *sd, u32 status, bool *handled);
T20_CORE_FN void isp_core_send_sensor_regs(struct tx_isp_core_device *core);
T20_CORE_FN int isp_fw_process(void *data);
extern uint64_t frame_done_cnt;
T20_CORE_FN int apical_isp_wait_frame_done(struct tx_isp_core_device *core, struct v4l2_control *control);

/* tx_isp_t20_core_module.c */
T20_CORE_FN void isp_core_config_top_ctl_register(unsigned int name, unsigned int value);

/* tx_isp_t20_core_noise.c */
T20_CORE_FN int apical_isp_sinter_dns_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_sinter_dns_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_temper_dns_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_temper_dns_s_strength(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_temper_dns_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_temper_dns_g_strength(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_temper_dns_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN void apical_isp_nr_reapply(LookupTable **table, gfp_t gfp);
T20_CORE_FN int apical_isp_noise_profile_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_sharp_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_sharp_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_demosaic_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN void apical_isp_nr_capture(struct tx_isp_core_device *core,
				  const struct isp_table_info *tinfo,
				  const void *data);

/* tx_isp_t20_core_raw.c */
T20_CORE_FN int apical_isp_blacklevel_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_lens_shad_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_lens_shad_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_ge_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_dynamic_dp_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_dynamic_dp_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_static_dp_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_static_dp_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_fc_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);

/* tx_isp_t20_core_tone.c */
T20_CORE_FN void tuning_ispmem_shortfall(const char *what, unsigned int w, unsigned int h,
				    unsigned long need, unsigned long have, unsigned long total);
T20_CORE_FN int apical_isp_drc_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_drc_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_drc_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_wdr_lut_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_wdr_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_wdr_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_antifog_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN unsigned int t20_tune_around(unsigned int value, unsigned int mid);
T20_CORE_FN int apical_isp_bright_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_contrast_s_control(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_gamma_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_gamma_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_hi_light_depress_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN int apical_isp_hi_light_depress_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control);
T20_CORE_FN void t2x_defog_apply(uint32_t v);

/* tx_isp_t20_core_tunctl.c */
extern int isp_core_ops_s_ctrl(struct v4l2_subdev *sd, struct v4l2_control *ctrl);
extern struct video_device *tx_isp_image_tuning_device_register(struct v4l2_subdev *parent);
extern void tx_isp_image_tuning_device_release(struct video_device *vfd);
extern int isp_core_ops_g_ctrl(struct v4l2_subdev *sd, struct v4l2_control *ctrl);

/* SDK sources (sdk/), other units */
extern int t20_fw_context_ready(void);
extern unsigned long ispmem_base;
extern unsigned long ispmem_size;
extern system_tab stab;

static void inline isp_set_interrupt_ops(struct v4l2_subdev *sd)
{
	use_to_intc_sd = sd;
}

static inline void isp_clear_irq_source(void)
{
	int event = 0;
	for (event = 0; event < APICAL_IRQ_COUNT; event++) {
		system_program_interrupt_event(event, 0);
	}
}

static inline int isp_enable_channel(struct tx_isp_frame_channel *chan)
{
	unsigned int hw_dma = 0;
	/*unsigned char current_bank = 0;*/
	unsigned char next_bank = 0;
	if (!chan->usingbanks)
		return 0;
	hw_dma = APICAL_READ_32(0xb24 + 0x100 * (chan->video.index));
	next_bank = (((hw_dma >> 8) & 0x7) + 1) % chan->usingbanks;
	/*current_bank = (hw_dma >> 8) & 0x7;*/
	if (chan->bank_flag[next_bank] ^ chan->dma_state) {
		chan->dma_state = chan->bank_flag[next_bank];
		if (!chan->dma_state)
			chan->dma_cancels++;
		isp_enable_dma_transfer(chan, chan->dma_state);
	}
	return 0;
}

#endif
