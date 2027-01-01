/* Apical firmware of the T10 / T20: what more than one tx_isp_t20_<theme>.c uses.  Made by tools/driver_split. */
#ifndef TX_ISP_T20_INT_H
#define TX_ISP_T20_INT_H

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

/* tx_isp_t20_af.c */
extern int32_t af_mode(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr);
extern int32_t af_range_low(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr);
extern int32_t af_range_high(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr);
extern int64_t af_roi(uint32_t ctx_addr, uint32_t roi, uint32_t direction, uintptr_t ret_addr);
extern int32_t af_status(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr);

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

/* tx_isp_t20_firmware.c */
extern uint32_t fifo_rg_avg;
extern uint32_t fifo_gb_avg;
extern unsigned char __attribute__((aligned(4))) exposure_partitions_balanced[66];
extern uint32_t apical_isp_raise_event(void *isp, int32_t event);
extern int32_t t20_api_stab_u8(uint32_t val, uint32_t dir, int32_t *ret, uint32_t off);
extern int32_t cmos_set_exposure_target(void *cmos_ptr, int32_t target, int32_t ratio);
extern uint16_t t20_api2frm_idx[140];
extern int32_t apical_command(uint32_t cmd, uint32_t sub, uint32_t val, uint32_t type, uint32_t *data);
extern uint32_t histogramspace_to_gamma_space(int32_t value);
extern int32_t au_read_histogram(int32_t *fsm);

/* tx_isp_t20_lsc.c */
extern int32_t mesh_shading_modulate_strength(int32_t *fsm_ptr);
extern int32_t shading_mesh_load(int32_t mode);
extern void t20_mesh_scale_hw_apply(void);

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
extern int defect_pixel_fsm_clear(void);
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

/* SDK sources (sdk/), other units */
extern system_tab stab;
int32_t system_hw_interrupts_enable(void);
int32_t system_hw_interrupts_disable(void);
int32_t _GET_UCHAR_PTR(int32_t arg1);
int32_t _GET_USHORT_PTR(int32_t arg1);
int32_t _GET_MOD_ENTRY16_PTR(int32_t arg1);
uint32_t _GET_ROWS(int32_t arg1);
int32_t _GET_LEN(int32_t arg1);
int32_t _GET_HDR_TABLE_INDEX(int32_t arg1, int32_t arg2);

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
