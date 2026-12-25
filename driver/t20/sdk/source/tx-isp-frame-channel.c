#include <linux/module.h>
#include "../../../include/tx_isp/tx_isp_load_stats.h"
#define APICAL_LS_WORK_QBUF_SYNC	18	/* openimp #1098 P3 */
#include <linux/kernel.h>
#include <linux/version.h>
#include <linux/types.h>
#include <linux/errno.h>
#include <linux/err.h>
#include <linux/bug.h>
#include <linux/io.h>
#include <linux/interrupt.h>
#include <linux/device.h>
#include <linux/dma-mapping.h>
//#include <linux/platform_device.h>
#include <linux/list.h>
#include <linux/slab.h>
#include <linux/delay.h>
#include <linux/syscalls.h>
#include <linux/fs.h>

#include "tx-isp-frame-channel.h"
#include "tx-isp-videobuf.h"
#include "tx-isp-debug.h"
#include "tx_isp/tx_isp_guard.h"
#include "tx-isp-t2x-fifo.h"

/* 0: log QBUF buffers outside rmem but accept them (pre-guard behaviour). */
static bool frame_channel_qbuf_guard = true;
module_param_named(qbuf_guard, frame_channel_qbuf_guard, bool, 0644);
MODULE_PARM_DESC(qbuf_guard, "Reject framechan QBUF buffers outside rmem (default 1)");
//#include "tx-isp-csi.h"
//#include "tx-isp-vic.h"

static int frame_channel_video_irq_notify(frame_chan_vdev_t  *vdev, u32 phyaddr, bool *handled)
{
	unsigned long flags;
	struct frame_channel_video_buffer *buf = NULL;
	struct frame_channel_video_buffer *pos = NULL;

/*	if(atomic_read(&vdev->state) != TX_ISP_STATE_RUN){
		printk("vdev->state is stop \n");
		return 0;
	}
*/
	spin_lock_irqsave(&vdev->slock, flags);
	list_for_each_entry(pos, &vdev->active_list, entry){
		if(pos->buf.addr == phyaddr){
			buf = pos;
			list_del_init(&buf->entry);
			break;
		}
	}
#if 0
	if (!list_empty(&vdev->active_list)){
		buf = list_entry(vdev->active_list.next,
				struct frame_channel_video_buffer, entry);
		list_del(&buf->entry);
	}
#endif
	spin_unlock_irqrestore(&vdev->slock, flags);
	if(buf && buf->vb.state == VB2_BUF_STATE_ACTIVE){
#ifdef TX_ISP_T20_K7
		/* vb2 keeps the time stamp in ns, the sequence in the v4l2 view;
		 * openimp #1857: CLOCK_MONOTONIC_RAW like stock getrawmonotonic
		 * (tx-isp-t20.ko 0x21d8, t10 0x2098) and the 3.10 path below */
		buf->vb.timestamp = ktime_get_raw_ns();
		buf->vb_v4l2.sequence = vdev->out_frames++;
#else
		struct timespec ts;
		getrawmonotonic(&ts);

		buf->vb.v4l2_buf.timestamp.tv_sec = ts.tv_sec;
		buf->vb.v4l2_buf.timestamp.tv_usec = ts.tv_nsec / 1000;

		buf->vb.v4l2_buf.sequence = vdev->out_frames++;
#endif
		vb2_buffer_done(&buf->vb, VB2_BUF_STATE_DONE);
		complete(&vdev->comp);
	//	printk("bufdone chan%d buf.index = %d\n", vdev->index, buf->vb.v4l2_buf.index);
	}else{
		vdev->lose_frames++;
	//	printk("lose frame  chan%d \n", vdev->index);
	}

	return 0;
}

#ifdef TX_ISP_T20_K7
static int frame_channel_vb2_queue_setup(struct vb2_queue *vq,
			unsigned int *nbuffers, unsigned int *nplanes, unsigned int sizes[],
			struct device *alloc_devs[])
#else
static int frame_channel_vb2_queue_setup(struct vb2_queue *vq, const struct v4l2_format *fmt,
			unsigned int *nbuffers, unsigned int *nplanes, unsigned int sizes[],
			void *alloc_ctxs[])
#endif
{
	frame_chan_vdev_t *vdev = vb2_get_drv_priv(vq);
	struct frame_channel_attribute *attr = &vdev->attr;
	struct v4l2_format *output = &attr->output;
	unsigned int size;
	int ret = ISP_SUCCESS;

	/*
	* 判断nbuffers 是否大于我们的最高限制。
	* 主要负责nplanes 和 相应size[]，alloc_ctxs[] 的设置
	* 目前暂时都是单plane操作。
	*/
	size = output->fmt.pix.sizeimage;

	*nplanes = 1;
	sizes[0] = size;
#ifndef TX_ISP_T20_K7
	/* 7.x: the memops find vdev->vbm through the queue (vb2_get_drv_priv) */
	alloc_ctxs[0] = vdev->vbm;
#endif

//	printk("~~~~~~~~ %s[%d] size = %d ~~~~~~~~~~\n",__func__,__LINE__,size);
	INIT_LIST_HEAD(&vdev->active_list);
	return ret;
}

static int frame_channel_vb2_buffer_init(struct vb2_buffer *vb)
{
	/*
	* 如果MMAP，只会调用一次。
	* 如果USERPTR，driver可以初始化一些私有变量
	*/
	frame_chan_vdev_t *vdev = vb2_get_drv_priv(vb->vb2_queue);
	struct frame_channel_video_buffer *buf =
		container_of(vb, struct frame_channel_video_buffer, vb);
	buf->buf.priv = vdev;
	/* "not queued" must be detectable (buffer_cleanup, queue_buffer) */
	INIT_LIST_HEAD(&buf->entry);
	INIT_LIST_HEAD(&buf->buf.entry);

	return 0;
}

static void frame_channel_vb2_buffer_cleanup(struct vb2_buffer *vb)
{
	/*
	 * openimp #467: vb2 frees the buffer after this call (REQBUFS of the
	 * next streamer, USERPTR change, queue release).  An entry left on
	 * vdev->active_list or on the core channel FIFO (stream-on refused,
	 * core stopped the channel first, ...) then pointed to freed memory;
	 * the next REQBUFS reused the same address and the next QBUF linked it
	 * twice, and the frame IRQ (isp_configure_base_addr -> pop_buffer_fifo)
	 * did a list_del on a poisoned entry (BadVA 00200200, panic, reset).
	 * Unlink it from both lists here.
	 */
	frame_chan_vdev_t *vdev = vb2_get_drv_priv(vb->vb2_queue);
	struct frame_channel_video_buffer *buf =
		container_of(vb, struct frame_channel_video_buffer, vb);
	struct isp_private_ioctl ioctl;
	unsigned long flags;

	spin_lock_irqsave(&vdev->slock, flags);
	if (tx_isp_t2x_entry_linked(&buf->entry)) {
		list_del_init(&buf->entry);
		pr_warn_ratelimited("tx-isp: chan%d: freed buffer %d was still on the active list (#467)\n",
#ifdef TX_ISP_T20_K7
				    vdev->index, vb->index);
#else
				    vdev->index, vb->v4l2_buf.index);
#endif
	}
	spin_unlock_irqrestore(&vdev->slock, flags);

	ioctl.dir = TX_ISP_PRIVATE_IOCTL_SET;
	ioctl.cmd = TX_ISP_T2X_PRIVATE_IOCTL_FRAME_CHAN_FREE_BUFFER;
	ioctl.value = (int)buf;
	v4l2_subdev_call(vdev->parent, core, ioctl, VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);
}

