/*
 * stats_guard=1 (openimp #1083, diagnostic, default 0): one page with a pattern in front of and behind each of the five
 * ISP statistics DMA buffers. The words next to the buffer are compared in the AE histogram interrupt, both pages once
 * a second. The first changed word of a check is logged with address, value and buffer, then the page is refilled.
 * All reads and writes go through KSEG1: the engines write DRAM behind the cache.
 */
#ifndef TX_ISP_T21_STATS_GUARD_H
#define TX_ISP_T21_STATS_GUARD_H

#define T21_SG_PAGE	0x1000u
#define T21_SG_WORDS	(T21_SG_PAGE / 4)
#define T21_SG_NEAR	16u	/* words next to the buffer, checked in the interrupt */
#define T21_SG_PAT(i)	(0x5a6b0000u | (i))
#define T21_SG_REPORTS	32u

struct t21_stats_guard {
	volatile uint32_t *buf;	/* uncached view of the statistics buffer */
	uint32_t size;
};

static struct t21_stats_guard t21_sg[5];
static unsigned int t21_sg_hits;
static unsigned int t21_sg_checks;

static volatile uint32_t *t21_sg_page(const struct t21_stats_guard *g, int behind)
{
	return behind ? g->buf + g->size / 4 : g->buf - T21_SG_WORDS;
}

static void t21_sg_fill(const struct t21_stats_guard *g, int behind)
{
	volatile uint32_t *p = t21_sg_page(g, behind);
	uint32_t i;

	for (i = 0; i < T21_SG_WORDS; i++)
		p[i] = T21_SG_PAT(i);
}

/* mem: size + 2 pages, uncached, no dirty cache lines left. Returns nothing the hardware sees: the caller uses mem + 1 page. */
static void t21_sg_arm(unsigned int index, volatile uint32_t *mem, uint32_t size)
{
	struct t21_stats_guard *g = &t21_sg[index];

	g->size = size;
	g->buf = mem + T21_SG_WORDS;
	t21_sg_fill(g, 0);
	t21_sg_fill(g, 1);
}

static void t21_sg_check_page(unsigned int index, int behind, uint32_t from, uint32_t to, const char *who)
{
	struct t21_stats_guard *g = &t21_sg[index];
	volatile uint32_t *p = t21_sg_page(g, behind);
	uint32_t i, n = 0, first = 0, last = 0, val = 0;

	for (i = from; i < to; i++) {
		uint32_t v = p[i];

		if (v == T21_SG_PAT(i))
			continue;
		if (!n++) {
			first = i;
			val = v;
		}
		last = i;
	}
	if (!n)
		return;
	if (t21_sg_hits++ < T21_SG_REPORTS)
		pr_err("tx-isp-t21: STATS GUARD hit buf%u [%p+0x%x] %s, word %p (page offset 0x%x) = %08x, next %08x, %u words to 0x%x, by %s\n",
		       index + 1, (void *)g->buf, g->size, behind ? "behind" : "in front", (void *)(p + first), first * 4, val,
		       first + 1 < T21_SG_WORDS ? p[first + 1] : 0, n, last * 4, who);
	t21_sg_fill(g, behind);
}

/* full = both pages, else only the words that touch the buffer */
static void t21_sg_check(int full, const char *who)
{
	unsigned int i;

	t21_sg_checks++;
	for (i = 0; i < ARRAY_SIZE(t21_sg); i++) {
		if (!t21_sg[i].buf)
			continue;
		t21_sg_check_page(i, 0, full ? 0 : T21_SG_WORDS - T21_SG_NEAR, T21_SG_WORDS, who);
		t21_sg_check_page(i, 1, 0, full ? T21_SG_WORDS : T21_SG_NEAR, who);
	}
}
#endif
