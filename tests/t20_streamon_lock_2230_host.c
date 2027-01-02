/* openimp #2230 (T10/T20): host model of a channel stream-on racing the core stream-off.
 * The real function text (FN_FILE: isp_core_frame_channel_streamon_locked .. isp_core_frame_channel_streamoff, cut
 * from tx-isp-core.c by check_t20_streamon_lock.sh) runs against small stubs.  The stream-on arrives while the
 * stopper sleeps in the DMA wait: under core->stop_lock it has to wait and runs after the stop (channel RUN,
 * chan_state counts it); without the lock it runs inline and the stopper then stops the channel it just started
 * (state STOP while chan_state still counts a running channel). */
#include <stdio.h>
#include <string.h>
#include <setjmp.h>

#define ISP_SUCCESS 0
#define TX_ISP_STATE_STOP 0
#define TX_ISP_STATE_START 1
#define TX_ISP_STATE_RUN 2
#define ISP_MAX_OUTPUT_VIDEOS 3
#define ISP_DMA_WRITE_MAXBASE_NUM 5
#define KERN_WARNING ""
enum { V4L2_PIX_FMT_NV12 = 1, V4L2_PIX_FMT_NV21, V4L2_PIX_FMT_YUYV, V4L2_PIX_FMT_UYVY, V4L2_PIX_FMT_YUV444,
       V4L2_PIX_FMT_RGB565, V4L2_PIX_FMT_BGR24, V4L2_PIX_FMT_BGR32, V4L2_PIX_FMT_RGB310, V4L2_PIX_FMT_SBGGR12,
       V4L2_PIX_FMT_SGBRG12, V4L2_PIX_FMT_SGRBG12, V4L2_PIX_FMT_SRGGB12 };

typedef struct { int v; } atomic_t;
typedef struct { int held; } spinlock_t;
struct mutex { int held; };
struct list_head { int n; };
struct v4l2_pix_format { unsigned width, height, pixelformat, bytesperline, sizeimage; };
struct v4l2_format { struct { struct v4l2_pix_format pix; } fmt; };
struct frame_channel_attribute { struct v4l2_format output; };
typedef struct { int index; int reqbufs; struct frame_channel_attribute attr; } frame_chan_vdev_t;
struct frame_channel_format { unsigned fourcc, depth; };
struct apical_isp_contrl { int fmt_end; unsigned inwidth, inheight; };
struct tx_isp_frame_channel { frame_chan_vdev_t video; struct list_head fifo; unsigned char state; spinlock_t slock;
	unsigned char bank_flag[ISP_DMA_WRITE_MAXBASE_NUM]; unsigned char vflip_flag[ISP_DMA_WRITE_MAXBASE_NUM];
	unsigned int banks_addr[ISP_DMA_WRITE_MAXBASE_NUM]; int end, start; unsigned char dma_state, vflip_state;
	unsigned int usingbanks, dma_cancels; unsigned char last_done; };
struct tx_isp_core_device { struct apical_isp_contrl contrl; struct tx_isp_frame_channel *chans; atomic_t chan_state;
	struct mutex mlock; struct mutex stop_lock; };

static struct frame_channel_format isp_output_fmt[1] = { { V4L2_PIX_FMT_NV12, 12 } };
static unsigned regs[0x1000];
#define APICAL_READ_32(a) (regs[(a) / 4])
#define APICAL_WRITE_32(a, v) (regs[(a) / 4] = (v))
#define spin_lock_irqsave(l, f) do { (void)(f); (l)->held++; } while (0)
#define spin_unlock_irqrestore(l, f) do { (void)(f); (l)->held--; } while (0)
#define atomic_sub(n, a) ((a)->v -= (n))
#define atomic_add(n, a) ((a)->v += (n))
#define atomic_read(a) ((a)->v)
#define printk_ratelimited(...) do { } while (0)

static struct tx_isp_core_device *g_core;
static int starter_pending, starter_blocked, in_starter, started;
static int stopper_pending, stopper_blocked;
static void cleanup_buffer_fifo(struct list_head *l) { (void)l; }
static void cleanup_chan_banks(struct tx_isp_frame_channel *c) { (void)c; }
static jmp_buf starter_jb;
/* a held mutex: the stream-on would sleep here, so it leaves the hook and runs after the stop */
static void mutex_lock(struct mutex *m)
{
	if (m->held && in_starter)	/* in_starter: whoever races in from a hook */
		longjmp(starter_jb, 1);
	if (m->held) printf("FAIL: mutex taken twice (deadlock)\n");
	m->held = 1;
}
static void mutex_unlock(struct mutex *m) { m->held = 0; }
static int isp_core_frame_channel_streamon(struct tx_isp_core_device *core, int value);
static int isp_core_frame_channel_streamoff(struct tx_isp_core_device *core, int value);