#define TX_ISP_VIDEO_BUFFER_CACHE (1<<31)
static int frame_channel_vb2_buffer_prepare(struct vb2_buffer *vb)
{
	frame_chan_vdev_t *vdev = vb2_get_drv_priv(vb->vb2_queue);
	struct frame_channel_video_buffer *buf =
		container_of(vb, struct frame_channel_video_buffer, vb);
#ifdef TX_ISP_T20_K7
	/* vb2 keeps the queued memory type and index in the vb2_buffer */
	struct v4l2_buffer v4l2_view = { .index = vb->index, .memory = vb->memory };
	struct v4l2_buffer *v4l2_buf = &v4l2_view;
#else
	struct v4l2_buffer *v4l2_buf = &vb->v4l2_buf;
#endif
	struct frame_channel_attribute *attr = &vdev->attr;
	struct v4l2_format *output = &attr->output;
	/* vbm is the vb2_dc_conf; its dev is the ISP platform device. */
	struct device *dev = ((struct vb2_dc_conf *)vdev->vbm)->dev;
	unsigned long size = output->fmt.pix.sizeimage;
	void * addr = NULL;
	int ret = ISP_SUCCESS;

	/* 目前是单plane操作 */
	if (vb2_plane_size(vb, 0) < size) {
		ISP_PRINT(ISP_ERROR_LEVEL,"Data will not fit into plane (%lu < %lu)\n",
				vb2_plane_size(vb, 0), size);
		return -EINVAL;
	}
	if(v4l2_buf->memory == V4L2_MEMORY_USERPTR){
		addr = vb2_plane_vaddr(vb, 0);
		/*
		 * USERPTR "addresses" are physical rmem addresses from
		 * libimp/OpenIMP (see tx_isp_guard.h). MMAP buffers come from
		 * the driver's own coherent pool and are not checked.
		 */
		if (tx_isp_qbuf_phys_check((u32)(uintptr_t)addr, size)) {
			ret = tx_isp_qbuf_reject("tx-isp-t20", vdev->index,
						 v4l2_buf->index,
						 (u32)(uintptr_t)addr, size,
						 frame_channel_qbuf_guard);
			if (ret)
				return ret;
		}
	}else if(v4l2_buf->memory == V4L2_MEMORY_MMAP){
		addr = vb2_plane_cookie(vb, 0);
	}else{
		ISP_PRINT(ISP_ERROR_LEVEL,"%s[%d] memory is invalid!\n", __func__, __LINE__);
		ret = -EINVAL;
	}

	/*
	 * openimp #1098 P3: the whole-frame invalidate per QBUF stays (the
	 * vendor does the same and OpenIMP reads frames through a cached rmem
	 * mapping: IVS, software OSD, snapshots).  Its cost is counted in
	 * load-stats work slot 18 so a device run can decide on a range-based
	 * invalidate; QEMU does not model caches.
	 */
//	if(v4l2_buf->flags & TX_ISP_VIDEO_BUFFER_CACHE)
	{
		u64 ls_start = tx_ls_work_begin();

		if(v4l2_buf->memory == V4L2_MEMORY_USERPTR){
			dma_sync_single_for_device(dev, (dma_addr_t)addr, size, DMA_FROM_DEVICE);
//			dma_cache_sync(NULL, (void *)addr, size, DMA_FROM_DEVICE);
		}else if(v4l2_buf->memory == V4L2_MEMORY_MMAP){
			dma_sync_single_for_device(dev, (dma_addr_t)addr, size, DMA_FROM_DEVICE);
		}else{
			ISP_PRINT(ISP_ERROR_LEVEL,"%s[%d] memory is invalid!\n", __func__, __LINE__);
			ret = -EINVAL;
		}
		tx_ls_work_end(APICAL_LS_WORK_QBUF_SYNC, ls_start);
	}
//	printk("~~~~ %s[%d] index = %d addr = 0x%08x ~~~~\n",__func__,__LINE__, v4l2_buf->index, (unsigned int)addr);
	buf->buf.addr = (unsigned int)addr;
	return ret;
}

static int frame_channel_vb2_buffer_finish(struct vb2_buffer *vb)
{
	frame_chan_vdev_t *vdev = vb2_get_drv_priv(vb->vb2_queue);
	struct frame_channel_video_buffer *buf =
		container_of(vb, struct frame_channel_video_buffer, vb);
	struct frame_channel_attribute *attr = &vdev->attr;
	struct v4l2_format *output = &attr->output;
	unsigned long size = output->fmt.pix.sizeimage;

	/*
	 * buf_prepare checked plane size >= sizeimage at QBUF time, but the
	 * format can change after the buffer was queued; the payload must
	 * never exceed the plane (vb2 warns on later kernels).
	 */
	if (size > vb2_plane_size(&buf->vb, 0))
		size = vb2_plane_size(&buf->vb, 0);
	vb2_set_plane_payload(&buf->vb, 0, size);

	return 0;
}

static void frame_channel_vb2_buffer_queue(struct vb2_buffer *vb)
{
	frame_chan_vdev_t *vdev = vb2_get_drv_priv(vb->vb2_queue);
	struct frame_channel_video_buffer *buf =
		container_of(vb, struct frame_channel_video_buffer, vb);
	struct v4l2_subdev *parent = vdev->parent;
	unsigned long flags;
	struct isp_private_ioctl ioctl;
	int ret = ISP_SUCCESS;

//	ISP_PRINT(ISP_INFO_LEVEL,"%s==========%d\n", __func__, __LINE__);
	spin_lock_irqsave(&vdev->slock, flags);
	if (!tx_isp_t2x_entry_linked(&buf->entry))	/* #467: never link twice */
		list_add_tail(&buf->entry, &vdev->active_list);
	spin_unlock_irqrestore(&vdev->slock, flags);

//	ISP_PRINT(ISP_INFO_LEVEL,"%s[%d] %p\n", __func__, __LINE__, &buf->buf);
	ioctl.dir = TX_ISP_PRIVATE_IOCTL_SET;
	ioctl.cmd = TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_QUEUE_BUFFER;
	ioctl.value = (int)buf;
	ret = v4l2_subdev_call(parent, core, ioctl, VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);
}

static void frame_channel_vb2_drop_queued(frame_chan_vdev_t *vdev)
{
	struct frame_channel_video_buffer *buf, *tmp;
	struct isp_private_ioctl ioctl;
	unsigned long flags;
	LIST_HEAD(done);

	spin_lock_irqsave(&vdev->slock, flags);
	list_splice_init(&vdev->active_list, &done);
	spin_unlock_irqrestore(&vdev->slock, flags);
	list_for_each_entry_safe(buf, tmp, &done, entry) {
		list_del_init(&buf->entry);
		ioctl.dir = TX_ISP_PRIVATE_IOCTL_SET;
		ioctl.cmd = TX_ISP_T2X_PRIVATE_IOCTL_FRAME_CHAN_FREE_BUFFER;
		ioctl.value = (int)buf;
		v4l2_subdev_call(vdev->parent, core, ioctl, VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);
	}
}

