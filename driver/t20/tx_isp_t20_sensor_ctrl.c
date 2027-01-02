// SPDX-License-Identifier: GPL-2.0
/*
 * T20 / T10: the sensor side of the ISP firmware.
 *
 * Fills the callback table (sensor_control_t) the firmware unit calls for
 * gain, exposure time, mode and black level, from the attributes of the
 * attached sensor driver, and holds the compact AE that turns a total exposure
 * into sensor settings.  Sensor writes are only queued here (core->i2c_msgs);
 * the ISP interrupt thread sends them.
 *
 * The callbacks behave like stock tx-isp-t20.ko 0x14370..0x14934 (T10
 * 0x13bf0..0x141b4, the same code) and keep the symbol names of the module;
 * tests/t20_sensor_ctrl_1940.py runs both.
 */
#include <linux/bitops.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <apical-isp/apical.h>
#include <apical-isp/apical_calibrations.h>
#include <apical-isp/apical_configuration.h>
#include <apical-isp/apical_math.h>
#include "apical_modulation.h"
#include "sensor_drv.h"
#include "tx_isp_t20_ae_max.h"
#include "tx_isp_t20_units.h"

/* the sensor modules convert their gain tables with these */
EXPORT_SYMBOL(log2_fixed_to_fixed);
EXPORT_SYMBOL(math_exp2);

/* the attached ISP core, set by every core probe */
static struct tx_isp_core_device *ispcore;

/* ---- queued sensor registers ---- */

/*
 * attr->integration_time/again/dgain cache the values last queued for the
 * sensor so unchanged exposure is not rewritten every frame.  That cache only
 * describes the sensor while it keeps its registers.  Every IMP_ISP_AddSensor
 * re-probes the sensor (g_chip_ident pulses its reset GPIO) and
 * IMP_ISP_EnableSensor reloads its init table before SYNC_VIDEO_IN, so after a
 * streamer restart without a module reload the sensor runs at its power-on /
 * init-table exposure while the cache still holds the previous stream's
 * values.  Whenever the AE result then equals the cached one (e.g. the
 * minimum integration time and gain code 0 in a bright scene) nothing was
 * ever written again and AE stayed saturated.  Mark all three registers stale
 * when the sensor is (re)initialised; the next AE result is written
 * unconditionally.
 */
static unsigned long t20_sensor_regs_stale;
/* Telemetry: re-arms seen and writes issued only because of a re-arm. */
static unsigned int t20_sensor_rearm_count;
module_param(t20_sensor_rearm_count, uint, 0444);
static unsigned int t20_sensor_rearm_writes;
module_param(t20_sensor_rearm_writes, uint, 0444);

void tx_isp_t20_sensor_exposure_invalidate(struct tx_isp_core_device *core)
{
	/*
	 * Pending i2c_msgs are left alone: the next AE frame requeues every
	 * slot with its current value, which supersedes them.
	 */
	{
		int i;

		for (i = 0; i < TX_ISP_I2C_SET_BUTTON; i++)
			set_bit(i, &t20_sensor_regs_stale);
	}
	t20_sensor_rearm_count++;
}

static bool t20_sensor_reg_update(int slot, unsigned int *cached,
				  unsigned int value)
{
	bool stale = test_and_clear_bit(slot, &t20_sensor_regs_stale);

	if (*cached == value && !stale)
		return false;
	if (*cached == value)
		t20_sensor_rearm_writes++;
	*cached = value;
	ispcore->i2c_msgs[slot].value = value;
	ispcore->i2c_msgs[slot].flag = 1;
	return true;
}

/* ---- compact AE ---- */

/* Integration-time window (lines) the compact AE clamps to. */
static void t20_ae_integration_limits(const struct tx_isp_sensor_attribute *attr,
		uint32_t *min_integration, uint32_t *max_integration)
{
	uint32_t max;

	*min_integration = max_t(uint32_t, attr->min_integration_time,
				 attr->min_integration_time_native);
	max = attr->integration_time_limit;
	if (!max || (attr->max_integration_time_native &&
	    attr->max_integration_time_native < max))
		max = attr->max_integration_time_native;
	if (!max || (attr->max_integration_time &&
	    attr->max_integration_time < max))
		max = attr->max_integration_time;
	/*
	 * stab.global_max_integration_time is the AE exposure ceiling: seeded
	 * from the sensor on every SYNC_VIDEO_IN and lowered by the user through
	 * SetIntegrationTime(MODE_RANGE) (IMAGE_TUNING_CID_SYSTEM_TAB).  The OEM
	 * 3.12.0 AE honours it; the compact AE ignored it, so the cap had no
	 * effect.  Never below the sensor minimum.
	 */
	if (stab.global_max_integration_time &&
	    (!max || stab.global_max_integration_time < max))
		max = max_t(uint32_t, stab.global_max_integration_time,
			    *min_integration);
	*max_integration = max;
}

