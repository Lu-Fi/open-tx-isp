/* ISP core of the SDK of the T10 / T20: dispatch of the tuning commands, the tuning device node */
#include "tx_isp_t20_core_int.h"

extern uint32_t t20_dpc_ratio;
extern uint32_t t20_drc_ratio;
void t20_dpc_apply_ratio(void);
extern int t20_mesh_scale_request(uint32_t scale);

static inline int apical_isp_vflip_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	int ret = ISP_SUCCESS;
#if 1
	core->vflip_state = tuning->ctrls.vflip->val;
#else
	apical_api_control_t api;
	unsigned char status = 0;
	int reason = 0;
	api.type = TIMAGE;
	api.dir = COMMAND_SET;
	api.id = ORIENTATION_VFLIP_ID;
	api.value = tuning->ctrls.vflip->val ? ENABLE : DISABLE;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
#endif
	return ret;
}

static inline int apical_isp_hflip_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	int ret = ISP_SUCCESS;
	core->hflip_state = tuning->ctrls.hflip->val;
	return ret;
}

static int apical_isp_bypass_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct v4l2_ctrl *isp_process = tuning->ctrls.isp_process;
	struct v4l2_mbus_framefmt *mbus = &core->vin.mbus;

	if(isp_process->val == ISPCORE_MODULE_ENABLE){
		switch(mbus->code){
		case V4L2_MBUS_FMT_RGB565_2X8_LE:
		case V4L2_MBUS_FMT_RGB888_3X8_LE:
			apical_isp_top_isp_processing_bypass_mode_write(0);
			apical_isp_top_isp_raw_bypass_write(1);
			break;
		case V4L2_MBUS_FMT_YUYV8_1X16:
			apical_isp_top_isp_processing_bypass_mode_write(3);
			apical_isp_top_isp_raw_bypass_write(1);
			break;
		default:
			apical_isp_top_isp_processing_bypass_mode_write(0);
			apical_isp_top_isp_raw_bypass_write(0);
			break;
		}
		apical_isp_top_ds1_dma_source_write(0);
		core->bypass = TX_ISP_FRAME_CHANNEL_BYPASS_ISP_DISABLE;
	}else{
		apical_isp_top_isp_processing_bypass_mode_write(2);
		apical_isp_top_isp_raw_bypass_write(1);
		apical_isp_top_ds1_dma_source_write(1);
		core->bypass = TX_ISP_FRAME_CHANNEL_BYPASS_ISP_ENABLE;
	}
	return ISP_SUCCESS;
}

static int apical_isp_freeze_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct v4l2_ctrl *freeze_fw = tuning->ctrls.freeze_fw;

	apical_ext_system_freeze_firmware_write(freeze_fw->val);

	return ISP_SUCCESS;
}

static inline int apical_isp_test_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct v4l2_ctrl *test = tuning->ctrls.test_pattern;
	int ret = ISP_SUCCESS;
	if(test->val == 0){
		apical_isp_top_bypass_video_test_gen_write(1);
		apical_isp_video_test_gen_test_pattern_off_on_write(0);
		return ret;
	}
	apical_isp_video_test_gen_pattern_type_write(test->val-1);
	apical_isp_video_test_gen_test_pattern_off_on_write(1);
	apical_isp_top_bypass_video_test_gen_write(0);
	return ret;
}

/* mve */
static inline int apical_isp_dis_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	apical_api_control_t api;
	unsigned char status = 0;
	int reason = 0;
	int ret = ISP_SUCCESS;

	api.type = TALGORITHMS;
	api.dir = COMMAND_SET;
	api.id = DIS_MODE_ID;
	api.value = tuning->ctrls.dis->val;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	return ret;
}

static inline int apical_isp_resolution_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	int ret = ISP_SUCCESS;
	return ret;
}
/*
 * Beyond vendor (T10/T20): DPC, DRC and defog strength on the TISP control
 * IDs the T21/T23/T31 libimp (and OpenIMP) send.  The stock T10/T20 switch
 * answers them with -EPERM.  128 is the neutral value everywhere: nothing
 * changes until one of them is set to something else.
 *
 *  - DPC ratio (0x8000062, value): raw-frontend dynamic defect-pixel
 *    threshold/slope scaling in dynamic_dpc_strength_calculate().
 *  - DRC ratio (0x80000a2, value): auto Iridix strength scaled below 128,
 *    towards full strength above 128, in iridix_update().
 *  - Defog strength (0x8000039, pointer to one byte like the vendor ABI):
 *    T10/T20 have no separate defog block; the firmware's antifog is an
 *    Iridix mode (ANTIFOG_MODE/PRESET: manual Iridix at 0x80/0xc0/0xff
 *    plus the Iridix variance fields in 0x3c8).  That path is not used:
 *    the preset lift wrote into its own stack frame (fixed below), going
 *    back from manual to auto Iridix hung cam-E (bisected to the
 *    global_manual_iridix 1 -> 0 step), and restoring 0x3c8 with Iridix
 *    active hung cam-C.  Defog keeps the auto Iridix in charge instead:
 *    0..128 = off (stock picture), 129..255 = lower bound for the auto
 *    Iridix strength in iridix_update().  Where the IQ bank bypasses
 *    Iridix (top bypass bit 15, e.g. the T10 jxh42 bank) DRC and defog
 *    have no visible effect, like any other Iridix setting.
 */
#define T2X_CID_DEFOG_STRENGTH	(V4L2_CID_PRIVATE_BASE + 0x39)
#define T2X_CID_DPC_RATIO	(V4L2_CID_PRIVATE_BASE + 0x62)
#define T2X_CID_DRC_RATIO	(V4L2_CID_PRIVATE_BASE + 0xa2)
/* IMP_ISP_Tuning_SetMeshShadingScale: value 0..7, the mesh scale field of reg 0x380 */
#define T2X_CID_MESH_SCALE	(V4L2_CID_PRIVATE_BASE + 0xa3)
/* T20 3.12.0 IMP_ISP_Tuning_GetAwbZone(IMPISPAWBZone *): the id after
 * IMAGE_TUNING_CID_AWB_RGB_COEFFT_WB_ATTR, not in the 3.10.14 SDK enum */
