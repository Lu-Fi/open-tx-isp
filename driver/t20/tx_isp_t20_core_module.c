/*
 * Load statistics (TX_ISP_LOAD_STATS=y, see
 * driver/include/tx_isp/tx_isp_load_stats.h), shared by T10 and T20;
 * parameters are t10_* or t20_*.
 * isr_bits[0..15]: APICAL interrupt status (bits 16..31 unused).
 * work_*[0..15]: hard-IRQ handling per interrupt source, [16] ISP IRQ
 * thread, [17] day/night work, [18] QBUF cache invalidate (#1098 P3).
 */
#define TX_LS_STORAGE
#ifdef TX_ISP_T10
#define TX_LS_PREFIX		t10_
#else
#define TX_LS_PREFIX		t20_
#endif
#define TX_LS_ISR_WORDS		1
#define TX_LS_WORKS		19
#include "../include/tx_isp/tx_isp_load_stats.h"

/* ISP core of the SDK of the T10 / T20: start and stop: clock, top control, input port, core subdevice */
#include "tx_isp_t20_core_int.h"

#include "apical_scaler_lut.h"

void tx_isp_t20_sensor_exposure_invalidate(struct tx_isp_core_device *core);
extern uint32_t t20_fw_context_word(unsigned int offset);
static void t20_daynight_work(struct work_struct *work);
extern bool t20_ae_session_stream(int on);	/* openimp #2591 */
extern void tx_isp_t20_simple_awb_thread_reset(void);

#define APICAL_LS_WORK_DAYNIGHT		17
#if defined(CONFIG_SOC_T10)
static int isp_clk = ISP_CLK_960P_MODE;
#elif defined(CONFIG_SOC_T20)
static int isp_clk = ISP_CLK_1080P_MODE;
#endif
module_param(isp_clk, int, S_IRUGO);
MODULE_PARM_DESC(isp_clk, "isp core clock");
TX_LS_TIMED_WORK(t20_daynight_work_timed, t20_daynight_work, APICAL_LS_WORK_DAYNIGHT)

static void t20_daynight_work(struct work_struct *work)
{
	struct tx_isp_core_device *core =
		container_of(work, struct tx_isp_core_device, daynight_work);
	int ret;

	/* The switch is applied from process context, after the frame-done
	 * IRQ that requested it.  By then the core may have been stopped or
	 * be re-initialising the firmware context (apical_init() memsets it),
	 * and the IQ parameters may be gone: re-arm the request instead of
	 * running the calibration update against a half-built context. */
	if (atomic_read(&core->state) < TX_ISP_STATE_START || !core->param ||
	    !core->tun || !t20_fw_context_ready()) {
		printk_ratelimited(KERN_WARNING "%s: ISP not ready, day/night "
			"deferred (state=%d param=%p idx=0x%x fsm=0x%x)\n",
			__func__, atomic_read(&core->state), core->param,
			t20_fw_context_word(0), t20_fw_context_word(0x1500));
		if (atomic_read(&core->state) >= TX_ISP_STATE_START)
			core->isp_daynight_switch = 1;
		return;
	}

	ret = apical_isp_day_or_night_switch(core);
	if (ret)
		printk(KERN_ERR "%s: day/night update failed: %d\n", __func__, ret);
}

/*
 * the ops of isp's clks
 */
static int isp_core_init_clk(struct tx_isp_core_device *core)
{
	struct clk **clks = NULL;
	struct v4l2_device *v4l2_dev = core->sd.v4l2_dev;
	struct tx_isp_subdev_platform_data *pdata = core->pdata;
	struct tx_isp_subdev_clk_info *info = pdata->clks;
	unsigned int num = pdata->clk_num;
	int ret = 0;
	int i;

	core->clk_num = pdata->clk_num;
	if (!core->clk_num) {
		core->clks = NULL;
		return ISP_SUCCESS;
	}

	clks = (struct clk **)kzalloc(sizeof(clks) * num, GFP_KERNEL);
	if (!clks) {
		v4l2_err(v4l2_dev, "%s[%d] Failed to allocate core's clks\n",__func__,__LINE__);
		ret = -ENOMEM;
		goto exit;
	}
	for (i = 0; i < num; i++) {
#ifdef TX_ISP_T20_K7
		/* the DT node's clock-names, as the SDK's 7.x port (sdk/platform.c) */
		clks[i] = tx_isp_clk_get(core->dev, info[i].name);
#else
		clks[i] = clk_get(core->dev, info[i].name);
#endif
		if (IS_ERR(clks[i])) {
			v4l2_err(v4l2_dev, "Failed to get %s clock %ld\n", info[i].name, PTR_ERR(clks[i]));
			ret = PTR_ERR(clks[i]);
			goto failed_to_get_clk;
		}
		if (info[i].rate != DUMMY_CLOCK_RATE) {
#ifdef TX_ISP_T20_K7
			/* the nearest rate the mainline CGU dividers can make */
			ret = tx_isp_clk_set_rate(clks[i], isp_clk);
#else
			ret = clk_set_rate(clks[i], isp_clk);
#endif
			if (ret) {
				v4l2_err(v4l2_dev, "Failed to set %s clock rate(%ld)\n", info[i].name, info[i].rate);
				goto failed_to_get_clk;
			}
		}
	}
	core->clks = clks;
	return ISP_SUCCESS;
failed_to_get_clk:
	while (--i >= 0) {
		clk_put(clks[i]);
	}
	kfree(clks);
exit:
	return ret;
}

