#!/usr/bin/env python3
# t30_frame_queue_2061_host.py   (Lu-Fi/openimp #2061, beyond vendor)
# T30 frame channel queue, real function texts on the host: a STREAMOFF or a REQBUFS(0) or a second DQBUF that runs between the wait and
# the dequeue of DQBUF (hook in the lock stubs) must not make it take the list head or a freed buffer; REQBUFS frees a partial
# allocation; STREAMON hands every buffer back when the source refuses one; the ioctls that change the queue run under
# qlock and DQBUF waits without it; the node is registered after its channel is set up.
import sys
from t30_host_model import F30, KSTUB, fn, main

NAMES = ("tx_isp_t30_frame_fill_v4l2_buffer", "tx_isp_t30_frame_queue_free", "tx_isp_t30_frame_queue_alloc", "tx_isp_t30_frame_reqbufs",
	"tx_isp_t30_frame_enqueue", "tx_isp_t30_frame_dqbuf", "tx_isp_t30_frame_queue_cancel", "tx_isp_t30_frame_streamon", "tx_isp_t30_frame_streamoff", "tx_isp_t30_frame_locked")
SRC = KSTUB + r"""
#undef list_for_each_entry
#define list_for_each_entry(p, h, m) for (p = list_entry((h)->next, __typeof__(*p), m); &p->m != (h) && ++steps < 1000; p = list_entry(p->m.next, __typeof__(*p), m))
static int steps;
typedef struct { int held; } spinlock_t; struct mutex { int held; }; typedef int wait_queue_head_t;
enum v4l2_buf_type { CAP = 1 }; enum v4l2_memory { UP = 2 };
#define V4L2_BUF_FLAG_MAPPED 1
#define V4L2_BUF_FLAG_QUEUED 2
#define V4L2_BUF_FLAG_DONE 4
#define V4L2_BUF_FLAG_ERROR 0x40
#define V4L2_BUF_FLAG_PREPARED 0x400
#define V4L2_BUF_FLAG_TIMESTAMP_MASK 0xe000
struct v4l2_buffer { u32 index, type, bytesused, flags, field; struct { long tv_sec, tv_usec; } timestamp; int timecode; u32 sequence, memory; union { u32 offset; unsigned long userptr; } m; u32 length, reserved2, reserved; };
struct v4l2_requestbuffers { u32 count, type, memory; };
struct pix { u32 width, height, w2[3], sizeimage, w6[2]; };	/* 32 bytes like v4l2_pix_format */
 struct v4l2_format { u32 type; union { struct pix pix; u8 raw[200]; } fmt; };
enum { TX_ISP_T30_FS_DEQUEUED, TX_ISP_T30_FS_PREPARED, TX_ISP_T30_FS_QUEUED, TX_ISP_T30_FS_ACTIVE, TX_ISP_T30_FS_DONE, TX_ISP_T30_FS_ERROR };
enum { TX_ISP_T30_MODULE_INIT = 3, TX_ISP_T30_MODULE_RUNNING };
enum { TX_ISP_T30_FRAME_EVENT_SET_BANKS = 1, TX_ISP_FRAME_EVENT_QUEUE_BUFFER, TX_ISP_FRAME_EVENT_STREAM_ON, TX_ISP_FRAME_EVENT_STREAM_OFF, TX_ISP_T30_FRAME_EVENT_FREE_BUFFER };
struct tx_isp_t30_fs_queue;
struct tx_isp_t30_fs_buffer { struct v4l2_buffer v4l2_buf; struct tx_isp_t30_fs_queue *queue; struct list_head queued_entry, done_entry; int state; };
struct tx_isp_t30_frame_buffer { struct list_head entry; u32 addr; };
struct tx_isp_t30_frame_video_buffer { struct tx_isp_t30_fs_buffer vb; struct tx_isp_t30_frame_buffer buffer; };
struct tx_isp_t30_fs_queue { enum v4l2_buf_type type; struct mutex mlock; u32 buf_struct_size, timestamp_type; enum v4l2_memory memory; struct v4l2_format format;
	struct tx_isp_t30_fs_buffer *bufs[64]; u32 num_buffers; struct list_head queued_list; u32 queued_count; struct list_head done_list; spinlock_t done_lock; u32 done_count; wait_queue_head_t done_wq; u32 streaming:1; };
struct tx_isp_t30_frame_channel { struct tx_isp_t30_fs_queue queue; struct { u32 type; struct pix pix; } fmt; void *pad; int index, state; struct mutex qlock; };
static struct tx_isp_t30_frame_channel ch;
static int allocs, alloc_fail = -1, frees, waits, refuse_at = -1, qn, on_rc, bad_wait, bad_lock, fifo, linked[8], twice;
static void (*hook)(void);
static void *pool[256]; static int np;
static void *kzalloc(size_t n, int g) { if (allocs == alloc_fail) return NULL; allocs++; return pool[np++] = calloc(1, n); }
static void kfree(void *p) { if (!p) return; frees++; memset(p, 0xa5, sizeof(struct tx_isp_t30_frame_video_buffer)); }	/* poisoned, not reused */
static void run_hook(void) { void (*h)(void) = hook; hook = NULL; if (h) h(); }
static void mutex_lock(struct mutex *m) { if (m == &ch.qlock) run_hook(); if (m->held++) { puts("double lock"); exit(9); } }
static void mutex_unlock(struct mutex *m) { if (--m->held) { puts("unlock without lock"); exit(9); } }
#define spin_lock_irqsave(l, f) do { (f) = 0; if (!ch.qlock.held) run_hook(); (l)->held++; } while (0)
#define spin_unlock_irqrestore(l, f) ((l)->held--)
#define wake_up_all(q) ((void)0)
#define min_t(t, a, b) ((t)(a) < (t)(b) ? (t)(a) : (t)(b))
#define wait_event_interruptible(q, c) ({ if (ch.qlock.held) bad_wait++; int r_ = 0; if (!(c)) { if (++waits > 50) { puts("no wake-up"); exit(9); } run_hook(); if (!(c)) r_ = -ERESTARTSYS; } r_; })
#define copy_from_user(d, s, n) (memcpy(d, s, n), 0)
#define copy_to_user(d, s, n) (memcpy(d, s, n), 0)
static int tx_isp_send_event_to_remote(void *pad, int ev, void *d)
{
	struct tx_isp_t30_frame_buffer *b = d;
	if (ev == TX_ISP_FRAME_EVENT_QUEUE_BUFFER) { if (qn++ == refuse_at) return -5; if (linked[b->addr]++) twice++; fifo++; return 0; }
	if (ev == TX_ISP_T30_FRAME_EVENT_FREE_BUFFER) { fifo = 0; memset(linked, 0, sizeof(linked)); }
	if (ev == TX_ISP_FRAME_EVENT_STREAM_OFF) { fifo = 0; memset(linked, 0, sizeof(linked)); }
	return ev == TX_ISP_FRAME_EVENT_STREAM_ON ? on_rc : 0;
}
@@
static u32 type = 1;
static void queue_all(void) { for (u32 i = 0; i < ch.queue.num_buffers; i++) { struct tx_isp_t30_fs_buffer *v = ch.queue.bufs[i]; ((struct tx_isp_t30_frame_video_buffer *)v)->buffer.addr = i; v->state = TX_ISP_T30_FS_QUEUED; list_add_tail(&v->queued_entry, &ch.queue.queued_list); } }
static void done(int i) { struct tx_isp_t30_fs_buffer *v = ch.queue.bufs[i]; v->state = TX_ISP_T30_FS_DONE; v->v4l2_buf.sequence = 70 + i; list_del(&v->queued_entry); list_add_tail(&v->done_entry, &ch.queue.done_list); ch.queue.done_count++; }
static void off(void) { tx_isp_t30_frame_queue_cancel(&ch); ch.state = TX_ISP_T30_MODULE_INIT; }
static void off_free(void) { struct v4l2_requestbuffers z = { 0, 1, 2 }; off(); tx_isp_t30_frame_reqbufs(&ch, (unsigned long)&z); }
static void frame1(void) { done(1); }
static void other(void) { static struct v4l2_buffer o = { .type = 1 }; CK(tx_isp_t30_frame_dqbuf(&ch, (unsigned long)&o) == 0, "second DQBUF"); }
int main(void)
{
	struct v4l2_requestbuffers rb = { 4, 1, 2 }; struct v4l2_buffer b; int r;
	ch.queue.type = 1; ch.queue.memory = 2; ch.queue.buf_struct_size = sizeof(struct tx_isp_t30_frame_video_buffer); ch.state = 3; ch.pad = &ch;
	INIT_LIST_HEAD(&ch.queue.queued_list); INIT_LIST_HEAD(&ch.queue.done_list);
	alloc_fail = 2; r = tx_isp_t30_frame_locked(tx_isp_t30_frame_reqbufs, &ch, (unsigned long)&rb);
	CK(r == -ENOMEM && frees == 2 && !ch.queue.num_buffers && !ch.queue.bufs[0], "partial allocation: r %d freed %d of 2", r, frees);
	/* OEM REQBUFS tail (0x18a1c..): type, then memcpy(chan+68, chan+568, 32) and no byte more; only after a good REQBUFS */
	CK(!ch.queue.format.type && !ch.queue.format.fmt.raw[0], "failed REQBUFS copied the format");
	ch.fmt.type = 0x51; for (int i = 0; i < 32; i++) ((u8 *)&ch.fmt.pix)[i] = 0x60 + i;
	memset(ch.queue.format.fmt.raw, 0xee, 200);
	alloc_fail = -1; rb.count = 4; r = tx_isp_t30_frame_locked(tx_isp_t30_frame_reqbufs, &ch, (unsigned long)&rb);
	CK(r == 0 && ch.queue.num_buffers == 4 && rb.count == 4, "reqbufs: r %d", r);
	CK(sizeof(struct pix) == 32 && ch.queue.format.type == 0x51 && !memcmp(ch.queue.format.fmt.raw, &ch.fmt.pix, 32) && ch.queue.format.fmt.raw[32] == 0xee, "REQBUFS format copy");
	/* a refused buffer / stream: the source has to give everything back */
	queue_all(); refuse_at = 2; r = tx_isp_t30_frame_locked(tx_isp_t30_frame_streamon, &ch, (unsigned long)&type);
	CK(r == -5 && !ch.queue.streaming && ch.state == 3 && !fifo, "refused buffer: r %d, %d buffers left in the source", r, fifo);
	CK(list_empty(&ch.queue.queued_list) && ch.queue.bufs[0]->state == TX_ISP_T30_FS_DEQUEUED, "refused buffer: queue not cancelled");
	refuse_at = -1; on_rc = -7; queue_all(); r = tx_isp_t30_frame_locked(tx_isp_t30_frame_streamon, &ch, (unsigned long)&type);
	CK(r == -7 && !fifo && !ch.queue.streaming, "refused stream: r %d, %d buffers left", r, fifo);
	on_rc = 0; queue_all(); r = tx_isp_t30_frame_locked(tx_isp_t30_frame_streamon, &ch, (unsigned long)&type);
	CK(r == 0 && ch.queue.streaming && ch.state == 4 && fifo == 4 && !twice, "stream-on: r %d fifo %d twice %d", r, fifo, twice);
	/* dequeue: normal, with a wait, and against STREAMOFF / REQBUFS(0) */
	done(0); memset(&b, 0, sizeof(b)); b.type = 1; r = tx_isp_t30_frame_dqbuf(&ch, (unsigned long)&b);
	CK(r == 0 && b.sequence == 70 && (b.flags & 4) && ch.queue.bufs[0]->state == TX_ISP_T30_FS_DEQUEUED && !ch.queue.done_count, "dqbuf: r %d seq %u flags %x", r, b.sequence, b.flags);
	hook = frame1; r = tx_isp_t30_frame_dqbuf(&ch, (unsigned long)&b); CK(r == 0 && b.sequence == 71 && !bad_wait, "dqbuf after a wait: r %d, waits with qlock %d", r, bad_wait);
	r = tx_isp_t30_frame_dqbuf(&ch, (unsigned long)&b); CK(r == -ERESTARTSYS, "signal: r %d", r);
	done(2); hook = other; r = tx_isp_t30_frame_dqbuf(&ch, (unsigned long)&b);
	CK(r == -ERESTARTSYS && list_empty(&ch.queue.done_list) && !ch.queue.done_count, "two DQBUF, one picture: r %d count %d", r, ch.queue.done_count);
	done(3); hook = off; r = tx_isp_t30_frame_dqbuf(&ch, (unsigned long)&b);
	CK(r == -EINVAL && list_empty(&ch.queue.done_list) && ch.queue.done_list.prev == &ch.queue.done_list && !ch.queue.done_count, "STREAMOFF during DQBUF: r %d count %d", r, ch.queue.done_count);
	ch.queue.streaming = 0; INIT_LIST_HEAD(&ch.queue.done_list); INIT_LIST_HEAD(&ch.queue.queued_list); queue_all(); tx_isp_t30_frame_locked(tx_isp_t30_frame_streamon, &ch, (unsigned long)&type);
	done(3); hook = off_free; frees = 0; r = tx_isp_t30_frame_dqbuf(&ch, (unsigned long)&b);
	CK(r == -EINVAL && frees == 4 && !ch.queue.num_buffers, "REQBUFS(0) during DQBUF: r %d frees %d", r, frees);
	CK(!ch.qlock.held && !ch.queue.done_lock.held, "lock left held");
	CK(tx_isp_t30_frame_locked(tx_isp_t30_frame_streamoff, NULL, 0) == -EINVAL, "NULL channel");
	return !!bad;
}
"""
N = "t30_frame_queue_2061_host"
disp, rel, slake, probe = (fn(x) for x in ("frame_channel_unlocked_ioctl", "frame_channel_release", "fs_slake_module", "tx_isp_fs_probe"))


