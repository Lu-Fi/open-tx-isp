/* ISP core of the SDK of the T10 / T20: the files below /proc/jz/isp */
#include "tx_isp_t20_core_int.h"

/*
 * /proc/jz/isp/isp-m0: the T31-format "ISP INFO" block.
 *
 * The T20 OEM SDK only has isp_info (above, kept unchanged).  Every
 * day/night consumer reads isp-m0 and its labels/units:
 *   timps daynight.c (column-0 prefix, first match): ISP Runing Mode,
 *     SENSOR [Max] Integration Time, [MAX] SENSOR analog gain, SENSOR
 *     digital gain, [MAX] ISP digital gain, Brightness
 *   timps / thingino dn-isp-log ("^label", first match): same lines
 *   thingino daynightd (strstr, LAST match wins): the exposure and gain
 *     lines, ISP EV value[ log2| us], the ISP WB lines
 *   thingino isp-inspector ("^label"): SENSOR NAME .. Mirror/Flip
 *   thingino-devscripts daylightsample: ISP EV value us, SENSOR gains,
 *     ISP WB weighted r/bgain, ISP Runing Mode
 * so the labels, their order and their units follow T31's
 * tisp_isp_info_show.  Gains are log2 with 5 fractional bits (32 = 2x),
 * which is the unit of the apical system table (stab) the AE publishes.
 * Integration times are lines.  "ISP EV value log2" is log2(lines x
 * gain) with 16 fractional bits, "ISP EV value" its linear value and
 * "ISP EV value us" the integration time in microseconds.
 *
 * The maxima are the limits the running AE actually clamps to.  The
 * compact AE (t20_simple_ae=1) partitions exposure between
 * integration time and sensor analog gain only, up to the sensor
 * attribute limits and the SetMaxAgain ceiling (stab
 * global_max_sensor_analog_gain), and never applies sensor or ISP
 * digital gain, so
 * those maxima read 0 there; otherwise they are the stab limits the OEM
 * cmos allocators clamp to.
 */
#include "tx_isp_t20_ae_max.h"

extern bool tx_isp_t20_compact_ae_enabled(void);
extern uint32_t tx_isp_t20_ae_max_integration_time(void);
extern int t20_mesh_mirrored;
extern int t20_mesh_mode;

#define SOFT_VERSION "H201709151519"
#define FIRMWARE_VERSION "H01-380"