#define T2X_CID_AWB_ZONE	(V4L2_CID_PRIVATE_BASE + 0x09)
static uint32_t t2x_defog_strength = 128;

/* 1 = handled (*ret set), 0 = not one of these controls */
static int t2x_beyond_s_ctrl(struct v4l2_control *ctrl, int *ret)
{
	uint8_t b;

	switch (ctrl->id) {
	case T2X_CID_DPC_RATIO:
		if ((uint32_t)ctrl->value > 255) {
			*ret = -EINVAL;
			return 1;
		}
		t20_dpc_ratio = ctrl->value;
		t20_dpc_apply_ratio();
		break;
	case T2X_CID_DRC_RATIO:
		if ((uint32_t)ctrl->value > 255) {
			*ret = -EINVAL;
			return 1;
		}
		t20_drc_ratio = ctrl->value;
		break;
	case T2X_CID_MESH_SCALE:
		*ret = t20_mesh_scale_request((uint32_t)ctrl->value);
		return 1;
	case T2X_CID_DEFOG_STRENGTH:
		if (copy_from_user(&b, (const void __user *)ctrl->value, 1)) {
			*ret = -EFAULT;
			return 1;
		}
		t2x_defog_strength = b;
		t2x_defog_apply(b);
		break;
	default:
		return 0;
	}
	*ret = ISP_SUCCESS;
	return 1;
}

static int t2x_beyond_g_ctrl(struct v4l2_control *ctrl, int *ret)
{
	uint8_t b = t2x_defog_strength;

	switch (ctrl->id) {
	case T2X_CID_AWB_ZONE:
		*ret = t2x_awb_zone_g_ctrl(ctrl);
		return 1;
	case T2X_CID_DPC_RATIO:
		ctrl->value = t20_dpc_ratio;
		break;
	case T2X_CID_DRC_RATIO:
		ctrl->value = t20_drc_ratio;
		break;
	case T2X_CID_MESH_SCALE:
		ctrl->value = apical_isp_mesh_shading_mesh_scale_read();
		break;
	case T2X_CID_DEFOG_STRENGTH:
		/* vendor ABI: one byte through the pointer */
		if (copy_to_user((void __user *)ctrl->value, &b, 1)) {
			*ret = -EFAULT;
			return 1;
		}
		break;
	default:
		return 0;
	}
	*ret = ISP_SUCCESS;
	return 1;
}

