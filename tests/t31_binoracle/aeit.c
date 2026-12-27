/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "aeit": tisp_set_sensor_integration_time (driver/t31/tx_isp_tuning.c, extracted) vs the stock
 * tx-isp-t31.ko 0x4e640 (openimp #1879): the applied time lands in tisp_ae_ctrls[3], the word every reader uses.
 * Spec: aeit.conf. */
#include <stdint.h>
#include <stddef.h>
#include "tx_isp_t31_fixvendor.h"
typedef uint32_t u32;
#define pr_debug(...) do { } while (0)
static inline u32 fix_point_mult2_32(u32 q, u32 a, u32 b) { return t31_vendor_fixmul_u32(q, a, b); }
static inline u32 fix_point_div_32(u32 q, u32 n, u32 d) { return t31_vendor_fixdiv_u32(q, n, d); }
/* the sensor callbacks (vendor: sensor_ctrl + 112 / + 120; the allocator's result block carries the token at +16).
 * Our data_b2ef4 finds the token itself, so the wrapper hands on the one of the last allocation. */
extern int bo_alloc_it(uint32_t time, void *out);
extern int bo_set_it(uint32_t value, int flag);
static uint32_t token;
static int data_b2eec(uint32_t time, void **sensor_token_out)
{
	uint8_t out[24];
	int taken = bo_alloc_it(time, out);

	token = out[16] | (uint32_t)out[17] << 8;
	*sensor_token_out = NULL;
	return taken;
}
static int data_b2ef4(uint32_t param, int flag) { (void)param; return bo_set_it(token, flag); }
uint32_t bo_sensor_fn[3];	/* vendor sensor_ctrl + 112: the two callbacks */
uint32_t tisp_ae_ctrls[38];
uint32_t ae_freeze, ae_freeze_integration;	/* ours only, off */
struct ae_point_pos { uint32_t data[2]; } _AePointPos;
struct ae_reg { uint32_t data[32]; } _ae_reg;

#include "t31_extract.h"

void bo_set_it_long(uint32_t time)
{
	tisp_set_sensor_integration_time(time);
}