static int isp_core_release_clk(struct tx_isp_core_device *core)
{
	struct clk **clks = core->clks;
	int i = 0;

	if (clks == NULL)
		return 0;
	for (i = 0; i < core->clk_num; i++)
		clk_put(clks[i]);

	kfree(clks);
	return 0;
}

static long isp_core_set_clk(struct tx_isp_core_device *core, int state)
{
	struct clk **clks = core->clks;
	int i;

	if (state) {
		for (i = 0; i < core->clk_num; i++)
			clk_enable(clks[i]);
	} else {
		for (i = core->clk_num - 1; i >=0; i--)
			clk_disable(clks[i]);
	}
	return ISP_SUCCESS;
}

static int isp_core_ops_init(struct v4l2_subdev *sd, u32 on)
{
	struct tx_isp_core_device *core = sd_to_tx_isp_core_device(sd);
	struct v4l2_device *v4l2_dev = core->sd.v4l2_dev;
	int ret = ISP_SUCCESS;

	if (on) {
		if (atomic_read(&core->state) == TX_ISP_STATE_STOP) {
			core->param = load_tx_isp_parameters(core->vin.attr);
			apical_init();
#if ISP_HAS_STREAM_CONNECTION
			apical_connection_init();
#endif
			system_program_interrupt_event(APICAL_IRQ_DS1_OUTPUT_END, 50);
#if TX_ISP_EXIST_DS2_CHANNEL
			system_program_interrupt_event(APICAL_IRQ_DS2_OUTPUT_END, 53);
#endif
			tx_isp_t20_simple_awb_thread_reset();	/* #1092 */
			core->process_thread = kthread_run(isp_fw_process, NULL, "apical_isp_fw_process");
			if (IS_ERR_OR_NULL(core->process_thread)) {
				v4l2_err(v4l2_dev, "%s[%d] kthread_run was failed!\n",__func__,__LINE__);
				ret = -ISP_ERROR;
				goto exit;
			}
			atomic_set(&core->state, TX_ISP_STATE_START);
		}
	} else {
		if (atomic_read(&core->state) == TX_ISP_STATE_RUN) {
			v4l2_err(v4l2_dev, "%s[%d] Cann't deinit the device, please streamoff it firstly!\n",__func__,__LINE__);
			ret = -ISP_ERROR;
			goto exit;
		}
		if (atomic_read(&core->state) == TX_ISP_STATE_START) {
			/* no day/night update may outlive the running core */
			core->isp_daynight_switch = 0;
			cancel_work_sync(&core->daynight_work);
			ret = kthread_stop(core->process_thread);
			isp_clear_irq_source();
			atomic_set(&core->state, TX_ISP_STATE_STOP);
		}
	}
exit:
	return ret;
}

static int isp_core_ops_reset(struct v4l2_subdev *sd, u32 enable)
{
	return ISP_SUCCESS;
}

static int isp_core_ops_s_power(struct v4l2_subdev *sd, int on)
{
	return ISP_SUCCESS;
}