/* debug system node */
static int isp_info_show(struct seq_file *m, void *v)
{
	int len=0;
	struct tx_isp_core_device *core = m->private;
	struct tx_isp_video_in *vin = &core->vin;
	struct v4l2_mbus_framefmt *mbus = &core->vin.mbus;
	struct apical_isp_contrl *contrl = &core->contrl;
	apical_api_control_t api;
	unsigned char status = 0;
	int reason = 0;
	char *colorspace = NULL;
	char *ae_strategy = NULL;
	unsigned int flicker = 0;
	unsigned int temperature = 0;
	unsigned int sensor_again = 0;
	unsigned int max_sensor_again = 0;
	unsigned int sensor_dgain = 0;
	unsigned int max_sensor_dgain = 0;
	unsigned int isp_dgain = 0;
	unsigned int max_isp_dgain = 0;
	unsigned int gain_log2_id = 0;
	unsigned int total_gain = 0;
	unsigned int exposure_log2_id = 0;
	unsigned int saturation_target = 0;
	unsigned int saturation = 0;
	unsigned int contrast = 0;
	unsigned int sharpness = 0;
	unsigned int brightness = 0;
	int ret = 0;
	uint8_t evtolux = 0;


	len += seq_printf(m ,"****************** ISP INFO **********************\n");
	if (atomic_read(&core->state) < TX_ISP_STATE_RUN) {
		len += seq_printf(m ,"sensor doesn't work, please enable sensor\n");
		return len;
	}
	switch (contrl->pattern) {
		case APICAL_ISP_TOP_RGGB_START_R_GR_GB_B:
			colorspace = "RGGB";
			break;
		case APICAL_ISP_TOP_RGGB_START_GR_R_B_GB:
			colorspace = "GRBG";
			break;
		case APICAL_ISP_TOP_RGGB_START_GB_B_R_GR:
			colorspace = "GBRB";
			break;
		case APICAL_ISP_TOP_RGGB_START_B_GB_GR_R:
			colorspace = "BGGR";
			break;
		default:
			colorspace = "The format of isp input is RGB or YUV422";
			break;
	}
	api.type = TALGORITHMS;
	api.dir = COMMAND_GET;
	api.id = ANTIFLICKER_MODE_ID;
	api.value = 0;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	flicker = reason;

	api.id = AWB_TEMPERATURE_ID;
	api.value = 0;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	temperature = reason * 100;

	api.id = AE_SPLIT_PRESET_ID;
	api.value = 0;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	switch (reason) {
		case AE_SPLIT_BALANCED:
			ae_strategy = "AE_SPLIT_BALANCED";
			break;
		case AE_SPLIT_INTEGRATION_PRIORITY:
			ae_strategy = "AE_SPLIT_INTEGRATION_PRIORITY";
			break;
		default:
			ae_strategy = "AE_STRATEGY_BUTT";
			break;
	}

	api.type = TSYSTEM;
	api.dir = COMMAND_GET;
	api.value = 0;
	api.id = SYSTEM_SENSOR_ANALOG_GAIN;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	sensor_again = reason;

	api.id = SYSTEM_MAX_SENSOR_ANALOG_GAIN;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	max_sensor_again = reason;

	api.id = SYSTEM_SENSOR_DIGITAL_GAIN;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	sensor_dgain = reason;

	api.id = SYSTEM_MAX_SENSOR_DIGITAL_GAIN;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	max_sensor_dgain = reason;

	api.id = SYSTEM_ISP_DIGITAL_GAIN;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	isp_dgain = reason;

	api.id = SYSTEM_MAX_ISP_DIGITAL_GAIN;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	max_isp_dgain = reason;

	api.id = SYSTEM_SATURATION_TARGET;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	saturation_target = reason;

	api.type = CALIBRATION;
	api.id = GAIN_LOG2_ID;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	gain_log2_id = reason;

	api.id = EXPOSURE_LOG2_ID;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	exposure_log2_id = reason;

	api.type = TSCENE_MODES;
	api.dir = COMMAND_GET;
	api.id = SHARPENING_STRENGTH_ID;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	sharpness = reason;

	api.id = BRIGHTNESS_STRENGTH_ID;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	brightness = reason;

	api.id = SATURATION_STRENGTH_ID;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	saturation = reason;

	api.id = CONTRAST_STRENGTH_ID;
	status = apical_command(api.type, api.id, api.value, api.dir, &reason);
	contrast = reason;

	apical_api_calibration(CALIBRATION_EVTOLUX_PROBABILITY_ENABLE,COMMAND_GET,(void *) (&evtolux), 1, &ret);
	total_gain =  stab.global_sensor_analog_gain  + stab.global_sensor_digital_gain + stab.global_isp_digital_gain;
	total_gain = math_exp2(total_gain, 5, 8);

	len += seq_printf(m ,"Software Version : %s\n", SOFT_VERSION);
	len += seq_printf(m ,"Firmware Version : %s\n", FIRMWARE_VERSION);
	len += seq_printf(m ,"SENSOR NAME : %s\n", vin->attr->name);
	len += seq_printf(m ,"SENSOR OUTPUT WIDTH : %d\n", mbus->width);
	len += seq_printf(m ,"SENSOR OUTPUT HEIGHT : %d\n", mbus->height);
	len += seq_printf(m ,"SENSOR OUTPUT RAW PATTERN : %s\n", colorspace);
	len += seq_printf(m ,"SENSOR Integration Time : %d lines\n", stab.global_integration_time);
	len += seq_printf(m ,"ISP Top Value : 0x%x\n", APICAL_READ_32(0x40));
	len += seq_printf(m ,"ISP Runing Mode : %s\n", ((apical_isp_ds1_cs_conv_clip_min_uv_read() == 512) ? "Night" : "Day"));
	len += seq_printf(m ,"ISP OUTPUT FPS : %d / %d\n", vin->fps >> 16, vin->fps & 0xffff);
	len += seq_printf(m ,"SENSOR analog gain : %d\n", sensor_again);
	len += seq_printf(m ,"MAX SENSOR analog gain : %d\n", max_sensor_again);
	len += seq_printf(m ,"SENSOR digital gain : %d\n", sensor_dgain);
	len += seq_printf(m ,"MAX SENSOR digital gain : %d\n", max_sensor_dgain);
	len += seq_printf(m ,"ISP digital gain : %d\n", isp_dgain);
	len += seq_printf(m ,"MAX ISP digital gain : %d\n", max_isp_dgain);
	len += seq_printf(m ,"ISP gain log2 id : %d\n", gain_log2_id);
	len += seq_printf(m ,"ISP total gain : %d\n", total_gain);
	len += seq_printf(m ,"ISP exposure log2 id: %d\n", exposure_log2_id);
	len += seq_printf(m ,"ISP AE strategy: %s\n", ae_strategy);
	len += seq_printf(m ,"ISP Antiflicker : %d[0 means disable]\n", flicker);
	len += seq_printf(m ,"Evtolux Probability Enable  : %d\n", evtolux);
	len += seq_printf(m ,"ISP WB Gain00 : %d\n", apical_isp_white_balance_gain_00_read());
	len += seq_printf(m ,"ISP WB Gain01 : %d\n", apical_isp_white_balance_gain_01_read());
	len += seq_printf(m ,"ISP WB Gain10 : %d\n", apical_isp_white_balance_gain_10_read());
	len += seq_printf(m ,"ISP WB Gain11 : %d\n", apical_isp_white_balance_gain_11_read());
	len += seq_printf(m ,"ISP WB rg : %d\n", apical_isp_metering_awb_rg_read());
	len += seq_printf(m ,"ISP WB bg : %d\n", apical_isp_metering_awb_bg_read());
	len += seq_printf(m ,"ISP WB Temperature : %d\n", temperature);
	len += seq_printf(m ,"ISP Black level 00 : %d\n", apical_isp_offset_black_00_read());
	len += seq_printf(m ,"ISP Black level 01 : %d\n", apical_isp_offset_black_01_read());
	len += seq_printf(m ,"ISP Black level 10 : %d\n", apical_isp_offset_black_10_read());
	len += seq_printf(m ,"ISP Black level 11 : %d\n", apical_isp_offset_black_11_read());
	len += seq_printf(m ,"ISP LSC mesh module : %s\n", apical_isp_mesh_shading_enable_read()?"enable":"disable");
	len += seq_printf(m ,"ISP LSC mesh blend mode : %d\n", apical_isp_mesh_shading_mesh_alpha_mode_read());
	len += seq_printf(m ,"ISP LSC mesh R table : %d\n", apical_isp_mesh_shading_mesh_alpha_bank_r_read());
	len += seq_printf(m ,"ISP LSC mesh G table : %d\n", apical_isp_mesh_shading_mesh_alpha_bank_g_read());
	len += seq_printf(m ,"ISP LSC mesh B table : %d\n", apical_isp_mesh_shading_mesh_alpha_bank_b_read());
	len += seq_printf(m ,"ISP LSC mesh R blend : %d\n", apical_isp_mesh_shading_mesh_alpha_r_read());
	len += seq_printf(m ,"ISP LSC mesh G blend : %d\n", apical_isp_mesh_shading_mesh_alpha_g_read());
	len += seq_printf(m ,"ISP LSC mesh B blend : %d\n", apical_isp_mesh_shading_mesh_alpha_b_read());
	len += seq_printf(m ,"ISP LSC mesh shading strength : %d\n", APICAL_READ_32(0x39c));
	len += seq_printf(m ,"ISP Sinter thresh1h : %d\n", apical_isp_sinter_thresh_1h_read());
	len += seq_printf(m ,"ISP Sinter thresh4h : %d\n", apical_isp_sinter_thresh_4h_read());
	len += seq_printf(m ,"ISP Sinter thresh1v : %d\n", apical_isp_sinter_thresh_1v_read());
	len += seq_printf(m ,"ISP Sinter thresh4v : %d\n", apical_isp_sinter_thresh_4v_read());
	len += seq_printf(m ,"ISP Sinter thresh short : %d\n", apical_isp_sinter_thresh_short_read());
	len += seq_printf(m ,"ISP Sinter thresh long : %d\n", apical_isp_sinter_thresh_long_read());
	len += seq_printf(m ,"ISP Sinter strength1 : %d\n", apical_isp_sinter_strength_1_read());
	len += seq_printf(m ,"ISP Sinter strength4 : %d\n", apical_isp_sinter_strength_4_read());
	len += seq_printf(m ,"ISP Temper thresh module :%s\n", apical_isp_temper_enable_read()?"enable":"disable");
	len += seq_printf(m ,"ISP Temper thresh short : %d\n", apical_isp_temper_thresh_short_read());
	len += seq_printf(m ,"ISP Temper thresh long : %d\n", apical_isp_temper_thresh_long_read());
	len += seq_printf(m ,"ISP Iridix strength : %d\n", apical_isp_iridix_strength_read());
	len += seq_printf(m ,"ISP Defect pixel threshold : %d\n", apical_isp_raw_frontend_dp_threshold_read());
	len += seq_printf(m ,"ISP Defect pixel slope : %d\n", apical_isp_raw_frontend_dp_slope_read());
	len += seq_printf(m ,"ISP sharpening directional : %d\n", apical_isp_demosaic_sharp_alt_d_read());
	len += seq_printf(m ,"ISP sharpening undirectional : %d\n", apical_isp_demosaic_sharp_alt_ud_read());
	len += seq_printf(m ,"ISP FR sharpen strength : %d\n", apical_isp_fr_sharpen_strength_read());
	len += seq_printf(m ,"ISP DS1 sharpen strength : %d\n", apical_isp_ds1_sharpen_strength_read());
#if TX_ISP_EXIST_DS2_CHANNEL
	len += seq_printf(m ,"ISP DS2 sharpen strength : %d\n", apical_isp_ds2_sharpen_strength_read());
#endif
	len += seq_printf(m ,"ISP CCM R_R : %d\n", apical_isp_matrix_rgb_coefft_r_r_read());
	len += seq_printf(m ,"ISP CCM R_G : %d\n", apical_isp_matrix_rgb_coefft_r_g_read());
	len += seq_printf(m ,"ISP CCM R_B : %d\n", apical_isp_matrix_rgb_coefft_r_b_read());
	len += seq_printf(m ,"ISP CCM G_R : %d\n", apical_isp_matrix_rgb_coefft_g_r_read());
	len += seq_printf(m ,"ISP CCM G_B : %d\n", apical_isp_matrix_rgb_coefft_g_b_read());
	len += seq_printf(m ,"ISP CCM G_G : %d\n", apical_isp_matrix_rgb_coefft_g_g_read());
	len += seq_printf(m ,"ISP CCM B_R : %d\n", apical_isp_matrix_rgb_coefft_b_r_read());
	len += seq_printf(m ,"ISP CCM B_G : %d\n", apical_isp_matrix_rgb_coefft_b_g_read());
	len += seq_printf(m ,"ISP CCM B_B : %d\n", apical_isp_matrix_rgb_coefft_b_b_read());
	len += seq_printf(m ,"Saturation Target : %d\n", saturation_target);
	len += seq_printf(m ,"Saturation : %d\n", saturation);
	len += seq_printf(m ,"Sharpness : %d\n", sharpness);
	len += seq_printf(m ,"Contrast : %d\n", contrast);
	len += seq_printf(m ,"Brightness : %d\n", brightness);

	return len;
}

