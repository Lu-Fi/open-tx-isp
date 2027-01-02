/* Origin: the ISP core of the Ingenic SDK (tx-isp-core.c, tx-isp-core-tuning.c), cut into themes, changed for this driver. */
/* ISP core of the SDK of the T10 / T20: exposure commands: target, limits, flicker, histogram, weights, manual values */
#include "int.h"

#include "../sdk/tx-isp-expr-time.h"

T20_CORE_FN int apical_isp_ae_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	apical_api_control_t api;
	struct isp_core_ae_attr *attr = &tuning->ctrls.ae_attr;
	unsigned char status = 0;
	int reason = 0;

	api.type = TALGORITHMS;
	api.dir = COMMAND_GET;

	/* get exposure gain */
	api.id = AE_GAIN_ID;
	api.value = -1;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	attr->gain = reason;
	/* get exposure compensation */
	api.id = AE_COMPENSATION_ID;
	api.value = -1;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	attr->comp = reason;
	/* get exposure ROI */
	api.id = AE_ROI_ID;
	api.value = -1;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	attr->zone_sel.val = reason;
	if (copy_to_user((void __user *)control->value, (const void *)attr, sizeof(*attr)))
		return -EFAULT;
		return 0;
}

/* the format of return value is 8.8 */
T20_CORE_FN int apical_isp_g_totalgain(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	/* input format 27.5, output format 24.8 */
	unsigned int total_gain;
	total_gain =  stab.global_sensor_analog_gain  + stab.global_sensor_digital_gain + stab.global_isp_digital_gain;

	total_gain = math_exp2(total_gain, 5, 8);

	if (copy_to_user((void __user *)control->value, (const void *)&total_gain, sizeof(unsigned int)))
		return -EFAULT;
	return ISP_SUCCESS;
}

static inline int flicker_value_v4l2_to_apical(int val)
{
	int ret = 0;
	switch(val){
	case V4L2_CID_POWER_LINE_FREQUENCY_DISABLED:
		ret = 0;
		break;
	case V4L2_CID_POWER_LINE_FREQUENCY_50HZ:
		ret = 50;
		break;
	case V4L2_CID_POWER_LINE_FREQUENCY_60HZ:
		ret = 60;
		break;
	default:
		ret = -EINVAL;
		break;
	}
	return ret;
}

T20_CORE_FN int apical_isp_flicker_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	apical_api_control_t api;
	unsigned char status = 0;
	int reason = 0;
	int ret = ISP_SUCCESS;

	api.type = TALGORITHMS;
	api.dir = COMMAND_SET;
	api.id = ANTIFLICKER_MODE_ID;
	api.value = flicker_value_v4l2_to_apical(tuning->ctrls.flicker->val);
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	stab.global_antiflicker_enable = api.value ?1 :0;
	return ret;
}

T20_CORE_FN int apical_isp_ae_strategy_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	apical_api_control_t api;
	unsigned int reason = 0;
	unsigned int status = 0;

	api.type = TALGORITHMS;
	api.dir = COMMAND_GET;
	api.id = AE_SPLIT_PRESET_ID;
	api.value = -1;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);

	switch(reason){
	case AE_SPLIT_BALANCED:
		control->value = IMPISP_AE_STRATEGY_SPLIT_BALANCED;
		break;
	case AE_SPLIT_INTEGRATION_PRIORITY:
		control->value = IMPISP_AE_STRATEGY_SPLIT_INTEGRATION_PRIORITY;
		break;
	default:
		control->value = IMPISP_AE_STRATEGY_BUTT;
		break;
	}
	if(status != ISP_SUCCESS) {
		ISP_PRINT(ISP_WARNING_LEVEL,"Custom Get AE strategy failure!reture value is %d,reason is %d\n", status, reason);
	}
	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_ae_strategy_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	apical_api_control_t api;
	unsigned int reason = 0;
	unsigned int status = 0;
	int ret = ISP_SUCCESS;

	api.type = TALGORITHMS;
	api.id = AE_SPLIT_PRESET_ID;
	api.dir = COMMAND_SET;
	api.value = control->value ? AE_SPLIT_INTEGRATION_PRIORITY : AE_SPLIT_BALANCED;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);

	if(status != ISP_SUCCESS) {
		ISP_PRINT(ISP_WARNING_LEVEL,"Custom Set AE strategy failure!reture value is %d,reason is %d\n",status, reason);
	}
	return ret;
}