static int apical_isp_core_ops_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *ctrl)
{
	int ret = ISP_SUCCESS;

	if (t2x_beyond_g_ctrl(ctrl, &ret))
		return ret;
	if (t2x_csc_fcrop_ctrl(core, ctrl, 0, &ret))
		return ret;
	switch(ctrl->id){
	case V4L2_CID_AUTO_N_PRESET_WHITE_BALANCE:
		break;
	case IMAGE_TUNING_CID_CUSTOM_AF_MODE:
		apical_isp_af_g_status(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AWB_ATTR:
		break;
	case IMAGE_TUNING_CID_WB_STAINFO:
		break;
	case IMAGE_TUNING_CID_AE_ATTR:
		ret = apical_isp_ae_g_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AE_STAINFO:
		break;
	case IMAGE_TUNING_CID_AF_ATTR:
		break;
	case IMAGE_TUNING_CID_AF_STAINFO:
		break;
	case IMAGE_TUNING_CID_TEMPER_STRENGTH:
		ret = apical_isp_temper_dns_g_strength(core, ctrl);
		break;
	case IMAGE_TUNING_CID_TEMPER_ATTR:
		ret = apical_isp_temper_dns_g_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_WDR_ATTR:
		break;
	case IMAGE_TUNING_CID_DIS_STAINFO:
		break;
	case IMAGE_TUNING_CID_FC_ATTR:
		break;
	case IMAGE_TUNING_CID_SHARP_ATTR:
		break;
	case IMAGE_TUNING_CID_DEMO_ATTR:
		break;
	case IMAGE_TUNING_CID_DRC_ATTR:
		ret = apical_isp_drc_g_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_SHAD_ATTR:
		break;
	case IMAGE_TUNING_CID_CONTROL_FPS:
		ret = apical_isp_fps_g_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_GET_TOTAL_GAIN:
		ret = apical_isp_g_totalgain(core, ctrl);
		break;
	case IMAGE_TUNING_CID_DAY_OR_NIGHT:
		ret = apical_isp_day_or_night_g_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AE_STRATEGY:
		ret = apical_isp_ae_strategy_g_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_GAMMA_ATTR:
		ret = apical_isp_gamma_g_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_SYSTEM_TAB:
		ret = apical_isp_stab_g_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_EXPR_ATTR:
		ret = apical_isp_expr_g_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AE_ROI:
		ret = apical_isp_ae_g_roi(core, ctrl);;
		break;
	case IMAGE_TUNING_CID_WB_ATTR:
		ret = apical_isp_wb_g_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_WB_STATIS_ATTR:
		ret = apical_isp_wb_statis_g_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AWB_RGB_COEFFT_WB_ATTR:
		ret = apical_isp_rgb_coefft_wb_g_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_MAX_AGAIN_ATTR:
		ret = apical_isp_max_again_g_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_MAX_DGAIN_ATTR:
		ret = apical_isp_max_dgain_g_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_HILIGHT_DEPRESS_STRENGTH:
		ret = apical_isp_hi_light_depress_g_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AE_COMP:
		ret = apical_isp_ae_comp_g_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_ISP_TABLE_ATTR:
		ret = apical_isp_table_g_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_ISP_WAIT_FRAME_ATTR:
		ret = apical_isp_wait_frame_done(core, ctrl);
		break;
	case IMAGE_TUNING_CID_ISP_EV_ATTR:
		ret = apical_isp_ev_g_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AWB_CWF_SHIFT:
		ret = apical_isp_awb_cwf_g_shift(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AE_WEIGHT:
		ret = apical_isp_ae_weight_g_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AWB_WEIGHT:
		ret = apical_isp_awb_weight_g_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AE_HIST:
		ret = apical_isp_ae_hist_g_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AWB_HIST:
		ret = apical_isp_awb_hist_g_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AF_HIST:
		ret = apical_isp_af_hist_g_attr(core, ctrl);
		break;
	default:
		ret = -EPERM;
		break;
	}
	return ret;
}

static int apical_isp_core_ops_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *ctrl)
{
	int ret = ISP_SUCCESS;

	if (t2x_beyond_s_ctrl(ctrl, &ret))
		return ret;
	if (t2x_csc_fcrop_ctrl(core, ctrl, 1, &ret))
		return ret;
	switch (ctrl->id) {
	case V4L2_CID_AUTO_N_PRESET_WHITE_BALANCE:
	case IMAGE_TUNING_CID_AWB_ATTR:
	case IMAGE_TUNING_CID_MWB_ATTR:
		/*ret = apical_isp_wb_s_control(core, ctrl);*/
		break;
	case V4L2_CID_EXPOSURE_AUTO:
		/*ret = apical_isp_ae_s_control(core, ctrl);*/
		break;
	case IMAGE_TUNING_CID_CUSTOM_AF_MODE:
	case IMAGE_TUNING_CID_AF_ATTR:
		/*ret = apical_isp_af_s_control(core, ctrl);*/
		break;
	case V4L2_CID_3A_LOCK:
		/*ret = apical_isp_3alock_s_control(core, ctrl);*/
		break;
	case V4L2_CID_HFLIP:
		ret = apical_isp_hflip_s_control(core, ctrl);
		break;
	case V4L2_CID_VFLIP:
		ret = apical_isp_vflip_s_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_CUSTOM_SINTER_DNS:
		ret = apical_isp_sinter_dns_s_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_SINTER_ATTR:
		ret = apical_isp_sinter_dns_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_CUSTOM_TEMPER_DNS:
		ret = apical_isp_temper_dns_s_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_TEMPER_STRENGTH:
		ret = apical_isp_temper_dns_s_strength(core, ctrl);
		break;
	case IMAGE_TUNING_CID_TEMPER_ATTR:
		ret = apical_isp_temper_dns_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_CUSTOM_WDR_FLT:
		ret = apical_isp_wdr_lut_s_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_NOISE_PROFILE_ATTR:
		ret = apical_isp_noise_profile_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_CUSTOM_WDR:
		ret = apical_isp_wdr_s_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_WDR_ATTR:
		ret = apical_isp_wdr_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_CUSTOM_ISP_PROCESS:
		ret = apical_isp_bypass_s_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_CUSTOM_ISP_FREEZE:
		ret = apical_isp_freeze_s_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_CUSTOM_TEST_PATTERN:
		ret = apical_isp_test_s_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_CUSTOM_BL:
		ret = apical_isp_blacklevel_s_control(core, ctrl);
		break;
	case V4L2_CID_IMAGE_STABILIZATION:
		ret = apical_isp_dis_s_control(core, ctrl);
		break;
	case V4L2_CID_POWER_LINE_FREQUENCY:
		ret = apical_isp_flicker_s_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_CUSTOM_SHAD:
		ret = apical_isp_lens_shad_s_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_SHAD_ATTR:
		ret = apical_isp_lens_shad_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_GE_ATTR:
		ret = apical_isp_ge_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_CUSTOM_DYNAMIC_DP:
	case IMAGE_TUNING_CID_CUSTOM_GE:
		ret = apical_isp_dynamic_dp_s_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_DYNAMIC_DP_ATTR:
		ret = apical_isp_dynamic_dp_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_CUSTOM_STATIC_DP:
		ret = apical_isp_static_dp_s_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_STATIC_DP_ATTR:
		ret = apical_isp_static_dp_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_CUSTOM_ANTI_FOG:
		ret = apical_isp_antifog_s_control(core, ctrl);
		break;
	case V4L2_CID_SCENE_MODE:
		ret = apical_isp_scene_s_control(core, ctrl);
		break;
	case V4L2_CID_COLORFX:
		ret = apical_isp_colorfx_s_control(core, ctrl);
		break;
	case V4L2_CID_SATURATION:
		ret = apical_isp_sat_s_control(core, ctrl);
		break;
	case V4L2_CID_BRIGHTNESS:
		ret = apical_isp_bright_s_control(core, ctrl);
		break;
	case V4L2_CID_CONTRAST:
		ret = apical_isp_contrast_s_control(core, ctrl);
		break;
	case V4L2_CID_SHARPNESS:
		ret = apical_isp_sharp_s_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_SHARP_ATTR:
		ret = apical_isp_sharp_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_CUSTOM_RESOLUTION:
		ret = apical_isp_resolution_s_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_CUSTOM_DRC:
		ret = apical_isp_drc_s_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_DRC_ATTR:
		ret = apical_isp_drc_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_DEMO_ATTR:
		ret = apical_isp_demosaic_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_FC_ATTR:
		ret = apical_isp_fc_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_CONTROL_FPS:
		ret = apical_isp_fps_s_control(core, ctrl);
		break;
	case IMAGE_TUNING_CID_DAY_OR_NIGHT:
		ret = apical_isp_day_or_night_s_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AE_STRATEGY:
		ret = apical_isp_ae_strategy_s_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_GAMMA_ATTR:
		ret = apical_isp_gamma_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_SYSTEM_TAB:
		ret = apical_isp_stab_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_EXPR_ATTR:
		ret = apical_isp_expr_s_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AE_ROI:
		ret = apical_isp_ae_s_roi(core, ctrl);
		break;
	case IMAGE_TUNING_CID_WB_ATTR:
		ret = apical_isp_wb_s_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AWB_RGB_COEFFT_WB_ATTR:
		ret = apical_isp_rgb_coefft_wb_s_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_MAX_AGAIN_ATTR:
		ret = apical_isp_max_again_s_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_MAX_DGAIN_ATTR:
		ret = apical_isp_max_dgain_s_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_HILIGHT_DEPRESS_STRENGTH:
		ret = apical_isp_hi_light_depress_s_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AE_COMP:
		ret = apical_isp_ae_comp_s_ctrl(core, ctrl);
		break;
	case IMAGE_TUNING_CID_ISP_TABLE_ATTR:
		ret = apical_isp_table_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AWB_CWF_SHIFT:
		ret = apical_isp_awb_cwf_s_shift(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AE_WEIGHT:
		ret = apical_isp_ae_weight_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AWB_WEIGHT:
		ret = apical_isp_awb_weight_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AE_HIST:
		ret = apical_isp_ae_hist_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AWB_HIST:
		ret = apical_isp_awb_hist_s_attr(core, ctrl);
		break;
	case IMAGE_TUNING_CID_AF_HIST:
		ret = apical_isp_af_hist_s_attr(core, ctrl);
		break;
	default:
		ret = -EPERM;
		break;
	}
	return ret;
}

int isp_core_ops_g_ctrl_vendor(struct v4l2_subdev *sd, struct v4l2_control *ctrl)
{
	struct tx_isp_core_device *core = sd_to_tx_isp_core_device(sd);
	struct v4l2_device *v4l2_dev = core->sd.v4l2_dev;
	int ret = ISP_SUCCESS;

	if(atomic_read(&core->state) < TX_ISP_STATE_START){
		v4l2_err(v4l2_dev, "%s[%d] please enable video-in device firstly.\n",
				__func__,__LINE__);
		return -EPERM;
	}
	ret = apical_isp_core_ops_g_ctrl(core, ctrl);
	return ret;
}

int isp_core_ops_s_ctrl(struct v4l2_subdev *sd, struct v4l2_control *ctrl)
{
	struct tx_isp_core_device *core = sd_to_tx_isp_core_device(sd);
	struct v4l2_device *v4l2_dev = core->sd.v4l2_dev;
	int ret = ISP_SUCCESS;

	if(atomic_read(&core->state) < TX_ISP_STATE_START){
		v4l2_err(v4l2_dev, "%s[%d] please enable video-in device firstly.\n",
				__func__,__LINE__);
		return -EPERM;
	}
	ret = apical_isp_core_ops_s_ctrl(core, ctrl);
	return ret;
}

#ifdef TX_ISP_T20_K7
/* 7.x has no g_ctrl/s_ctrl subdev core ops: call the core's handlers */
#define tuning_core_ctrl(sd, op, c)	isp_core_ops_##op(sd, c)
#else
#define tuning_core_ctrl(sd, op, c)	v4l2_subdev_call(sd, core, op, c)
#endif

/*
* the video_device_ops
* its function is that setting these attributions of isp modules.
*/

static long image_tuning_vidioc_default(struct file *file, void *fh, bool valid_prio, unsigned int cmd, void *arg)
{
	image_tuning_vdrv_t *tuning = video_drvdata(file);
	struct tx_isp_core_device *core = sd_to_tx_isp_core_device(tuning->parent);
	struct isp_image_tuning_default_ctrl *ctrl;
	long ret = ISP_SUCCESS;

	/* ISP must be runing */
	if(atomic_read(&core->state) < TX_ISP_STATE_START){
		return -EPERM;
	}

	/* the file must be opened firstly. */
	if(atomic_read(&tuning->state) < TX_ISP_STATE_START){
		return -EPERM;
	}

	ctrl = (struct isp_image_tuning_default_ctrl *)arg;
	switch(cmd){
	case VIDIOC_DEFAULT_CMD_ISP_TUNING:
		if(ctrl->dir == TX_ISP_PRIVATE_IOCTL_SET)
			ret = tuning_core_ctrl(tuning->parent, s_ctrl, &ctrl->control);
		else
			ret = tuning_core_ctrl(tuning->parent, g_ctrl, &ctrl->control);
		break;
	default:
		ret = -EPERM;
		break;
	}
	return ret;
}

/* --- controls ---------------------------------------------- */

static inline int image_tuning_set_wb_ctrl(image_tuning_vdrv_t *tuning, struct v4l2_ctrl *ctrl)
{
	struct image_tuning_ctrls *ctrls = &tuning->ctrls;
	struct v4l2_ctrl *aefwb_lock = ctrls->aefwb_lock;
	struct v4l2_control control;

	if(aefwb_lock->cur.val & V4L2_LOCK_WHITE_BALANCE){
		return -EPERM;
	}

	control.id = ctrl->id;
	return tuning_core_ctrl(tuning->parent, s_ctrl, &control);
}

static inline int image_tuning_set_ae_ctrl(image_tuning_vdrv_t *tuning, struct v4l2_ctrl *ctrl)
{
	struct image_tuning_ctrls *ctrls = &tuning->ctrls;
	struct v4l2_ctrl *aefwb_lock = ctrls->aefwb_lock;
	struct v4l2_control control;

	if(aefwb_lock->cur.val & V4L2_LOCK_EXPOSURE){
		return -EPERM;
	}

	control.id = ctrl->id;
	return tuning_core_ctrl(tuning->parent, s_ctrl, &control);
}

static inline int image_tuning_set_af_ctrl(image_tuning_vdrv_t *tuning, struct v4l2_ctrl *ctrl)
{
	struct image_tuning_ctrls *ctrls = &tuning->ctrls;
	struct v4l2_ctrl *aefwb_lock = ctrls->aefwb_lock;
	struct v4l2_control control;

	if(aefwb_lock->cur.val & V4L2_LOCK_FOCUS){
		return -EPERM;
	}

	control.id = ctrl->id;
	return tuning_core_ctrl(tuning->parent, s_ctrl, &control);
}

static int image_tuning_g_volatile_ctrl(struct v4l2_ctrl *ctrl)
{
	image_tuning_vdrv_t *tuning = ctrl_to_image_tuning(ctrl);
	struct tx_isp_core_device *core = sd_to_tx_isp_core_device(tuning->parent);
	struct v4l2_control control;

	/* ISP must be runing */
	if(atomic_read(&core->state) < TX_ISP_STATE_START){
		return -EPERM;
	}
	/* the file must be opened firstly. */
	if(atomic_read(&tuning->state) < TX_ISP_STATE_START){
		return -EPERM;
	}

	control.id = ctrl->id;
	switch (ctrl->id) {
	case V4L2_CID_AUTO_N_PRESET_WHITE_BALANCE:
	case IMAGE_TUNING_CID_CUSTOM_AF_MODE:
		tuning_core_ctrl(tuning->parent, g_ctrl, &control);
		break;
	default:
		break;
	}

	return 0;
}

static int image_tuning_s_ctrl(struct v4l2_ctrl *ctrl)
{
	image_tuning_vdrv_t *tuning = ctrl_to_image_tuning(ctrl);
	struct tx_isp_core_device *core = sd_to_tx_isp_core_device(tuning->parent);
	struct v4l2_control control;
	int ret = ISP_SUCCESS;

	/* ISP must be runing */
	if(atomic_read(&core->state) < TX_ISP_STATE_START){
		return -EPERM;
	}
	/* the file must be opened firstly. */
	if(atomic_read(&tuning->state) < TX_ISP_STATE_START){
		return -EPERM;
	}
	switch (ctrl->id) {
	case V4L2_CID_AUTO_N_PRESET_WHITE_BALANCE:
		ret = image_tuning_set_wb_ctrl(tuning, ctrl);
		break;
	case V4L2_CID_EXPOSURE_AUTO:
		ret = image_tuning_set_ae_ctrl(tuning, ctrl);
		break;
	case IMAGE_TUNING_CID_CUSTOM_AF_MODE:
		ret = image_tuning_set_af_ctrl(tuning, ctrl);
		break;
	default:
		control.id = ctrl->id;
		control.value = (int)ctrl;
		ret = tuning_core_ctrl(tuning->parent, s_ctrl, &control);
		break;
	}
	return ret;
}
/* ------------------------------------------------------------------
   File operations for the device
   ------------------------------------------------------------------*/

static const struct v4l2_ctrl_ops image_tuning_ctrl_ops = {
	.g_volatile_ctrl = image_tuning_g_volatile_ctrl,
	.s_ctrl = image_tuning_s_ctrl,
};
static const struct v4l2_ctrl_config ae_gain_ctrl_int32 = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_AE_GAIN,
	.name = "The gain of AE",
	.type = V4L2_CTRL_TYPE_INTEGER,
	.min = 0x0,
	.max = 0x0000ffff,
	.step = 1,
	.def = 1 << 8,
};
static const struct v4l2_ctrl_config ae_compensation_ctrl_int32 = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_AE_COMP,
	.name = "The compensation of AE",
	.type = V4L2_CTRL_TYPE_INTEGER,
	.min = 0x0,
	.max = 0x000000ff,
	.step = 1,
	.def = 128,
};
static const char * const af_mode_menu_strings[] = {
	"AF auto single",
	"AF auto continuous",
	"AF auto single macro",
	"AF auto continuous macro",
	"AF hyper focal",
	"AF infinity",
	"AF abort",
	NULL,
};
static const struct v4l2_ctrl_config af_mode_ctrl_menu = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_AF_MODE,
	.name = "AF mode",
	.type = V4L2_CTRL_TYPE_MENU,
	.min = 0,
	.max = 6,
	.def = 0,
	.menu_skip_mask = ~0x7f,
	.qmenu = af_mode_menu_strings,
};
static const char * const test_pattern_menu_strings[] = {
	"disable",
	"flat field",
	"horizontal gradient",
	"vertical gradient",
	"vertical bar",
	NULL,
};
static const struct v4l2_ctrl_config test_pattern_ctrl_menu = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_TEST_PATTERN,
	.name = "Test pattern",
	.type = V4L2_CTRL_TYPE_MENU,
	.min = 0,
	.max = 4,
	.def = 0,
	.menu_skip_mask = ~0x1f,
	.qmenu = test_pattern_menu_strings,
};
static const char * const fog_menu_strings[] = {
	"antifog disable",
	"antifog strong",
	"antifog medium",
	"antifog weak",
	NULL,
};
static const struct v4l2_ctrl_config fog_ctrl_menu = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_ANTI_FOG,
	.name = "Anti fog",
	.type = V4L2_CTRL_TYPE_MENU,
	.min = 0,
	.max = 3,
	.def = 0,
	.menu_skip_mask = ~0xf,
	.qmenu = fog_menu_strings,
};
static const struct v4l2_ctrl_config ispprocess_ctrl_bool = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_ISP_PROCESS,
	.name = "ISP Process",
	.type = V4L2_CTRL_TYPE_BOOLEAN,
	.min = 0,
	.max = 1,
	.step = 1,
	.def = 1,
};
static const struct v4l2_ctrl_config ispfreeze_ctrl_bool = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_ISP_FREEZE,
	.name = "Freeze FW",
	.type = V4L2_CTRL_TYPE_BOOLEAN,
	.min = 0,
	.max = 1,
	.step = 1,
	.def = 0,
};
static const struct v4l2_ctrl_config blacklevel_ctrl_bool = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_BL,
	.name = "Black level",
	.type = V4L2_CTRL_TYPE_BOOLEAN,
	.min = 0,
	.max = 1,
	.step = 1,
	.def = 1,
};
static const struct v4l2_ctrl_config shading_ctrl_bool = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_SHAD,
	.name = "Lens shading",
	.type = V4L2_CTRL_TYPE_BOOLEAN,
	.min = 0,
	.max = 1,
	.step = 1,
	.def = 1,
};
static const struct v4l2_ctrl_config ddp_ctrl_bool = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_DYNAMIC_DP,
	.name = "Dynamic Defect pixels",
	.type = V4L2_CTRL_TYPE_BOOLEAN,
	.min = 0,
	.max = 1,
	.step = 1,
	.def = 1,
};
static const struct v4l2_ctrl_config sdp_ctrl_bool = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_STATIC_DP,
	.name = "Static Defect pixels",
	.type = V4L2_CTRL_TYPE_BOOLEAN,
	.min = 0,
	.max = 1,
	.step = 1,
	.def = 1,
};
static const struct v4l2_ctrl_config sinter_ctrl_bool = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_SINTER_DNS,
	.name = "Sinter denoise",
	.type = V4L2_CTRL_TYPE_BOOLEAN,
	.min = 0,
	.max = 1,
	.step = 1,
	.def = 1,
};
static const struct v4l2_ctrl_config ge_ctrl_bool = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_GE,
	.name = "Green Equalist",
	.type = V4L2_CTRL_TYPE_BOOLEAN,
	.min = 0,
	.max = 1,
	.step = 1,
	.def = 1,
};
static const struct v4l2_ctrl_config wdr_lut_ctrl_bool = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_WDR_FLT,
	.name = "WDR Companded frontend LUT",
	.type = V4L2_CTRL_TYPE_BOOLEAN,
	.min = 0,
	.max = 1,
	.step = 1,
	.def = 0,
};
static const struct v4l2_ctrl_config wdr_ctrl_bool = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_WDR,
	.name = "Wide Dynamic Range",
	.type = V4L2_CTRL_TYPE_BOOLEAN,
	.min = 0,
	.max = 1,
	.step = 1,
	.def = 0,
};
static const char * const temper_menu_strings[] = {
	"Disable Temper",
	"Auto Temper",
	"Manual set the strength of Temper",
	NULL,
};
static const struct v4l2_ctrl_config temper_ctrl_menu = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_TEMPER_DNS,
	.name = "Temper denoise",
	.type = V4L2_CTRL_TYPE_MENU,
	.min = 0,
	.max = 2,
	.def = 1,
	.menu_skip_mask = ~0x7,
	.qmenu = temper_menu_strings,
};
static const char * const drc_menu_strings[] = {
	"Manual set the strength of DRC",
	"Unlimit",
	"High",
	"Medium",
	"Low",
	"Disable DRC",
	NULL,
};
static const struct v4l2_ctrl_config drc_ctrl_menu = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_DRC,
	.name = "RAW Dynamic range compression",
	.type = V4L2_CTRL_TYPE_MENU,
	.min = 0,
	.max = 5,
	.def = 3,
	.menu_skip_mask = ~0x3f,
	.qmenu = drc_menu_strings,
};
static const char * const resolution_menu_strings[] = {
	"Full resolution, fps max",
	"Preview resolution, fps max",
	NULL,
};
static const struct v4l2_ctrl_config resolution_ctrl_menu = {
	.ops = &image_tuning_ctrl_ops,
	.id = IMAGE_TUNING_CID_CUSTOM_RESOLUTION,
	.name = "sensor resolution",
	.type = V4L2_CTRL_TYPE_MENU,
	.min = 0,
	.max = 2,
	.def = 0,
	.menu_skip_mask = ~0x3,
	.qmenu = resolution_menu_strings,
};
static const struct v4l2_ioctl_ops image_tuning_v4l2_ioctl_ops = {
	/* Priority handling */
	/* For other private ioctls */
	.vidioc_default			= image_tuning_vidioc_default,
};

