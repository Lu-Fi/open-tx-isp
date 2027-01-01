// SPDX-License-Identifier: GPL-2.0
/*
 * T32 frame channels (/dev/framechanN): the buffer ioctls of libimp 2.2.0.
 *
 * Buffers are user memory given by physical address (memory 2, "userptr"
 * with a pa): QBUF carries Y pa (word 13), length (14), UV pa (16), stride
 * (17) and the picture size h << 16 | w (19).  The channel geometry comes
 * only from these words on T32.  A queued buffer is pushed to the MSCA
 * channel once the channel streams; the ISP interrupt drains the channel's
 * done FIFO and moves the matching buffer to the done list; LISTEN_BUF waits
 * for one and DQBUF hands it back.  Answers and flags as the vendor driver
 * gives them (S0 r10/r12): QBUF flags 0x2002, DQBUF flags 0x2004, timestamp,
 * fps word (num << 16 | den) at 15, CSC mode at 20.
 *
 * GET / SET_FRAME_FORMAT copy the vendor's 116-byte format (ported
 * frame_channel_vidioc_get_fmt / set_fmt, tx_isp_t32_fch.h; the size field
 * of the request says 4): type 1, field 4, colorspace 8.
 *
 * IVDC direct mode (#349, direct_mode=1, tx_isp_t32_ivdcdrv.c): channel 0
 * goes to the encoder over the IVDC.  Its format sets the IVDC geometry,
 * REQBUFS its DDR ring, stream on / off start and stop it.  The MSCA gets
 * the IVDC addresses (Y 0x80000000, UV 0x81000000, 4096 bytes a line) for
 * each queued buffer and again at each of its done interrupts, as the
 * vendor's; QBUF needs no UV address.  A buffer is done at the IVDC's frame
 * start (its interrupt, 0x44 bit 17) in queue order; DQBUF hands it out and
 * keeps it queued (vendor: the buffers are queued once, a further QBUF of a
 * queued buffer is ignored).
 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/mutex.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/uaccess.h>
#include <linux/spinlock.h>
#include <linux/wait.h>
#include <linux/sched.h>
#include <linux/time.h>
#include <linux/slab.h>
#include <linux/seq_file.h>

#include "tx_isp_t32.h"
#include "tx_isp_t32_abi.h"
#include "tx_isp_t32_msca.h"
/* user copies of the ported format ioctls (before the headers: their hook fields
 * carry the names of the MIPS copy_*_user macros) */
static u32 t32_fs_copy_from_user(u8 *dst, u32 user, u32 n)
{
	return copy_from_user(dst, (const void __user *)(uintptr_t)user, n);
}

static u32 t32_fs_copy_to_user(u32 user, const u8 *src, u32 n)
{
	return copy_to_user((void __user *)(uintptr_t)user, src, n);
}

#pragma push_macro("copy_from_user")
#pragma push_macro("copy_to_user")
#undef copy_from_user
#undef copy_to_user
#include "tx_isp_t32_fch.h"
#include "tx_isp_t32_fsfmt.h"
#include "tx_isp_t32_fch_dq.h"

int t32_tx_os_tisp_g_autozoom(u32 ch, void *buf);		/* tx_isp_t32_tunctl.c */
#pragma pop_macro("copy_to_user")
#pragma pop_macro("copy_from_user")

static unsigned int listen_timeout_ms = 2000;
module_param(listen_timeout_ms, uint, 0644);
MODULE_PARM_DESC(listen_timeout_ms, "LISTEN_BUF wait limit");

#define T32_FS_MAX_BUFS		8
#define T32_QBUF_WORDS		24
#define T32_IVDC_LINE		4096	/* MSCA line stride of the IVDC addresses */

#define T32_BUF_FLAG_QUEUED	0x0002
#define T32_BUF_FLAG_DONE	0x0004
#define T32_BUF_FLAG_TS_MONO	0x2000

enum { BUF_IDLE, BUF_QUEUED, BUF_HW, BUF_DONE };

struct t32_fbuf {
	u32 w[T32_QBUF_WORDS];		/* last QBUF words (echoed back) */
	int state;
	u32 seq;
	struct timeval ts;
};

