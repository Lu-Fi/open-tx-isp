/* SPDX-License-Identifier: GPL-2.0 */
/* check_t40_dn_top_fd_1931.sh (openimp #1931): real t40_dn_top_write / t40_top_fd_irq; a frame ends every `period` sleeps. */
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#define module_param(...) struct dummy
#define MODULE_PARM_DESC(...) struct dummy
#define READ_ONCE(x) (*(volatile __typeof__(x) *)&(x))
#define WRITE_ONCE(x, v) (*(volatile __typeof__(x) *)&(x) = (v))
#define smp_wmb() __sync_synchronize()
#define cmpxchg(p, o, n) __sync_val_compare_and_swap(p, o, n)
static uintptr_t isp_ch0_frm_done_storage[3];
static uint32_t top, writes, in_irq, irq_writes, slept, period;
static int system_reg_read(uint32_t r) { return r == 0x40 ? (int)top : 0; }
static int system_reg_write(uint32_t r, uint32_t v)
{
	if (r == 0x40) { top = v; writes++; irq_writes += in_irq; }
	return 0;
}
static void usleep_range(int a, int b);
#include "fn.h"
static void usleep_range(int a, int b)
{
	(void)a; (void)b;
	if (period && ++slept % period == 0) { in_irq = 1; isp_ch0_frm_done_storage[0]++; t40_top_fd_irq(); in_irq = 0; }
	else if (!period) slept++;
}
#define T(c) do { if (!(c)) { printf("FAIL line %d: %s (top %x, %u writes, %u in the handler, slept %u)\n", __LINE__, #c, top, writes, irq_writes, slept); return 1; } } while (0)
#define Z() (writes = irq_writes = slept = 0)
int main(void)
{
	top = 0x7f190005; period = 7;
	Z(); T(!t40_dn_top_write(0x7fd9004d) && top == 0x7fd9004d && writes == 1 && irq_writes == 0 && slept == 0);	/* no stream yet: at once */
	isp_ch0_frm_done_storage[0] = 1;
	Z(); T(!t40_dn_top_write(0x7f190005) && top == 0x7f190005 && writes == 1 && irq_writes == 1 && slept == 7);	/* stream: frame done */
	Z(); T(!t40_dn_top_write(0x7f190005) && writes == 0 && slept == 0);	/* unchanged: no write */
	Z(); in_irq = 1; t40_top_fd_irq(); in_irq = 0; T(writes == 0);	/* one request, one write */
	period = 0;
	Z(); T(!t40_dn_top_write(0x7fd9004d) && top == 0x7fd9004d && writes == 1 && irq_writes == 0 && slept == 100);	/* stream stopped */
	Z(); t40_top_fd_irq(); T(writes == 0);	/* a late frame does not write again */
	period = 7; t40_dn_top_fd = false;
	Z(); T(!t40_dn_top_write(0x7f190005) && writes == 1 && irq_writes == 0);
	printf("t40_dn_top_fd_1931: ok\n");
	return 0;
}