static int frame_channel_vb2_start_streaming(struct vb2_queue *vq, unsigned int count)
{
	frame_chan_vdev_t *vdev = vb2_get_drv_priv(vq);
	struct v4l2_subdev *parent = vdev->parent;
	struct isp_private_ioctl ioctl;
	int ret = ISP_SUCCESS;
	unsigned long flags;

	if(atomic_read(&vdev->state) != TX_ISP_STATE_START){
		ret = -EBUSY;
		goto refused;
	}
#ifdef TX_ISP_T20_K7
	/* stop_streaming() completed all LISTEN_BUF waiters: count afresh */
	reinit_completion(&vdev->comp);
#endif
	ioctl.dir = TX_ISP_PRIVATE_IOCTL_SET;
	ioctl.cmd = TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_STREAM_ON;
	ioctl.value = (int)vdev;
	ret = v4l2_subdev_call(parent, core, ioctl, VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);
	if(ret == ISP_SUCCESS){
		spin_lock_irqsave(&vdev->slock, flags);
		atomic_set(&vdev->state, TX_ISP_STATE_RUN);
		spin_unlock_irqrestore(&vdev->slock, flags);
	} else {
refused:
		/*
		 * #467: vb2 3.10 cancels a refused stream-on without
		 * stop_streaming(), but buf_queue already put every queued
		 * buffer on active_list and the core FIFO: take them back.
		 */
		frame_channel_vb2_drop_queued(vdev);
	}
	ISP_PRINT(ISP_INFO_LEVEL,"%s==========%d\n", __func__, __LINE__);
	return ret;
}

static int frame_channel_vb2_stop_streaming(struct vb2_queue *vq)
{
	frame_chan_vdev_t *vdev = vb2_get_drv_priv(vq);
	struct v4l2_subdev *parent = vdev->parent;
	struct frame_channel_video_buffer *buf;
	struct frame_channel_video_buffer *tmp;
	struct isp_private_ioctl ioctl;
	LIST_HEAD(done);
	int ret = ISP_SUCCESS;
	unsigned long flags;

	/*
	 * #467: always tell the core, also when this channel is not RUN: the
	 * core stops a stopped channel cheaply and empties its FIFO, so no
	 * buffer vb2 is about to take back stays queued there.
	 */
	ioctl.dir = TX_ISP_PRIVATE_IOCTL_SET;
	ioctl.cmd = TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_STREAM_OFF;
	ioctl.value = (int)vdev;
	if(atomic_read(&vdev->state) == TX_ISP_STATE_RUN){
		ret = v4l2_subdev_call(parent, core, ioctl, VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);
		if(ret == ISP_SUCCESS){
			spin_lock_irqsave(&vdev->slock, flags);
			atomic_set(&vdev->state, TX_ISP_STATE_START);
			spin_unlock_irqrestore(&vdev->slock, flags);
		}
		ISP_PRINT(ISP_INFO_LEVEL,"%s==========%d\n", __func__, __LINE__);
	}else{
		v4l2_subdev_call(parent, core, ioctl, VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);
		ret = atomic_read(&vdev->state) == TX_ISP_STATE_START ? ISP_SUCCESS : -EINVAL;
	}

	/*
	 * vb2 expects every buffer handed to the driver back before
	 * stop_streaming() returns; frames the ISP never completed are still
	 * on the active list.  Return them with an error state.
	 */
	spin_lock_irqsave(&vdev->slock, flags);
	list_splice_init(&vdev->active_list, &done);
	spin_unlock_irqrestore(&vdev->slock, flags);
	list_for_each_entry_safe(buf, tmp, &done, entry){
		list_del_init(&buf->entry);
		if (buf->vb.state == VB2_BUF_STATE_ACTIVE)
			vb2_buffer_done(&buf->vb, VB2_BUF_STATE_ERROR);
	}
#ifdef TX_ISP_T20_K7
	/* wake a LISTEN_BUF waiter: no frame comes any more (openimp #1599) */
	complete_all(&vdev->comp);
#endif
	return ret;
}

/*
 * openimp #1091 (beyond vendor, hardening): QBUF and DQBUF now run under
 * the channel's vfd->lock (vdev->mlock) like every other ioctl of the node.
 * vb2 in 3.10 expects the driver to serialise its queue calls: vb2_qbuf
 * adds to q->queued_list and vb2_dqbuf deletes from it without a lock of
 * their own, and OpenIMP queues released frames from the consumer threads
 * while the frame-source thread dequeues.  A blocking DQBUF must not hold
 * the lock while it sleeps: vb2 calls wait_prepare before and wait_finish
 * after the wait, which drop and retake mlock (the standard vb2 pattern).
 * The vendor (SDK tx-isp-frame-channel.c) disabled the ioctl locking for
 * both and left these empty.
 */
static void frame_channel_vb2_lock(struct vb2_queue *vq)
{
	frame_chan_vdev_t *vdev = vb2_get_drv_priv(vq);

	mutex_lock(&vdev->mlock);
}

static void frame_channel_vb2_unlock(struct vb2_queue *vq)
{
	frame_chan_vdev_t *vdev = vb2_get_drv_priv(vq);

	mutex_unlock(&vdev->mlock);
}

#ifdef TX_ISP_T20_K7
/* 7.x: buf_finish and stop_streaming return nothing */
static void frame_channel_vb2_buffer_finish_k7(struct vb2_buffer *vb)
{
	frame_channel_vb2_buffer_finish(vb);
}

static void frame_channel_vb2_stop_streaming_k7(struct vb2_queue *vq)
{
	frame_channel_vb2_stop_streaming(vq);
}

#endif

static struct vb2_ops frame_channel_vb2_qops = {
	.queue_setup		= frame_channel_vb2_queue_setup,
	.buf_init		= frame_channel_vb2_buffer_init,
	.buf_cleanup		= frame_channel_vb2_buffer_cleanup,
	.buf_prepare		= frame_channel_vb2_buffer_prepare,
#ifdef TX_ISP_T20_K7
	.buf_finish		= frame_channel_vb2_buffer_finish_k7,
#else
	.buf_finish		= frame_channel_vb2_buffer_finish,
#endif
	.buf_queue		= frame_channel_vb2_buffer_queue,
#ifndef TX_ISP_T20_K7
	/* 7.x: vb2 drops and retakes q->lock (vdev->mlock) itself */
	.wait_prepare		= frame_channel_vb2_unlock,
	.wait_finish		= frame_channel_vb2_lock,
#endif
	.start_streaming	= frame_channel_vb2_start_streaming,
#ifdef TX_ISP_T20_K7
	.stop_streaming		= frame_channel_vb2_stop_streaming_k7,
#else
	.stop_streaming		= frame_channel_vb2_stop_streaming,
#endif
};