/* The compact AE's integration-time ceiling, for /proc/jz/isp/isp-m0;
 * 0 when no sensor is attached. */
uint32_t tx_isp_t20_ae_max_integration_time(void)
{
	struct tx_isp_sensor_attribute *attr;
	uint32_t min_integration, max_integration;

	if (!ispcore)
		return 0;
	attr = ispcore->vin.attr;
	if (!attr)
		return 0;
	t20_ae_integration_limits(attr, &min_integration, &max_integration);
	return max_integration;
}

/*
 * Compact AE bridge used while the recovered OEM AE state graph is being
 * retired.  Keep sensor limits and gain-code conversion in the SDK adapter:
 * they are sensor attributes, not firmware constants.
 */
int tx_isp_t20_simple_ae_apply(int32_t *total_exposure_log2,
		uint32_t *integration_time, int32_t *analog_gain_log2,
		uint32_t *analog_gain_code, int32_t *isp_dgain_log2,
		const uint8_t *partition_steps, uint32_t partition_step_count)
{
	struct tx_isp_sensor_attribute *attr;
	uint32_t min_integration;
	uint32_t max_integration;
	uint32_t integration;
	uint32_t lines_per_second;
	uint32_t anti_flicker_lines;
	uint32_t again_code = 0;
	uint32_t manual_lines;
	int32_t min_log2;
	int32_t integration_log2;
	int32_t partition_integration_log2 = 0;
	int32_t partition_again_log2 = 0;
	int32_t applied_again;
	int32_t manual_again;
	int32_t gain_lo;
	int32_t gain_hi;
	int32_t remaining_exposure;
	int32_t isp_dgain_hw_max;
	int32_t isp_dgain_cap;
	int32_t isp_dgain;
	uint32_t i;
	/* #267: analog gain applied by the last call, -1 = none (new stream) */
	static int32_t prev_again = -1;

	if (!ispcore || !total_exposure_log2)
		return -ENODEV;
	attr = ispcore->vin.attr;
	if (!attr || !attr->sensor_ctrl.alloc_again)
		return -ENODEV;

	t20_ae_integration_limits(attr, &min_integration, &max_integration);
	if (!min_integration || max_integration < min_integration)
		return -ERANGE;

	min_log2 = log2_fixed_to_fixed(min_integration, 0, LOG2_GAIN_SHIFT);
	integration_log2 = log2_fixed_to_fixed(max_integration, 0,
					       LOG2_GAIN_SHIFT);
	/*
	 * The reachable total stops at IT max + min(sensor max, SetMaxAgain
	 * ceiling): the gain is clamped to that below, so the PI loop must not
	 * wind up beyond it (#238).
	 */
	gain_hi = (int32_t)t20_ae_request_log2_16(attr->max_again,
		stab.global_max_sensor_analog_gain);
	/*
	 * #246: the OEM AE also plans with the ISP digital gain
	 * (cmos_update_exposure_partitioning_lut: again + dgain + isp dgain
	 * maxima), capped by SetMaxDgain (stab.global_max_isp_digital_gain)
	 * and the 4.8 register maximum (cmos+0x1e4 = log2(4095/4096) + 4).
	 */
	isp_dgain_hw_max = log2_fixed_to_fixed(0xfff, 12, LOG2_GAIN_SHIFT) +
		(4 << LOG2_GAIN_SHIFT);
	isp_dgain_cap = t20_ae_isp_dgain_cap(stab.global_max_isp_digital_gain,
		isp_dgain_hw_max);
	if (*total_exposure_log2 < 0) {
		prev_again = -1;
		integration = attr->integration_time;
		if (integration < min_integration || integration > max_integration)
			integration = min_integration;
		*total_exposure_log2 = log2_fixed_to_fixed(integration, 0,
						       LOG2_GAIN_SHIFT) +
			((int32_t)stab.global_sensor_analog_gain << 11);
	}
	/*
	 * openimp #285: manual analog gain (stab[4] + stab[28], set through the
	 * system table) as the OEM cmos_get_manual_again_log2(): the gain is
	 * pinned to stab[28] (capped by stab[29], floored to the sensor table)
	 * and the AE steers only time and ISP digital gain around it.  Before,
	 * the compact AE ignored stab[4] and overwrote stab[28] every frame.
	 */
	manual_again = t20_ae_again_manual(
		stab.global_manual_sensor_analog_gain,
		stab.global_sensor_analog_gain, attr->max_again,
		stab.global_max_sensor_analog_gain, &prev_again,
		attr->sensor_ctrl.alloc_again, LOG2_GAIN_SHIFT, &again_code);
	gain_lo = 0;
	if (manual_again >= 0)
		gain_lo = gain_hi = manual_again;
	*total_exposure_log2 = t20_ae_total_clamp(*total_exposure_log2,
		min_log2, integration_log2, gain_lo, gain_hi, isp_dgain_cap);

	/*
	 * Manual integration time (#128): the OEM AE takes the time from
	 * stab.global_integration_time while stab.global_manual_integration_time
	 * is set and only allocates gain; the compact AE overwrote it every
	 * frame, so SetIntegrationTime(MANUAL) and SetExpr(MANUAL) had no effect.
	 */
	manual_lines = t20_ae_manual_lines(stab.global_manual_integration_time,
		stab.global_integration_time, min_integration, max_integration);
	if (manual_lines) {
		integration = manual_lines;
		integration_log2 = log2_fixed_to_fixed(integration, 0,
			LOG2_GAIN_SHIFT);
		*total_exposure_log2 = t20_ae_manual_total(*total_exposure_log2,
			integration_log2 + gain_lo,
			gain_hi - gain_lo + isp_dgain_cap);
		goto allocate_gain;
	}

	/*
	 * Reproduce the OEM balanced exposure partitioner.  Each packed step is
	 * { owner, limit }: owner 0 advances integration time and owner 1 advances
	 * sensor gain.  Integration limits are milliseconds; gain limits are
	 * linear multipliers.  A zero limit selects that owner's sensor maximum.
	 */
	/* OEM cmos_calc_target_inttime(): target -= manual analog gain */
	remaining_exposure = *total_exposure_log2 - gain_lo;
	lines_per_second = 0;
	if ((ispcore->vin.fps & 0xffff) != 0)
		lines_per_second = (uint32_t)div_u64(
			(uint64_t)attr->total_height * (ispcore->vin.fps >> 16),
			ispcore->vin.fps & 0xffff);
	if (partition_steps && partition_step_count) {
		for (i = 0; i < partition_step_count && remaining_exposure > 0;
		     i++) {
			uint32_t owner = partition_steps[i * 2];
			uint32_t limit = partition_steps[i * 2 + 1];
			int32_t absolute_limit;
			int32_t *allocated;
			int32_t delta;
			int32_t take;

			if (owner == 0) {
				uint32_t limit_lines = max_integration;

				if (limit && lines_per_second)
					limit_lines = clamp_t(uint32_t,
						div_u64((uint64_t)lines_per_second * limit,
							1000), min_integration,
						max_integration);
				absolute_limit = log2_fixed_to_fixed(limit_lines, 0,
					LOG2_GAIN_SHIFT);
				allocated = &partition_integration_log2;
			} else if (owner == 1) {
				absolute_limit = limit ?
					log2_fixed_to_fixed(limit, 0, LOG2_GAIN_SHIFT) :
					attr->max_again;
				allocated = &partition_again_log2;
			} else {
				continue;
			}

			delta = max_t(int32_t, absolute_limit - *allocated, 0);
			take = min_t(int32_t, remaining_exposure, delta);
			*allocated += take;
			remaining_exposure -= take;
		}
	}
	if (remaining_exposure > 0)
		partition_again_log2 += remaining_exposure;
	integration_log2 = clamp_t(int32_t, partition_integration_log2,
		min_log2, log2_fixed_to_fixed(max_integration, 0,
			LOG2_GAIN_SHIFT));
	integration = clamp_t(uint32_t,
		math_exp2(integration_log2, LOG2_GAIN_SHIFT, 0),
		min_integration, max_integration);

	/* Match the OEM 1/(2*mains-frequency) exposure quantisation. */
	anti_flicker_lines = 0;
	if (stab.global_antiflicker_enable &&
	    stab.global_anti_flicker_frequency && lines_per_second)
		anti_flicker_lines = lines_per_second /
			(2 * stab.global_anti_flicker_frequency);
	if (anti_flicker_lines && integration >= anti_flicker_lines)
		integration = max_t(uint32_t, anti_flicker_lines,
			(integration / anti_flicker_lines) * anti_flicker_lines);
	integration_log2 = log2_fixed_to_fixed(integration, 0,
		LOG2_GAIN_SHIFT);
allocate_gain:
	/*
	 * #267: OEM cmos_analog_gain_update(): request 1/16 stop less and keep
	 * the previous gain for a request within +-0xfff of it; the ISP
	 * digital gain below carries the rest.  #284: the reserve comes off
	 * total - IT BEFORE the caps, as cmos_calc_target_gain() ->
	 * cmos_analog_gain_update() -> cmos_alloc_sensor_analog_gain()
	 * (tx_isp_t20_ae.c).  The caps are attr->max_again and the
	 * SetMaxAgain ceiling stab.global_max_sensor_analog_gain (stab[29],
	 * log2 <<5, i.e. <<11; init_stab() seeds 117, the customer block 128),
	 * which the OEM applies unconditionally: 0 means 1x, not "no cap"
	 * (#238).  See t20_ae_again_alloc() (tx_isp_t20_ae_max.h).
	 */
	if (manual_again >= 0) {
		applied_again = manual_again;	/* #285, code set above */
	} else {
		applied_again = t20_ae_again_alloc(
			*total_exposure_log2 - integration_log2,
			attr->max_again, stab.global_max_sensor_analog_gain,
			1, &prev_again, attr->sensor_ctrl.alloc_again,
			LOG2_GAIN_SHIFT, &again_code);
	}
	/*
	 * #246: OEM cmos_digital_gain_update(): the remainder the floored
	 * analog gain and the quantised integration time leave goes to the ISP
	 * digital gain.  Without it the applied exposure was always below the
	 * request (by up to one gain-table step) and stopped at the analog cap,
	 * while the vendor carries idg 2-4 and 13 at the cap.  The sensor
	 * digital gain stays 0 like before (compact AE drives no sensor dgain).
	 */
	isp_dgain = t20_ae_isp_dgain_fill(*total_exposure_log2,
		integration_log2, applied_again,
		stab.global_manual_isp_digital_gain,
		stab.global_isp_digital_gain,
		stab.global_max_isp_digital_gain, isp_dgain_hw_max);

	t20_sensor_reg_update(TX_ISP_I2C_SET_INTEGRATION,
			      &attr->integration_time, integration);
	t20_sensor_reg_update(TX_ISP_I2C_SET_AGAIN, &attr->again, again_code);

	if (integration_time)
		*integration_time = integration;
	if (analog_gain_log2)
		*analog_gain_log2 = applied_again;
	if (analog_gain_code)
		*analog_gain_code = again_code;
	if (isp_dgain_log2)
		*isp_dgain_log2 = isp_dgain;
	return 0;
}

