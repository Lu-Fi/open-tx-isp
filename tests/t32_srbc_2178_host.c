/*
 * Host model of the T32/T33 ISP soft reset (openimp #2178).  check_t32_srbc_2178.sh pastes the driver bodies of
 * t32_srbc_wait, t32_srbc_reset_pulse and t32_isp_soft_reset (SRBC_BODIES) and builds with and without TX_ISP_T33.
 * The reference is the vendor private_reset_tx_isp_module transcribed below (T33 ko 0x16468-0x1658c, T32 ko
 * 0x177cc-0x1783c); traces of SRBC writes and waits must be identical for every ack delay and zeratul_open.
 */
#include <stdio.h>
#include <string.h>
typedef unsigned int u32;
#define __iomem
#define CKSEG1ADDR(a) ((unsigned long)&srbc_reg + 0 * (a))
#define pr_info(...) ((void)0)
#define pr_warn(...) ((void)0)
static u32 srbc_reg;
static int srbc_debug, zeratul_open, ack_after, polls;
static char tr[4096]; static int ntr;
static void ev(const char *f, u32 v) { ntr += snprintf(tr + ntr, sizeof(tr) - ntr > 0 ? sizeof(tr) - ntr : 0, f, v); }
/* bit 20 (stop ack) reads as 1 once bit 21 was polled ack_after times; ack_after < 0: never */
static int locked, rmw, plain;	/* openimp #2635: the driver changes SRBC only with the interrupts off, read and write */
#define DEFINE_SPINLOCK(l) int l
#define spin_lock_irqsave(l, f) ((void)(l), (f) = 0, locked++, rmw = 0)
#define spin_unlock_irqrestore(l, f) ((void)(l), (void)(f), locked--)
static u32 readl(const void *a)
{
	(void)a;
	rmw = locked;
	if (srbc_reg & (1u << 21)) {
		if (ack_after >= 0 && polls++ >= ack_after)
			return srbc_reg | (1u << 20);
	}
	return srbc_reg;
}
static void writel(u32 v, void *a) { (void)a; plain += !locked || !rmw; ev("W%x ", v); srbc_reg = v & ~(1u << 20); polls = 0; }
static void msleep(u32 ms) { ev("M%u ", ms); }
static void udelay(u32 us) { ev("U%u ", us); }
static void t32_srbc_dump(const char *t) { (void)t; }
SRBC_BODIES
/* vendor transcription */
static void v_wait(void) { if (zeratul_open) udelay(1000); else msleep(2); }	/* 0x164c8 beqzl: 2 ms / 1000 us */
static int vendor_reset(void)
{
	void *a = (void *)CKSEG1ADDR(0x100000c4);
	int s1;

	writel(readl(a) | 0x200000, a);			/* 0x16468-0x16478 */
	for (s1 = 500; s1; s1--) {			/* 0x16484 li s1,500 */
		if (readl(a) & 0x100000)		/* 0x164b4-0x164bc */
			goto ack;
		v_wait();
	}
	return -1;					/* 0x164ec */
ack:
#ifdef TX_ISP_T33
	writel(readl(a) | 0x400000, a);			/* 0x164f8-0x16504 */
	v_wait();
	writel(readl(a) & 0xffbfffff, a);		/* 0x16538-0x16548 */
	v_wait();
	writel(readl(a) & 0xffdfffff, a);		/* 0x1657c-0x1658c */
#else
	writel((readl(a) & 0xffdfffff) | 0x400000, a);	/* T32 0x17810-0x17828 */
	writel(readl(a) & 0xffbfffff, a);		/* T32 0x1782c-0x1783c */
#endif
	return 0;
}
int main(void)
{
	static const int acks[] = { 0, 1, 2, 7, 100, 498, 499 };
	static const u32 pre[] = { 0, 0x80000001u, 0x400000 };
	char ref[4096];
	int fails = 0, z, i, p;

	for (z = 0; z < 2; z++)
		for (i = 0; i < (int)(sizeof(acks) / sizeof(acks[0])); i++)
			for (p = 0; p < 3; p++) {
				zeratul_open = z; ack_after = acks[i];
				srbc_reg = pre[p]; polls = 0; ntr = 0; tr[0] = 0;
				vendor_reset();
				strcpy(ref, tr);
				srbc_reg = pre[p]; polls = 0; ntr = 0; tr[0] = 0;
				plain = 0; t32_isp_soft_reset();
				if (plain || locked) { printf("FAIL: %d SRBC changes with the interrupts on\n", plain); fails++; }
				if (strcmp(ref, tr)) {
					printf("FAIL: z %d ack %d pre %#x\n vendor %.200s\n driver %.200s\n", z, acks[i], pre[p], ref, tr);
					fails++;
				}
			}
	/* no ack: the driver must at least match the vendor's 500 polls before its own recovery */
	for (z = 0; z < 2; z++) {
		zeratul_open = z; ack_after = -1;
		srbc_reg = 0; ntr = 0; vendor_reset(); strcpy(ref, tr);
		srbc_reg = 0; ntr = 0; t32_isp_soft_reset();
		if (strncmp(ref, tr, strlen(ref))) {
			printf("FAIL: no-ack prefix z %d\n", z);
			fails++;
		}
	}
	printf("%s: %d fails\n", fails ? "FAIL" : "ok", fails);
	return fails != 0;
}
