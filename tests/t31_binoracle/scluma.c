/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "scluma": tisp_ae_g_scene_luma (driver/t31/tx_isp_tuning.c, extracted) vs the stock
 * tx-isp-t31.ko 0x54d34 (openimp #2017).  Spec: scluma.conf. */
#include <stdint.h>
typedef uint32_t u32;
#include "tx_isp_t31_fixvendor.h"
/* as driver/t31/include/tx_isp_fixpt.h */
static inline u32 fix_point_mult2_32(u32 q, u32 a, u32 b) { return t31_vendor_fixmul_u32(q, a, b); }
static inline u32 fix_point_div_32(u32 q, u32 n, u32 d) { return t31_vendor_fixdiv_u32(q, n, d); }
struct ae_point_pos { uint32_t data[2]; } _AePointPos;
struct ae_parameter { uint32_t data[42]; } _ae_parameter;
struct exp_parameter { uint32_t data[11]; } _exp_parameter;
#define EffectFrame _exp_parameter.data[10]		/* set from this word at AE init */
struct { uint32_t w[2]; } sensor_info;
#define tisp_si_width(i) ((i)->w[0])
#define tisp_si_height(i) ((i)->w[1])
uint32_t ev0_cache[10], scene_luma_old[15], scene_luma_wmean, scene_luma_weight;
uint8_t tisp_ae_hist[0x42c];
int tisp_ae_g_luma(uint8_t *out);

#include "t31_extract.h"

int bo_scene_luma(uint32_t *out)
{
	return tisp_ae_g_scene_luma(out);
}
