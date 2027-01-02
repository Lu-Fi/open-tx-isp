/* Origin: the ISP core of the Ingenic SDK (tx-isp-core.c, tx-isp-core-tuning.c), cut into themes, changed for this driver. */
/* ISP core of the SDK of the T10 / T20: noise reduction (2D, 3D) and sharpening commands */
#include "int.h"

T20_CORE_FN int apical_isp_sinter_dns_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct v4l2_ctrl *sinter = tuning->ctrls.sinter;

	/* enable the module mean that disable bypass function */
	apical_isp_top_bypass_sinter_write(sinter->val?0:1);
	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_sinter_dns_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct isp_core_sinter_attr *attr = &(tuning->ctrls.sinter_attr);
	apical_api_control_t api;
	unsigned char status = 0;
	int reason = 0;
	int ret = ISP_SUCCESS;

	if (copy_from_user(attr, (const void __user*)control->value, sizeof(*attr)))
		return -EFAULT;

	api.type = TALGORITHMS;
	api.dir = COMMAND_SET;
	api.id = SINTER_MODE_ID;
	api.value = attr->type == ISPCORE_MODULE_AUTO ? AUTO : MANUAL;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);

	if(attr->type == ISPCORE_MODULE_MANUAL){
		api.id = SINTER_STRENGTH_ID;
		api.value = attr->manual_strength;
		status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	}
	if(status != ISP_SUCCESS)
		ret = -ISP_ERROR;
	return ret;
}

T20_CORE_FN int apical_isp_temper_dns_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct apical_isp_contrl *contrl = &core->contrl;
	struct v4l2_ctrl *temper = tuning->ctrls.temper;
	apical_api_control_t api;
	unsigned char status = 0;
	int reason = 0;
	int ret = ISP_SUCCESS;

	api.type = TSYSTEM;
	api.dir = COMMAND_SET;
	api.id = SYSTEM_MANUAL_TEMPER;
	switch(temper->val){
	case ISPCORE_TEMPER_MODE_DISABLE:
		api.value = OFF;
		break;
	case ISPCORE_TEMPER_MODE_AUTO:
	case ISPCORE_TEMPER_MODE_MANUAL:
		if(tuning->temper_paddr == 0){
			return -EPERM;
		}
		apical_isp_temper_temper2_mode_write(1);
		apical_isp_temper_frame_buffer_active_width_write(contrl->inwidth);
		apical_isp_temper_frame_buffer_active_height_write(contrl->inheight);
		apical_isp_temper_frame_buffer_line_offset_write(contrl->inwidth * 4);
		api.value = temper->val == ISPCORE_TEMPER_MODE_AUTO ? 0 : 1;
		break;
	default:
		ret = -ISP_ERROR;
		break;
	}
	if(ret != ISP_SUCCESS)
		return ret;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	if(status != ISP_SUCCESS){
		printk("##[%s %d] failed to temper set command(status = %d)\n", __func__, __LINE__,status);
		ret = -ISP_ERROR;
	}
	/* enable the module mean that disable bypass function */
	apical_isp_temper_frame_buffer_axi_port_enable_write(temper->val?1:0);
	apical_isp_top_bypass_temper_write(temper->val?0:1);
	apical_isp_temper_enable_write(temper->val?1:0);

	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_temper_dns_s_strength(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct isp_core_temper_attr *attr = &(tuning->ctrls.temper_attr);
	struct v4l2_ctrl *temper = tuning->ctrls.temper;
	apical_api_control_t api;
	unsigned char status = 0;
	int reason = 0;
	int ret = ISP_SUCCESS;

	attr->manual_strength = control->value;
	if(temper->val == ISPCORE_TEMPER_MODE_MANUAL){
		api.type = TSYSTEM;
		api.dir = COMMAND_SET;
		api.id = SYSTEM_TEMPER_THRESHOLD_TARGET;
		api.value = attr->manual_strength;
		status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	}
	if(status != ISP_SUCCESS)
		ret = -ISP_ERROR;
	return ret;
}