static int frame_channel_vidioc_querycap(struct file *file, void  *priv,
		struct v4l2_capability *cap)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	ISP_PRINT(ISP_INFO_LEVEL,"%s==========%d\n", __func__, __LINE__);

	strcpy(cap->driver, "frame_channel");
	strcpy(cap->card, "frame_channel");
	strlcpy(cap->bus_info, vdev->parent->v4l2_dev->name, sizeof(cap->bus_info));
	cap->version = 0x00000001;
	cap->capabilities = V4L2_CAP_VIDEO_CAPTURE | V4L2_CAP_STREAMING;
	return 0;
}
/**
* frame_channel_vidioc_g_priority() - get priority handler
* @file: file ptr
* @priv: file handle
* @prio: ptr to v4l2_priority structure
*/
static int frame_channel_vidioc_g_priority(struct file *file, void *priv,
                          enum v4l2_priority *prio)
{
//	frame_chan_vdev_t *vdev = video_drvdata(file);
//	*prio = v4l2_prio_max(&vdev->prio);
	return 0;
}
/**
* frame_channel_vidioc_s_priority() - set priority handler
* @file: file ptr
* @priv: file handle
* @prio: ptr to v4l2_priority structure
*/
static int frame_channel_vidioc_s_priority(struct file *file, void *priv, enum v4l2_priority p)
{
//	frame_chan_vdev_t *vdev = video_drvdata(file);
//	struct frame_channel_fh *fh = priv;
//	return v4l2_prio_change(&vdev->prio, &fh->prio, p);
	return 0;
}

static int frame_channel_vidioc_enum_fmt_vid_cap(struct file *file, void  *priv,
		struct v4l2_fmtdesc *f)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	struct v4l2_subdev *parent = vdev->parent;
	struct isp_private_ioctl ioctl;
	int ret = ISP_SUCCESS;

	ISP_PRINT(ISP_INFO_LEVEL,"%s==========%d\n", __func__, __LINE__);
	vdev->fmtdesc = f;
	ioctl.dir = TX_ISP_PRIVATE_IOCTL_GET;
	ioctl.cmd = TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_ENUM_FMT;
	ioctl.value = (int)vdev;
	ret = v4l2_subdev_call(parent, core, ioctl, VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);
	if(ret == ISP_SUCCESS)
		f->type = vdev->vbq.type;
	return ret;
}

static int frame_channel_vidioc_g_fmt_vid_cap(struct file *file, void *priv,
		struct v4l2_format *f)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	struct v4l2_format	*out = &vdev->attr.output;
#if 0
	f->fmt.pix.pixelformat = output->fmt.pix.pixelformat;
#else
	memcpy(f, &vdev->attr.output, sizeof(*f));
	f->fmt.pix.priv = 0;	/* #1959 A-10: the core keeps a kernel pointer there */
#endif
	pr_debug("%s[%d] pixformat = 0x%08x width = %d height = %d lineoffset = %d sizeimage = %d\n", __func__, __LINE__,
	out->fmt.pix.pixelformat, out->fmt.pix.width, out->fmt.pix.height, out->fmt.pix.bytesperline, out->fmt.pix.sizeimage);
	pr_debug("%s[%d] pixformat = 0x%08x width = %d height = %d lineoffset = %d sizeimage = %d\n", __func__, __LINE__,
	f->fmt.pix.pixelformat, f->fmt.pix.width, f->fmt.pix.height, f->fmt.pix.bytesperline, f->fmt.pix.sizeimage);
	pr_debug("%s[%d] g_fmt is ok!\n", __func__, __LINE__);
	return ISP_SUCCESS;
}

static int frame_channel_vidioc_try_fmt_vid_cap(struct file *file, void *priv,
		struct v4l2_format *f)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	struct frame_channel_attribute *attr = &vdev->attr;
	struct isp_private_ioctl ioctl;
	int ret = ISP_SUCCESS;

	ISP_PRINT(ISP_INFO_LEVEL,"%s[%d] f->fmt.pix.width = %d, f->fmt.pix.height = %d\n",
			__func__, __LINE__, f->fmt.pix.width, f->fmt.pix.height);

	if (f->fmt.pix.field == V4L2_FIELD_ANY)
		f->fmt.pix.field = V4L2_FIELD_INTERLACED;
	else if (V4L2_FIELD_INTERLACED != f->fmt.pix.field)
		return -EINVAL;
	v4l_bound_align_image(&f->fmt.pix.width,
			attr->min_width, attr->max_width, 3,
			&f->fmt.pix.height,
			attr->min_height, attr->max_height, 1, 0);
	if (f->fmt.pix.width  < attr->min_width || f->fmt.pix.width  > attr->max_width ||
			f->fmt.pix.height < attr->min_height || f->fmt.pix.height > attr->max_height) {
		ISP_PRINT(ISP_ERROR_LEVEL,"Invalid format (%dx%d)\n",
				f->fmt.pix.width, f->fmt.pix.height);
		return -EINVAL;
	}
	vdev->fmt = f;
	ioctl.dir = TX_ISP_PRIVATE_IOCTL_GET;
	ioctl.cmd = TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_TRY_FMT;
	ioctl.value = (int)vdev;
	ISP_PRINT(ISP_INFO_LEVEL,"%s[%d] f->fmt.pix.width = %d, f->fmt.pix.height = %d\n",
			__func__, __LINE__, f->fmt.pix.width, f->fmt.pix.height);
	ret = v4l2_subdev_call(vdev->parent, core, ioctl, VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);
	if(ret != ISP_SUCCESS) {
		ISP_PRINT(ISP_ERROR_LEVEL,"Format(0x%x) size(%dx%d) is unsupported\n",
				f->fmt.pix.pixelformat,
				f->fmt.pix.width,
				f->fmt.pix.height);
	}

	return ret;
}

static int frame_channel_vidioc_s_fmt_vid_cap(struct file *file, void *priv,
		struct v4l2_format *f)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	struct frame_channel_attribute *attr = &vdev->attr;
	struct isp_private_ioctl ioctl;
//	struct frame_channel_fih *fh = priv;
	struct vb2_queue *q = &vdev->vbq;
	int ret = ISP_SUCCESS;

	ISP_PRINT(ISP_INFO_LEVEL,"%s==========%d\n", __func__, __LINE__);
	/* check priority */
//	ret = v4l2_prio_check(&camdev->prio, fh->prio);
//	if(0 != ret)
//		return ret;
	if (vb2_is_streaming(q))
		return -EBUSY;

	/* The private IMP ABI programs DS scaling with a separate ioctl.  Public
	 * V4L2 applications reasonably expect S_FMT to be sufficient, so bridge
	 * the requested DS dimensions into that already-proven scaler operation
	 * before the core verifies the output geometry. */
	if (vdev->index != 0 &&
	    (f->fmt.pix.width != attr->output.fmt.pix.width ||
	     f->fmt.pix.height != attr->output.fmt.pix.height)) {
		if (f->fmt.pix.width < attr->min_width ||
		    f->fmt.pix.width > attr->max_width ||
		    f->fmt.pix.height < attr->min_height ||
		    f->fmt.pix.height > attr->max_height)
			return -EINVAL;
		attr->scaler.out_width = f->fmt.pix.width;
		attr->scaler.out_height = f->fmt.pix.height;
		attr->scaler_enable = 1;
		ioctl.dir = TX_ISP_PRIVATE_IOCTL_GET;
		ioctl.cmd = TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_SET_SCALER;
		ioctl.value = (int)vdev;
		ret = v4l2_subdev_call(vdev->parent, core, ioctl,
				       VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);
		if (ret != ISP_SUCCESS)
			return ret;
	}

	vdev->fmt = f;
	ret = frame_channel_vidioc_try_fmt_vid_cap(file, priv, f);
	if (ret != ISP_SUCCESS)
		return ret;
	/*set isp format */
	ioctl.dir = TX_ISP_PRIVATE_IOCTL_GET;
	ioctl.cmd = TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_SET_FMT;
	ioctl.value = (int)vdev;
	ret = v4l2_subdev_call(vdev->parent, core, ioctl, VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);
	if(ret != ISP_SUCCESS) {
		ISP_PRINT(ISP_ERROR_LEVEL,"Format(0x%x) size(%dx%d) is unsupported\n",
				f->fmt.pix.pixelformat,
				f->fmt.pix.width,
				f->fmt.pix.height);
	}
	return ret;
}

