/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T31 binary oracle, block "bcshtoff": tiziano_bcsh_Toffset_RGBYUV (driver/t31/tx_isp_tuning.c) vs the vendor
 * tx-isp-t31.ko instructions (0x29384; spec: bcshtoff.conf; openimp #2020).  Both sides run their own
 * fix_point_mult2_32 (ours: include/tx_isp_fixpt.h, bit-exact since #710).
 */
#include <stdint.h>
#include <stdbool.h>
#include <linux/types.h>
#include "include/tx_isp_fixpt.h"
#define EINVAL 22
#include "t31_extract.h"

void bo_tiziano_bcsh_Toffset_RGBYUV(int32_t *out, const int32_t *m, const int32_t *in)
{
	tiziano_bcsh_Toffset_RGBYUV(out, m, in);
}