T20_CORE_FN int dump_isp_info_open(struct inode *inode, struct file *file)
{
	return single_open_size(file, isp_info_show, PDE_DATA(inode),8192);
}

static unsigned int isp_m0_get(unsigned int type, unsigned int id)
{
	unsigned char status;
	int reason = 0;

	status = apical_command(type, id, 0, COMMAND_GET, &reason);
	return status == ISP_SUCCESS ? (unsigned int)reason : 0;
}

static int isp_m0_s16(unsigned int v)
{
	return (v & 0x8000) ? -(int)(v & 0x7fff) : (int)(v & 0x7fff);
}

static void isp_m0_show_ccm_lsc(struct seq_file *m)
{
	unsigned int top = APICAL_READ_32(0x40);
	unsigned int bank = APICAL_READ_32(0x394);
	unsigned int alpha = APICAL_READ_32(0x398);
	int c[9];
	int i;

	for (i = 0; i < 9; i++)
		c[i] = isp_m0_s16(APICAL_READ_32(0x480 + 4 * i) & 0xffff);

	seq_printf(m, "ISP CCM module : %s\n", (top & (1 << 17)) ? "Bypass" : "Enable");
	seq_printf(m, "ISP CCM : %d %d %d / %d %d %d / %d %d %d\n",
		   c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8]);
	seq_printf(m, "ISP LSC module : %s\n",
		   (top & (1 << 14)) ? "Bypass" :
		   (APICAL_READ_32(0x380) & 1) ? "Enable" : "Disable");
	seq_printf(m, "ISP LSC strength : %d\n", APICAL_READ_32(0x39c) & 0xffff);
	seq_printf(m, "ISP LSC CT bank : %d %d %d blend %d %d %d\n",
		   bank & 7, (bank >> 8) & 7, (bank >> 16) & 7,
		   alpha & 0xff, (alpha >> 8) & 0xff, (alpha >> 16) & 0xff);
	seq_printf(m, "ISP LSC mesh : mode %d, %s, ISP mirror %s\n",
		   t20_mesh_mode,
		   t20_mesh_mirrored < 0 ? "not loaded" :
		   t20_mesh_mirrored ? "mirrored" : "normal",
		   (top & 2) ? "Disable" : "Enable");
	seq_printf(m, "ISP Iridix module : %s\n", (top & (1 << 15)) ? "Bypass" : "Enable");
	seq_printf(m, "ISP Iridix strength : %d\n", APICAL_READ_32(0x3c4) & 0xff);
}