static int image_tuning_v4l2_open(struct file *file)
{
	image_tuning_vdrv_t *tuning = video_drvdata(file);
	struct tx_isp_core_device *core = sd_to_tx_isp_core_device(tuning->parent);
	struct tx_isp_video_in *vin = &core->vin;
	int ret = ISP_SUCCESS;
	pr_debug("###### %s %d #######\n",__func__,__LINE__);
	/* ISP must be runing */
	if(atomic_read(&core->state) < TX_ISP_STATE_START){
		return -EPERM;
	}

	if(atomic_read(&tuning->state) != TX_ISP_STATE_STOP){
		return -EBUSY;
	}
	tuning->wdr_buffer_size = vin->vi_max_width * vin->vi_max_height * 4;
	tuning->temper_buffer_size = vin->vi_max_width * vin->vi_max_height * 4;

	if(tuning->temper_buffer_size <= ispmem_size && ispmem_base != -1){
		tuning->temper_paddr = ispmem_base;
		/* config temper dma */
		apical_isp_temper_frame_buffer_bank0_base_write(tuning->temper_paddr);
		apical_isp_temper_frame_buffer_bank1_base_write(tuning->temper_paddr);
		/* apical_isp_temper_frame_buffer_bank1_base_write(tuning->temper_paddr + (tuning->temper_buffer_size)); */
		apical_isp_temper_frame_buffer_frame_write_cancel_write(0);
		apical_isp_temper_frame_buffer_frame_read_cancel_write(0);
		apical_isp_temper_frame_buffer_frame_write_on_write(1);
		apical_isp_temper_frame_buffer_frame_read_on_write(1);
	}else{
		tuning_ispmem_shortfall("temper (3DNR)", vin->vi_max_width, vin->vi_max_height,
					tuning->temper_buffer_size,
					ispmem_base != -1 ? ispmem_size : 0,
					tuning->temper_buffer_size);
		tuning->temper_paddr = 0;
		tuning->temper_buffer_size = 0;
	}

	if(tuning->wdr_buffer_size <= (ispmem_size - tuning->temper_buffer_size) && ispmem_base != -1){
		tuning->wdr_paddr = ispmem_base + tuning->wdr_buffer_size;
		/*config WDR dma */
		apical_isp_frame_stitch_frame_buffer_bank0_base_write(tuning->wdr_paddr);
		apical_isp_frame_stitch_frame_buffer_bank1_base_write(tuning->wdr_paddr);
	}else{
		tuning->wdr_paddr = 0;
		tuning->wdr_buffer_size = 0;
	}

#ifdef TX_ISP_T20_K7
	/* 7.x: every video node's file is a v4l2_fh */
	ret = v4l2_fh_open(file);
	if (ret)
		return ret;
#else
	file->private_data = &tuning->fh;
#endif

	atomic_set(&tuning->state, TX_ISP_STATE_START);
	/* update isp config from bin file */
	v4l2_ctrl_handler_setup(&tuning->ctrls.handler);
	{
		TXispPrivParamManage *param = core->param;
		if (NULL != param) {
			tuning->ctrls.daynight = ISP_CORE_RUNING_MODE_DAY_MODE;
			core->isp_daynight_switch = 1;
		}
	}
	frame_done_cnt = 0;
	return ret;
}