static int frame_channel_vidioc_cropcap(struct file *file, void *priv,
		struct v4l2_cropcap *a)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	struct frame_channel_attribute *attr = &vdev->attr;
	struct isp_private_ioctl ioctl;
	int ret = ISP_SUCCESS;

	ioctl.dir = TX_ISP_PRIVATE_IOCTL_GET;
	ioctl.cmd = TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_CROP_CAP;
	ioctl.value = (int)vdev;
	ret = v4l2_subdev_call(vdev->parent, core, ioctl, VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);
	if(ret != ISP_SUCCESS) {
		ISP_PRINT(ISP_INFO_LEVEL,"Don't support to Crop\n");
	}else{
		a->bounds = attr->bounds;
		a->defrect = attr->bounds;
		a->type				= vdev->vbq.type;
		a->pixelaspect.numerator	= 1;
		a->pixelaspect.denominator	= 1;
		ISP_PRINT(ISP_INFO_LEVEL,"CropCap: default rect is %dx%d\n",
				attr->bounds.width, attr->bounds.height);
	}
	return ret;
}

static int frame_channel_vidioc_g_crop(struct file *file, void *priv,
		struct v4l2_crop *a)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	struct frame_channel_attribute *attr = &vdev->attr;

	a->c = attr->crop;
	a->type	= vdev->vbq.type;

	return ISP_SUCCESS;
}

static int frame_channel_vidioc_s_crop(struct file *file, void *fh,
		const struct v4l2_crop *a)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	struct frame_channel_attribute *attr = &vdev->attr;
	struct v4l2_rect *bounds = &(attr->bounds);
	struct isp_private_ioctl ioctl;
	struct vb2_queue *q = &vdev->vbq;
	int ret = ISP_SUCCESS;

	if (vb2_is_streaming(q))
		return -EBUSY;

	if(a->type != vdev->vbq.type)
		return -EINVAL;

	/* The bounds are only filled in by VIDIOC_CROPCAP.  A caller that goes
	 * straight to S_CROP would otherwise be checked against 0x0 and every
	 * non-empty crop rejected; query the core for them on demand. */
	if ((a->c.width || a->c.height) &&
	    (bounds->width == 0 || bounds->height == 0)) {
		ioctl.dir = TX_ISP_PRIVATE_IOCTL_GET;
		ioctl.cmd = TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_CROP_CAP;
		ioctl.value = (int)vdev;
		ret = v4l2_subdev_call(vdev->parent, core, ioctl,
				       VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);
		if (ret != ISP_SUCCESS)
			return ret;
	}

	/* #1959 A-05: 64-bit sums (INT_MAX + 1 wrapped; on 7.x width / height are __u32) */
	if(a->c.top < 0|| a->c.left < 0 || a->c.width < 0 || a->c.height < 0
		|| (s64)a->c.left + a->c.width > bounds->width ||
		(s64)a->c.top + a->c.height > bounds->height){
		printk("%s[%d] the parameter is invalid! chan%d crop %dx%d+%d+%d bounds %dx%d\n",
		       __func__, __LINE__, vdev->index, a->c.width, a->c.height,
		       a->c.left, a->c.top, bounds->width, bounds->height);
		return -EINVAL;
	}

//	memcpy(&attr->crop, a->c,  sizeof(struct v4l2_rect));
	if(a->c.width && a->c.height)
		attr->crop_enable = 1;
	else
		attr->crop_enable = 0;
	attr->crop = a->c;
	ioctl.dir = TX_ISP_PRIVATE_IOCTL_SET;
	ioctl.cmd = TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_SET_CROP;
	ioctl.value = (int)vdev;
	ret = v4l2_subdev_call(vdev->parent, core, ioctl, VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);
	return ret;
}

static int frame_channel_vidioc_reqbufs(struct file *file, void *priv,
		struct v4l2_requestbuffers *p)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	struct vb2_queue *q = &vdev->vbq;
	int ret = 0;
	ISP_PRINT(ISP_INFO_LEVEL,"%s[%d]\n", __func__, __LINE__);
	if(p->type != q->type){
		ISP_PRINT(ISP_ERROR_LEVEL,"%s[%d] req->type = %d, queue->type = %d\n", __func__, __LINE__,
					p->type, q->type);
		return -EINVAL;
	}

	if (p->memory == V4L2_MEMORY_MMAP && p->count) {
		ret = frame_buffer_mmap_check(vdev->vbm, p->count,
					      vdev->attr.output.fmt.pix.sizeimage);
		if (ret)
			return ret;
	}
	ret = vb2_reqbufs(&vdev->vbq, p);
	if(!ret){
		vdev->reqbufs = p->count;
	}
	return ret;
}

static int frame_channel_vidioc_querybuf(struct file *file, void *priv,
		struct v4l2_buffer *p)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	ISP_PRINT(ISP_INFO_LEVEL,"%s==========%d\n", __func__, __LINE__);
	return vb2_querybuf(&vdev->vbq, p);
}

static int frame_channel_vidioc_expbuf(struct file *file, void *priv,
		struct v4l2_exportbuffer *p)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);

	return vb2_expbuf(&vdev->vbq, p);
}

static int frame_channel_vidioc_qbuf(struct file *file, void *priv,
		struct v4l2_buffer *p)
{
	int ret;
	frame_chan_vdev_t *vdev = video_drvdata(file);
	ISP_PRINT(ISP_INFO_LEVEL,"%s==========%d\n", __func__, __LINE__);
#ifdef TX_ISP_T20_K7
	ret = vb2_qbuf(&vdev->vbq, NULL, p);
#else
	ret = vb2_qbuf(&vdev->vbq, p);
#endif
//	printk("+++ Qbuf: chan%d buf.index = %d\n", vdev->index, p->index);
	return ret;
}

static int frame_channel_vidioc_dqbuf(struct file *file, void *priv,
		struct v4l2_buffer *p)
{
	int ret;
	frame_chan_vdev_t *vdev = video_drvdata(file);
	ISP_PRINT(ISP_INFO_LEVEL,"%s==========%d\n", __func__, __LINE__);
	ret = vb2_dqbuf(&vdev->vbq, p, file->f_flags & O_NONBLOCK);
//	printk("--- DQbuf: chan%d buf.index = %d\n", vdev->index, p->index);
	return ret;
}
/* static unsigned int irq_read(unsigned int offset) */
/* { */
/* 	return *(volatile unsigned int *)(0xb3320000 + 0xc); */
/* } */
static int frame_channel_vidioc_streamon(struct file *file, void *priv,
		enum v4l2_buf_type i)
{
	int ret = 0;
	frame_chan_vdev_t *vdev = video_drvdata(file);
	ISP_PRINT(ISP_INFO_LEVEL,"%s==========%d\n", __func__, __LINE__);