/* the sleeping DMA wait of the stopper: the point where the stream-on gets to run */
static unsigned int dma_wait_hook(void)
{
	if (!starter_pending || in_starter)
		return 0;
	starter_pending = 0;
	in_starter = 1;
	if (setjmp(starter_jb)) {		/* slept in mutex_lock(): runs after the stop */
		in_starter = 0;
		starter_blocked = 1;
		return 0;
	}
	if (isp_core_frame_channel_streamon(g_core, (int)(long)&g_core->chans[0].video) == 0)
		started++;
	in_starter = 0;
	return 0;
}
/* inside the stream-on (after RUN, before chan_state counts it): a core stop of the same channel arrives here */
static void apical_isp_input_port_field_mode_write(int v)
{
	(void)v;
	if (!stopper_pending || in_starter)
		return;
	stopper_pending = 0;
	in_starter = 1;
	if (setjmp(starter_jb)) {
		in_starter = 0;
		stopper_blocked = 1;
		return;
	}
	isp_core_frame_channel_streamoff(g_core, (int)(long)&g_core->chans[0].video);
	in_starter = 0;
}
#define t2x_poll_while(cond, ms) ((void)(cond), (void)(ms), dma_wait_hook())

#include FN_FILE

int main(void)
{
	static struct tx_isp_frame_channel chans[ISP_MAX_OUTPUT_VIDEOS];
	static struct tx_isp_core_device core;
	int bad = 0;

	if ((void *)(long)(int)(long)&chans[0].video != (void *)&chans[0].video) { printf("SKIP: static data above 2 GiB\n"); return 0; }
	core.chans = chans; g_core = &core;
	/* plain stream-on: RUN, bank state reset, counted once, locks free */
	chans[0].video.attr.output.fmt.pix.pixelformat = V4L2_PIX_FMT_NV12; chans[0].video.reqbufs = 3;
	core.chan_state.v = TX_ISP_STATE_START; chans[0].end = 5;
	if (isp_core_frame_channel_streamon(&core, (int)(long)&chans[0].video) != 0 || chans[0].state != TX_ISP_STATE_RUN ||
	    core.chan_state.v != TX_ISP_STATE_START + TX_ISP_STATE_RUN || chans[0].end || chans[0].usingbanks != 3) {
		printf("FAIL: plain stream-on\n"); bad = 1;
	}
	if (core.stop_lock.held || core.mlock.held) { printf("FAIL: a lock is still held after stream-on\n"); bad = 1; }
	/* the core stop of channel 0 sleeps in the DMA wait; a stream-on of channel 0 arrives there */
	starter_pending = 1;
	isp_core_frame_channel_streamoff(&core, (int)(long)&chans[0].video);
	if (starter_blocked) {
		chans[0].video.attr.output.fmt.pix.pixelformat = V4L2_PIX_FMT_NV12;
		if (isp_core_frame_channel_streamon(&core, (int)(long)&chans[0].video) == 0)
			started++;
	}
	if (starter_pending) { printf("FAIL: the stream-on never ran (no DMA wait reached)\n"); bad = 1; }
	if (!starter_blocked) { printf("FAIL: the stream-on ran inside the stop (no common stop_lock)\n"); bad = 1; }
	if (started != 1 || chans[0].state != TX_ISP_STATE_RUN) { printf("FAIL: started channel ends in state %d\n", chans[0].state); bad = 1; }
	if (core.chan_state.v != TX_ISP_STATE_START + TX_ISP_STATE_RUN) { printf("FAIL: chan_state %d, want %d\n", core.chan_state.v, TX_ISP_STATE_START + TX_ISP_STATE_RUN); bad = 1; }
	if (core.stop_lock.held || core.mlock.held || chans[0].slock.held) { printf("FAIL: a lock is still held\n"); bad = 1; }
	/* the reverse order: a stop arrives inside the stream-on; it has to wait and then stops the channel */
	stopper_pending = 1;
	chans[0].state = TX_ISP_STATE_STOP; core.chan_state.v = TX_ISP_STATE_START;
	chans[0].video.attr.output.fmt.pix.pixelformat = V4L2_PIX_FMT_NV12;
	isp_core_frame_channel_streamon(&core, (int)(long)&chans[0].video);
	if (stopper_pending) { printf("FAIL: the stop never ran\n"); bad = 1; }
	if (!stopper_blocked) { printf("FAIL: the stop ran inside the stream-on (no common stop_lock)\n"); bad = 1; }
	else isp_core_frame_channel_streamoff(&core, (int)(long)&chans[0].video);
	if (chans[0].state != TX_ISP_STATE_STOP || core.chan_state.v != TX_ISP_STATE_START) {
		printf("FAIL: after stream-on + stop: state %d chan_state %d, want %d / %d\n", chans[0].state, core.chan_state.v, TX_ISP_STATE_STOP, TX_ISP_STATE_START); bad = 1;
	}
	if (core.stop_lock.held || core.mlock.held || chans[0].slock.held) { printf("FAIL: a lock is still held (reverse)\n"); bad = 1; }
	if (!bad) printf("t20_streamon_lock: ok\n");
	return bad;
}