static int isp_m0_show(struct seq_file *m, void *v)
{
	struct tx_isp_core_device *core = m->private;
	struct tx_isp_video_in *vin = &core->vin;
	struct tx_isp_sensor_attribute *attr = vin->attr;
	struct v4l2_mbus_framefmt *mbus = &core->vin.mbus;
	struct apical_isp_contrl *contrl = &core->contrl;
	const char *colorspace;
	bool compact = tx_isp_t20_compact_ae_enabled();
	unsigned int max_it, again, max_again, dgain, max_dgain;
	unsigned int isp_dgain, max_isp_dgain;
	unsigned int ev_log2, ev, ev_us;
	unsigned int g00, g01, g10, g11, rgain, bgain;

	seq_printf(m, "****************** ISP INFO **********************\n");
	if (atomic_read(&core->state) < TX_ISP_STATE_RUN || !attr) {
		seq_printf(m, "sensor doesn't work, please enable sensor\n");
		return 0;
	}

	switch (contrl->pattern) {
	case APICAL_ISP_TOP_RGGB_START_R_GR_GB_B:
		colorspace = "RGGB";
		break;
	case APICAL_ISP_TOP_RGGB_START_GR_R_B_GB:
		colorspace = "GRBG";
		break;
	case APICAL_ISP_TOP_RGGB_START_GB_B_R_GR:
		colorspace = "GBRG";
		break;
	case APICAL_ISP_TOP_RGGB_START_B_GB_GR_R:
		colorspace = "BGGR";
		break;
	default:
		colorspace = "The format of isp input is RGB or YUV422";
		break;
	}

	again = isp_m0_get(TSYSTEM, SYSTEM_SENSOR_ANALOG_GAIN);
	dgain = isp_m0_get(TSYSTEM, SYSTEM_SENSOR_DIGITAL_GAIN);
	isp_dgain = isp_m0_get(TSYSTEM, SYSTEM_ISP_DIGITAL_GAIN);
	if (compact) {
		max_it = tx_isp_t20_ae_max_integration_time();
		/* the lower of sensor max and SetMaxAgain ceiling, on the
		 * table step the sensor allocator rounds it down to (jxh42
		 * ceiling 144: 142).  The 1/16-stop reserve is taken before
		 * the cap (#284), so the OEM plateau is unchanged. */
		max_again = t20_ae_m0_max_again_log2_5(attr->max_again,
				stab.global_max_sensor_analog_gain,
				attr->sensor_ctrl.alloc_again);
		max_dgain = 0;
		/* #246: the compact AE fills ISP digital gain up to
		 * SetMaxDgain (stab[33]) and the 4.8 register maximum
		 * (log2 just below 4.0, i.e. 127 in log2 <<5). */
		max_isp_dgain = min_t(unsigned int,
			stab.global_max_isp_digital_gain, 127);
	} else {
		/* the OEM AE clamps to the sensor limit: stab's 0xffff default
		 * ("no limit", T10 jxh42) is not the working ceiling (#611) */
		max_it = stab.global_max_integration_time;
		if (attr->max_integration_time &&
		    (!max_it || max_it > attr->max_integration_time))
			max_it = attr->max_integration_time;
		max_again = isp_m0_get(TSYSTEM, SYSTEM_MAX_SENSOR_ANALOG_GAIN);
		max_dgain = isp_m0_get(TSYSTEM, SYSTEM_MAX_SENSOR_DIGITAL_GAIN);
		max_isp_dgain = isp_m0_get(TSYSTEM, SYSTEM_MAX_ISP_DIGITAL_GAIN);
	}
	if (!max_it)
		max_it = attr->max_integration_time;
	ev_log2 = isp_m0_get(CALIBRATION, EXPOSURE_LOG2_ID);
	ev = math_exp2(ev_log2, 16, 0);
	ev_us = isp_m0_get(TALGORITHMS, AE_EXPOSURE_ID);

	g00 = apical_isp_white_balance_gain_00_read();
	g01 = apical_isp_white_balance_gain_01_read();
	g10 = apical_isp_white_balance_gain_10_read();
	g11 = apical_isp_white_balance_gain_11_read();
	/* R/G and B/G in 1/256 units, like T31's weighted gains */
	rgain = (g01 + g10) ? (g00 * 512) / (g01 + g10) : 0;
	bgain = (g01 + g10) ? (g11 * 512) / (g01 + g10) : 0;

	seq_printf(m, "Software Version : %s\n", SOFT_VERSION);
	seq_printf(m, "SENSOR NAME : %s\n", attr->name);
	seq_printf(m, "SENSOR OUTPUT WIDTH : %d\n", mbus->width);
	seq_printf(m, "SENSOR OUTPUT HEIGHT : %d\n", mbus->height);
	seq_printf(m, "ISP OUTPUT FPS : %d / %d\n", vin->fps >> 16, vin->fps & 0xffff);
	seq_printf(m, "SENSOR OUTPUT RAW PATTERN : %s\n", colorspace);
	seq_printf(m, "ISP Top Value : 0x%x\n", APICAL_READ_32(0x40));
	seq_printf(m, "ISP Runing Mode : %s\n",
		   apical_isp_ds1_cs_conv_clip_min_uv_read() == 512 ? "Night" : "Day");
	seq_printf(m, "ISP Custom Mode : %s\n", "Disable");
	/* WDR_MODE_ID reports the mode value (IMAGE_WDR_MODE_LINEAR = 0x0e,
	 * IMAGE_WDR_MODE_FS_HDR = 0x0f), not a flag: a linear sensor must
	 * read "Disable", as apical_isp_day_or_night_s_ctrl_internal()
	 * compares it. */
	seq_printf(m, "ISP WDR Mode : %s\n",
		   isp_m0_get(TIMAGE, WDR_MODE_ID) == IMAGE_WDR_MODE_FS_HDR ?
		   "Enable" : "Disable");
	seq_printf(m, "SENSOR Integration Time : %d lines\n", stab.global_integration_time);
	seq_printf(m, "SENSOR Max Integration Time : %d lines\n", max_it);
	seq_printf(m, "SENSOR analog gain : %d\n", again);
	seq_printf(m, "MAX SENSOR analog gain : %d\n", max_again);
	seq_printf(m, "SENSOR digital gain : %d\n", dgain);
	seq_printf(m, "MAX SENSOR digital gain : %d\n", max_dgain);
	seq_printf(m, "ISP digital gain : %d\n", isp_dgain);
	seq_printf(m, "MAX ISP digital gain : %d\n", max_isp_dgain);
	seq_printf(m, "ISP EV value: %d\n", ev);
	seq_printf(m, "ISP EV value log2: %d\n", ev_log2);
	seq_printf(m, "ISP EV value us: %d\n", ev_us);
	seq_printf(m, "ISP WB weighted rgain: %d\n", rgain);
	seq_printf(m, "ISP WB weighted bgain: %d\n", bgain);
	seq_printf(m, "ISP WB color temperature: %d\n",
		   isp_m0_get(TALGORITHMS, AWB_TEMPERATURE_ID) * 100);
	seq_printf(m, "Saturation : %d\n", isp_m0_get(TSCENE_MODES, SATURATION_STRENGTH_ID));
	seq_printf(m, "Sharpness : %d\n", isp_m0_get(TSCENE_MODES, SHARPENING_STRENGTH_ID));
	seq_printf(m, "Contrast : %d\n", isp_m0_get(TSCENE_MODES, CONTRAST_STRENGTH_ID));
	seq_printf(m, "Brightness : %d\n", isp_m0_get(TSCENE_MODES, BRIGHTNESS_STRENGTH_ID));
	seq_printf(m, "Antiflicker : %d\n", isp_m0_get(TALGORITHMS, ANTIFLICKER_MODE_ID));
	/* The hflip/vflip controls never reach the firmware's ORIENTATION
	 * nodes (they set core->hflip_state, applied as the ISP mirror at
	 * frame end, and core->vflip_state, applied as the DMA direction),
	 * so those nodes always read their init value; report what is
	 * applied instead. */
	seq_printf(m, "Mirror: %s, Flip: %s\n",
		   core->hflip_state ? "Enable" : "Disable",
		   core->vflip_state ? "Enable" : "Disable");
	isp_m0_show_ccm_lsc(m);
	return 0;
}

