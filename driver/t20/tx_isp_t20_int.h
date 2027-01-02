/* Apical firmware of the T10 / T20: what more than one tx_isp_t20_<theme>.c uses.  Made by tools/driver_split. */
#ifndef TX_ISP_T20_INT_H
#define TX_ISP_T20_INT_H

/* A function that was static in the one firmware file: static again when the themes are one compile unit, see docs/DRIVER_LAYOUT.md */
#ifdef TX_ISP_ONE_UNIT
#define T20_FW_FN static
#else
#define T20_FW_FN extern
#endif

/*
 * Apical firmware of the T10 / T20 ISP: exposure, white balance, IQ tables,
 * state machines.  Read from the stock tx-isp-t20.ko (3.10.14); the SDK parts
 * of the driver are in sdk/.
 */
#include "tx_isp_t20_kernel.h"
#include "../include/tx_isp/tx_isp_math.h"
#include "tx_isp_t20_fsm.h"
/* openimp #2744: isp_clk is a parameter of sdk/source/apical-isp/tx-isp-core.c: a second one of that name stops the module load */

/* Temporary bring-up aid: identify the last completed FSM before a
 * recovered handler stalls the non-preemptible T20 kernel. */
#ifdef TX_ISP_NO_TRACE
#define t20_trace_events 0	/* TX_ISP_TRACE=n: traces compiled out */
#else
extern int t20_trace_events;
#endif
/* T20FW bring-up progress lines (stream start, mesh/WDR reload): the vendor
 * prints none; compiled out with TX_ISP_NO_TRACE, else behind t20_trace_events. */
#define t20fw_trace(...) do { if (t20_trace_events) printk(KERN_INFO __VA_ARGS__); } while (0)
/* oimp_gamma_plus on the Apical gamma LUT (openimp #1337, beyond vendor, default = vendor LUT; T10 builds this file too) */
#include "../common/tx_isp_gamma_plus_apical.h"
/* The GPL T20 core owns the canonical system table consumed by libimp,
 * tuning ioctls, and /proc/jz/isp/isp_info.  The recovered firmware had
 * accidentally emitted a second private copy, disconnecting every firmware
 * control and exposure update from those consumers. */
/* Layout: Ingenic SDK isp/t20/include/apical-isp/apical.h "system_tab" (copied
 * field by field; this unit does not include the SDK headers). */
typedef struct _sytem_tab {
	uint8_t global_freeze_firmware;
	uint8_t global_manual_exposure;
	uint8_t global_manual_exposure_ratio;
	uint8_t global_manual_integration_time;
	uint8_t global_manual_sensor_analog_gain;
	uint8_t global_manual_sensor_digital_gain;
	uint8_t global_manual_isp_digital_gain;
	uint8_t global_manual_directional_sharpening;
	uint8_t global_manual_un_directional_sharpening;
	uint8_t global_manual_iridix;
	uint8_t global_manual_sinter;
	uint8_t global_manual_temper;
	uint8_t global_manual_awb;
	uint8_t global_antiflicker_enable;
	uint8_t global_slow_frame_rate_enable;
	uint8_t global_manual_saturation;
	uint32_t global_manual_exposure_time;
	uint8_t global_exposure_dark_target;
	uint8_t global_exposure_bright_target;
	uint8_t global_exposure_ratio;
	uint8_t global_max_exposure_ratio;
	uint16_t global_integration_time;
	uint16_t global_max_integration_time;
	uint8_t global_sensor_analog_gain;
	uint8_t global_max_sensor_analog_gain;
	uint8_t global_sensor_digital_gain;
	uint8_t global_max_sensor_digital_gain;
	uint8_t global_isp_digital_gain;
	uint8_t global_max_isp_digital_gain;
	uint8_t global_directional_sharpening_target;
	uint8_t global_maximum_directional_sharpening;
	uint8_t global_minimum_directional_sharpening;
	uint8_t global_un_directional_sharpening_target;
	uint8_t global_maximum_un_directional_sharpening;
	uint8_t global_minimum_un_directional_sharpening;
	uint8_t global_iridix_strength_target;
	uint8_t global_maximum_iridix_strength;
	uint8_t global_minimum_iridix_strength;
	uint8_t global_sinter_threshold_target;
	uint8_t global_maximum_sinter_strength;
	uint8_t global_minimum_sinter_strength;
	uint8_t global_temper_threshold_target;
	uint8_t global_maximum_temper_strength;
	uint8_t global_minimum_temper_strength;
	uint8_t global_awb_red_gain;
	uint8_t global_awb_blue_gain;
	uint8_t global_saturation_target;
	uint8_t global_anti_flicker_frequency;
	uint8_t global_ae_compensation;
	uint8_t global_calibrate_bad_pixels;
	uint16_t global_dis_x;
	uint16_t global_dis_y;
} system_tab;
_Static_assert(sizeof(system_tab) == 60, "system_tab layout (SDK apical.h)");
_Static_assert(__builtin_offsetof(system_tab, global_integration_time) == 24, "system_tab layout");
_Static_assert(__builtin_offsetof(system_tab, global_dis_y) == 58, "system_tab layout");
/*
 * APICAL firmware ABI views.  These offsets are shared with the proven
 * T30/T31 implementations; all tuning values remain owned by the active IQ
 * calibration tables and the canonical system table above.
 */
