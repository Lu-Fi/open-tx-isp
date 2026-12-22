/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-awbs": tisp_awb_sat_weight (0x3d6f4) of the vendor tx-isp-t32.ko (T32_OEM_KO) vs
 * t32_awb_sat_weight of driver/t32/tx_isp_t32_awb.h (openimp #1592).  Vendor convention: a0 = channel, the
 * parameter section is *(awb_info[ch] + 0); a1 / a2 / a3 = stat a / limit / stat b, stack: ref, weight (out), gain[2].
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_awb.h"

void *awb_info[4];

void bo_tisp_awb_sat_weight(u32 ch, const u32 *stat_a, const u32 *limit, const u32 *stat_b, const u32 *ref,
			    u32 *weight, const u32 *gain)
{
	u32 p;

	memcpy(&p, awb_info[ch], 4);
	t32_awb_sat_weight((const struct t32_awb_par *)(uintptr_t)p, stat_a, limit, stat_b, ref, weight, gain);
}