T20_CORE_FN void isp_core_config_top_ctl_register(unsigned int name, unsigned int value)
{
	apical_isp_top_ctl_t top;
	unsigned long flags;

	spin_lock_irqsave(&t20_isp_top_lock, flags);
	top.reg.low = APICAL_READ_32(0x40);
	top.reg.high = APICAL_READ_32(0x44);

	switch (name) {
		case TEST_GEN_BIT:
			top.bits.test_gen = value;
			break;
		case MIRROR_BIT:
			top.bits.mirror = value;
			break;
		case SENSOR_OFFSET_BIT:
			top.bits.sensor_offset = value;
			break;
		case DIG_GAIN_BIT:
			top.bits.dig_gain = value;
			break;
		case GAMMA_FE_BIT:
			top.bits.gamma_fe = value;
			break;
		case RAW_FRONT_BIT:
			top.bits.raw_front = value;
			break;
		case DEFECT_PIXEL_BIT:
			top.bits.defect_pixel = value;
			break;
		case FRAME_STITCH_BIT:
			top.bits.frame_stitch = value;
			break;
		case GAMMA_FE_POS_BIT:
			top.bits.gamma_fe_pos = value;
			break;
		case SINTER_BIT:
			top.bits.sinter = value;
			break;
		case TEMPER_BIT:
			top.bits.temper = value;
			break;
		case ORDER_BIT:
			top.bits.order = value;
			break;
		case WB_BIT:
			top.bits.wb = value;
			break;
		case RADIAL_BIT:
			top.bits.radial = value;
			break;
		case MESH_BIT:
			top.bits.mesh = value;
			break;
		case IRIDIX_BIT:
			top.bits.iridix = value;
			break;
		case DEMOSAIC_BIT:
			top.bits.demosaic = value;
			break;
		case MATRIX_BIT:
			top.bits.matrix = value;
			break;
		case FR_CROP_BIT:
			top.bits.fr_crop = value;
			break;
		case FR_GAMMA_BIT:
			top.bits.fr_gamma = value;
			break;
		case FR_SHARPEN_BIT:
			top.bits.fr_sharpen = value;
			break;
		case FR_LOGO_BIT:
			top.bits.fr_logo = value;
			break;
		case FR_CSC_BIT:
			top.bits.fr_csc = value;
			break;
		case DS1_CROP_BIT:
			top.bits.ds1_crop = value;
			break;
		case DS1_SCALER_BIT:
			top.bits.ds1_scaler = value;
			break;
		case DS1_GAMMA_BIT:
			top.bits.ds1_gamma = value;
			break;
		case DS1_SHARPEN_BIT:
			top.bits.ds1_sharpen = value;
			break;
		case DS1_LOGO_BIT:
			top.bits.ds1_logo = value;
			break;
		case DS1_CSC_BIT:
			top.bits.ds1_csc = value;
			break;
		case DS1_DMA_BIT:
			top.bits.ds1_dma = value;
			break;
		case DS2_SCALER_SOURCE_BIT:
			top.bits.ds2_scaler_source = value;
			break;
		case DS2_CROP_BIT:
			top.bits.ds2_crop = value;
			break;
		case DS2_SCALER_BIT:
			top.bits.ds2_scaler = value;
			break;
		case DS2_GAMMA_BIT:
			top.bits.ds2_gamma = value;
			break;
		case DS2_SHARPEN_BIT:
			top.bits.ds2_sharpen = value;
			break;
		case DS2_LOGO_BIT:
			top.bits.ds2_logo = value;
			break;
		case DS2_CSC_BIT:
			top.bits.ds2_csc = value;
			break;
		case RAW_BYPASS_BIT:
			top.bits.raw_bypass = value;
			break;
		case DEBUG_BIT:
			top.bits.debug = value;
			break;
		case PROC_BYPASS_MODE_BIT:
			top.bits.proc_bypass_mode = value;
			break;
		default:
			break;
	}

	APICAL_WRITE_32(0x40, top.reg.low);
	APICAL_WRITE_32(0x44, top.reg.high);
	spin_unlock_irqrestore(&t20_isp_top_lock, flags);
}

static long isp_core_ops_private_ioctl(struct tx_isp_core_device *core, struct isp_private_ioctl *ctl)
{
	long ret = ISP_SUCCESS;
	if ((int)ctl->cmd == TX_ISP_T2X_PRIVATE_IOCTL_FRAME_CHAN_FREE_BUFFER)
		return isp_core_frame_channel_free_buffer(core, ctl->value);
	switch (ctl->cmd) {
		case TX_ISP_PRIVATE_IOCTL_MODULE_CLK:
			ret = isp_core_set_clk(core, ctl->value);
			break;
		case TX_ISP_PRIVATE_IOCTL_SUBDEV_PREPARE_CHANGE:
			if (atomic_read(&core->chan_state) > TX_ISP_STATE_START)
				ret = -ISP_ERROR;
			break;
		case TX_ISP_PRIVATE_IOCTL_SUBDEV_FINISH_CHANGE:
			if (atomic_read(&core->chan_state) > TX_ISP_STATE_START)
				ret = -ISP_ERROR;
			break;
		case TX_ISP_PRIVATE_IOCTL_SYNC_VIDEO_IN:
			if (ctl->value) {
				memcpy(&core->vin, (void *)(ctl->value), sizeof(struct tx_isp_video_in));
				stab.global_max_integration_time = core->vin.attr->max_integration_time;
				/* The sensor was just reset and reloaded its init table. */
				tx_isp_t20_sensor_exposure_invalidate(core);
			} else
				memset(&core->vin, 0, sizeof(struct tx_isp_video_in));
			break;
		case TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_ENUM_FMT:
			ret = isp_core_frame_channel_enum_fmt(core, ctl->value);
			break;
		case TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_TRY_FMT:
			ret = isp_core_frame_channel_try_fmt(core, ctl->value);
			break;
		case TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_SET_FMT:
			ret = isp_core_frame_channel_set_fmt(core, ctl->value);
			break;
		case TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_CROP_CAP:
			ret = isp_core_frame_channel_crop_capture(core, ctl->value);
			break;
		case TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_SET_CROP:
			/* #2532: the open of a channel node ends here; before the first init the
			 * firmware context is NULL (stock _update_ds 0x21920 oopses) */
			if (atomic_read(&core->state) == TX_ISP_STATE_STOP) {
				ret = -EPERM;
				break;
			}
			ret = isp_core_frame_channel_set_crop(core, ctl->value);
			if (!ret)
				t2x_fcrop_chan_changed(core, ((frame_chan_vdev_t *)ctl->value)->index);
			break;
		case TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_SCALER_CAP:
			ret = isp_core_frame_channel_scaler_capture(core, ctl->value);
			break;
		case TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_SET_SCALER:
			if (atomic_read(&core->state) == TX_ISP_STATE_STOP) {
				ret = -EPERM;
				break;
			}
			ret = isp_core_frame_channel_set_scaler(core, ctl->value);
			if (!ret)
				t2x_fcrop_chan_changed(core, ((frame_chan_vdev_t *)ctl->value)->index);
			break;
		case TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_STREAM_ON:
			ret = isp_core_frame_channel_streamon(core, ctl->value);
			if (!ret)
				t2x_fcrop_chan_changed(core, ((frame_chan_vdev_t *)ctl->value)->index);
			break;
		case TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_STREAM_OFF:
			ret = isp_core_frame_channel_streamoff(core, ctl->value);
			break;
		case TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_QUEUE_BUFFER:
			ret = isp_core_frame_channel_queue_buffer(core, ctl->value);
			break;
		default:
			break;
	}
	return ret;
}