T20_CORE_FN int apical_isp_temper_dns_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct isp_core_temper_attr *attr = &(tuning->ctrls.temper_attr);
	struct v4l2_ctrl *temper = tuning->ctrls.temper;
	apical_api_control_t api;
	unsigned char status = 0;
	int reason = 0;
	int ret = ISP_SUCCESS;

	if (copy_from_user(attr, (const void __user*)control->value, sizeof(*attr)))
		return -EFAULT;
	if(temper->val == ISPCORE_TEMPER_MODE_MANUAL){
		api.type = TALGORITHMS;
		api.dir = COMMAND_SET;
		api.id = TEMPER_STRENGTH_ID;
		api.value = attr->manual_strength;
		status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	}
	if(status != ISP_SUCCESS)
		ret = -ISP_ERROR;
	return ret;
}

T20_CORE_FN int apical_isp_temper_dns_g_strength(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	int ret = 0;
	return ret;
}

T20_CORE_FN int apical_isp_temper_dns_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct isp_core_temper_attr *attr = &(tuning->ctrls.temper_attr);
	struct v4l2_ctrl *temper = tuning->ctrls.temper;
	apical_api_control_t api;
	unsigned char status = 0;
	int reason = 0;
	int ret = ISP_SUCCESS;

	if(temper->val == ISPCORE_TEMPER_MODE_MANUAL){
		api.type = TALGORITHMS;
		api.dir = COMMAND_GET;
		api.id = TEMPER_STRENGTH_ID;
		api.value = -1;
		status = apical_command(api.type, api.id, api.value, api.dir, &reason);
		if(status != ISP_SUCCESS){
			printk("##[%s %d] failed to temper set command(status = %d)\n", __func__, __LINE__,status);
			ret = -ISP_ERROR;
		}else{
			attr->manual_strength = reason;
			if (copy_to_user((void __user*)control->value, (const void *)attr, sizeof(*attr)))
				return -EFAULT;
		}
	}
	return ret;
}
/*
 * Beyond vendor: make the libimp sinter/temper strength ratio take effect.
 *
 * IMP_ISP_Tuning_SetSinterStrength / SetTemperStrength (T20 3.12.0 libimp)
 * scale the strength column of calibration table 109 (sinter, linear) or
 * 132 (temper) and write it back through IMAGE_TUNING_CID_ISP_TABLE_ATTR.
 * The firmware evaluates both tables with calc_adjust_modulation_u16(),
 * which only keeps the table's shape and maps it onto the stab minimum/
 * maximum strength.  Those limits come from the unscaled IQ table in
 * apical_isp_day_or_night_s_ctrl_internal(), so a uniformly scaled table
 * gives the same strength (only a zero end point differs: the firmware then
 * returns 0, and below the first gain node it returns the stab minimum).
 * The stock kernel behaves the same way; the vendor control is a no-op.
 *
 * Derive the limits from the table that was written, as the day/night path
 * does from the IQ bank (first row's strength = minimum, last element =
 * maximum), and remember the ratio against the bank so that a day/night or
 * DRC reload, which rewrites table and limits from the bank, re-applies it.
 */
#define APICAL_ISP_NR_Q8_ONE	256
static u32 apical_isp_nr_q8[2] = { APICAL_ISP_NR_Q8_ONE, APICAL_ISP_NR_Q8_ONE };

static int apical_isp_nr_slot(unsigned int id, unsigned int *tid)
{
	switch (id) {
	case CALIBRATION_SINTER_STRENGTH_LINEAR:
		*tid = _CALIBRATION_SINTER_STRENGTH_LINEAR;
		return 0;
	case CALIBRATION_TEMPER_STRENGTH:
		*tid = _CALIBRATION_TEMPER_STRENGTH;
		return 1;
	default:
		return -1;
	}
}

