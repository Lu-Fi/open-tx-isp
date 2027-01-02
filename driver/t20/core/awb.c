/* Origin: the ISP core of the Ingenic SDK (tx-isp-core.c, tx-isp-core-tuning.c), cut into themes, changed for this driver. */
/* ISP core of the SDK of the T10 / T20: white balance commands: mode, gains, zone statistics, weights */
#include "int.h"

T20_CORE_FN int apical_isp_awb_cwf_g_shift(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	TXispPrivParamManage *param = core->param;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct image_tuning_ctrls *ctrls = &(tuning->ctrls);
	LookupTable** table = NULL;
	ISP_CORE_MODE_DN_E dn;
	uint16_t rgain = 0;
	uint16_t bgain = 0;

	dn = ctrls->daynight;
	if(param){
		table = param->isp_param[dn].calibrations;

		rgain = *(uint16_t *)(table[_CALIBRATION_LIGHT_SRC]->ptr);
		bgain = *((uint16_t *)(table[_CALIBRATION_LIGHT_SRC]->ptr) + 1);
		control->value = (rgain << 16) + bgain;
	}
	return 0;
}

T20_CORE_FN int apical_isp_awb_cwf_s_shift(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	TXispPrivParamManage *param = core->param;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct image_tuning_ctrls *ctrls = &(tuning->ctrls);
	LookupTable** table = NULL;
	ISP_CORE_MODE_DN_E dn;
	int ret = ISP_SUCCESS;

	dn = ctrls->daynight;
	if(param){
		table = param->isp_param[dn].calibrations;

		*(uint16_t *)(table[_CALIBRATION_LIGHT_SRC]->ptr) = control->value >> 16;
		*((uint16_t *)(table[_CALIBRATION_LIGHT_SRC]->ptr) + 1) = control->value & 0xffff;
		apical_api_calibration(CALIBRATION_LIGHT_SRC,COMMAND_SET, table[_CALIBRATION_LIGHT_SRC]->ptr,
				       table[_CALIBRATION_LIGHT_SRC]->rows * table[_CALIBRATION_LIGHT_SRC]->cols
				       * table[_CALIBRATION_LIGHT_SRC]->width, &ret);
	}
	return ret;
}

T20_CORE_FN int apical_isp_awb_hist_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_awb_sta_info info;

	memset(&info, 0, sizeof(info));

	info.awb_stat.r_gain = apical_isp_metering_awb_rg_read();
	info.awb_stat.b_gain = apical_isp_metering_awb_bg_read();
	info.awb_stat.awb_sum = apical_isp_metering_awb_sum_read();

	info.awb_stats_mode = apical_isp_metering_awb_stats_mode_read()?ISPCORE_AWB_STATS_CURRENT_MODE:ISPCORE_AWB_STATS_LEGACY_MODE;
	info.awb_whitelevel = apical_isp_metering_white_level_awb_read();
	info.awb_blacklevel = apical_isp_metering_black_level_awb_read();
	info.cr_ref_max = apical_isp_metering_cr_ref_max_awb_read();
	info.cr_ref_min = apical_isp_metering_cr_ref_min_awb_read();
	info.cb_ref_max = apical_isp_metering_cb_ref_max_awb_read();
	info.cb_ref_min = apical_isp_metering_cb_ref_min_awb_read();
	info.awb_stat_nodeh = apical_isp_metering_awb_nodes_used_horiz_read();
	info.awb_stat_nodev = apical_isp_metering_awb_nodes_used_vert_read();
	/* info.cr_ref_high = apical_isp_metering_cr_ref_high_awb_read(); */
	/* info.cr_ref_low = apical_isp_metering_cr_ref_low_awb_read(); */
	/* info.cb_ref_high = apical_isp_metering_cb_ref_high_awb_read(); */
	/* info.cb_ref_low = apical_isp_metering_cb_ref_low_awb_read(); */

	if (copy_to_user((void __user*)control->value, &info, sizeof(info)))
		return -EFAULT;

	return 0;
}