static int image_tuning_v4l2_close(struct file *file)
{
	image_tuning_vdrv_t *tuning = video_drvdata(file);

	if(atomic_read(&tuning->state) != TX_ISP_STATE_START){
#ifdef TX_ISP_T20_K7
		return v4l2_fh_release(file);
#else
		return 0;
#endif
	}

	t2x_fcrop_release(sd_to_tx_isp_core_device(tuning->parent));
	atomic_set(&tuning->state, TX_ISP_STATE_STOP);
#ifdef TX_ISP_T20_K7
	return v4l2_fh_release(file);
#else
	return 0;
#endif
}
static struct v4l2_file_operations image_tuning_v4l2_fops = {
	.owner 		= THIS_MODULE,
	.open 		= image_tuning_v4l2_open,
	.release 	= image_tuning_v4l2_close,
	.unlocked_ioctl	= video_ioctl2,
};
static struct video_device image_tuning_vdev = {
	.name = "isp image_tuning",
	.minor = -1,
	.release = video_device_release,
	.fops = &image_tuning_v4l2_fops,
	.ioctl_ops = &image_tuning_v4l2_ioctl_ops,
};

struct video_device *tx_isp_image_tuning_device_register(struct v4l2_subdev *parent)
{
	struct v4l2_device *v4l2_dev;
	image_tuning_vdrv_t *tuning = NULL;
	struct video_device *vfd = NULL;
	struct image_tuning_ctrls *ctrls;
	struct v4l2_ctrl_handler *handler;
	const struct v4l2_ctrl_ops *ops = &image_tuning_ctrl_ops;
	int ret = ISP_SUCCESS;