struct t32_fchan {
	int ch;
	spinlock_t lock;
	struct mutex op;		/* #658: stream on / off / snapshot pause, across the unlocked stop wait */
	wait_queue_head_t wq;
	int nbufs;
	int streaming;
	int opened;			/* one opener per channel, under op (openimp #1927) */
	struct t32_fbuf buf[T32_FS_MAX_BUFS];
	int done[T32_FS_MAX_BUFS];	/* FIFO of done indices */
	int done_rd, done_n;
	u32 seq;
	u32 width, height, stride;
	u32 frames, drops, unmatched;
	int direct;			/* IVDC direct mode (#349), set at REQBUFS */
	int ivdc_next;			/* next buffer the IVDC completes */
	u8 vch[T32_FCH_BYTES] __aligned(4);	/* vendor channel: format +0x248, remote / index */
	struct miscdevice misc;
	char name[12];
};

static struct t32_fchan fchan[T32_MSCA_CHANNELS];

/*
 * #884: frame time stamp from the raw monotonic clock, as the vendor ko's
 * frame_chan_event (T32 0x131f8 getrawmonotonic64, T33 0x11f78
 * getrawmonotonic; tv_usec = tv_nsec / 1000).  The vendor libimp builds
 * the frame time stamp from it and compares it with IMP_System_GetTimeStamp
 * (CLOCK_MONOTONIC_RAW); the wall clock made GetTimedFrame and
 * SetRgnAttrWithTimestamp fail with the vendor library.
 */
static void fs_stamp(struct timeval *tv)
{
	struct timespec ts;

	getrawmonotonic(&ts);
	tv->tv_sec = ts.tv_sec;
	tv->tv_usec = ts.tv_nsec / 1000;
}

/*
 * openimp #1513: the vendor ispcore_channel_framedone_process reads ONE address-FIFO entry per channel done
 * (no fifo_state call); this driver drains the FIFO while the state says an entry is there.  The drain is bounded:
 * the MSCA never holds more than the T32_FS_MAX_BUFS pushed buffers (+ 1 IVDC address), so a state bit that never
 * reads empty (core fault, reset in flight) ends the loop instead of spinning in the hard interrupt (WDT reset).
 */
#define T32_FS_POP_MAX	(T32_FS_MAX_BUFS + 1)

/* ISP interrupt: channel done bits */
void t32_fs_done_irq(u32 done)
{
	int c;

	for (c = 0; c < T32_MSCA_CHANNELS; c++) {
		struct t32_fchan *f = &fchan[c];
		u32 y, uv;
		int i, n, woke = 0;

		if (!(done & (1U << c)))
			continue;
		spin_lock(&f->lock);
		if (f->direct) {
			/* IVDC: no picture here; the MSCA gets the IVDC addresses again */
			for (n = 0; n < T32_FS_POP_MAX && !t32_hw_msca_pop_done(c, &y, &uv); n++)
				;
			if (n == T32_FS_POP_MAX)
				f->unmatched++;		/* FIFO state never empty: stop, count it (#1513) */
			if (f->streaming)
				t32_hw_msca_push(c, T32_IVDC_Y_ADDR(0), T32_IVDC_UV_ADDR(0));
			spin_unlock(&f->lock);
			continue;
		}
		for (n = 0; n < T32_FS_POP_MAX && !t32_hw_msca_pop_done(c, &y, &uv); n++) {
			for (i = 0; i < f->nbufs; i++)
				if (f->buf[i].state == BUF_HW &&
				    f->buf[i].w[T32_QBUF_Y_PA_WORD] == y)
					break;
			if (i == f->nbufs) {
				f->unmatched++;
				continue;
			}
			f->buf[i].state = BUF_DONE;
			f->buf[i].seq = f->seq++;
			fs_stamp(&f->buf[i].ts);
			f->done[(f->done_rd + f->done_n++) % T32_FS_MAX_BUFS] = i;
			f->frames++;
			woke = 1;
		}
		if (n == T32_FS_POP_MAX)
			f->unmatched++;
		spin_unlock(&f->lock);
		if (woke)
			wake_up_interruptible(&f->wq);
	}
}

static void t32_fs_push_locked(struct t32_fchan *f, int i)
{
	f->buf[i].state = BUF_HW;
	if (f->direct)
		t32_hw_msca_push(f->ch, T32_IVDC_Y_ADDR(0), T32_IVDC_UV_ADDR(0));
	else
		t32_hw_msca_push(f->ch, f->buf[i].w[T32_QBUF_Y_PA_WORD],
				 f->buf[i].w[T32_QBUF_UV_PA_WORD]);
}