T20_CORE_FN int apical_isp_awb_hist_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_awb_sta_info info;
	if (copy_from_user(&info, (const void __user*)control->value, sizeof(info)))
		return -EFAULT;

	apical_isp_metering_awb_stats_mode_write(info.awb_stats_mode?1:0);
	apical_isp_metering_white_level_awb_write(info.awb_whitelevel);
	apical_isp_metering_black_level_awb_write(info.awb_blacklevel);
	apical_isp_metering_cr_ref_max_awb_write(info.cr_ref_max);
	apical_isp_metering_cr_ref_min_awb_write(info.cr_ref_min);
	apical_isp_metering_cb_ref_max_awb_write(info.cb_ref_max);
	apical_isp_metering_cb_ref_min_awb_write(info.cb_ref_min);
	apical_isp_metering_awb_nodes_used_horiz_write(info.awb_stat_nodeh);
	apical_isp_metering_awb_nodes_used_vert_write(info.awb_stat_nodev);
	/* apical_isp_metering_cr_ref_high_awb_write(info.cr_ref_high); */
	/* apical_isp_metering_cr_ref_low_awb_write(info.cr_ref_low); */
	/* apical_isp_metering_cb_ref_high_awb_write(info.cb_ref_high); */
	/* apical_isp_metering_cb_ref_low_awb_write(info.cb_ref_low); */

	return 0;
}

T20_CORE_FN int apical_isp_awb_weight_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_weight_attr attr;
	unsigned int row,col;

	if (copy_from_user(&attr, (const void __user*)control->value, sizeof(attr)))
		return -EFAULT;

	for (row = 0; row < 15; row++){
		for (col = 0; col < 15; col++){
			apical_isp_zones_awb_weight_write(row, col, (attr.weight[row][col]));
		}
	}

	return 0;
}

T20_CORE_FN int apical_isp_awb_weight_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_weight_attr attr;
	unsigned int row,col;

	memset(&attr, 0, sizeof(attr));

	for (row = 0; row < 15; row++){
		for (col = 0; col < 15; col++){
			attr.weight[row][col] = apical_isp_zones_awb_weight_read(row,col);
		}
	}

	if (copy_to_user((void __user*)control->value, &attr, sizeof(attr)))
		return -EFAULT;

	return 0;
}

static int isp_wb_mode_to_apical(enum isp_core_wb_mode mode)
{
	int apical_mode = -1;
	switch(mode) {
	case ISP_CORE_WB_MODE_AUTO:
		apical_mode = AWB_AUTO;
		break;
	case ISP_CORE_WB_MODE_MANUAL:
		apical_mode = AWB_MANUAL;
		break;
	case ISP_CORE_WB_MODE_DAY_LIGHT:
		apical_mode = AWB_DAY_LIGHT;
		break;
	case ISP_CORE_WB_MODE_CLOUDY:
		apical_mode = AWB_CLOUDY;
		break;
	case ISP_CORE_WB_MODE_INCANDESCENT:
		apical_mode = AWB_INCANDESCENT;
		break;
	case ISP_CORE_WB_MODE_FLOURESCENT:
		apical_mode = AWB_FLOURESCENT;
		break;
	case ISP_CORE_WB_MODE_TWILIGHT:
		apical_mode = AWB_TWILIGHT;
		break;
	case ISP_CORE_WB_MODE_SHADE:
		apical_mode = AWB_SHADE;
		break;
	case ISP_CORE_WB_MODE_WARM_FLOURESCENT:
		apical_mode = AWB_WARM_FLOURESCENT;
		break;
	default:
		break;
	}
	return apical_mode;
}

