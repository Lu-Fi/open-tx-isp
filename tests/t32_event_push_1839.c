// SPDX-License-Identifier: GPL-2.0
/*
 * openimp #1839 host guard: t32_event_push on a channel that t32_event_init
 * never set up (blk_q is kzalloc'd and only channel 0 initialised,
 * tx_isp_t32_blkirq.c) returns 0 without a store, a complete() or a counter
 * change, as the vendor tisp_event_push (tx-isp-t32.ko 0x28e7c: beqz on the
 * node pointer, s0 = 0); the channel memory stays all zero and the lock is
 * released.  An initialised channel still queues.  check_t32_event_push_1839.sh
 * also runs it on a copy without the NULL test: it must fail (crash or check).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include "tx_isp_t32_event.h"

static int locks, completes;
static void lk_init(void) { }
static void lk(unsigned long *f) { *f = 0; locks++; }
static void ulk(unsigned long f) { (void)f; locks--; }
static void cinit(u32 ch) { (void)ch; }
static void cpl(u32 ch) { (void)ch; completes++; }
static long wt(u32 ch, u32 t) { (void)ch; (void)t; return 0; }
static void pr(void) { }
static const struct t32_event_ops ops = { lk_init, lk, ulk, cinit, cpl, wt, pr };

/* the old code dereferences NULL: report it as a failure without a core dump */
static void segv(int sig)
{
	(void)sig;
	(void)!write(1, "t32_event_push_1839: FAIL (NULL dereference)\n", 45);
	_exit(1);
}

int main(void)
{
	static struct t32_event_q q, z;
	struct t32_event ev;
	unsigned int ch, bad = 0;

	signal(SIGSEGV, segv);

	memset(&ev, 0, sizeof(ev));
	ev.type = 3;
	q.ops = &ops;
	t32_event_init(&q, 0);
	for (ch = 1; ch < T32_EV_CHANS; ch++) {
		if (t32_event_push(&q, ch, &ev) != 0 || completes || locks ||
		    memcmp(&q.ch[ch], &z.ch[ch], sizeof(q.ch[ch])) || q.push_full[ch])
			bad++;
	}
	if (t32_event_push(&q, 0, &ev) != 0 || completes != 1 || locks || q.ch[0].busy.next == &q.ch[0].busy)
		bad++;
	if (bad) {
		printf("t32_event_push_1839: FAIL (%u)\n", bad);
		return 1;
	}
	printf("t32_event_push_1839: PASS\n");
	return 0;
}