/*
 * The channel attribute of the vendor's S_FMT (ispcore_pad_event_handle 0x3000002) from the stored format of
 * channel ch, for tisp_msca_t33_channel_attr_set / T32 lib_tisp_msca_channel_attr_set (#730): a[0..2] scaler enable / out size (else the front crop size),
 * a[3..7] crop enable / left / top / size (else 0, 0, the scaler size), a[8..12] front crop enable / left / top /
 * size (else 0, 0, the sensor size in_w x in_h).  Returns 0 for a channel out of range.
 * Beyond vendor (openimp #2542): a format without any window is scaled to pix, a crop is cut at the scaler output.
 */
static void t32_fs_fmt_attr(const u8 *f, u32 in_w, u32 in_h, u32 *a)
{
	a[8] = t32_g_rd32(f, 23 * 4) & 0xff;
	a[9] = a[8] ? t32_g_rd32(f, 25 * 4) : 0;
	a[10] = a[8] ? t32_g_rd32(f, 24 * 4) : 0;
	a[11] = a[8] ? t32_g_rd32(f, 26 * 4) : in_w;
	a[12] = a[8] ? t32_g_rd32(f, 27 * 4) : in_h;
	a[0] = t32_g_rd32(f, 18 * 4) & 0xff;
	a[1] = a[0] ? t32_g_rd32(f, 19 * 4) : a[11];
	a[2] = a[0] ? t32_g_rd32(f, 20 * 4) : a[12];
	a[3] = t32_g_rd32(f, 13 * 4) & 0xff;
	if (!a[8] && !a[0] && !a[3] && t32_g_rd32(f, 4) <= in_w && t32_g_rd32(f, 8) <= in_h &&
	    (t32_g_rd32(f, 4) != in_w || t32_g_rd32(f, 8) != in_h)) {
		a[0] = 1;
		a[1] = t32_g_rd32(f, 4);
		a[2] = t32_g_rd32(f, 8);
	}
	a[4] = a[3] ? t32_g_rd32(f, 15 * 4) : 0;
	a[5] = a[3] ? t32_g_rd32(f, 14 * 4) : 0;
	a[6] = a[3] ? t32_g_rd32(f, 16 * 4) : a[1];
	a[7] = a[3] ? t32_g_rd32(f, 17 * 4) : a[2];
	a[6] = min(a[6], a[1] - min(a[4], a[1]));
	a[7] = min(a[7], a[2] - min(a[5], a[2]));
}

int t32_fs_msca_attr(int ch, u32 in_w, u32 in_h, u32 *a)
{
	if (ch < 0 || ch >= T32_MSCA_CHANNELS)
		return 0;
	t32_fs_fmt_attr(fchan[ch].vch + T32_FCH_FMT, in_w, in_h, a);
	return 1;
}

/*
 * #2542: a picture larger than pix (or none: a crop outside the scaler output) is refused at SET_FMT.  The channel
 * start would leave it to the direct way: T32 scales to the buffer, T33 delivers no frames.
 */
static bool t32_fs_fmt_fits(const u8 *f)
{
	u32 in_w, in_h, a[13];

	if (t32_core_sensor_size(&in_w, &in_h))
		return true;	/* no sensor yet */
	t32_fs_fmt_attr(f, in_w, in_h, a);
	if (a[6] && a[7] && a[6] <= t32_g_rd32(f, 4) && a[7] <= t32_g_rd32(f, 8))
		return true;
	isp_printf(2, "tx-isp-t32: output %ux%u does not fit the picture %ux%u\n", a[6], a[7],
		   t32_g_rd32(f, 4), t32_g_rd32(f, 8));
	return false;
}

/*
 * openimp #2716: has the scaler time for format f of channel ch?  The window is the auto zoom window of z (15 words,
 * IMPISPAutoZoom), else the front crop of the format, else the sensor picture.
 */
static bool t32_fs_zoom_ok(u32 ch, const u8 *f, const u32 *z)
{
	u32 in_w, in_h, a[13];

	if (t32_core_sensor_size(&in_w, &in_h))
		return true;
	t32_fs_fmt_attr(f, in_w, in_h, a);
	return t32_core_zoom_time_ok(ch, a[2], z[ch] == 1 ? z[12 + ch] : a[12]);
}