/* Table 109 drives the linear pipe only (FS-HDR has table 110). */
static int apical_isp_nr_slot_active(int slot)
{
	unsigned char status;
	int reason = 0;

	if (slot != 0)
		return 1;
	status = apical_command(TIMAGE, WDR_MODE_ID, -1, COMMAND_GET, &reason);
	return status == ISP_SUCCESS && reason == IMAGE_WDR_MODE_LINEAR;
}

static void apical_isp_nr_set_limits(int slot, const uint16_t *v, unsigned int n)
{
	if (!apical_isp_nr_slot_active(slot))
		return;
	if (slot == 0) {
		stab.global_minimum_sinter_strength = min_t(u16, v[1], 0xff);
		stab.global_maximum_sinter_strength = min_t(u16, v[n - 1], 0xff);
	} else {
		stab.global_minimum_temper_strength = min_t(u16, v[1], 0xff);
		stab.global_maximum_temper_strength = min_t(u16, v[n - 1], 0xff);
	}
}

static int apical_isp_nr_table_ok(const LookupTable *t)
{
	return t && t->ptr && t->width == 2 && t->cols >= 2 &&
	       t->rows * t->cols >= 2;
}

/*
 * After a bank reload: write bank * ratio back into the firmware LUT.
 * openimp #1449: the day/night switch calls this with local IRQs off (the
 * vendor runs that switch from the frame-end IRQ), so the caller picks gfp.
 */
T20_CORE_FN void apical_isp_nr_reapply(LookupTable **table, gfp_t gfp)
{
	static const unsigned int ids[2] = {
		CALIBRATION_SINTER_STRENGTH_LINEAR, CALIBRATION_TEMPER_STRENGTH,
	};
	int slot;

	if (!table)
		return;
	for (slot = 0; slot < 2; slot++) {
		unsigned int tid, n, size, row;
		const LookupTable *t;
		uint16_t *buf;
		int ret = 0;

		if (apical_isp_nr_q8[slot] == APICAL_ISP_NR_Q8_ONE)
			continue;
		apical_isp_nr_slot(ids[slot], &tid);
		t = table[tid];
		if (!apical_isp_nr_table_ok(t))
			continue;
		n = t->rows * t->cols;
		size = n * 2;
		buf = kmalloc(size, gfp);
		if (!buf)
			continue;
		memcpy(buf, t->ptr, size);
		for (row = 0; row < t->rows; row++) {
			uint16_t *e = &buf[row * t->cols + 1];

			*e = min_t(u32, (*e * apical_isp_nr_q8[slot]) >> 8, 0xffff);
		}
		apical_api_calibration(ids[slot], COMMAND_SET, buf, size, &ret);
		if (!ret)
			apical_isp_nr_set_limits(slot, buf, n);
		kfree(buf);
	}
}

T20_CORE_FN int apical_isp_noise_profile_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct isp_core_noise_profile_attr *attr = &tuning->ctrls.np_attr;

	if (copy_from_user(attr, (const void __user *)control->value, sizeof(*attr)))
		return -EFAULT;
	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_sharp_s_control(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	TXispPrivParamManage *param = core->param;
	apical_api_control_t api;
	unsigned char status = 0;
	int reason = 0;
	unsigned int value = 128;
	unsigned int mid_node = 128;
	int ret = ISP_SUCCESS;

	/* the original value */
	value = tuning->ctrls.sharpness->val & 0xff;

	if(param == NULL)
		goto set_sharpness_val;

	if(tuning->ctrls.daynight == ISP_CORE_RUNING_MODE_DAY_MODE){
		mid_node = param->customer[TX_ISP_PRIV_PARAM_DAY_MODE].sharpness;
	}else{
		mid_node = param->customer[TX_ISP_PRIV_PARAM_NIGHT_MODE].sharpness;
	}

	/* the amended value */
	value = t20_tune_around(value, mid_node);

set_sharpness_val:
	api.type = TSCENE_MODES;
	api.dir = COMMAND_SET;
	api.id = SHARPENING_STRENGTH_ID;
	api.value = value;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	return ret;
}

