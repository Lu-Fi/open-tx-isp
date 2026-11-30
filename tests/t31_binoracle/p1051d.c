/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p1051d": tisp_awb_set_frz / tisp_s_wb_frz (driver/t31/tx_isp_tuning.c, extracted) vs the vendor
 * module (openimp #1051).  The vendor takes the freeze flag BY VALUE (`andi a0, 0xff`), ours by pointer: the wrapper passes
 * the address of a byte.  The vendor functions are void (stale $v0), so only the state is compared. */
#include <stdint.h>
#define EINVAL 22
uint8_t awb_frz;
#include "t31_extract.h"
void bo_tisp_awb_set_frz(uint32_t v) { uint8_t b = (uint8_t)v; tisp_awb_set_frz(&b); }
void bo_tisp_s_wb_frz(uint32_t v) { uint8_t b = (uint8_t)v; tisp_s_wb_frz(&b); }