	if(atomic_read(&vdev->state) != TX_ISP_STATE_START){
		return -EBUSY;
	}
	vdev->out_frames = 0;
	vdev->lose_frames = 0;
	INIT_COMPLETION(vdev->comp);
	ret = vb2_streamon(&vdev->vbq, i);
//	check_csi_error();
//	check_vic_error();
/* 			for(i = 0;i<10;i++){ */
/* 				while(((irq_read(0xc)&0x10000)!=0x10000)){ */
/* 				printk("1111111111111111111111111111\n"); */
/* 				} */
/* 				printk("2222222222222  0x%08x  2222222222222222\n", */
/* 				       (irq_read(0xc))); */
/* 				*(volatile unsigned int *)(0xb3320000 + 4) = 0x10001; */

/* } */

/* //	irq_write(IRQ_CLR_1, 0x10001); */
/* 		printk("vic------------start\n"); */


	return ret;
}

static int frame_channel_vidioc_streamoff(struct file *file, void *priv,
		enum v4l2_buf_type i)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	struct frame_channel_attribute *attr = &vdev->attr;
	int ret = 0;
	ISP_PRINT(ISP_INFO_LEVEL,"%s==========%d\n", __func__, __LINE__);
	attr->crop_enable = 0;
	attr->scaler_enable = 0;
	attr->frame_rate = 0;
	ret = vb2_streamoff(&vdev->vbq, i);
	/* reset some public parameters */
	memset(&attr->crop, 0, sizeof(attr->crop));
	memset(&attr->scaler, 0, sizeof(attr->scaler));
//	memset(&attr->output, 0, sizeof(attr->output));
	return ret;
}

static int frame_channel_vidioc_s_ctrl(struct file *file, void *priv,
		struct v4l2_control *ctrl)
{
	int ret = 0;
	return ret;
}

static int frame_channel_vidioc_g_ctrl(struct file *file, void *priv,
		struct v4l2_control *ctrl)
{
	int ret = 0;
	return ret;
}
static int frame_channel_vidioc_s_parm(struct file *file, void *priv,
		struct v4l2_streamparm *parm)
{
	int ret = 0;
	return ret;

}

static int frame_channel_vidioc_g_parm(struct file *file, void *priv,
		struct v4l2_streamparm *parm)
{
	int ret = 0;
	return ret;
}

static inline long frame_channel_scaler_capture(frame_chan_vdev_t *vdev, void *arg)
{
	struct frame_channel_attribute *attr = &vdev->attr;
	struct frame_image_scalercap *scalercap = &attr->scalercap;
	struct isp_private_ioctl ioctl;
	long ret = ISP_SUCCESS;


	ioctl.dir = TX_ISP_PRIVATE_IOCTL_GET;
	ioctl.cmd = TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_SCALER_CAP;
	ioctl.value = (int)vdev;
	ret = v4l2_subdev_call(vdev->parent, core, ioctl, VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);
	if(ret == ISP_SUCCESS) {
	//	printk("&&&&&&& %s[%d] arg = %p *arg = 0x%08x  &&&&&&\n", __func__,__LINE__,arg, *(unsigned int*)arg);
		memcpy(arg, scalercap, sizeof(*scalercap));
	}
	return ret;
}

static inline long frame_channel_set_scaler_info(frame_chan_vdev_t *vdev, void *arg)
{
	struct frame_channel_attribute *attr = &vdev->attr;
	struct frame_image_scaler *scaler = &attr->scaler;
	struct frame_image_scalercap *scalercap = &attr->scalercap;
	struct isp_private_ioctl ioctl;
	struct vb2_queue *q = &vdev->vbq;
	long ret = ISP_SUCCESS;

	if (vb2_is_streaming(q))
		return -EBUSY;

	memcpy(scaler, arg, sizeof(*scaler));

//	attr->scaler = scaler;
	if(scaler->out_width && scaler->out_height)
		attr->scaler_enable = 1;
	else
		attr->scaler_enable = 0;

	if (attr->scaler_enable) {
		if(scaler->out_width > scalercap->max_width || scaler->out_width < scalercap->min_width
				|| scaler->out_height > scalercap->max_height || scaler->out_height < scalercap->min_height){
			printk("%s[%d] the parameter is invalid!\n", __func__, __LINE__);
			return -EINVAL;
		}
	}

	ioctl.dir = TX_ISP_PRIVATE_IOCTL_GET;
	ioctl.cmd = TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_SET_SCALER;
	ioctl.value = (int)vdev;
	ret = v4l2_subdev_call(vdev->parent, core, ioctl, VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);
	return ret;
}

static inline long frame_channel_set_channel_banks(frame_chan_vdev_t *vdev, void *arg)
{
	int count = *(int*)arg;
	if(count <= 0)
		return -EINVAL;

	vdev->reqbufs = count;
	return ISP_SUCCESS;
}

static inline long frame_channel_listen_buffer(frame_chan_vdev_t *vdev, void *arg)
{
//	unsigned int timeout = 0;
	long ret = ISP_SUCCESS;
#if 1
	if(atomic_read(&vdev->state) != TX_ISP_STATE_RUN){
		*(int *)arg = -1;
		return -EPERM;
	}
#endif
	/* -ERESTARTSYS value return to sdk */
	ret = wait_for_completion_interruptible(&vdev->comp);
#ifdef TX_ISP_T20_K7
	/* woken by stop_streaming() or unregister (complete_all), not by a frame */
	if (!ret && (atomic_read(&vdev->state) != TX_ISP_STATE_RUN ||
		     READ_ONCE(vdev->comp.done) == UINT_MAX)) {
		*(int *)arg = -1;
		return -EPERM;
	}
#endif
	if (ret < 0)
		*(int *)arg = ret;
	else
		*(int *)arg = vdev->comp.done + 1;
	return ret;
}

static long frame_channel_vidioc_default(struct file *file, void *fh, bool valid_prio, unsigned int cmd, void *arg)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	long ret = ISP_SUCCESS;

	switch(cmd){
		case VIDIOC_DEFAULT_CMD_SCALER_CAP:
			ret = frame_channel_scaler_capture(vdev, arg);
			break;
		case VIDIOC_DEFAULT_CMD_SET_SCALER:
			ret = frame_channel_set_scaler_info(vdev, arg);
			break;
		case VIDIOC_DEFAULT_CMD_SET_BANKS:
			ret = frame_channel_set_channel_banks(vdev, arg);
			break;
		case VIDIOC_DEFAULT_CMD_LISTEN_BUF:
#ifdef TX_ISP_T20_K7
			/*
			 * 7.x runs every private ioctl under vfd->lock (there is
			 * no v4l2_disable_ioctl_locking()): do not sleep with it.
			 */
			mutex_unlock(&vdev->mlock);
			ret = frame_channel_listen_buffer(vdev, arg);
			mutex_lock(&vdev->mlock);
#else
			ret = frame_channel_listen_buffer(vdev, arg);
#endif
			break;
		default:
			ret = -ISP_ERROR;
			break;
	}
	return ret;
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(4, 4, 0)
/*
 * Kernel 4.x+ has no .vidioc_cropcap/.vidioc_g_crop/.vidioc_s_crop: the
 * core answers VIDIOC_CROPCAP, G_CROP and S_CROP through the selection
 * API.  Without these the vendor IMP ABI (CROPCAP before S_CROP for a
 * cropped channel) gets ENOTTY and the main channel never starts.
 * Placed after the last __LINE__ user so 3.10 builds keep their layout.
 */
