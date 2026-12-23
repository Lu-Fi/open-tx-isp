/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-event": the event queue of the vendor tx-isp-t32.ko (tisp_event_init 0x28cf0,
 * tisp_event_push 0x28dec, tisp_event_work_empty 0x28f50, tisp_event_exit 0x28fe0, tisp_event_process 0x2900c) vs
 * driver/t32/tx_isp_t32_event.h with the vendor calling convention (openimp #539).
 * The vendor keeps a channel in 3872 bytes of tevent_info (completion 16 B, 80 nodes, busy and free list); ours has
 * the nodes and lists in struct t32_event_q, so the queue memory is not compared byte by byte: the queue lives across
 * the cases (no GLOBAL resets it) and is compared through the return values, the OS call sequence and the
 * handler arguments.  The completion / lock addresses the ops hand to the OS are tokens (PTRSYM): tevent_info + ch *
 * 3872 and event_slock, as the vendor passes them.  The counters event_empty / event_busy are compared as globals.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_event.h"

extern void private_spin_lock_init(void *lock);
extern void __init_waitqueue_head(void *wq, const char *name, void *key);
extern void __private_spin_lock_irqsave(void *lock, unsigned long *flags);
extern void private_spin_unlock_irqrestore(void *lock, unsigned long flags);
extern void private_complete(void *c);
extern long private_wait_for_completion_timeout(void *c, u32 timeout);
extern int isp_printf(int level, const char *fmt, const char *fn, int line);

#define BO_CHAN_BYTES 3872			/* the vendor's channel block */
uint8_t tevent_info[T32_EV_CHANS * BO_CHAN_BYTES] = { 0 };	/* only its addresses are used (completion per channel) */
u32 event_slock = 0;
u32 event_empty[T32_EV_CHANS] = { 0 };
u32 event_busy[T32_EV_CHANS] = { 0 };
static struct t32_event_q bo_q;
static struct t32_event_ops bo_ops;

static void op_lock_init(void) { private_spin_lock_init(&event_slock); }
static void op_lock(unsigned long *flags) { __private_spin_lock_irqsave(&event_slock, flags); }
static void op_unlock(unsigned long flags) { private_spin_unlock_irqrestore(&event_slock, flags); }
static void op_comp_init(u32 ch)
{
	uint8_t *c = tevent_info + ch * BO_CHAN_BYTES;

	c[0] = c[1] = c[2] = c[3] = 0;		/* done = 0 */
	__init_waitqueue_head(c + 4, 0, 0);
}
static void op_complete(u32 ch) { private_complete(tevent_info + ch * BO_CHAN_BYTES); }
static long op_wait(u32 ch, u32 t) { return private_wait_for_completion_timeout(tevent_info + ch * BO_CHAN_BYTES, t); }
static void op_print(void) { isp_printf(2, "", "", 107); }

/* filled at run time (no data relocations); the counters travel through the vendor's globals */
static struct t32_event_q *setup(void)
{
	u32 i;

	bo_ops.lock_init = op_lock_init;
	bo_ops.lock = op_lock;
	bo_ops.unlock = op_unlock;
	bo_ops.completion_init = op_comp_init;
	bo_ops.complete = op_complete;
	bo_ops.wait = op_wait;
	bo_ops.print_restart = op_print;
	bo_q.ops = &bo_ops;
	for (i = 0; i < T32_EV_CHANS; i++) {
		bo_q.process_empty[i] = event_empty[i];
		bo_q.push_full[i] = event_busy[i];
	}
	return &bo_q;
}

static int finish(int r)
{
	u32 i;

	for (i = 0; i < T32_EV_CHANS; i++) {
		event_empty[i] = bo_q.process_empty[i];
		event_busy[i] = bo_q.push_full[i];
	}
	return r;
}

int bo_tisp_event_init(u32 ch) { return finish(t32_event_init(setup(), ch)); }
int bo_tisp_event_push(u32 ch, uint8_t *ev) { return finish(t32_event_push(setup(), ch, (const struct t32_event *)ev)); }
int bo_tisp_event_work_empty(u32 ch) { return finish(t32_event_work_empty(setup(), ch)); }
int bo_tisp_event_exit(u32 ch) { return finish(t32_event_exit(setup(), ch)); }
int bo_tisp_event_process(u32 ch) { return finish(t32_event_process(setup(), ch)); }

/*
 * Handler convention: the vendor calls h(ch, u64, u64, u64, u64) (o32: $a1 is the alignment hole, the four pairs go
 * to $a2:$a3 and sp + 16 .. 36); the driver's t32_ev_handler takes the same eight words as nine u32 arguments.  One
 * trampoline per event type forwards our call in the vendor's form, so both sides hand the recorded handler the
 * same words in the same places.
 */
typedef int (*bo_vh)(u32 ch, uint64_t a, uint64_t b, uint64_t c, uint64_t d);
static u32 bo_fn[T32_EV_CHANS * T32_EV_TYPES];

#define P64(lo, hi) ((uint64_t)(lo) | (uint64_t)(hi) << 32)
#define TR(t) \
static int tr##t(u32 ch, u32 a0, u32 a1, u32 a2, u32 a3, u32 a4, u32 a5, u32 a6, u32 a7) \
{ \
	return ((bo_vh)(uintptr_t)bo_fn[ch * T32_EV_TYPES + t])(ch, P64(a0, a1), P64(a2, a3), P64(a4, a5), P64(a6, a7)); \
}
TR(0) TR(1) TR(2) TR(3) TR(4) TR(5) TR(6) TR(7) TR(8) TR(9) TR(10) TR(11) TR(12) TR(13) TR(14) TR(15) TR(16) TR(17)

/* the driver fills its handler table directly (no set_cb function): harness only, listed in STUBS */
int bo_tisp_event_set_cb(u32 ch, u32 type, u32 fn)
{
	t32_ev_handler tr[T32_EV_TYPES];

	tr[0] = tr0; tr[1] = tr1; tr[2] = tr2; tr[3] = tr3; tr[4] = tr4; tr[5] = tr5; tr[6] = tr6; tr[7] = tr7;
	tr[8] = tr8; tr[9] = tr9; tr[10] = tr10; tr[11] = tr11; tr[12] = tr12; tr[13] = tr13; tr[14] = tr14;
	tr[15] = tr15; tr[16] = tr16; tr[17] = tr17;
	bo_fn[ch * T32_EV_TYPES + type] = fn;
	bo_q.handler[ch * T32_EV_TYPES + type] = fn ? tr[type] : NULL;
	return 0;
}
