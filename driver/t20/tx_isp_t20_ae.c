/* Apical firmware of the T10 / T20: exposure: histogram, AE and sensor gain / time state machines, flicker, start exposure */
#include "tx_isp_t20_int.h"

#include "tx_isp_t20_ae_max.h"
#include "../common/tx_isp_ae_start.h"
/*
 * oimp_ae_plus (openimp #1188, OIMP Plus, beyond vendor, default 0 = vendor): ae_speed on the Apical AE,
 * driver/common/tx_isp_ae_speed_apical.h.  T10 builds this file too (driver/t10/tx_isp_t10_fw.c).
 */
#include "../common/tx_isp_ae_speed_apical.h"

uint32_t system_timer_timestamp(void);
int32_t system_timer_frequency(void);
int32_t system_timer_init(void);
int32_t cmos_get_lines_per_second(int32_t *arg1);
int32_t cmos_request_interrupt(int32_t *arg1, int32_t arg2);
int32_t ae_initialize(int32_t *arg1);
int tx_isp_t20_simple_ae_apply(int32_t *total_exposure_log2,
	uint32_t *integration_time, int32_t *analog_gain_log2,
	uint32_t *analog_gain_code, int32_t *isp_dgain_log2,
	const uint8_t *partition_steps, uint32_t partition_step_count);
uint16_t* ae_calculate_target(uintptr_t a0);
int32_t ae_calculate_exposure(int32_t *arg1);
int32_t ae_exposure_correction(uintptr_t a0, uint32_t a1);

/* OEM AWB progress counters, printed with the T20AWB cmos trace line */
unsigned int t20_awb_ev[20], t20_awb_irq4, t20_awb_switch[12];
static unsigned int t20_cmos_trace_count;
/*
 * t20_simple_ae / t20_simple_awb / t20_park_fw_after_first_pass are load-time
 * only (0444): once the firmware thread has parked after its first pass it
 * leaves its loop, so a later switch to the OEM AE / AWB graph would find no
 * thread consuming the firmware events (stale exposure, openimp #627).  The
 * vendor has no such switch (its isp_fw_process never parks).
 */
/*
 * Default 0 (openimp #609, user decision 2026-11-17): the exposure runs the
 * vendor AE graph (ae_calculate_exposure -> CMOS allocators), as the vendor
 * firmware does; with the compact AWB (t20_simple_awb=1, measured in the
 * light box 2026-11-17 at 3000 / 5000 K) the firmware thread does not park.
 * t20_simple_ae=1 selects the compact histogram AE (the default before).
 */
bool t20_simple_ae;
module_param(t20_simple_ae, bool, 0444);
MODULE_PARM_DESC(t20_simple_ae,
	"use bounded histogram AE instead of the recovered OEM AE state graph");

/* isp-m0 reports the limits of whichever AE owns the sensor. */
bool tx_isp_t20_compact_ae_enabled(void)
{
	return t20_simple_ae;
}
static bool t20_simple_nr = true;
module_param(t20_simple_nr, bool, 0644);
MODULE_PARM_DESC(t20_simple_nr,
	"apply gain-driven ISP denoise from the active IQ calibration tables");
static bool t20_simple_sharpen;
module_param(t20_simple_sharpen, bool, 0644);
MODULE_PARM_DESC(t20_simple_sharpen,
	"always apply gain-driven ISP sharpening from the compact AE (it already runs whenever the firmware thread is parked)");
/*
 * Colour-matrix updates since the last AE frame.  The OEM firmware runs
 * color_matrix_update() (CT-blended CCM with the gain-modulated or manual
 * saturation, LSC CT banks/blend and LSC strength) from the colour-matrix
 * FSM on every AE-statistics event 11, whether or not AWB found usable
 * zones.  With the firmware thread parked only the simple AWB called it,
 * after an AWB update with valid zones, so in dark/IR scenes the CCM,
 * saturation and LSC state froze.  The AE frame path below now runs it
 * once per frame unless the AWB already did.
 */
unsigned int t20_ccm_awb_updates;
static unsigned int t20_ccm_frame_updates;
module_param(t20_ccm_frame_updates, uint, 0444);
/* Read-only controller telemetry for bounded device-side AE experiments. */
static unsigned int t20_ae_last_mean;
module_param(t20_ae_last_mean, uint, 0444);
static unsigned int t20_ae_last_target;
module_param(t20_ae_last_target, uint, 0444);
static unsigned int t20_ae_last_raw_target;
module_param(t20_ae_last_raw_target, uint, 0444);
static unsigned int t20_ae_last_curve;
module_param(t20_ae_last_curve, uint, 0444);
static unsigned int t20_ae_last_population;
module_param(t20_ae_last_population, uint, 0444);
static int t20_ae_last_exposure_log2;
module_param(t20_ae_last_exposure_log2, int, 0444);
/* #246: ISP digital gain of the last compact AE frame (log2 <<16). */
static int t20_ae_last_isp_dgain_log2;
module_param(t20_ae_last_isp_dgain_log2, int, 0444);
bool t20_simple_awb_initialized;
unsigned int t20_awb_stable_ae_frames;
module_param(t20_awb_stable_ae_frames, uint, 0444);
#define T20_EXPOSURE_RATIO_Q6_ONE 0x40
/* (the image_resize_height jump-table stand-ins lived here) */
uintptr_t apical_api_buffer_data_size;
static unsigned char __attribute__((aligned(4))) exposure_partition_int_priority[20] = {
    0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00,
    0x00, 0x00, 0x01, 0x00,
};
unsigned char __attribute__((aligned(4))) exposure_partitions_balanced[66] = {
    0x00, 0x0a, 0x01, 0x02, 0x00, 0x1e, 0x01, 0x04, 0x00, 0x3c, 0x01, 0x06, 0x00, 0x64, 0x01, 0x08,
    0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
    0x4c, 0x00, 0x96, 0x00, 0x1d, 0x00, 0x4c, 0x00, 0x96, 0x00, 0x1d, 0x00, 0x4c, 0x00, 0x96, 0x00,
    0x1d, 0x00,
};

static inline uint16_t cmos_get_fps_u16_field(const void *p)
{
	const uint16_t *f = (const uint16_t *)((const uint8_t *)p + 0x50);
	return *f;
}
/*
 * 0x28 bytes of partition LUT + owner accumulators.  The recovered
 * cmos_update_exposure_partitioning_lut() walks its accumulator pointer up to
 * exp_lut + 0x3b; in the -O0 module that spilled into the (unused, zeroed)
 * frame_channel_v4l2_ioctl_ops that follows in .bss.  Reserve those bytes
 * here so the result no longer depends on the data layout (-Os reorders
 * .bss).  The walk itself is left as recovered (see docs: open finding).
 */
static unsigned char exp_lut[64];

