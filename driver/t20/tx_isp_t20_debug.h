/* T10 / T20 firmware, what other topics use of debug: self test and test pattern.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_DEBUG_H
#define TX_ISP_T20_DEBUG_H

extern int32_t selftest_sensor_id(struct t20_isp_ctx *ctx, int32_t unused_value,
			   char direction, int32_t *result);
extern int32_t selftest_sensor_interface(int32_t unused_a, int32_t unused_b, char mode, int32_t *result);
extern int32_t selftest_isp_interface(uint32_t ctx_addr, uint32_t value, uint32_t direction, uintptr_t ret_addr);
extern int32_t selftest_lens_interface(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr);
extern int32_t selftest_isp_revision(int32_t unused_a, int32_t unused_b, char mode, int32_t *result);
extern int32_t selftest_fw_revision(int32_t unused_ctx, int32_t unused_value, char direction, int32_t *result);
extern int32_t selftest_api_revision(int32_t unused_ctx, int32_t unused_value, char direction, int32_t *result);
extern int32_t selftest_calibration_revision(uint32_t unused_ctx, uint32_t unused_value, uint32_t direction, uintptr_t result_addr);
extern int32_t test_pattern_enable(int32_t unused_ctx, int32_t value, char direction, int32_t *result);
extern int32_t test_pattern(int32_t unused_ctx, int32_t value, char direction, int32_t *result);

#endif