/* auto zoom request z against the channels that have buffers; one that starts later is checked at its SET_FMT */
bool t32_fs_zoom_req_ok(const u32 *z)
{
	u32 ch;

	for (ch = 0; ch < T32_MSCA_CHANNELS; ch++)
		if ((fchan[ch].nbufs || fchan[ch].streaming) && !t32_fs_zoom_ok(ch, fchan[ch].vch + T32_FCH_FMT, z))
			return false;
	return true;
}

/* the same for the windows set now: a new frame rate */
bool t32_fs_zoom_time_ok(void)
{
	u32 z[15];

	t32_tx_os_tisp_g_autozoom(0, z);
	return t32_fs_zoom_req_ok(z);
}

/* and for a new format */
static bool t32_fs_zoom_fmt_ok(u32 ch, const u8 *f)
{
	u32 z[15];

	t32_tx_os_tisp_g_autozoom(0, z);
	return t32_fs_zoom_ok(ch, f, z);
}

/* IVDC frame start of sensor ch (its interrupt): the next queued buffer is done */
int t32_fs_ivdc_frame(u32 ch)
{
	struct t32_fchan *f;
	int i, k, hit = 0;

	if (ch >= T32_MSCA_CHANNELS)
		return 0;
	f = &fchan[ch];
	spin_lock(&f->lock);
	for (k = 0; f->direct && f->streaming && k < f->nbufs; k++) {
		i = (f->ivdc_next + k) % f->nbufs;
		if (f->buf[i].state != BUF_HW)
			continue;
		f->buf[i].state = BUF_DONE;
		f->buf[i].seq = f->seq++;
		fs_stamp(&f->buf[i].ts);
		f->done[(f->done_rd + f->done_n++) % T32_FS_MAX_BUFS] = i;
		f->frames++;
		f->ivdc_next = (i + 1) % f->nbufs;
		hit = 1;
		break;
	}
	if (!hit)
		f->drops++;
	spin_unlock(&f->lock);
	if (hit)
		wake_up_interruptible(&f->wq);
	return hit;
}

static int t32_fs_qbuf(struct t32_fchan *f, u32 *w)
{
	unsigned long flags;
	u32 i = w[0];

	if (i >= (u32)f->nbufs)
		return -EINVAL;
	if (!w[T32_QBUF_Y_PA_WORD] || (!f->direct && !w[T32_QBUF_UV_PA_WORD]) ||
	    !w[T32_QBUF_SIZE_WORD])
		return -EINVAL;
	spin_lock_irqsave(&f->lock, flags);
	if (f->direct && f->buf[i].state != BUF_IDLE) {
		/* queued once: the driver keeps it (vendor frame-skip count) */
		spin_unlock_irqrestore(&f->lock, flags);
		w[3] = T32_BUF_FLAG_TS_MONO | T32_BUF_FLAG_QUEUED;
		return 0;
	}
	if (f->buf[i].state == BUF_HW || f->buf[i].state == BUF_DONE) {
		spin_unlock_irqrestore(&f->lock, flags);
		return -EBUSY;
	}
	memcpy(f->buf[i].w, w, sizeof(f->buf[i].w));
	f->buf[i].state = BUF_QUEUED;
	if (f->streaming)
		t32_fs_push_locked(f, i);
	spin_unlock_irqrestore(&f->lock, flags);
	w[3] = T32_BUF_FLAG_TS_MONO | T32_BUF_FLAG_QUEUED;
	return 0;
}

static int t32_fs_dqbuf(struct t32_fchan *f, u32 *w)
{
	struct t32_fbuf *b;
	unsigned long flags;
	int i;

	spin_lock_irqsave(&f->lock, flags);
	if (!f->done_n) {
		spin_unlock_irqrestore(&f->lock, flags);
		return -EAGAIN;
	}
	i = f->done[f->done_rd];
	f->done_rd = (f->done_rd + 1) % T32_FS_MAX_BUFS;
	f->done_n--;
	b = &f->buf[i];
	b->state = f->direct && f->streaming ? BUF_HW : BUF_IDLE;	/* direct: queued again */
	memcpy(w, b->w, sizeof(b->w));
	/* #1516: inside the lock; a direct buffer is BUF_HW again and the IVDC interrupt may stamp it */
	w[5] = b->ts.tv_sec;
	w[6] = b->ts.tv_usec;
	w[11] = b->seq;
	spin_unlock_irqrestore(&f->lock, flags);
	w[0] = i;
	w[2] = 0;
	w[3] = T32_BUF_FLAG_TS_MONO | T32_BUF_FLAG_DONE;
	w[15] = t32_core_sensor_fps();
	w[20] = t32_hw_csc_mode() & 0xf;
	w[22] = t32_dq_frame_type(f->direct);	/* 3 = IVDC in direct mode (vendor; libimp then encodes from the IVDC, #414) */
	return 0;
}