static long isp_core_ops_ioctl(struct v4l2_subdev *sd, unsigned int cmd, void *arg)
{
	struct tx_isp_core_device *core = sd_to_tx_isp_core_device(sd);
	long ret = ISP_SUCCESS;

	switch (cmd) {
		case VIDIOC_ISP_PRIVATE_IOCTL:
			ret = isp_core_ops_private_ioctl(core, arg);
			break;
		default:
			break;
	}
	return ret;
}
static const struct v4l2_subdev_core_ops isp_core_subdev_core_ops ={
	.init = isp_core_ops_init,
	.reset = isp_core_ops_reset,
	.s_power = isp_core_ops_s_power,
#ifndef TX_ISP_T20_K7
	/* 7.x has no g_ctrl/s_ctrl subdev core ops: callers use them directly */
	.g_ctrl = isp_core_ops_g_ctrl,
	.s_ctrl = isp_core_ops_s_ctrl,
#endif
	.ioctl = isp_core_ops_ioctl,
	.interrupt_service_routine = isp_core_interrupt_service_routine,
};

static int isp_config_input_port(struct tx_isp_core_device *core)
{
	struct v4l2_device *v4l2_dev = core->sd.v4l2_dev;
	struct v4l2_mbus_framefmt *mbus = &core->vin.mbus;
	struct apical_isp_contrl *contrl = &core->contrl;
	unsigned char color = APICAL_ISP_TOP_RGGB_START_DEFAULT;
	int ret = ISP_SUCCESS;
	int index;

	if (mbus->width > TX_ISP_INPUT_PORT_MAX_WIDTH || mbus->height > TX_ISP_INPUT_PORT_MAX_HEIGHT) {
		printk("Sensor outputs bigger resolution than that ISP device can't deal with!\n");
		return -1;
	}
	switch (mbus->code) {
		case V4L2_MBUS_FMT_SBGGR8_1X8:
		case V4L2_MBUS_FMT_SBGGR10_DPCM8_1X8:
		case V4L2_MBUS_FMT_SBGGR10_2X8_PADHI_BE:
		case V4L2_MBUS_FMT_SBGGR10_2X8_PADHI_LE:
		case V4L2_MBUS_FMT_SBGGR10_2X8_PADLO_BE:
		case V4L2_MBUS_FMT_SBGGR10_2X8_PADLO_LE:
		case V4L2_MBUS_FMT_SBGGR10_1X10:
		case V4L2_MBUS_FMT_SBGGR12_1X12:
			color = APICAL_ISP_TOP_RGGB_START_B_GB_GR_R;
			memcpy(isp_output_fmt[APICAL_ISP_RAW_FMT_INDEX].name, "Bayer formats (sBGGR)", 32);
			isp_output_fmt[APICAL_ISP_RAW_FMT_INDEX].fourcc = V4L2_PIX_FMT_SBGGR12;
			isp_output_fmt[APICAL_ISP_RAW_FMT_INDEX].depth = 16;
			isp_output_fmt[APICAL_ISP_RAW_FMT_INDEX].priv = DMA_FORMAT_RAW16;
			contrl->fmt_start = APICAL_ISP_INPUT_RAW_FMT_INDEX_START;
			contrl->fmt_end = APICAL_ISP_INPUT_RAW_FMT_INDEX_END;
			break;
		case V4L2_MBUS_FMT_SGBRG8_1X8:
		case V4L2_MBUS_FMT_SGBRG10_DPCM8_1X8:
		case V4L2_MBUS_FMT_SGBRG10_1X10:
		case V4L2_MBUS_FMT_SGBRG12_1X12:
			color = APICAL_ISP_TOP_RGGB_START_GB_B_R_GR;
			memcpy(isp_output_fmt[APICAL_ISP_RAW_FMT_INDEX].name, "Bayer formats (sGBRG)", 32);
			isp_output_fmt[APICAL_ISP_RAW_FMT_INDEX].fourcc = V4L2_PIX_FMT_SGBRG12;
			isp_output_fmt[APICAL_ISP_RAW_FMT_INDEX].depth = 16;
			isp_output_fmt[APICAL_ISP_RAW_FMT_INDEX].priv = DMA_FORMAT_RAW16;
			contrl->fmt_start = APICAL_ISP_INPUT_RAW_FMT_INDEX_START;
			contrl->fmt_end = APICAL_ISP_INPUT_RAW_FMT_INDEX_END;
			break;
		case V4L2_MBUS_FMT_SGRBG8_1X8:
		case V4L2_MBUS_FMT_SGRBG10_DPCM8_1X8:
		case V4L2_MBUS_FMT_SGRBG10_1X10:
		case V4L2_MBUS_FMT_SGRBG12_1X12:
			color = APICAL_ISP_TOP_RGGB_START_GR_R_B_GB;
			memcpy(isp_output_fmt[APICAL_ISP_RAW_FMT_INDEX].name, "Bayer formats (sGRBG)", 32);
			isp_output_fmt[APICAL_ISP_RAW_FMT_INDEX].fourcc = V4L2_PIX_FMT_SGRBG12;
			isp_output_fmt[APICAL_ISP_RAW_FMT_INDEX].depth = 16;
			isp_output_fmt[APICAL_ISP_RAW_FMT_INDEX].priv = DMA_FORMAT_RAW16;
			contrl->fmt_start = APICAL_ISP_INPUT_RAW_FMT_INDEX_START;
			contrl->fmt_end = APICAL_ISP_INPUT_RAW_FMT_INDEX_END;
			break;
		case V4L2_MBUS_FMT_SRGGB8_1X8:
		case V4L2_MBUS_FMT_SRGGB10_DPCM8_1X8:
		case V4L2_MBUS_FMT_SRGGB10_1X10:
		case V4L2_MBUS_FMT_SRGGB12_1X12:
			color = APICAL_ISP_TOP_RGGB_START_R_GR_GB_B;
			memcpy(isp_output_fmt[APICAL_ISP_RAW_FMT_INDEX].name, "Bayer formats (sRGGB)", 32);
			isp_output_fmt[APICAL_ISP_RAW_FMT_INDEX].fourcc = V4L2_PIX_FMT_SRGGB12;
			isp_output_fmt[APICAL_ISP_RAW_FMT_INDEX].depth = 16;
			isp_output_fmt[APICAL_ISP_RAW_FMT_INDEX].priv = DMA_FORMAT_RAW16;
			contrl->fmt_start = APICAL_ISP_INPUT_RAW_FMT_INDEX_START;
			contrl->fmt_end = APICAL_ISP_INPUT_RAW_FMT_INDEX_END;
			break;
		case V4L2_MBUS_FMT_RGB565_2X8_LE:
			contrl->fmt_start = APICAL_ISP_INPUT_RGB565_FMT_INDEX_START;
			contrl->fmt_end = APICAL_ISP_INPUT_RGB565_FMT_INDEX_END;
			apical_isp_top_isp_raw_bypass_write(1);
			break;
		case V4L2_MBUS_FMT_RGB888_3X8_LE:
			contrl->fmt_start = APICAL_ISP_INPUT_RGB888_FMT_INDEX_START;
			contrl->fmt_end = APICAL_ISP_INPUT_RGB888_FMT_INDEX_END;
			apical_isp_top_isp_raw_bypass_write(1);
			break;
		case V4L2_MBUS_FMT_YUYV8_1X16:
			contrl->fmt_start = APICAL_ISP_INPUT_YUV_FMT_INDEX_START;
			contrl->fmt_end = APICAL_ISP_INPUT_YUV_FMT_INDEX_END;
			apical_isp_top_isp_processing_bypass_mode_write(3);
			apical_isp_top_isp_raw_bypass_write(1);
			break;
		default:
			contrl->fmt_start = contrl->fmt_end = APICAL_ISP_INPUT_RAW_FMT_INDEX_END;
			v4l2_err(v4l2_dev, "%s[%d] the format(0x%08x) of input couldn't be handled!\n",
					__func__,__LINE__, mbus->code);
			ret = -ISP_ERROR;
			break;
	}
	if (ret == ISP_SUCCESS) {
		contrl->inwidth = mbus->width;
		contrl->inheight = mbus->height;
		contrl->pattern = color;
		apical_isp_top_active_width_write(contrl->inwidth);
		apical_isp_top_active_height_write(contrl->inheight);
		apical_isp_top_rggb_start_write(color); //Starting color of the rggb pattern
		isp_core_config_frame_channel_attr(core);
		/* downscaler paramerters */
		for (index = 0; index < (sizeof(apical_downscaler_lut) / sizeof(apical_downscaler_lut[0])); index++)
			APICAL_WRITE_32(apical_downscaler_lut[index].reg, apical_downscaler_lut[index].value);

	}
	return ret;
}