/* WHOLE_DRIVER_CANDIDATE fn_0000000000015d2c origin=model_output original=apical_interrupt_ae_stats */
int32_t apical_interrupt_ae_stats(int32_t *fsm_ptr)
{
	struct t20_fsm_hdr *fsm = (struct t20_fsm_hdr *)fsm_ptr;

	fsm->state += 1;

	if (stab.global_freeze_firmware == 0) {
		void *saved = fsm->isp;
		fsm->isp = 0;
		apical_isp_process_interrupt((int32_t *)((uint8_t *)fsm + 0x18), 3);
		fsm->isp = saved;
	}

	fsm->state -= 1;
	return fsm->state;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019110 origin=model_output original=ae_roi.part.1 */
int32_t ae_roi_part_1(void *ctx_ptr, int32_t roi, int32_t *ret)
{
	uint32_t x_end = (roi >> 8) & 0xff;
	uint32_t x_start = (uint32_t)roi >> 24;	/* stock: srl (0x187c4) */

	if (x_start >= x_end) {
		*ret = 1;
		return 5;
	}

	uint32_t y_start = (roi >> 16) & 0xff;
	uint32_t y_end = roi & 0xff;

	if (y_start >= y_end) {
		*ret = 1;
		return 5;
	}

	struct t20_isp_ctx *isp = ctx_ptr;
	struct t20_fw_outer *fw = isp->fw;
	isp->ae.roi = roi;

	if (fw->hflip != 0) {
		uint8_t tmp = (~x_start) & 0xff;
		x_start = (~x_end) & 0xff;
		x_end = tmp;
	}

	if (fw->vflip != 0) {
		uint8_t tmp = (~y_start) & 0xff;
		y_start = (~y_end) & 0xff;
		y_end = tmp;
	}

	int32_t zones = APICAL_READ_32(0x830);
	uint32_t cols = zones & 0xff;
	uint32_t rows = (APICAL_READ_32(0x830) & 0xff00) >> 8;
	uint32_t row_count = rows & 0xffff;
	int32_t row = 0;

	uint32_t col_first = (int32_t)((int32_t)(x_start * cols) / 255) & 0xffff;
	uint32_t row_first = (int32_t)((int32_t)(y_start * rows) / 255) & 0xffff;
	uint32_t col_last = (int32_t)((int32_t)(x_end * cols) / 255) & 0xffff;
	uint32_t row_last = (int32_t)((int32_t)(y_end * rows) / 255) & 0xffff;

	while ((row & 0xffff) < row_count) {
		int32_t above = (row & 0xffff) < (int32_t)row_first ? 1 : 0;
		int32_t below = (int32_t)row_last < (row & 0xffff) ? 1 : 0;
		uint32_t col = 0;

		do {
			uint32_t addr = (uintptr_t)col + (uint32_t)row * 15 + 0x1e00;
			uint32_t aligned = addr & 0xfffffffc;
			uint32_t val;

			if (above != 0) {
				val = APICAL_READ_32(aligned) & ~(0xff << ((addr << 3) & 0x1f));
			} else {
				if (below != 0) {
					val = APICAL_READ_32(aligned) & ~(0xff << ((addr << 3) & 0x1f));
				} else {
					if (col < col_first) {
						val = APICAL_READ_32(aligned) & ~(0xff << ((addr << 3) & 0x1f));
					} else {
						if (col_last < col) {
							val = APICAL_READ_32(aligned) & ~(0xff << ((addr << 3) & 0x1f));
						} else {
							uint32_t shift = (addr & 3) << 3;
							val = (APICAL_READ_32(aligned) & ~(0xff << (shift & 0x1f))) | (0xf << (shift & 0x1f));
						}
					}
				}
			}

			APICAL_WRITE_32(aligned, val);
			col++;
		} while (col <= cols);

		row++;
	}

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000197a4 origin=model_output original=system_manual_exposure */
int32_t system_manual_exposure(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_exposure));
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000197e0 origin=model_output original=system_manual_exposure_ratio */
int32_t system_manual_exposure_ratio(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_exposure_ratio));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001981c origin=model_output original=system_manual_integration_time */
int32_t system_manual_integration_time(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_integration_time));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019858 origin=model_output original=system_manual_sensor_analog_gain */
int32_t system_manual_sensor_analog_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_sensor_analog_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019894 origin=model_output original=system_manual_sensor_digital_gain */
int32_t system_manual_sensor_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_sensor_digital_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000198d0 origin=model_output original=system_manual_isp_digital_gain */
int32_t system_manual_isp_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_isp_digital_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019b64 origin=model_output original=system_manual_exposure_time */
int32_t system_manual_exposure_time(int32_t unused, int32_t value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u32(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_exposure_time));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019ba0 origin=model_output original=system_exposure_dark_target */
int32_t system_exposure_dark_target(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_exposure_dark_target));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019bdc origin=model_output original=system_exposure_bright_target */
int32_t system_exposure_bright_target(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_exposure_bright_target));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019c18 origin=model_output original=system_exposure_ratio */
int32_t system_exposure_ratio(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_exposure_ratio));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019c54 origin=model_output original=system_max_exposure_ratio */
int32_t system_max_exposure_ratio(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_max_exposure_ratio));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019c90 origin=model_output original=system_integration_time */
int32_t system_integration_time(int32_t unused, int16_t value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u16(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_integration_time));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019ccc origin=model_output original=system_max_integration_time */
int32_t system_max_integration_time(int32_t unused, int16_t value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u16(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_max_integration_time));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019d08 origin=model_output original=system_sensor_analog_gain */
int32_t system_sensor_analog_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_sensor_analog_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019d44 origin=model_output original=system_max_sensor_analog_gain */
int system_max_sensor_analog_gain(int unused, char value, char direction, int *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_max_sensor_analog_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019d80 origin=model_output original=system_sensor_digital_gain */
int32_t system_sensor_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_sensor_digital_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019dbc origin=model_output original=system_max_sensor_digital_gain */
int32_t system_max_sensor_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_max_sensor_digital_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019df8 origin=model_output original=system_isp_digital_gain */
int32_t system_isp_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_isp_digital_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019e34 origin=model_output original=system_max_isp_digital_gain */
int32_t system_max_isp_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_max_isp_digital_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a2a8 origin=model_output original=system_anti_flicker_frequency */
int32_t system_anti_flicker_frequency(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_anti_flicker_frequency));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a2e4 origin=model_output original=system_ae_compensation */
int32_t system_ae_compensation(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_ae_compensation));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b308 origin=fragment_seed original=histogram_lum */
int32_t histogram_lum(uintptr_t ctx_addr, uint32_t value, uint32_t direction, uintptr_t ret_addr)
{
	/* OEM 0x1a9a8: only GET (1) is valid (else status 1); it requests a
	 * histogram dump (AE hist_request = 1, buffer size 0) with interrupts off
	 * unless fw->irq_locked is set, *ret = 0, status 0 */
	struct t20_isp_ctx *isp = (struct t20_isp_ctx *)ctx_addr;
	struct t20_fw_outer *fw = isp->fw;

	if ((direction & 0xff) != 1)
		return 1;
	if (fw->irq_locked == 0)
		system_hw_interrupts_disable();
	apical_api_buffer_data_size = 0;
	isp->ae.hist_request = 1;
	if (isp->fw->irq_locked == 0)
		system_hw_interrupts_enable();
	*(uint32_t *)ret_addr = 0;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b430 origin=model_output original=ae_mode */
int32_t ae_mode(void *ctx, int32_t value, char direction, int32_t *result)
{
	struct t20_isp_ctx *isp = ctx;
	uint32_t mode = (uint32_t)direction & 0xff;

	*result = 0;

	if (mode != 0) {
		if (mode != 1)
			return 2;

		/* Report the current gain/integration-time manual mode. */
		uint32_t gain_is_manual = (uint32_t)isp->cmos.manual_gain;
		int32_t reported_mode;

		if (stab.global_manual_integration_time == 0) {
			if (gain_is_manual == 0)
				reported_mode = T20_API_AE_AUTO;
			else
				reported_mode = T20_API_AE_MANUAL_GAIN;
		} else if (gain_is_manual == 0) {
			reported_mode = T20_API_AE_MANUAL_EXPOSURE_TIME;
		} else {
			reported_mode = T20_API_AE_FULL_MANUAL;
		}

		*result = reported_mode;
		return 0;
	}

	if (value == T20_API_AE_FULL_MANUAL) {
		stab.global_manual_integration_time = 1;
		isp->cmos.manual_gain = 1;
	} else if ((uint32_t)value < T20_API_AE_MANUAL_GAIN) {
		if (value != T20_API_AE_AUTO)
			return 2;

		stab.global_manual_integration_time = 0;
		isp->cmos.manual_gain = 0;
	} else if (value == T20_API_AE_MANUAL_GAIN) {
		stab.global_manual_integration_time = 0;
		isp->cmos.manual_gain = 1;
	} else {
		if (value != T20_API_AE_MANUAL_EXPOSURE_TIME)
			return 2;

		stab.global_manual_integration_time = 1;
		isp->cmos.manual_gain = 0;
	}

	AE_fsm_process_state((void *)&isp->ae);
	cmos_fsm_process_state((void *)&isp->cmos);
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b544 origin=model_output original=ae_split_preset */
int32_t ae_split_preset(void *ctx, int32_t value, char direction, int32_t *result)
{
	struct t20_isp_ctx *isp = ctx;
	uint32_t dir = (uint32_t)(uint8_t)direction;

	*result = 0;

	if (dir != 0) {
		if (dir == 1) {
			*result = (int32_t)isp->cmos.field_48;
		}
		return 0;
	}

	if (value != 0x29 && value != 0x2a)
		return 2;

	isp->cmos.field_48 = value;
	cmos_update_exposure_partitioning_lut((int32_t *)&isp->cmos);
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b5ac origin=model_output original=ae_gain */
int32_t ae_gain(void *ctx, int32_t value, char direction, int32_t *result)
{
	struct t20_isp_ctx *isp = ctx;
	uint32_t mode = (uint32_t)(uint8_t)direction;
	int32_t status;

	*result = 0;

	if (mode != 0) {
		status = 2;
		if (mode == 1) {
			uint32_t gain = math_exp2(isp->cmos.sensor_again_log2 +
					    isp->cmos.sensor_dgain_log2 +
					    isp->cmos.isp_dgain_log2,
					    16, 8);
			*result = (int32_t)gain;
			isp->cmos.field_14 = (int32_t)gain;
			return 0;
		}
		return status;
	}

	status = 3;
	if (isp->cmos.manual_gain != 0) {
		if ((uint32_t)value < 256u) {
			*result = 1;
			return 5;
		}
		isp->cmos.field_14 = value;
		return 0;
	}
	return status;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b658 origin=model_output original=ae_exposure */
int32_t ae_exposure(void *ctx, int32_t value, char direction, int32_t *result)
{
	uint32_t mode = (uint32_t)(uint8_t)direction;
	uint16_t *integration_time = &stab.global_integration_time;
	uint32_t lines;
	u64 product;

	/*
	 * OEM libt20-firmware 3.12.0 apical_command_api_impl.c.o ae_exposure
	 * (0x2548): the AE exposure in microseconds is
	 * stab.global_integration_time (stab + 24, u16) * 1e6 / lines per
	 * second.  The recovered body read and wrote "(u16)stab", the low half
	 * of the table's ADDRESS, so GetEVAttr's expr_us was a constant and a
	 * SET overwrote stab bytes 0..1.
	 */
	*result = 0;

	if (mode == 1) {
		lines = (uint32_t)cmos_get_lines_per_second((int32_t *)((char *)ctx + 0x100));
		if (lines)
			*result = (int32_t)div64_u64((u64)*integration_time * 1000000ULL,
						   lines);
		return 0;
	}
	if (mode != 0)
		return 2;

	/* OEM: only with manual integration time (stab.global_manual_integration_time) and a non-zero
	 * current value; the product must leave a 32-bit quotient. */
	if (*integration_time == 0 || stab.global_manual_integration_time == 0)
		return 3;
	lines = (uint32_t)cmos_get_lines_per_second((int32_t *)((char *)ctx + 0x100));
	product = div64_u64((u64)lines * (u32)value, 1000000ULL);
	if (product > 0xffffffffULL)
		return 2;
	*integration_time = (uint16_t)product;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b7b0 origin=fragment_seed original=ae_roi */
int32_t ae_roi(uintptr_t ctx_addr, uint32_t roi, uint32_t direction, uintptr_t ret_addr)
{
	direction &= 0xff;
	if (direction == 0)
		return ae_roi_part_1((void *)ctx_addr, roi, (int32_t *)ret_addr);
	if (direction == 1) {
		*(uint32_t *)ret_addr = ((struct t20_isp_ctx *)ctx_addr)->ae.roi;
		return 0;
	}
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b7ec origin=model_output original=ae_compensation */
int32_t ae_compensation(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
    unsigned int dir = (unsigned int)direction & 0xff;

    *result = 0;

    if (dir != 0) {
        if (dir == 1) {
            *result = (int32_t)stab.global_ae_compensation;
            return 0;
        }
        return 2;
    }

    if ((unsigned int)value < 256) {
        stab.global_ae_compensation = (unsigned char)value;
        return 0;
    }
    return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b834 origin=model_output original=ae_freeze */
int32_t ae_freeze(int32_t unused_ctx, int32_t value, char direction, uint32_t *result)
{
	int32_t status;

	if ((uint8_t)direction == 0) {
		uint32_t *state = result;
		int32_t cmd;

		if (value == 43)
			cmd = 38;
		else if (value == 44)
			cmd = 37;
		else
			return 2;

		return apical_command(3, 86, cmd, 0, state);
	}

	status = 2;
	if ((uint8_t)direction == 1) {
		status = apical_command(3, 86, 37, 1, result);
		if (status == 0) {
			uint32_t v = *result;

			if (v == 37)
				v = 44;
			else if (v == 38)
				v = 43;
			else
				return 2;

			*result = v;
		}
	}

	return status;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b908 origin=model_output original=ae_integrator_set */
int32_t ae_integrator_set(void *ctx, int32_t value, char direction, int32_t *result)
{
	uint32_t *base = (uint32_t *)ctx;

	if ((uint32_t)direction == 0) {
		base[0x328 / 4] = value;
		base[0x32c / 4] = 0;
	} else if ((uint32_t)direction == 1) {
		*result = base[0x320 / 4];
	}

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001c774 origin=model_output original=antiflicker_mode */
int32_t antiflicker_mode(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
    uint32_t mode = (uint32_t)(uint8_t)direction;
    *result = 0;
    int32_t status;

    if (mode != 0) {
        status = 2;
        if (mode == 1) {
            *result = (int32_t)stab.global_anti_flicker_frequency;
            return 0;
        }
    } else {
        status = 2;
        if ((uint32_t)value < 256u) {
            stab.global_anti_flicker_frequency = (uint8_t)value;
            return 0;
        }
    }

    return status;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e268 origin=fragment_seed original=exposure_log2 */
int32_t exposure_log2(uintptr_t ctx_addr, uint32_t value, uint32_t direction, uintptr_t ret_addr)
{
	/* OEM 0x1da98: read-only value (cmos exposure_log2).  SET returns 3,
	 * any other direction 1; the recovery returned 0 for all of them. */
	struct t20_isp_ctx *isp = (struct t20_isp_ctx *)ctx_addr;

	direction &= 0xff;
	*(uint32_t *)ret_addr = 0;
	if (direction == 0)
		return 3;
	if (direction != 1)
		return 1;
	*(uint32_t *)ret_addr = isp->cmos.exposure_log2;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e298 origin=fragment_seed original=gain_log2 */
int32_t gain_log2(uintptr_t ctx_addr, uint32_t unused_value, uint32_t direction, uintptr_t result_addr)
{
	struct t20_isp_ctx *ctx = (struct t20_isp_ctx *)ctx_addr;
	uint32_t *result = (uint32_t *)result_addr;

	/* OEM 0x1dae0 (tx-isp-t10.ko, same in tx-isp-t20.ko): read-only value; SET returns 3, any
	 * direction other than GET returns 1 (openimp #632, like exposure_log2 #552). */
	*result = 0;
	direction &= 0xff;
	if (direction == 0)
		return 3;
	if (direction != 1)
		return 1;
	{
		uint32_t again = ctx->cmos.sensor_again_log2;
		uint32_t dgain = ctx->cmos.sensor_dgain_log2;
		uint32_t sum = again + dgain;

		sum += ctx->cmos.isp_dgain_log2;
		*result = (int32_t)(sum + 32767) >> 16;
	}
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e760 origin=model_output original=cmos_store_frame_exposure_set */
int32_t cmos_store_frame_exposure_set(int32_t *cmos_words, int32_t *set_words)
{
	struct t20_fsm_cmos *cmos = (struct t20_fsm_cmos *)cmos_words;
	struct t20_exposure_set *set = (struct t20_exposure_set *)set_words;
	struct t20_isp_ctx *isp = cmos->hdr.isp;
	const struct t20_sensor_context *sensor =
		&isp->sensor.ctrl.param.sensor_ctx;
	uint32_t integration_time = cmos->integration_time;
	uint32_t again_reg = sensor->again;
	int32_t again_log2 = cmos->sensor_again_log2;
	int32_t isp_dgain_log2 = cmos->isp_dgain_log2;
	int32_t dgain_log2 = cmos->sensor_dgain_log2;
	int32_t gain_log2;
	int32_t exposure_log2;

	set->integration_time = (int32_t)integration_time;
	set->dgain_reg = sensor->dgain;
	set->again_log2 = again_log2;
	gain_log2 = again_log2 + dgain_log2 + isp_dgain_log2;
	set->dgain_log2 = dgain_log2;
	set->again_reg = (int32_t)again_reg;
	set->exposure_log2 = gain_log2;
	set->isp_dgain = isp_dgain_log2;
	set->word_0c = isp_dgain_log2;

	exposure_log2 = log2_fixed_to_fixed((int32_t)integration_time, 0, 0x10) +
			gain_log2;
	set->exposure_log2 = exposure_log2;
	return exposure_log2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e7ec origin=fragment_seed original=_process_fps_cnt */
uint32_t _process_fps_cnt(uintptr_t cnt_addr, uint32_t average)
{
	/* OEM 0x1de8c: every path ends with last = now, flag = 0 (0x1dee4/
	 * 0x1dee8); the recovery stored them only when the flag was set, so
	 * the frame-period average integrated since the first frame. */
	struct t20_fps_cnt *cnt = (struct t20_fps_cnt *)cnt_addr;
	uint32_t now = system_timer_timestamp();

	if (average != 0 && cnt->skip_next == 0)
		cnt->period_x16 = cnt->period_x16 - cnt->last_timestamp -
			(cnt->period_x16 >> 4) + now;
	cnt->last_timestamp = now;
	cnt->skip_next = 0;
	return now;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e858 origin=model_output original=_init_fps_cnt */
int32_t _init_fps_cnt(int32_t *fps_cnt)
{
	int32_t freq;
	int32_t fps;

	((void **)fps_cnt)[0] = 0;
	freq = system_timer_frequency();
	fps = freq / 15;
	((void **)fps_cnt)[1] = fps << 4;
	return system_timer_init();
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e8a8 origin=model_output original=cmos_get_fps */
uint32_t cmos_get_fps(void *cmos)
{
    uint32_t *dev = (uint32_t *)cmos;
    uint32_t (*get_freq)(void) = (uint32_t (*)(void))system_timer_frequency;
    uint32_t freq = get_freq();
    uint32_t div = dev[0x1ac / 4];

    if (div == 0)
        return 0xf00;

    return (uint32_t)div64_u64((uint64_t)freq << 12, div) & 0xffff;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e900 origin=model_output original=cmos_alloc_integration_time */
uint32_t cmos_alloc_integration_time(int32_t *cmos_words, int32_t target_log2)
{
	struct t20_fsm_cmos *cmos = (struct t20_fsm_cmos *)cmos_words;
	struct t20_isp_ctx *isp = cmos->hdr.isp;
	uint32_t sensor_min = isp->sensor.ctrl.param.integration_time_min;
	uint16_t user_max = stab.global_max_integration_time;
	uint32_t limit =
		t20_member(isp, sensor.ctrl.param.integration_time_limit);
	uint32_t wanted;
	uint16_t new_time;
	uint32_t old_time;

	if (stab.global_manual_integration_time == 0)
		wanted = math_exp2(target_log2, 0x10, 0);
	else
		wanted = stab.global_integration_time;

	new_time = (uint16_t)sensor_min;

	if (wanted >= sensor_min) {
		if (limit >= user_max)
			limit = user_max;
		if (wanted >= limit)
			wanted = limit;
		new_time = (uint16_t)wanted;
	}

	if (stab.global_manual_integration_time != 0)
		stab.global_integration_time = new_time;

	old_time = cmos->integration_time;
	cmos->integration_time_prev = old_time;
	cmos->integration_time = new_time;
	if (t20_trace_events && t20_cmos_trace_count < 12)
		printk(KERN_INFO
		       "T20CMOS alloc target_log2=%d raw=%u sensor_max=%u limit=%u old=%u new=%u\n",
		       target_log2, wanted, sensor_min, limit, old_time, (uint32_t)new_time);
	return old_time;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e9c0 origin=model_output original=cmos_alloc_sensor_analog_gain */
int32_t cmos_alloc_sensor_analog_gain(struct t20_fsm_cmos *cmos, uint32_t gain_log2)
{
	struct t20_isp_ctx *isp;
	int32_t gain_limit;

	if ((int32_t)gain_log2 < 0)
		return 0;

	isp = cmos->hdr.isp;
	gain_limit = (int32_t)stab.global_max_sensor_analog_gain << 11;
	if (gain_limit >= (int32_t)gain_log2)
		gain_limit = (int32_t)gain_log2;

	return isp->sensor.ctrl.alloc_analog_gain(gain_limit, &isp->sensor.ctrl.param.sensor_ctx);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e9f4 origin=model_output original=cmos_alloc_sensor_digital_gain */
int32_t cmos_alloc_sensor_digital_gain(struct t20_fsm_cmos *cmos, uint32_t gain_log2)
{
	struct t20_isp_ctx *isp;
	int32_t gain_limit;
	int32_t requested_gain;
	int32_t result;

	if ((int32_t)gain_log2 < 0)
		return 0;

	isp = cmos->hdr.isp;
	gain_limit = (int32_t)stab.global_max_sensor_digital_gain << 11;
	requested_gain = gain_limit;
	if (gain_limit >= (int32_t)gain_log2)
		requested_gain = (int32_t)gain_log2;

	result = isp->sensor.ctrl.alloc_digital_gain(requested_gain, &isp->sensor.ctrl.param.sensor_ctx);
	if (result < 0)
		return 0;

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ea4c origin=model_output original=cmos_alloc_isp_digital_gain */
uint32_t cmos_alloc_isp_digital_gain(struct t20_fsm_cmos *fsm, int gain_log2)
{
	uint32_t hw_limit;
	uint32_t gain_limit;

	if (gain_log2 < 0)
		return 0;

	gain_limit = (uint32_t)stab.global_max_isp_digital_gain << 11;
	if (gain_log2 < (int)gain_limit)
		gain_limit = (uint32_t)gain_log2;

	hw_limit = fsm->isp_dgain_hw_max_log2;
	if ((int)hw_limit < (int)gain_limit)
		gain_limit = hw_limit;

	return gain_limit;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ea80 origin=model_output original=cmos_get_manual_again_log2 */
int32_t cmos_get_manual_again_log2(int32_t *cmos)
{
	if (stab.global_manual_sensor_analog_gain == 0)
		return -1;
	return cmos_alloc_sensor_analog_gain(cmos, stab.global_sensor_analog_gain << 11);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001eaac origin=model_output original=cmos_get_manual_dgain_log2 */
int32_t cmos_get_manual_dgain_log2(int32_t *cmos)
{
	if (stab.global_manual_sensor_digital_gain == 0)
		return -1;
	return cmos_alloc_sensor_digital_gain(cmos, (int32_t)stab.global_sensor_digital_gain << 11);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ead8 origin=model_output original=cmos_get_manual_isp_dgain_log2 */
int cmos_get_manual_isp_dgain_log2(void *cmos)
{
	if (stab.global_manual_isp_digital_gain == 0)
		return -1;
	return cmos_alloc_isp_digital_gain(cmos, (uint32_t)stab.global_isp_digital_gain << 11);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001eb04 origin=model_output original=cmos_convert_integration_time_ms2lines */
uint32_t cmos_convert_integration_time_ms2lines(uint32_t *cmos_words, uint32_t ms)
{
	struct t20_isp_ctx *isp = (struct t20_isp_ctx *)(uintptr_t)cmos_words[0];
	uint32_t (*get_lines_per_second)(void *, uint32_t) =
		(void *)isp->sensor.ctrl.get_normal_fps;
	uint32_t result = get_lines_per_second(&isp->sensor.ctrl.param, 0);
	uint32_t line_length = isp->sensor.ctrl.param.total.height;

	return ((result * line_length) >> 8) * ms / 1000;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001eb5c origin=model_output original=cmos_update_exposure_partitioning_lut */
int32_t cmos_update_exposure_partitioning_lut(int32_t *cmos_words)
{
	int32_t *sensor = (int32_t *)cmos_words[0];
	int32_t priority = ((struct t20_fsm_cmos *)cmos_words)->partition_mode;
	int32_t *partition;
	int32_t total_log2;
	int32_t *lut_slot;
	int32_t *lut_end;
	int32_t type;
	int32_t limit;
	int32_t log2_limit;
	int32_t acc;
	int32_t slot_value;

	if (priority == 0x2a)
		partition = (int32_t *)&exposure_partition_int_priority;
	else
		partition = (int32_t *)&exposure_partitions_balanced;

	total_log2 = sensor[0x64/4] + sensor[0x68/4] + ((struct t20_fsm_cmos *)cmos_words)->isp_dgain_hw_max_log2;

	/* OEM 0x1e1fc: one accumulator per partition type (0 integration
	 * time, 1 gain) in two stack words sp+16/sp+20, zeroed per call; the
	 * slot gets the part of the type's log2 limit not yet covered by
	 * earlier slots of the same type.  Slots of other types are left
	 * unchanged.  The recovery used one accumulator pointer that walked
	 * along exp_lut with the slot index. */
	int32_t accs[2] = { 0, 0 };

	for (lut_slot = (int32_t *)((char *)&exp_lut), lut_end = (int32_t *)((char *)&exp_lut + 0x28);
	     lut_slot != lut_end; lut_slot++, partition = (int32_t *)((char *)partition + 2)) {
		type = (uint32_t)(*(unsigned char *)partition);
		if (type >= 2)
			continue;
		limit = (uint32_t)(*((unsigned char *)partition + 1));
		if (type == 1) {
			log2_limit = total_log2;
			if (limit != 0)
				log2_limit = log2_fixed_to_fixed(limit, 0, 0x10);
		} else if (limit != 0) {
			int32_t lines = cmos_convert_integration_time_ms2lines(cmos_words, limit);
			int32_t min_lines = sensor[0x6c/4];
			if ((uint32_t)lines >= (uint32_t)min_lines)
				min_lines = lines;
			log2_limit = log2_fixed_to_fixed(min_lines, 0, 0x10);
		} else {
			log2_limit = log2_fixed_to_fixed(sensor[0x78/4], 0, 0x10);
		}
		acc = accs[type];
		slot_value = log2_limit - acc;
		if (slot_value < 0)
			slot_value = 0;
		*lut_slot = slot_value;
		accs[type] = acc + slot_value;
	}

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ecac origin=model_output original=cmos_init */
int32_t cmos_init(int32_t *cmos_ptr)
{
	struct t20_fsm_cmos *cmos = (struct t20_fsm_cmos *)cmos_ptr;

	cmos_update_exposure_partitioning_lut(cmos_ptr);
	cmos->word_0c = 0x81;
	cmos_request_interrupt(cmos_ptr, 0x81);
	return _init_fps_cnt(&cmos_ptr[0x6a]);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ed00 origin=model_output original=cmos_get_lines_per_second */
int32_t cmos_get_lines_per_second(int32_t *cmos_words)
{
	uint32_t fps = cmos_get_fps(cmos_words);
	const void *sensor = *(const void **)cmos_words;
	uint16_t field;

	if (fps < 1792)
		fps = 1792;

	field = cmos_get_fps_u16_field(sensor);

	return (int32_t)(((uint32_t)fps * (uint32_t)field) >> 8);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ed48 origin=model_output original=cmos_get_frame_exposure_set */
void *cmos_get_frame_exposure_set(void *cmos, int32_t frame)
{
	struct t20_fsm_cmos *fsm = cmos;
	int32_t index;

	index = frame + fsm->history_index;
	if (index < 0)
		index += 8;
	else if (index >= 8)
		index -= 8;
	return t20_member_ptr(fsm, history[index]);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ed7c origin=model_output original=cmos_update_exposure_history */
uint32_t cmos_update_exposure_history(int32_t *cmos_words)
{
	struct t20_fsm_cmos *cmos = (struct t20_fsm_cmos *)cmos_words;
	struct t20_isp_ctx *isp = cmos->hdr.isp;
	struct t20_fw_outer *fw = isp->fw;
	uint32_t gain;
	uint32_t reg;
	uint32_t result;
	unsigned int i;

	if ((int32_t)cmos->history_index < 0) {
		cmos->history_index = 0;
		for (i = 0; i <= isp->sensor.ctrl.param.integration_time_apply_delay; i++)
			cmos_store_frame_exposure_set(
				cmos_words, cmos_get_frame_exposure_set(cmos_words, i));
	}

	if (fw->irq_locked == 0)
		system_hw_interrupts_disable();
	cmos_store_frame_exposure_set(cmos_words, (int32_t *)&cmos->next);
	if (fw->irq_locked == 0)
		system_hw_interrupts_enable();

	if (stab.global_manual_integration_time == 0)
		stab.global_integration_time = cmos->integration_time;

	gain = math_exp2(cmos->sensor_again_log2, 0x10, 0);
	reg = APICAL_READ_32(0x400a8);
	APICAL_WRITE_32(0x400a8, (gain << 16) | (reg & 0xffff));

	if (stab.global_manual_sensor_analog_gain == 0)
		stab.global_sensor_analog_gain = (uint8_t)(cmos->sensor_again_log2 >> 11);

	gain = math_exp2(cmos->sensor_dgain_log2 + cmos->isp_dgain_log2, 0x10, 0x10);
	reg = APICAL_READ_32(0x400a0);
	APICAL_WRITE_32(0x400a0,
		((gain >> 8) & 0xff00) | (reg & 0xffff00ff));
	reg = APICAL_READ_32(0x400a0);
	APICAL_WRITE_32(0x400a0,
		(((gain & 0xffff) >> 6) << 16) | (reg & 0xfc00ffff));

	if (stab.global_manual_sensor_digital_gain == 0)
		stab.global_sensor_digital_gain = (uint8_t)(cmos->sensor_dgain_log2 >> 11);

	result = stab.global_manual_isp_digital_gain;
	if (result == 0) {
		result = cmos->isp_dgain_log2 >> 11;
		stab.global_isp_digital_gain = (uint8_t)result;
	}

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001efac origin=model_output original=cmos_move_exposure_history */
uint32_t cmos_move_exposure_history(uint32_t *cmos_words)
{
	struct t20_fsm_cmos *cmos = (struct t20_fsm_cmos *)cmos_words;
	uint32_t index = cmos->history_index + 1;
	struct t20_isp_ctx *isp;
	struct t20_exposure_set *cur;
	struct t20_exposure_set *prev;
	uint32_t wdr_mode;
	uint32_t result;
	uint32_t long_first;
	uint32_t integration_time;
	uint32_t dgain_log2;
	uint32_t again_log2;
	uint32_t gain_ratio;
	uint32_t divisor;

	if (index >= 8)
		index = 0;

	isp = cmos->hdr.isp;
	cmos->history_index = index;
	cur = cmos_get_frame_exposure_set(cmos,
		isp->sensor.ctrl.param.integration_time_apply_delay);
	memcpy(cur, &cmos->next, sizeof(cmos->next));
	wdr_mode = isp->general.wdr_mode;

	if (wdr_mode == 1 || wdr_mode == 3) {
		/* the gains of this frame act on the exposure pair one
		 * integration-time delay later: rescale the ratio */
		prev = cmos_get_frame_exposure_set(cmos,
			isp->sensor.ctrl.param.integration_time_apply_delay - 1);
		result = cmos->exposure_ratio;
		if (result != 0x40) {
			long_first = APICAL_READ_32(0x7c) & 1;
			integration_time = cur->integration_time;
			again_log2 = cur->again_log2;
			dgain_log2 = cur->dgain_log2;

			if (long_first != 0) {
				cur->integration_time_long = integration_time;
				gain_ratio = math_exp2(prev->again_log2 + prev->dgain_log2 -
						       (again_log2 + dgain_log2), 0x10, 6);
				divisor = cur->integration_time_long;

				if (divisor == 0)
					cur->exposure_ratio = 0x40;
				else
					cur->exposure_ratio = gain_ratio *
						(uint32_t)prev->integration_time_long / divisor;
			} else {
				cur->integration_time_long =
					((uint32_t)cmos->exposure_ratio * integration_time) >> 6;
				gain_ratio = math_exp2(again_log2 + dgain_log2 -
						       (prev->again_log2 + prev->dgain_log2), 0x10, 6);
				divisor = cur->integration_time;

				if (divisor == 0)
					cur->exposure_ratio = 0x40;
				else
					cur->exposure_ratio = gain_ratio *
						(uint32_t)cur->integration_time_long / divisor;

				cur->isp_dgain = prev->isp_dgain;
			}

			result = 0;
			if ((uint32_t)cur->exposure_ratio < 0x40) {
				result = 0x40;
				cur->exposure_ratio = 0x40;
			}
		} else {
			cur->integration_time_long = cur->integration_time;
			cur->exposure_ratio = 0x40;
		}
	} else {
		cur->integration_time_long = cur->integration_time;
		result = 0x40;
		cur->exposure_ratio = 0x40;
	}

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001f16c origin=model_output original=cmos_fsm_process_interrupt */

/*
 * The T20 recovery collapsed this ISR to an empty 13-instruction function.
 * T20 and T30 use the same Apical firmware state layout and interrupt
 * protocol here; the body below restores the complete frame-start and
 * exposure-update paths while retaining the T20 register map.
 */
uint32_t cmos_fsm_process_interrupt(int32_t *fsm_ptr, char irq)
{
	uint32_t result = 7;
	struct t20_fsm_cmos *cmos = (struct t20_fsm_cmos *)fsm_ptr;
	struct t20_isp_ctx *isp = cmos->hdr.isp;
	uint32_t interrupt = (uint32_t)(uint8_t)irq;

	if (interrupt == 0) {
		uint32_t wdr_mode = isp->general.wdr_mode;
		int32_t isp_dgain = cmos->frame_update.isp_dgain;
		uint32_t value;
		int16_t wb_gain[4];
		int i;

		value = math_exp2(isp_dgain,
			(wdr_mode - 1) < 2 ? 0x11 : 0x10, 8);
		APICAL_WRITE_32(0x1a0,
			(APICAL_READ_32(0x1a0) & 0xfffff000) | (value & 0xfff));

		/*
		 * Firmware cmos_func.c.o 0xd18..0xd8c: the AWB output gains
		 * (AWB fsm wb_log2[0..3]) become the four
		 * channel gains in that order (gain 0 -> 0x300), with 17 bits of
		 * fraction in sensor modes 1 and 2 (16 otherwise), like the
		 * exposure gain above. The recovered loop reversed the order
		 * and the precision.
		 */
		for (i = 4; i != 0; i--) {
			int32_t gain_log2 = isp->awb.wb_log2[4 - i];
			uint32_t mode = isp->general.wdr_mode;

			value = math_exp2(gain_log2,
				(mode - 1) < 2 ? 0x11 : 0x10, 8);
			wb_gain[4 - i] = value >= 0x1000 ?
				0xfff : (int16_t)value;
		}

		wdr_mode = isp->general.wdr_mode;
		/* black-level compensation in sensor modes 1..3 (firmware
		 * 0xd90: skipped when mode - 1 > 2) */
		if ((wdr_mode - 1) <= 2) {
			int16_t black[4];

			black[0] = APICAL_READ_32(0x310) & 0xfff;
			black[1] = APICAL_READ_32(0x314) & 0xfff;
			black[2] = APICAL_READ_32(0x318) & 0xfff;
			black[3] = APICAL_READ_32(0x31c) & 0xfff;
			for (i = 0; i != 4; i++) {
				uint32_t divisor = 0xfff - (uint16_t)black[i];

				if (divisor == 0)
					divisor = 1;
				wb_gain[i] = (int16_t)
					((0xfff00u / divisor *
					  (uint16_t)wb_gain[i]) >> 8);
			}
		}

		if (t20_simple_awb && t20_simple_awb_initialized) {
			/*
			 * AWB owns four normalized IQ-derived gains.  Preserve them across
			 * the frame-start writer instead of multiplying feedback into the
			 * recovered OEM log-domain scratch fields a second time.
			 */
			wb_gain[0] = t20_simple_awb_gain_00;
			wb_gain[1] = t20_simple_awb_gain_01;
			wb_gain[2] = t20_simple_awb_gain_10;
			wb_gain[3] = t20_simple_awb_gain_11;
		}

		APICAL_WRITE_32(0x300, (APICAL_READ_32(0x300) & 0xfffff000) |
			((uint16_t)wb_gain[0] & 0xfff));
		APICAL_WRITE_32(0x304, (APICAL_READ_32(0x304) & 0xfffff000) |
			((uint16_t)wb_gain[1] & 0xfff));
		APICAL_WRITE_32(0x308, (APICAL_READ_32(0x308) & 0xfffff000) |
			((uint16_t)wb_gain[2] & 0xfff));
		APICAL_WRITE_32(0x30c, (APICAL_READ_32(0x30c) & 0xfffff000) |
			((uint16_t)wb_gain[3] & 0xfff));
		if (t20_trace_events) {
			static unsigned int wb_calls, wb_prints;

			if (wb_calls++ % 64 == 0 && wb_prints++ < 40)
			{
				struct t20_fsm_awb *awb = &isp->awb;

				printk(KERN_INFO "T20AWB cmos wb=%03x/%03x/%03x/%03x mode=%u awb state=%d req=%08x pend=%08x irq4=%u ev4=%u ev11=%u ev15=%u ev16=%u sw4=%u sw7=%u sw8=%u sw11=%u sensor state=%d\n",
				       APICAL_READ_32(0x300) & 0xfff,
				       APICAL_READ_32(0x304) & 0xfff,
				       APICAL_READ_32(0x308) & 0xfff,
				       APICAL_READ_32(0x30c) & 0xfff,
				       isp->general.wdr_mode,
				       awb->hdr.state, awb->hdr.pending_irq,
				       awb->word_0c, t20_awb_irq4,
				       t20_awb_ev[4], t20_awb_ev[11], t20_awb_ev[15],
				       t20_awb_ev[16], t20_awb_switch[4],
				       t20_awb_switch[7], t20_awb_switch[8],
				       t20_awb_switch[11],
				       isp->sensor.hdr.state);
			}
		}

		if (wdr_mode == 1 || wdr_mode == 3) {
			int32_t exposure_ratio = cmos->frame_update.exposure_ratio;
			uint32_t reg;

			APICAL_WRITE_32(0x24c,
				(APICAL_READ_32(0x24c) & 0xfffff000) |
				(exposure_ratio & 0xfff));
			/* OEM: 0x400ac, high half replaced (vendor 0x1ed14). */
			reg = APICAL_READ_32(0x400ac);
			APICAL_WRITE_32(0x400ac, (reg & 0xffff) |
				((uint32_t)(uint16_t)exposure_ratio << 16));
		}

		value = t20_cmos_frame_set(cmos, 0)->integration_time;
		return _process_fps_cnt((uintptr_t)&cmos->fps_cnt,
			!(isp->sensor.ctrl.param.integration_time_max < value));
	}

	if (interrupt != 7)
		return result;

	cmos_move_exposure_history((uint32_t *)cmos);
	/*
	 * Sensor ownership: compact AE queues its own sensor writes through the
	 * SDK I2C bridge and does not fill the CMOS exposure history, so with
	 * t20_simple_ae the history only keeps moving for ABI consumers.  With
	 * the OEM AE (t20_simple_ae=0) the history is complete and vendor-equal
	 * (filled by cmos_update_exposure_history from the exposure event 8);
	 * it needs the firmware thread running, see tx_isp_t20_fw_may_park()
	 * (openimp #609).
	 */
	if (t20_simple_ae)
		return result;
	{
		struct t20_sensor_control *sensor = &isp->sensor.ctrl;
		uint32_t wdr_mode = isp->general.wdr_mode;
		uint32_t delay = sensor->param.integration_time_apply_delay;
		int32_t exposure;
		int32_t exposure_ratio;
		int32_t analog_gain;
		int32_t digital_gain;
		int32_t isp_gain;
		int32_t long_exposure;
		struct t20_sbus *bus = &sensor->sbus;
		uint32_t reg;

		if (wdr_mode == 1 || wdr_mode == 3) {
			exposure = t20_cmos_frame_set(cmos, delay)->
				integration_time_long;
			exposure_ratio = t20_cmos_frame_set(cmos, 1)->
				exposure_ratio;
			reg = APICAL_READ_32(0x400a4);
			if (APICAL_READ_32(0x7c) & 1)
				reg |= (uint32_t)exposure << 16;
			else
				reg |= (uint16_t)exposure;
			APICAL_WRITE_32(0x400a4, reg);
			long_exposure = exposure;
		} else {
			exposure = t20_cmos_frame_set(cmos, delay)->
				integration_time;
			exposure_ratio = 0x40;
			reg = APICAL_READ_32(0x400a4);
			APICAL_WRITE_32(0x400a4,
				reg | ((uint32_t)exposure << 16));
			long_exposure = exposure;
		}

		analog_gain = t20_cmos_frame_set(cmos,
			sensor->param.analog_gain_apply_delay)->again_reg;
		digital_gain = t20_cmos_frame_set(cmos,
			sensor->param.digital_gain_apply_delay)->dgain_reg;
		isp_gain = t20_cmos_frame_set(cmos, 1)->isp_dgain;
		if (t20_trace_events && t20_cmos_trace_count++ < 12)
			printk(KERN_INFO
			       "T20CMOS irq7 ring=%u it=%d again=%d dgain=%d isp=%d long=%d\n",
			       cmos->history_index, exposure, analog_gain,
			       digital_gain, isp_gain, long_exposure);

		{
			/* OEM 0x1f2f4-0x1f304 copies its stack tuple to the
			 * cmos frame_update.  These six words are the sensor
			 * callback ABI, not an arbitrary exposure tuple. */
			int32_t update[6] = {
				exposure, analog_gain, digital_gain,
				isp_gain, exposure_ratio, long_exposure,
			};
			memcpy(&cmos->frame_update, update, sizeof(update));
		}

		sensor->start_changes(bus, &sensor->param.sensor_ctx);
		sensor->set_integration_time(bus, (uint16_t)exposure,
			&sensor->param);
		sensor->set_analog_gain(bus, analog_gain,
			&sensor->param.sensor_ctx);
		isp->sensor.black_again_log2 = cmos->sensor_again_log2 >> 12;
		isp->sensor.black_again_reg = analog_gain;
		sensor_update_black((int32_t *)&isp->sensor);
		sensor->set_digital_gain(bus, digital_gain,
			&sensor->param.sensor_ctx);
		sensor->end_changes(bus, &sensor->param.sensor_ctx);
	}

	result = (uint32_t)stab.global_anti_flicker_frequency << 8;
	if (stab.global_antiflicker_enable == 0)
		result = 0;
	if (result != cmos->antiflicker_freq) {
		cmos->antiflicker_freq = (uint16_t)result;
		return apical_isp_raise_event(cmos->hdr.isp, 2);
	}
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001f724 origin=model_output original=cmos_inttime_update */
int32_t cmos_inttime_update(int32_t *cmos_words)
{
	struct t20_fsm_cmos *cmos = (struct t20_fsm_cmos *)cmos_words;
	int32_t time_log2 = 0;
	int32_t target = cmos->exposure_log2;
	int32_t covered;
	int32_t back;
	int32_t type;
	int32_t part;
	struct t20_isp_ctx *isp;
	uint32_t period;
	uint32_t period_div;
	uint32_t fps;
	const struct t20_exposure_tuning *tuning;
	uint32_t time_up;
	uint32_t time_down;
	uint32_t cur_periods;
	uint32_t new_periods;
	uint32_t up_periods;
	int32_t step;
	const uint8_t *partitions;
	int32_t manual;
	int32_t flicker_log2;
	int32_t antiflicker;

	if (stab.global_manual_integration_time == 0) {
		if (cmos->ratio_mode != 1) {
			/* the manual gains take their share first */
			manual = cmos_get_manual_again_log2(cmos_words);
			if (manual >= 0)
				target -= manual;

			manual = cmos_get_manual_dgain_log2(cmos_words);
			if (manual >= 0)
				target -= manual;

			manual = cmos_get_manual_isp_dgain_log2(cmos_words);
			if (manual >= 0)
				target -= manual;

			if (target < 0)
				target = 0;

			/*
			 * Walk the partition list and sum up the integration
			 * time slots until the target is covered.  "back"
			 * counts 0, -1, .. so entry -back is the current one,
			 * and the antiflicker frequency is read at both loop
			 * exits, as recovered (identical code).
			 */
			covered = 0;
			back = 0;
			while (1) {
				partitions = (cmos->partition_mode == 42) ?
					exposure_partition_int_priority :
					exposure_partitions_balanced;
				type = ((const struct t20_exposure_partition *)partitions)[-back].type;
				part = ((int32_t *)exp_lut)[-back];

				if (type < 2) {
					if (type != 0) {
						covered += part;
					} else {
						if (target < covered + part)
							part = target - covered;
						time_log2 += part;
						covered += part;
					}
					if (covered >= target) {
						antiflicker = cmos->antiflicker_freq;
						break;
					}
				}

				back -= 1;
				if (back == -T20_EXPOSURE_PARTITIONS) {
					antiflicker = cmos->antiflicker_freq;
					break;
				}
			}

			if (antiflicker != 0 && cmos->ratio_mode == 0 &&
			    stab.global_antiflicker_enable != 0) {
				/* lines per half mains period */
				fps = cmos_get_fps(cmos);
				period = fps * ((struct t20_isp_ctx *)cmos->hdr.isp)->sensor.ctrl.param.total.height;
				period_div = (uint32_t)cmos->antiflicker_freq << 1;
				if (period_div == 0)
					__builtin_trap();
				period = period / period_div;

				if (period != 0) {
					/* at least one period, if the target allows */
					flicker_log2 = log2_fixed_to_fixed(period, 0, 0x10);
					isp = cmos->hdr.isp;
					if (time_log2 < flicker_log2) {
						if (target < flicker_log2)
							flicker_log2 = target;
						time_log2 = flicker_log2;
					}

					/* keep the count of flicker periods
					 * when one tuning step is enough */
					tuning = (const struct t20_exposure_tuning *)_GET_UINT_PTR(
						_GET_HDR_TABLE_INDEX(0x92, isp->general.wdr_mode));
					cur_periods = cmos->integration_time / period;
					new_periods = math_exp2(time_log2, 0x10, 0) / period;

					if (new_periods != cur_periods) {
						step = tuning->antiflicker_step;
						time_up = math_exp2(time_log2 + step, 0x10, 0);
						time_down = math_exp2(time_log2 - step, 0x10, 0);

						if (new_periods >= cur_periods) {
							/* one period more than now */
							if (time_down / period >= cur_periods)
								time_log2 -= step;
						} else if ((uint32_t)step < (uint32_t)(target - time_log2)) {
							up_periods = time_up / period;
							if (!(cur_periods < up_periods))
								time_log2 += step;
						}
					}
				}
			}
		} else {
			time_log2 = target -
				log2_fixed_to_fixed(cmos->fixed_ratio, 8, 0x10);
		}
	}

	if (t20_trace_events && t20_cmos_trace_count < 12)
		printk(KERN_INFO "T20CMOS inttime exposure=%d target=%d partition=%d\n",
		       cmos->exposure_log2, target, time_log2);
	return cmos_alloc_integration_time(cmos_words, time_log2);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fa54 origin=model_output original=cmos_analog_gain_update */
int32_t cmos_analog_gain_update(int32_t *cmos_words)
{
	struct t20_fsm_cmos *cmos = (struct t20_fsm_cmos *)cmos_words;
	int32_t target_log2 = cmos->target_gain_log2;
	int32_t manual_log2 = cmos_get_manual_again_log2(cmos_words);
	int32_t gain = manual_log2;

	if (manual_log2 < 0) {
		gain = target_log2 - 0x1000;
		if (gain < 0)
			gain = 0;
	}

	int32_t result = cmos_alloc_sensor_analog_gain(cmos, gain);

	/* OEM 0x1f144..0x1f178: hysteresis -- a new gain within +-0xfff of
	 * the previous one re-allocates the previous gain (a1 = s0[460]);
	 * signed compares.  The recovery allocated gain 0 and compared as
	 * pointers (unsigned). */
	if (stab.global_manual_sensor_analog_gain == 0) {
		int32_t prev_gain = cmos->sensor_again_log2;

		if (result != prev_gain && gain >= prev_gain - 0xfff && prev_gain + 0xfff >= gain)
			result = cmos_alloc_sensor_analog_gain(cmos, prev_gain);
	}

	cmos->sensor_again_log2 = result;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fafc origin=model_output original=cmos_digital_gain_update */
uint32_t cmos_digital_gain_update(int32_t *cmos_words)
{
	int32_t manual_log2;
	int32_t sensor_gain;
	int32_t result;

	manual_log2 = cmos_get_manual_dgain_log2(cmos_words);
	sensor_gain = manual_log2;
	if (manual_log2 < 0) {
		sensor_gain = cmos_alloc_sensor_digital_gain(cmos_words,
			cmos_words[0x1d8 / 4] - cmos_words[0x1cc / 4]);
	}
	((void **)cmos_words)[0x1d0 / 4] = sensor_gain;

	result = cmos_get_manual_isp_dgain_log2(cmos_words);
	if (result < 0) {
		result = cmos_alloc_isp_digital_gain(cmos_words,
			cmos_words[0x1d8 / 4] - cmos_words[0x1cc / 4] - sensor_gain);
	}
	((void **)cmos_words)[0x1d4 / 4] = result;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fb98 origin=model_output original=get_quantised_integration_time */
int32_t get_quantised_integration_time(uint32_t *cmos, uint32_t time)
{
    struct t20_fsm_cmos *fsm = (struct t20_fsm_cmos *)cmos;
    uint32_t *requested = time;
    uint32_t fps;
    uint32_t *sensor;
    uint32_t line_len;
    uint32_t quantum;
    uint32_t result;

    if (fsm->antiflicker_freq == 0)
        return requested;

    if (fsm->manual_gain != 0)
        return requested;

    fps = cmos_get_fps(cmos);
    sensor = *(uint32_t *)cmos;
    line_len = ((struct t20_isp_ctx *)sensor)->sensor.ctrl.param.total.height;
    quantum = (fps * line_len) / (fsm->antiflicker_freq << 1);

    if (quantum == 0)
        return requested;

    result = 1;
    if ((uintptr_t)requested / quantum != 0)
        result = (uintptr_t)requested / quantum;

    return result * quantum;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fc24 origin=model_output original=get_quantised_long_integration_time */
int32_t get_quantised_long_integration_time(int32_t *cmos_words, int32_t time, int32_t limit)
{
	int32_t *params = *(int32_t **)cmos_words;
	uint32_t min_time = params[27]; /* offset 0x6c */
	uint32_t value = time;	/* OEM 0x1f454: both compares unsigned (sltu) */

	if (value >= min_time) {
		if (value >= (uint32_t)limit)
			value = limit;
		min_time = value;
	}

	return get_quantised_integration_time(cmos_words, min_time);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fc54 origin=model_output original=cmos_antiflicker_update */
int32_t cmos_antiflicker_update(int32_t *cmos_words)
{
	uint16_t *field = (uint16_t *)((uintptr_t)cmos_words + 452);
	int32_t result = get_quantised_integration_time(cmos_words, *field);

	if ((uint32_t)result < (uint32_t)*field)
		*field = (uint16_t)result;

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fc94 origin=model_output original=cmos_long_exposure_update */
uint32_t cmos_long_exposure_update(struct t20_fsm_cmos *cmos)
{
	/* OEM 0x1f334.  The sensor alloc_integration_time callback gets the
	 * short integration time (0x1c4) and clamps it; the long integration
	 * time is the u16 at 0x1c8.  Both SHORT and LONG exposures are set
	 * here: the WDR ratio scales the requested exposure, the quantiser
	 * limits the long time and exposure_ratio is the Q6 ratio that was
	 * actually programmed. */
	struct t20_isp_ctx *dev = cmos->hdr.isp;
	uint8_t wdr_mode = dev->general.wdr_mode;
	void (*alloc_integration_time)(uint16_t *, struct t20_sensor_context *) =
		dev->sensor.ctrl.alloc_integration_time;
	uint32_t ratio, max_long_time, long_time;
	uint16_t short_time;

	if (wdr_mode != 1 && wdr_mode != 3) {
		cmos->exposure_ratio = 0x40;	/* Q6 unity */
		alloc_integration_time(&cmos->integration_time,
				       &dev->sensor.ctrl.param.sensor_ctx);
		return 0;
	}

	ratio = cmos->ratio_request;
	if (ratio < 0x40)
		ratio = 0x40;
	max_long_time = dev->sensor.ctrl.param.integration_time_long_max;
	long_time = (ratio * cmos->integration_time) >> 6;
	if (long_time >= 0x10000)
		long_time = 0xffff;

	long_time = get_quantised_long_integration_time((int32_t *)cmos, long_time,
							max_long_time);
	if (!(max_long_time < long_time))
		max_long_time = long_time;
	dev = cmos->hdr.isp;		/* reload: the callback may have changed it */
	cmos->integration_time_long = (uint16_t)max_long_time;
	dev->sensor.ctrl.alloc_integration_time(&cmos->integration_time,
						&dev->sensor.ctrl.param.sensor_ctx);

	short_time = cmos->integration_time;
	/* #1964: stock has GCC's divide trap here (kernel stop); keep the last ratio */
	if (short_time == 0)
		return 0;

	cmos->exposure_ratio = ((uint32_t)cmos->integration_time_long << 6) / short_time;
	return short_time;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fd80 origin=model_output original=cmos_calc_target_gain */
int32_t cmos_calc_target_gain(void *cmos)
{
	int32_t result;
	int32_t delta;
	int32_t prev_gain;
	uint8_t manual;
	struct t20_fsm_cmos *fsm = cmos;

	manual = fsm->manual_gain;
	if (manual != 1) {
		result = fsm->exposure_log2 -
			log2_fixed_to_fixed(fsm->field_1c4, 0, 0x10);
	} else {
		result = log2_fixed_to_fixed((int32_t)fsm->field_14, 8, 0x10);
	}

	if (result < 0)
		result = 0;

	prev_gain = (int32_t)fsm->target_gain_log2;
	delta = result - prev_gain;
	if (delta < 0)
		delta = -delta;

	fsm->target_gain_delta = delta;
	fsm->target_gain_log2 = result;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fe18 origin=model_output original=cmos_set_exposure_target */
int32_t cmos_set_exposure_target(void *cmos_ptr, int32_t target, int32_t ratio)
{
	struct t20_fsm_cmos *cmos = cmos_ptr;
	struct t20_isp_ctx *isp = cmos->hdr.isp;
	const struct t20_exposure_tuning *tuning;
	int32_t exposure;
	int32_t jump;
	int32_t diff;
	int32_t sign;

	if (isp->defect_pixel.field_14 != 0)
		return 0;

	tuning = (const struct t20_exposure_tuning *)_GET_UINT_PTR(
		_GET_HDR_TABLE_INDEX(0x92, isp->general.wdr_mode));
	exposure = cmos->exposure_log2;
	jump = tuning->target_jump;

	/* |exposure - target|, compared unsigned like the vendor (0x1f6b8) */
	diff = exposure - target;
	sign = diff >> 31;
	if ((uint32_t)((sign ^ diff) - sign) >= (uint32_t)jump) {
		/* large change (openimp #594, vendor 0x1f6c4): start half a
		 * jump before the target, on the side of the current value */
		uint32_t half = (uint32_t)jump >> 1;

		cmos->exposure_log2 = (target < exposure) ?
			target + half : target - half;
	}

	cmos->ratio_request = ((uint32_t)ratio > 0x400) ? 0x400 : ratio;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000023180 origin=model_output original=adjust_exposure */
int32_t adjust_exposure(struct t20_fw_outer *fw, int32_t correction)
{
	struct t20_isp_ctx *ctx = &fw->isp[0];
	struct t20_exposure_set *exposure;
	int32_t *frame;
	int32_t exposure_new;

	/*
	 * Keep the counter pointer-typed and increment it through uintptr_t:
	 * that is what makes GCC compare the old index and schedule the store
	 * in the branch delay slot, exactly like the OEM loop.
	 */
	for (frame = 0; frame != 8; ) {
		exposure = cmos_get_frame_exposure_set(&ctx->cmos,
						      (int32_t)(uintptr_t)frame);
		frame = (int32_t *)((uintptr_t)frame + 1);
		exposure_new = correction + exposure->exposure_log2;
		if (exposure_new < 0)
			exposure_new = 0;
		exposure->exposure_log2 = exposure_new;
	}

	ae_exposure_correction((uintptr_t)&ctx->ae, correction);
	cmos_set_exposure_target(&ctx->cmos, ctx->ae.exposure_log2,
				 ctx->ae.exposure_ratio);
	return apical_fw_raise_event(fw, 8);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027740 origin=fragment_seed original=cmos_fsm_clear */
T20_NO_STORE_MERGE void* cmos_fsm_clear(struct t20_fsm_cmos *fsm)
{
	uintptr_t isp_dgain_limit;

	/* OEM 0x26e1c: reset the manual/exposure state to auto. */
	fsm->field_14 = 1;		/* manual gain value (Q8) */
	fsm->field_18 = 0x100;		/* Q8 unity */
	fsm->exposure_log2 = 0x20000;	/* Q16: exposure 2.0 */
	fsm->partition_mode = 0x29;	/* gain first when splitting a target */
	fsm->history_index = (uint32_t)-1;	/* empty exposure ring */
	fsm->antiflicker_freq = 50 << 8;	/* 50 Hz, Q8 */
	fsm->ratio_request = 0x40;	/* Q6 unity */
	fsm->exposure_ratio = 0x40;	/* Q6 unity */
	fsm->manual_gain = 0;		/* auto gain */
	fsm->integration_time = 0;
	fsm->field_1c6 = 0;
	fsm->integration_time_long = 0;
	fsm->isp_dgain_log2 = 0;
	fsm->target_gain_log2 = 0;

	/* ISP digital-gain hardware limit: Q16 log2 of 4095 plus 4.0
	 * (0x40000), i.e. the AE exposure limit. */
	isp_dgain_limit = (uintptr_t)log2_fixed_to_fixed(4095, 12, 16) + 0x40000;
	fsm->isp_dgain_hw_max_log2 = isp_dgain_limit;

	return (void *)isp_dgain_limit;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000277d8 origin=model_output original=cmos_request_interrupt */
int32_t cmos_request_interrupt(int32_t *fsm, int32_t mask)
{
	return t20_fsm_request_interrupt(fsm, mask);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002785c origin=model_output original=cmos_fsm_switch_state */
int cmos_fsm_switch_state(int32_t *fsm, int32_t new_state)
{
	/* OEM 0x26efc.  Leaving state 1 updates the WDR mode; leaving the
	 * gain states 3..5 raises event 19; leaving the exposure states 6..8
	 * (for a state outside 6..8) runs the long-exposure update; the
	 * target state then selects the update to run -- independent of the
	 * old state, except that cmos_calc_target_gain() only runs when
	 * entering 3..5 from outside. */
	int32_t old_state = fsm[1];

	if (new_state == old_state)
		return 0;
	((void **)fsm)[1] = new_state;

	if (old_state == 1)
		cmos_update_wdr_mode();
	else if ((uint32_t)(old_state - 3) < 3 && (uint32_t)(new_state - 3) >= 3)
		apical_isp_raise_event(*fsm, 19);

	if ((uint32_t)(old_state - 6) < 3 && (uint32_t)(new_state - 6) >= 3)
		cmos_long_exposure_update((struct t20_fsm_cmos *)fsm);

	if (new_state == 2)
		return cmos_init(fsm);
	if ((uint32_t)(new_state - 3) < 3) {
		if ((uint32_t)(old_state - 3) >= 3)
			cmos_calc_target_gain(fsm);
		if (new_state == 4)
			return cmos_analog_gain_update(fsm);
		if (new_state == 5)
			return cmos_digital_gain_update(fsm);
		return 0;
	}
	if (new_state == 7)
		return cmos_inttime_update(fsm);
	if (new_state == 8)
		return cmos_antiflicker_update(fsm);
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000279e0 origin=model_output original=cmos_fsm_process_state */
int32_t cmos_fsm_process_state(int32_t *fsm_ptr)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	int32_t state;
	int32_t next_state;

	for (;;) {
		state = fsm->state;
		switch (state) {
		case 2:
			next_state = 0;
			break;
		case 3:
		case 6:
			return 0;
		case 4:
			next_state = 5;
			break;
		case 5:
			cmos_update_exposure_history(fsm_ptr);
			next_state = 1;
			break;
		case 7:
			next_state = 8;
			break;
		case 8:
			next_state = 4;
			break;
		default:
			return 0;
		}

		cmos_fsm_switch_state(fsm_ptr, next_state);
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027aa0 origin=model_output original=cmos_fsm_process_event */
int32_t cmos_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);

	if ((uint32_t)(event - 2) >= 0xf)
		return 0;

	switch (event) {
	case 2:
		if (fsm->state != 1)
			return 0;
		cmos_fsm_switch_state(fsm_ptr, 8);
		cmos_fsm_process_state(fsm_ptr);
		return 1;
	case 3:
	case 4:
	case 6:
	case 7:
	case 9:
	case 0xa:
	case 0xb:
	case 0xc:
	case 0xd:
	case 0xe:
		return 0;
	case 5:
		if (fsm->state != 1)
			return 0;
		cmos_request_interrupt(fsm_ptr, 0x80);
		{
			int32_t *dev = *fsm_ptr;
			*(uint8_t *)((uintptr_t)dev + 0xea) += 1;
		}
		cmos_fsm_process_state(fsm_ptr);
		return 1;
	case 8:
		if (fsm->state != 1)
			return 0;
		cmos_fsm_switch_state(fsm_ptr, 7);
		cmos_fsm_process_state(fsm_ptr);
		return 1;
	case 0xf:
		if (fsm->state != 1)
			return 0;
		cmos_fsm_switch_state(fsm_ptr, 0);
		cmos_fsm_process_state(fsm_ptr);
		return 1;
	case 0x10:
		if (fsm->state != 0)
			return 0;
		cmos_fsm_switch_state(fsm_ptr, 7);
		cmos_fsm_process_state(fsm_ptr);
		return 1;
	default:
		return 0;
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027db0 origin=model_output original=AE_fsm_clear */
int32_t AE_fsm_clear(void *fsm_ptr)
{
	struct t20_fsm_ae *fsm = (struct t20_fsm_ae *)fsm_ptr;

	/* Exact OEM word/byte layout at 0x27db0. */
	memset(fsm->clear_10, 0, sizeof(fsm->clear_10));
	fsm->exposure_ratio = 0x40;
	fsm->field_2c = 0x40;
	fsm->roi = 0x4040c0c0;
	fsm->hist_request = 0;
	return 0x4040c0c0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027df0 origin=model_output original=AE_request_interrupt */
int32_t AE_request_interrupt(int32_t *fsm, int32_t mask)
{
	return t20_fsm_request_interrupt(fsm, mask);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027e74 origin=model_output original=AE_fsm_switch_state */
int32_t AE_fsm_switch_state(int32_t *fsm, int32_t new_state)
{
	int32_t old_state = fsm[1];

	if (new_state == old_state)
		return 5;

	((void **)fsm)[1] = new_state;

	/* OEM 0x27514: event 8 is raised when leaving the busy states 3..5
	 * for a state outside them ((u32)(s - 3) < 3), not for any two
	 * states below 3 */
	if ((uint32_t)(old_state - 3) < 3 && (uint32_t)(new_state - 3) >= 3)
		apical_isp_raise_event(*fsm, 8);

	if (new_state == 0)
		return ae_initialize(fsm);

	if (new_state == 2)
		return AE_request_interrupt(fsm, 8);

	if (new_state == 4)
		return ae_calculate_target(fsm);

	if (new_state == 5)
		return ae_calculate_exposure(fsm);

	return 5;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027f60 origin=model_output original=AE_fsm_process_state */
int32_t AE_fsm_process_state(int32_t *fsm)
{
    int32_t state = t20_hdr(fsm)->state;
    int32_t (*switch_fn)(int32_t *, int32_t) = AE_fsm_switch_state;

    while (1) {
        if (state == 4)
            state = 5;
        else if (state == 5)
            state = 2;
        else {
            if (state != 0)
                return 5;
            state = 1;
        }
        switch_fn(fsm, state);
    }
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027fdc origin=model_output original=AE_fsm_process_event */
int32_t AE_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	int32_t new_state;

	if (event == 0xf) {
		if (fsm->state != 2)
			return 0;
		new_state = 1;
	} else if (event == 0x10) {
		if (fsm->state != 1)
			return 0;
		new_state = 2;
	} else {
		if (event != 1)
			return 0;
		if (fsm->state != 2)
			return 0;
		new_state = 4;
	}

	AE_fsm_switch_state(fsm_ptr, new_state);
	AE_fsm_process_state(fsm_ptr);
	return 1;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002b3e0 origin=model_output original=ae_initialize */
int32_t ae_initialize(int32_t *fsm)
{
    uint32_t i = 0x1e00;
    uint32_t row_end;
    uint32_t word_addr;
    uint32_t shift;
    uint32_t mask;
    uint32_t val;
    uint32_t new_val;

    do {
        row_end = i + 0xf;
        word_addr = i & 0xfffffffc;
        do {
            shift = (i & 3) << 3;
            i++;
            val = APICAL_READ_32(word_addr);
            mask = ~(0xff << (shift & 0x1f));
            new_val = (val & mask) | (0xf << (shift & 0x1f));
            APICAL_WRITE_32(word_addr, new_val);
            word_addr = i & 0xfffffffc;
        } while (i != row_end);
    } while (i != 0x1ee1);

    fsm[3] = 8;
    return AE_request_interrupt(fsm, 8);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002b4c8 origin=fragment_seed original=ae_read_full_histogram_data */
uint32_t ae_read_full_histogram_data(uintptr_t ae_addr)
{
	/* OEM 0x2b4c8.  The OEM function is void; the value it leaves in v0
	 * (the dump request flag, or the address of the size variable after a
	 * dump) is returned unchanged because the AE trace prints it. */
	struct t20_fsm_ae *ae = (struct t20_fsm_ae *)ae_addr;
	uint32_t *api_buffer = (uint32_t *)(uintptr_t)get_apical_api_buffer();
	uint32_t total = 0;
	uint32_t result;
	uint32_t bin;

	/* statistics memory at 0x10000: 12-bit mantissa, 4-bit exponent */
	for (bin = 0; bin != 256; bin++) {
		uint32_t word = APICAL_READ_32((bin << 2) + 0x10000);
		uint32_t exponent = (word >> 12) & 15;
		uint32_t count = word & 4095;

		if (exponent != 0)
			count = (count | 4096) << (exponent - 1);
		ae->hist[bin] = count;
		total += count;
	}

	result = ae->hist_request;
	ae->hist_total = total;
	if (result != 0) {
		/* histogram_lum() asked for a copy in the API buffer */
		ae->hist_request = 0;
		for (bin = 0; bin != 256; bin++)
			api_buffer[bin] = ae->hist[bin];
		apical_api_buffer_data_size = sizeof(ae->hist);
		result = (uintptr_t)&apical_api_buffer_data_size;
	}
	return result;
}

static u32 t20_ae_metered_mean(int32_t *ae, u32 highlight_tail)
{
	u64 weighted = 0;
	u32 population = 0;
	u32 tail_start;
	u32 i;

	highlight_tail = min_t(u32, highlight_tail, 256);
	tail_start = 256 - highlight_tail;
	for (i = 0; i < 256; i++) {
		u32 count = *(u32 *)((u8 *)ae + 0x30 + i * sizeof(u32));
		u32 weight = 1;

		/* Match the OEM half-step bin centres and IQ-selected highlight tail. */
		if (i >= tail_start) {
			weight = (i + highlight_tail - 254) >> 1;
			if (!weight)
				weight = 1;
		}
		population += count;
		weighted += (u64)count * (2 * i + 1) * weight;
	}
	if (!population)
		return 0;
	return (u32)div64_u64(weighted, (u64)population * 2);
}

static u8 t20_ae_exposure_correction(u8 wdr_mode, u32 exposure_q6)
{
	int correction_index = _GET_HDR_TABLE_INDEX(
		T20_CAL_AE_CORRECTION_START, wdr_mode);
	u32 correction_len = _GET_LEN(correction_index);
	u32 exposure_len = _GET_LEN(T20_CAL_AE_EXPOSURE_CORRECTION);
	const u8 *correction;
	const u32 *exposure;
	u32 i;

	if (_GET_WIDTH(correction_index) != sizeof(*correction) ||
	    _GET_WIDTH(T20_CAL_AE_EXPOSURE_CORRECTION) != sizeof(*exposure) ||
	    !correction_len || correction_len != exposure_len)
		return 0x80;
	correction = (void *)(uintptr_t)_GET_UCHAR_PTR(correction_index);
	exposure = (void *)(uintptr_t)_GET_UINT_PTR(
		T20_CAL_AE_EXPOSURE_CORRECTION);
	if (!correction || !exposure)
		return 0x80;
	if (exposure_q6 <= exposure[0])
		return correction[0];
	for (i = 1; i < exposure_len; i++) {
		u32 low = exposure[i - 1];
		u32 high = exposure[i];
		s32 value = correction[i - 1];

		if (exposure_q6 >= high)
			continue;
		if (high != low) {
			s32 span = high - low;
			s32 position = exposure_q6 - low;
			s32 slope = (s32)correction[i] - value;

			/* Keep a falling IQ curve in signed arithmetic. */
			value += slope * position / span;
		}
		return clamp_t(s32, value, 0, 0xff);
	}
	return correction[exposure_len - 1];
}
/*
 * #267: optional guard against a one-LSB flip of the AE correction curve
 * (t20_ae_curve_hysteresis(), tx_isp_t20_ae_max.h).  Not OEM behaviour:
 * BEYOND VENDOR, default on by user decision 2026-11-11 (docs/BEYOND_VENDOR.md);
 * t20_ae_flip_guard=0 restores the vendor behaviour.
 */
static bool t20_ae_flip_guard = true;
module_param(t20_ae_flip_guard, bool, 0644);
MODULE_PARM_DESC(t20_ae_flip_guard,
	"hold a one-step AE correction-curve change until the exposure moved 1/16 stop (beyond vendor, default on; 0 = vendor)");
static struct t20_ae_curve_hold t20_ae_curve_held;

static u32 t20_ae_corrected_target(u32 target, s32 exposure_log2,
				   u8 wdr_mode, u8 *curve_value)
{
	u32 exposure_q6 = math_exp2(exposure_log2, 16, 6);
	u8 curve = t20_ae_exposure_correction(wdr_mode, exposure_q6);
	s32 target_log2;

	if (t20_ae_flip_guard)
		curve = t20_ae_curve_hysteresis(&t20_ae_curve_held, curve,
						exposure_log2);
	else
		t20_ae_curve_held.valid = 0;
	if (curve_value)
		*curve_value = curve;
	/* Both signed offsets are IQ/system-table values in 1/32-stop units. */
	target_log2 = log2_fixed_to_fixed(target, 0, 16) +
		(((s32)stab.global_ae_compensation - 0x80) << 11) +
		(((s32)curve - 0x80) << 11);
	return max_t(u32, 1, math_exp2(target_log2, 16, 0));
}
/*
 * Compact AE/NR/Iridix controller state.  It must follow the firmware context:
 * apical_init() rebuilds that context (and the ISP register defaults) on every
 * core init, i.e. on every streamer start, while these values used to survive
 * until the module was unloaded.  A restart then resumed the previous stream's
 * exposure, cooldown and "already initialised" flags against a reset context.
 */
static unsigned int ae_irq_trace_count;
static int32_t simple_exposure_log2 = -1;
static uint8_t simple_cooldown;
static unsigned int simple_updates;
static bool simple_nr_initialized;
static bool simple_iridix_initialized;
static unsigned int simple_trace_count;
static unsigned int iq_trace_count;

/*
 * openimp #284 L5: a day/night IQ swap loads a new correction curve; the
 * held value of the old curve must not survive it (the hold would keep the
 * old one-LSB value until the exposure moves 1/16 stop, at night with the
 * exposure at its cap possibly for good).  Called after the swap.
 */
void tx_isp_t20_ae_curve_hold_reset(void)
{
	t20_ae_curve_held.valid = 0;
}
static bool t20_ae_new_session;	/* openimp #2533 */
static struct tx_isp_ae_start t20_ae_start;	/* #2591 */

T20_FW_FN void t20_compact_ae_reset(void)
{
	t20_ae_new_session = true;
	t20_ae_start.armed = 0;
	ae_irq_trace_count = 0;
	simple_exposure_log2 = -1;
	t20_ae_curve_held.valid = 0;
	simple_cooldown = 0;
	simple_updates = 0;
	simple_nr_initialized = false;
	simple_iridix_initialized = false;
	simple_trace_count = 0;
	iq_trace_count = 0;
	t20_ae_last_mean = 0;
	t20_ae_last_target = 0;
	t20_ae_last_raw_target = 0;
	t20_ae_last_curve = 0;
	t20_ae_last_population = 0;
	t20_ae_last_exposure_log2 = 0;
	t20_ae_last_isp_dgain_log2 = 0;
	t20_ccm_awb_updates = 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002b5bc origin=model_output original=AE_fsm_process_interrupt */
int32_t AE_fsm_process_interrupt(int32_t *fsm_ptr, char irq)
{
	struct t20_fsm_ae *ae = (struct t20_fsm_ae *)fsm_ptr;
	int trace_ae = t20_trace_events && ae_irq_trace_count++ < 12;
	uint32_t result;

	if ((irq & 0xff) != 3)
		return 3;

	if (trace_ae)
		printk(KERN_INFO "T20AE irq before ae=%p isp=%p total=%u state=%d status=%08x pending=%08x\n",
		       ae, ae->hdr.isp, ae->hist_total, ae->hdr.state,
		       ae->hdr.pending_irq, ae->word_0c);
	result = ae_read_full_histogram_data((uintptr_t)ae);
	if (trace_ae)
		printk(KERN_INFO "T20AE histogram result=%08x total=%u first=%u last=%u\n",
		       result, ae->hist_total, ae->hist[0], ae->hist[255]);
	if (t20_simple_ae) {
		struct t20_isp_ctx *isp = ae->hdr.isp;
		uint32_t total = ae->hist_total;
		uint32_t integration = 0;
		uint32_t again_code = 0;
		int32_t again_log2 = 0;
		int32_t isp_dgain_log2 = 0;
		uint32_t mean = 0;
		uint32_t target = 0;
		uint32_t raw_target = 0;
		uint32_t highlight_tail = 0;
		uint32_t pi_coefficient = 0;
		uint32_t gain_accuracy = 0;
		int32_t correction;
		u8 curve_value = 0x80;
		int32_t error = 0;
		int target_table;
		bool tuning_feedback = false;

		/*
		 * The controller owns policy, not tuning.  Select the active linear/WDR
		 * AE-balanced bank and consume its PI coefficient, target, highlight-tail
		 * weighting, and gain accuracy.  If the IQ payload is absent or malformed,
		 * leave the seeded sensor exposure unchanged.
		 */
		target_table = _GET_HDR_TABLE_INDEX(T20_CAL_AE_BALANCED_START,
			isp->general.wdr_mode);
		if (_GET_WIDTH(target_table) == sizeof(u32) &&
		    _GET_ROWS(target_table) * _GET_COLS(target_table) >= 7) {
			const u32 *balanced = (void *)(uintptr_t)
				_GET_UINT_PTR(target_table);

			if (balanced) {
				pi_coefficient = balanced[0];
				raw_target = clamp_t(u32, balanced[1], 1, 255);
				highlight_tail = balanced[2];
				gain_accuracy = balanced[6];
				mean = t20_ae_metered_mean(fsm_ptr, highlight_tail);
			}
		}

		/* Seed from the active sensor attribute before applying feedback. */
		result = tx_isp_t20_simple_ae_apply(&simple_exposure_log2,
			&integration, &again_log2, &again_code, &isp_dgain_log2,
			exposure_partitions_balanced,
			ARRAY_SIZE(exposure_partition_int_priority) / 2);
		if (result == 0 && raw_target && pi_coefficient && gain_accuracy)
			target = t20_ae_corrected_target(raw_target,
				simple_exposure_log2, isp->general.wdr_mode, &curve_value);
		/*
		 * #252: the error is log2(target) - log2(mean) in Q16 like the
		 * OEM ae_calculate_target() (ae_balanced_func.c.o 0x37c-0x820),
		 * integrated with K = AE_PI_COEFF like ae_calculate_exposure()
		 * (0x928-0x9e8, (err + acc) / K per frame); the step per
		 * update, the 1-stop clamp and the deadband are in
		 * t20_ae_log2_correction() (tx_isp_t20_ae_max.h).  A black
		 * frame (mean 0) meters as 1.
		 */
		if (result == 0 && target)
			error = (int32_t)log2_fixed_to_fixed(target, 0, 16) -
				(int32_t)log2_fixed_to_fixed(max_t(u32, mean, 1),
					0, 16);
		if (result == 0 && target && simple_cooldown == 0) {
			correction = t20_ae_log2_correction(error,
				pi_coefficient);
			simple_exposure_log2 += correction;
			result = tx_isp_t20_simple_ae_apply(
				&simple_exposure_log2, &integration,
				&again_log2, &again_code, &isp_dgain_log2,
				exposure_partitions_balanced,
				ARRAY_SIZE(exposure_partition_int_priority) / 2);
			tuning_feedback = result == 0;
			simple_cooldown = 2;
			simple_updates++;
		} else if (simple_cooldown) {
			simple_cooldown--;
		}

		if (result == 0) {
			/* re-read like the OEM: the calls above may change it */
			struct t20_isp_ctx *ctx = ae->hdr.isp;
			struct tx_isp_t20_nr_state *nr =
				t20_fsm_sibling(ae, ae, noise_reduction);
			struct t20_fsm_sharpening *sharpening = &ctx->sharpening;

			/* openimp #285: like the OEM cmos_update_exposure_
			 * history(), a manual time (stab.global_manual_integration_time) / analog gain
			 * (stab.global_manual_sensor_analog_gain) keeps the value the user set in stab.global_integration_time /
			 * stab.global_sensor_analog_gain. */
			if (!stab.global_manual_integration_time)
				stab.global_integration_time = (uint16_t)integration;
			if (!stab.global_manual_sensor_analog_gain)
				stab.global_sensor_analog_gain = (uint8_t)clamp_t(int32_t,
					again_log2 >> 11, 0, 255);
			ctx->sensor.black_again_reg = again_code;
			ctx->sensor.black_again_log2 = again_log2 >> 12;
			isp->cmos.exposure_log2 = simple_exposure_log2;

			/*
			 * Publish the compact AE result through the same owner ABI used
			 * by the OEM tuning FSM.  The NR update consumes only active IQ
			 * tables; it has no sensor-name or device-specific branches.
			 */
			isp->cmos.sensor_again_log2 = again_log2;
			isp->cmos.sensor_dgain_log2 = 0;
			/*
			 * #246: publish and apply the ISP digital gain like the
			 * OEM cmos_digital_gain_update() + cmos_update_exposure_
			 * history(): the owner view feeds the NR/sharpen/LSC/
			 * saturation gain modulation, stab.global_isp_digital_gain is what isp-m0 and
			 * GetTotalGain report (OEM only when not manual, stab.global_manual_isp_digital_gain),
			 * and the cmos frame-start interrupt writes register 0x1a0
			 * (4.8) from the frame_update.isp_dgain slot of the sensor callback
			 * tuple (OEM cmos_func.c.o 0xcb8-0xd14; the interrupt-7
			 * copy into that tuple is skipped in compact mode).
			 */
			isp->cmos.isp_dgain_log2 = isp_dgain_log2;
			ctx->cmos.frame_update.isp_dgain = isp_dgain_log2;
			if (!stab.global_manual_isp_digital_gain)
				stab.global_isp_digital_gain = (uint8_t)clamp_t(int32_t,
					isp_dgain_log2 >> 11, 0, 255);
			if (isp->general.wdr_mode == 0 && !isp->cmos.exposure_ratio)
				isp->cmos.exposure_ratio = T20_EXPOSURE_RATIO_Q6_ONE;
			if (t20_simple_nr) {
				int nr_result = 0;

				nr->isp = (void *)isp;
				if (!simple_nr_initialized) {
					nr_result = noise_reduction_initialize(nr);
					if (!nr_result)
						simple_nr_initialized = true;
				}
				if (simple_nr_initialized)
					nr_result = noise_reduction_update(nr);
				if (nr_result && t20_trace_events)
					printk(KERN_WARNING
					       "T20NR update failed rc=%d\n",
					       nr_result);
			}
			/*
			 * The OEM firmware runs sharpening_update() from the
			 * sharpening FSM on every frame-end event 11, which is what
			 * applies the strength stored by SHARPENING_STRENGTH_ID
			 * (V4L2_CID_SHARPNESS) together with the gain modulation.
			 * With the firmware thread parked (default simple AWB) that
			 * event is never consumed, so the sharpness control had no
			 * effect; run the same update from here instead.
			 */
			if (t20_simple_sharpen || tx_isp_t20_fw_parked())
				sharpening_update((int32_t *)sharpening);

			/*
			 * The quarantined event worker no longer fans AE gain changes out to
			 * the tuning FSMs.  Run bounded lens-shading modulation directly and
			 * update the Iridix target from the fresh AE histogram.  The OEM
			 * frame-start IRQ owns its temporal average and hardware commit.
			 */
			{
				struct t20_fsm_color_matrix *color = &ctx->color_matrix;
				struct t20_fsm_iridix *iridix = &ctx->iridix;
				int iridix_result;

				if (tx_isp_t20_fw_parked() && !t20_ccm_awb_updates) {
					/* OEM: color_matrix_update() per event 11;
					 * includes mesh_shading_modulate_strength() */
					color_matrix_update((int32_t *)color);
					t20_ccm_frame_updates++;
				} else if (tuning_feedback) {
					mesh_shading_modulate_strength((int32_t *)color);
				}
				t20_ccm_awb_updates = 0;
				if (!simple_iridix_initialized) {
					iridix_initialize((int32_t *)iridix);
					simple_iridix_initialized = true;
				}
				/* Fresh AE histograms own the target; frame-start owns its EMA. */
				iridix_result = iridix_update((int32_t *)iridix);
				if (t20_trace_events && tuning_feedback &&
				    iq_trace_count++ < 16)
					printk(KERN_INFO
					       "T20IQ gain=%u exposure=%d lsc=%u iridix=%u target=%u state=%d event=%d\n",
					       (isp->cmos.sensor_again_log2 +
						isp->cmos.sensor_dgain_log2 +
						isp->cmos.isp_dgain_log2) >> 8,
					       isp->cmos.exposure_log2,
					       APICAL_READ_32(0x39c) & 0xffff,
					       APICAL_READ_32(0x3c4) & 0xff,
					       iridix->strength_q8 >> 8,
					       iridix->hdr.state, iridix_result);
			}
		}
		if (t20_trace_events && simple_trace_count++ < 32)
			printk(KERN_INFO
			       "T20AE simple mean=%u target=%u raw=%u curve=%u contrast=%u tail=%u total=%u exposure=%d int=%u again=%d code=0x%x cooldown=%u rc=%d\n",
			       mean, target, raw_target, curve_value, stab.global_ae_compensation,
			       highlight_tail, total, simple_exposure_log2, integration,
			       again_log2, again_code, simple_cooldown, result);
		t20_ae_last_mean = mean;
		t20_ae_last_target = target;
		t20_ae_last_raw_target = raw_target;
		t20_ae_last_curve = curve_value;
		t20_ae_last_population = total;
		t20_ae_last_exposure_log2 = simple_exposure_log2;
		t20_ae_last_isp_dgain_log2 = isp_dgain_log2;
		if (!t20_awb_feedback_ready) {
			/* #252: "AE stable" = inside the log2 deadband (was
			 * +-1 linear, i.e. +-10 % at comp 40, +-1.25 % at night) */
			if (target && mean && t20_ae_log2_stable(error)) {
				if (t20_awb_stable_ae_frames < 4)
					t20_awb_stable_ae_frames++;
				if (t20_awb_stable_ae_frames >= 4)
					t20_awb_feedback_ready = true;
			} else {
				t20_awb_stable_ae_frames = 0;
			}
		}
		return AE_request_interrupt(fsm_ptr, 1 << 3);
	}

	result = apical_isp_raise_event(ae->hdr.isp, 1);
	if (trace_ae)
		printk(KERN_INFO "T20AE irq raised result=%08x\n", result);
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002b610 origin=model_output original=ae_calculate_exposure_ratio */
uint32_t ae_calculate_exposure_ratio(int32_t *ae_words)
{
	struct t20_fsm_ae *ae = (struct t20_fsm_ae *)ae_words;
	struct t20_isp_ctx *isp = ae->hdr.isp;
	const struct t20_exposure_tuning *tuning;
	uint32_t manual;
	uint32_t ratio_out;
	uint32_t ratio;
	uint32_t hist_total;
	uint32_t scale;
	uint32_t *pixels;
	uint32_t bin;
	uint32_t filter;
	uint32_t damping;
	uint32_t filtered;

	tuning = (const struct t20_exposure_tuning *)_GET_UINT_PTR(
		_GET_HDR_TABLE_INDEX(0x92, isp->general.wdr_mode));

	manual = (uint8_t)stab.global_manual_exposure_ratio;
	ratio_out = (uint8_t)stab.global_max_exposure_ratio << 6;

	if (manual == 0) {
		/* the brightest hist_ratio_scale / 256 of all pixels: walk
		 * down from the top bin until they are covered */
		hist_total = ae->hist_total;
		scale = tuning->hist_ratio_scale;
		bin = 0xff;

		{
			uint64_t prod = (uint64_t)scale * (uint64_t)hist_total;
			uint32_t hi = (uint32_t)(prod >> 32);
			uint32_t lo = (uint32_t)prod;
			uint32_t threshold = (hi << 24) | (lo >> 8);

			/* the pixel count lives in a pointer-typed
			 * variable (and is compared as one) as in the
			 * recovered code: the compiler allocates its
			 * registers by that type */
			pixels = (void *)(uintptr_t)ae->hist[0xff];
			while ((uint32_t *)(uintptr_t)threshold >= pixels) {
				/* #1964: stop below bin 0 (empty histogram, scale >= 256);
				 * bin = -1 gives ratio 0 like any lower stock index */
				if (bin-- == 0)
					break;
				pixels = (void *)((uintptr_t)pixels + ae->hist[bin]);
			}
		}

		ratio = 0x7f80 / ((bin << 1) + 1);

		/* WDR modes 1 and 2 only: unsigned compare like the vendor
		 * (0x2af10, openimp #595); linear mode keeps the plain ratio */
		if ((uint32_t)(isp->general.wdr_mode - 1) < 2)
			ratio = (ratio * ratio) >> 6;
	} else {
		ratio = (uint8_t)stab.global_exposure_ratio << 3;
	}

	if (ratio < 0x40)
		ratio = 0x40;

	if (ratio_out >= ratio)
		ratio_out = ratio;

	/* first-order low pass, field_2c holds damping * ratio */
	damping = tuning->ratio_damping;
	if (damping != 0) {
		filter = ae->field_2c;
		filtered = (filter - filter / damping) + ratio_out;
		ae->field_2c = filtered;
		ratio_out = filtered / damping;
	}

	if (manual == 0)
		stab.global_exposure_ratio = (uint8_t)(ratio_out >> 3);

	return ratio_out;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002b75c origin=fragment_seed original=ae_calculate_target */
uint16_t* ae_calculate_target(uintptr_t ae_addr)
{
	/*
	 * OEM 0x2adfc, rewritten from the vendor code (the fragment recovery
	 * dropped the histogram products and the correction-table search):
	 *
	 *   AE fsm: hist[i], population = hist_total
	 *   tbl146 = _GET_UINT_PTR(_GET_HDR_TABLE_INDEX(146, mode)),
	 *   knee = tbl146[2], level = tbl146[1]
	 *   linear (mode != 1,2):
	 *     mean = sum hist[i]*(2i+1)*w(i) / (2*population)
	 *   mode 1/2:
	 *     mean = sqrt32(sum hist[i]*(2i+1)^2*w(i) / population) >> 1
	 *   w(i) = 1 below bin 256-knee, (i + knee - 254) >> 1 from there
	 *   target = log2(level) - log2(mean) + (stab.global_ae_compensation-128)*2048
	 *            + (corr(exp2(ae->exposure_log2)) - 128)*2048
	 *   corr = u8 table _GET_HDR_TABLE_INDEX(41, mode) interpolated over
	 *   the u32 nodes of table 206.
	 *   Stored in ae->target_log2; nothing is written for an empty histogram.
	 */
	struct t20_fsm_ae *ae = (struct t20_fsm_ae *)ae_addr;
	struct t20_isp_ctx *isp = ae->hdr.isp;
	uint32_t mode = isp->general.wdr_mode;
	uint32_t *tbl = (uint32_t *)_GET_UINT_PTR(_GET_HDR_TABLE_INDEX(146, mode));
	uint32_t pop = ae->hist_total;
	uint32_t comp = stab.global_ae_compensation;
	uint32_t knee, start, i, mean, exp_lin, n, corr;
	uint32_t *nodes;
	uint8_t *ctab;
	uint64_t sum = 0;
	int32_t target;

	if (pop == 0)
		return 0;

	knee = tbl[2];
	start = 256 - knee;
	if (mode - 1 < 2) {
		for (i = 0; i < start && i < 256; i++) {
			uint64_t w = 2 * (uint64_t)i + 1;
			sum += w * w * ae->hist[i];
		}
		for (i = start; i < 256; i++) {
			uint64_t w = 2 * (uint64_t)i + 1;
			sum += w * w * ae->hist[i] *
			       (uint32_t)((knee - 254 + i) >> 1);
		}
		mean = ((uint32_t)sqrt32((int32_t)div64_u64(sum, pop)) >> 1) & 0xffff;
	} else {
		for (i = 0; i < start && i < 256; i++)
			sum += (2 * (uint64_t)i + 1) * ae->hist[i];
		for (i = start; i < 256; i++)
			sum += (2 * (uint64_t)i + 1) * ae->hist[i] *
			       (uint32_t)((knee - 254 + i) >> 1);
		mean = (uint32_t)div64_u64(sum, (uint32_t)(pop << 1));
	}

	target = (int32_t)(log2_fixed_to_fixed(tbl[1], 0, 16) -
			   log2_fixed_to_fixed(mean, 0, 16)) +
		 (int32_t)((comp - 128) << 11);

	exp_lin = math_exp2(ae->exposure_log2, 16, 6);
	ctab = (uint8_t *)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(41, mode));
	nodes = (uint32_t *)_GET_UINT_PTR(206);
	if (!(nodes[0] < exp_lin)) {
		corr = ctab[0];
	} else {
		n = _GET_LEN(206);
		if (!(exp_lin < nodes[n - 1])) {
			corr = ctab[n - 1];
		} else {
			corr = 0;
			for (i = 1; i < (uint32_t)_GET_LEN(206); i++) {
				uint32_t x0, x1;
				if (!(exp_lin < nodes[i]))
					continue;
				x0 = nodes[i - 1];
				x1 = nodes[i];
				corr = ctab[i - 1];
				if (x1 != x0)
					corr = (uint8_t)((int32_t)((ctab[i] - corr) * (exp_lin - x0)) /
							 (int32_t)(x1 - x0) + corr);
				break;
			}
		}
	}

	target += (int32_t)((corr - 128) << 11);
	ae->target_log2 = target;
	return 0;
}
/*
 * openimp #2533 (beyond vendor): a new session goes on from the exposure of the last one.  Stock: apical_init clears the
 * AE FSM (AE_fsm_clear) in every core init, so the integrator starts at exposure 1 and the picture stays black for half a
 * second in a dim scene.  Here the first ae_calculate_exposure of a session presets the integrator (as the stock
 * set_integrator_ae does) with the last exposure of the same sensor mode, and waits until the sensor delivers it.
 * ae_session_keep=0: stock start.
 */
#define T20_AE_HOLD	4U	/* session start: frames until the kept exposure shows in the histogram */
#define T20_AES_WAIT	3U	/* the same after a step (.107: the third frame) */
#define T20_AES_FIRST	2U	/* openimp #2591: wait counter of the run that judges a short start */
static unsigned int t20_ae_session_keep = 1;
module_param_named(ae_session_keep, t20_ae_session_keep, uint, 0644);
MODULE_PARM_DESC(ae_session_keep, "1: a new session goes on from the last exposure (openimp #2533; default), 0: stock start");
static struct {
	int32_t exposure_log2;
	uint32_t key[3];	/* active size, lines per second, maximum analog gain */
	struct t20_exposure_set set;	/* its time and gains, taken at the stream-off */
	uint32_t look[14];	/* t20_ae_look_reg[] at the stream-off */
	int32_t wb_log2[4];	/* the frame start writes the gains from here (t20_simple_awb=0) */
	uint16_t iridix_q8;
	bool wb;		/* or from the gains of the compact AWB: look[1..4], with its red / blue result */
	bool wb_manual;		/* these are the manual gains: red / blue are not what they hold */
	uint32_t red_q8, blue_q8, red_sum, blue_sum;
} t20_ae_last;
/* openimp #2606: written from the first frame start on, so the first picture had their init values */
static const uint16_t t20_ae_look_reg[14] = {
	0x3c4,						/* iridix strength */
	0x300, 0x304, 0x308, 0x30c,			/* white balance */
	0x480, 0x484, 0x488, 0x48c, 0x490, 0x494, 0x498, 0x49c, 0x4a0,	/* colour matrix */
};
static int32_t t20_ae_first;	/* the session starts with this exposure */

static void t20_ae_session_key(const struct t20_isp_ctx *isp, uint32_t *key)
{
	const struct t20_sensor_param *p = &isp->sensor.ctrl.param;

	key[0] = (uint32_t)p->active.width << 16 | p->active.height;
	key[1] = p->lines_per_second;
	key[2] = (uint32_t)p->again_log2_max;
}

/* the integrator as the stock set_integrator_ae: the exposure of this frame */
static void t20_ae_preset(struct t20_fsm_ae *ae, int32_t pi_coeff, int32_t exposure_log2)
{
	int64_t acc = (int64_t)exposure_log2 * pi_coeff;

	ae->integrator_a = (int32_t)acc;
	ae->integrator_b = (int32_t)(acc >> 32);
}

/*
 * openimp #2606 (beyond vendor): the first picture has the local tone mapping, white balance and colour matrix of the last
 * session (stock: strength 0x46, gains 1.0 and the default matrix: 1.4 x too bright, green).
 */
static void t20_ae_look(struct t20_isp_ctx *isp, bool save)
{
	struct t20_fsm_iridix *iridix = &isp->iridix;
	uint32_t i;

	if (save) {
		t20_ae_last.wb = t20_simple_awb_initialized;
		t20_ae_last.wb_manual = t20_simple_awb_manual_applied;
		t20_ae_last.red_q8 = t20_simple_awb_red_q8;
		t20_ae_last.blue_q8 = t20_simple_awb_blue_q8;
		t20_ae_last.red_sum = t20_simple_awb_red_target_sum;
		t20_ae_last.blue_sum = t20_simple_awb_blue_target_sum;
		t20_ae_last.iridix_q8 = iridix->strength_q8;
		memcpy(t20_ae_last.wb_log2, isp->awb.wb_log2, sizeof(t20_ae_last.wb_log2));
	} else {
		if (t20_ae_last.wb) {	/* the statistics are taken behind these gains */
			/* after manual gains the first AWB run applies red / blue and skips its statistics, as inside a session */
			t20_simple_awb_manual_applied = t20_ae_last.wb_manual;
			t20_simple_awb_red_q8 = t20_ae_last.red_q8;
			t20_simple_awb_blue_q8 = t20_ae_last.blue_q8;
			if (t20_ae_start.quick) {	/* after a longer pause the first statistics fill the filter */
				t20_simple_awb_red_target_sum = t20_ae_last.red_sum;
				t20_simple_awb_blue_target_sum = t20_ae_last.blue_sum;
			}
			t20_simple_awb_gain_00 = t20_ae_last.look[1] & 0xfff;
			t20_simple_awb_gain_01 = t20_ae_last.look[2] & 0xfff;
			t20_simple_awb_gain_10 = t20_ae_last.look[3] & 0xfff;
			t20_simple_awb_gain_11 = t20_ae_last.look[4] & 0xfff;
			t20_simple_awb_initialized = true;
		}
		memcpy(isp->awb.wb_log2, t20_ae_last.wb_log2, sizeof(t20_ae_last.wb_log2));
		iridix->strength_q8 = t20_ae_last.iridix_q8;
		iridix->strength_acc = t20_ae_last.iridix_q8 * *(uint8_t *)_GET_UCHAR_PTR(0x107);
	}
	for (i = 0; i < ARRAY_SIZE(t20_ae_look_reg); i++) {
		if (save)
			t20_ae_last.look[i] = APICAL_READ_32(t20_ae_look_reg[i]);
		else
			APICAL_WRITE_32(t20_ae_look_reg[i], t20_ae_last.look[i]);
	}
}

/* log2 (Q16) of the exposure lines x gain */
static int32_t t20_ae_log2(uint32_t ev)
{
	return log2_fixed_to_fixed(ev, 0, 16);
}

/*
 * openimp #2591 (beyond vendor): the core starts / stops to stream, the sensor follows.  The first pictures of a session had
 * the exposure of the sensor's mode table, then the empty exposure ring.  The kept exposure goes into the ring and to the
 * sensor registers here; true: the caller sends them.  After a night exposure and a long pause: the longest integration
 * time at gain 1, the first statistics decide (../common/tx_isp_ae_start.h).
 */
bool t20_ae_session_stream(int on)
{
	struct t20_isp_ctx *isp = ((struct t20_fw_outer *)(void *)__fw)->isp;
	struct t20_sensor_control *c = &isp->sensor.ctrl;
	struct t20_exposure_set set = t20_ae_last.set;
	uint16_t lines = 0xffff;
	uint32_t key[3], i;
	int32_t diff;

	if (!on) {
		tx_isp_ae_start_off(&t20_ae_start, jiffies);
		t20_ae_last.set = isp->cmos.next;
		t20_ae_look(isp, true);
		return false;
	}
	tx_isp_ae_start_on(&t20_ae_start, jiffies, HZ);
	t20_ae_session_key(isp, key);
	diff = set.exposure_log2 - t20_ae_last.exposure_log2;
	if (!t20_ae_new_session || !t20_ae_session_keep || t20_ae_last.exposure_log2 <= 0 || !set.integration_time ||
	    memcmp(key, t20_ae_last.key, sizeof(key)))
		return false;
	t20_ae_first = t20_ae_last.exposure_log2;
	tx_isp_ae_start_arm(&t20_ae_start, T20_AE_HOLD);
	c->alloc_integration_time(&lines, &c->param.sensor_ctx);	/* the longest one */
	if (tx_isp_ae_start_probe(&t20_ae_start, lines, 1, math_exp2(t20_ae_first, 16, 0))) {
		memset(&set, 0, sizeof(set));
		set.again_log2 = c->alloc_analog_gain(0, &c->param.sensor_ctx);
		set.again_reg = c->param.sensor_ctx.again;
		set.dgain_reg = c->param.sensor_ctx.dgain;
		set.integration_time = lines;
		set.exposure_ratio = 0x40;
		set.exposure_log2 = t20_ae_first = t20_ae_log2(lines);
	} else if (diff < -(1 << 15) || diff > 1 << 15) {
		return false;	/* a manual time or gain: the AE splits the exposure again */
	} else {
		t20_ae_look(isp, false);
	}
	/*
	 * openimp #2606: a cmos event before the first AE run splits the exposure again: this one, not exposure 2.0 of
	 * cmos_fsm_clear, and with these lines, not the 4 lines of its split (a black picture in one of four starts)
	 */
	isp->cmos.exposure_log2 = t20_ae_first;
	isp->cmos.integration_time = set.integration_time;
	isp->cmos.next = set;
	for (i = 0; i < ARRAY_SIZE(isp->cmos.history); i++)
		isp->cmos.history[i] = set;
	c->set_integration_time(&c->sbus, set.integration_time, &c->param);
	c->set_analog_gain(&c->sbus, set.again_reg, &c->param.sensor_ctx);
	c->set_digital_gain(&c->sbus, set.dgain_reg, &c->param.sensor_ctx);
	return true;
}

/*
 * The first exposures of a session; returns the AE step of this frame.  step = log2(target / mean), Q16.  openimp #2591: the
 * stock integrator takes step / pi_coeff per frame and the step of a clipped picture is about 1 stop: a night exposure in a
 * lit room stayed white for more than 20 frames.  Here the exposure moves by the whole step (../common/tx_isp_ae_start.h).
 */
static int32_t t20_ae_session_start(struct t20_fsm_ae *ae, int32_t pi_coeff, int32_t step, int32_t max_it_log2)
{
	uint32_t key[3], i, top = 0, num, den, ev;
	int32_t e, lim = 3 << 16;
	bool clip;

	if (t20_ae_new_session) {
		t20_ae_new_session = false;
		t20_ae_session_key(ae->hdr.isp, key);
		if ((ae->integrator_a | ae->integrator_b) || memcmp(key, t20_ae_last.key, sizeof(key)))
			t20_ae_start.armed = 0;		/* a preset (API) wins */
		if (t20_ae_start.armed)
			t20_ae_preset(ae, pi_coeff, t20_ae_first);
	}
	if (!t20_ae_start.armed)
		return step;
	for (i = 256 - TX_ISP_AE_APICAL_TOP_BINS; i < 256; i++)
		top += ae->hist[i];
	clip = top > ae->hist_total / 2;
	if (t20_ae_start.probe) {
		if (t20_ae_start.wait > T20_AES_FIRST) {
			t20_ae_start.wait--;
			return 0;
		}
		/* the step of a black picture is about 5.8 stops (.31): the room is still dark, take the kept exposure */
		e = step < -(7 << 16) ? -(7 << 16) : step > 5 << 16 ? 7 << 16 : step;
		ev = tx_isp_ae_start_judge(&t20_ae_start, math_exp2((7 << 16) - e + (clip ? 1 << 16 : 0), 16, 0), 128, ~0U, T20_AES_WAIT);
		t20_ae_preset(ae, pi_coeff, t20_ae_log2(ev));
		return 0;
	}
	e = step < -(7 << 16) ? -(7 << 16) : step > lim ? lim : step;
	switch (tx_isp_ae_start_step(&t20_ae_start, math_exp2((7 << 16) - e + (clip ? 1 << 16 : 0), 16, 0), 128, ~0U,
				     t20_ae_last.exposure_log2 >= max_it_log2, T20_AES_WAIT, &num, &den)) {
	case TX_ISP_AES_SCALE:
		e += t20_ae_last.exposure_log2 - (clip ? 1 << 16 : 0);	/* clip: TX_ISP_AES_CLIP = 2 */
		t20_ae_preset(ae, pi_coeff, e > 1 ? e : 1);
		return 0;
	case TX_ISP_AES_HOLD:
		return 0;
	}
	return step;
}
static int t20_ae_speed;
module_param_named(ae_speed, t20_ae_speed, int, 0644);
MODULE_PARM_DESC(ae_speed, "oimp_ae_plus: AE fall speed: 0 = vendor (default), 1 = clipped pictures fall faster, 2 = fast, 3 = custom (ae_speed_dn / ae_speed_boost), other values (also 4) = 0; beyond vendor");
static unsigned int t20_ae_speed_custom[2];
module_param_named(ae_speed_dn, t20_ae_speed_custom[0], uint, 0644);
MODULE_PARM_DESC(ae_speed_dn, "oimp_ae_plus set 3: fall step gain Q8 (256 = vendor, 256..2048, 0 = 256)");
module_param_named(ae_speed_boost, t20_ae_speed_custom[1], uint, 0644);
MODULE_PARM_DESC(ae_speed_boost, "oimp_ae_plus set 3: extra fall gain Q8 at a fully clipped picture (x top-bin share^2, <= 4096, 0 = 512)");
static struct tx_isp_ae_apical t20_ae_apical;
module_param_named(ae_speed_runs, t20_ae_apical.runs, uint, 0444);
module_param_named(ae_speed_boosted, t20_ae_apical.boosted, uint, 0444);
module_param_named(ae_speed_clamped, t20_ae_apical.clamped, uint, 0444);
module_param_named(ae_speed_k, t20_ae_apical.k, int, 0444);

/* WHOLE_DRIVER_CANDIDATE fn_000000000002bc0c origin=model_output original=ae_calculate_exposure */
int32_t ae_calculate_exposure(int32_t *ae_fsm)
{
	struct t20_fsm_ae *ae = (struct t20_fsm_ae *)ae_fsm;
	struct t20_isp_ctx *isp = ae->hdr.isp;
	int32_t manual_exposure = stab.global_manual_exposure;
	int32_t exposure_log2;

	if (manual_exposure == 0) {
		int32_t hdr_byte = isp->general.wdr_mode;
		int32_t hdr_idx = _GET_HDR_TABLE_INDEX(0x92, hdr_byte);
		int32_t tuning_addr = _GET_UINT_PTR(hdr_idx);
		int32_t pi_coeff = *(int32_t *)(uintptr_t)tuning_addr;
		int32_t again_log2 = isp->sensor.ctrl.param.again_log2_max;
		int32_t dgain_log2 = isp->sensor.ctrl.param.dgain_log2_max;
		int32_t isp_dgain_log2 = isp->cmos.isp_dgain_hw_max_log2;
		int32_t max_inttime_word = APICAL_READ_32(0x40114); /* OEM: ext max_integration_time word (vendor 0x2b348) */
		int32_t max_inttime_log2 = log2_fixed_to_fixed((uint32_t)max_inttime_word >> 0x10, 0, 0x10);
		int32_t corr_lo;
		int32_t corr_hi;
		int32_t lut_sign;
		/* openimp #1188 oimp_ae_plus: fall-only step boost, ae_speed 0 = vendor step */
		int32_t ae_step = tx_isp_ae_apical_step(t20_ae_speed, t20_ae_speed_custom[0], t20_ae_speed_custom[1],
			ae->target_log2, ae->hist, ae->hist_total, pi_coeff, &t20_ae_apical);

		ae_step = t20_ae_session_start(ae, pi_coeff, ae_step, max_inttime_log2);	/* openimp #2533 */
		corr_lo = ae->integrator_a;
		corr_hi = ae->integrator_b;
		lut_sign = pi_coeff >> 31;

		if ((corr_lo | corr_hi) == 0) {
			int32_t gain_sum = max_inttime_log2 + again_log2 + dgain_log2 + isp_dgain_log2;
			uint64_t prod = (uint64_t)(uint32_t)pi_coeff * (uint64_t)(uint32_t)gain_sum;
			int32_t prod_lo = (int32_t)prod;
			int32_t prod_hi = (int32_t)(prod >> 32);
			int32_t target_log2 = ae_step;
			int32_t hi_adj = lut_sign * gain_sum + prod_hi;
			int32_t sum_lo = target_log2 + (int32_t)ae->exposure_correction_lo;
			int32_t sum_hi = ((uint32_t)sum_lo < (uint32_t)target_log2 ? 1 : 0) + (target_log2 >> 31) + (int32_t)ae->exposure_correction_hi;

			if (hi_adj < sum_hi) {
				ae->exposure_correction_lo = (uint32_t)prod_lo;
				ae->exposure_correction_hi = (uint32_t)hi_adj;
			} else if (sum_hi != hi_adj) {
				ae->exposure_correction_lo = (uint32_t)sum_lo;
				ae->exposure_correction_hi = (uint32_t)sum_hi;
			} else if ((uint32_t)prod_lo < (uint32_t)sum_lo) {
				ae->exposure_correction_lo = (uint32_t)prod_lo;
				ae->exposure_correction_hi = (uint32_t)hi_adj;
			} else {
				ae->exposure_correction_lo = (uint32_t)sum_lo;
				ae->exposure_correction_hi = (uint32_t)sum_hi;
			}
		} else {
			ae->exposure_correction_hi = (uint32_t)corr_hi;
			ae->exposure_correction_lo = (uint32_t)corr_lo;
			ae->integrator_a = 0;
			ae->integrator_b = 0;
		}

		if (ae_fsm[7] < 0) {
			ae->exposure_correction_lo = 0;
			ae->exposure_correction_hi = 0;
		}

		/* OEM 0x2b434..0x2b460: div64_s64(a1:a0, a3:a2) with the 64-bit
		 * sum target + accumulator in a0/a1 and the sign-extended
		 * tbl146[0] (s2/s5) as divisor.  The recovery divided the low
		 * word by the high word (0 -> division by zero, exposure 0:
		 * OEM AE stuck at minimum exposure). */
		int32_t target_log2_2 = ae_step;
		int32_t total_lo = target_log2_2 + ae_fsm[6];
		int32_t total_hi = ((uint32_t)total_lo < (uint32_t)target_log2_2 ? 1 : 0) + (target_log2_2 >> 31) + ae_fsm[7];
		int64_t numerator = (int64_t)(((uint64_t)(uint32_t)total_hi << 32) | (uint32_t)total_lo);
		int64_t denominator = (int64_t)pi_coeff;
		int32_t quotient = (int32_t)div64_s64(numerator, denominator);

		if (quotient < 0)
			quotient = 0;

		exposure_log2 = quotient;
		t20_ae_last.exposure_log2 = exposure_log2;
		t20_ae_session_key(isp, t20_ae_last.key);
		stab.global_manual_exposure_time = math_exp2(quotient, 0x10, 6);
	} else {
		int32_t manual_log2 = log2_fixed_to_fixed(stab.global_manual_exposure_time, 6, 0x10);
		if (manual_log2 < 0)
			manual_log2 = 0;
		exposure_log2 = manual_log2;
	}

	ae->exposure_log2 = (uint32_t)exposure_log2;
	t20_gamma_plus_hook(exposure_log2, isp->general.wdr_mode);	/* #1337 oimp_gamma_plus (default: no write) */
	uint32_t exposure_ratio = ae_calculate_exposure_ratio(ae_fsm);
	ae->exposure_ratio = exposure_ratio;
	return cmos_set_exposure_target(&isp->cmos, exposure_log2, (int32_t)exposure_ratio);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002be50 origin=fragment_seed original=ae_exposure_correction */
int32_t ae_exposure_correction(uintptr_t fsm_addr, uint32_t scale)
{
	struct t20_fsm_ae *ae = (struct t20_fsm_ae *)fsm_addr;
	struct t20_isp_ctx *ctx = ae->hdr.isp;
	uint32_t weight = scale;
	uintptr_t table;
	uintptr_t carry;
	uint32_t lo, hi;

	/* fsm_addr/scale are reused as scratch (OEM register reuse). */
	table = _GET_UINT_PTR(_GET_HDR_TABLE_INDEX(146, ctx->general.wdr_mode));
	scale = *(uint32_t *)table;
	lo = ae->exposure_correction_lo;
	fsm_addr = weight * scale;
	hi = ae->exposure_correction_hi;
	scale = fsm_addr + lo;
	carry = scale < lo;
	carry = carry + hi;
	ae->exposure_correction_lo = scale;
	ae->exposure_correction_hi = carry;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002f4f8 origin=model_output original=au_read_histogram */
int32_t au_read_histogram(int32_t *fsm)
{
	/* Vendor 0x2ed28: cumulative histogram of the 256 AE bins at isp+0x338
	 * scaled by 10000000 / isp[0x738]: fsm[26] = bin 0, fsm[27 + n] =
	 * fsm[26 + n] + bin n+1 for 255 bins (byte counter 0..1020, step 4). */
	uint32_t *isp = (uint32_t *)(uintptr_t)fsm[0];
	uint32_t scale = 10000000u / isp[0x738 / 4];
	uint32_t *bins = (uint32_t *)((char *)isp + 0x338);
	uint32_t *cum = (uint32_t *)&fsm[26];
	int32_t off;

	cum[0] = scale * bins[0];
	for (off = 0; off != 1020; off += 4) {
		cum[1] = scale * bins[1] + cum[0];
		bins++;
		cum++;
	}

	return off;
}