T20_CORE_FN int isp_m0_open(struct inode *inode, struct file *file)
{
	return single_open_size(file, isp_m0_show, PDE_DATA(inode), 4096);
}

/*
 * /proc/jz/isp/isp-frames (open driver only, #896): per output channel the
 * delivered frames, the vb2 "bank done without a buffer" count and the
 * frame writes the ISR cancelled because the next DMA bank had no buffer
 * (the application held both capture buffers past the next frame end).
 * The OEM driver counts none of them visibly.
 */
static int isp_frames_show(struct seq_file *m, void *v)
{
	struct tx_isp_core_device *core = m->private;
	int i;

	for (i = 0; i < ISP_MAX_OUTPUT_VIDEOS; i++) {
		struct tx_isp_frame_channel *chan = &core->chans[i];

		seq_printf(m, "ch%d state %d banks %u out %u lose %u dma_cancel %u\n",
			   i, chan->state, chan->usingbanks,
			   chan->video.out_frames, chan->video.lose_frames,
			   chan->dma_cancels);
	}
	return 0;
}

T20_CORE_FN int isp_frames_open(struct inode *inode, struct file *file)
{
	return single_open_size(file, isp_frames_show, PDE_DATA(inode), 1024);
}

/* gamma info */
static int isp_gamma_show(struct seq_file *m, void *v)
{
	int len = 0;
	int i = 0;
	int ret = 0;
	uint16_t gamma[129] = {0};

	struct tx_isp_core_device *core = m->private;

	if (atomic_read(&core->state) < TX_ISP_STATE_RUN) {
		len += seq_printf(m ,"sensor doesn't work, please enable sensor\n");
		return len;
	}

	apical_api_calibration(CALIBRATION_GAMMA_LINEAR, COMMAND_GET, gamma, 1*129*2, &ret);
	printk("ret = %d\n", ret);
	for (i = 0; i < 129; i++) {
		len += seq_printf(m ," %d", gamma[i]);
	}
	len += seq_printf(m ,"\n");
	return len;
}

