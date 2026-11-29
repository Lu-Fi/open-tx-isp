/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T32 offline LDC job guards (openimp #978, beyond vendor, approved by the user 2026-11-29).
 * Pure helpers, no kernel calls, so the host test tests/t32_ldc_guard_host.c can drive them.
 *
 *  d) t32_ldc_blk_ok: the parameter block (past the 20 byte header in ldc_param) must have width, height and
 *     both strides non-zero (words +12, +16, +20, +24); the vendor default block of PRJ007 is all zero and
 *     would program a 0x0 job.  Checked before the first register write.
 *  c) t32_ldc_gate / t32_ldc_account: after T32_LDC_TIMEOUT_MAX consecutive done timeouts the ioctl returns
 *     -ETIMEDOUT at once (no further 1000 jiffy wait) until a job completes or the channel is reopened.
 */
#ifndef TX_ISP_T32_LDCGUARD_H
#define TX_ISP_T32_LDCGUARD_H

#define T32_LDC_TIMEOUT_MAX	3

static inline int t32_ldc_blk_ok(const u8 *p)
{
	const u32 *w = (const u32 *)(const void *)p;

	return w[3] && w[4] && w[5] && w[6];
}

/* 0 = run the job, else the errno to return without touching the hardware */
static inline int t32_ldc_gate(u32 consecutive_timeouts)
{
	return consecutive_timeouts >= T32_LDC_TIMEOUT_MAX ? -ETIMEDOUT : 0;
}

/* after the wait: done = completion arrived; returns the new consecutive-timeout count */
static inline u32 t32_ldc_account(u32 consecutive_timeouts, int done)
{
	return done ? 0 : consecutive_timeouts + 1;
}

#endif
