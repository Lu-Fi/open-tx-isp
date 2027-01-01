/* ISP core of the SDK of the T10 / T20: DRC, WDR, gamma, contrast, brightness, anti fog, highlight commands */
#include "tx_isp_t20_core_int.h"

extern int t20_antifog_request(uint32_t level);
void t20_gamma_plus_fix(void);
extern uint32_t t20_defog_floor;

/* Reserved-memory shortfall: log once per module load, never per frame.
 * need: bytes this feature wants; have: ispmem bytes left for it;
 * total: ispmem size that would make it fit. */
T20_CORE_FN void tuning_ispmem_shortfall(const char *what, unsigned int w, unsigned int h,
				    unsigned long need, unsigned long have, unsigned long total)
{
	static unsigned int warned;
	unsigned int bit = what[0] == 't' ? 1 : 2;
	unsigned long cur = ispmem_base != -1 ? ispmem_size : 0;

	if (warned & bit)
		return;
	warned |= bit;
	printk(KERN_WARNING "tx-isp: ispmem %lu KB too small for %s at %ux%u "
	       "(need %lu KB, %lu KB available) - %s disabled; set ispmem >= %lu KB "
	       "(ispmem=%luM, missing %lu KB)\n",
	       cur >> 10, what, w, h, need >> 10, have >> 10, what, total >> 10,
	       (total + (1 << 20) - 1) >> 20, total > cur ? (total - cur) >> 10 : 0);
}

T20_CORE_FN int apical_isp_drc_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct v4l2_ctrl *drc = tuning->ctrls.raw_drc;
	struct isp_core_drc_attr *attr = &tuning->ctrls.drc_attr;
	ISP_CORE_MODE_DN_E dn = tuning->ctrls.daynight;
	LookupTable** table = NULL;
	TXispPrivParamManage *param = core->param;
	apical_api_control_t api;
	unsigned char status = ISP_SUCCESS;
	int reason = 0;
	int ret = ISP_SUCCESS;

	if(drc->is_new){
/*
		api.type = TALGORITHMS;
		api.dir = COMMAND_SET;
		api.id = IRIDIX_MODE_ID;
		api.value = rawdrc_value_v4l2_to_apical(drc->val);
*/
		stab.global_manual_iridix = drc->val == ISPMODULE_DRC_MANUAL ? 1 : 0;

		if(param == NULL)
			goto set_drc_val;

		if(dn == ISP_CORE_RUNING_MODE_DAY_MODE)
			table = param->isp_param[TX_ISP_PRIV_PARAM_DAY_MODE].calibrations;
		else
			table = param->isp_param[TX_ISP_PRIV_PARAM_NIGHT_MODE].calibrations;
		if(drc->val == ISPMODULE_DRC_MANUAL){
			stab.global_minimum_iridix_strength = 0;
			stab.global_maximum_iridix_strength = 255;
		}else{
			api.type = TIMAGE;
			api.dir = COMMAND_GET;
			api.id = WDR_MODE_ID;
			api.value = -1;
			status = apical_command(api.type, api.id, api.value, api.dir, &reason);
			if(status != ISP_SUCCESS) {
				ISP_PRINT(ISP_WARNING_LEVEL,"Get WDR mode failure!reture value is %d,reason is %d\n",status,reason);
			}

			if (reason == IMAGE_WDR_MODE_LINEAR) {
				stab.global_maximum_iridix_strength = *(uint8_t *)(table[_CALIBRATION_IRIDIX_STRENGTH_MAXIMUM_LINEAR]->ptr);
			} else if (reason == IMAGE_WDR_MODE_FS_HDR) {
				stab.global_maximum_iridix_strength = *(uint8_t *)(table[_CALIBRATION_IRIDIX_STRENGTH_MAXIMUM_WDR]->ptr);
			} else {
				printk("No this mode! Iridix set failure!\n");
			}
			stab.global_minimum_iridix_strength = *(uint8_t *)(table[_CALIBRATION_IRIDIX_MIN_MAX_STR]->ptr);
			apical_isp_nr_reapply(table, GFP_KERNEL);
		}
set_drc_val:
		apical_isp_top_bypass_iridix_write((drc->val == 5)?1:0);
		attr->mode = drc->val;
	}
	return ret;
}