T20_CORE_FN int dump_isp_gamma_open(struct inode *inode, struct file *file)
{
	return single_open_size(file, isp_gamma_show, PDE_DATA(inode),8192);
}

T20_CORE_FN ssize_t isp_gamma_put(struct file *file, const char __user *buffer, size_t count, loff_t *f_pos)
{
	struct seq_file *m = file->private_data;
	struct tx_isp_core_device *core = m->private;
	int i = 0;
	int ret = 0;
	uint16_t gamma[129] = {0};
	char *ps;
	char *pe;
	char *bufe;

	char *buf;

	/* #1959: the firmware tables and the ISP clock exist from init to deinit only */
	if (atomic_read(&core->state) < TX_ISP_STATE_START)
		return -EPERM;
	/* Every command fits a page; do not let a write size the allocation. */
	if (count > PAGE_SIZE)
		return -EINVAL;
	buf = kzalloc((count+1), GFP_KERNEL);
	if (!buf)
		return -ENOMEM;
	if (copy_from_user(buf, buffer, count)) {
		kfree(buf);
		return -EFAULT;
	}
	pr_debug("%s\n", buf);	/* #1098 P6 */

	ps = buf;
	pe = buf;
	bufe = buf + count;
	for (i = 0; i < (129+1); i++) {
		while((*ps)<'0'||(*ps)>'9')	{
			ps++;
			if ((uint32_t)ps >= (uint32_t)bufe) {
				if (129 != i) {
					goto err_gamma_parse;
				} else {
					goto end_gamma_parse;
				}

			}
		}
		if (i >= 129) {
			goto err_gamma_parse;
		}
		gamma[i] = simple_strtoull(ps, &pe, 0);
		ps = pe;
	}

end_gamma_parse:
	apical_api_calibration(CALIBRATION_GAMMA_LINEAR, COMMAND_SET, gamma, 1*129*2, &ret);
	printk("isp gamma set ok\n");
	kfree(buf);
	return count;

err_gamma_parse:
	printk("err_gamma_parse\n");
	kfree(buf);
	return count;
}

