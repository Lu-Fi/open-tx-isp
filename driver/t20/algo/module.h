/* T10 / T20 firmware, what other topics use of module: start of the ISP and of the firmware.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_MODULE_H
#define TX_ISP_T20_MODULE_H

extern int32_t isp_system_state(void *api, int32_t value, char direction, int32_t *result_out);
extern int32_t general_initialize(int32_t *fsm);
extern int32_t apical_isp_init(uintptr_t ctx_addr);

#endif