/* ---- firmware callbacks: allocation ---- */

static const struct tx_isp_sensor_attribute *sensor_attr(void)
{
	return ispcore->vin.attr;
}

/* Both allocators return the log2 gain the sensor table really gives. */
static int32_t sensor_alloc_analog_gain(int32_t gain, sensor_context_t *ctx)
{
	unsigned int code = 0;
	int32_t granted = sensor_attr()->sensor_ctrl.alloc_again(gain,
						LOG2_GAIN_SHIFT, &code);

	ctx->again = code;
	return granted;
}

static int32_t sensor_alloc_digital_gain(int32_t gain, sensor_context_t *ctx)
{
	unsigned int code = 0;
	int32_t granted = sensor_attr()->sensor_ctrl.alloc_dgain(gain,
						LOG2_GAIN_SHIFT, &code);

	ctx->dgain = code;
	return granted;
}

/* Limit to [min, max - 1] lines; the upper limit wins. */
static void sensor_alloc_integration_time(uint16_t *lines,
					  sensor_context_t *ctx)
{
	const struct tx_isp_sensor_attribute *attr = sensor_attr();
	int last = attr->max_integration_time_native - 1;

	if (*lines < attr->min_integration_time_native)
		*lines = attr->min_integration_time_native;
	if (*lines > last)
		*lines = last;
}