static int t32_fs_streamon_locked(struct t32_fchan *f)
{
	unsigned long flags;
	int i, first = -1;
	u32 in_w, in_h;

	if (t32_core_sensor_size(&in_w, &in_h))
		return -ENODEV;
	if (f->streaming)
		return 0;
	if (f->direct) {
		int r = t32_ivdc_fs_stream(1);	/* IVDC irq, enable (pad event 3) */

		if (r)
			return r;
	}
	spin_lock_irqsave(&f->lock, flags);
	if (f->streaming) {
		spin_unlock_irqrestore(&f->lock, flags);
		return 0;
	}
	for (i = 0; i < f->nbufs; i++)
		if (f->buf[i].state == BUF_QUEUED) {
			first = i;
			break;
		}
	if (first < 0) {
		spin_unlock_irqrestore(&f->lock, flags);
		if (f->direct)
			t32_ivdc_fs_stream(0);
		return -EINVAL;
	}
	f->width = f->buf[first].w[T32_QBUF_SIZE_WORD] & 0xffff;
	f->height = f->buf[first].w[T32_QBUF_SIZE_WORD] >> 16;
	f->stride = f->direct ? T32_IVDC_LINE : f->buf[first].w[T32_QBUF_STRIDE_WORD];
	f->ivdc_next = first;
	if (!f->width || !f->height || f->width > in_w || f->height > in_h ||
	    f->stride < f->width) {
		/* no upscaling (T23 MSCA rule), and the buffer holds the picture */
		spin_unlock_irqrestore(&f->lock, flags);
		isp_printf(2, "tx-isp-t32: framechan%d %ux%u stride %u refused (input %ux%u)\n",
			   f->ch, f->width, f->height, f->stride, in_w, in_h);
		if (f->direct)
			t32_ivdc_fs_stream(0);
		return -EINVAL;
	}
	for (i = 0; i < f->nbufs; i++)
		if (f->buf[i].state == BUF_QUEUED)
			t32_fs_push_locked(f, i);
	t32_hw_msca_start(f->ch, f->width, f->height, f->stride, in_w, in_h);
	f->streaming = 1;
	spin_unlock_irqrestore(&f->lock, flags);
	isp_printf(0, "tx-isp-t32: framechan%d on %ux%u stride %u\n", f->ch,
		   f->width, f->height, f->stride);
	return 0;
}

static void t32_fs_streamoff_locked(struct t32_fchan *f)
{
	unsigned long flags;
	int i, was;

	spin_lock_irqsave(&f->lock, flags);
	was = f->streaming;
	/*
	 * #650 / #651 / #652: the vendor's ispcore_frame_channel_streamoff (T32 0xb5cd4, T33 0xfc67c): stream off under
	 * the lock, the lock released, up to 502 x 1 ms for the channel's MSCA work state to clear (the DMA of the
	 * frame in flight), then the address fifo clear.  The channel counts as streaming until then (vendor: state 4
	 * until after the wait), so a frame done during the wait still reaches its buffer.
	 */
	if (was) {
		t32_hw_msca_stop_begin(f->ch);
		spin_unlock_irqrestore(&f->lock, flags);
		t32_hw_msca_stop_wait(f->ch);
		spin_lock_irqsave(&f->lock, flags);
		t32_hw_msca_stop_end(f->ch);
	}
	f->streaming = 0;
	for (i = 0; i < f->nbufs; i++)
		f->buf[i].state = BUF_IDLE;
	f->done_n = 0;
	f->done_rd = 0;
	spin_unlock_irqrestore(&f->lock, flags);
	if (was && f->direct)
		t32_ivdc_fs_stream(0);	/* pad event 4: irq off, last: 0x0 = 3 */
	wake_up_interruptible(&f->wq);
}