	if(!parent || !parent->v4l2_dev){
		return NULL;
	}

	v4l2_dev = parent->v4l2_dev;
	/*
	 * vzalloc: the 16.3 KiB driver state (mostly the v4l2 control
	 * pointers) is CPU-only; kzalloc rounded it up to an order-3 block
	 * (32 KiB).
	 */
	tuning = (image_tuning_vdrv_t *)vzalloc(sizeof(*tuning));
	if(!tuning){
		v4l2_err(v4l2_dev,"Failed to allocate isp image tuning device\n");
		return NULL;
	}

	vfd = video_device_alloc();
	if (!vfd) {
		v4l2_err(v4l2_dev,"Failed to allocate video device\n");
		goto failed_video_alloc;
	}
	tuning->parent = parent;
	spin_lock_init(&tuning->slock);
	mutex_init(&tuning->mlock);

	ctrls = &tuning->ctrls;
	handler = &ctrls->handler;
	v4l2_ctrl_handler_init(handler, 38);

	ctrls->wb_mode = v4l2_ctrl_new_std_menu(handler, ops,
			V4L2_CID_AUTO_N_PRESET_WHITE_BALANCE,
			9, ~0x37f, V4L2_WHITE_BALANCE_AUTO);

	ctrls->wb_temperature = v4l2_ctrl_new_std(handler, ops, V4L2_CID_WHITE_BALANCE_TEMPERATURE,
			0, 25500, 100, 0);
	ctrls->wb_temperature->flags |= V4L2_CTRL_FLAG_VOLATILE;

