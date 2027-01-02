/* Origin: the ISP core of the Ingenic SDK (tx-isp-core.c, tx-isp-core-tuning.c), cut into themes, changed for this driver. */
/* ISP core of the SDK of the T10 / T20: focus commands */
#include "int.h"

static inline int af_status_apical_to_v4l2(unsigned int val)
{
	int ret = ISP_SUCCESS;
	switch(val){
	case AF_NOT_FOCUSED:
		ret = V4L2_AUTO_FOCUS_STATUS_IDLE;
		break;
	case AF_SUCCESS:
	case AF_LOCKED:
		ret = V4L2_AUTO_FOCUS_STATUS_REACHED;
		break;
	case AF_FAIL:
		ret = V4L2_AUTO_FOCUS_STATUS_FAILED;
		break;
	case AF_RUNNING:
		ret = V4L2_AUTO_FOCUS_STATUS_BUSY;
		break;
	default:
		ret = -ISP_ERROR;
		break;
	}
	return ret;
}

T20_CORE_FN int apical_isp_af_g_status(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct v4l2_ctrl *af_status = tuning->ctrls.af_status;
	apical_api_control_t api;
	unsigned char status = 0;
	unsigned int ret_value = 0;
	int ret = ISP_SUCCESS;

	api.type = TALGORITHMS;
	api.dir = COMMAND_GET;
	api.id = AF_STATUS_ID;
	api.value = 0;
	status = apical_command(api.type, api.id, api.value, api.dir, &ret_value);
	af_status->val = af_status_apical_to_v4l2(ret_value);
	return ret;
}

T20_CORE_FN int apical_isp_af_hist_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_af_sta_info info;

	memset(&info, 0, sizeof(info));

	info.af_stat.af_metrics = apical_isp_metering_af_metrics_read();
	info.af_stat.af_metrics_alt = apical_isp_metering_af_metrics_alt_read();
	info.af_stat.af_thresh_read = apical_isp_metering_af_threshold_read_read();
	info.af_stat.af_intensity_read = apical_isp_metering_af_intensity_read_read();
	info.af_stat.af_intensity_zone = apical_isp_metering_af_intensity_zone_read_read();
	info.af_stat.af_total_pixels = apical_isp_metering_total_pixels_read();
	info.af_stat.af_counted_pixels = apical_isp_metering_counted_pixels_read();

	info.af_metrics_shift = apical_isp_metering_af_metrics_shift_read();
	info.af_thresh = apical_isp_metering_af_threshold_write_read();
	info.af_thresh_alt = apical_isp_metering_af_threshold_alt_write_read();
	info.af_stat_nodeh = apical_isp_metering_af_nodes_used_horiz_read();
	info.af_stat_nodev = apical_isp_metering_af_nodes_used_vert_read();
	info.af_np_offset = apical_isp_metering_af_np_offset_read();
	info.af_intensity_mode = apical_isp_metering_af_intensity_norm_mode_read();
	info.af_skipx = apical_isp_metering_skip_x_read();
	info.af_offsetx = apical_isp_metering_offset_x_read();
	info.af_skipy = apical_isp_metering_skip_y_read();
	info.af_offsety = apical_isp_metering_offset_y_read();
	info.af_scale_top = apical_isp_metering_scale_top_read();
	info.af_scale_bottom = apical_isp_metering_scale_bottom_read();

	if (copy_to_user((void __user*)control->value, &info, sizeof(info)))
		return -EFAULT;

	return 0;
}

T20_CORE_FN int apical_isp_af_hist_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_af_sta_info info;
	if (copy_from_user(&info, (const void __user*)control->value, sizeof(info)))
		return -EFAULT;

	apical_isp_metering_af_metrics_shift_write(info.af_metrics_shift);
	apical_isp_metering_af_threshold_write_write(info.af_thresh);
	apical_isp_metering_af_threshold_alt_write_write(info.af_thresh_alt);
	apical_isp_metering_af_nodes_used_horiz_write(info.af_stat_nodeh);
	apical_isp_metering_af_nodes_used_vert_write(info.af_stat_nodev);
	apical_isp_metering_af_np_offset_write(info.af_np_offset);
	apical_isp_metering_af_intensity_norm_mode_write(info.af_intensity_mode);
	apical_isp_metering_skip_x_write(info.af_skipx);
	apical_isp_metering_offset_x_write(info.af_offsetx);
	apical_isp_metering_skip_y_write(info.af_skipy);
	apical_isp_metering_offset_y_write(info.af_offsety);
	apical_isp_metering_scale_top_write(info.af_scale_top);
	apical_isp_metering_scale_bottom_write(info.af_scale_bottom);

	return 0;
}
