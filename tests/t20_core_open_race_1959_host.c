/* openimp #1959 / #1951: real text (FN_FILE) of the T10/T20 frame channel set-up, gamma proc write and notify. */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#define TX_ISP_EXIST_FR_CHANNEL 1
#define TX_ISP_EXIST_DS2_CHANNEL 1
enum { ISP_FR_VIDEO_CHANNEL, ISP_DS1_VIDEO_CHANNEL, ISP_DS2_VIDEO_CHANNEL, ISP_MAX_OUTPUT_VIDEOS };
enum { TX_ISP_FR_CHANNEL_MAX_WIDTH = 1, TX_ISP_FR_CHANNEL_MAX_HEIGHT, TX_ISP_DS1_CHANNEL_MAX_WIDTH, TX_ISP_DS1_CHANNEL_MAX_HEIGHT,
       TX_ISP_DS2_CHANNEL_MAX_WIDTH, TX_ISP_DS2_CHANNEL_MAX_HEIGHT };
enum { TX_ISP_STATE_STOP, TX_ISP_STATE_START, TX_ISP_STATE_RUN };
enum { TX_ISP_NOTIFY_GET_PIPELINE = 1, TX_ISP_NOTIFY_SYNC_VIDEO_IN, TX_ISP_NOTIFY_ENABLE_IRQ, TX_ISP_NOTIFY_DISABLE_IRQ,
       TX_ISP_NOTIFY_MASK_IRQ, TX_ISP_NOTIFY_UNMASK_IRQ, TX_ISP_NOTIFY_PRIVATE_IOCTL };
#define ISP_SUCCESS 0
#define GFP_KERNEL 0
#define PAGE_SIZE 4096
#define CALIBRATION_GAMMA_LINEAR 0
#define COMMAND_SET 0
#define __user
#define pr_debug(...) ((void)0)
#define printk(...) ((void)0)
#define T20_TRACE(...) ((void)0)
#define v4l2_err(...) ((void)0)
typedef struct { int v; } atomic_t;
typedef int spinlock_t;
#define atomic_read(a) ((a)->v)
#define atomic_set(a, n) ((a)->v = (n))
struct file { void *private_data; };
struct seq_file { void *private; };
struct v4l2_device { int x; };
struct v4l2_subdev { struct v4l2_device *v4l2_dev; char *name; };
struct frame_channel_attribute { int max_width, max_height, min_width, min_height, step_width, step_height; };
typedef struct { struct v4l2_subdev *parent; void *vbm; int index; struct frame_channel_attribute attr; } frame_chan_vdev_t;
struct tx_isp_frame_channel { frame_chan_vdev_t video; int fifo; spinlock_t slock; };
struct tx_isp_core_device { struct v4l2_subdev sd; void *vbm; struct tx_isp_frame_channel *chans; atomic_t chan_state, state; };
struct tx_isp_notify_argument { int value, ret; };
struct irqd { int irq; void (*enable_irq)(void *, int), (*disable_irq)(void *, int), (*mask_irq)(void *, int), (*unmask_irq)(void *, int); };
typedef struct { struct v4l2_device v4l2_dev; int pipeline; struct irqd *irq_dev; } tx_isp_device_t;
#define sd_to_tx_ispdev(sd) ((tx_isp_device_t *)(sd)->v4l2_dev)

static int bad, fail_at = -1, regs, cals, walk, sync;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); bad = 1; } } while (0)
static void *kzalloc(size_t n, int f) { return calloc(1, n); }
#define kfree free
static void init_buffer_fifo(int *f) { *f = 1; }
static void spin_lock_init(spinlock_t *l) { *l = 1; }
static struct tx_isp_core_device core;
static int tx_isp_frame_channel_device_register(frame_chan_vdev_t *v)
{
	/* an opener can run the whole open path from here on */
	CHECK(core.chans && &core.chans[v->index].video == v, "channel %d registered before core->chans is set", v->index);
	CHECK(((struct tx_isp_frame_channel *)v)->fifo == 1, "channel %d registered before its fifo is ready", v->index);
	CHECK(((struct tx_isp_frame_channel *)v)->slock == 1, "channel %d registered before its lock is ready", v->index);
	regs++;
	return v->index == fail_at ? -1 : 0;
}
static void tx_isp_frame_channel_device_unregister(frame_chan_vdev_t *v) { }
static int copy_from_user(void *d, const void *s, size_t n) { memcpy(d, s, n); return 0; }
static unsigned long long simple_strtoull(const char *s, char **e, int b) { return strtoull(s, e, b); }
static int apical_api_calibration(int id, int dir, void *d, int n, int *r) { cals++; return 0; }
static int tx_isp_notify_sync_video_in(tx_isp_device_t *d, int v) { walk = 1; return 0; }
static int tx_isp_notify_call_ioctrl(tx_isp_device_t *d, void *a) { return 0; }
static void synchronize_irq(int irq) { sync += irq; CHECK(walk, "IRQ thread awaited before the sensor left the pipeline"); }

#include FN_FILE

int main(void)
{
	static tx_isp_device_t dev;
	static struct irqd irqd = { 7 };
	struct tx_isp_notify_argument arg = { 0, -1 };
	struct seq_file m = { &core };
	struct file f = { &m };
	char txt[1024] = "";
	int i;

	core.sd.v4l2_dev = &dev.v4l2_dev;
	CHECK(isp_core_frame_channel_init(&core) == 0 && regs == 3 && atomic_read(&core.chan_state) == TX_ISP_STATE_START, "init");
	CHECK(core.chans[2].video.attr.max_width == TX_ISP_DS2_CHANNEL_MAX_WIDTH, "attributes");
	core.chans = NULL; fail_at = 2;
	CHECK(isp_core_frame_channel_init(&core) < 0 && core.chans == NULL, "failed init leaves a freed core->chans");

	for (i = 0; i < 129; i++) strcat(txt, "5 ");
	atomic_set(&core.state, TX_ISP_STATE_STOP);
	CHECK(isp_gamma_put(&f, txt, strlen(txt), 0) == -EPERM && cals == 0, "gamma write while stopped");
	atomic_set(&core.state, TX_ISP_STATE_RUN);
	CHECK(isp_gamma_put(&f, txt, strlen(txt), 0) == strlen(txt) && cals == 1, "gamma write while running");

	dev.irq_dev = &irqd;
	tx_isp_v4l2_dev_notify(&core.sd, TX_ISP_NOTIFY_SYNC_VIDEO_IN, &arg);
	CHECK(arg.ret == 0 && sync == 7, "deselect does not wait for the IRQ thread");
	arg.value = 0x1000; sync = 0;
	tx_isp_v4l2_dev_notify(&core.sd, TX_ISP_NOTIFY_SYNC_VIDEO_IN, &arg);
	CHECK(sync == 0, "select waits for the IRQ thread");
	return bad;
}
