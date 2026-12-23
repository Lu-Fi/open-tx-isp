/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p1843imp": tisp_ae1_process_impl (driver/t31/tx_isp_tuning.c, extracted, with
 * JZ_Isp_Ae_Dg2reg) vs the vendor tx-isp-t31.ko 0x53324 (openimp #1843).  Its callees tisp_ae1_expt,
 * tisp_set_sensor_integration_time_short and tisp_set_ae1_ag are proven in block p1843ae1 and are recorded calls
 * here (the vendor passes them its pointer tables by value: names only).  The vendor's Tiziano_ae1_fpga (WDR block
 * means, done by tisp_ae1_get_statistics in this driver) is skipped; its scratch counters EffectFrame /
 * EffectCount1 have no reader in AE1 and are not compared. */
#include <stdint.h>
#include <stddef.h>
#include "tx_isp_t31_fixvendor.h"
typedef uint32_t u32;
static inline u32 fix_point_mult2_32(u32 q, u32 a, u32 b) { return t31_vendor_fixmul_u32(q, a, b); }
static inline u32 fix_point_mult3_32(u32 q, u32 a, u32 b, u32 c) { return t31_vendor_fixmul3_u32(q, a, b, c); }
extern int tisp_ae1_expt(void);
extern void tisp_set_sensor_integration_time_short(uint32_t time);
extern void tisp_set_ae1_ag(void);
extern int system_reg_write_ae(int ae_id, uint32_t reg, uint32_t value);
#define AE1_EFFECT_MAX 8
struct ae_point_pos { uint32_t data[2]; } _AePointPos;
struct ae_reg { uint32_t data[32]; } _ae_reg;
struct exp_parameter { uint32_t data[11]; } _exp_parameter;
uint32_t ev1_cache[AE1_EFFECT_MAX + 2], ad1_cache[AE1_EFFECT_MAX + 2];
uint32_t ag1_cache[AE1_EFFECT_MAX + 1], dg1_cache[AE1_EFFECT_MAX + 1];
uint32_t data_a0e08;
#include "t31_extract.h"
int bo_tisp_ae1_process_impl(void) { return tisp_ae1_process_impl(); }