T20_CORE_FN int apical_isp_fps_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct isp_private_ioctl ioctl;
	struct tx_isp_notify_argument arg;
	apical_api_control_t api;
	unsigned char status = 0;
	int reason = 0;
	unsigned int fps = 0;
	if (copy_from_user(&fps, (const void __user *)control->value, sizeof(unsigned int)))
		return -EFAULT;
	/*
	 * #1952: fps = (numerator << 16) | denominator.  Every T10/T20 sensor
	 * driver starts with (fps >> 16) / (fps & 0xffff): a zero low word
	 * (e.g. 0x10000) was a divide trap in the kernel.
	 */
	if (!(fps >> 16) || !(fps & 0xffff))
		return -EINVAL;
	if(fps != core->vin.fps){
		ioctl.dir = TX_ISP_PRIVATE_IOCTL_SET;
		ioctl.cmd = TX_ISP_PRIVATE_IOCTL_SENSOR_FPS;
		ioctl.value = fps;

		arg.value = (int)&ioctl;
		tx_isp_sd_notify(tuning->parent, TX_ISP_NOTIFY_PRIVATE_IOCTL, &arg);
		api.type = TIMAGE;
		api.dir = COMMAND_SET;
		api.id = SENSOR_FPS_MODE_ID;
		api.value = FPS25;
		status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	}
	return 0;
}

T20_CORE_FN int apical_isp_fps_g_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	unsigned int fps = core->vin.fps;
	if (copy_to_user((void __user *)control->value, (const void *)&fps, sizeof(unsigned int)))
		return -EFAULT;

	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_ae_weight_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_weight_attr attr;
	unsigned int row,col;

	if (copy_from_user(&attr, (const void __user*)control->value, sizeof(attr)))
		return -EFAULT;

	for (row = 0; row < 15; row++){
		for (col = 0; col < 15; col++){
			apical_isp_zones_aexp_weight_write(row, col, (attr.weight[row][col]));
		}
	}

	return 0;
}

T20_CORE_FN int apical_isp_ae_weight_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_weight_attr attr;
	unsigned int row,col;

	memset(&attr, 0, sizeof(attr));

	for (row = 0; row < 15; row++){
		for (col = 0; col < 15; col++){
			attr.weight[row][col] = apical_isp_zones_aexp_weight_read(row,col);
		}
	}

	if (copy_to_user((void __user*)control->value, &attr, sizeof(attr)))
		return -EFAULT;

	return 0;
}

T20_CORE_FN int apical_isp_ae_hist_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_ae_sta_info info;

	memset(&info, 0, sizeof(info));

	info.ae_histhresh[0] = apical_isp_metering_hist_thresh_0_1_read();
	info.ae_histhresh[1] = apical_isp_metering_hist_thresh_1_2_read();
	info.ae_histhresh[2] = apical_isp_metering_hist_thresh_3_4_read();
	info.ae_histhresh[3] = apical_isp_metering_hist_thresh_4_5_read();

	info.ae_hist[0] = apical_isp_metering_hist_0_read();
	info.ae_hist[1] = apical_isp_metering_hist_1_read();
	info.ae_hist[3] = apical_isp_metering_hist_3_read();
	info.ae_hist[4] = apical_isp_metering_hist_4_read();
	info.ae_hist[2] = 0xffff - info.ae_hist[0] - info.ae_hist[1] - info.ae_hist[3] - info.ae_hist[4];

	info.ae_stat_nodeh = apical_isp_metering_aexp_nodes_used_horiz_read();
	info.ae_stat_nodev = apical_isp_metering_aexp_nodes_used_vert_read();

	if (copy_to_user((void __user*)control->value, &info, sizeof(info)))
		return -EFAULT;
	return 0;
}

T20_CORE_FN int apical_isp_ae_hist_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_ae_sta_info info;

	if (copy_from_user(&info, (const void __user*)control->value, sizeof(info)))
		return -EFAULT;

	apical_isp_metering_hist_thresh_0_1_write(info.ae_histhresh[0]);
	apical_isp_metering_hist_thresh_1_2_write(info.ae_histhresh[1]);
	apical_isp_metering_hist_thresh_3_4_write(info.ae_histhresh[2]);
	apical_isp_metering_hist_thresh_4_5_write(info.ae_histhresh[3]);

	apical_isp_metering_aexp_nodes_used_horiz_write(info.ae_stat_nodeh);
	apical_isp_metering_aexp_nodes_used_vert_write(info.ae_stat_nodev);

	return 0;
}

T20_CORE_FN int apical_isp_ae_comp_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	unsigned char status = 0;
	int reason = 0;

	apical_api_control_t api;
	api.type = TALGORITHMS;
	api.dir = COMMAND_SET;

	api.id = AE_COMPENSATION_ID;
	api.value = control->value;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		return -EIO;
	}

	return 0;
}