	ctrls->exp_mode = v4l2_ctrl_new_std_menu(handler, ops, V4L2_CID_EXPOSURE_AUTO, 3,
			~0x3, V4L2_EXPOSURE_AUTO);

	ctrls->manual_exp = v4l2_ctrl_new_std(handler, ops, V4L2_CID_EXPOSURE_ABSOLUTE,
			0, 0x0fffffff, 1, 1);

	ctrls->exp_gain = v4l2_ctrl_new_custom(handler, &ae_gain_ctrl_int32, NULL);
	ctrls->exp_compensation = v4l2_ctrl_new_custom(handler, &ae_compensation_ctrl_int32, NULL);
	ctrls->af_mode = v4l2_ctrl_new_custom(handler, &af_mode_ctrl_menu, NULL);

	ctrls->af_status = v4l2_ctrl_new_std(handler, ops, V4L2_CID_AUTO_FOCUS_STATUS,
			0, 0x7, 0, 0);
	ctrls->af_status->flags |= V4L2_CTRL_FLAG_VOLATILE;

	ctrls->hflip = v4l2_ctrl_new_std(handler, ops, V4L2_CID_HFLIP,
			0, 1, 1, 0);
	ctrls->vflip = v4l2_ctrl_new_std(handler, ops, V4L2_CID_VFLIP,
			0, 1, 1, 0);

	ctrls->dis = v4l2_ctrl_new_std(handler, ops, V4L2_CID_IMAGE_STABILIZATION,
			0, 1, 1, 0);

	ctrls->flicker = v4l2_ctrl_new_std_menu(handler, ops,
			V4L2_CID_POWER_LINE_FREQUENCY, 3,
			~0x7, V4L2_CID_POWER_LINE_FREQUENCY_DISABLED);

	/* Add support for NIGHT_PORTRAIT option */
	ctrls->scene = v4l2_ctrl_new_std_menu(handler, ops,
			V4L2_CID_SCENE_MODE, V4L2_SCENE_MODE_TEXT + 1,
			~0x7bfd, V4L2_SCENE_MODE_NONE);

	ctrls->colorfx = v4l2_ctrl_new_std_menu(handler, ops, V4L2_CID_COLORFX,
						V4L2_COLORFX_SET_CBCR, ~0x20f, V4L2_COLORFX_NONE);

