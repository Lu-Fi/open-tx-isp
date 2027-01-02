/* Origin: the ISP core of the Ingenic SDK (tx-isp-core.c, tx-isp-core-tuning.c), cut into themes, changed for this driver. */
/* ISP core of the SDK of the T10 / T20: saturation, colour effect, scene, colour space commands */
#include "int.h"

static inline int scene_value_v4l2_to_apical(int val)
{
	int ret = 0;
	switch(val){
	case V4L2_SCENE_MODE_NONE:
		ret = AUTO;
		break;
	case V4L2_SCENE_MODE_BEACH_SNOW:
		ret = BEACH_SNOW;
		break;
	case V4L2_SCENE_MODE_CANDLE_LIGHT:
		ret = CANDLE;
		break;
	case V4L2_SCENE_MODE_DAWN_DUSK:
		ret = DAWN;
		break;
	case V4L2_SCENE_MODE_FIREWORKS:
		ret = FIREWORKS;
		break;
	case V4L2_SCENE_MODE_LANDSCAPE:
		ret = LANDSCAPE;
		break;
	case V4L2_SCENE_MODE_NIGHT:
		ret = NIGHT;
		break;
	case V4L2_SCENE_MODE_PARTY_INDOOR:
		ret = INDOOR;
		break;
	case V4L2_SCENE_MODE_PORTRAIT:
		ret = PORTRAIT;
		break;
	case V4L2_SCENE_MODE_SPORTS:
		ret = MOTION;
		break;
	case V4L2_SCENE_MODE_SUNSET:
		ret = SUNSET;
		break;
	case V4L2_SCENE_MODE_TEXT:
		ret = TEXT;
		break;
	case V4L2_SCENE_MODE_TEXT + 1:
		ret = NIGHT_PORTRAIT;
		break;
	default:
		ret = -EINVAL;
		break;
	}
	return ret;
}

T20_CORE_FN int apical_isp_scene_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	image_tuning_vdrv_t *tuning = video_get_drvdata(core->tun);
	int scene = scene_value_v4l2_to_apical(tuning->ctrls.scene->val);
	int current_scene = AUTO;	/* what the firmware runs, AUTO after its start */
	int reason = 0;

	/*
	 * Beyond vendor: the stock driver ignores this control, so SetSceneMode
	 * was a no-op on T10/T20; here it runs the firmware scene presets
	 * (AE/AWB range, max integration time, saturation, sharpening).
	 * LANDSCAPE has no firmware preset (EINVAL).
	 *
	 * open() sets every control once.  Scene NONE must do nothing there:
	 * its preset replaces the white balance range of the IQ bin by
	 * 2100..10000 K (openimp #2740).
	 */
	if (scene < 0)
		return -EINVAL;
	apical_command(TSCENE_MODES, SCENE_MODE_ID, 0, COMMAND_GET, &current_scene);
	if (scene == AUTO && current_scene == AUTO)
		return ISP_SUCCESS;
	if (apical_command(TSCENE_MODES, SCENE_MODE_ID, scene, COMMAND_SET, &reason) != ISP_SUCCESS)
		return -EINVAL;
	return ISP_SUCCESS;
}

static inline int colorfx_value_v4l2_to_apical(int val)
{
	int ret = 0;
	switch(val){
	case V4L2_COLORFX_NONE:
		ret = NORMAL;
		break;
	case V4L2_COLORFX_BW:
		ret = BLACK_AND_WHITE;
		break;
	case V4L2_COLORFX_SEPIA:
		ret = SEPIA;
		break;
	case V4L2_COLORFX_NEGATIVE:
		ret = NEGATIVE;
		break;
	case V4L2_COLORFX_VIVID:
		ret = VIVID;
		break;
	default:
		ret = -EINVAL;
		break;
	}
	return ret;
}

