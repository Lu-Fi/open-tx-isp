/* T10 / T20 firmware, what other topics use of af: focus values.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_AF_H
#define TX_ISP_T20_AF_H

extern int32_t af_mode(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr);
extern int32_t af_range_low(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr);
extern int32_t af_range_high(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr);
extern int64_t af_roi(uint32_t ctx_addr, uint32_t roi, uint32_t direction, uintptr_t ret_addr);
extern int32_t af_status(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr);

#endif
