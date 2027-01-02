/* T10 / T20 firmware, what other topics use of tone: gamma, Iridix (local tone mapping), contrast, anti fog.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_TONE_H
#define TX_ISP_T20_TONE_H

/* strength of the local tone mapping, Q8 */
static inline uint16_t t20_iridix_strength_q8(const struct t20_isp_ctx *isp)
{
	return isp->iridix.strength_q8;
}

/* go on with this strength: the filter starts settled */
static inline void t20_iridix_resume(struct t20_isp_ctx *isp, uint16_t strength_q8)
{
	isp->iridix.strength_q8 = strength_q8;
	isp->iridix.strength_acc = strength_q8 * *(uint8_t *)_GET_UCHAR_PTR(0x107);
}

T20_FW_FN const uint16_t *t20_gamma_plus_lut(const uint16_t *lut, uint32_t len, uint32_t wdr_mode, uint16_t *buf);
extern int32_t system_manual_iridix(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_iridix_strength_target(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_maximum_iridix_strength(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_minimum_iridix_strength(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t iridix(void *api, int32_t value, char direction, int32_t *result_out);
extern int32_t iridix_strength(int32_t unused_ctx, int32_t value, char direction, int32_t *result);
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

#endif