/* ---- firmware callbacks: register writes ---- */

static void sensor_set_integration_time(apical_sbus_ptr_t bus, uint16_t lines,
					sensor_param_t *param)
{
	t20_sensor_reg_update(TX_ISP_I2C_SET_INTEGRATION,
			      &ispcore->vin.attr->integration_time, lines);
}

static void sensor_set_analog_gain(apical_sbus_ptr_t bus, uint32_t code,
				   sensor_context_t *ctx)
{
	t20_sensor_reg_update(TX_ISP_I2C_SET_AGAIN, &ispcore->vin.attr->again,
			      code);
}

static void sensor_set_digital_gain(apical_sbus_ptr_t bus, uint32_t code,
				    sensor_context_t *ctx)
{
	t20_sensor_reg_update(TX_ISP_I2C_SET_DGAIN, &ispcore->vin.attr->dgain,
			      code);
}

/* ---- firmware callbacks: mode and frame rate ---- */

/* The part of the firmware's view that a frame rate change moves. */
static void sensor_publish_timing(sensor_param_t *param)
{
	const struct tx_isp_sensor_attribute *attr = sensor_attr();

	param->total.width = attr->total_width;
	param->total.height = attr->total_height;
	param->integration_time_min = attr->min_integration_time;
	param->integration_time_max = attr->max_integration_time;
	param->integration_time_long_max = attr->max_integration_time;
	param->integration_time_limit = attr->integration_time_limit;
}

