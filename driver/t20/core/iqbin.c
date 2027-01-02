/* Origin: the ISP core of the Ingenic SDK (tx-isp-core.c, tx-isp-core-tuning.c), cut into themes, changed for this driver. */
/* ISP core of the SDK of the T10 / T20: day / night switch of the tuning file, tables and tuning values */
#include "int.h"


system_tab stab ;

T20_CORE_FN int apical_isp_day_or_night_g_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct image_tuning_ctrls *ctrls = &(tuning->ctrls);
	unsigned int  dn= ctrls->daynight;
	if (copy_to_user((void __user *)control->value, (const void *)&dn, sizeof(unsigned int)))
		return -EFAULT;

	return ISP_SUCCESS;
}

int apical_isp_day_or_night_s_ctrl_internal(struct tx_isp_core_device *core)
{
	struct video_device *video = core->tun;
	TXispPrivParamManage *param = core->param;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct image_tuning_ctrls *ctrls = &(tuning->ctrls);
	int ret = ISP_SUCCESS;
	LookupTable** table = NULL;
	TXispPrivCustomerParamer *customer = NULL;
	unsigned int tmp_top = 0;
	unsigned int top_set = 0, top_clr = 0, top_or = 0;
	unsigned long top_flags;
	apical_api_control_t api;
	unsigned int reason = 0;
	unsigned int status = 0;
	unsigned long dn_flags;

	ISP_CORE_MODE_DN_E dn = ctrls->daynight;
	if(!param){
		v4l2_err(tuning->video->v4l2_dev,"Can't get the parameters of isp tuning!\n");
		return -ISP_ERROR;
	}
	/*
	 * openimp #1089: the vendor runs this switch from the frame-end hard
	 * IRQ (SDK apical-isp/tx-isp-core.c, isp_core_interrupt_service_routine
	 * APICAL_IRQ_FRAME_START case), so on the single-core T10/T20 the ~400
	 * calibration writes are atomic against the firmware thread
	 * (apical_fw_process), the ISP interrupt and the tuning ioctls.  Here
	 * it runs from a work item on a preemptible kernel: hold interrupts
	 * (and with them preemption) off for the table switch, as the vendor
	 * does.  The CSC re-apply below takes a mutex and runs after it.
	 */
	local_irq_save(dn_flags);
	{
		tmp_top = APICAL_READ_32(0x40);
		if(dn == ISP_CORE_RUNING_MODE_DAY_MODE){
#if TX_ISP_EXIST_FR_CHANNEL
			apical_isp_fr_cs_conv_clip_min_uv_write(0);
			apical_isp_fr_cs_conv_clip_max_uv_write(1023);
#endif
			apical_isp_ds1_cs_conv_clip_min_uv_write(0);
			apical_isp_ds1_cs_conv_clip_max_uv_write(1023);
#if TX_ISP_EXIST_DS2_CHANNEL
			apical_isp_ds2_cs_conv_clip_min_uv_write(0);
			apical_isp_ds2_cs_conv_clip_max_uv_write(1023);
#endif
			table = param->isp_param[TX_ISP_PRIV_PARAM_DAY_MODE].calibrations;
			customer = &param->customer[TX_ISP_PRIV_PARAM_DAY_MODE];
			/* tmp_top |= param->customer[TX_ISP_PRIV_PARAM_NIGHT_MODE].top; */
		}else{
#if TX_ISP_EXIST_FR_CHANNEL
			apical_isp_fr_cs_conv_clip_min_uv_write(512);
			apical_isp_fr_cs_conv_clip_max_uv_write(512);
#endif
			apical_isp_ds1_cs_conv_clip_min_uv_write(512);
			apical_isp_ds1_cs_conv_clip_max_uv_write(512);
#if TX_ISP_EXIST_DS2_CHANNEL
			apical_isp_ds2_cs_conv_clip_min_uv_write(512);
			apical_isp_ds2_cs_conv_clip_max_uv_write(512);
#endif
			table = param->isp_param[TX_ISP_PRIV_PARAM_NIGHT_MODE].calibrations;
			customer = &param->customer[TX_ISP_PRIV_PARAM_NIGHT_MODE];
			/* tmp_top |= param->customer[TX_ISP_PRIV_PARAM_DAY_MODE].top; */
		}
		if(table && customer){
			/* #244: only the mask bits are applied, to a fresh read of 0x40
			 * at the write below: the ~400 calibration writes in between
			 * can race with channel set_fmt/crop clearing the DS1 CSC/crop
			 * bypass bits, and a stale tmp_top would set them again. */
			top_set = 0x0c02da6c;
			top_clr = customer->top;
			if(TX_ISP_EXIST_FR_CHANNEL == 0)
				top_or = 0x00fc0000;
			/* dynamic calibration */
			apical_api_calibration(CALIBRATION_NP_LUT_MEAN,COMMAND_SET, table[_CALIBRATION_NP_LUT_MEAN]->ptr,
					       table[_CALIBRATION_NP_LUT_MEAN]->rows * table[_CALIBRATION_NP_LUT_MEAN]->cols
					       * table[_CALIBRATION_NP_LUT_MEAN]->width, &ret);
			apical_api_calibration(CALIBRATION_EVTOLUX_PROBABILITY_ENABLE,COMMAND_SET, table[ _CALIBRATION_EVTOLUX_PROBABILITY_ENABLE]->ptr,
					       table[ _CALIBRATION_EVTOLUX_PROBABILITY_ENABLE]->rows * table[ _CALIBRATION_EVTOLUX_PROBABILITY_ENABLE]->cols
					       * table[_CALIBRATION_EVTOLUX_PROBABILITY_ENABLE]->width, &ret);
			apical_api_calibration(CALIBRATION_AE_EXPOSURE_AVG_COEF,COMMAND_SET, table[ _CALIBRATION_AE_EXPOSURE_AVG_COEF]->ptr,
					       table[ _CALIBRATION_AE_EXPOSURE_AVG_COEF]->rows * table[ _CALIBRATION_AE_EXPOSURE_AVG_COEF]->cols
					       * table[ _CALIBRATION_AE_EXPOSURE_AVG_COEF]->width, &ret);
			apical_api_calibration(CALIBRATION_IRIDIX_AVG_COEF,COMMAND_SET, table[_CALIBRATION_IRIDIX_AVG_COEF]->ptr,
					       table[_CALIBRATION_IRIDIX_AVG_COEF]->rows * table[_CALIBRATION_IRIDIX_AVG_COEF]->cols
					       * table[_CALIBRATION_IRIDIX_AVG_COEF]->width, &ret);
			apical_api_calibration(CALIBRATION_AF_MIN_TABLE,COMMAND_SET, table[_CALIBRATION_AF_MIN_TABLE]->ptr,
					       table[_CALIBRATION_AF_MIN_TABLE]->rows * table[_CALIBRATION_AF_MIN_TABLE]->cols
					       * table[_CALIBRATION_AF_MIN_TABLE]->width, &ret);
			apical_api_calibration(CALIBRATION_AF_MAX_TABLE,COMMAND_SET, table[_CALIBRATION_AF_MAX_TABLE]->ptr,
					       table[_CALIBRATION_AF_MAX_TABLE]->rows * table[_CALIBRATION_AF_MAX_TABLE]->cols
					       * table[_CALIBRATION_AF_MAX_TABLE]->width, &ret);
			apical_api_calibration(CALIBRATION_AF_WINDOW_RESIZE_TABLE,COMMAND_SET, table[_CALIBRATION_AF_WINDOW_RESIZE_TABLE]->ptr,
					       table[_CALIBRATION_AF_WINDOW_RESIZE_TABLE]->rows * table[_CALIBRATION_AF_WINDOW_RESIZE_TABLE]->cols
					       * table[_CALIBRATION_AF_WINDOW_RESIZE_TABLE]->width, &ret);
			apical_api_calibration(CALIBRATION_EXP_RATIO_TABLE,COMMAND_SET, table[_CALIBRATION_EXP_RATIO_TABLE]->ptr,
					       table[_CALIBRATION_EXP_RATIO_TABLE]->rows * table[_CALIBRATION_EXP_RATIO_TABLE]->cols
					       * table[_CALIBRATION_EXP_RATIO_TABLE]->width, &ret);
			apical_api_calibration(CALIBRATION_CCM_ONE_GAIN_THRESHOLD,COMMAND_SET, table[_CALIBRATION_CCM_ONE_GAIN_THRESHOLD]->ptr,
					       table[_CALIBRATION_CCM_ONE_GAIN_THRESHOLD]->rows * table[_CALIBRATION_CCM_ONE_GAIN_THRESHOLD]->cols
					       * table[_CALIBRATION_CCM_ONE_GAIN_THRESHOLD]->width, &ret);
			apical_api_calibration(CALIBRATION_FLASH_RG,COMMAND_SET, table[_CALIBRATION_FLASH_RG]->ptr,
					       table[_CALIBRATION_FLASH_RG]->rows * table[_CALIBRATION_FLASH_RG]->cols
					       * table[_CALIBRATION_FLASH_RG]->width, &ret);
			apical_api_calibration(CALIBRATION_FLASH_BG,COMMAND_SET, table[_CALIBRATION_FLASH_BG]->ptr,
					       table[_CALIBRATION_FLASH_BG]->rows * table[_CALIBRATION_FLASH_BG]->cols
					       * table[_CALIBRATION_FLASH_BG]->width, &ret);
			apical_api_calibration(CALIBRATION_IRIDIX_STRENGTH_MAXIMUM_LINEAR,COMMAND_SET, table[_CALIBRATION_IRIDIX_STRENGTH_MAXIMUM_LINEAR]->ptr,
					       table[_CALIBRATION_IRIDIX_STRENGTH_MAXIMUM_LINEAR]->rows * table[_CALIBRATION_IRIDIX_STRENGTH_MAXIMUM_LINEAR]->cols
					       * table[_CALIBRATION_IRIDIX_STRENGTH_MAXIMUM_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_IRIDIX_STRENGTH_MAXIMUM_WDR,COMMAND_SET, table[_CALIBRATION_IRIDIX_STRENGTH_MAXIMUM_WDR]->ptr,
					       table[_CALIBRATION_IRIDIX_STRENGTH_MAXIMUM_WDR]->rows * table[_CALIBRATION_IRIDIX_STRENGTH_MAXIMUM_WDR]->cols
					       * table[_CALIBRATION_IRIDIX_STRENGTH_MAXIMUM_WDR]->width, &ret);
			apical_api_calibration(CALIBRATION_IRIDIX_BLACK_PRC,COMMAND_SET, table[_CALIBRATION_IRIDIX_BLACK_PRC]->ptr,
					       table[_CALIBRATION_IRIDIX_BLACK_PRC]->rows * table[_CALIBRATION_IRIDIX_BLACK_PRC]->cols
					       * table[_CALIBRATION_IRIDIX_BLACK_PRC]->width, &ret);
			apical_api_calibration(CALIBRATION_IRIDIX_GAIN_MAX,COMMAND_SET, table[_CALIBRATION_IRIDIX_GAIN_MAX]->ptr,
					       table[_CALIBRATION_IRIDIX_GAIN_MAX]->rows * table[_CALIBRATION_IRIDIX_GAIN_MAX]->cols
					       * table[_CALIBRATION_IRIDIX_GAIN_MAX]->width, &ret);
			apical_api_calibration(CALIBRATION_IRIDIX_MIN_MAX_STR,COMMAND_SET, table[_CALIBRATION_IRIDIX_MIN_MAX_STR]->ptr,
					       table[_CALIBRATION_IRIDIX_MIN_MAX_STR]->rows * table[_CALIBRATION_IRIDIX_MIN_MAX_STR]->cols
					       * table[_CALIBRATION_IRIDIX_MIN_MAX_STR]->width, &ret);
			apical_api_calibration(CALIBRATION_IRIDIX_EV_LIM_FULL_STR,COMMAND_SET, table[_CALIBRATION_IRIDIX_EV_LIM_FULL_STR]->ptr,
					       table[_CALIBRATION_IRIDIX_EV_LIM_FULL_STR]->rows * table[_CALIBRATION_IRIDIX_EV_LIM_FULL_STR]->cols
					       * table[_CALIBRATION_IRIDIX_EV_LIM_FULL_STR]->width, &ret);
			apical_api_calibration(CALIBRATION_IRIDIX_EV_LIM_NO_STR_LINEAR,COMMAND_SET, table[_CALIBRATION_IRIDIX_EV_LIM_NO_STR_LINEAR]->ptr,
					       table[_CALIBRATION_IRIDIX_EV_LIM_NO_STR_LINEAR]->rows * table[_CALIBRATION_IRIDIX_EV_LIM_NO_STR_LINEAR]->cols
					       * table[_CALIBRATION_IRIDIX_EV_LIM_NO_STR_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_IRIDIX_EV_LIM_NO_STR_FS_HDR,COMMAND_SET, table[_CALIBRATION_IRIDIX_EV_LIM_NO_STR_FS_HDR]->ptr,
					       table[_CALIBRATION_IRIDIX_EV_LIM_NO_STR_FS_HDR]->rows * table[_CALIBRATION_IRIDIX_EV_LIM_NO_STR_FS_HDR]->cols
					       * table[_CALIBRATION_IRIDIX_EV_LIM_NO_STR_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_AE_CORRECTION_LINEAR,COMMAND_SET, table[_CALIBRATION_AE_CORRECTION_LINEAR]->ptr,
					       table[_CALIBRATION_AE_CORRECTION_LINEAR]->rows * table[_CALIBRATION_AE_CORRECTION_LINEAR]->cols
					       * table[_CALIBRATION_AE_CORRECTION_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_AE_CORRECTION_FS_HDR,COMMAND_SET, table[_CALIBRATION_AE_CORRECTION_FS_HDR]->ptr,
					       table[_CALIBRATION_AE_CORRECTION_FS_HDR]->rows * table[_CALIBRATION_AE_CORRECTION_FS_HDR]->cols
					       * table[_CALIBRATION_AE_CORRECTION_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_AE_EXPOSURE_CORRECTION,COMMAND_SET, table[_CALIBRATION_AE_EXPOSURE_CORRECTION]->ptr,
					       table[_CALIBRATION_AE_EXPOSURE_CORRECTION]->rows * table[_CALIBRATION_AE_EXPOSURE_CORRECTION]->cols
					       * table[_CALIBRATION_AE_EXPOSURE_CORRECTION]->width, &ret);
			apical_api_calibration(CALIBRATION_SINTER_STRENGTH_LINEAR,COMMAND_SET, table[_CALIBRATION_SINTER_STRENGTH_LINEAR]->ptr,
					       table[_CALIBRATION_SINTER_STRENGTH_LINEAR]->rows * table[_CALIBRATION_SINTER_STRENGTH_LINEAR]->cols
					       * table[_CALIBRATION_SINTER_STRENGTH_LINEAR]->width, &ret);

			apical_api_calibration(CALIBRATION_SINTER_STRENGTH_FS_HDR,COMMAND_SET, table[_CALIBRATION_SINTER_STRENGTH_FS_HDR]->ptr,
					       table[_CALIBRATION_SINTER_STRENGTH_FS_HDR]->rows * table[_CALIBRATION_SINTER_STRENGTH_FS_HDR]->cols
					       * table[_CALIBRATION_SINTER_STRENGTH_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_SINTER_STRENGTH1_LINEAR,COMMAND_SET, table[_CALIBRATION_SINTER_STRENGTH1_LINEAR]->ptr,
					       table[_CALIBRATION_SINTER_STRENGTH1_LINEAR]->rows * table[_CALIBRATION_SINTER_STRENGTH1_LINEAR]->cols
					       * table[_CALIBRATION_SINTER_STRENGTH1_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_SINTER_STRENGTH1_FS_HDR,COMMAND_SET, table[_CALIBRATION_SINTER_STRENGTH1_FS_HDR]->ptr,
					       table[_CALIBRATION_SINTER_STRENGTH1_FS_HDR]->rows * table[_CALIBRATION_SINTER_STRENGTH1_FS_HDR]->cols
					       * table[_CALIBRATION_SINTER_STRENGTH1_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_SINTER_THRESH1_LINEAR,COMMAND_SET, table[_CALIBRATION_SINTER_THRESH1_LINEAR]->ptr,
					       table[_CALIBRATION_SINTER_THRESH1_LINEAR]->rows * table[_CALIBRATION_SINTER_THRESH1_LINEAR]->cols
					       * table[_CALIBRATION_SINTER_THRESH1_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_SINTER_THRESH1_FS_HDR,COMMAND_SET, table[ _CALIBRATION_SINTER_THRESH1_FS_HDR]->ptr,
					       table[ _CALIBRATION_SINTER_THRESH1_FS_HDR]->rows * table[ _CALIBRATION_SINTER_THRESH1_FS_HDR]->cols
					       * table[ _CALIBRATION_SINTER_THRESH1_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_SINTER_THRESH4_LINEAR,COMMAND_SET, table[ _CALIBRATION_SINTER_THRESH4_LINEAR]->ptr,
					       table[ _CALIBRATION_SINTER_THRESH4_LINEAR]->rows * table[ _CALIBRATION_SINTER_THRESH4_LINEAR]->cols
					       * table[ _CALIBRATION_SINTER_THRESH4_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_SINTER_THRESH4_FS_HDR,COMMAND_SET, table[ _CALIBRATION_SINTER_THRESH4_FS_HDR]->ptr,
					       table[_CALIBRATION_SINTER_THRESH4_FS_HDR]->rows * table[ _CALIBRATION_SINTER_THRESH4_FS_HDR]->cols
					       * table[_CALIBRATION_SINTER_THRESH4_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHARP_ALT_D_LINEAR,COMMAND_SET, table[ _CALIBRATION_SHARP_ALT_D_LINEAR]->ptr,
					       table[_CALIBRATION_SHARP_ALT_D_LINEAR]->rows * table[_CALIBRATION_SHARP_ALT_D_LINEAR]->cols
					       * table[_CALIBRATION_SHARP_ALT_D_LINEAR]->width, &ret);

			apical_api_calibration(CALIBRATION_SHARP_ALT_D_FS_HDR,COMMAND_SET, table[_CALIBRATION_SHARP_ALT_D_FS_HDR]->ptr,
					       table[_CALIBRATION_SHARP_ALT_D_FS_HDR]->rows * table[_CALIBRATION_SHARP_ALT_D_FS_HDR]->cols
					       * table[_CALIBRATION_SHARP_ALT_D_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHARP_ALT_UD_LINEAR,COMMAND_SET, table[_CALIBRATION_SHARP_ALT_UD_LINEAR]->ptr,
					       table[_CALIBRATION_SHARP_ALT_UD_LINEAR]->rows * table[_CALIBRATION_SHARP_ALT_UD_LINEAR]->cols
					       * table[_CALIBRATION_SHARP_ALT_UD_LINEAR]->width, &ret);

			apical_api_calibration(CALIBRATION_SHARP_ALT_UD_FS_HDR,COMMAND_SET, table[ _CALIBRATION_SHARP_ALT_UD_FS_HDR]->ptr,
					       table[_CALIBRATION_SHARP_ALT_UD_FS_HDR]->rows * table[_CALIBRATION_SHARP_ALT_UD_FS_HDR]->cols
					       * table[_CALIBRATION_SHARP_ALT_UD_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHARPEN_FR_LINEAR,COMMAND_SET, table[ _CALIBRATION_SHARPEN_FR_LINEAR]->ptr,
					       table[_CALIBRATION_SHARPEN_FR_LINEAR]->rows * table[_CALIBRATION_SHARPEN_FR_LINEAR]->cols
					       * table[_CALIBRATION_SHARPEN_FR_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHARPEN_FR_WDR,COMMAND_SET, table[_CALIBRATION_SHARPEN_FR_WDR]->ptr,
					       table[ _CALIBRATION_SHARPEN_FR_WDR]->rows * table[ _CALIBRATION_SHARPEN_FR_WDR]->cols
					       * table[ _CALIBRATION_SHARPEN_FR_WDR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHARPEN_DS1_LINEAR,COMMAND_SET, table[_CALIBRATION_SHARPEN_DS1_LINEAR]->ptr,
					       table[_CALIBRATION_SHARPEN_DS1_LINEAR]->rows * table[_CALIBRATION_SHARPEN_DS1_LINEAR]->cols
					       * table[_CALIBRATION_SHARPEN_DS1_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHARPEN_DS1_WDR,COMMAND_SET, table[_CALIBRATION_SHARPEN_DS1_WDR]->ptr,
					       table[_CALIBRATION_SHARPEN_DS1_WDR]->rows * table[_CALIBRATION_SHARPEN_DS1_WDR]->cols
					       * table[_CALIBRATION_SHARPEN_DS1_WDR]->width, &ret);
			apical_api_calibration(CALIBRATION_DEMOSAIC_NP_OFFSET_LINEAR,COMMAND_SET, table[_CALIBRATION_DEMOSAIC_NP_OFFSET_LINEAR]->ptr,
					       table[_CALIBRATION_DEMOSAIC_NP_OFFSET_LINEAR]->rows * table[_CALIBRATION_DEMOSAIC_NP_OFFSET_LINEAR]->cols
					       * table[_CALIBRATION_DEMOSAIC_NP_OFFSET_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_DEMOSAIC_NP_OFFSET_FS_HDR,COMMAND_SET, table[_CALIBRATION_DEMOSAIC_NP_OFFSET_FS_HDR]->ptr,
					       table[_CALIBRATION_DEMOSAIC_NP_OFFSET_FS_HDR]->rows * table[_CALIBRATION_DEMOSAIC_NP_OFFSET_FS_HDR]->cols
					       * table[_CALIBRATION_DEMOSAIC_NP_OFFSET_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_MESH_SHADING_STRENGTH,COMMAND_SET, table[_CALIBRATION_MESH_SHADING_STRENGTH]->ptr,
					       table[_CALIBRATION_MESH_SHADING_STRENGTH]->rows * table[_CALIBRATION_MESH_SHADING_STRENGTH]->cols
					       * table[_CALIBRATION_MESH_SHADING_STRENGTH]->width, &ret);
			apical_api_calibration(CALIBRATION_SATURATION_STRENGTH_LINEAR,COMMAND_SET, table[_CALIBRATION_SATURATION_STRENGTH_LINEAR]->ptr,
					       table[_CALIBRATION_SATURATION_STRENGTH_LINEAR]->rows * table[_CALIBRATION_SATURATION_STRENGTH_LINEAR]->cols
					       * table[_CALIBRATION_SATURATION_STRENGTH_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_TEMPER_STRENGTH,COMMAND_SET, table[_CALIBRATION_TEMPER_STRENGTH]->ptr,
					       table[_CALIBRATION_TEMPER_STRENGTH]->rows * table[_CALIBRATION_TEMPER_STRENGTH]->cols
					       * table[_CALIBRATION_TEMPER_STRENGTH]->width, &ret);

			apical_api_calibration(CALIBRATION_STITCHING_ERROR_THRESH,COMMAND_SET, table[_CALIBRATION_STITCHING_ERROR_THRESH]->ptr,
					       table[_CALIBRATION_STITCHING_ERROR_THRESH]->rows * table[_CALIBRATION_STITCHING_ERROR_THRESH]->cols
					       * table[_CALIBRATION_STITCHING_ERROR_THRESH]->width, &ret);
			apical_api_calibration(CALIBRATION_DP_SLOPE_LINEAR,COMMAND_SET, table[_CALIBRATION_DP_SLOPE_LINEAR]->ptr,
					       table[_CALIBRATION_DP_SLOPE_LINEAR]->rows * table[_CALIBRATION_DP_SLOPE_LINEAR]->cols
					       * table[_CALIBRATION_DP_SLOPE_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_DP_SLOPE_FS_HDR,COMMAND_SET, table[_CALIBRATION_DP_SLOPE_FS_HDR]->ptr,
					       table[_CALIBRATION_DP_SLOPE_FS_HDR]->rows * table[_CALIBRATION_DP_SLOPE_FS_HDR]->cols
					       * table[_CALIBRATION_DP_SLOPE_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_DP_THRESHOLD_LINEAR,COMMAND_SET, table[_CALIBRATION_DP_THRESHOLD_LINEAR]->ptr,
					       table[_CALIBRATION_DP_THRESHOLD_LINEAR]->rows * table[_CALIBRATION_DP_THRESHOLD_LINEAR]->cols
					       * table[_CALIBRATION_DP_THRESHOLD_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_DP_THRESHOLD_FS_HDR,COMMAND_SET, table[_CALIBRATION_DP_THRESHOLD_FS_HDR]->ptr,
					       table[_CALIBRATION_DP_THRESHOLD_FS_HDR]->rows * table[_CALIBRATION_DP_THRESHOLD_FS_HDR]->cols
					       * table[_CALIBRATION_DP_THRESHOLD_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_AE_BALANCED_LINEAR,COMMAND_SET, table[_CALIBRATION_AE_BALANCED_LINEAR]->ptr,
					       table[_CALIBRATION_AE_BALANCED_LINEAR]->rows * table[_CALIBRATION_AE_BALANCED_LINEAR]->cols
					       * table[_CALIBRATION_AE_BALANCED_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_AE_BALANCED_WDR,COMMAND_SET, table[_CALIBRATION_AE_BALANCED_WDR]->ptr,
					       table[_CALIBRATION_AE_BALANCED_WDR]->rows * table[_CALIBRATION_AE_BALANCED_WDR]->cols
					       * table[_CALIBRATION_AE_BALANCED_WDR]->width, &ret);
			apical_api_calibration(CALIBRATION_IRIDIX_STRENGTH_TABLE,COMMAND_SET, table[_CALIBRATION_IRIDIX_STRENGTH_TABLE]->ptr,
					       table[_CALIBRATION_IRIDIX_STRENGTH_TABLE]->rows * table[_CALIBRATION_IRIDIX_STRENGTH_TABLE]->cols
					       * table[_CALIBRATION_IRIDIX_STRENGTH_TABLE]->width, &ret);

			apical_api_calibration(CALIBRATION_RGB2YUV_CONVERSION,COMMAND_SET, table[_CALIBRATION_RGB2YUV_CONVERSION]->ptr,
					       table[_CALIBRATION_RGB2YUV_CONVERSION]->rows * table[_CALIBRATION_RGB2YUV_CONVERSION]->cols
					       * table[_CALIBRATION_RGB2YUV_CONVERSION]->width, &ret);

			/* static parameter */
			apical_api_calibration(CALIBRATION_EVTOLUX_EV_LUT_LINEAR, COMMAND_SET, table[_CALIBRATION_EVTOLUX_EV_LUT_LINEAR]->ptr,
					       table[_CALIBRATION_EVTOLUX_EV_LUT_LINEAR]->rows * table[_CALIBRATION_EVTOLUX_EV_LUT_LINEAR]->cols
					       * table[_CALIBRATION_EVTOLUX_EV_LUT_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_EVTOLUX_EV_LUT_FS_HDR, COMMAND_SET, table[_CALIBRATION_EVTOLUX_EV_LUT_FS_HDR]->ptr,
					       table[_CALIBRATION_EVTOLUX_EV_LUT_FS_HDR]->rows * table[_CALIBRATION_EVTOLUX_EV_LUT_FS_HDR]->cols
					       * table[_CALIBRATION_EVTOLUX_EV_LUT_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_EVTOLUX_LUX_LUT, COMMAND_SET, table[_CALIBRATION_EVTOLUX_LUX_LUT]->ptr,
					       table[_CALIBRATION_EVTOLUX_LUX_LUT]->rows * table[_CALIBRATION_EVTOLUX_LUX_LUT]->cols
					       * table[_CALIBRATION_EVTOLUX_LUX_LUT]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_A_R_LINEAR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_A_R_LINEAR]->ptr,
					       table[_CALIBRATION_SHADING_LS_A_R_LINEAR]->rows * table[_CALIBRATION_SHADING_LS_A_R_LINEAR]->cols
					       * table[_CALIBRATION_SHADING_LS_A_R_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_A_G_LINEAR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_A_G_LINEAR]->ptr,
					       table[_CALIBRATION_SHADING_LS_A_G_LINEAR]->rows * table[_CALIBRATION_SHADING_LS_A_G_LINEAR]->cols
					       * table[_CALIBRATION_SHADING_LS_A_G_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_A_B_LINEAR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_A_B_LINEAR]->ptr,
					       table[_CALIBRATION_SHADING_LS_A_B_LINEAR]->rows * table[_CALIBRATION_SHADING_LS_A_B_LINEAR]->cols
					       * table[_CALIBRATION_SHADING_LS_A_B_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_TL84_R_LINEAR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_TL84_R_LINEAR]->ptr,
					       table[_CALIBRATION_SHADING_LS_TL84_R_LINEAR]->rows * table[_CALIBRATION_SHADING_LS_TL84_R_LINEAR]->cols
					       * table[_CALIBRATION_SHADING_LS_TL84_R_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_TL84_G_LINEAR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_TL84_G_LINEAR]->ptr,
					       table[_CALIBRATION_SHADING_LS_TL84_G_LINEAR]->rows * table[_CALIBRATION_SHADING_LS_TL84_G_LINEAR]->cols
					       * table[_CALIBRATION_SHADING_LS_TL84_G_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_TL84_B_LINEAR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_TL84_B_LINEAR]->ptr,
					       table[_CALIBRATION_SHADING_LS_TL84_B_LINEAR]->rows * table[_CALIBRATION_SHADING_LS_TL84_B_LINEAR]->cols
					       * table[_CALIBRATION_SHADING_LS_TL84_B_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_D65_R_LINEAR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_D65_R_LINEAR]->ptr,
					       table[_CALIBRATION_SHADING_LS_D65_R_LINEAR]->rows * table[_CALIBRATION_SHADING_LS_D65_R_LINEAR]->cols
					       * table[_CALIBRATION_SHADING_LS_D65_R_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_D65_G_LINEAR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_D65_G_LINEAR]->ptr,
					       table[_CALIBRATION_SHADING_LS_D65_G_LINEAR]->rows * table[_CALIBRATION_SHADING_LS_D65_G_LINEAR]->cols
					       * table[_CALIBRATION_SHADING_LS_D65_G_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_D65_B_LINEAR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_D65_B_LINEAR]->ptr,
					       table[_CALIBRATION_SHADING_LS_D65_B_LINEAR]->rows * table[_CALIBRATION_SHADING_LS_D65_B_LINEAR]->cols
					       * table[_CALIBRATION_SHADING_LS_D65_B_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_A_R_WDR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_A_R_WDR]->ptr,
					       table[_CALIBRATION_SHADING_LS_A_R_WDR]->rows * table[_CALIBRATION_SHADING_LS_A_R_WDR]->cols
					       * table[_CALIBRATION_SHADING_LS_A_R_WDR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_A_G_WDR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_A_G_WDR]->ptr,
					       table[_CALIBRATION_SHADING_LS_A_G_WDR]->rows * table[_CALIBRATION_SHADING_LS_A_G_WDR]->cols
					       * table[_CALIBRATION_SHADING_LS_A_G_WDR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_A_B_WDR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_A_B_WDR]->ptr,
					       table[_CALIBRATION_SHADING_LS_A_B_WDR]->rows * table[_CALIBRATION_SHADING_LS_A_B_WDR]->cols
					       * table[_CALIBRATION_SHADING_LS_A_B_WDR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_TL84_R_WDR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_TL84_R_WDR]->ptr,
					       table[_CALIBRATION_SHADING_LS_TL84_R_WDR]->rows * table[_CALIBRATION_SHADING_LS_TL84_R_WDR]->cols
					       * table[_CALIBRATION_SHADING_LS_TL84_R_WDR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_TL84_G_WDR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_TL84_G_WDR]->ptr,
					       table[_CALIBRATION_SHADING_LS_TL84_G_WDR]->rows * table[_CALIBRATION_SHADING_LS_TL84_G_WDR]->cols
					       * table[_CALIBRATION_SHADING_LS_TL84_G_WDR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_TL84_B_WDR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_TL84_B_WDR]->ptr,
					       table[_CALIBRATION_SHADING_LS_TL84_B_WDR]->rows * table[_CALIBRATION_SHADING_LS_TL84_B_WDR]->cols
					       * table[_CALIBRATION_SHADING_LS_TL84_B_WDR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_D65_R_WDR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_D65_R_WDR]->ptr,
					       table[_CALIBRATION_SHADING_LS_D65_R_WDR]->rows * table[_CALIBRATION_SHADING_LS_D65_R_WDR]->cols
					       * table[_CALIBRATION_SHADING_LS_D65_R_WDR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_D65_G_WDR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_D65_G_WDR]->ptr,
					       table[_CALIBRATION_SHADING_LS_D65_G_WDR]->rows * table[_CALIBRATION_SHADING_LS_D65_G_WDR]->cols
					       * table[_CALIBRATION_SHADING_LS_D65_G_WDR]->width, &ret);
			apical_api_calibration(CALIBRATION_SHADING_LS_D65_B_WDR, COMMAND_SET, table[_CALIBRATION_SHADING_LS_D65_B_WDR]->ptr,
					       table[_CALIBRATION_SHADING_LS_D65_B_WDR]->rows * table[_CALIBRATION_SHADING_LS_D65_B_WDR]->cols
					       * table[_CALIBRATION_SHADING_LS_D65_B_WDR]->width, &ret);
			apical_api_calibration(CALIBRATION_NOISE_PROFILE_LINEAR, COMMAND_SET, table[_CALIBRATION_NOISE_PROFILE_LINEAR]->ptr,
					       table[_CALIBRATION_NOISE_PROFILE_LINEAR]->rows * table[_CALIBRATION_NOISE_PROFILE_LINEAR]->cols
					       * table[_CALIBRATION_NOISE_PROFILE_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_DEMOSAIC_LINEAR, COMMAND_SET, table[_CALIBRATION_DEMOSAIC_LINEAR]->ptr,
					       table[_CALIBRATION_DEMOSAIC_LINEAR]->rows * table[_CALIBRATION_DEMOSAIC_LINEAR]->cols
					       * table[_CALIBRATION_DEMOSAIC_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_NOISE_PROFILE_FS_HDR, COMMAND_SET, table[_CALIBRATION_NOISE_PROFILE_FS_HDR]->ptr,
					       table[_CALIBRATION_NOISE_PROFILE_FS_HDR]->rows * table[_CALIBRATION_NOISE_PROFILE_FS_HDR]->cols
					       * table[_CALIBRATION_NOISE_PROFILE_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_DEMOSAIC_FS_HDR, COMMAND_SET, table[_CALIBRATION_DEMOSAIC_FS_HDR]->ptr,
					       table[_CALIBRATION_DEMOSAIC_FS_HDR]->rows * table[_CALIBRATION_DEMOSAIC_FS_HDR]->cols
					       * table[_CALIBRATION_DEMOSAIC_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_GAMMA_FE_0_FS_HDR, COMMAND_SET, table[_CALIBRATION_GAMMA_FE_0_FS_HDR]->ptr,
					       table[_CALIBRATION_GAMMA_FE_0_FS_HDR]->rows * table[_CALIBRATION_GAMMA_FE_0_FS_HDR]->cols
					       * table[_CALIBRATION_GAMMA_FE_0_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_GAMMA_FE_1_FS_HDR, COMMAND_SET, table[_CALIBRATION_GAMMA_FE_1_FS_HDR]->ptr,
					       table[_CALIBRATION_GAMMA_FE_1_FS_HDR]->rows * table[_CALIBRATION_GAMMA_FE_1_FS_HDR]->cols
					       * table[_CALIBRATION_GAMMA_FE_1_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_BLACK_LEVEL_R_LINEAR, COMMAND_SET, table[_CALIBRATION_BLACK_LEVEL_R_LINEAR]->ptr,
					       table[_CALIBRATION_BLACK_LEVEL_R_LINEAR]->rows * table[_CALIBRATION_BLACK_LEVEL_R_LINEAR]->cols
					       * table[_CALIBRATION_BLACK_LEVEL_R_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_BLACK_LEVEL_GR_LINEAR, COMMAND_SET, table[_CALIBRATION_BLACK_LEVEL_GR_LINEAR]->ptr,
					       table[_CALIBRATION_BLACK_LEVEL_GR_LINEAR]->rows * table[_CALIBRATION_BLACK_LEVEL_GR_LINEAR]->cols
					       * table[_CALIBRATION_BLACK_LEVEL_GR_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_BLACK_LEVEL_GB_LINEAR, COMMAND_SET, table[_CALIBRATION_BLACK_LEVEL_GB_LINEAR]->ptr,
					       table[_CALIBRATION_BLACK_LEVEL_GB_LINEAR]->rows * table[_CALIBRATION_BLACK_LEVEL_GB_LINEAR]->cols
					       * table[_CALIBRATION_BLACK_LEVEL_GB_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_BLACK_LEVEL_B_LINEAR, COMMAND_SET, table[_CALIBRATION_BLACK_LEVEL_B_LINEAR]->ptr,
					       table[_CALIBRATION_BLACK_LEVEL_B_LINEAR]->rows * table[_CALIBRATION_BLACK_LEVEL_B_LINEAR]->cols
					       * table[_CALIBRATION_BLACK_LEVEL_B_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_BLACK_LEVEL_R_FS_HDR, COMMAND_SET, table[_CALIBRATION_BLACK_LEVEL_R_FS_HDR]->ptr,
					       table[_CALIBRATION_BLACK_LEVEL_R_FS_HDR]->rows * table[_CALIBRATION_BLACK_LEVEL_R_FS_HDR]->cols
					       * table[_CALIBRATION_BLACK_LEVEL_R_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_BLACK_LEVEL_GR_FS_HDR, COMMAND_SET, table[_CALIBRATION_BLACK_LEVEL_GR_FS_HDR]->ptr,
					       table[_CALIBRATION_BLACK_LEVEL_GR_FS_HDR]->rows * table[_CALIBRATION_BLACK_LEVEL_GR_FS_HDR]->cols
					       * table[_CALIBRATION_BLACK_LEVEL_GR_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_BLACK_LEVEL_GB_FS_HDR, COMMAND_SET, table[_CALIBRATION_BLACK_LEVEL_GB_FS_HDR]->ptr,
					       table[_CALIBRATION_BLACK_LEVEL_GB_FS_HDR]->rows * table[_CALIBRATION_BLACK_LEVEL_GB_FS_HDR]->cols
					       * table[_CALIBRATION_BLACK_LEVEL_GB_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_BLACK_LEVEL_B_FS_HDR, COMMAND_SET, table[_CALIBRATION_BLACK_LEVEL_B_FS_HDR]->ptr,
					       table[_CALIBRATION_BLACK_LEVEL_B_FS_HDR]->rows * table[_CALIBRATION_BLACK_LEVEL_B_FS_HDR]->cols
					       * table[_CALIBRATION_BLACK_LEVEL_B_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_GAMMA_LINEAR, COMMAND_SET, table[_CALIBRATION_GAMMA_LINEAR]->ptr,
					       table[_CALIBRATION_GAMMA_LINEAR]->rows * table[_CALIBRATION_GAMMA_LINEAR]->cols
					       * table[_CALIBRATION_GAMMA_LINEAR]->width, &ret);
			apical_api_calibration(CALIBRATION_GAMMA_FS_HDR, COMMAND_SET, table[_CALIBRATION_GAMMA_FS_HDR]->ptr,
					       table[_CALIBRATION_GAMMA_FS_HDR]->rows * table[_CALIBRATION_GAMMA_FS_HDR]->cols
					       * table[_CALIBRATION_GAMMA_FS_HDR]->width, &ret);
			apical_api_calibration(CALIBRATION_IRIDIX_RGB2REC709, COMMAND_SET, table[_CALIBRATION_IRIDIX_RGB2REC709]->ptr,
					       table[_CALIBRATION_IRIDIX_RGB2REC709]->rows * table[_CALIBRATION_IRIDIX_RGB2REC709]->cols
					       * table[_CALIBRATION_IRIDIX_RGB2REC709]->width, &ret);
			apical_api_calibration(CALIBRATION_IRIDIX_REC709TORGB, COMMAND_SET, table[_CALIBRATION_IRIDIX_REC709TORGB]->ptr,
					       table[_CALIBRATION_IRIDIX_REC709TORGB]->rows * table[_CALIBRATION_IRIDIX_REC709TORGB]->cols
					       * table[_CALIBRATION_IRIDIX_REC709TORGB]->width, &ret);
			apical_api_calibration(CALIBRATION_IRIDIX_ASYMMETRY, COMMAND_SET, table[_CALIBRATION_IRIDIX_ASYMMETRY]->ptr,
					       table[_CALIBRATION_IRIDIX_ASYMMETRY]->rows * table[_CALIBRATION_IRIDIX_ASYMMETRY]->cols
					       * table[_CALIBRATION_IRIDIX_ASYMMETRY]->width, &ret);
			apical_api_calibration(CALIBRATION_DEFECT_PIXELS, COMMAND_SET, table[_CALIBRATION_DEFECT_PIXELS]->ptr,
					       table[_CALIBRATION_DEFECT_PIXELS]->rows * table[_CALIBRATION_DEFECT_PIXELS]->cols
					       * table[_CALIBRATION_DEFECT_PIXELS]->width, &ret);

			/* green equalization */
			apical_isp_raw_frontend_ge_strength_write(customer->ge_strength);
			apical_isp_raw_frontend_ge_threshold_write(customer->ge_threshold);
			apical_isp_raw_frontend_ge_slope_write(customer->ge_slope);
			apical_isp_raw_frontend_ge_sens_write(customer->ge_sensitivity);

			/* dpc configuration	 */
			apical_isp_raw_frontend_dp_enable_write(customer->dp_module);
			apical_isp_raw_frontend_hpdev_threshold_write(customer->hpdev_threshold);
			apical_isp_raw_frontend_line_thresh_write(customer->line_threshold);
			apical_isp_raw_frontend_hp_blend_write(customer->hp_blend);

			apical_isp_demosaic_vh_slope_write(customer->dmsc_vh_slope);
			apical_isp_demosaic_aa_slope_write(customer->dmsc_aa_slope);
			apical_isp_demosaic_va_slope_write(customer->dmsc_va_slope);
			apical_isp_demosaic_uu_slope_write(customer->dmsc_uu_slope);
			apical_isp_demosaic_sat_slope_write(customer->dmsc_sat_slope);
			apical_isp_demosaic_vh_thresh_write(customer->dmsc_vh_threshold);
			apical_isp_demosaic_aa_thresh_write(customer->dmsc_aa_threshold);
			apical_isp_demosaic_va_thresh_write(customer->dmsc_va_threshold);
			apical_isp_demosaic_uu_thresh_write(customer->dmsc_uu_threshold);
			apical_isp_demosaic_sat_thresh_write(customer->dmsc_sat_threshold);
			apical_isp_demosaic_vh_offset_write(customer->dmsc_vh_offset);
			apical_isp_demosaic_aa_offset_write(customer->dmsc_aa_offset);
			apical_isp_demosaic_va_offset_write(customer->dmsc_va_offset);
			apical_isp_demosaic_uu_offset_write(customer->dmsc_uu_offset);
			apical_isp_demosaic_sat_offset_write(customer->dmsc_sat_offset);
			apical_isp_demosaic_lum_thresh_write(customer->dmsc_luminance_thresh);
			apical_isp_demosaic_np_offset_write(customer->dmsc_np_offset);
			apical_isp_demosaic_dmsc_config_write(customer->dmsc_config);
			apical_isp_demosaic_ac_thresh_write(customer->dmsc_ac_threshold);
			apical_isp_demosaic_ac_slope_write(customer->dmsc_ac_slope);
			apical_isp_demosaic_ac_offset_write(customer->dmsc_ac_offset);
			apical_isp_demosaic_fc_slope_write(customer->dmsc_fc_slope);
			apical_isp_demosaic_fc_alias_slope_write(customer->dmsc_fc_alias_slope);
			apical_isp_demosaic_fc_alias_thresh_write(customer->dmsc_fc_alias_thresh);
			apical_isp_demosaic_np_off_write(customer->dmsc_np_off);
			apical_isp_demosaic_np_off_reflect_write(customer->dmsc_np_reflect);

			apical_isp_temper_recursion_limit_write(customer->temper_recursion_limit);
			apical_isp_frame_stitch_short_thresh_write(customer->wdr_short_thresh);
			apical_isp_frame_stitch_long_thresh_write(customer->wdr_long_thresh);
			apical_isp_frame_stitch_exposure_ratio_write(customer->wdr_expo_ratio_thresh);
			apical_isp_frame_stitch_stitch_correct_write(customer->wdr_stitch_correct);
			apical_isp_frame_stitch_stitch_error_thresh_write(customer->wdr_stitch_error_thresh);
			apical_isp_frame_stitch_stitch_error_limit_write(customer->wdr_stitch_error_limit);
			apical_isp_frame_stitch_black_level_out_write(customer->wdr_stitch_bl_long);
			apical_isp_frame_stitch_black_level_short_write(customer->wdr_stitch_bl_short);
			apical_isp_frame_stitch_black_level_long_write(customer->wdr_stitch_bl_output);

			/* Max ISP Digital Gain */
			api.type = TSYSTEM;
			api.dir = COMMAND_SET;
			api.value = customer->max_isp_dgain;
			api.id = SYSTEM_MAX_ISP_DIGITAL_GAIN;

			status = apical_command(api.type, api.id, api.value, api.dir, &reason);
			if(status != ISP_SUCCESS) {
				ISP_PRINT(ISP_WARNING_LEVEL,"Custom set max isp digital gain failure!reture value is %d,reason is %d\n",status,reason);
			}

			/* Max Sensor Analog Gain */
			api.type = TSYSTEM;
			api.dir = COMMAND_SET;
			api.value = customer->max_sensor_again;
			api.id = SYSTEM_MAX_SENSOR_ANALOG_GAIN;

			status = apical_command(api.type, api.id, api.value, api.dir, &reason);
			if(status != ISP_SUCCESS) {
				ISP_PRINT(ISP_WARNING_LEVEL,"Custom set max isp digital gain failure!reture value is %d,reason is %d\n",status,reason);
			}

			/* modify the node */
			api.type = TIMAGE;
			api.dir = COMMAND_GET;
			api.id = WDR_MODE_ID;
			api.value = -1;
			status = apical_command(api.type, api.id, api.value, api.dir, &reason);
			if(status != ISP_SUCCESS) {
				ISP_PRINT(ISP_WARNING_LEVEL,"Get WDR mode failure!reture value is %d,reason is %d\n",status,reason);
			}

			if (reason == IMAGE_WDR_MODE_LINEAR) {
				stab.global_minimum_sinter_strength = *((uint16_t *)(table[ _CALIBRATION_SINTER_STRENGTH_LINEAR]->ptr) + 1);
				stab.global_maximum_sinter_strength = *((uint16_t *)(table[ _CALIBRATION_SINTER_STRENGTH_LINEAR]->ptr) + table[_CALIBRATION_SINTER_STRENGTH_LINEAR]->rows * table[_CALIBRATION_SINTER_STRENGTH_LINEAR]->cols -1 );

				stab.global_maximum_directional_sharpening = *((uint16_t *)(table[ _CALIBRATION_SHARP_ALT_D_LINEAR]->ptr) + 1);
				stab.global_minimum_directional_sharpening = *((uint16_t *)(table[ _CALIBRATION_SHARP_ALT_D_LINEAR]->ptr) + table[_CALIBRATION_SHARP_ALT_D_LINEAR]->rows * table[_CALIBRATION_SHARP_ALT_D_LINEAR]->cols -1 );

				stab.global_maximum_un_directional_sharpening = *((uint16_t *)(table[ _CALIBRATION_SHARP_ALT_UD_LINEAR]->ptr) + 1);
				stab.global_minimum_un_directional_sharpening = *((uint16_t *)(table[ _CALIBRATION_SHARP_ALT_UD_LINEAR]->ptr) + table[_CALIBRATION_SHARP_ALT_UD_LINEAR]->rows * table[_CALIBRATION_SHARP_ALT_UD_LINEAR]->cols -1 );

				stab.global_maximum_iridix_strength = *(uint8_t *)(table[_CALIBRATION_IRIDIX_STRENGTH_MAXIMUM_LINEAR]->ptr);
			} else if (reason == IMAGE_WDR_MODE_FS_HDR) {
				stab.global_minimum_sinter_strength = *((uint16_t *)(table[ _CALIBRATION_SINTER_STRENGTH_FS_HDR]->ptr) + 1);
				stab.global_maximum_sinter_strength = *((uint16_t *)(table[ _CALIBRATION_SINTER_STRENGTH_FS_HDR]->ptr) + table[_CALIBRATION_SINTER_STRENGTH_LINEAR]->rows * table[_CALIBRATION_SINTER_STRENGTH_LINEAR]->cols -1 );

				stab.global_maximum_directional_sharpening = *((uint16_t *)(table[ _CALIBRATION_SHARP_ALT_D_FS_HDR]->ptr) + 1);
				stab.global_minimum_directional_sharpening = *((uint16_t *)(table[ _CALIBRATION_SHARP_ALT_D_FS_HDR]->ptr) + table[_CALIBRATION_SHARP_ALT_D_LINEAR]->rows * table[_CALIBRATION_SHARP_ALT_D_LINEAR]->cols -1 );

				stab.global_maximum_un_directional_sharpening = *((uint16_t *)(table[ _CALIBRATION_SHARP_ALT_UD_FS_HDR]->ptr) + 1);
				stab.global_minimum_un_directional_sharpening = *((uint16_t *)(table[ _CALIBRATION_SHARP_ALT_UD_FS_HDR]->ptr) + table[_CALIBRATION_SHARP_ALT_UD_LINEAR]->rows * table[_CALIBRATION_SHARP_ALT_UD_LINEAR]->cols -1 );

				stab.global_maximum_iridix_strength = *(uint8_t *)(table[_CALIBRATION_IRIDIX_STRENGTH_MAXIMUM_WDR]->ptr);
			}
			stab.global_minimum_temper_strength = *((uint16_t *)(table[ _CALIBRATION_TEMPER_STRENGTH]->ptr) + 1);
			stab.global_maximum_temper_strength = *((uint16_t *)(table[ _CALIBRATION_TEMPER_STRENGTH]->ptr) + table[_CALIBRATION_TEMPER_STRENGTH]->rows * table[_CALIBRATION_TEMPER_STRENGTH]->cols -1 );
			stab.global_minimum_iridix_strength = *(uint8_t *)(table[_CALIBRATION_IRIDIX_MIN_MAX_STR]->ptr);
			apical_isp_nr_reapply(table, GFP_ATOMIC);

			spin_lock_irqsave(&t20_isp_top_lock, top_flags);
			tmp_top = ((APICAL_READ_32(0x40) | top_set) & ~top_clr) | top_or;
			APICAL_WRITE_32(0x40, tmp_top);
			/* if it is T20,the FR is corresponding to DS2 in bin file. */
			if (customer->top & (1 << 19)){
#if TX_ISP_EXIST_FR_CHANNEL
				apical_isp_top_bypass_fr_gamma_rgb_write(0);
				apical_isp_fr_gamma_rgb_enable_write(1);
#endif
#if TX_ISP_EXIST_DS2_CHANNEL
				apical_isp_top_bypass_ds2_gamma_rgb_write(0);
				apical_isp_ds2_gamma_rgb_enable_write(1);
#endif
			} else {
#if TX_ISP_EXIST_FR_CHANNEL
				apical_isp_top_bypass_fr_gamma_rgb_write(1);
				apical_isp_fr_gamma_rgb_enable_write(0);
#endif
#if TX_ISP_EXIST_DS2_CHANNEL
				apical_isp_top_bypass_ds2_gamma_rgb_write(1);
				apical_isp_ds2_gamma_rgb_enable_write(0);
#endif
			}

			if ((customer->top) & (1 << 20)){
#if TX_ISP_EXIST_FR_CHANNEL
				apical_isp_top_bypass_fr_sharpen_write(0);
				apical_isp_fr_sharpen_enable_write(1);
#endif
#if TX_ISP_EXIST_DS2_CHANNEL
				apical_isp_top_bypass_ds2_sharpen_write(0);
				apical_isp_ds2_sharpen_enable_write(1);
#endif
			} else {
#if TX_ISP_EXIST_FR_CHANNEL
				apical_isp_fr_sharpen_enable_write(1);
				apical_isp_top_bypass_fr_sharpen_write(0);
#endif
#ifdef TX_ISP_EXIST_DS2_CHANNEL
				apical_isp_top_bypass_ds2_sharpen_write(1);
				apical_isp_ds2_sharpen_enable_write(0);
#endif
			}
			if ((customer->top) & (1 << 27))
				apical_isp_ds1_sharpen_enable_write(1);
			else
				apical_isp_ds1_sharpen_enable_write(0);
			spin_unlock_irqrestore(&t20_isp_top_lock, top_flags);
		}
		ctrls->daynight = dn;
		/* #284 L5: the flip guard holds a value of the old curve */
		tx_isp_t20_ae_curve_hold_reset();
	}
	local_irq_restore(dn_flags);
	t2x_csc_reapply(core);
	return ret;
}

/*
 * openimp #1089: the day/night work item.  tuning->mlock is the lock of
 * the tuning node (vfd->lock): it serialises the switch against every
 * tuning ioctl, which may otherwise sit preempted in the middle of an
 * apical_api_calibration() when the work runs.  No path that holds mlock
 * waits for this work (cancel_work_sync callers: core init(0) and the
 * core release, neither under mlock).
 */
int apical_isp_day_or_night_switch(struct tx_isp_core_device *core)
{
	image_tuning_vdrv_t *tuning = video_get_drvdata(core->tun);
	int ret;

	mutex_lock(&tuning->mlock);
	ret = apical_isp_day_or_night_s_ctrl_internal(core);
	mutex_unlock(&tuning->mlock);
	return ret;
}

T20_CORE_FN int apical_isp_day_or_night_s_ctrl(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct video_device *video = core->tun;
	TXispPrivParamManage *param = core->param;
	image_tuning_vdrv_t *tuning = video_get_drvdata(video);
	struct image_tuning_ctrls *ctrls = &(tuning->ctrls);
	int ret = ISP_SUCCESS;

	ISP_CORE_MODE_DN_E dn;
	if (copy_from_user(&dn, (const void __user *)control->value, sizeof(ISP_CORE_MODE_DN_E)))
		return -EFAULT;
	/* dn indexes param->isp_param[] in every table/AWB handler. */
	if ((unsigned int)dn >= ISP_CORE_RUNING_MODE_BUTT)
		return -EINVAL;
	if(!param){
		v4l2_err(tuning->video->v4l2_dev,"Can't get the parameters of isp tuning!\n");
		return -ISP_ERROR;
	}
	if(dn != ctrls->daynight){
		ctrls->daynight = dn;
		core->isp_daynight_switch = 1;
	}
	return ret;
}

T20_CORE_FN int apical_isp_stab_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_stab_attr stab_attr;
	memset(&stab_attr, 0, sizeof(stab_attr));
	memcpy(&stab_attr.stab, &stab, sizeof(stab));
	if (copy_to_user((void __user*)control->value, &stab_attr, sizeof(stab_attr)))
		return -EFAULT;
	return 0;
}
#define SYSTEM_TAB_ITEM(x) if (stab_attr.stab_ctrl.ctrl_##x) stab.x = stab_attr.stab.x

T20_CORE_FN int apical_isp_stab_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_core_stab_attr stab_attr;
	if (copy_from_user(&stab_attr, (const void __user*)control->value, sizeof(stab_attr)))
		return -EFAULT;
	SYSTEM_TAB_ITEM(global_freeze_firmware);
	SYSTEM_TAB_ITEM(global_manual_exposure);
	SYSTEM_TAB_ITEM(global_manual_exposure_ratio);
	SYSTEM_TAB_ITEM(global_manual_integration_time);
	SYSTEM_TAB_ITEM(global_manual_sensor_analog_gain);
	SYSTEM_TAB_ITEM(global_manual_sensor_digital_gain);
	SYSTEM_TAB_ITEM(global_manual_isp_digital_gain);
	SYSTEM_TAB_ITEM(global_manual_directional_sharpening);
	SYSTEM_TAB_ITEM(global_manual_un_directional_sharpening);
	SYSTEM_TAB_ITEM(global_manual_iridix);
	SYSTEM_TAB_ITEM(global_manual_sinter);
	SYSTEM_TAB_ITEM(global_manual_temper);
	SYSTEM_TAB_ITEM(global_manual_awb);
	SYSTEM_TAB_ITEM(global_antiflicker_enable);
	SYSTEM_TAB_ITEM(global_slow_frame_rate_enable);
	SYSTEM_TAB_ITEM(global_manual_saturation);
	SYSTEM_TAB_ITEM(global_manual_exposure_time);
	SYSTEM_TAB_ITEM(global_exposure_dark_target);
	SYSTEM_TAB_ITEM(global_exposure_bright_target);
	SYSTEM_TAB_ITEM(global_exposure_ratio);
	SYSTEM_TAB_ITEM(global_max_exposure_ratio);
	SYSTEM_TAB_ITEM(global_integration_time);
	SYSTEM_TAB_ITEM(global_max_integration_time);
	SYSTEM_TAB_ITEM(global_sensor_analog_gain);
	SYSTEM_TAB_ITEM(global_max_sensor_analog_gain);
	SYSTEM_TAB_ITEM(global_sensor_digital_gain);
	SYSTEM_TAB_ITEM(global_max_sensor_digital_gain);
	SYSTEM_TAB_ITEM(global_isp_digital_gain);
	SYSTEM_TAB_ITEM(global_max_isp_digital_gain);
	SYSTEM_TAB_ITEM(global_directional_sharpening_target);
	SYSTEM_TAB_ITEM(global_maximum_directional_sharpening);
	SYSTEM_TAB_ITEM(global_minimum_directional_sharpening);
	SYSTEM_TAB_ITEM(global_un_directional_sharpening_target);
	SYSTEM_TAB_ITEM(global_maximum_un_directional_sharpening);
	SYSTEM_TAB_ITEM(global_minimum_un_directional_sharpening);
	SYSTEM_TAB_ITEM(global_iridix_strength_target);
	SYSTEM_TAB_ITEM(global_maximum_iridix_strength);
	SYSTEM_TAB_ITEM(global_minimum_iridix_strength);
	SYSTEM_TAB_ITEM(global_sinter_threshold_target);
	SYSTEM_TAB_ITEM(global_maximum_sinter_strength);
	SYSTEM_TAB_ITEM(global_minimum_sinter_strength);
	SYSTEM_TAB_ITEM(global_temper_threshold_target);
	SYSTEM_TAB_ITEM(global_maximum_temper_strength);
	SYSTEM_TAB_ITEM(global_minimum_temper_strength);
	SYSTEM_TAB_ITEM(global_awb_red_gain);
	SYSTEM_TAB_ITEM(global_awb_blue_gain);
	SYSTEM_TAB_ITEM(global_saturation_target);
	SYSTEM_TAB_ITEM(global_anti_flicker_frequency);
	SYSTEM_TAB_ITEM(global_ae_compensation);
	SYSTEM_TAB_ITEM(global_calibrate_bad_pixels);
	SYSTEM_TAB_ITEM(global_dis_x);
	SYSTEM_TAB_ITEM(global_dis_y);
	return 0;
}
/*
 * Calibration LUTs are a few KiB at most; cap the user-supplied geometry well
 * above that so a bogus rows*cols*width never sizes a kmalloc.  The firmware
 * still requires the exact table size.
 */
#define ISP_TABLE_MAX_BYTES	(64 * 1024)

static int apical_isp_table_size(unsigned int rows, unsigned int cols,
				 unsigned int width, unsigned int *size)
{
	unsigned long long bytes = (unsigned long long)rows * cols * width;

	if (!bytes || bytes > ISP_TABLE_MAX_BYTES)
		return -EINVAL;
	*size = (unsigned int)bytes;
	return 0;
}

T20_CORE_FN LookupTable **apical_isp_table_current(struct tx_isp_core_device *core)
{
	TXispPrivParamManage *param = core->param;
	image_tuning_vdrv_t *tuning = video_get_drvdata(core->tun);
	ISP_CORE_MODE_DN_E dn = tuning->ctrls.daynight;

	if (!param || dn >= ISP_CORE_RUNING_MODE_BUTT)
		return NULL;
	return param->isp_param[dn].calibrations;
}

T20_CORE_FN int apical_isp_table_g_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	LookupTable **table = apical_isp_table_current(core);
	LookupTable *t;
	struct isp_table_info tinfo;
	unsigned int size = 0;
	unsigned int tid;
	int ret = ISP_SUCCESS;
	void *data;

	if (!table)
		return -ENODEV;
	if (copy_from_user(&tinfo, (const void __user*)control->value, sizeof(tinfo)))
		return -EFAULT;

	switch(tinfo.id) {
	case CALIBRATION_TEMPER_STRENGTH:
		tid = _CALIBRATION_TEMPER_STRENGTH;
		break;
	case CALIBRATION_SINTER_STRENGTH_LINEAR:
		tid = _CALIBRATION_SINTER_STRENGTH_LINEAR;
		break;
	case CALIBRATION_DP_SLOPE_LINEAR:
		tid = _CALIBRATION_DP_SLOPE_LINEAR;
		break;
	default:
		return -EINVAL;
	}
	t = table[tid];
	if (!t || !t->ptr)
		return -ENODEV;
	tinfo.rows = t->rows;
	tinfo.cols = t->cols;
	tinfo.width = t->width;
	if (apical_isp_table_size(t->rows, t->cols, t->width, &size))
		return -EINVAL;

	if (copy_to_user((void __user*)control->value, &tinfo, sizeof(tinfo)))
		return -EFAULT;
	if (NULL == tinfo.ptr)
		return 0;

	if (0 != tinfo.tsource) {
		if (copy_to_user((void __user*)tinfo.ptr, t->ptr, size))
			return -EFAULT;
		return 0;
	}

	/*
	 * Live firmware copy.  The SDK passed the user pointer straight to the
	 * firmware memcpy (a kernel write through an unchecked user address)
	 * and then overwrote the result with the zeroed bounce buffer.
	 */
	data = kzalloc(size, GFP_KERNEL);
	if (!data)
		return -ENOMEM;
	apical_api_calibration(tinfo.id, COMMAND_GET, data, size, &ret);
	if (ret != 0)
		ret = -EINVAL;
	else if (copy_to_user((void __user*)tinfo.ptr, data, size))
		ret = -EFAULT;
	kfree(data);
	return ret;
}

T20_CORE_FN int apical_isp_table_s_attr(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	struct isp_table_info tinfo;
	unsigned int size = 0;
	int ret = ISP_SUCCESS;
	void *data;

	if (!apical_isp_table_current(core))
		return -ENODEV;
	if (copy_from_user(&tinfo, (const void __user*)control->value, sizeof(tinfo)))
		return -EFAULT;
	if (NULL == tinfo.ptr)
		return -EINVAL;
	if (apical_isp_table_size(tinfo.rows, tinfo.cols, tinfo.width, &size))
		return -EINVAL;

	data = kmalloc(size, GFP_KERNEL);
	if (!data)
		return -ENOMEM;
	if (copy_from_user(data, (const void __user*)tinfo.ptr, size)) {
		kfree(data);
		return -EFAULT;
	}
	/* The firmware rejects unknown ids and any size but the table's own. */
	apical_api_calibration(tinfo.id, COMMAND_SET, data, size, &ret);
	if (!ret)
		apical_isp_nr_capture(core, &tinfo, data);
	kfree(data);
	return ret ? -EINVAL : 0;
}
