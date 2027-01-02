/* T10 / T20 firmware, what other topics use of sharp: sharpening.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_SHARP_H
#define TX_ISP_T20_SHARP_H

/* scene mode: 0x80 = as tuned */
static inline void t20_sharp_set_scale(struct t20_isp_ctx *isp, int scale)
{
	isp->sharpening.strength_scale = scale;
}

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

#endif
