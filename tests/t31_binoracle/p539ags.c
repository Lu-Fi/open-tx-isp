/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p539ags": tisp_set_sensor_analog_gain_short (driver/t31/tx_isp_tuning.c, extracted)
 * vs the vendor tx-isp-t31.ko 0x4e8d8 (openimp #539).  tisp_log2_fixed_to_fixed and tisp_math_exp2 are recorded
 * calls (not part of this block); so are the sensor's two short analog-gain callbacks (vendor: sensor_ctrl + 104
 * allocator, + 140 setter; the allocator's result block carries the register value as u16 at byte 14).  Our
 * data_b2ee4 / data_b2f08, which reach the sensor through its attribute struct, are replaced by the stand-ins
 * below: the oracle proves the function, not the two accessors. */
#include <stdint.h>
#include <stddef.h>
#define pr_debug(...) do { } while (0)
extern int32_t tisp_log2_fixed_to_fixed(uint32_t input_val, int32_t in_precision, char out_precision);
extern uint32_t tisp_math_exp2(uint32_t val, uint32_t shift, uint32_t base);
extern uint32_t bo_alloc_ags(uint32_t log_gain, void *out);
extern int bo_set_ags(uint32_t value, int flag);
static uint32_t data_b2ee4(uint32_t log_gain, void **sensor_token_out)
{
	uint8_t out[24];
	uint32_t taken = bo_alloc_ags(log_gain, out);

	*sensor_token_out = (void *)(uintptr_t)(out[14] | (uint32_t)out[15] << 8 | 0xa5a50000);
	return taken;
}
static int data_b2f08(uint32_t param, int flag) { return bo_set_ags(param, flag); }
uint32_t bo_fn_alloc, bo_fn_set;	/* vendor sensor_ctrl + 104 / + 140: the two callbacks */
#include "t31_extract.h"
uint32_t bo_set_ag_short(uint32_t gain) { return tisp_set_sensor_analog_gain_short(gain); }
