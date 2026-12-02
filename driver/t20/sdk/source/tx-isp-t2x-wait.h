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

/*
 * openimp #1123 F7: bounded poll with an honest limit.  The #470 loops used
 * 5000 x t2x_wait_us(100); usleep_range(100, 160) plus wake-up latency made
 * that ~0.8-1 s although the log said 500 ms.  Poll until cond() is false or
 * limit_ms of wall time (ktime, also valid with interrupts off) has passed;
 * returns the elapsed ms when the limit hit, else 0.
 */
#include <linux/ktime.h>
#define t2x_poll_while(cond, limit_ms) ({				\
	ktime_t __t0 = ktime_get();					\
	s64 __el = 0;							\
	while (cond) {							\
		__el = ktime_to_ms(ktime_sub(ktime_get(), __t0));	\
		if (__el >= (limit_ms))					\
			break;						\
		t2x_wait_us(100);					\
		__el = 0;						\
	}								\
	(unsigned int)__el;						\
})
#endif