static int inline isp_core_video_streamon(struct tx_isp_core_device *core)
{
	struct v4l2_device *v4l2_dev = core->sd.v4l2_dev;
	apical_api_control_t api;
	struct tx_isp_notify_argument arg;
	unsigned int status, reason;
	int ret = ISP_SUCCESS;

	api.type = TSYSTEM;
	api.id = ISP_SYSTEM_STATE;
	api.dir = COMMAND_SET;
	api.value = PAUSE;
	status = apical_command(api.type, api.id, api.value, api.dir, &ret);

	/* 2-->module config updates during local vertical blanking */
	apical_isp_top_config_buffer_mode_write(2);
	/* set input port mode, mode1 */
	APICAL_WRITE_32(0x100, 0x00100001);

	/* enable default isp modules and disable bypass isp process */
	core->top.reg.low = APICAL_READ_32(0x40);
	core->top.reg.high = APICAL_READ_32(0x44);
	core->bypass = TX_ISP_FRAME_CHANNEL_BYPASS_ISP_DISABLE;

	/* config isp input port */
	isp_config_input_port(core);

	/*
	 * clear interrupts state of isp-core.
	 * Interrupt event clear register writing 0-1 transition will clear the corresponding status bits.
	 */
	apical_isp_interrupts_interrupt_clear_write(0);
	apical_isp_interrupts_interrupt_clear_write(0xffff);
	/* unmask isp's top interrupts */
	arg.value = TX_ISP_TOP_IRQ_ISP;
#if 1
	api.type = TSYSTEM;
	api.id = ISP_SYSTEM_STATE;
	api.dir = COMMAND_SET;
	api.value = RUN;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status == ISP_SUCCESS) {
		atomic_set(&core->state, TX_ISP_STATE_RUN);
	} else {
		v4l2_err(v4l2_dev, "%s[%d] state = %d, reason = %d!\n",
				__func__,__LINE__, status, ret);
		ret = -ISP_ERROR;
	}