/*
 * #658 c: the stop wait runs without the spinlock and the channel counts as streaming until it ends (vendor
 * state 4), so a second thread's STREAMON (returned 0, channel then off) or a snapshot restart (channel enabled
 * on an empty address fifo after stop_end) could slip into the window.  f->op serialises stream on / off and the
 * snapshot pause per channel: a STREAMON during a stop now waits for it and starts the channel normally.
 */
static int t32_fs_streamon(struct t32_fchan *f)
{
	int r;

	mutex_lock(&f->op);
	r = t32_fs_streamon_locked(f);
	mutex_unlock(&f->op);
	return r;
}

static void t32_fs_streamoff(struct t32_fchan *f)
{
	mutex_lock(&f->op);
	t32_fs_streamoff_locked(f);
	mutex_unlock(&f->op);
}

/* ---- vendor format ioctls (tx_isp_t32_fch.h) ---- */

/* the ISP core's copy of each channel format (vendor fc + 0, ispcore_pad_event_handle 0x3000001 / 2; #2173) */
static u8 t32_fs_core_fmt[T32_MSCA_CHANNELS][T32_FSFMT_BYTES];

/*
 * the frame channel's remote (vendor: the ISP core, or the IVDC for channel 0 in direct mode, whose pad
 * forwards get / set format to the ISP core pad after its own part)
 */
static int t32_fs_remote_event(u32 ch, u32 cmd, u8 *data)
{
	int r;

	if (ch >= T32_MSCA_CHANNELS)
		return 0;
	if (cmd == T32_EV_SET_FMT) {
		if (!t32_fs_fmt_fits(data))
			return -EINVAL;
		if (!t32_fs_zoom_fmt_ok(ch, data))
			return -EINVAL;
		if (t32_ivdc_direct(ch)) {
			r = t32_ivdc_set_fmt(data);
			if (r)
				return r;
		}
		t32_fsfmt_set(t32_fs_core_fmt[ch], data);
	} else if (cmd == T32_EV_GET_FMT) {
		t32_fsfmt_get(t32_fs_core_fmt[ch], t32_core_bypass(0), data);
	}
	return 0;
}

static const u32 t32_fs_zero[T32_MSCA_CHANNELS];
static u32 t32_fs_d9b74[T32_MSCA_CHANNELS];

static const struct t32_fch_os t32_fs_fch_os = {
	.copy_from_user = t32_fs_copy_from_user,
	.copy_to_user = t32_fs_copy_to_user,
	.send_event = t32_fs_remote_event,
	.d9008 = &t32_fs_zero[0],
	.d9004 = &t32_fs_zero[0],
};

static int t32_fs_listen(struct t32_fchan *f, u32 *count)
{
	long left;

	left = wait_event_interruptible_timeout(f->wq, f->done_n || !f->streaming,
						msecs_to_jiffies(listen_timeout_ms));
	if (left < 0)
		return left;
	*count = f->done_n;
	return 0;
}