static int frame_channel_vidioc_g_selection(struct file *file, void *fh,
		struct v4l2_selection *s)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	struct v4l2_cropcap cc = { .type = s->type };
	struct v4l2_crop c = { .type = s->type };
	int ret;

	if (s->type != vdev->vbq.type)
		return -EINVAL;

	switch (s->target) {
	case V4L2_SEL_TGT_CROP_BOUNDS:
	case V4L2_SEL_TGT_CROP_DEFAULT:
		ret = frame_channel_vidioc_cropcap(file, fh, &cc);
		if (ret != ISP_SUCCESS)
			return ret;
		s->r = s->target == V4L2_SEL_TGT_CROP_BOUNDS ? cc.bounds
							     : cc.defrect;
		return 0;
	case V4L2_SEL_TGT_CROP:
		ret = frame_channel_vidioc_g_crop(file, fh, &c);
		if (ret != ISP_SUCCESS)
			return ret;
		s->r = c.c;
		return 0;
	default:
		return -EINVAL;
	}
}

static int frame_channel_vidioc_s_selection(struct file *file, void *fh,
		struct v4l2_selection *s)
{
	struct v4l2_crop c = { .type = s->type, .c = s->r };
	int ret;

	if (s->target != V4L2_SEL_TGT_CROP)
		return -EINVAL;
	ret = frame_channel_vidioc_s_crop(file, fh, &c);
	if (ret == ISP_SUCCESS)
		s->r = c.c;
	return ret;
}
#endif

static const struct v4l2_ioctl_ops frame_channel_v4l2_ioctl_ops = {

	/* VIDIOC_QUERYCAP handler */
	.vidioc_querycap		= frame_channel_vidioc_querycap,
	/* Priority handling */
#ifndef TX_ISP_T20_K7
	.vidioc_s_priority		= frame_channel_vidioc_s_priority,
	.vidioc_g_priority		= frame_channel_vidioc_g_priority,
#endif

	.vidioc_enum_fmt_vid_cap	= frame_channel_vidioc_enum_fmt_vid_cap,
	.vidioc_g_fmt_vid_cap		= frame_channel_vidioc_g_fmt_vid_cap,
	.vidioc_try_fmt_vid_cap		= frame_channel_vidioc_try_fmt_vid_cap,
	.vidioc_s_fmt_vid_cap		= frame_channel_vidioc_s_fmt_vid_cap,

	/*frame management*/
	.vidioc_reqbufs			= frame_channel_vidioc_reqbufs,
	.vidioc_querybuf		= frame_channel_vidioc_querybuf,
	.vidioc_expbuf			= frame_channel_vidioc_expbuf,
	.vidioc_qbuf			= frame_channel_vidioc_qbuf,
	.vidioc_dqbuf			= frame_channel_vidioc_dqbuf,

	/*isp function, modified according to spec*/
#ifndef TX_ISP_T20_K7
	/* 7.x: no ctrl handler on this node, crop through the selection API */
	.vidioc_g_ctrl			= frame_channel_vidioc_g_ctrl,
	.vidioc_s_ctrl			= frame_channel_vidioc_s_ctrl,
	.vidioc_cropcap			= frame_channel_vidioc_cropcap,
	.vidioc_g_crop			= frame_channel_vidioc_g_crop,
	.vidioc_s_crop			= frame_channel_vidioc_s_crop,
#endif
	.vidioc_s_parm			= frame_channel_vidioc_s_parm,
	.vidioc_g_parm			= frame_channel_vidioc_g_parm,

	.vidioc_streamon		= frame_channel_vidioc_streamon,
	.vidioc_streamoff		= frame_channel_vidioc_streamoff,

#if LINUX_VERSION_CODE >= KERNEL_VERSION(4, 4, 0)
	/* CROPCAP, G_CROP and S_CROP go through the selection API */
	.vidioc_g_selection		= frame_channel_vidioc_g_selection,
	.vidioc_s_selection		= frame_channel_vidioc_s_selection,
#endif

	/* For other private ioctls */
	.vidioc_default			= frame_channel_vidioc_default,
};

static int frame_channel_v4l2_open(struct file *file)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	struct frame_channel_attribute *attr = &vdev->attr;
	struct frame_channel_fh *fh;
	struct isp_private_ioctl ioctl;
	unsigned long flags;

	/*
	 * #1098: v4l2_open() takes no lock in 3.10, so two openers could both
	 * pass the STOP check; serialise the check and the state change.
	 */
	if (mutex_lock_interruptible(&vdev->mlock))
		return -ERESTARTSYS;
	if(atomic_read(&vdev->state) != TX_ISP_STATE_STOP){
		mutex_unlock(&vdev->mlock);
		return -EBUSY;
	}

#ifdef TX_ISP_T20_K7
	/* 7.x: every video node's file is a v4l2_fh */
	if (v4l2_fh_open(file))
		goto fh_alloc_fail;
#else
	fh = (struct frame_channel_fh *)kzalloc(sizeof(*fh), GFP_KERNEL);
	if(NULL == fh)
		goto fh_alloc_fail;
	file->private_data = fh;
	/* Initialize priority of this instance to default priority */
	fh->prio = V4L2_PRIORITY_DEFAULT;
#endif
//	v4l2_prio_open(&camdev->prio, &fh->prio);

	/* reset some public parameters */
	memset(&attr->crop, 0, sizeof(attr->crop));
	memset(&attr->scaler, 0, sizeof(attr->scaler));
//	memset(&attr->output, 0, sizeof(attr->output));
	attr->crop_enable = 0;
	attr->scaler_enable = 0;
	attr->frame_rate = 0;

	ioctl.dir = TX_ISP_PRIVATE_IOCTL_GET;
	ioctl.cmd = TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_SET_SCALER;
	ioctl.value = (int)vdev;
	v4l2_subdev_call(vdev->parent, core, ioctl, VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);

	ioctl.dir = TX_ISP_PRIVATE_IOCTL_SET;
	ioctl.cmd = TX_ISP_PRIVATE_IOCTL_FRAME_CHAN_SET_CROP;
	ioctl.value = (int)vdev;
	v4l2_subdev_call(vdev->parent, core, ioctl, VIDIOC_ISP_PRIVATE_IOCTL, &ioctl);

	spin_lock_irqsave(&vdev->slock, flags);
	atomic_set(&vdev->state, TX_ISP_STATE_START);
	spin_unlock_irqrestore(&vdev->slock, flags);
	mutex_unlock(&vdev->mlock);
	return ISP_SUCCESS;
fh_alloc_fail:
	mutex_unlock(&vdev->mlock);
	return -ENOMEM;
}