/* hilight func info */
static int isp_de_hilight_show(struct seq_file *m, void *v)
{
	int len = 0;
	struct tx_isp_core_device *core = m->private;
	struct v4l2_control ctrl;

	if (atomic_read(&core->state) < TX_ISP_STATE_RUN) {
		len += seq_printf(m ,"sensor doesn't work, please enable sensor\n");
		return len;
	}

	ctrl.id = IMAGE_TUNING_CID_HILIGHT_DEPRESS_STRENGTH;
	ctrl.value = 0;
#ifdef TX_ISP_T20_K7
	isp_core_ops_g_ctrl(&core->sd, &ctrl);
#else
	v4l2_subdev_call(&core->sd, core, g_ctrl, &ctrl);
#endif
	len += seq_printf(m ,"de_hilight_strength:%d\n", ctrl.value);

	len += seq_printf(m ,"hist0:%d\n", apical_isp_metering_hist_0_read());
	len += seq_printf(m ,"hist1:%d\n", apical_isp_metering_hist_1_read());
	len += seq_printf(m ,"hist3:%d\n", apical_isp_metering_hist_3_read());
	len += seq_printf(m ,"hist4:%d\n", apical_isp_metering_hist_4_read());

	return len;
}

T20_CORE_FN ssize_t isp_de_hilight_strength_set(struct file *file, const char __user *buffer, size_t count, loff_t *f_pos)
{
	unsigned v = 0;
	struct seq_file *m = file->private_data;
	struct tx_isp_core_device *core = m->private;
	struct v4l2_control ctrl;

	char *buf;

	/* Every command fits a page; do not let a write size the allocation. */
	if (count > PAGE_SIZE)
		return -EINVAL;
	buf = kzalloc((count+1), GFP_KERNEL);
	if (!buf)
		return -ENOMEM;
	if (copy_from_user(buf, buffer, count)) {
		kfree(buf);
		return -EFAULT;
	}
	v = simple_strtoull(buf, NULL, 0);
	ctrl.id = IMAGE_TUNING_CID_HILIGHT_DEPRESS_STRENGTH;
	ctrl.value = v;
#ifdef TX_ISP_T20_K7
	isp_core_ops_s_ctrl(&core->sd, &ctrl);
#else
	v4l2_subdev_call(&core->sd, core, s_ctrl, &ctrl);
#endif
	kfree(buf);
	return count;
}

T20_CORE_FN int dump_isp_de_hilight_open(struct inode *inode, struct file *file)
{
	return single_open_size(file, isp_de_hilight_show, PDE_DATA(inode),8192);
}
static uint8_t isp_cmd_buf[100];

static int isp_cmd_show(struct seq_file *m, void *v)
{
	int len = 0;
	struct tx_isp_core_device *core = m->private;
	if (atomic_read(&core->state) < TX_ISP_STATE_RUN) {
		len += seq_printf(m ,"sensor doesn't work, please enable sensor\n");
		return len;
	}

	len += seq_printf(m ,"%s\n", isp_cmd_buf);
	return len;
}

