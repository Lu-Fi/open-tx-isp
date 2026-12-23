/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 sensor exposure hand-over timing (openimp #1576).  The caller holds its spinlock around every call.
 *
 * Vendor tx-isp-t33.ko (md5 3028d4ac): ispcore_interrupt_service_routine (0xfea5c) runs
 * lib_tisp_intp_handler first (call at 0xfea94: the AE callback tisp_ae_interrupt_static ->
 * tisp_normal_ae_interrupt_hist -> tisp_ae_long_ev_alloc -> sensor_set_integration_time queues the packed
 * word, interrupt context), and only then queues fd_work0 on system_wq (queue_work_on at 0xff1a4, work
 * picked at 0xff180).  ispcore_irq_fd_work0 (0x102f40) therefore sends the word allocated at the AE
 * interrupt of the same frame (expo_fs 0).  ispcore_irq_fs_work0 (0x102800, VIC frame start, expo_fs 1)
 * sends whatever is pending at the next frame start after the AE interrupt.
 *
 * Here the allocation runs in a work after the interrupt, so the frame done (or frame start) can find
 * nothing pending although the vendor would send at that event.  Each send event gets a sequence number;
 * an event that found nothing is remembered, and the allocation sends at once when such an event came at
 * or after its AE interrupt (frame done of the same interrupt counts, the vendor handles AE first).
 */
#ifndef TX_ISP_T33_EXPOQ_H
#define TX_ISP_T33_EXPOQ_H

struct t33_expoq {
	u32 val;		/* packed it | again << 16 */
	bool pend;		/* val waits for the next send event */
	u32 seq;		/* send events (frame done for expo_fs 0, frame start for expo_fs 1) */
	u32 empty;		/* seq of the last event that found nothing pending */
	bool empty_ok;		/* empty is valid and not served yet */
	u32 kicks, late;	/* words sent from the allocation / sent after one more event than the vendor */
};

/* a send event (interrupt context); true: send the pending word now */
static inline bool t33_expoq_event(struct t33_expoq *q)
{
	q->seq++;
	if (q->pend)
		return true;
	q->empty = q->seq;
	q->empty_ok = true;
	return false;
}

/*
 * At the AE interrupt: the first send event that belongs to this allocation.  same_isr: a frame done of
 * the same interrupt, handled before the AE bit (only for expo_fs 0; the frame start is a VIC interrupt).
 */
static inline u32 t33_expoq_first(const struct t33_expoq *q, bool same_isr)
{
	return same_isr ? q->seq : q->seq + 1;
}

/* the allocation queued packed; true: send now (an event of this allocation found nothing pending) */
static inline bool t33_expoq_put(struct t33_expoq *q, u32 packed, u32 first)
{
	q->val = packed;
	q->pend = true;
	if (!q->empty_ok || (int)(q->empty - first) < 0)
		return false;
	q->empty_ok = false;
	q->kicks++;
	if ((int)(q->seq - first) > 0)
		q->late++;	/* a later event passed as well: one frame behind the vendor */
	return true;
}

/* the send work: true with *v when a word is pending */
static inline bool t33_expoq_take(struct t33_expoq *q, u32 *v)
{
	bool p = q->pend;

	*v = q->val;
	q->pend = false;
	return p;
}

#endif