static int apical_wb_mode_to_isp(int apical_mode)
{
	int isp_mode = -1;
	switch(apical_mode) {
	case AWB_AUTO:
		isp_mode = ISP_CORE_WB_MODE_AUTO;
		break;
	case AWB_MANUAL:
		isp_mode = ISP_CORE_WB_MODE_MANUAL;
		break;
	case AWB_DAY_LIGHT:
		isp_mode = ISP_CORE_WB_MODE_DAY_LIGHT;
		break;
	case AWB_CLOUDY:
		isp_mode = ISP_CORE_WB_MODE_CLOUDY;
		break;
	case AWB_INCANDESCENT:
		isp_mode = ISP_CORE_WB_MODE_INCANDESCENT;
		break;
	case AWB_FLOURESCENT:
		isp_mode = ISP_CORE_WB_MODE_FLOURESCENT;
		break;
	case AWB_TWILIGHT:
		isp_mode = ISP_CORE_WB_MODE_TWILIGHT;
		break;
	case AWB_SHADE:
		isp_mode = ISP_CORE_WB_MODE_SHADE;
		break;
	case AWB_WARM_FLOURESCENT:
		isp_mode = ISP_CORE_WB_MODE_WARM_FLOURESCENT;
		break;
	default:
		break;
	}
	return isp_mode;
}

T20_CORE_FN int apical_isp_wb_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_wb_attr wb_attr;
	apical_api_control_t api;
	int apical_mode = 0;
	int manual = 0;

	unsigned char status = 0;
	int reason = 0;

	if (copy_from_user(&wb_attr, (const void __user*)control->value, sizeof(wb_attr)))
		return -EFAULT;

	apical_mode = isp_wb_mode_to_apical(wb_attr.mode);
	if (-1 == apical_mode) {
		printk("err: %s,%d mode = %d \n", __func__, __LINE__, wb_attr.mode);
		goto err_mode;
	}
	if (wb_attr.mode == ISP_CORE_WB_MODE_MANUAL) {
		manual = 1;
	} else {
		manual = 0;
	}
	api.type = TALGORITHMS;
	api.dir = COMMAND_SET;
	api.id = AWB_MODE_ID;
	api.value = apical_mode;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		goto err_set_wb_mode;
	}
	if (manual) {
		api.type = TSYSTEM;
		api.dir = COMMAND_SET;
		api.id = SYSTEM_AWB_RED_GAIN;
		api.value = wb_attr.rgain;
		status = apical_command(api.type, api.id, api.value, api.dir, &reason);
		if (status != ISP_SUCCESS) {
			printk("err: %s,%d apical_command err \n", __func__, __LINE__);
			goto err_set_wb_rgain;
		}
		api.type = TSYSTEM;
		api.dir = COMMAND_SET;
		api.id = SYSTEM_AWB_BLUE_GAIN;
		api.value = wb_attr.bgain;
		status = apical_command(api.type, api.id, api.value, api.dir, &reason);
		if (status != ISP_SUCCESS) {
			printk("err: %s,%d apical_command err \n", __func__, __LINE__);
			goto err_set_wb_bgain;
		}
	}
	return 0;

err_set_wb_bgain:
err_set_wb_rgain:
err_set_wb_mode:
	return -EIO;
err_mode:
	return -EINVAL;
}

T20_CORE_FN int apical_isp_wb_statis_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_wb_attr wb_attr;

	wb_attr.rgain = apical_isp_metering_awb_rg_read();
	wb_attr.bgain = apical_isp_metering_awb_bg_read();
	control->value = (wb_attr.rgain << 16) + wb_attr.bgain;
	return 0;
}

T20_CORE_FN int apical_isp_rgb_coefft_wb_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_rgb_coefft_wb_attr rgb_coefft_wb_attr;

	if (copy_from_user(&rgb_coefft_wb_attr, (const void __user*)control->value, sizeof(rgb_coefft_wb_attr)))
		return -EFAULT;
	apical_isp_matrix_rgb_coefft_wb_r_write(rgb_coefft_wb_attr.rgb_coefft_wb_r);
	apical_isp_matrix_rgb_coefft_wb_g_write(rgb_coefft_wb_attr.rgb_coefft_wb_g);
	apical_isp_matrix_rgb_coefft_wb_b_write(rgb_coefft_wb_attr.rgb_coefft_wb_b);
	return 0;
}

