/* T10 / T20 firmware, what other topics use of ae: exposure: histogram, AE and sensor gain / time state machines, flicker, start exposure.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_AE_H
#define TX_ISP_T20_AE_H

/* exposure of a frame: 0 the one on the sensor now, 1 the next, -1 the last */
static inline int32_t t20_ae_frame_exposure_log2(struct t20_isp_ctx *isp, int32_t frame)
{
	return ((struct t20_exposure_set *)cmos_get_frame_exposure_set(&isp->cmos, frame))->exposure_log2;
}

/* total exposure of the last split, log2 Q16 */
static inline int32_t t20_ae_exposure_log2(const struct t20_isp_ctx *isp)
{
	return isp->cmos.exposure_log2;
}

/* the exposure the AE asks for */
static inline uint32_t t20_ae_wanted_log2(const struct t20_isp_ctx *isp)
{
	return isp->ae.exposure_log2;
}

static inline int32_t t20_ae_sensor_again_log2(const struct t20_isp_ctx *isp)
{
	return isp->cmos.sensor_again_log2;
}

/* all gains: sensor analog and digital, ISP digital */
static inline int32_t t20_ae_gain_log2(const struct t20_isp_ctx *isp)
{
	return isp->cmos.sensor_again_log2 + isp->cmos.sensor_dgain_log2 + isp->cmos.isp_dgain_log2;
}

/* 256 bins of the last frame and their sum */
static inline const uint32_t *t20_ae_hist(const struct t20_isp_ctx *isp)
{
	return isp->ae.hist;
}

static inline uint32_t t20_ae_hist_total(const struct t20_isp_ctx *isp)
{
	return isp->ae.hist_total;
}

static inline uint32_t t20_ae_roi(const struct t20_isp_ctx *isp)
{
	return isp->ae.roi;
}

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

#endif