	ctrls->saturation = v4l2_ctrl_new_std(handler, ops, V4L2_CID_SATURATION,
			0, 0x7fffffff, 1, 128);
	ctrls->brightness = v4l2_ctrl_new_std(handler, ops, V4L2_CID_BRIGHTNESS,
			0, 0x7fffffff, 1, 128);
	ctrls->contrast = v4l2_ctrl_new_std(handler, ops, V4L2_CID_CONTRAST,
			0, 0x7fffffff, 1, 128);

	ctrls->sharpness = v4l2_ctrl_new_std(handler, ops, V4L2_CID_SHARPNESS,
			0, 0x7fffffff, 1, 128);

	ctrls->aefwb_lock = v4l2_ctrl_new_std(handler, ops,
			V4L2_CID_3A_LOCK, 0, 0x7, 0, 0);

	/* init the ctrls of isp modules */
	ctrls->sinter = v4l2_ctrl_new_custom(handler, &sinter_ctrl_bool, NULL);
	ctrls->fog = v4l2_ctrl_new_custom(handler, &fog_ctrl_menu, NULL);
	ctrls->isp_process = v4l2_ctrl_new_custom(handler, &ispprocess_ctrl_bool, NULL);
	ctrls->freeze_fw = v4l2_ctrl_new_custom(handler, &ispfreeze_ctrl_bool, NULL);
	ctrls->black_level = v4l2_ctrl_new_custom(handler, &blacklevel_ctrl_bool, NULL);
	ctrls->lens_shad = v4l2_ctrl_new_custom(handler, &shading_ctrl_bool, NULL);
	ctrls->static_dp = v4l2_ctrl_new_custom(handler, &sdp_ctrl_bool, NULL);
	ctrls->dynamic_dp = v4l2_ctrl_new_custom(handler, &ddp_ctrl_bool, NULL);
	ctrls->green_eq = v4l2_ctrl_new_custom(handler, &ge_ctrl_bool, NULL);
	ctrls->raw_drc = v4l2_ctrl_new_custom(handler, &drc_ctrl_menu, NULL);
	ctrls->test_pattern = v4l2_ctrl_new_custom(handler, &test_pattern_ctrl_menu, NULL);

	ctrls->resolution = v4l2_ctrl_new_custom(handler, &resolution_ctrl_menu, NULL);
	ctrls->temper = v4l2_ctrl_new_custom(handler, &temper_ctrl_menu, NULL);
	ctrls->wdr_lut = v4l2_ctrl_new_custom(handler, &wdr_lut_ctrl_bool, NULL);
	ctrls->wdr = v4l2_ctrl_new_custom(handler, &wdr_ctrl_bool, NULL);

	if (handler->error) {
		goto handler_error;
	}

	v4l2_ctrl_auto_cluster(2, &ctrls->wb_mode,
			V4L2_WHITE_BALANCE_MANUAL, false);

	v4l2_ctrl_auto_cluster(4, &ctrls->exp_mode,
			V4L2_EXPOSURE_MANUAL, true);

	v4l2_ctrl_cluster(2, &ctrls->af_mode);

	v4l2_ctrl_cluster(2, &ctrls->dynamic_dp);

	memcpy(vfd, &image_tuning_vdev, sizeof(image_tuning_vdev));
	vfd->lock = &tuning->mlock;
	vfd->v4l2_dev = v4l2_dev;
	/* vfd->debug = V4L2_DEBUG_IOCTL | V4L2_DEBUG_IOCTL_ARG; */
	vfd->ctrl_handler = handler;

#ifdef TX_ISP_T20_K7
	vfd->device_caps = V4L2_CAP_VIDEO_CAPTURE | V4L2_CAP_STREAMING;
#else
	set_bit(V4L2_FL_USE_FH_PRIO, &(vfd->flags)); // add lately
#endif

	tuning->video = vfd;
	/* The node is live once registered: open() must find its state. */
	video_set_drvdata(vfd, tuning);
	atomic_set(&tuning->state, TX_ISP_STATE_STOP);

	ret = video_register_device(vfd, VFL_TYPE_GRABBER, -1);
	if (ret < 0) {
		v4l2_err(v4l2_dev,"Failed to register video device\n");
		goto failed_register;
	}

	return vfd;

failed_register:
	v4l2_ctrl_handler_free(handler);
handler_error:
	video_device_release(vfd);
failed_video_alloc:
	vfree(tuning);
	return NULL;
}

void tx_isp_image_tuning_device_release(struct video_device *vfd)
{
	image_tuning_vdrv_t *tuning;

	if (!vfd)
		return;
	tuning = video_get_drvdata(vfd);
	/*
	 * Unregister first so no new ioctl can reach the handler, then free the
	 * controls and the driver state the SDK leaked on every rmmod.  The
	 * module cannot be unloaded while the node is open (fops owner), so
	 * nothing else references tuning here.
	 */
	video_unregister_device(vfd);
	v4l2_ctrl_handler_free(&tuning->ctrls.handler);
	vfree(tuning);
}

int isp_core_ops_g_ctrl(struct v4l2_subdev *sd, struct v4l2_control *ctrl)
{
	struct tx_isp_core_device *core = sd_to_tx_isp_core_device(sd);
	struct tx_isp_sensor_attribute *attr;
	unsigned short line_us;
	int ret;

	ret = isp_core_ops_g_ctrl_vendor(sd, ctrl);
	if (ret)
		return ret;

	if (ctrl->id != IMAGE_TUNING_CID_EXPR_ATTR)
		return ret;

	attr = core->vin.attr;
	if (attr && attr->one_line_expr_in_us == 0) {
		line_us = t20_core_fallback_one_line_expr_in_us(core);
		if (line_us) {
			union isp_core_expr_attr __user *uattr =
				(union isp_core_expr_attr __user *)ctrl->value;

			if (copy_to_user(&uattr->g_attr.one_line_expr_in_us,
					  &line_us, sizeof(line_us)))
				return -EFAULT;
		}
	}
	return ret;
}