#endif
	return ret;
}

static int isp_core_video_s_stream(struct v4l2_subdev *sd, int enable)
{
	struct tx_isp_core_device *core = sd_to_tx_isp_core_device(sd);
	struct v4l2_device *v4l2_dev = core->sd.v4l2_dev;
	apical_api_control_t api;
	unsigned int status = ISP_SUCCESS, reason;
	struct tx_isp_frame_channel *chans;
	frame_chan_vdev_t *video;
	int ret = ISP_SUCCESS;
	int index = 0;
	if (atomic_read(&core->state) == TX_ISP_STATE_STOP) {
		v4l2_err(v4l2_dev, "%s[%d] the device hasn't been inited!\n",__func__,__LINE__);
		return -ISP_ERROR;
	}
	core->frame_state = 0;
	core->vflip_state = 0;
	core->hflip_state = 0;
	if (enable) {
		/* streamon */
		if (atomic_read(&core->state) == TX_ISP_STATE_START) {
			ret = isp_core_video_streamon(core);
			/* openimp #2591: the kept exposure, before the stream-on of the sensor (the last subdev) */
			if (ret == ISP_SUCCESS && t20_ae_session_stream(1))
				isp_core_send_sensor_regs(core);
		}
	} else {
		/* streamoff */
		if (atomic_read(&core->state) == TX_ISP_STATE_RUN) {
			if (atomic_read(&core->chan_state) >= TX_ISP_STATE_RUN) {
				/* At least one channel is in streamon state. */
				/* Firstly we must be streamoff them */
				chans = core->chans;
				for (index = 0; index < ISP_MAX_OUTPUT_VIDEOS; index++) {
					if (chans[index].state == TX_ISP_STATE_RUN) {
						video = &(chans[index].video);
						isp_core_frame_channel_streamoff(core, (int)video);
					}
				}
			}
			if (atomic_read(&core->chan_state) < TX_ISP_STATE_RUN) {
				/* all frame channels are streamoff state. */
				api.type = TSYSTEM;
				api.id = ISP_SYSTEM_STATE;
				api.dir = COMMAND_SET;
				api.value = PAUSE;
				status = apical_command(api.type, api.id, api.value, api.dir, &reason);
				if (status == ISP_SUCCESS) {
					atomic_set(&core->state, TX_ISP_STATE_START);
					t20_ae_session_stream(0);
				} else {
					v4l2_err(v4l2_dev, "%s[%d] status = %d, reason = %d!\n",
							__func__,__LINE__, status, ret);
					ret = -ISP_ERROR;
				}
			} else {
				/* At least one channel is in streamon state. */
				v4l2_err(v4l2_dev, "%s[%d] status = %d, reason = %d!\n",
						__func__,__LINE__, status, ret);
				ret = -ISP_ERROR;
			}
		}
	}
	return ret;
}
static const struct v4l2_subdev_video_ops isp_core_subdev_video_ops = {
	.s_stream = isp_core_video_s_stream,
};
static const struct v4l2_subdev_ops isp_core_ops ={
	.core = &isp_core_subdev_core_ops,
	.video = &isp_core_subdev_video_ops,
};
#ifdef TX_ISP_T20_K7
static const struct proc_ops isp_info_proc_fops = {
	.proc_read = seq_read,
	.proc_open = dump_isp_info_open,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};
#else
static const struct file_operations isp_info_proc_fops ={
	.read = seq_read,
	.open = dump_isp_info_open,
	.llseek = seq_lseek,
	.release = single_release,
};
#endif
#ifdef TX_ISP_T20_K7
static const struct proc_ops isp_m0_proc_fops = {
	.proc_read = seq_read,
	.proc_open = isp_m0_open,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};
