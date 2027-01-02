/* Origin: tx-isp-videobuf.h of the Ingenic SDK (tx-isp ISP driver), changed for this driver. */
#ifndef __TX_ISP_VIDEOBUF_H__
#define __TX_ISP_VIDEOBUF_H__

#include <media/videobuf2-core.h>
#include <media/videobuf2-memops.h>
#include <linux/dma-mapping.h>
#include <linux/slab.h>
#include <media/v4l2-dev.h>
#include <media/v4l2-ioctl.h>
#include <mach/tx_isp.h>
#include "../osdep.h"

#ifdef TX_ISP_T20_K7

#include <linux/refcount.h>
#include <linux/timekeeping.h>
#include <media/v4l2-fh.h>
#include <media/videobuf2-v4l2.h>

/*
 * Since 4.4 the vb2 v4l2 layer treats every buffer as a struct
 * vb2_v4l2_buffer (to_vb2_v4l2_buffer()) and stores flags, field,
 * timecode, sequence and planes[] right behind the vb2_buffer.  Keep
 * that room, or QBUF overwrites buf.entry (flags/field) and the
 * "never link twice" check of openimp #467 sees every buffer as
 * already queued.
 */
#define OSDEP_VB2_BUFFER(vb)	union { struct vb2_buffer vb; struct vb2_v4l2_buffer vb##_v4l2; }

/* vb2 keeps the time stamp in ns; CLOCK_MONOTONIC_RAW like stock getrawmonotonic (openimp #1857,
 * tx-isp-t20.ko 0x21d8, t10 0x2098) and the 3.10 form below */
static inline void osdep_vb_stamp_raw(struct vb2_buffer *vb)
{
	vb->timestamp = ktime_get_raw_ns();
}
#define osdep_vb_sequence(vb)	(to_vb2_v4l2_buffer(vb)->sequence)

/* queue_setup() gets no format; the memops find the buffer manager through the queue (vb2_get_drv_priv) */
#define OSDEP_QUEUE_SETUP_FMT
typedef struct device *osdep_alloc_ctx_t;
#define osdep_set_alloc_ctx(ctxs, ctx)	do { } while (0)

/* buf_finish and stop_streaming return nothing */
#define OSDEP_VB2_NORET(fn, type)	static void fn##_noret(type *p) { fn(p); }
#define osdep_vb2_noret(fn)		fn##_noret
/* vb2 drops and retakes q->lock itself while DQBUF waits */
#define OSDEP_VB2_WAIT_OPS(unlock, lock)
#define osdep_vb2_queue_lock(q, l)	((q)->lock = (l))
#define osdep_vb2_queue_clock(q)	((q)->timestamp_flags)
#define osdep_vb2_qbuf(q, b)		vb2_qbuf(q, NULL, b)

/* no priority ioctls, no controls on the channel nodes; the core makes CROPCAP, G_CROP, S_CROP out of the selection calls */
#define OSDEP_IOCTL_PRIORITY_OPS(g, s)
#define OSDEP_IOCTL_CTRL_OPS(g, s)
#define OSDEP_IOCTL_CROP_OPS(cap, g, s, g_sel, s_sel)	.vidioc_g_selection = g_sel, .vidioc_s_selection = s_sel,

/* every video node's file is a v4l2_fh */
#define osdep_chan_fh_open(file)	v4l2_fh_open(file)
#define osdep_chan_fh_release(file)	v4l2_fh_release(file)

#else /* 3.10 */

#define OSDEP_VB2_BUFFER(vb)	struct vb2_buffer vb

static inline void osdep_vb_stamp_raw(struct vb2_buffer *vb)
{
	struct timespec ts;

	getrawmonotonic(&ts);
	vb->v4l2_buf.timestamp.tv_sec = ts.tv_sec;
	vb->v4l2_buf.timestamp.tv_usec = ts.tv_nsec / 1000;
}
#define osdep_vb_sequence(vb)	((vb)->v4l2_buf.sequence)

#define OSDEP_QUEUE_SETUP_FMT	const struct v4l2_format *fmt,
typedef void *osdep_alloc_ctx_t;
#define osdep_set_alloc_ctx(ctxs, ctx)	((ctxs)[0] = (ctx))

#define OSDEP_VB2_NORET(fn, type)
#define osdep_vb2_noret(fn)		fn
#define OSDEP_VB2_WAIT_OPS(unlock, lock)	.wait_prepare = unlock, .wait_finish = lock,
#define osdep_vb2_queue_lock(q, l)	do { } while (0)
#define osdep_vb2_queue_clock(q)	((q)->timestamp_type)
#define osdep_vb2_qbuf(q, b)		vb2_qbuf(q, b)

#define OSDEP_IOCTL_PRIORITY_OPS(g, s)	.vidioc_g_priority = g, .vidioc_s_priority = s,
#define OSDEP_IOCTL_CTRL_OPS(g, s)	.vidioc_g_ctrl = g, .vidioc_s_ctrl = s,
#define OSDEP_IOCTL_CROP_OPS(cap, g, s, g_sel, s_sel)	.vidioc_cropcap = cap, .vidioc_g_crop = g, .vidioc_s_crop = s,

/* an open channel node has a file handle of its own */
struct frame_channel_fh {
	enum v4l2_priority prio;
};
static inline int osdep_chan_fh_open(struct file *file)
{
	struct frame_channel_fh *fh = kzalloc(sizeof(*fh), GFP_KERNEL);

	if (!fh)
		return -ENOMEM;
	file->private_data = fh;
	fh->prio = V4L2_PRIORITY_DEFAULT;
	return 0;
}
static inline void osdep_chan_fh_release(struct file *file)
{
	if (file->private_data) {
		kfree(file->private_data);
		file->private_data = NULL;
	}
}

#endif

/*#define TX_ISP_FRAME_CHANNEL_BUFFER_MAX (26 * 1024 * 1024)*/

// If the system mem is smaller, reserved 4M mem.
#define TX_ISP_FRAME_CHANNEL_BUFFER_MAX (4 * 1024 * 1024)

extern const struct vb2_mem_ops frame_channel_vb2_memops;

struct vb2_mmap_conf {
    struct device *dev;
    void *vaddr;
    dma_addr_t paddr;
    unsigned long size;
    unsigned long used;
};

struct vb2_dc_conf {
    struct device *dev;

    /* MMAP related */
    int mmap_enable;
    struct vb2_mmap_conf mmap;

    /* USERPTR related */
    int tlb_enable;
    void *tlb;

    struct mutex mlock;
};

struct vb2_dc_buf {
    struct vb2_dc_conf *conf;
    void *vaddr;
    dma_addr_t paddr;
//	enum dma_data_direction dma_dir;
    unsigned long size;

    /* MMAP related */
    struct vb2_vmarea_handler handler;
#ifdef TX_ISP_T20_K7
    refcount_t refcount;	/* vb2_vmarea_handler.refcount is a refcount_t */
#else
    atomic_t refcount;
#endif

    /* USERPTR related */
    struct vm_area_struct *vma;
};

void *frame_buffer_manager_create(struct device *dev);
int frame_buffer_manager_cleanup(void *alloc_ctx);
int frame_buffer_mmap_check(void *alloc_ctx, unsigned int count, unsigned long size);
int frame_channel_dmabuf_resolver_register(void);
void frame_channel_dmabuf_resolver_unregister(void);

#endif/* __TX_ISP_VIDEOBUF_H__ */