T20_CORE_FN int apical_isp_ae_comp_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	unsigned char status = 0;
	int reason = 0;
	apical_api_control_t api;
	api.type = TALGORITHMS;
	api.dir = COMMAND_GET;

	api.id = AE_COMPENSATION_ID;
	api.value = -1;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		return -EIO;
	}
	control->value = reason;

	return 0;
}

T20_CORE_FN int apical_isp_expr_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct tx_isp_sensor_attribute *attr = core->vin.attr;
	union isp_core_expr_attr expr_attr;
	apical_api_control_t api;
	int mode = 0;
	unsigned int integration_time = 0;

	unsigned char status = 0;
	int reason = 0;

	if (copy_from_user(&expr_attr, (const void __user*)control->value, sizeof(expr_attr)))
		return -EFAULT;

	if (expr_attr.s_attr.mode == ISP_CORE_EXPR_MODE_AUTO) {
		mode = 0;
	} else {
		mode = 1;
	}

	/* beyond the SDK: UNIT_LINE took no time (0 lines), UNIT_US needed
	 * attr->one_line_expr_in_us (0 on jxf23 and most T20 sensors);
	 * see tx-isp-expr-time.h */
	if (1 == mode && t20_expr_time_to_lines(expr_attr.s_attr.unit == ISP_CORE_EXPR_UNIT_US ?
						T20_EXPR_UNIT_US : T20_EXPR_UNIT_LINE,
						expr_attr.s_attr.time, attr->one_line_expr_in_us,
						attr->total_height, core->vin.fps, &integration_time)) {
		printk("err: %s,%d one_line_expr_in_us = %d \n", __func__, __LINE__, attr->one_line_expr_in_us);
		goto err_one_line_expr_in_us;
	}

	api.type = TSYSTEM;
	api.dir = COMMAND_SET;
	api.id = SYSTEM_MANUAL_INTEGRATION_TIME;
	api.value = mode;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		goto err_set_expr_mode;
	}

	if (mode) {
		api.type = TSYSTEM;
		api.dir = COMMAND_SET;
		api.id = SYSTEM_INTEGRATION_TIME;
		api.value = integration_time;
		status = apical_command(api.type, api.id, api.value, api.dir, &reason);
		if (status != ISP_SUCCESS) {
			printk("err: %s,%d apical_command err \n", __func__, __LINE__);
			goto err_set_integration_time;
		}
	}
	return 0;

err_set_integration_time:
err_set_expr_mode:
	return -EIO;
err_one_line_expr_in_us:
	return -EINVAL;
}

T20_CORE_FN int apical_isp_expr_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct tx_isp_sensor_attribute *attr = core->vin.attr;
	union isp_core_expr_attr expr_attr;
	apical_api_control_t api;
	int mode = 0;
	unsigned int integration_time = 0;

	unsigned char status = 0;
	int reason = 0;

	memset(&expr_attr, 0, sizeof(expr_attr));

	api.type = TSYSTEM;
	api.dir = COMMAND_GET;
	api.id = SYSTEM_MANUAL_INTEGRATION_TIME;
	api.value = mode;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		goto err_get_expr_mode;
	}
	mode = reason;

	api.type = TSYSTEM;
	api.dir = COMMAND_GET;
	api.id = SYSTEM_INTEGRATION_TIME;
	api.value = integration_time;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		goto err_get_integration_time;
	}
	integration_time = reason;

	expr_attr.g_attr.mode = (0 == mode)?ISP_CORE_EXPR_MODE_AUTO:ISP_CORE_EXPR_MODE_MANUAL;
	expr_attr.g_attr.integration_time = integration_time;
	expr_attr.g_attr.integration_time_min = attr->min_integration_time;
	expr_attr.g_attr.integration_time_max = attr->max_integration_time;
	expr_attr.g_attr.one_line_expr_in_us = attr->one_line_expr_in_us;

	if (copy_to_user((void __user*)control->value, &expr_attr, sizeof(expr_attr)))
		return -EFAULT;

	return 0;

err_get_integration_time:
err_get_expr_mode:
	return -EIO;
}

T20_CORE_FN int apical_isp_ae_g_roi(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	apical_api_control_t api;
	unsigned char status = 0;
	int reason = 0;

	api.type = TALGORITHMS;
	api.dir = COMMAND_GET;
	api.id = AE_ROI_ID;
	api.value = 0;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	control->value = reason;
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		return -EIO;
	}
	return 0;
}

T20_CORE_FN int apical_isp_ae_s_roi(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	apical_api_control_t api;
	unsigned char status = 0;
	int reason = 0;

	api.type = TALGORITHMS;
	api.dir = COMMAND_SET;
	api.id = AE_ROI_ID;
	api.value = control->value;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		return -EIO;
	}
	return 0;
}