T20_CORE_FN int apical_isp_drc_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct isp_core_drc_attr *attr = &tuning->ctrls.drc_attr;
	apical_api_control_t api;
	unsigned char status = ISP_SUCCESS;
	int reason = 0;

	if (copy_from_user(attr, (const void __user *)control->value, sizeof(*attr)))
		return -EFAULT;
	api.type = TALGORITHMS;
	api.dir = COMMAND_SET;
	api.id = IRIDIX_STRENGTH_ID;
	api.value = attr->strength;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_drc_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct isp_core_drc_attr *attr = &tuning->ctrls.drc_attr;

	attr->strength = apical_isp_iridix_strength_read();
	attr->slope_max = apical_isp_iridix_slope_max_read();
	attr->slope_min = apical_isp_iridix_slope_min_read();
	attr->black_level = apical_isp_iridix_black_level_read();
	attr->white_level = apical_isp_iridix_white_level_read();
	if (copy_to_user((void __user*)control->value, (const void *)attr, sizeof(*attr)))
		return -EFAULT;

	return 0;
}

/* WDR module */
T20_CORE_FN int apical_isp_wdr_lut_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{

	/* enable the module mean that disable bypass function */
	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_wdr_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct apical_isp_contrl *contrl = &core->contrl;
	struct v4l2_ctrl *wdr = tuning->ctrls.wdr;
	apical_api_control_t api;
	unsigned char status = 0;
	int reason = 0;
	int ret = ISP_SUCCESS;

	if(tuning->wdr_paddr == 0){
		if (wdr->val != ISPCORE_MODULE_DISABLE) {
			unsigned long need = (unsigned long)core->vin.vi_max_width *
					     core->vin.vi_max_height * 4;
			unsigned long cur = ispmem_base != -1 ? ispmem_size : 0;
			unsigned long temper = tuning->temper_buffer_size;

			/* temper sits first in ispmem, WDR right behind it */
			tuning_ispmem_shortfall("WDR", core->vin.vi_max_width,
						core->vin.vi_max_height, need,
						cur > temper ? cur - temper : 0,
						2 * need);
		}
		return -EPERM;
	}

	api.type = TIMAGE;
	api.dir = COMMAND_SET;
	api.id = WDR_MODE_ID;
	if(wdr->val == ISPCORE_MODULE_DISABLE){
		api.value = IMAGE_WDR_MODE_LINEAR;
	}else{
		apical_isp_frame_stitch_frame_buffer_line_offset_write(contrl->inwidth * 4);
		api.value = IMAGE_WDR_MODE_FS_HDR;
	}
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	/* enable the moudle [WDR companded frontend lookup table] */
	apical_isp_top_bypass_gamma_fe_write(wdr->val?0:1);
	/* enable the module mean that disable bypass function */
	apical_isp_frame_stitch_frame_buffer_axi_port_enable_write(wdr->val?1:0);
	apical_isp_top_bypass_frame_stitch_write(wdr->val?0:1);
	/** if enable isp wdr, set 1; if enable sensor wdr, set 0 **/
	apical_isp_top_gamma_fe_position_write(wdr->val?1:0);
	apical_isp_input_port_field_mode_write(wdr->val?1:0);
	if(status != ISP_SUCCESS)
		ret = -ISP_ERROR;
	return ret;
}

T20_CORE_FN int apical_isp_wdr_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct isp_core_wdr_attr *attr = &tuning->ctrls.wdr_attr;

	if (copy_from_user(attr, (const void __user *)control->value, sizeof(*attr)))
		return -EFAULT;
	apical_isp_frame_stitch_short_thresh_write(attr->short_thresh);
	apical_isp_frame_stitch_long_thresh_write(attr->long_thresh);
	apical_isp_frame_stitch_exposure_ratio_write(attr->exp_ratio);
	apical_isp_frame_stitch_stitch_correct_write(attr->stitch_correct);
	apical_isp_frame_stitch_stitch_error_thresh_write(attr->stitch_err_thresh);
	apical_isp_frame_stitch_stitch_error_limit_write(attr->stitch_err_limit);
	apical_isp_frame_stitch_black_level_long_write(attr->black_level_long);
	apical_isp_frame_stitch_black_level_short_write(attr->black_level_short);
	apical_isp_frame_stitch_black_level_out_write(attr->black_level_out);
	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_antifog_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct v4l2_ctrl *fog = tuning->ctrls.fog;

	if (fog->val < 0 || fog->val > 3)
		return -EINVAL;
	return t20_antifog_request((uint32_t)fog->val);
}

/* user value 0..255 on a line through (0, 0), (128, mid), (255, just below 255) */
T20_CORE_FN unsigned int t20_tune_around(unsigned int value, unsigned int mid)
{
	if (value < 128)
		return value * mid / 128;
	return mid + (0xff - mid) * (value - 128) / 128;
}

T20_CORE_FN int apical_isp_bright_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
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
	value = tuning->ctrls.brightness->val & 0xff;

	if(param == NULL)
		goto set_bright_val;

	if(tuning->ctrls.daynight == ISP_CORE_RUNING_MODE_DAY_MODE){
		mid_node = param->customer[TX_ISP_PRIV_PARAM_DAY_MODE].brightness;
	}else{
		mid_node = param->customer[TX_ISP_PRIV_PARAM_NIGHT_MODE].brightness;
	}

	/* the amended value */
	value = t20_tune_around(value, mid_node);