struct tx_isp_t20_nr_state {
	void *isp;
	s32 state;
	u8 reserved08[8];
	u16 temper_long;
	u16 temper_short;
	s16 sinter_long;
	s16 sinter_short;
	u8 temper_ratio;
	u8 temper_scaled;
	u8 temper_factor;
	u8 sinter_log_offset;
	u8 sinter_strength;
	u8 reserved1d;
	u16 temper_strength;
	u16 sinter_strength_base;
	u8 update_sinter;
	u8 update_temper;
};
enum tx_isp_t20_calibration_abi {
	T20_CAL_AE_CORRECTION_START = 41,
	T20_CAL_SINTER_STRENGTH_START = 46,
	T20_CAL_SINTER_STRENGTH1_START = 51,
	T20_CAL_SINTER_THRESH1_START = 56,
	T20_CAL_SINTER_THRESH4_START = 61,
	T20_CAL_NOISE_PROFILE_START = 81,
	T20_CAL_DP_SLOPE_START = 0x88,
	T20_CAL_DP_THRESHOLD_START = 0x8d,
	T20_CAL_AE_BALANCED_START = 0x92,
	T20_CAL_AE_EXPOSURE_CORRECTION = 206,
	T20_CAL_MESH_COLOR_TEMPERATURE = 214,
	T20_CAL_MESH_LS_WEIGHT = 217,
	T20_CAL_RG_POS = 226,
	T20_CAL_STATIC_WB = 233,
	T20_CAL_MESH_RGBG_WEIGHT = 238,
	T20_CAL_LIGHT_SRC = 239,
	T20_CAL_BG_POS = 251,
	T20_CAL_AWB_AVG_COEF = 262,
	T20_CAL_CCM_ONE_GAIN_THRESHOLD = 265,
	T20_CAL_FLASH_RG = 0x10d,
	T20_CAL_FLASH_BG = 0x10e,
	T20_CAL_IRIDIX_EV_LIM_NO_STR_LINEAR = 0x24,
	T20_CAL_IRIDIX_STRENGTH_MAXIMUM = 0x5b,
	T20_CAL_IRIDIX_RGB2REC709 = 0xcb,
	T20_CAL_IRIDIX_REC709TORGB = 0xcc,
	T20_CAL_TEMPER_STRENGTH = 0xcd,
	T20_CAL_TEMPER_RECURSION_LIMIT = 0x10a,
	T20_CAL_SINTER_WDR_OFFSET = 0x113,
};
struct apical_sbus_dev {
    volatile uint32_t flags;
    uint32_t pad[4];
    uint32_t write_fn;
};
/* Offsets from the OEM __fw symbol at Binary Ninja address 0x46700. */
enum tx_isp_t20_fw_offset {
	TX_ISP_T20_FW_BUSY = 0x004,
	TX_ISP_T20_FW_ISP_CONTEXT = 0x018,
	TX_ISP_T20_FW_FSM_CONTEXT = 0x04c,
	TX_ISP_T20_FW_FSM_CONFIG = 0x064,
	TX_ISP_T20_FW_SENSOR_WIDTH = 0x06a,
	TX_ISP_T20_FW_SENSOR_HEIGHT = 0x06c,
	TX_ISP_T20_FW_STAB_EXPOSURE = 0x090,
	TX_ISP_T20_FW_EXPOSURE_SET = 0x118,
	TX_ISP_T20_FW_FSM_INIT = 0x0dc,
	TX_ISP_T20_FW_FSM_START = 0x0ec,
	TX_ISP_T20_FW_EXPOSURE_TARGET = 0x334,
	TX_ISP_T20_FW_EXPOSURE_PARAM = 0x348,
	TX_ISP_T20_FW_CROP = 0x14b8,
};
struct t20_awb_point;
/*
 * awb_mesh_NBP_func helpers, written from libt20-firmware 3.12.0
 * (awb_mesh_NBP_func.c.o 0x0..0xb44).  A mesh point is {u16 x; u16 y;
 * s32 value}, as on the firmware's stack.
 */