T20_CORE_FN int apical_isp_rgb_coefft_wb_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_rgb_coefft_wb_attr rgb_coefft_wb_attr;

	memset(&rgb_coefft_wb_attr, 0, sizeof(rgb_coefft_wb_attr));

	rgb_coefft_wb_attr.rgb_coefft_wb_r = apical_isp_matrix_rgb_coefft_wb_r_read();
	rgb_coefft_wb_attr.rgb_coefft_wb_g = apical_isp_matrix_rgb_coefft_wb_g_read();
	rgb_coefft_wb_attr.rgb_coefft_wb_b = apical_isp_matrix_rgb_coefft_wb_b_read();
	if (copy_to_user((void __user*)control->value, &rgb_coefft_wb_attr, sizeof(rgb_coefft_wb_attr)))
		return -EFAULT;
	return 0;
}

T20_CORE_FN int apical_isp_wb_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_wb_attr wb_attr;
	apical_api_control_t api;

	unsigned char status = 0;
	int reason = 0;
	int isp_mode = 0;

	memset(&wb_attr, 0, sizeof(wb_attr));

	api.type = TALGORITHMS;
	api.dir = COMMAND_GET;
	api.id = AWB_MODE_ID;
	api.value = -1;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		goto err_get_wb_mode;
	}
	isp_mode = apical_wb_mode_to_isp(reason);
	if (-1 == isp_mode) {
		printk("err: %s,%d isp wb mode :%d  \n", __func__, __LINE__, isp_mode);
		goto err_get_wb_mode;
	}
	wb_attr.mode = isp_mode;

	{
		api.type = TSYSTEM;
		api.dir = COMMAND_GET;
		api.id = SYSTEM_AWB_RED_GAIN;
		api.value = -1;
		status = apical_command(api.type, api.id, api.value, api.dir, &reason);
		if (status != ISP_SUCCESS) {
			printk("err: %s,%d apical_command err \n", __func__, __LINE__);
			goto err_get_wb_rgain;
		}
		wb_attr.rgain = reason;

		api.type = TSYSTEM;
		api.dir = COMMAND_GET;
		api.id = SYSTEM_AWB_BLUE_GAIN;
		api.value = -1;
		status = apical_command(api.type, api.id, api.value, api.dir, &reason);
		if (status != ISP_SUCCESS) {
			printk("err: %s,%d apical_command err \n", __func__, __LINE__);
			goto err_get_wb_bgain;
		}
		wb_attr.bgain = reason;
	}
	if (copy_to_user((void __user*)control->value, &wb_attr, sizeof(wb_attr)))
		return -EFAULT;

	return 0;

err_get_wb_bgain:
err_get_wb_rgain:
err_get_wb_mode:
	return -EIO;
}

/* the 15x15 AWB zone statistics of the last frame from the metering memory */
T20_CORE_FN int t2x_awb_zone_g_ctrl(struct v4l2_control *ctrl)
{
	struct tx_isp_t2x_awb_zone *zones;
	u32 i;
	int ret = 0;

	zones = kmalloc(sizeof(*zones) * TX_ISP_T2X_AWB_ZONES, GFP_KERNEL);
	if (!zones)
		return -ENOMEM;
	for (i = 0; i < TX_ISP_T2X_AWB_ZONES; i++)
		tx_isp_t2x_awb_zone_unpack(
			APICAL_READ_32(tx_isp_t2x_awb_zone_reg(i, 0)),
			APICAL_READ_32(tx_isp_t2x_awb_zone_reg(i, 1)),
			&zones[i]);
	if (copy_to_user((void __user *)ctrl->value, zones,
			 sizeof(*zones) * TX_ISP_T2X_AWB_ZONES))
		ret = -EFAULT;
	kfree(zones);
	return ret;
}
