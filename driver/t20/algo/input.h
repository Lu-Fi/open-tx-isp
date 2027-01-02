/* T10 / T20 firmware, what other topics use of input: sensor state machine and sensor bus access.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_INPUT_H
#define TX_ISP_T20_INPUT_H

/* the callbacks, limits and bus of the sensor: made for the whole firmware (SDK: sensor_control_t) */
static inline struct t20_sensor_control *t20_sensor_ctrl(struct t20_isp_ctx *isp)
{
	return &isp->sensor.ctrl;
}

static inline const struct t20_sensor_param *t20_sensor_param(const struct t20_isp_ctx *isp)
{
	return &isp->sensor.ctrl.param;
}

/* the bus of the ISP registers (register API) */
static inline struct t20_sbus *t20_sensor_isp_bus(struct t20_isp_ctx *isp)
{
	return &isp->sensor.isp_sbus;
}

/* the mode the sensor is set to at the next start */
static inline uint8_t t20_sensor_mode(const struct t20_isp_ctx *isp)
{
	return isp->sensor.sensor_mode;
}

static inline void t20_sensor_set_mode(struct t20_isp_ctx *isp, uint8_t mode)
{
	isp->sensor.sensor_mode = mode;
}

/* the exposure has settled once more (calibration run) */
static inline void t20_sensor_count_settled(struct t20_isp_ctx *isp)
{
	isp->sensor.calibrate_count_de += 1;
}

extern void sensor_write_data(int32_t *dev, int32_t reg, char *buf, int32_t len);
extern int set_sensor_fps(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t dvi_output(void);
extern int32_t sd_capture_frames(void);
extern int32_t sd_capture_run(void);
extern int32_t sensor_fsm_clear(struct t20_fsm_sensor *fsm);
extern uint32_t sensor_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state);
extern uint32_t sensor_fsm_process_state(int32_t *fsm_ptr);
extern int32_t sensor_fsm_process_event(int32_t *fsm_ptr, int32_t event);

#endif
