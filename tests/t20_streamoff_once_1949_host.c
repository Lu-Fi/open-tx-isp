/* openimp #1949: host model of the T10/T20 channel stream-off with two stoppers.
 * The real function text (FN_FILE, cut from tx-isp-core.c by the check script) runs against small stubs.
 * The second stopper arrives while the first one waits for the DMA writer: with the stop lock it has to
 * wait and then finds the channel stopped; without it both stop the channel. */
#include <stdio.h>
#include <string.h>

#define ISP_SUCCESS 0
#define TX_ISP_STATE_STOP 0
#define TX_ISP_STATE_START 1
#define TX_ISP_STATE_RUN 2
#define ISP_MAX_OUTPUT_VIDEOS 3
enum { V4L2_PIX_FMT_NV12 = 1, V4L2_PIX_FMT_NV21, V4L2_PIX_FMT_YUYV, V4L2_PIX_FMT_UYVY, V4L2_PIX_FMT_YUV444,
       V4L2_PIX_FMT_RGB565, V4L2_PIX_FMT_BGR24, V4L2_PIX_FMT_BGR32, V4L2_PIX_FMT_RGB310 };

typedef struct { int v; } atomic_t;
typedef struct { int held; } spinlock_t;
struct mutex { int held; };
struct list_head { int n; };
struct v4l2_pix_format { unsigned width, height, pixelformat, bytesperline, sizeimage; };
struct v4l2_format { struct { struct v4l2_pix_format pix; } fmt; };
struct frame_channel_attribute { struct v4l2_format output; };
typedef struct { int index; struct frame_channel_attribute attr; } frame_chan_vdev_t;
struct frame_channel_format { unsigned fourcc, depth; };
struct apical_isp_contrl { int fmt_end; unsigned inwidth, inheight; };
struct tx_isp_frame_channel { frame_chan_vdev_t video; struct list_head fifo; unsigned char state; spinlock_t slock; };
struct tx_isp_core_device { struct apical_isp_contrl contrl; struct tx_isp_frame_channel *chans; atomic_t chan_state;
	struct mutex stop_lock; };

static struct frame_channel_format isp_output_fmt[1] = { { V4L2_PIX_FMT_NV12, 12 } };
static unsigned regs[0x1000];
#define APICAL_READ_32(a) (regs[(a) / 4])
#define APICAL_WRITE_32(a, v) (regs[(a) / 4] = (v))
#define spin_lock_irqsave(l, f) do { (void)(f); (l)->held++; } while (0)
#define spin_unlock_irqrestore(l, f) do { (void)(f); (l)->held--; } while (0)
#define atomic_sub(n, a) ((a)->v -= (n))
#define atomic_read(a) ((a)->v)

static int bank_cleanups, fifo_cleanups, lock_waits, sleeps_under_spin;
static struct tx_isp_core_device *g_core;
static int second_pending, second_blocked, in_second;
static void cleanup_buffer_fifo(struct list_head *l) { (void)l; fifo_cleanups++; }
static void cleanup_chan_banks(struct tx_isp_frame_channel *c) { (void)c; bank_cleanups++; }
static void mutex_lock(struct mutex *m) { if (m->held) lock_waits++; m->held = 1; }
static void mutex_unlock(struct mutex *m) { m->held = 0; }

static int isp_core_frame_channel_streamoff(struct tx_isp_core_device *core, int value);

/* the sleeping wait: the point where the other stopper gets to run */
static void isp_dma_writer_wait_idle(unsigned int reg)
{
	(void)reg;
	if (g_core->chans[0].slock.held)
		sleeps_under_spin++;
	if (!second_pending || in_second)
		return;
	second_pending = 0;
	if (g_core->stop_lock.held) {		/* it would sleep in mutex_lock(): runs after the first one */
		second_blocked = 1;
		return;
	}
	in_second = 1;
	isp_core_frame_channel_streamoff(g_core, (int)(long)&g_core->chans[0].video);
	in_second = 0;
}

#include FN_FILE

int main(void)
{
	static struct tx_isp_frame_channel chans[ISP_MAX_OUTPUT_VIDEOS];
	static struct tx_isp_core_device core;
	int bad = 0;

	/* the SDK passes pointers as int: built -no-pie so that static data sits below 2 GiB on a 64-bit host */
	if ((void *)(long)(int)(long)&chans[0].video != (void *)&chans[0].video) { printf("SKIP: static data above 2 GiB\n"); return 0; }
	core.chans = chans; g_core = &core;
	chans[0].state = TX_ISP_STATE_RUN;
	chans[0].video.attr.output.fmt.pix.pixelformat = V4L2_PIX_FMT_NV12;
	core.chan_state.v = TX_ISP_STATE_START + TX_ISP_STATE_RUN;	/* one channel streaming */
	second_pending = 1;
	isp_core_frame_channel_streamoff(&core, (int)(long)&chans[0].video);
	if (second_blocked)			/* the stopper that had to wait runs now */
		isp_core_frame_channel_streamoff(&core, (int)(long)&chans[0].video);
	if (second_pending) { printf("FAIL: the second stopper never ran (no DMA wait reached)\n"); bad = 1; }
	if (core.chan_state.v != TX_ISP_STATE_START) { printf("FAIL: chan_state %d, want %d (one stop per channel)\n", core.chan_state.v, TX_ISP_STATE_START); bad = 1; }
	if (bank_cleanups != 1) { printf("FAIL: cleanup_chan_banks ran %d times, want 1\n", bank_cleanups); bad = 1; }
	if (chans[0].state != TX_ISP_STATE_STOP) { printf("FAIL: channel not stopped\n"); bad = 1; }
	if (fifo_cleanups != 2) { printf("FAIL: FIFO cleanups %d, want 2 (stop + the #406 drop of the second stopper)\n", fifo_cleanups); bad = 1; }
	if (sleeps_under_spin) { printf("FAIL: DMA wait under chan->slock\n"); bad = 1; }
	if (core.stop_lock.held || chans[0].slock.held) { printf("FAIL: a lock is still held\n"); bad = 1; }
	/* a stopped channel: second call is a no-op */
	isp_core_frame_channel_streamoff(&core, (int)(long)&chans[0].video);
	if (core.chan_state.v != TX_ISP_STATE_START || bank_cleanups != 1) { printf("FAIL: stop of a stopped channel changed state\n"); bad = 1; }
	if (!bad) printf("t20_streamoff_once_1949: ok (second stopper %s)\n", second_blocked ? "waited" : "ran inline");
	return bad;
}