T20_CORE_FN int apical_isp_colorfx_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	apical_api_control_t api;
	unsigned char status = 0;
	int reason = 0;
	int ret = ISP_SUCCESS;

	api.type = TSCENE_MODES;
	api.dir = COMMAND_SET;
	api.id = COLOR_MODE_ID;
	api.value = colorfx_value_v4l2_to_apical(tuning->ctrls.colorfx->val);
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	return ret;
}
static DEFINE_MUTEX(t2x_csc_mutex);
static int t2x_csc_active;
static uint32_t t2x_csc_mode;
static uint16_t t2x_csc_lut[12];
static uint16_t t2x_csc_clip[4];	/* Y min, Y max, UV min, UV max */

static int t2x_csc_is_night(struct tx_isp_core_device *core)
{
	image_tuning_vdrv_t *tuning = video_get_drvdata(core->tun);

	return tuning->ctrls.daynight != ISP_CORE_RUNING_MODE_DAY_MODE;
}

static void t2x_csc_write_clip(const uint16_t *clip, int night)
{
#if TX_ISP_EXIST_FR_CHANNEL
	apical_isp_fr_cs_conv_clip_min_y_write(clip[0]);
	apical_isp_fr_cs_conv_clip_max_y_write(clip[1]);
#endif
	apical_isp_ds1_cs_conv_clip_min_y_write(clip[0]);
	apical_isp_ds1_cs_conv_clip_max_y_write(clip[1]);
#if TX_ISP_EXIST_DS2_CHANNEL
	apical_isp_ds2_cs_conv_clip_min_y_write(clip[0]);
	apical_isp_ds2_cs_conv_clip_max_y_write(clip[1]);
#endif
	if (night)
		return;
#if TX_ISP_EXIST_FR_CHANNEL
	apical_isp_fr_cs_conv_clip_min_uv_write(clip[2]);
	apical_isp_fr_cs_conv_clip_max_uv_write(clip[3]);
#endif
	apical_isp_ds1_cs_conv_clip_min_uv_write(clip[2]);
	apical_isp_ds1_cs_conv_clip_max_uv_write(clip[3]);
#if TX_ISP_EXIST_DS2_CHANNEL
	apical_isp_ds2_cs_conv_clip_min_uv_write(clip[2]);
	apical_isp_ds2_cs_conv_clip_max_uv_write(clip[3]);
#endif
}

/* Recompute the YUV matrix from the table: re-set the current saturation. */
static void t2x_csc_refresh_matrix(void)
{
	int sat = 0, reason = 0;

	if (apical_command(TSCENE_MODES, SATURATION_STRENGTH_ID, 0,
			   COMMAND_GET, &sat) != ISP_SUCCESS)
		return;
	apical_command(TSCENE_MODES, SATURATION_STRENGTH_ID, sat & 0xff,
		       COMMAND_SET, &reason);
}

/* caller holds t2x_csc_mutex */
static int t2x_csc_program(struct tx_isp_core_device *core)
{
	int ret = 0;

	apical_api_calibration(CALIBRATION_RGB2YUV_CONVERSION, COMMAND_SET,
			       t2x_csc_lut, sizeof(t2x_csc_lut), &ret);
	if (ret)
		return -EIO;
	t2x_csc_write_clip(t2x_csc_clip, t2x_csc_is_night(core));
	t2x_csc_refresh_matrix();
	return 0;
}

/* After a day/night (IQ bank) reload. */
T20_CORE_FN void t2x_csc_reapply(struct tx_isp_core_device *core)
{
	mutex_lock(&t2x_csc_mutex);
	if (t2x_csc_active && t2x_csc_program(core))
		printk(KERN_WARNING "%s: CSC preset %u not re-applied\n",
		       __func__, t2x_csc_mode);
	mutex_unlock(&t2x_csc_mutex);
}

static int t2x_csc_ready(struct tx_isp_core_device *core)
{
	if (core->vin.mbus.code == V4L2_MBUS_FMT_YUYV8_1X16)
		return -EPERM;	/* YUV sensor: cs_conv is not in the path */
	if (!core->tun || !t20_fw_context_ready())
		return -EBUSY;
	return 0;
}