#else
static const struct file_operations isp_m0_proc_fops = {
	.read = seq_read,
	.open = isp_m0_open,
	.llseek = seq_lseek,
	.release = single_release,
};
#endif
#ifdef TX_ISP_T20_K7
static const struct proc_ops isp_frames_proc_fops = {
	.proc_read = seq_read,
	.proc_open = isp_frames_open,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};
#else
static const struct file_operations isp_frames_proc_fops = {
	.read = seq_read,
	.open = isp_frames_open,
	.llseek = seq_lseek,
	.release = single_release,
};
#endif
#ifdef TX_ISP_T20_K7
static const struct proc_ops isp_gamma_proc_fops = {
	.proc_read = seq_read,
	.proc_open = dump_isp_gamma_open,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
	.proc_write = isp_gamma_put,
};
#else
static const struct file_operations isp_gamma_proc_fops ={
	.read = seq_read,
	.open = dump_isp_gamma_open,
	.llseek = seq_lseek,
	.release = single_release,
	.write = isp_gamma_put,
};
#endif
#ifdef TX_ISP_T20_K7
static const struct proc_ops isp_de_hilight_fops = {
	.proc_read = seq_read,
	.proc_open = dump_isp_de_hilight_open,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
	.proc_write = isp_de_hilight_strength_set,
};
#else
static const struct file_operations isp_de_hilight_fops ={
	.read = seq_read,
	.open = dump_isp_de_hilight_open,
	.llseek = seq_lseek,
	.release = single_release,
	.write = isp_de_hilight_strength_set,
};
#endif
#ifdef TX_ISP_T20_K7
static const struct proc_ops isp_cmd_fops = {
	.proc_read = seq_read,
	.proc_open = isp_cmd_open,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
	.proc_write = isp_cmd_set,
};
#else
static const struct file_operations isp_cmd_fops ={
	.read = seq_read,
	.open = isp_cmd_open,
	.llseek = seq_lseek,
	.release = single_release,
	.write = isp_cmd_set,
};
#endif
static const struct media_entity_operations core_media_ops = {
	.link_setup = NULL,
};