def src_ok(d, r, s, p):
	return all("tx_isp_t30_frame_locked(tx_isp_t30_frame_%s, chan, arg)" % x in d for x in ("reqbufs", "querybuf", "qbuf", "streamon", "streamoff")) and \
		"tx_isp_t30_frame_dqbuf(chan, arg)" in d and \
		0 < r.find("lock(&chan->qlock)") < r.find("__frame_channel_vb2_streamoff") < r.find("__vb2_queue_free") < r.find("unlock(&chan->qlock)") and \
		0 < s.find("lock(&channel->qlock)") < s.find("__frame_channel_vb2_streamoff") < s.find("unlock(&channel->qlock)") and \
		max(p.find(x) for x in ("memset(&channel->queue", "mutex_init(&channel->mlock)", "mutex_init(&channel->qlock)", "init_waitqueue_head", "channel->pad = pad")) < p.find("private_misc_register(") and \
		p.find("mutex_init(&channel->qlock)") > 0 and "if (channels[i].state)" in p


if not src_ok(disp, rel, slake, probe):
	sys.exit(N + ": FAIL (qlock use / probe order)")
for a in ((disp.replace("tx_isp_t30_frame_locked(tx_isp_t30_frame_reqbufs, chan, arg)", "tx_isp_t30_frame_reqbufs(chan, arg)"), rel, slake, probe),
	(disp, rel.replace("private_mutex_lock(&chan->qlock);", ""), slake, probe), (disp, rel, slake.replace("private_mutex_lock(&channel->qlock);", ""), probe),
	(disp, rel, slake, probe.replace("private_misc_register(", "x(").replace("snprintf(name", "private_misc_register(miscdev); snprintf(name")), (disp, rel, slake, probe.replace("if (channels[i].state)", ""))):
	if src_ok(*a):
		sys.exit(N + ": source mutant survived")
