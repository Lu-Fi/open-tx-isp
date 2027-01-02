/* T10 / T20 firmware, what other topics use of irq: interrupt dispatch, event queue, firmware thread, general and flash state machines.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_IRQ_H
#define TX_ISP_T20_IRQ_H

/* flash mode of the API */
static inline void t20_flash_set(struct t20_isp_ctx *isp, uint8_t mode)
{
	isp->flash.state = mode;
}

static inline uint8_t t20_flash_get(const struct t20_isp_ctx *isp)
{
	return isp->flash.state;
}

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

#endif