T20_CORE_FN int t2x_csc_s_ctrl(struct tx_isp_core_device *core,
			  struct v4l2_control *ctrl)
{
	uint32_t attr[TX_ISP_CSC_ATTR_WORDS];
	int32_t p[TX_ISP_CSC_WORDS];
	uint16_t lut[12], clip[4], old_lut[12], old_clip[4];
	int old_active, ret;

	if (copy_from_user(attr, (const void __user *)ctrl->value, sizeof(attr)))
		return -EFAULT;
	ret = tx_isp_csc_check(attr);
	if (ret)
		return ret;
	ret = t2x_csc_ready(core);
	if (ret)
		return ret;
	tx_isp_csc_params(attr, p);
	tx_isp_csc_to_apical(p, lut, clip);

	mutex_lock(&t2x_csc_mutex);
	old_active = t2x_csc_active;
	memcpy(old_lut, t2x_csc_lut, sizeof(old_lut));
	memcpy(old_clip, t2x_csc_clip, sizeof(old_clip));
	memcpy(t2x_csc_lut, lut, sizeof(lut));
	memcpy(t2x_csc_clip, clip, sizeof(clip));
	t2x_csc_active = 1;
	ret = t2x_csc_program(core);
	if (ret) {
		/* table rejected: nothing was written, keep the old state */
		t2x_csc_active = old_active;
		memcpy(t2x_csc_lut, old_lut, sizeof(old_lut));
		memcpy(t2x_csc_clip, old_clip, sizeof(old_clip));
	} else {
		t2x_csc_mode = attr[0];
	}
	mutex_unlock(&t2x_csc_mutex);
	return ret;
}

T20_CORE_FN int t2x_csc_g_ctrl(struct tx_isp_core_device *core,
			  struct v4l2_control *ctrl)
{
	uint32_t attr[TX_ISP_CSC_ATTR_WORDS];
	uint16_t lut[12], clip[4];
	int ret = 0;

	ret = t2x_csc_ready(core);
	if (ret)
		return ret;
	mutex_lock(&t2x_csc_mutex);
	/* what is in effect: the firmware table and the day clip */
	apical_api_calibration(CALIBRATION_RGB2YUV_CONVERSION, COMMAND_GET,
			       lut, sizeof(lut), &ret);
	if (t2x_csc_active) {
		memcpy(clip, t2x_csc_clip, sizeof(clip));
	} else {
		clip[0] = apical_isp_ds1_cs_conv_clip_min_y_read();
		clip[1] = apical_isp_ds1_cs_conv_clip_max_y_read();
		clip[2] = 0;		/* stock day UV range */
		clip[3] = 1023;
	}
	mutex_unlock(&t2x_csc_mutex);
	if (ret)
		return -EIO;
	tx_isp_csc_from_apical(lut, clip, attr);
	if (copy_to_user((void __user *)ctrl->value, attr, sizeof(attr)))
		return -EFAULT;
	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_sat_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	TXispPrivParamManage *param = core->param;
	struct v4l2_mbus_framefmt *mbus = &core->vin.mbus;
	apical_api_control_t api;
	unsigned char status = 0;
	int reason = 0;
	unsigned int value = 128;
	unsigned int mid_node = 128;
	int ret = ISP_SUCCESS;

	if(mbus->code == V4L2_MBUS_FMT_YUYV8_1X16){
		return ret;
	}
	/* the original value */
	value = tuning->ctrls.saturation->val & 0xff;
	if(param == NULL)
		goto set_saturation_val;

	if(tuning->ctrls.daynight == ISP_CORE_RUNING_MODE_DAY_MODE){
		mid_node = param->customer[TX_ISP_PRIV_PARAM_DAY_MODE].saturation;
	}else{
		mid_node = param->customer[TX_ISP_PRIV_PARAM_NIGHT_MODE].saturation;
	}

	/* the amended value */
	value = t20_tune_around(value, mid_node);

set_saturation_val:
	api.type = TSCENE_MODES;
	api.dir = COMMAND_SET;
	api.id = SATURATION_STRENGTH_ID;
	api.value = value;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	return ret;
}
