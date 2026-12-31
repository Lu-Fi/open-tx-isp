/* openimp #2661: private_reset_tx_isp_module of T21, T30 and T31 with the CPM reset register as memory.  Interrupts and
 * sleeps change bits of other blocks in it (low 16 bits, a counter here): none of these changes may get lost, and the
 * ISP bits must go through the values of stock.  Built by check_cpm_change_2661.sh (fn.inc = driver function). */
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
typedef uint32_t u32;
static volatile u32 *reg;
static u32 foreign, seq[8];
static int nseq, irq_off, sleeps, ready_after, bad;
static void others(void) { foreign++; *reg = (*reg & ~0xffffu) | ((*reg + 1) & 0xffffu); }
/* an interrupt right before they go off and right after they come back */
#define local_irq_save(f) do { (f) = 0; others(); irq_off++; } while (0)
#define local_irq_restore(f) do { (void)(f); irq_off--; if (nseq < 8) seq[nseq++] = *reg >> 16; others(); } while (0)
static u32 ack;
static void private_msleep(int ms)
{
	if (ms != 2 || irq_off)
		bad = 1;
	others();
	if (++sleeps == ready_after)
		*reg |= ack;
}
#include "cpm.inc"
#include "fn.inc"

static void run(u32 id, u32 addr, unsigned int bit, int after, int want)
{
	u32 stop = 1u << (bit - 1), rst = 1u << bit, w[3];
	int ret, n;

	reg = (volatile u32 *)(uintptr_t)addr;
	*reg = foreign = nseq = sleeps = bad = 0;
	ack = 1u << (bit - 2); ready_after = after;
	ret = private_reset_tx_isp_module(id);
	w[0] = stop >> 16; w[1] = (rst | ack) >> 16; w[2] = ack >> 16;
	n = want ? 1 : 3;
	if (ret != want || nseq != n || (*reg & 0xffff) != foreign || sleeps != (want ? 500 : after) || irq_off)
		bad = 1;
	for (int i = 0; i < n && i < nseq; i++)
		if (seq[i] != w[i])
			bad = 1;
	if (bad) {
		printf("FAIL id %u: ret %d, %d changes %x %x %x, others %x of %x, %d sleeps\n", id, ret, nseq, seq[0], seq[1],
		       seq[2], *reg & 0xffff, foreign, sleeps);
		_Exit(1);
	}
}
int main(void)
{
	if (mmap((void *)0xb0000000ul, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED)
		return 3;
	run(0, 0xb00000c4u, 22, 3, 0);
	run(0, 0xb00000c4u, 22, 1000, -1);
	return 0;
}
