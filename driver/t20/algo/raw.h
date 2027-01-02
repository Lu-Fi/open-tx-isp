/* T10 / T20 firmware, what other topics use of raw: defect pixels and black level.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_RAW_H
#define TX_ISP_T20_RAW_H

/* the table of defect pixels is being measured: the exposure stays */
static inline int t20_dpc_table_busy(const struct t20_isp_ctx *isp)
{
	return isp->defect_pixel.field_14 != 0;
}

extern int32_t system_calibrate_bad_pixels(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t defect_pixel(int32_t unused, int32_t command, char direction);
extern int32_t defect_pixel_table_write(uint32_t *table, uint32_t count);
extern void defect_pixel_fsm_clear(void *fsm);
extern int defect_pixel_fsm_switch_state(int32_t *fsm, int32_t new_state);
extern void defect_pixel_fsm_process_state(int32_t *fsm);
extern int32_t defect_pixel_fsm_process_event(int32_t *fsm_ptr, int32_t event);
extern int32_t sensor_update_black(int32_t *fsm);
extern int32_t dynamic_dpc_strength_calculate(int32_t *fsm);

#endif