static long t32_fs_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	struct t32_fchan *f = container_of(file->private_data, struct t32_fchan, misc);
	void __user *up = (void __user *)arg;
	u32 w[T32_QBUF_WORDS], v, rq[5];
	unsigned long flags;
	long ret = 0;

	switch (cmd) {
	case T32_IOC_FS_SET_FORMAT:
		return t32_frame_channel_vidioc_set_fmt(&t32_fs_fch_os, t32_fs_zero, t32_fs_d9b74,
							f->vch, (u32)arg);
	case T32_IOC_FS_GET_FORMAT:
		return t32_frame_channel_vidioc_get_fmt(&t32_fs_fch_os, f->vch, (u32)arg);
	case T32_IOC_FS_REQBUFS:
		if (copy_from_user(rq, up, sizeof(rq)))
			return -EFAULT;
		if (rq[0] > T32_FS_MAX_BUFS)
			rq[0] = T32_FS_MAX_BUFS;
		/*
		 * #1514: the whole REQBUFS under f->op (and the buffer table under f->lock): a STREAMON / QBUF of a
		 * second thread no longer runs between the stream off and the cleared table (MSCA holding addresses of
		 * IDLE buffers -> every done unmatched, no frames until the next REQBUFS).
		 */
		mutex_lock(&f->op);
		t32_fs_streamoff_locked(f);
		v = rq[0] && t32_ivdc_direct(f->ch);
		spin_lock_irqsave(&f->lock, flags);
		f->nbufs = rq[0];
		memset(f->buf, 0, sizeof(f->buf));
		f->direct = v;
		spin_unlock_irqrestore(&f->lock, flags);
		if (v) {
			ret = t32_ivdc_reqbufs(rq[0]);	/* the DDR ring (pad event 7) */
			if (ret) {
				spin_lock_irqsave(&f->lock, flags);
				f->nbufs = 0;
				f->direct = 0;
				spin_unlock_irqrestore(&f->lock, flags);
				mutex_unlock(&f->op);
				return ret;
			}
		}
		mutex_unlock(&f->op);
		if (rq[0])
			isp_printf(0, "tx-isp-t32: framechan%d %u buffers%s\n", f->ch, rq[0],
				   f->direct ? " (IVDC direct)" : "");
		return copy_to_user(up, rq, sizeof(rq)) ? -EFAULT : 0;
	case T32_IOC_FS_QBUF:
		if (copy_from_user(w, up, sizeof(w)))
			return -EFAULT;
		ret = t32_fs_qbuf(f, w);
		if (!ret && copy_to_user(up, w, sizeof(w)))
			ret = -EFAULT;
		return ret;
	case T32_IOC_FS_DQBUF:
		if (copy_from_user(w, up, sizeof(w)))
			return -EFAULT;
		ret = t32_fs_dqbuf(f, w);
		if (!ret && copy_to_user(up, w, sizeof(w)))
			ret = -EFAULT;
		return ret;
	case T32_IOC_FS_STREAMON:
		if (copy_from_user(&v, up, sizeof(v)))
			return -EFAULT;
		return t32_fs_streamon(f);
	case T32_IOC_FS_STREAMOFF:
		if (copy_from_user(&v, up, sizeof(v)))
			return -EFAULT;
		t32_fs_streamoff(f);
		return 0;
	case T32_IOC_FS_LISTEN_BUF:
		ret = t32_fs_listen(f, &v);
		if (!ret && copy_to_user(up, &v, sizeof(v)))
			ret = -EFAULT;
		return ret;
	case T32_IOC_FS_SET_BANKS:
		return copy_from_user(&v, up, sizeof(v)) ? -EFAULT : 0;
	}
	isp_printf(1, "tx-isp-t32: framechan%d ioctl %#x not handled\n", f->ch, cmd);
	return -ENOTTY;
}

static int t32_fs_release(struct inode *inode, struct file *file)
{
	struct t32_fchan *f = container_of(file->private_data, struct t32_fchan, misc);

	unsigned long flags;

	/* the process is gone: its buffers are no target for the MSCA any more (#1514: under f->op / f->lock) */
	mutex_lock(&f->op);
	t32_fs_streamoff_locked(f);
	spin_lock_irqsave(&f->lock, flags);
	f->nbufs = 0;
	f->direct = 0;
	spin_unlock_irqrestore(&f->lock, flags);
	f->opened = 0;
	mutex_unlock(&f->op);
	return 0;
}

/*
 * misc_open() sets file->private_data to the miscdevice before calling
 * .open; 3.10.14 does that only when the fops have an .open (4.4.94
 * always), so without one ioctl and release see a NULL private_data there.
 *
 * One opener per channel (beyond vendor, openimp #1927): the close of a
 * second fd would stop the owner's stream and drop its buffers; the vendor
 * open (0x22398) even frees the buffer records of the live stream.
 */
static int t32_fs_open(struct inode *inode, struct file *file)
{
	struct t32_fchan *f = container_of(file->private_data, struct t32_fchan, misc);
	int ret = 0;

	mutex_lock(&f->op);
	if (f->opened)
		ret = -EBUSY;
	else
		f->opened = 1;
	mutex_unlock(&f->op);
	return ret;
}

static const struct file_operations t32_fs_fops = {
	.owner = THIS_MODULE,
	.open = t32_fs_open,
	.unlocked_ioctl = t32_fs_ioctl,
	.release = t32_fs_release,
};

/*
 * RAW snapshot (/dev/tx-isp 0xc004548f, vendor ispcore event 0x100000b):
 * restart 0 stops the output of every streaming channel (its buffers stay
 * with the driver), restart 1 clears the address FIFOs and gives every
 * buffer the MSCA held back to it, then starts the channel again.  The
 * channels stay streaming for the frame channel ioctls in between.
 */
