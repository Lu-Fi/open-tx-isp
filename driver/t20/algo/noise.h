/* T10 / T20 firmware, what other topics use of noise: noise reduction: sinter (spatial) and temper (temporal).  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_NOISE_H
#define TX_ISP_T20_NOISE_H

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

#endif