set_bright_val:
	api.type = TSCENE_MODES;
	api.dir = COMMAND_SET;
	api.id = BRIGHTNESS_STRENGTH_ID;
	api.value = value;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	return ret;
}

/* The contrast of the IQ bin depends on the gain: nodes of {gain in 1x, mid value}, 0xff ends the list. */
static unsigned int t20_contrast_at_gain(unsigned char (*node)[2], unsigned int value, unsigned int gain_x32)
{
	unsigned int lo, hi, v_lo, v_hi;
	int i;

	if (node[0][0] == 0xff)
		return value;

	for (i = 0; i < CONTRAST_CURVES_MAXNUM; i++)
		if (node[i][0] == 0xff || (node[i][0] << 5) >= gain_x32)
			break;
	/* above the last node; #1956: stock reads behind the array when all ten are used */
	if (i == CONTRAST_CURVES_MAXNUM || node[i][0] == 0xff)
		return t20_tune_around(value, node[i - 1][1]);
	if (i == 0)
		return t20_tune_around(value, node[0][1]);

	lo = node[i - 1][0] << 5;
	hi = node[i][0] << 5;
	v_lo = t20_tune_around(value, node[i - 1][1]);
	v_hi = t20_tune_around(value, node[i][1]);
	return ((gain_x32 - lo) * v_hi + (hi - gain_x32) * v_lo) / (hi - lo);
}

T20_CORE_FN int apical_isp_contrast_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	image_tuning_vdrv_t *tuning = video_get_drvdata(core->tun);
	TXispPrivParamManage *param = core->param;
	unsigned int value = tuning->ctrls.contrast->val & 0xff;
	int reason = 0;

	if (core->vin.mbus.code == V4L2_MBUS_FMT_YUYV8_1X16)
		return ISP_SUCCESS;

	if (param) {
		int mode = tuning->ctrls.daynight == ISP_CORE_RUNING_MODE_DAY_MODE ?
			TX_ISP_PRIV_PARAM_DAY_MODE : TX_ISP_PRIV_PARAM_NIGHT_MODE;
		/* sum of the log2 gains (5 fraction bits) -> linear gain x 32 */
		unsigned int gain = math_exp2(stab.global_sensor_analog_gain + stab.global_sensor_digital_gain +
			stab.global_isp_digital_gain, 5, 5);

		value = t20_contrast_at_gain(param->customer[mode].contrast, value, gain);
	}

	apical_command(TSCENE_MODES, CONTRAST_STRENGTH_ID, value, COMMAND_SET, &reason);
	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_gamma_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	int ret = ISP_SUCCESS;
	struct isp_core_gamma_attr attr;
	int i = 0;

	memset(&attr, 0, sizeof(attr));

	/* The gamma LUT at 0x10400 reads back as zeros on the T20 (issue 121):
	 * report the curve from the linear gamma calibration table, which
	 * apical_isp_gamma_s_attr writes (COMMAND_SET) and the LUT is
	 * programmed from.  The register read stays as the fallback. */
	apical_api_calibration(CALIBRATION_GAMMA_LINEAR, COMMAND_GET, attr.gamma,
			       sizeof(attr.gamma), &ret);
	if (ret != ISP_SUCCESS) {
		ret = ISP_SUCCESS;
		for (i = 0; i < 129; i++) {
			attr.gamma[i] = APICAL_READ_32(0x10400+4*i);
		}
	}
	if (copy_to_user((void __user*)control->value, (const void *)&attr, sizeof(attr)))
		return -EFAULT;
	return ret;
}

T20_CORE_FN int apical_isp_gamma_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	int ret = ISP_SUCCESS;
	struct isp_core_gamma_attr attr;

	if (0 == control->value) {
		apical_api_calibration(CALIBRATION_GAMMA_LINEAR, COMMAND_GET, attr.gamma, sizeof(attr.gamma), &ret);
		if (ret != ISP_SUCCESS)
			goto err_get_def_gamma;
	} else {
		if (copy_from_user(&attr, (const void __user*)control->value, sizeof(attr)))
			return -EFAULT;
		t20_gamma_plus_fix();	/* openimp #1337 oimp_gamma_plus: a user curve stops the EV law */
	}
	apical_api_calibration(CALIBRATION_GAMMA_LINEAR, COMMAND_SET, attr.gamma, sizeof(attr.gamma), &ret);
	if (ret != ISP_SUCCESS)
		goto err_set_def_gamma;
	return ret;

