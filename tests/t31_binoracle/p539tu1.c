/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p539tu1": tisp_hv_flip_enable, tiziano_s_awb_start and tisp_get_blc_attr
 * (driver/t31/tx_isp_tuning.c, extracted) vs the vendor tx-isp-t31.ko (openimp #539).
 * tparams_night / tparams_active stay NULL: the vendor keeps one parameter block (tparams_day), the extra
 * blocks are this driver's day/night banks. */
#include <stdint.h>
#include <stddef.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define pr_debug(...) do { } while (0)
void *memcpy(void *d, const void *s, size_t n);
extern void system_reg_write(u32 reg, u32 val);
extern u32 system_reg_read(u32 reg);
extern int Tiziano_awb_set_gain(void *mf_para, uint32_t point_pos, const uint32_t *gain_base);
uint32_t msca_dmaout_arb;
void *tparams_day, *tparams_night, *tparams_active;
uint32_t _AwbPointPos[2];
uint8_t _awb_mf_para[0x18];
uint32_t _wb_static[2];
#include "t31_extract.h"
void bo_tisp_hv_flip_enable(u32 mask) { tisp_hv_flip_enable((u8)mask); }
int bo_tiziano_s_awb_start(u32 g0, u32 g1) { return tiziano_s_awb_start(g0, g1); }
int bo_tisp_get_blc_attr(u32 *out) { return tisp_get_blc_attr(out); }
