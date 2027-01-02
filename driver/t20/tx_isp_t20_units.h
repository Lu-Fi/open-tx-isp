/* T10 / T20: what one compile unit of the driver calls in another (firmware, ISP core, sensor, interrupt line) */
#ifndef TX_ISP_T20_UNITS_H
#define TX_ISP_T20_UNITS_H

struct tx_isp_core_device;

/* trace switches (tx_isp_t20_module_dev.c); TX_ISP_TRACE=n: compiled out */
#ifdef TX_ISP_NO_TRACE
#define t20_trace 0
#define isp_runtime_trace 0
#else
extern int t20_trace;
extern int isp_runtime_trace;
#endif

/* firmware: exposure, white balance */
bool tx_isp_t20_compact_ae_enabled(void);
uint32_t tx_isp_t20_ae_max_integration_time(void);
void tx_isp_t20_ae_curve_hold_reset(void);
bool t20_ae_session_stream(int on);	/* openimp #2591 */
bool tx_isp_t20_simple_awb_enabled(void);
void tx_isp_t20_simple_awb_thread(void);
void tx_isp_t20_simple_awb_thread_reset(void);

/* firmware: picture settings beyond the stock commands; they stay over a restart */
int t20_antifog_request(uint32_t level);
void t20_defog_set(uint32_t strength);
void t20_drc_ratio_set(uint32_t ratio);
uint32_t t20_drc_ratio_get(void);
void t20_dpc_ratio_set(uint32_t ratio);
uint32_t t20_dpc_ratio_get(void);
void t20_gamma_plus_fix(void);
int t20_mesh_scale_request(uint32_t scale);
int t20_mesh_state(int *mode);	/* -1 never loaded, 1 mirrored, 0 normal */

/* firmware: state */
bool tx_isp_t20_fw_may_park(void);
int t20_fw_context_ready(void);
uint32_t t20_fw_context_word(unsigned int offset);
void tx_isp_t20_fw_free_event_sem(void);

/* ISP core and sensor */
bool tx_isp_t20_fw_parked(void);
int tx_isp_t20_simple_ae_apply(int32_t *total_exposure_log2,
	uint32_t *integration_time, int32_t *analog_gain_log2,
	uint32_t *analog_gain_code, int32_t *isp_dgain_log2,
	const uint8_t *partition_steps, uint32_t partition_step_count);
void tx_isp_t20_sensor_exposure_invalidate(struct tx_isp_core_device *core);
#ifdef _LINUX_INTERRUPT_H
irqreturn_t isp_irq_thread_handle(int this_irq, void *dev);
#endif

#endif