void t32_fs_snap_pause(int restart)
{
	unsigned long flags;
	u32 in_w, in_h;
	int c, i;

	if (restart && t32_core_sensor_size(&in_w, &in_h))
		return;
	for (c = 0; c < T32_MSCA_CHANNELS; c++) {
		struct t32_fchan *f = &fchan[c];

		mutex_lock(&f->op);
		spin_lock_irqsave(&f->lock, flags);
		if (f->streaming && !f->direct) {
			/*
			 * #658 d: the stream-off order of ispcore_frame_channel_streamoff (#650 / #651): stop, the
			 * work-state wait without the lock (the frame in flight lands in its buffer), fifo clear.
			 */
			t32_hw_msca_stop_begin(f->ch);
			spin_unlock_irqrestore(&f->lock, flags);
			t32_hw_msca_stop_wait(f->ch);
			spin_lock_irqsave(&f->lock, flags);
			t32_hw_msca_stop_end(f->ch);
			if (restart) {
				for (i = 0; i < f->nbufs; i++)
					if (f->buf[i].state == BUF_HW || f->buf[i].state == BUF_QUEUED)
						t32_fs_push_locked(f, i);
				t32_hw_msca_start(f->ch, f->width, f->height, f->stride, in_w, in_h);
			}
		}
		spin_unlock_irqrestore(&f->lock, flags);
		mutex_unlock(&f->op);
	}
}

/* #659: frames done per channel (the "ISP debug CHn Done" lines of the ISP INFO block) */
u32 t32_fs_frames(int ch)
{
	return ch >= 0 && ch < T32_MSCA_CHANNELS ? fchan[ch].frames : 0;
}

/* ISP stream off (#2174): only the channels that stream (vendor: state 4 -> ispcore_frame_channel_streamoff) */
void t32_fs_stop_streaming(void)
{
	int c;

	for (c = 0; c < T32_MSCA_CHANNELS; c++) {
		mutex_lock(&fchan[c].op);
		if (fchan[c].streaming)
			t32_fs_streamoff_locked(&fchan[c]);
		mutex_unlock(&fchan[c].op);
	}
}

void t32_fs_stop_all(void)
{
	int c;

	for (c = 0; c < T32_MSCA_CHANNELS; c++)
		t32_fs_streamoff(&fchan[c]);
}

void t32_fs_show(struct seq_file *m)
{
	int c;

	for (c = 0; c < T32_MSCA_CHANNELS; c++)
		seq_printf(m, "framechan%d: %s%s %ux%u bufs %d frames %u unmatched %u drops %u\n",
			   c, fchan[c].streaming ? "on" : "off", fchan[c].direct ? " ivdc" : "",
			   fchan[c].width, fchan[c].height, fchan[c].nbufs, fchan[c].frames,
			   fchan[c].unmatched, fchan[c].drops);
}

/* channel state only; the devices appear in t32_fs_register, after the hardware is set up (#1516) */
int t32_fs_init(void)
{
	int c;

	for (c = 0; c < T32_MSCA_CHANNELS; c++) {
		struct t32_fchan *f = &fchan[c];

		f->ch = c;
		t32_g_wr32(f->vch, T32_FCH_REMOTE, c);
		t32_g_wr32(f->vch, T32_FCH_INDEX, c);
		spin_lock_init(&f->lock);
		mutex_init(&f->op);
		init_waitqueue_head(&f->wq);
		snprintf(f->name, sizeof(f->name), "framechan%d", c);
		f->misc.minor = MISC_DYNAMIC_MINOR;
		f->misc.name = f->name;
		f->misc.fops = &t32_fs_fops;
	}
	return 0;
}

int t32_fs_register(void)
{
	int c, ret;

	for (c = 0; c < T32_MSCA_CHANNELS; c++) {
		ret = misc_register(&fchan[c].misc);
		if (ret) {
			while (--c >= 0)
				misc_deregister(&fchan[c].misc);
			return ret;
		}
	}
	return 0;
}

void t32_fs_deregister(void)
{
	int c;

	for (c = 0; c < T32_MSCA_CHANNELS; c++)
		misc_deregister(&fchan[c].misc);
}

void t32_fs_exit(void)
{
	t32_fs_stop_all();
}