err_set_def_gamma:
err_get_def_gamma:
	return ret;
}

T20_CORE_FN int apical_isp_hi_light_depress_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	unsigned char status = 0;
	int ret = 0;
	struct video_device *video = core->tun;
	TXispPrivParamManage *param = core->param;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct image_tuning_ctrls *ctrls = &(tuning->ctrls);
	int strength = control->value;

	struct v4l2_ctrl *wdr = tuning->ctrls.wdr;

	LookupTable** table = NULL;
	ISP_CORE_MODE_DN_E dn;
	unsigned int rows = 0;
	unsigned int cols = 0;
	unsigned int width = 0;
	unsigned int size = 0;
	void *data = 0;

	if(wdr->val == ISPCORE_MODULE_ENABLE){
		printk("err: wdr enabled\n");
		return -EBUSY;
	}

	dn = ctrls->daynight;
	if (NULL == param) {
		printk("err: param == NULL\n");
		return -ENODEV;
	}
	table = param->isp_param[dn].calibrations;

	rows = table[_CALIBRATION_AE_BALANCED_LINEAR]->rows;
	cols = table[_CALIBRATION_AE_BALANCED_LINEAR]->cols;
	width = table[_CALIBRATION_AE_BALANCED_LINEAR]->width;
	size = rows*cols*width;
	if (rows * cols < 3)	/* v[2] below */
		return -EINVAL;

	data = kzalloc(size, GFP_KERNEL);
	if(!data){
		printk("err: Failed to allocate isp table mem\n");
		return -ENOMEM;
	}
	memcpy(data, table[_CALIBRATION_AE_BALANCED_LINEAR]->ptr, size);
	if (1 == width) {
		uint8_t *v = data;
		v[2] = strength;
	} else if (2 == width) {
		uint16_t *v = data;
		v[2] = strength;
	} else if (4 == width) {
		uint32_t *v = data;
		v[2] = strength;
	} else {
		printk("err: %s(%d),format error !\n", __func__, __LINE__);
		kfree(data);
		return -EINVAL;
	}

	status = apical_api_calibration(CALIBRATION_AE_BALANCED_LINEAR, COMMAND_SET, data, size, &ret);
	if (0 != ret) {
		kfree(data);
		printk("err: %s,%d, status = %d, ret = %d\n", __func__, __LINE__, status, ret);
		return -EIO;
	}
	kfree(data);

	return 0;
}

T20_CORE_FN int apical_isp_hi_light_depress_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	unsigned char status = 0;
	struct video_device *video = core->tun;
	TXispPrivParamManage *param = core->param;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct image_tuning_ctrls *ctrls = &(tuning->ctrls);
	int ret = 0;

	struct v4l2_ctrl *wdr = tuning->ctrls.wdr;

	LookupTable** table = NULL;
	ISP_CORE_MODE_DN_E dn;
	unsigned int rows = 0;
	unsigned int cols = 0;
	unsigned int width = 0;
	unsigned int size = 0;
	void *data = 0;

	if(wdr->val == ISPCORE_MODULE_ENABLE){
		printk("err: wdr enabled\n");
		return -EBUSY;
	}

	dn = ctrls->daynight;
	if (NULL == param) {
		printk("err: param == NULL\n");
		return -ENODEV;
	}
	table = param->isp_param[dn].calibrations;

	rows = table[_CALIBRATION_AE_BALANCED_LINEAR]->rows;
	cols = table[_CALIBRATION_AE_BALANCED_LINEAR]->cols;
	width = table[_CALIBRATION_AE_BALANCED_LINEAR]->width;
	size = rows*cols*width;
	if (rows * cols < 3)	/* v[2] below */
		return -EINVAL;

	data = kzalloc(size, GFP_KERNEL);
	if(!data){
		printk("err: Failed to allocate isp table mem\n");
		return -ENOMEM;
	}

	status = apical_api_calibration(CALIBRATION_AE_BALANCED_LINEAR, COMMAND_GET, data, size, &ret);
	if (0 != ret)
		printk("err: %s,%d, status = %d, ret = %d\n", __func__, __LINE__, status, ret);

	if (1 == width) {
		uint8_t *v = data;
		control->value = v[2];
	} else if (2 == width) {
		uint16_t *v = data;
		control->value = v[2];
	} else if (4 == width) {
		uint32_t *v = data;
		control->value = v[2];
	} else {
		printk("err: %s(%d),format error !\n", __func__, __LINE__);
		kfree(data);
		return -EINVAL;
	}
	kfree(data);

	return 0;
}

/* 0..128 off, 129..255 lower bound for the auto Iridix strength */
T20_CORE_FN void t2x_defog_apply(uint32_t v)
{
	t20_defog_floor = v > 128 ? v : 0;
}