static int frame_channel_v4l2_close(struct file *file)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	struct frame_channel_fh *fh = file->private_data;
	unsigned long flags;
	if(atomic_read(&vdev->state) == TX_ISP_STATE_RUN){
		frame_channel_vidioc_streamoff(file, NULL, V4L2_BUF_TYPE_VIDEO_CAPTURE);
	}

	if(atomic_read(&vdev->state) == TX_ISP_STATE_START){
		spin_lock_irqsave(&vdev->slock, flags);
		atomic_set(&vdev->state, TX_ISP_STATE_STOP);
		spin_unlock_irqrestore(&vdev->slock, flags);
	}
	/* Close the priority */
//	v4l2_prio_close(&camdev->prio, fh->prio);
#ifdef TX_ISP_T20_K7
	v4l2_fh_release(file);
#else
	if(fh){
		kfree(fh);
		file->private_data = NULL;
	}
#endif
	return ISP_SUCCESS;
}

static unsigned int frame_channel_v4l2_poll(struct file *file,
		struct poll_table_struct *wait)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	return vb2_poll(&vdev->vbq, file, wait);
}

static int frame_channel_v4l2_mmap(struct file *file, struct vm_area_struct *vma)
{
	frame_chan_vdev_t *vdev = video_drvdata(file);
	return vb2_mmap(&vdev->vbq, vma);
}


static struct v4l2_file_operations frame_channel_v4l2_fops = {
	.owner 		= THIS_MODULE,
	.open 		= frame_channel_v4l2_open,
	.release 	= frame_channel_v4l2_close,
	.poll		= frame_channel_v4l2_poll,
	.unlocked_ioctl	= video_ioctl2,
	.mmap 		= frame_channel_v4l2_mmap,
};

static struct video_device frame_channel_video = {
	.name = "isp-frame-channel",
	.minor = -1,
	.release = video_device_release,
#ifdef TX_ISP_T20_K7
	.device_caps = V4L2_CAP_VIDEO_CAPTURE | V4L2_CAP_STREAMING,
#endif
	.fops = &frame_channel_v4l2_fops,
	.ioctl_ops = &frame_channel_v4l2_ioctl_ops,
};

static unsigned int bitmap = 0;
static void inline set_bitmap(int index)
{
	bitmap |= (1 << index);
}
static void inline clear_bitmap(int index)
{
	bitmap &= ~(1 << index);
}
static bool inline check_bitmap(int index)
{
	return bitmap & (1 << index) ? true : false;
}

int tx_isp_frame_channel_device_register(frame_chan_vdev_t *vdev)
{
	struct v4l2_device *v4l2_dev;
	struct video_device *vfd;
	struct vb2_queue *q;
	int ret = ISP_SUCCESS;

	if(!vdev)
		return -EINVAL;

	if(!vdev->parent || !vdev->vbm || check_bitmap(vdev->index)){
		return -EINVAL;
	}

	spin_lock_init(&vdev->slock);
	mutex_init(&vdev->mlock);
	init_completion(&vdev->comp);
	INIT_LIST_HEAD(&vdev->active_list);
	v4l2_dev = vdev->parent->v4l2_dev;
//	printk("&&&&&&&&&&& %s frame channel%d :slock = %p, mlock = %p &&&&&&&&&&\n",__func__,vdev->index,
//					&vdev->slock, &vdev->mlock);
	/* Initialize queue. */
	q = &vdev->vbq;
	memset(q, 0, sizeof(*q));
	q->type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	q->io_modes = VB2_MMAP | VB2_USERPTR;
	q->drv_priv = vdev;
	q->buf_struct_size = sizeof(struct frame_channel_video_buffer);
	q->ops = &frame_channel_vb2_qops;
	q->mem_ops = &frame_channel_vb2_memops;
#ifdef TX_ISP_T20_K7
	/*
	 * #2229: the stamps are CLOCK_MONOTONIC_RAW (#1857, like stock); V4L2 has no RAW
	 * flag, MONOTONIC is the closest one and what stock 3.10 sets.
	 */
	q->timestamp_flags = V4L2_BUF_FLAG_TIMESTAMP_MONOTONIC;
	/* QBUF/DQBUF under vdev->mlock (#1091); vb2 drops it while it waits */
	q->lock = &vdev->mlock;
#else
	q->timestamp_type = V4L2_BUF_FLAG_TIMESTAMP_MONOTONIC;
#endif

	ret = vb2_queue_init(q);
	if(ret){
		v4l2_err(v4l2_dev, "Failed to init vb2 queue\n");
		goto exit;
	}

	/* Initialize video */
	vfd = video_device_alloc();
	if (!vfd) {
		v4l2_err(v4l2_dev, "Failed to allocate frame channel video\n");
		ret = -ENOMEM;
		goto err_alloc_video;
	}

	sprintf(frame_channel_video.name, "isp-frame-channel%d",vdev->index);
	memcpy(vfd, &frame_channel_video, sizeof(frame_channel_video));
	vfd->lock = &vdev->mlock;
	vfd->v4l2_dev = v4l2_dev;
//	vfd->debug = V4L2_DEBUG_IOCTL | V4L2_DEBUG_IOCTL_ARG;
#ifndef TX_ISP_T20_K7
	vfd->debug =0;

	set_bit(V4L2_FL_USE_FH_PRIO, &(vfd->flags)); // add lately
#endif

	vdev->video = vfd;

#ifndef TX_ISP_T20_K7
	/* #1091: QBUF/DQBUF keep the ioctl lock (see frame_channel_vb2_lock) */
	v4l2_disable_ioctl_locking(vfd, VIDIOC_DEFAULT_CMD_LISTEN_BUF);
#endif

	/* open() can run as soon as the node is registered. */
	vdev->interrupt_service_routine = frame_channel_video_irq_notify;
	video_set_drvdata(vfd, vdev);
	atomic_set(&vdev->state, TX_ISP_STATE_STOP);

	ret = video_register_device(vfd, VFL_TYPE_GRABBER, -1);
	if (ret < 0) {
		ISP_PRINT(ISP_ERROR,"Failed to register video device\n");
		goto free_video_device;
	}

	set_bitmap(vdev->index);
#if 0
	/* init v4l2_priority */
	v4l2_prio_init(&camdev->prio);
#endif
	return 0;
free_video_device:
	video_device_release(vfd);
err_alloc_video:
	vb2_queue_release(q);
exit:
	return ret;
}

void tx_isp_frame_channel_device_unregister(frame_chan_vdev_t *vdev)
{
#ifdef TX_ISP_T20_K7
	/* a LISTEN_BUF waiter must not sleep on a channel that goes away (openimp #1599) */
	complete_all(&vdev->comp);
#endif
	video_unregister_device(vdev->video);
	vb2_queue_release(&vdev->vbq);
	clear_bitmap(vdev->index);
}

#if 0
static int frame_channel_camera_suspend(struct device *dev)
{
	struct frame_channel_camera_dev *camdev = dev_get_drvdata(dev);

	isp_dev_call(camdev->isp, suspend, NULL);

	return 0;
}

static int frame_channel_camera_resume(struct device *dev)
{
	struct frame_channel_camera_dev *camdev = dev_get_drvdata(dev);

	isp_dev_call(camdev->isp, resume, NULL);

	return 0;
}
#endif
