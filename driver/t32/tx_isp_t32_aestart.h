/* SPDX-License-Identifier: GPL-2.0 */
#ifndef TX_ISP_T32_AESTART_H
#define TX_ISP_T32_AESTART_H

/*
 * openimp #2591 / #2593: the first AE runs of a kept exposure (../common/tx_isp_ae_start.h), long AE of the first sensor.
 * R + 624 = longest integration time, X = EV in Q sh.
 */
#include "../common/tx_isp_ae_start.h"
#include "tx_isp_t32_stats.h"

#define T32_AES_CLIP	160U	/* mean (8 bit) of a clipped picture */
static struct tx_isp_ae_start t32_aes;
static unsigned int t32_aes_wait;	/* runs until a new exposure shows in the statistics */

static inline int t32_ae_start(u32 ch, const u8 *R, u32 sh, t32_u64 X, u32 mean, u32 target, u32 *num, u32 *den)
{
	if (ch)
		return TX_ISP_AES_LAW;
	return tx_isp_ae_start_step(&t32_aes, mean, target, T32_AES_CLIP, X >= (t32_u64)t32_ld32(R, 624) << (sh & 31),
				    t32_aes_wait, num, den);
}
#define T32_AE_START t32_ae_start

#endif /* TX_ISP_T32_AESTART_H */