T20_CORE_FN int apical_isp_max_again_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	unsigned char status = 0;
	int reason = 0;

	apical_api_control_t api;
	api.type = TSYSTEM;
	api.dir = COMMAND_SET;

	api.id = SYSTEM_MAX_SENSOR_ANALOG_GAIN;
	api.value = control->value;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		goto err_set_max_again_bgain;
	}

	return 0;
err_set_max_again_bgain:
	return 0;
}

T20_CORE_FN int apical_isp_max_again_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	unsigned char status = 0;
	int reason = 0;
	apical_api_control_t api;
	api.type = TSYSTEM;
	api.dir = COMMAND_GET;

	api.id = SYSTEM_MAX_SENSOR_ANALOG_GAIN;
	api.value = -1;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		goto err_get_max_again_bgain;
	}
	control->value = reason;

	return 0;
err_get_max_again_bgain:
	return 0;
}

T20_CORE_FN int apical_isp_max_dgain_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	unsigned char status = 0;
	int reason = 0;

	apical_api_control_t api;
	api.type = TSYSTEM;
	api.dir = COMMAND_SET;

	api.id = SYSTEM_MAX_ISP_DIGITAL_GAIN;
	api.value = control->value;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		goto err_set_max_dgain;
	}

	return 0;
err_set_max_dgain:
	return 0;
}

T20_CORE_FN int apical_isp_max_dgain_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	unsigned char status = 0;
	int reason = 0;
	apical_api_control_t api;
	api.type = TSYSTEM;
	api.dir = COMMAND_GET;

	api.id = SYSTEM_MAX_ISP_DIGITAL_GAIN;
	api.value = -1;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		goto err_get_max_dgain;
	}
	control->value = reason;

	return 0;
err_get_max_dgain:
	return 0;
}

T20_CORE_FN int apical_isp_ev_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_ev_attr ev_attr;
	apical_api_control_t api;

	unsigned char status = 0;
	int reason = 0;

	memset(&ev_attr, 0, sizeof(ev_attr));

	api.type = TSYSTEM;
	api.dir = COMMAND_GET;

	api.id = SYSTEM_MANUAL_EXPOSURE_TIME;
	api.value = -1;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		goto err_get_ev;
	}
	ev_attr.ev = reason;

	api.id = SYSTEM_SENSOR_ANALOG_GAIN;
	api.value = -1;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		goto err_get_again;
	}
	ev_attr.again = reason;

	api.id = SYSTEM_ISP_DIGITAL_GAIN;
	api.value = -1;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		goto err_get_dgain;
	}
	ev_attr.dgain = reason;

	api.type = TALGORITHMS;
	api.dir = COMMAND_GET;
	api.id = AE_EXPOSURE_ID;
	api.value = -1;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		goto err_get_expr;
	}
	ev_attr.expr_us = reason;

	api.type = CALIBRATION;
	api.id = EXPOSURE_LOG2_ID;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		goto err_get_ev_log2;
	}
	ev_attr.ev_log2 = reason;

	api.id = GAIN_LOG2_ID;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if (status != ISP_SUCCESS) {
		printk("err: %s,%d apical_command err \n", __func__, __LINE__);
		goto err_get_gain_log2;
	}
	ev_attr.gain_log2 = reason;

	if (copy_to_user((void __user*)control->value, &ev_attr, sizeof(ev_attr)))
		return -EFAULT;

	return 0;

err_get_dgain:
err_get_again:
err_get_expr:
err_get_ev:
err_get_ev_log2:
err_get_gain_log2:
	return -EIO;
}

/*
 * jxf23_t20 (and most other T20 sensors) never populate
 * attr->one_line_expr_in_us, so the vendor GetExpr handler always reports
 * line_us = 0 to userspace.  The sensor source isn't in this tree to patch
 * directly, so rename the vendor v4l2 entry point and wrap it: if the
 * active sensor left the field at 0, derive the line period from the
 * current timing instead (line time = 1e6 / (fps * vts) rounded to the
 * nearest us, t20_expr_fallback_line_us()) and patch just that field in
 * the copy already sent to userspace.  The setter (SetExpr MANUAL) divides
 * by the same integer line time (openimp #744), see tx-isp-expr-time.h.
 */
/* openimp #744: the same integer line time the setter divides by
 * (tx-isp-expr-time.h), so GetExpr lines x line_us round-trips exactly. */
T20_CORE_FN unsigned short t20_core_fallback_one_line_expr_in_us(struct tx_isp_core_device *core)
{
	struct tx_isp_sensor_attribute *attr = core->vin.attr;

	if (!attr)
		return 0;
	return (unsigned short)t20_expr_fallback_line_us(attr->total_height,
							 core->vin.fps);
}