T20_CORE_FN int apical_isp_sharp_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct isp_core_sharpness_attr *attr = &tuning->ctrls.sharp_attr;

	if (copy_from_user(attr, (const void __user *)control->value, sizeof(*attr)))
		return -EFAULT;
#if 1
	apical_isp_fr_sharpen_strength_write(attr->target_sharp);
	apical_isp_ds1_sharpen_strength_write(attr->target_sharp);
	apical_isp_ds2_sharpen_strength_write(attr->target_sharp);
#else
	apical_isp_demosaic_sharp_alt_d_write(attr->demo_strength_d);
	apical_isp_demosaic_sharp_alt_ud_write(attr->demo_strength_ud);
	apical_isp_demosaic_lum_thresh_write(attr->demo_threshold);
	apical_isp_fr_sharpen_enable_write(attr->fr_enable);
	apical_isp_ds1_sharpen_enable_write(attr->ds1_enable);
	apical_isp_ds2_sharpen_enable_write(attr->ds2_enable);
	if(attr->fr_enable){
		apical_isp_fr_sharpen_strength_write(attr->fr_strength);
	}
	if(attr->ds1_enable){
		apical_isp_ds1_sharpen_strength_write(attr->ds1_strength);
	}
	if(attr->ds2_enable){
		apical_isp_ds2_sharpen_strength_write(attr->ds2_strength);
	}
#endif
	return ISP_SUCCESS;
}

T20_CORE_FN int apical_isp_demosaic_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct isp_core_demosaic_attr *attr = &tuning->ctrls.demo_attr;

	if (copy_from_user(attr, (const void __user *)control->value, sizeof(*attr)))
		return -EFAULT;
	apical_isp_demosaic_vh_slope_write(attr->vh_slope);
	apical_isp_demosaic_aa_slope_write(attr->aa_slope);
	apical_isp_demosaic_va_slope_write(attr->va_slope);
	apical_isp_demosaic_uu_slope_write(attr->uu_slope);
	apical_isp_demosaic_sat_slope_write(attr->sat_slope);
	apical_isp_demosaic_vh_thresh_write(attr->vh_thresh);
	apical_isp_demosaic_aa_thresh_write(attr->aa_thresh);
	apical_isp_demosaic_va_thresh_write(attr->va_thresh);
	apical_isp_demosaic_uu_thresh_write(attr->uu_thresh);
	apical_isp_demosaic_sat_thresh_write(attr->sat_thresh);
	apical_isp_demosaic_vh_offset_write(attr->vh_offset);
	apical_isp_demosaic_aa_offset_write(attr->aa_offset);
	apical_isp_demosaic_va_offset_write(attr->va_offset);
	apical_isp_demosaic_uu_offset_write(attr->uu_offset);
	apical_isp_demosaic_sat_offset_write(attr->sat_offset);
	apical_isp_demosaic_dmsc_config_write(attr->dmsc_config);

	return ISP_SUCCESS;
}

/* After a user table write: new limits, ratio against the current bank. */
T20_CORE_FN void apical_isp_nr_capture(struct tx_isp_core_device *core,
				  const struct isp_table_info *tinfo,
				  const void *data)
{
	LookupTable **table = apical_isp_table_current(core);
	const uint16_t *v = data;
	const uint16_t *b;
	unsigned int tid, n;
	int slot;

	slot = apical_isp_nr_slot(tinfo->id, &tid);
	if (slot < 0 || !table || !apical_isp_nr_table_ok(table[tid]))
		return;
	n = tinfo->rows * tinfo->cols;
	if (tinfo->width != 2 || n != table[tid]->rows * table[tid]->cols)
		return;
	b = table[tid]->ptr;
	apical_isp_nr_q8[slot] = b[n - 1] ?
		DIV_ROUND_CLOSEST((u32)v[n - 1] * APICAL_ISP_NR_Q8_ONE, b[n - 1]) :
		APICAL_ISP_NR_Q8_ONE;
	apical_isp_nr_set_limits(slot, v, n);
}