int register_tx_isp_core_device(struct platform_device *pdev, struct v4l2_device *v4l2_dev)
{
	struct tx_isp_subdev_platform_data *pdata = pdev->dev.platform_data;
	struct tx_isp_core_device *core_dev = NULL;
	struct resource *res = NULL;
	struct v4l2_subdev *sd = NULL;
	struct media_pad *pads = NULL;
	struct media_entity *me = NULL;
	struct proc_dir_entry *proc;
	int ret;

	if (!pdata) {
		v4l2_err(v4l2_dev, "The platform_data of csi is NULL!\n");
		ret = -ISP_ERROR;
		goto exit;
	};
	core_dev = (struct tx_isp_core_device *)kzalloc(sizeof(*core_dev), GFP_KERNEL);
	if (!core_dev) {
		v4l2_err(v4l2_dev, "Failed to allocate sensor device\n");
		ret = -ENOMEM;
		goto exit;
	}

	res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	/* #1098: the SDK used the resource unchecked */
	if (res)
		res = request_mem_region(res->start,
				res->end - res->start + 1, dev_name(&pdev->dev));
	if (!res) {
		v4l2_err(v4l2_dev, "Not enough memory for resources\n");
		ret = -EBUSY;
		goto err_free_core;
	}
	core_dev->base = ioremap(res->start, res->end - res->start + 1);
	if (!core_dev->base) {
		v4l2_err(v4l2_dev, "Unable to ioremap registers!\n");
		ret = -ENXIO;
		goto err_release_region;
	}
	core_dev->res = res;
	spin_lock_init(&core_dev->slock);
	mutex_init(&core_dev->mlock);
	mutex_init(&core_dev->stop_lock);
	INIT_WORK(&core_dev->daynight_work, t20_daynight_work_timed);
	core_dev->refcnt = 0;
	core_dev->pdata = pdata;
	core_dev->dev = &pdev->dev;
	sd = &core_dev->sd;
	pads = core_dev->pads;
	me = &sd->entity;

	/*printk("&&&&&&&&&&& %s:slock = %p, mlock = %p &&&&&&&&&&\n",__func__,*/
			/*&core_dev->slock, &core_dev->mlock);*/
	v4l2_subdev_init(sd, &isp_core_ops);
	strlcpy(sd->name, "tx-isp-core-subdev", sizeof(sd->name));

	sd->grp_id = pdata->grp_id ;	/* group ID for isp subdevs */
	v4l2_set_subdevdata(sd, core_dev);

	pads[TX_ISP_PAD_SOURCE].flags = MEDIA_PAD_FL_SOURCE;
	pads[TX_ISP_PAD_LINK].flags = MEDIA_PAD_FL_SINK;

	me->ops = &core_media_ops;
	ret = media_entity_init(me, TX_ISP_PADS_NUM, pads, 0);
	if (ret < 0) {
		v4l2_err(v4l2_dev, "Failed to init media entity!\n");
		ret = -ISP_ERROR;
		goto err_iounmap;
	}

	ret = v4l2_device_register_subdev(v4l2_dev, sd);
	if (ret < 0) {
		v4l2_err(v4l2_dev, "Failed to register csi-subdev!\n");
		ret = -ISP_ERROR;
		goto err_entity_cleanup;
	}

	ret = isp_core_init_clk(core_dev);
	if (ret < 0) {
		v4l2_err(v4l2_dev, "Failed to init isp's clks!\n");
		ret = -ISP_ERROR;
		goto failed_to_init_clk;
	}

	/* the frame buffer manager */
	core_dev->vbm = frame_buffer_manager_create(core_dev->dev);
	if (IS_ERR_OR_NULL(core_dev->vbm)) {
		core_dev->vbm = NULL;
		v4l2_err(v4l2_dev, "Failed to create the manager of frame buffer!\n");
		ret = -ISP_ERROR;
		goto failed_to_frame_buffer;
	}

	/* the video node of image tuning is registered */
	core_dev->tun = tx_isp_image_tuning_device_register(sd);
	if (core_dev->tun == NULL) {
		v4l2_err(v4l2_dev, "Failed to init image tuning node!\n");
		ret = -ISP_ERROR;
		goto failed_to_image_tuning;
	}

	/* init isp's dma channel */
	ret = isp_core_frame_channel_init(core_dev);
	if (ret) {
		v4l2_err(v4l2_dev, "Failed to init frame channels!\n");
		ret = -ISP_ERROR;
		goto failed_to_frame_channel;
	}

	/* init v4l2_priority */
	v4l2_prio_init(&core_dev->prio);

	atomic_set(&core_dev->state, TX_ISP_STATE_STOP);
	platform_set_drvdata(pdev, core_dev);

	/* apical init */
	system_isp_set_base_address(core_dev->base);
	apical_sensor_early_init(core_dev);
	isp_set_interrupt_ops(sd);

	/* creat the node of printing isp info */
	proc = jz_proc_mkdir("isp");
	if (!proc) {
		/* Without the directory the entries would land in /proc itself
		 * and never be removed again. */
		v4l2_err(v4l2_dev, "create dev_attr_isp_info failed!\n");
	} else {
		proc_create_data("isp_info", S_IRUGO, proc, &isp_info_proc_fops, (void *)core_dev);
		proc_create_data("isp-m0", S_IRUGO, proc, &isp_m0_proc_fops, (void *)core_dev);
		proc_create_data("isp-frames", S_IRUGO, proc, &isp_frames_proc_fops, (void *)core_dev);
		proc_create_data("isp_gamma", S_IRUGO, proc, &isp_gamma_proc_fops, (void *)core_dev);
		proc_create_data("isp_de_hilight", S_IRUGO, proc, &isp_de_hilight_fops, (void *)core_dev);
		proc_create_data("cmd", S_IRUGO, proc, &isp_cmd_fops, (void *)core_dev);
	}

	core_dev->proc = proc;
	return ISP_SUCCESS;
failed_to_frame_channel:
	tx_isp_image_tuning_device_release(core_dev->tun);
failed_to_image_tuning:
	frame_buffer_manager_cleanup(core_dev->vbm);
failed_to_frame_buffer:
	isp_core_release_clk(core_dev);
failed_to_init_clk:
	v4l2_device_unregister_subdev(sd);
err_entity_cleanup:
	media_entity_cleanup(me);
err_iounmap:
	iounmap(core_dev->base);
err_release_region:
	release_mem_region(res->start, res->end - res->start + 1);
err_free_core:
	kfree(core_dev);
exit:
	return ret;
}

void release_tx_isp_core_device(struct v4l2_subdev *sd)
{
	struct tx_isp_core_device *core = v4l2_get_subdevdata(sd);

	/*
	 * #1951: only init(0) stops the firmware thread, and init(0) refuses
	 * while the core is in RUN (a core stream-off that failed keeps RUN, the
	 * close only logs that).  The module could then be removed with the
	 * thread alive: it ran on the freed core and on unloaded text.  Stop it
	 * here whatever the state is.
	 */
	if (atomic_read(&core->state) != TX_ISP_STATE_STOP) {
		core->isp_daynight_switch = 0;
		cancel_work_sync(&core->daynight_work);
		if (!IS_ERR_OR_NULL(core->process_thread))
			kthread_stop(core->process_thread);
		isp_clear_irq_source();
		atomic_set(&core->state, TX_ISP_STATE_STOP);
	}

	/* proc readers dereference core and its registers: remove them first. */
	if (core->proc) {
		proc_remove(core->proc);
		core->proc = NULL;
	}
	cancel_work_sync(&core->daynight_work);
	tx_isp_image_tuning_device_release(core->tun);
	isp_core_frame_channel_deinit(core);
	frame_buffer_manager_cleanup(core->vbm);
	free_tx_isp_priv_param_manage();

	isp_core_release_clk(core);
	v4l2_device_unregister_subdev(sd);
	media_entity_cleanup(&sd->entity);

	iounmap(core->base);
	release_mem_region(core->res->start,core->res->end - core->res->start + 1);
	kfree(core);
}
