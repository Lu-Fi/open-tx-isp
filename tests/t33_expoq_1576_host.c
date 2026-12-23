/* SPDX-License-Identifier: GPL-2.0 */
/*
 * openimp #1576: T33 sensor exposure send point (driver/t32/tx_isp_t33_expoq.h) against the vendor order of
 * tx-isp-t33.ko: ispcore_interrupt_service_routine 0xfea5c runs the AE allocation (lib_tisp_intp_handler,
 * 0xfea94) before it queues fd_work0 (0xff1a4), so the word of the AE interrupt goes out at the frame done of
 * the same interrupt (expo_fs 0), or at the next VIC frame start (expo_fs 1).  Replays interrupt / work orders
 * and checks the send event of every word: the vendor's (late 0) or exactly one late (late counter).
 */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
typedef uint32_t u32;
#include "tx_isp_t33_expoq.h"

static struct t33_expoq q;
static u32 first, sent_at, sent_val;
static bool sent;
static int fails;

static void reset(void)
{
	struct t33_expoq z = { 0 };

	q = z;
	q.seq = 100;	/* any start value */
	sent = false;
}

static void do_send(void)	/* the send work */
{
	u32 v;

	if (t33_expoq_take(&q, &v)) {
		sent = true;
		sent_val = v;
		sent_at = q.seq;
	}
}

static void ev(void) { if (t33_expoq_event(&q)) do_send(); }		/* frame done / frame start */
static void ae(bool same) { first = t33_expoq_first(&q, same); }	/* AE interrupt */
static void alloc(u32 w) { if (t33_expoq_put(&q, w, first)) do_send(); }	/* AE work: allocation */

static void expect(const char *name, u32 at, u32 kicks, u32 late)
{
	bool ok = sent && sent_val == 0x12345 && sent_at == at && q.kicks == kicks && q.late == late;

	printf("%-44s %s (sent %d at %+d, kicks %u late %u)\n", name, ok ? "ok" : "FAIL", sent, (int)(sent_at - 100),
	       q.kicks, q.late);
	if (!ok)
		fails++;
}

int main(void)
{
	/* expo_fs 0, frame done and AE bit in one interrupt (the T33 case of the r1218c traces) */
	reset(); ev(); ae(true); alloc(0x12345); ev();
	expect("fd+ae same isr, work before next fd", 101, 1, 0);
	/* AE interrupt first, frame done before the work finished */
	reset(); ae(false); ev(); alloc(0x12345); ev();
	expect("ae isr, fd, then work", 101, 1, 0);
	/* AE interrupt, work finished before the frame done: the frame done sends */
	reset(); ae(false); alloc(0x12345); ev();
	expect("ae isr, work, fd", 101, 0, 0);
	/* frame done of an earlier interrupt found nothing: not this allocation's event */
	reset(); ev(); ae(false); alloc(0x12345); ev();
	expect("fd, later ae isr, work, fd", 102, 0, 0);
	/* the work misses two events: sent at once, one frame late */
	reset(); ev(); ae(true); ev(); alloc(0x12345); ev();
	expect("fd+ae, fd, work (slow)", 102, 1, 1);
	/* expo_fs 1: the VIC frame start comes after the AE interrupt */
	reset(); ae(false); ev(); alloc(0x12345); ev();
	expect("fs 1: ae, fs, work", 101, 1, 0);
	/* a word pending at the event is sent by it, the empty mark of an old event does not kick a later word */
	reset(); ev(); ae(false); alloc(0x12345); ev(); sent = false; ae(false); alloc(0x12345); ev();
	expect("second word waits for its own event", 103, 0, 0);
	printf("t33_expoq_1576: %s\n", fails ? "FAIL" : "ok");
	return fails != 0;
}