/* Frames per second in 8.8; vin.fps is numerator << 16 | denominator. */
static uint16_t sensor_get_normal_fps(sensor_param_t *param)
{
	unsigned int num = ispcore->vin.fps >> 16;
	unsigned int den = ispcore->vin.fps & 0xffff;

	return ((num / den) << 8) + ((num % den) << 8) / den;
}

/* The rate itself is set through the tuning node; report what is running. */
static uint8_t sensor_fps_control(apical_sbus_ptr_t bus, uint8_t fps,
				  sensor_param_t *param)
{
	sensor_publish_timing(param);
	return ispcore->vin.fps >> 16;
}

/* Mode 0 is the full resolution setting of the sensor, mode 1 the preview. */
static void sensor_set_mode(apical_sbus_ptr_t bus, uint8_t mode,
			    sensor_param_t *param)
{
	struct isp_private_ioctl resize = {
		.dir = TX_ISP_PRIVATE_IOCTL_SET,
		.cmd = TX_ISP_PRIVATE_IOCTL_SENSOR_RESIZE,
	};
	struct tx_isp_notify_argument arg = { .value = (int)&resize };
	struct v4l2_subdev *sd = &ispcore->sd;

	switch (mode) {
	case 0:
		resize.value = TX_ISP_SENSOR_FULL_RES_MAX_FPS;
		break;
	case 1:
		resize.value = TX_ISP_SENSOR_PREVIEW_RES_MAX_FPS;
		break;
	default:
		printk(KERN_ERR "%s: no sensor mode %u\n", __func__, mode);
		return;
	}
	sd->v4l2_dev->notify(sd, TX_ISP_NOTIFY_PRIVATE_IOCTL, &arg);

	/* the sensor driver may have changed its attributes */
	sensor_publish_timing(param);
	param->active.width = ispcore->vin.mbus.width;
	param->active.height = ispcore->vin.mbus.height;
	param->mode = mode;
}

static uint16_t sensor_get_id(apical_sbus_ptr_t bus)
{
	return sensor_attr()->chip_id;
}

/* 0: the firmware takes the lines from frame rate and total height */
static uint32_t sensor_get_lines_per_second(apical_sbus_ptr_t bus,
					    sensor_param_t *param)
{
	return 0;
}

/* ---- firmware callbacks: black level ---- */

