/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T31 binary oracle, block "bcshtoff": tiziano_bcsh_Toffset_RGBYUV (driver/t31/tx_isp_tuning.c) vs the vendor
 * tx-isp-t31.ko instructions (0x29384; spec: bcshtoff.conf; openimp #2020).  Both sides run their own
 * fix_point_mult2_32 (ours: tx_isp_t31_fixvendor.h, bit-exact since #710).
 */
#include <stdint.h>
#include "tx_isp_t31_fixvendor.h"
typedef uint32_t u32;
/* as driver/t31/include/tx_isp_fixpt.h */
static inline u32 fix_point_mult2_32(u32 q, u32 a, u32 b) { return t31_vendor_fixmul_u32(q, a, b); }
#define EINVAL 22
#include "t31_extract.h"

void bo_tiziano_bcsh_Toffset_RGBYUV(int32_t *out, const int32_t *m, const int32_t *in)
{
	tiziano_bcsh_Toffset_RGBYUV(out, m, in);
}
