/* Origin: the ISP core of the Ingenic SDK (tx-isp-core.c, tx-isp-core-tuning.c), cut into themes, changed for this driver. */
/* ISP core of the SDK of the T10 / T20: black level, lens shading, green balance, defect pixel commands */
#include "int.h"

T20_CORE_FN int apical_isp_blacklevel_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct v4l2_ctrl *bl = tuning->ctrls.black_level;

	apical_isp_top_bypass_sensor_offset_write(bl->val?0:1);
	return ISP_SUCCESS;
}

/* lens shading module */
T20_CORE_FN int apical_isp_lens_shad_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct v4l2_ctrl *shad = tuning->ctrls.lens_shad;

	apical_isp_mesh_shading_enable_write(shad->val);
	apical_isp_top_bypass_mesh_shading_write(shad->val?0:1);
	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_lens_shad_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct isp_core_shading_attr *attr = &tuning->ctrls.shad_attr;
	int i, base;

	if (copy_from_user(attr, (const void __user *)control->value, sizeof(*attr)))
		return -EFAULT;
	apical_isp_mesh_shading_mesh_alpha_mode_write(attr->mesh_mode);
	apical_isp_mesh_shading_mesh_scale_write(attr->mesh_scale);
	apical_isp_mesh_shading_mesh_page_r_write(attr->r_page);
	apical_isp_mesh_shading_mesh_page_g_write(attr->g_page);
	apical_isp_mesh_shading_mesh_page_b_write(attr->b_page);
	apical_isp_mesh_shading_mesh_alpha_bank_r_write(attr->mesh_alpha_bank_r);
	apical_isp_mesh_shading_mesh_alpha_bank_g_write(attr->mesh_alpha_bank_g);
	apical_isp_mesh_shading_mesh_alpha_bank_b_write(attr->mesh_alpha_bank_b);
	apical_isp_mesh_shading_mesh_alpha_r_write(attr->mesh_alpha_r);
	apical_isp_mesh_shading_mesh_alpha_g_write(attr->mesh_alpha_g);
	apical_isp_mesh_shading_mesh_alpha_b_write(attr->mesh_alpha_b);
	if(attr->update_page){
		base = 0x4000;
		for(i = 0; i < 1024; i++){
			APICAL_WRITE_32(base, attr->page0.regs[i]);
			base += 4;
		}
		for(i = 0; i < 1024; i++){
			APICAL_WRITE_32(base, attr->page1.regs[i]);
			base += 4;
		}
		for(i = 0; i < 1024; i++){
			APICAL_WRITE_32(base, attr->page2.regs[i]);
			base += 4;
		}
		apical_isp_mesh_shading_mesh_reload_write(1);
	}

	return ISP_SUCCESS;
}

/* Raw Frontend */
T20_CORE_FN int apical_isp_ge_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct isp_core_green_eq_attr *attr = &tuning->ctrls.ge_attr;

	if (copy_from_user(attr, (const void __user *)control->value, sizeof(*attr)))
		return -EFAULT;
	if(attr->mode){
		apical_isp_raw_frontend_ge_strength_write(attr->strength);
		apical_isp_raw_frontend_ge_threshold_write(attr->threshold);
		apical_isp_raw_frontend_ge_slope_write(attr->slope);
		apical_isp_raw_frontend_ge_sens_write(attr->sensitivity);
	}
	apical_isp_raw_frontend_ge_enable_write(attr->mode);
	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_dynamic_dp_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct v4l2_ctrl *ddp = tuning->ctrls.dynamic_dp;
	struct v4l2_ctrl *ge = tuning->ctrls.green_eq;
	unsigned char bypass_module = ddp->val | ge->val;

	if(ddp->is_new){
		apical_isp_raw_frontend_dp_enable_write(ddp->val);
	}

	if(ge->is_new){
		apical_isp_raw_frontend_ge_enable_write(ge->val);
	}

	apical_isp_top_bypass_raw_frontend_write(bypass_module?0:1);
	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_dynamic_dp_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct isp_core_dynamic_defect_pixel_attr *attr = &tuning->ctrls.ddp_attr;

	if (copy_from_user(attr, (const void __user *)control->value, sizeof(*attr)))
		return -EFAULT;
	if(attr->mode){
		apical_isp_raw_frontend_dark_disable_write(attr->dark_pixels);
		apical_isp_raw_frontend_bright_disable_write(attr->bright_pixels);
		apical_isp_raw_frontend_dp_threshold_write(attr->d_threshold);
		apical_isp_raw_frontend_dp_slope_write(attr->d_slope);
		apical_isp_raw_frontend_hpdev_threshold_write(attr->hpdev_thresh);
		apical_isp_raw_frontend_line_thresh_write(attr->line_thresh);
		apical_isp_raw_frontend_hp_blend_write(attr->hp_blend);
	}
	apical_isp_raw_frontend_dp_enable_write(attr->mode);

	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_static_dp_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct v4l2_ctrl *sdp = tuning->ctrls.static_dp;

	apical_isp_top_bypass_defect_pixel_write(sdp->val?0:1);
	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_static_dp_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct isp_core_static_defect_pixel_attr *attr = &tuning->ctrls.sdp_attr;

	if (copy_from_user(attr, (const void __user *)control->value, sizeof(*attr)))
		return -EFAULT;

	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_fc_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct isp_core_false_color_attr *attr = &tuning->ctrls.fc_attr;

	return ISP_SUCCESS;
	if (copy_from_user(attr, (const void __user *)control->value, sizeof(*attr)))
		return -EFAULT;
	apical_isp_demosaic_fc_slope_write(attr->strength);
	apical_isp_demosaic_fc_alias_slope_write(attr->alias_strength);
	apical_isp_demosaic_fc_alias_thresh_write(attr->alias_thresh);
	return ISP_SUCCESS;
}