/* Linear mode black level of a Bayer channel, from the IQ table over gain. */
static uint16_t sensor_read_black_pedestal(apical_sbus_ptr_t bus, int channel,
					   uint32_t gain)
{
	static const uint8_t table[] = {
		_CALIBRATION_BLACK_LEVEL_R_LINEAR,
		_CALIBRATION_BLACK_LEVEL_GR_LINEAR,
		_CALIBRATION_BLACK_LEVEL_GB_LINEAR,
		_CALIBRATION_BLACK_LEVEL_B_LINEAR,
	};
	uint32_t id;

	if (channel < 0 || channel >= (int)ARRAY_SIZE(table))
		return 0;
	id = table[channel];
	return calc_modulation_u16(gain,
		(const modulation_entry_t *)_GET_USHORT_PTR(id), _GET_ROWS(id));
}

/* ---- firmware callbacks without work ---- */

/* The sensor module drives its reset line and register groups itself. */
static void sensor_hw_reset_enable(void)
{
}

static void sensor_hw_reset_disable(void)
{
}

static void sensor_start_changes(apical_sbus_ptr_t bus, sensor_context_t *ctx)
{
}

static void sensor_end_changes(apical_sbus_ptr_t bus, sensor_context_t *ctx)
{
}

static void sensor_set_wdr_mode(apical_sbus_ptr_t bus, uint8_t wdr,
				sensor_param_t *param)
{
}

static void sensor_disable_isp(apical_sbus_ptr_t bus)
{
}

/* ---- set-up ---- */

/* An unknown control bus leaves the table untouched, as in the stock module. */
void sensor_init(sensor_control_ptr_t ctrl)
{
	const struct tx_isp_sensor_attribute *attr = sensor_attr();
	sensor_param_t *param = &ctrl->param;

	switch (attr->cbus_type) {
	case TX_SENSOR_CONTROL_INTERFACE_I2C:
		ctrl->sbus.mask = attr->cbus_mask;
		ctrl->sbus.device = attr->cbus_device;
		apical_sbus_i2c_init(&ctrl->sbus);
		break;
	case TX_SENSOR_CONTROL_INTERFACE_SPI:
		ctrl->sbus.mask = attr->cbus_mask;
		ctrl->sbus.control = attr->cbus_device;
		apical_sbus_spi_init(&ctrl->sbus);
		break;
	default:
		return;
	}

	param->again_log2_max = attr->max_again;
	param->dgain_log2_max = attr->max_dgain;
	param->integration_time_apply_delay = attr->integration_time_apply_delay;
	param->analog_gain_apply_delay = attr->again_apply_delay;
	param->digital_gain_apply_delay = attr->dgain_apply_delay;

	ctrl->alloc_analog_gain = sensor_alloc_analog_gain;
	ctrl->alloc_digital_gain = sensor_alloc_digital_gain;
	ctrl->alloc_integration_time = sensor_alloc_integration_time;

	ctrl->start_changes = sensor_start_changes;
	ctrl->set_integration_time = sensor_set_integration_time;
	ctrl->set_analog_gain = sensor_set_analog_gain;
	ctrl->set_digital_gain = sensor_set_digital_gain;
	ctrl->end_changes = sensor_end_changes;

	ctrl->set_mode = sensor_set_mode;
	ctrl->set_wdr_mode = sensor_set_wdr_mode;
	ctrl->fps_control = sensor_fps_control;
	ctrl->get_normal_fps = sensor_get_normal_fps;
	ctrl->get_lines_per_second = sensor_get_lines_per_second;
	ctrl->get_id = sensor_get_id;
	ctrl->read_black_pedestal = sensor_read_black_pedestal;

	ctrl->hw_reset_enable = sensor_hw_reset_enable;
	ctrl->hw_reset_disable = sensor_hw_reset_disable;
	ctrl->disable_isp = sensor_disable_isp;
}

int apical_sensor_early_init(struct tx_isp_core_device *core)
{
	if (!core)
		return -ISP_ERROR;
	/*
	 * The core is probed again after an unbind / bind (7.x glue: openimp
	 * #1602, 3.10 sysfs: #1951); never keep the freed one.  Stock keeps
	 * the first.
	 */
	ispcore = core;
	return 0;
}