#ifdef CONFIG_VIDEO_ADV_DEBUG
int isp_sen_reg_read(struct tx_isp_core_device *core, uint32_t reg, uint32_t *val)
{
	int ret = 0;
	struct v4l2_device *v4l2_dev = core->sd.v4l2_dev;
	struct v4l2_subdev *sd;
	struct list_head *pos;
	int find = 0;
	struct tx_isp_video_in_device *vi = 0;
	struct tx_isp_sensor *active;
	struct v4l2_dbg_register dbg_reg;

	if (atomic_read(&core->state) < TX_ISP_STATE_RUN) {
		ret = -1;
		goto err_isp_state;
	}

	list_for_each(pos, &v4l2_dev->subdevs) {
		sd = list_entry(pos, struct v4l2_subdev, list);
		if (!strcmp(sd->name, "tx-isp-video-in")) {
			find = 1;
			break;
		}
	}
	if (1 != find) {
		ret = -1;
		goto err_find_video_in;
	}
	vi = sd_to_tx_video_in_device(sd);
	active = vi->active;
	if (NULL == active) {
		ret = -1;
		goto err_active_sensor;
	}
	memset(&dbg_reg, 0, sizeof(dbg_reg));
	dbg_reg.match.type = V4L2_CHIP_MATCH_SUBDEV;
	dbg_reg.reg = reg;
	v4l2_subdev_call(&active->sd, core, g_register, &dbg_reg);
	*val = dbg_reg.val;

	return ret;
err_active_sensor:
err_find_video_in:
err_isp_state:

	printk("##### err %s,%d\n", __func__, __LINE__);
	*val = 0;
	return ret;
}
static int isp_sen_reg_write(struct tx_isp_core_device *core, uint32_t reg, uint32_t val)
{
	int ret = 0;
	struct v4l2_device *v4l2_dev = core->sd.v4l2_dev;
	struct v4l2_subdev *sd;
	struct list_head *pos;
	int find = 0;
	struct tx_isp_video_in_device *vi = 0;
	struct tx_isp_sensor *active;
	struct v4l2_dbg_register dbg_reg;

	if (atomic_read(&core->state) < TX_ISP_STATE_RUN) {
		ret = -1;
		goto err_isp_state;
	}

	list_for_each(pos, &v4l2_dev->subdevs) {
		sd = list_entry(pos, struct v4l2_subdev, list);
		if (!strcmp(sd->name, "tx-isp-video-in")) {
			find = 1;
			break;
		}
	}
	if (1 != find) {
		ret = -1;
		goto err_find_video_in;
	}
	vi = sd_to_tx_video_in_device(sd);
	active = vi->active;
	if (NULL == active) {
		ret = -1;
		goto err_active_sensor;
	}
	memset(&dbg_reg, 0, sizeof(dbg_reg));
	dbg_reg.match.type = V4L2_CHIP_MATCH_SUBDEV;
	dbg_reg.reg = reg;
	dbg_reg.val = val;
	ret = v4l2_subdev_call(&active->sd, core, s_register, &dbg_reg);
	return ret;
err_active_sensor:
err_find_video_in:
err_isp_state:

	printk("##### err %s,%d\n", __func__, __LINE__);
	return ret;
}
#endif

T20_CORE_FN ssize_t isp_cmd_set(struct file *file, const char __user *buffer, size_t count, loff_t *f_pos)
{
	int ret = 0;
	struct seq_file *m = file->private_data;
	struct tx_isp_core_device *core = m->private;

	char *buf;

	/* Every command fits a page; do not let a write size the allocation. */
	if (count > PAGE_SIZE)
		return -EINVAL;
	/* #1098: +2, "w sen_reg" parses one byte past the command name */
	buf = kzalloc((count+2), GFP_KERNEL);
	if (!buf)
		return -ENOMEM;
	if (copy_from_user(buf, buffer, count)) {
		kfree(buf);
		return -EFAULT;
	}
#ifdef CONFIG_VIDEO_ADV_DEBUG
	if (!strncmp(buf, "r sen_reg", sizeof("r sen_reg")-1)) {
		unsigned reg = 0;
		unsigned val = 0;
		reg = simple_strtoull(buf+sizeof("r sen_reg"), NULL, 0);
		ret = isp_sen_reg_read(core, reg, &val);
		if (ret)
			printk("##### err %s.%d\n", __func__, __LINE__);
		printk("isp: sensor reg read 0x%x(0x%x)\n", reg, val);
		sprintf(isp_cmd_buf, "0x%x\n", val);
	} else if (!strncmp(buf, "w sen_reg", sizeof("w sen_reg")-1)) {
		unsigned reg = 0;
		unsigned val = 0;
		char *p = 0;
		reg = simple_strtoull(buf+sizeof("w sen_reg"), &p, 0);
		/* #1098: no value -> p is at the NUL, do not step past it */
		val = simple_strtoull(*p ? p+1 : p, NULL, 0);
		printk("isp: sensor reg write 0x%x(0x%x)\n", reg, val);
		ret = isp_sen_reg_write(core, reg, val);
		if (!ret)
			sprintf(isp_cmd_buf, "%s\n", "ok");
		else
			sprintf(isp_cmd_buf, "%s\n", "nok");
#else
		if (0) {
			;
#endif
		} else {
			sprintf(isp_cmd_buf, "null");
		}
		kfree(buf);
		return count;
}

T20_CORE_FN int isp_cmd_open(struct inode *inode, struct file *file)
{
	return single_open_size(file, isp_cmd_show, PDE_DATA(inode),8192);
}