main(N, lambda t: SRC.replace("@@", t), "\n".join(fn(x) for x in NAMES), [
	("no format copy", "memcpy(&queue->format.fmt, &chan->fmt.pix, sizeof(chan->fmt.pix));", ""),
	("short format copy", "sizeof(chan->fmt.pix));", "sizeof(chan->fmt.pix) - 4);"),
	("format type lost", "queue->format.type = chan->fmt.type;", ""),
	("locked helper drops the call", "ret = op(chan, arg);", "ret = 0;"),
	("partial allocation kept", "queue->num_buffers = allocated;", "if (allocated == wanted) queue->num_buffers = allocated;"),
	("no second list test (OEM)", "} else if (!list_empty(&queue->done_list)) {", "} else {"),
	("stream state not tested again", "if (!queue->streaming) {\n\t\t\tret = -EINVAL;\n\t\t} else ", ""),
	("OEM order", "if (!queue->streaming) {\n\t\t\tret = -EINVAL;\n\t\t} else if (!list_empty(&queue->done_list)) {", "{"),
	("waits with qlock", "ret = wait_event_interruptible(", "mutex_lock(&chan->qlock); ret = wait_event_interruptible("),
	("buffers left in the source", "tx_isp_send_event_to_remote(chan->pad, TX_ISP_T30_FRAME_EVENT_FREE_BUFFER, NULL);", ""),
	("no cancel after a refused buffer (OEM)", "if (ret)\n\t\t\tgoto refused;", "if (ret)\n\t\t\treturn ret;"),
	("stream-on error lost", "refused:", "refused: ret = 0;"),
])