struct t20_awb_point {
	uint16_t x;
	uint16_t y;
	int32_t value;
};

/* tx_isp_t20_ae.c */
extern unsigned int t20_awb_ev[20], t20_awb_irq4, t20_awb_switch[12];
extern bool t20_simple_ae;
extern unsigned int t20_ccm_awb_updates;
extern bool t20_simple_awb_initialized;
extern unsigned int t20_awb_stable_ae_frames;
extern uintptr_t apical_api_buffer_data_size;
extern unsigned char __attribute__((aligned(4))) exposure_partitions_balanced[66];
extern int32_t apical_interrupt_ae_stats(int32_t *fsm_ptr);
extern int32_t ae_roi_part_1(void *ctx_ptr, int32_t roi, int32_t *ret);
extern int32_t system_manual_exposure(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_manual_exposure_ratio(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_manual_integration_time(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_manual_sensor_analog_gain(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_manual_sensor_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_manual_isp_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_manual_exposure_time(int32_t unused, int32_t value, char direction, int32_t *ret_value);
extern int32_t system_exposure_dark_target(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_exposure_bright_target(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_exposure_ratio(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_max_exposure_ratio(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_integration_time(int32_t unused, int16_t value, char direction, int32_t *ret_value);
extern int32_t system_max_integration_time(int32_t unused, int16_t value, char direction, int32_t *ret_value);
extern int32_t system_sensor_analog_gain(int32_t unused, char value, char direction, int32_t *ret_value);
extern int system_max_sensor_analog_gain(int unused, char value, char direction, int *ret_value);
extern int32_t system_sensor_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_max_sensor_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_isp_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_max_isp_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_anti_flicker_frequency(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_ae_compensation(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t histogram_lum(uintptr_t ctx_addr, uint32_t value, uint32_t direction, uintptr_t ret_addr);
extern int32_t ae_mode(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t ae_split_preset(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t ae_gain(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t ae_exposure(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t ae_roi(uintptr_t ctx_addr, uint32_t roi, uint32_t direction, uintptr_t ret_addr);
extern int32_t ae_compensation(int32_t unused_ctx, int32_t value, char direction, int32_t *result);
extern int32_t ae_freeze(int32_t unused_ctx, int32_t value, char direction, uint32_t *result);
extern int32_t ae_integrator_set(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t antiflicker_mode(int32_t unused_ctx, int32_t value, char direction, int32_t *result);
extern int32_t exposure_log2(uintptr_t ctx_addr, uint32_t value, uint32_t direction, uintptr_t ret_addr);
extern int32_t gain_log2(uintptr_t ctx_addr, uint32_t unused_value, uint32_t direction, uintptr_t result_addr);
extern uint32_t cmos_get_fps(void *cmos);
extern int32_t cmos_update_exposure_partitioning_lut(int32_t *cmos_words);
extern void *cmos_get_frame_exposure_set(void *cmos, int32_t frame);
extern uint32_t cmos_fsm_process_interrupt(int32_t *fsm_ptr, char irq);
extern int32_t cmos_set_exposure_target(void *cmos_ptr, int32_t target, int32_t ratio);
extern int32_t adjust_exposure(struct t20_fw_outer *fw, int32_t correction);
extern T20_NO_STORE_MERGE void* cmos_fsm_clear(struct t20_fsm_cmos *fsm);
extern int cmos_fsm_switch_state(int32_t *fsm, int32_t new_state);
extern int32_t cmos_fsm_process_state(int32_t *fsm_ptr);
extern int32_t cmos_fsm_process_event(int32_t *fsm_ptr, int32_t event);
extern int32_t AE_fsm_clear(void *fsm_ptr);
extern int32_t AE_fsm_switch_state(int32_t *fsm, int32_t new_state);
extern int32_t AE_fsm_process_state(int32_t *fsm);
extern int32_t AE_fsm_process_event(int32_t *fsm_ptr, int32_t event);
T20_FW_FN void t20_compact_ae_reset(void);
extern int32_t AE_fsm_process_interrupt(int32_t *fsm_ptr, char irq);
extern int32_t au_read_histogram(int32_t *fsm);

/* tx_isp_t20_af.c */
extern int32_t af_mode(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr);
extern int32_t af_range_low(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr);
extern int32_t af_range_high(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr);
extern int64_t af_roi(uint32_t ctx_addr, uint32_t roi, uint32_t direction, uintptr_t ret_addr);
extern int32_t af_status(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr);

/* tx_isp_t20_awb.c */
extern bool t20_simple_awb;
extern u32 t20_simple_awb_red_q8;
extern u32 t20_simple_awb_blue_q8;
extern u16 t20_simple_awb_gain_00;
extern u16 t20_simple_awb_gain_01;
extern u16 t20_simple_awb_gain_10;
extern u16 t20_simple_awb_gain_11;
extern u32 t20_simple_awb_red_target_sum;
extern u32 t20_simple_awb_blue_target_sum;
extern bool t20_simple_awb_manual_applied;
extern bool t20_awb_feedback_ready;
extern int32_t apical_interrupt_awb_stats(int32_t *fsm_ptr);
extern int32_t awb_roi_part_2(void *ctx_ptr, int32_t roi, int32_t *ret);
extern int32_t system_manual_awb(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_awb_red_gain(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_awb_blue_gain(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t awb_mode(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t awb_red_gain(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t awb_blue_gain(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t awb_temperature(void *ctx, int32_t unused_value, char direction, int32_t *result);
extern int32_t awb_roi(uintptr_t ctx_addr, uint32_t roi, uint32_t direction, uintptr_t ret_addr);
extern int awb_range_low(void *api, int color_temp, char direction, int32_t *result_out);
extern int awb_range_high(void *api, int value, char direction, int32_t *result_out);
extern int32_t awb_freeze(int32_t unused_ctx, int32_t value, char direction, uint32_t *result);
extern int32_t AWB_fsm_clear(uintptr_t fsm_addr);
extern int32_t AWB_request_interrupt(int32_t *fsm, int32_t mask);
extern int32_t AWB_fsm_switch_state(int32_t *fsm, int32_t new_state);
extern int32_t AWB_fsm_process_state(int32_t *fsm_ptr);
extern int32_t AWB_fsm_process_event(int32_t *fsm_ptr, int32_t event);
extern int32_t AWB_fsm_process_interrupt(int32_t *fsm_ptr, char irq);

/* tx_isp_t20_chan.c */
extern uint32_t fifo_rg_avg;
extern uint32_t fifo_gb_avg;
extern int32_t disable_all_frame_buffers(void);
extern int32_t apical_interrupt_frame_buffer_fr(int32_t *fsm_ptr);
extern int32_t apical_interrupt_frame_buffer_ds(int32_t *fsm_ptr);
extern int32_t apical_interrupt_frame_buffer_ds2(int32_t *fsm_ptr);
extern int32_t apical_loop_buffer_init(int32_t *buf, int32_t data, int32_t size);
extern uint32_t apical_loop_buffer_read_u8(void *buffer, int32_t offset);
extern int32_t apical_loop_buffer_write_u8(int32_t *buffer, int32_t offset, char value);
extern int32_t get_apical_api_buffer(void);
extern int32_t system_dis_x(int32_t unused, int16_t value, char direction, int32_t *ret_value);
extern int32_t system_dis_y(int32_t unused, int16_t value, char direction, int32_t *ret_value);
extern int32_t fr_pipe_status(int32_t unused_ctx, int32_t value, char direction, int32_t *result);
extern int32_t ds1_pipe_status(int32_t unused_ctx, int32_t value, char direction, int32_t *result);
extern int32_t ds2_pipe_status(int32_t unused_ctx, int32_t value, char direction, int32_t *result);
extern int32_t resolution_active_image(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t image_resize_enable(void *api, int32_t value, char direction, uint32_t *result_out);
extern int32_t image_resize_width(void *api, int32_t value, char direction, uint32_t *result_out);
extern int32_t image_resize_height(void *api, int32_t value, char direction, uint32_t *result_out);
extern int32_t image_crop_xoffset(void *api, int32_t value, char direction, uint32_t *result);
extern int32_t image_crop_yoffset(void *api, int32_t value, char direction, uint32_t *result);
extern int32_t dis_mode(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t fr_output_mode(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t ds1_output_mode(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t ds2_output_mode(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t orientation_hflip(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t orientation_vflip(void *api, int32_t value, char direction, int32_t *result_out);
extern uint32_t apical_api_read_buffer(void *dest);
extern int32_t buffer_data_type(int32_t unused_ctx, int32_t value, char direction, uint32_t *result);
extern int32_t crop_fsm_process_interrupt(int32_t *fsm_ptr, char irq);
extern int32_t crop_fsm_clear(void);
extern int32_t crop_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state);
extern int32_t crop_fsm_process_state(int32_t *fsm);
extern int32_t crop_fsm_process_event(int32_t *fsm_ptr, int32_t event);
extern int32_t dis_fsm_clear(struct t20_fsm_dis *fsm);
extern void dis_fsm_switch_state(int32_t *fsm, int32_t new_state);
extern void dis_fsm_process_state(int32_t *fsm);
extern int32_t dis_fsm_process_event(int32_t *fsm_ptr, int32_t event);
extern uint32_t fifo_push(uint32_t rg_in, uint32_t bg_in);
extern int32_t dis_fsm_process_interrupt(int32_t *fsm_ptr, char irq);

/* tx_isp_t20_color.c */
extern unsigned char __attribute__((aligned(4))) v_filter[1312];
extern int32_t system_manual_saturation(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_saturation_target(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t brightness_strength(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t saturation_strength(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t color_mode(void *ctx, int32_t value, char direction, int32_t *result);
extern void color_matrix_fsm_process_interrupt(void);
extern int32_t color_matrix_update(int32_t *fsm_words);
extern int32_t color_matrix_change_CCMs(int32_t *fsm_words);
extern int32_t matrix_yuv_update(void *fsm);
extern T20_NO_STORE_MERGE int32_t color_matrix_fsm_clear(struct t20_fsm_color_matrix *fsm);
extern int color_matrix_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state);
extern void color_matrix_fsm_process_state(int32_t *fsm_ptr);
extern int32_t color_matrix_fsm_process_event(int32_t *fsm_ptr, int32_t event);
extern T20_NO_STORE_MERGE int32_t matrix_yuv_fsm_clear(void *fsm_ptr);
extern int32_t matrix_yuv_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state);
extern void matrix_yuv_fsm_process_state(int32_t *fsm);
extern int32_t matrix_yuv_fsm_process_event(int32_t *fsm_ptr, int32_t event);

/* tx_isp_t20_debug.c */
extern int32_t selftest_sensor_id(struct t20_isp_ctx *ctx, int32_t unused_value,
			   char direction, int32_t *result);
extern int32_t selftest_sensor_interface(int32_t unused_a, int32_t unused_b, char mode, int32_t *result);
extern int32_t selftest_isp_interface(uint32_t ctx_addr, uint32_t value, uint32_t direction, uintptr_t ret_addr);
extern int32_t selftest_lens_interface(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr);
extern int32_t selftest_isp_revision(int32_t unused_a, int32_t unused_b, char mode, int32_t *result);
extern int32_t selftest_fw_revision(int32_t unused_ctx, int32_t unused_value, char direction, int32_t *result);
extern int32_t selftest_api_revision(int32_t unused_ctx, int32_t unused_value, char direction, int32_t *result);
extern int32_t selftest_calibration_revision(uint32_t unused_ctx, uint32_t unused_value, uint32_t direction, uintptr_t result_addr);
extern int32_t test_pattern_enable(int32_t unused_ctx, int32_t value, char direction, int32_t *result);
extern int32_t test_pattern(int32_t unused_ctx, int32_t value, char direction, int32_t *result);

/* tx_isp_t20_input.c */
extern void sensor_write_data(int32_t *dev, int32_t reg, char *buf, int32_t len);
extern int set_sensor_fps(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t dvi_output(void);
extern int32_t sd_capture_frames(void);
extern int32_t sd_capture_run(void);
extern int32_t sensor_fsm_clear(struct t20_fsm_sensor *fsm);
extern uint32_t sensor_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state);
extern uint32_t sensor_fsm_process_state(int32_t *fsm_ptr);
extern int32_t sensor_fsm_process_event(int32_t *fsm_ptr, int32_t event);

/* tx_isp_t20_iqbin.c */
extern int32_t apical_get_fw(void);
extern int32_t apical_init_calibrations(int32_t mode);
extern int32_t init_stab(void);
extern char *load_isp_sequence(char sequence_idx);
extern int32_t get_calibration_description(int32_t calibration_id);
extern int32_t apical_api_calibration(uint32_t cal_id, uint32_t direction, void *data, uint32_t length, int32_t *result_out);

/* tx_isp_t20_irq.c */
extern bool tx_isp_t20_fw_may_park(void);
extern unsigned char __fw[12240];
extern int32_t apical_process(void);
extern int32_t apical_fw_init(int32_t *fw_words);
extern uint32_t apical_fw_raise_event(void *fw, int32_t event);
extern uint32_t apical_isp_raise_event(void *isp, int32_t event);
T20_FW_FN void t20_wait_isp_state_clear(uint32_t reg);
extern int32_t apical_isp_process_interrupt(void *ctx, char event);
extern int32_t flash_fsm_clear(void *fsm_ptr);
extern void flash_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state);
extern void flash_fsm_process_state(int32_t *fsm);
extern T20_NO_STORE_MERGE int32_t general_fsm_clear(struct t20_fsm_general *fsm);
extern int32_t general_request_interrupt(int32_t *fsm, int32_t mask);
extern void general_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state);
extern int32_t general_fsm_process_state(int32_t *fsm);

/* tx_isp_t20_lsc.c */
extern int32_t mesh_shading_modulate_strength(int32_t *fsm_ptr);
extern int32_t shading_mesh_load(int32_t mode);
T20_FW_FN void t20_mesh_scale_hw_apply(void);

/* tx_isp_t20_module.c */
extern int32_t isp_system_state(void *api, int32_t value, char direction, int32_t *result_out);
extern int32_t general_initialize(int32_t *fsm);
extern int32_t apical_isp_init(uintptr_t ctx_addr);

/* tx_isp_t20_noise.c */
extern int32_t system_manual_sinter(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_manual_temper(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_sinter_threshold_target(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_maximum_sinter_strength(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_minimum_sinter_strength(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_temper_threshold_target(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_maximum_temper_strength(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_minimum_temper_strength(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t sinter(int32_t unused_ctx, int32_t value, char direction, int32_t *result);
extern int32_t sinter_strength(int32_t unused_ctx, int32_t value, char direction, int32_t *result);
extern int32_t temper(int32_t unused_ctx, int32_t value, char direction, int32_t *result);
extern int32_t temper_strength(int32_t unused_ctx, int32_t value, char direction, int32_t *result);
extern int32_t noise_reduction_fsm_clear(void *fsm);
extern int32_t noise_reduction_fsm_switch_state(void *fsm_ptr, int32_t new_state);
extern int32_t noise_reduction_fsm_process_state(void *fsm_ptr);
extern int32_t noise_reduction_fsm_process_event(uintptr_t fsm_addr, uint32_t event);
extern int32_t noise_reduction_initialize(void *fsm);
extern int32_t noise_reduction_update(struct tx_isp_t20_nr_state *state);

/* tx_isp_t20_osdep.c */
extern int32_t apical_sbus_isp_init(void *bus_ptr);
extern int32_t APICAL_READ_32(int32_t addr);
extern int32_t APICAL_WRITE_32(int32_t addr, uint32_t value);
extern int32_t read_data(void);
extern int32_t write_data(int32_t value);
extern int32_t register_address(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t register_size(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t register_source(void *ctx, int16_t value, char direction, int32_t *result);
extern int32_t register_value(void *api, uint32_t data, char direction, uint32_t *result_out);
extern uint32_t apical_sbus_read_u8(int32_t *bus, uint32_t addr);
extern uint32_t apical_sbus_read_u16(uint32_t *dev, uint32_t addr);
extern uint32_t apical_sbus_read_u32(int32_t *base, uint32_t offset);
extern int32_t apical_sbus_write_u8(int32_t *bus, int32_t addr, char value);
extern int32_t apical_sbus_write_u16(int32_t *bus, uint32_t addr_in, int16_t value);
extern int32_t apical_sbus_write_u32(struct apical_sbus_dev *dev, uint32_t reg, uint32_t val);

/* tx_isp_t20_raw.c */
extern int32_t system_calibrate_bad_pixels(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t defect_pixel(int32_t unused, int32_t command, char direction);
extern int32_t defect_pixel_table_write(uint32_t *table, uint32_t count);
extern void defect_pixel_fsm_clear(void *fsm);
extern int defect_pixel_fsm_switch_state(int32_t *fsm, int32_t new_state);
extern void defect_pixel_fsm_process_state(int32_t *fsm);
extern int32_t defect_pixel_fsm_process_event(int32_t *fsm_ptr, int32_t event);
extern int32_t sensor_update_black(int32_t *fsm);
extern int32_t dynamic_dpc_strength_calculate(int32_t *fsm);

/* tx_isp_t20_sharp.c */
extern int32_t system_manual_directional_sharpening(int32_t unused, char value, char direction, int32_t *ret_value);
extern int system_manual_un_directional_sharpening(int unused, char value, char direction, int *ret_value);
extern int32_t system_directional_sharpening_target(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_maximum_directional_sharpening(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_minimum_directional_sharpening(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_un_directional_sharpening_target(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_maximum_un_directional_sharpening(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_minimum_un_directional_sharpening(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t sharpening_strength(void *ctx, int32_t value, char direction, int32_t *result);
extern T20_NO_STORE_MERGE int32_t sharpening_fsm_clear(struct t20_fsm_sharpening *fsm);
extern int32_t sharpening_fsm_switch_state(int32_t *fsm, int32_t new_state);
extern void sharpening_fsm_process_state(int32_t *fsm);
extern int32_t sharpening_fsm_process_event(int32_t *fsm_ptr, int32_t event);
extern uint32_t sharpening_initialize(struct t20_fsm_sharpening *sharp);
extern int32_t sharpening_update(int32_t *fsm);

/* tx_isp_t20_tone.c */
extern struct tx_isp_gamma_plus t20_gamma_plus_st;
extern int32_t system_manual_iridix(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_iridix_strength_target(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_maximum_iridix_strength(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_minimum_iridix_strength(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t iridix(void *api, int32_t value, char direction, int32_t *result_out);
extern int32_t iridix_strength(int32_t unused_ctx, int32_t value, char direction, int32_t *result);
extern int32_t contrast_strength(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t antifog_mode(int32_t ctx, int32_t value, char direction, int32_t *result);
extern int32_t antifog_set_preset(void *ctx, int32_t value, char direction, int32_t *result);
extern void iridix_fsm_process_interrupt(struct t20_fsm_iridix *fsm, char irq);
extern int32_t iridix_initialize(int32_t *fsm);
extern int32_t iridix_update(int32_t *fsm);
extern uint32_t calc_fe_lut_output(int32_t *fsm, int16_t value);
extern uint32_t iridix_fsm_clear(void *fsm_ptr);
extern void iridix_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state);
extern void iridix_fsm_process_state(int32_t *fsm);
extern int32_t iridix_fsm_process_event(int32_t *fsm_ptr, int32_t event);
T20_FW_FN void t20_gamma_plus_hook(int32_t exposure_log2, uint32_t wdr_mode);
extern uint32_t luts_fetch(uint32_t pos, uint32_t start, uint32_t end, uint32_t step, uint16_t *lut, uint16_t count);
T20_FW_FN void t20_antifog_hw_apply(void);
void t20_antifog_start(void);
extern uint32_t histogramspace_to_gamma_space(int32_t value);

/* tx_isp_t20_tunctl.c */
T20_FW_FN int32_t t20_api_stab_u8(uint32_t val, uint32_t dir, int32_t *ret, uint32_t off);
T20_FW_FN int32_t t20_api_stab_u16(uint32_t val, uint32_t dir, int32_t *ret, uint32_t off);
T20_FW_FN int32_t t20_api_stab_u32(uint32_t val, uint32_t dir, int32_t *ret, uint32_t off);
extern uint16_t t20_api2frm_idx[140];
extern int32_t apical_api_init_idx_array(void);
extern int32_t apical_command(uint32_t cmd, uint32_t sub, uint32_t val, uint32_t type, uint32_t *data);

/* tx_isp_t20_util.c */
extern uint32_t calc_modulation_u16(uint16_t val, uint16_t *table, int32_t count);
extern uint32_t calc_adjust_modulation_u16(uint32_t x, uint32_t target_min,
	uint32_t target_max, uintptr_t table, uint32_t count);
extern uint32_t calc_scaled_modulation_u16(int16_t x, int16_t target_min,
	int16_t target_max, int16_t *table, int32_t count);
extern uint32_t calc_equidistant_modulation_u16(uint16_t pos, uint16_t *table, uint16_t len);
extern uint32_t math_exp2(int32_t value, char in_frac_bits, char out_frac_bits);
extern int32_t sqrt32(int32_t value);
extern uint32_t log16(uint32_t value);
extern int32_t math_log2(uint32_t value, char iter_bits, char out_frac_bits);
extern int32_t GET_API2FRM_IDX(void);
extern uint16_t *get_point(uint16_t *out);
extern int32_t interpl(int32_t x0, int32_t x1, int32_t y0, int32_t x2, int32_t y1);
extern struct t20_awb_point *init_interp_2d_point(struct t20_awb_point *point, int32_t x_idx, int32_t y_idx, void *table, int16_t *x_axis, int16_t *y_axis);
extern int32_t get_index(int32_t value, void *axis_ptr);
extern struct t20_awb_point *init_interp_2d_point_LUT(struct t20_awb_point *point, int32_t x_idx, int32_t y_idx, int32_t x_start, int16_t x_end, int16_t x_step, int16_t y_start, int16_t y_end, int16_t y_step, void *table);
extern int32_t compute_weight(int32_t ratio, int32_t offset, void *valid_flags, int32_t *weights, void *factors, void *fsm);

/* tx_isp_t20_wdr.c */
extern int32_t apical_interrupt_fpga_frame_wdr(int32_t *fsm_ptr);
extern int32_t wdr_mode(void *ctx, int32_t value, char direction, int32_t *result);
T20_FW_FN int32_t cmos_update_wdr_mode(void);
extern int32_t apical_switch_wdr_mode(uint32_t wdr_mode);
extern int32_t general_set_wdr_mode(int32_t *fsm);
extern uint32_t stitching_error_calculate(int32_t *fsm);
extern int32_t apical_wdr_fs_isp_setup(int32_t black_level);

/* SDK sources (sdk/), other units */
extern bool tx_isp_t20_fw_parked(void);
extern system_tab stab;
int32_t system_hw_interrupts_enable(void);
int32_t system_hw_interrupts_disable(void);
int32_t init_isp_set(int32_t arg1);
int32_t preview_set_supported(void);
int32_t _GET_LUT_PTR(uint32_t a0);
int32_t _GET_UCHAR_PTR(int32_t arg1);
int32_t _GET_USHORT_PTR(int32_t arg1);
int32_t _GET_UINT_PTR(int32_t arg1);
int32_t _GET_MOD_ENTRY16_PTR(int32_t arg1);
uint32_t _GET_ROWS(int32_t arg1);
uint32_t _GET_COLS(int32_t arg1);
int32_t _GET_LEN(int32_t arg1);
uint32_t _GET_WIDTH(int32_t arg1);
int32_t _GET_HDR_TABLE_INDEX(int32_t arg1, int32_t arg2);
int32_t raise_semaphore(uintptr_t a0);
int32_t log2_fixed_to_fixed(uint32_t arg1, int32_t arg2, char arg3);

static inline uint32_t apical_byte_swap16(uint32_t x)
{
	/* vendor inline form: andi 0xffff, swap, andi 0xffff */
	x &= 0xffff;
	return ((x << 8) | (x >> 8)) & 0xffff;
}

/* All T20 FSM request helpers use the same OEM pointer chain:
 * fsm[0] -> apical ISP context, context+4 -> outer firmware context,
 * outer+4 -> interrupt nesting state.  T21/T23/T31 use the same
 * disable/update/enable lifecycle, so keep it collapsed in one helper. */
static __always_inline int32_t
t20_fsm_request_interrupt(int32_t *fsm_ptr, int32_t mask)
{
	struct {
		void *isp;
		int32_t state;
		int32_t pending_irq;
	} *fsm = (void *)fsm_ptr;
	uint8_t *isp = (uint8_t *)fsm->isp;
	uint8_t *fw = *(uint8_t **)(isp + 4);
	int32_t nested = *(int32_t *)(fw + 4);

	if (nested == 0)
		system_hw_interrupts_disable();
	fsm->pending_irq |= mask;
	if (nested != 0)
		return nested;
	return system_hw_interrupts_enable();
}

/* Aligned halfword / word access through a byte pointer (the pieces of the unaligned helpers below). */
static inline uint16_t t20_load_u16(const uint8_t *addr)
{
	return *(const uint16_t *)addr;
}

static inline void t20_store_u16(uint8_t *addr, uint16_t value)
{
	*(uint16_t *)addr = value;
}

static inline void t20_store_u32(uint8_t *addr, uint32_t value)
{
	*(uint32_t *)addr = value;
}

#endif
