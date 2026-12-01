/* SPDX-License-Identifier: GPL-2.0 */
#ifndef TX_ISP_T2X_WAIT_H
#define TX_ISP_T2X_WAIT_H
/*
 * openimp #1098 (P5, beyond vendor, user OK 2026-12-01): the SDK busy-waits
 * with udelay()/mdelay() on control paths (stream-on/off) that run in
 * process context.  Sleep there instead; keep the spin where the caller
 * holds a spinlock or has interrupts off.  CONFIG_PREEMPT=y on T10/T20, so
 * in_atomic() sees spinlocks.
 */
#include <linux/delay.h>
#include <linux/hardirq.h>
#include <linux/irqflags.h>

static inline int t2x_may_sleep(void)
{
	return !in_atomic() && !irqs_disabled();
}

static inline void t2x_wait_us(unsigned int us)
{
	if (t2x_may_sleep())
		usleep_range(us, us + us / 2 + 10);
	else
		udelay(us);
}

static inline void t2x_wait_ms(unsigned int ms)
{
	if (t2x_may_sleep())
		usleep_range(ms * 1000, ms * 1000 + 500);
	else
		mdelay(ms);
}
#endif
