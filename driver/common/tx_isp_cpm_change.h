/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __TX_ISP_CPM_CHANGE_H__
#define __TX_ISP_CPM_CHANGE_H__

#include <linux/irqflags.h>
#include <linux/types.h>

/*
 * One change of a CPM reset register (SRBC) with the interrupts off (openimp
 * #2661). The USB PHY and VPU drivers change their bits in the same register:
 * a switch between the read and the write would put their old value back. The
 * kernel has no lock for it. Stock: a plain read, change, write, same values.
 */
static inline void tx_isp_cpm_change(volatile u32 *reg, u32 clear, u32 set)
{
	unsigned long flags;

	local_irq_save(flags);
	*reg = (*reg & ~clear) | set;
	local_irq_restore(flags);
}

#endif
