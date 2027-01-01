/* ISP core of the SDK of the T10 / T20: frame channels: DMA writer banks, formats, crop, scaler, stream on / off */
#include "tx_isp_t20_core_int.h"

#include "sdk/source/tx-isp-t2x-wait.h"	/* #1098 P5 */

/*
   @@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
   manager the buffer of frame channels
   @@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
 */
static inline void init_buffer_fifo(struct list_head *fifo)
{
	INIT_LIST_HEAD(fifo);
}

static struct frame_channel_buffer *pop_buffer_fifo(struct list_head *fifo)
{
	struct frame_channel_buffer *buf;
	if (!list_empty(fifo)) {
		buf = list_first_entry(fifo, struct frame_channel_buffer, entry);
		list_del_init(&(buf->entry));
	} else
		buf = NULL;

	return buf;
}

static void inline push_buffer_fifo(struct list_head *fifo, struct frame_channel_buffer *buf)
{
	list_add_tail(&(buf->entry), fifo);
}

static void inline cleanup_buffer_fifo(struct list_head *fifo)
{
	struct frame_channel_buffer *buf;
	while (!list_empty(fifo)) {
		buf = list_first_entry(fifo, struct frame_channel_buffer, entry);
		list_del_init(&(buf->entry));
	}
}

/*
   @@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
   v4l2_subdev_ops will be defined as follows
   @@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
 */
static int isp_set_buffer_lineoffset_vflip_disable(struct tx_isp_frame_channel *chan)
{
	frame_chan_vdev_t *video = &chan->video;
	struct v4l2_format *output = &(video->attr.output);
	unsigned int regw = 0xb00;

	switch (output->fmt.pix.pixelformat) {
		case V4L2_PIX_FMT_NV12:
		case V4L2_PIX_FMT_NV21:
			APICAL_WRITE_32(regw + 0xa0 + 0x100 * (video->index), video->attr.lineoffset);//lineoffset
		default:
			APICAL_WRITE_32(regw + 0x20 + 0x100 * (video->index), video->attr.lineoffset);//lineoffset
			break;
	}
	return 0;
}

static int isp_set_buffer_lineoffset_vflip_enable(struct tx_isp_frame_channel *chan)
{
	frame_chan_vdev_t *video = &chan->video;
	struct v4l2_format *output = &(video->attr.output);
	unsigned int regw = 0xb00;
	switch (output->fmt.pix.pixelformat) {
		case V4L2_PIX_FMT_NV12:
		case V4L2_PIX_FMT_NV21:
			/* UV */
			APICAL_WRITE_32(regw + 0xa0 + 0x100 * (video->index), -video->attr.lineoffset);//lineoffset
			/* Y */
			APICAL_WRITE_32(regw + 0x20 + 0x100 * (video->index), -video->attr.lineoffset);//lineoffset
			break;
		default:
			APICAL_WRITE_32(regw + 0x20 + 0x100 * (video->index), -video->attr.lineoffset);//lineoffset
			break;
	}
	return 0;
}

static int isp_set_buffer_address_vflip_disable(struct tx_isp_frame_channel *chan, struct frame_channel_buffer *buf, unsigned char bank_id)
{
	frame_chan_vdev_t *video = &chan->video;
	struct v4l2_format *output = &(video->attr.output);
	unsigned int regw = 0xb00;
	unsigned int offset;

	switch (output->fmt.pix.pixelformat) {
		case V4L2_PIX_FMT_NV12:
		case V4L2_PIX_FMT_NV21:
			offset = output->fmt.pix.width * ((output->fmt.pix.height + 0xf) & ~0xf);
			APICAL_WRITE_32((regw + 0x88 + 0x100 * (video->index) + 0x04 * bank_id), buf->addr + offset);
		default:
			APICAL_WRITE_32((regw + 0x08 + 0x100 * (video->index) + 0x04 * bank_id), buf->addr);
			break;
	}
	return 0;
}

static int isp_set_buffer_address_vflip_enable(struct tx_isp_frame_channel *chan, struct frame_channel_buffer *buf, unsigned char bank_id)
{
	frame_chan_vdev_t *video = &chan->video;
	struct v4l2_format *output = &(video->attr.output);
	unsigned int regw = 0xb00;
	unsigned int offset;
	unsigned int offset_uv;
	switch (output->fmt.pix.pixelformat) {
		case V4L2_PIX_FMT_NV12:
		case V4L2_PIX_FMT_NV21:
			/* UV */
			offset = output->fmt.pix.width * output->fmt.pix.height;
			/*
			 * Last UV line: the UV plane starts at the 16-line aligned
			 * luma height (as in the vflip-disable path) and holds
			 * height/2 lines.  The stock driver derived it from
			 * sizeimage (width * height * 3/2 there) plus the alignment
			 * pad; here sizeimage is width * ALIGN(height,16) * 3/2, so
			 * that put the first UV line 12 lines past the plane for
			 * 1080/360-line outputs: the top 24 rows of the flipped
			 * picture kept stale chroma (green/magenta stripes) and the
			 * DMA wrote past the end of the frame buffer.
			 */
			offset_uv = output->fmt.pix.width * ALIGN(output->fmt.pix.height, 16) +
				output->fmt.pix.width * (output->fmt.pix.height / 2);
			APICAL_WRITE_32((regw + 0x88 + 0x100 * (video->index) + 0x04 * bank_id),
					buf->addr + offset_uv - video->attr.lineoffset);
			/* Y */
			APICAL_WRITE_32((regw + 0x08 + 0x100 * (video->index) + 0x04 * bank_id), buf->addr + offset - video->attr.lineoffset);
			break;
		default:
			APICAL_WRITE_32((regw + 0x08 + 0x100 * (video->index) + 0x04 * bank_id), buf->addr + output->fmt.pix.sizeimage - video->attr.lineoffset);
			break;
	}
	return 0;
}

T20_CORE_FN int isp_enable_dma_transfer(struct tx_isp_frame_channel *chan, int onoff)
{
	unsigned int fmt = chan->video.attr.output.fmt.pix.pixelformat;
	unsigned int writer = 0xb00 + 0x100 * chan->video.index;	/* frame writer of the channel */
	/* bit 1: AXI port on, bit 0: cancel the frame write */
	unsigned int value = onoff ? 0x02 : 0x03;

	if (fmt == V4L2_PIX_FMT_NV12 || fmt == V4L2_PIX_FMT_NV21)
		APICAL_WRITE_32(writer + 0xa4, value);	/* UV plane */
	APICAL_WRITE_32(writer + 0x24, value);		/* Y or the packed plane */
	return 0;
}

T20_CORE_FN int isp_configure_base_addr(struct tx_isp_core_device *core)
{
	struct tx_isp_frame_channel *chan;
	struct frame_channel_buffer *buf;
	unsigned int hw_dma = 0;
	unsigned char current_bank = 0;
	unsigned char bank_id = 0;
	unsigned char i = 0;
	int index = 0;
	for (index = 0; index < ISP_MAX_OUTPUT_VIDEOS; index++) {
		chan = &(core->chans[index]);
		if (chan->state == TX_ISP_STATE_RUN) {
			hw_dma = APICAL_READ_32(0xb24 + 0x100*index);
			current_bank = (hw_dma >> 8) & 0x7;
			/* The begin pointer is next bank. */
			bank_id = current_bank;
			/*
			 * openimp #2746 (beyond vendor): the writer stands on the
			 * bank it has just completed until the next write starts.
			 * Stock refills that bank first; with a buffer held by the
			 * application the returned ones then always go back into
			 * their own banks, the hole stays where it is, and the ring
			 * stops in front of it for good.  Fill from the next write on.
			 */
			if (!(hw_dma & ISP_CHAN_DMA_STAT) && chan->last_done == current_bank + 1)
				bank_id = (current_bank + 1) % chan->usingbanks;
			for (i = 0; i < chan->usingbanks; i++, bank_id++) {
				bank_id = bank_id % chan->usingbanks;
				if (chan->bank_flag[bank_id] == 0) {
					buf = pop_buffer_fifo(&chan->fifo);
					if (buf != NULL) {
						if (core->vflip_state) {
							isp_set_buffer_address_vflip_enable(chan, buf, bank_id);
						} else {
							isp_set_buffer_address_vflip_disable(chan, buf, bank_id);
						}
						chan->vflip_flag[bank_id] = core->vflip_state;
						chan->bank_flag[bank_id] = 1;
						chan->banks_addr[bank_id] = buf->addr;
					} else
						break;
				}
			}
		}
	}
	return 0;
}

T20_CORE_FN int isp_modify_dma_direction(struct tx_isp_frame_channel *chan)
{
	unsigned int hw_dma = 0;
	unsigned char next_bank = 0;
	if (!chan->usingbanks)
		return 0;
	if (chan->state == TX_ISP_STATE_RUN) {
		hw_dma = APICAL_READ_32(0xb24 + 0x100 * (chan->video.index));
		next_bank = (((hw_dma >> 8) & 0x7) + 1) % chan->usingbanks;
		if (chan->vflip_flag[next_bank] ^ chan->vflip_state) {
			chan->vflip_state = chan->vflip_flag[next_bank];
			if (chan->vflip_state) {
				isp_set_buffer_lineoffset_vflip_enable(chan);
			} else {
				isp_set_buffer_lineoffset_vflip_disable(chan);
			}
		}
	}
	return 0;
}

static inline void cleanup_chan_banks(struct tx_isp_frame_channel *chan)
{
	int bank_id = 0;
	while (bank_id < chan->usingbanks) {
		if (chan->bank_flag[bank_id]) {
			chan->video.interrupt_service_routine(&chan->video, chan->banks_addr[bank_id], NULL);
			chan->bank_flag[bank_id] = 0;
		}
		bank_id++;
	}
}
DEFINE_SPINLOCK(t20_isp_top_lock);

static int isp_core_config_dma_channel_write(struct tx_isp_core_device *core,
		frame_chan_vdev_t *vdev)
{
	struct apical_isp_contrl *contrl = &core->contrl;
	struct frame_channel_attribute *attr = &vdev->attr;
	struct v4l2_format *output = &(attr->output);
	struct v4l2_mbus_framefmt *mbus = &core->vin.mbus;
	struct frame_channel_format *cfmt = (struct frame_channel_format *)(output->fmt.pix.priv);
	unsigned int base = 0x00b00 + 0x100 * vdev->index; // the base of address of dma channel write
	apical_api_control_t api;
	unsigned char status = 0;
	int ret = ISP_SUCCESS;
	unsigned int csc = 0xf;

	switch (output->fmt.pix.pixelformat) {
		case V4L2_PIX_FMT_NV12:
		case V4L2_PIX_FMT_NV21:
			/* dma channel uv write */
			APICAL_WRITE_32(base + 0x80, cfmt->priv);
			APICAL_WRITE_32(base + 0x84, output->fmt.pix.height << 16 | output->fmt.pix.width);
			APICAL_WRITE_32(base + 0xa0, vdev->attr.lineoffset);//lineoffset
		case V4L2_PIX_FMT_YUYV:
		case V4L2_PIX_FMT_UYVY:
		case V4L2_PIX_FMT_YUV444:
			switch (vdev->index) {
				case ISP_FR_VIDEO_CHANNEL:
					if (mbus->code == V4L2_MBUS_FMT_YUYV8_1X16)
						csc = 0x08;
					else
						csc = 0x0f;

					isp_core_config_top_ctl_register(FR_CSC_BIT,
							ISP_MODULE_BYPASS_DISABLE);
					break;
				case ISP_DS1_VIDEO_CHANNEL:
					if (mbus->code == V4L2_MBUS_FMT_YUYV8_1X16)
						csc = 0x08;
					else
						csc = 0x0f;
					isp_core_config_top_ctl_register(DS1_CSC_BIT,
							ISP_MODULE_BYPASS_DISABLE);
					break;
				#if TX_ISP_EXIST_DS2_CHANNEL
				case ISP_DS2_VIDEO_CHANNEL:
					if (mbus->code == V4L2_MBUS_FMT_YUYV8_1X16)
						csc = 0x08;
					else
						csc = 0x0f;
					isp_core_config_top_ctl_register(DS2_CSC_BIT,
							ISP_MODULE_BYPASS_DISABLE);
					break;
				#endif
				default:
					break;
			}
			if (contrl->fmt_end == APICAL_ISP_INPUT_RAW_FMT_INDEX_END) {
				isp_core_config_top_ctl_register(DEMOSAIC_BIT, ISP_MODULE_BYPASS_DISABLE);
			}
			APICAL_WRITE_32(base, cfmt->priv & 0x0f);
			APICAL_WRITE_32(base + 0x04, output->fmt.pix.height << 16 | output->fmt.pix.width);
			APICAL_WRITE_32(base + 0x20, vdev->attr.lineoffset);//lineoffset
			break;
		case V4L2_PIX_FMT_RGB565:
		case V4L2_PIX_FMT_BGR24:
		case V4L2_PIX_FMT_BGR32:
		case V4L2_PIX_FMT_RGB310:
			switch (vdev->index) {
				case ISP_FR_VIDEO_CHANNEL:
					isp_core_config_top_ctl_register(FR_CSC_BIT,
							ISP_MODULE_BYPASS_ENABLE);
					break;
				case ISP_DS1_VIDEO_CHANNEL:
					isp_core_config_top_ctl_register(DS1_CSC_BIT,
							ISP_MODULE_BYPASS_ENABLE);
					break;
				#if TX_ISP_EXIST_DS2_CHANNEL
				case ISP_DS2_VIDEO_CHANNEL:
					isp_core_config_top_ctl_register(DS2_CSC_BIT,
							ISP_MODULE_BYPASS_ENABLE);
					break;
				#endif
				default:
					break;
			}
			if (contrl->fmt_end == APICAL_ISP_INPUT_RAW_FMT_INDEX_END) {
				isp_core_config_top_ctl_register(DEMOSAIC_BIT, ISP_MODULE_BYPASS_DISABLE);
			}
		case V4L2_PIX_FMT_SBGGR12:
		case V4L2_PIX_FMT_SGBRG12:
		case V4L2_PIX_FMT_SGRBG12:
		case V4L2_PIX_FMT_SRGGB12:
			APICAL_WRITE_32(base, cfmt->priv & 0x0f);
			APICAL_WRITE_32(base + 0x04, output->fmt.pix.height << 16 | output->fmt.pix.width);
			APICAL_WRITE_32(base + 0x20, vdev->attr.lineoffset);//lineoffset
			break;
		default:
			break;
	}

	api.type = TSCENE_MODES;
	api.dir = COMMAND_SET;
	api.id = -1;
	api.value = -1;
	switch (vdev->index) {
		case ISP_FR_VIDEO_CHANNEL:
			api.id = FR_OUTPUT_MODE_ID;
			break;
		case ISP_DS1_VIDEO_CHANNEL:
			api.id = DS1_OUTPUT_MODE_ID;
			break;
#if TX_ISP_EXIST_DS2_CHANNEL
		case ISP_DS2_VIDEO_CHANNEL:
			api.id = DS2_OUTPUT_MODE_ID;
			break;
#endif
		default:
			ret = -EINVAL;
			break;
	}
	switch (output->fmt.pix.pixelformat) {
		case V4L2_PIX_FMT_NV12:
		case V4L2_PIX_FMT_NV21:
			api.value = YUV420;
			break;
		case V4L2_PIX_FMT_YUYV:
		case V4L2_PIX_FMT_UYVY:
			api.value = YUV422;
			break;
		case V4L2_PIX_FMT_YUV444:
			api.value = YUV444;
			break;
		case V4L2_PIX_FMT_RGB565:
		case V4L2_PIX_FMT_BGR24:
		case V4L2_PIX_FMT_BGR32:
		case V4L2_PIX_FMT_RGB310:
			api.value = RGB;
			break;
		default:
			ret = -EINVAL;
			break;
	}
	if (api.value != -1 && api.id != -1) {
		status = apical_command(api.type, api.id, api.value, api.dir, &ret);
	}

	switch (vdev->index) {
		case ISP_FR_VIDEO_CHANNEL:
			APICAL_WRITE_32(0x570, csc);
			break;
		case ISP_DS1_VIDEO_CHANNEL:
			APICAL_WRITE_32(0x6b0, csc);
			break;
#if TX_ISP_EXIST_DS2_CHANNEL
		case ISP_DS2_VIDEO_CHANNEL:
			APICAL_WRITE_32(0x7b0, csc);
			break;
#endif
		default:
			break;
	}

	return ISP_SUCCESS;
}
struct frame_channel_format isp_output_fmt[APICAL_ISP_FMT_MAX_INDEX] = {
	{
		.name     = "YUV 4:2:0 semi planar, Y/CbCr",
		.fourcc   = V4L2_PIX_FMT_NV12,
		.depth    = 12,
		.priv     = DMA_FORMAT_NV12_UV,
	},
	{
		.name     = "YUV 4:2:0 semi planar, Y/CrCb",
		.fourcc   = V4L2_PIX_FMT_NV21,
		.depth    = 12,
		.priv     = DMA_FORMAT_NV12_VU,
	},
	{
		.name     = "YUV 4:2:2 packed, YCbYCr",
		.fourcc   = V4L2_PIX_FMT_YUYV,
		.depth    = 16,
		.priv     = DMA_FORMAT_YUY2,
	},
	{
		.name     = "YUV 4:2:2 packed, CbYCrY",
		.fourcc   = V4L2_PIX_FMT_UYVY,
		.depth    = 16,
		.priv	  = DMA_FORMAT_UYVY,
	},
	{
		.name     = "YUV 4:4:4 packed, YCbCr",
		.fourcc   = V4L2_PIX_FMT_YUV444,
		.depth    = 32,
		.priv     = DMA_FORMAT_AYUV,
	},
	{
		.name     = "RGB565, RGB-5-6-5",
		.fourcc   = V4L2_PIX_FMT_RGB565,
		.depth    = 16,
		.priv     = DMA_FORMAT_RGB565,
	},
	{
		.name     = "BGR24, RGB-8-8-8-3",
		.fourcc   = V4L2_PIX_FMT_BGR24,
		.depth    = 24,
		.priv     = DMA_FORMAT_RGB24,
	},
	{
		.name     = "BGR32, RGB-8-8-8-4",
		.fourcc   = V4L2_PIX_FMT_BGR32,
		.depth    = 32,
		.priv     = DMA_FORMAT_RGB32,
	},
	{
		.name     = "RGB101010, RGB-10-10-10",
		.fourcc   = V4L2_PIX_FMT_RGB310,
		.depth    = 32,
		.priv     = DMA_FORMAT_A2R10G10B10,
	},
	/* the last member will be determined when isp input confirm.*/
	{
		.name     = "undetermine",
		.fourcc   = 0,
		.depth    = 0,
		.priv     = 0,
	},
};

T20_CORE_FN int isp_core_frame_channel_enum_fmt (struct tx_isp_core_device *core, int value)
{
	struct apical_isp_contrl *contrl = &core->contrl;
	frame_chan_vdev_t *vdev = (frame_chan_vdev_t *)value;
	struct v4l2_fmtdesc *f = vdev->fmtdesc;
	struct frame_channel_format *cfmt;
	int index = 0;

	if (core->bypass == TX_ISP_FRAME_CHANNEL_BYPASS_ISP_ENABLE) {
		index = contrl->fmt_end;
	} else {
		index = contrl->fmt_start;
	}

	if (index + f->index <= contrl->fmt_end) {
		cfmt = &(isp_output_fmt[index + f->index]);
	} else {
		return -ISP_ERROR;
	}
	strlcpy(f->description, cfmt->name, sizeof(f->description));
	f->pixelformat = cfmt->fourcc;
	return ISP_SUCCESS;
}

T20_CORE_FN int isp_core_frame_channel_try_fmt (struct tx_isp_core_device *core, int value)
{
	struct apical_isp_contrl *contrl = &core->contrl;
	frame_chan_vdev_t *vdev = (frame_chan_vdev_t *)value;
	struct v4l2_format *f = vdev->fmt;
	struct frame_channel_format *cfmt;
	int i = 0;
	if (core->bypass == TX_ISP_FRAME_CHANNEL_BYPASS_ISP_ENABLE) {
		i = contrl->fmt_end;
	} else {
		i = contrl->fmt_start;
	}
	for (; i <= contrl->fmt_end; i++) {
		cfmt = &(isp_output_fmt[i]);
		if (f->fmt.pix.pixelformat == cfmt->fourcc) {
			break;
		}
	}
	if (i > contrl->fmt_end) {
		printk("%s[%d], don't support the format(0x%08x)\n",
			__func__, __LINE__, f->fmt.pix.pixelformat);
		return -ISP_ERROR;
	}
	return ISP_SUCCESS;
}

T20_CORE_FN int isp_core_frame_channel_set_fmt(struct tx_isp_core_device *core, int value)
{
	struct apical_isp_contrl *contrl = &core->contrl;
	frame_chan_vdev_t *vdev = (frame_chan_vdev_t *)value;
	struct frame_channel_attribute *attr = &vdev->attr;
	struct v4l2_format *output = &(attr->output);
	struct v4l2_format *f = vdev->fmt;
	struct frame_channel_format *cfmt = NULL;
	int i = 0;

	if (f->fmt.pix.width != output->fmt.pix.width ||
			f->fmt.pix.height != output->fmt.pix.height) {
		printk("%s[%d] f->width = %d f->height = %d, output->width=%d, output->height=%d\n",
				__func__, __LINE__,
				f->fmt.pix.width, f->fmt.pix.height,
				output->fmt.pix.width, output->fmt.pix.height);
		return -EINVAL;
	}

	if (output->fmt.pix.width > attr->max_width ||
			output->fmt.pix.height > attr->max_height) {
		printk("%s[%d] attr->max_width = %d attr->max_height = %d, output->width=%d, output->height=%d\n",
				__func__, __LINE__,
				attr->max_width, attr->max_height,
				output->fmt.pix.width, output->fmt.pix.height);
		return -EINVAL;
	}

	for (i = contrl->fmt_start; i <= contrl->fmt_end; i++) {
		cfmt = &(isp_output_fmt[i]);
		if (f->fmt.pix.pixelformat == cfmt->fourcc)
			break;
	}

	if (i > contrl->fmt_end) {
		printk("%s[%d] unfound the pixelformat = %d\n", __func__, __LINE__, f->fmt.pix.pixelformat);
		return -EINVAL;
	}

	if (f->fmt.pix.pixelformat == V4L2_PIX_FMT_NV12 ||
	    f->fmt.pix.pixelformat == V4L2_PIX_FMT_NV21) {
		f->fmt.pix.bytesperline = f->fmt.pix.width;
		f->fmt.pix.sizeimage = f->fmt.pix.width *
			ALIGN(f->fmt.pix.height, 16) * 3 / 2;
	} else {
		f->fmt.pix.bytesperline = f->fmt.pix.width * cfmt->depth / 8;
		f->fmt.pix.sizeimage = f->fmt.pix.bytesperline * f->fmt.pix.height;
	}
	output->fmt.pix.pixelformat = f->fmt.pix.pixelformat;
	output->fmt.pix.bytesperline = f->fmt.pix.bytesperline;
	output->fmt.pix.sizeimage = f->fmt.pix.sizeimage;
	vdev->attr.lineoffset = output->fmt.pix.width * (cfmt->depth / 8);
	output->fmt.pix.priv = (unsigned int)cfmt;
	return isp_core_config_dma_channel_write(core, vdev);
}

T20_CORE_FN int isp_core_frame_channel_crop_capture(struct tx_isp_core_device *core, int value)
{
	struct apical_isp_contrl *contrl = &core->contrl;
	struct v4l2_mbus_framefmt *mbus = &core->vin.mbus;
	frame_chan_vdev_t *vdev = (frame_chan_vdev_t *)value;
	struct frame_channel_attribute *attr = &vdev->attr;
	int width, height;
	int ret = ISP_SUCCESS;

	if (core->bypass == TX_ISP_FRAME_CHANNEL_BYPASS_ISP_ENABLE ||
			mbus->code == V4L2_MBUS_FMT_YUYV8_1X16) {
		width = height = 0;
		ret = -EPERM;
	} else {
		width = contrl->inwidth;
		height = contrl->inheight;
	}
	attr->bounds.top = 0;
	attr->bounds.left = 0;
	attr->bounds.width = width;
	attr->bounds.height = height;

	return ret;
}

T20_CORE_FN int isp_core_frame_channel_set_crop(struct tx_isp_core_device *core, int value)
{
	frame_chan_vdev_t *vdev = (frame_chan_vdev_t *)value;
	struct frame_channel_attribute *attr = &vdev->attr;
	apical_api_control_t api;
	unsigned int chan;
	unsigned char status = 0;
	int ret = ISP_SUCCESS;
	unsigned long flags;

	if (core->bypass == TX_ISP_FRAME_CHANNEL_BYPASS_ISP_ENABLE ) {
		ret = -EPERM;
	}
	switch (vdev->index) {
		case ISP_FR_VIDEO_CHANNEL:
			spin_lock_irqsave(&t20_isp_top_lock, flags);
			apical_isp_top_bypass_fr_crop_write(attr->crop_enable?0:1);
			spin_unlock_irqrestore(&t20_isp_top_lock, flags);
			chan = CROP_FR;
			break;
		case ISP_DS1_VIDEO_CHANNEL:
			spin_lock_irqsave(&t20_isp_top_lock, flags);
			apical_isp_top_bypass_ds1_crop_write(attr->crop_enable?0:1);
			spin_unlock_irqrestore(&t20_isp_top_lock, flags);
			chan = CROP_DS;
			break;
#if TX_ISP_EXIST_DS2_CHANNEL
		case ISP_DS2_VIDEO_CHANNEL:
			apical_isp_top_bypass_ds2_crop_write(attr->crop_enable?0:1);
			chan = CROP_DS2;
			break;
#endif
		default:
			ret = -EINVAL;
			break;
	}
	if (ret < 0)
		return ret;
	api.type = TIMAGE;
	api.dir = COMMAND_SET;
	if (attr->crop_enable) {
		api.value = (chan << 16) + attr->crop.width;
		api.id = IMAGE_RESIZE_WIDTH_ID;
		status = apical_command(api.type, api.id, api.value, api.dir, &ret);

		api.value = (chan << 16) + attr->crop.height;
		api.id = IMAGE_RESIZE_HEIGHT_ID;
		status = apical_command(api.type, api.id, api.value, api.dir, &ret);

		api.value = (chan << 16) + attr->crop.left;
		api.id = IMAGE_CROP_XOFFSET_ID;
		status = apical_command(api.type, api.id, api.value, api.dir, &ret);

		api.value = (chan << 16) + attr->crop.top;
		api.id = IMAGE_CROP_YOFFSET_ID;
		status = apical_command(api.type, api.id, api.value, api.dir, &ret);

		api.value = (chan << 16) + ENABLE;
		api.id = IMAGE_RESIZE_ENABLE_ID;
		status = apical_command(api.type, api.id, api.value, api.dir, &ret);

		attr->output.fmt.pix.width = attr->crop.width;
		attr->output.fmt.pix.height = attr->crop.height;
	} else {
		api.value = (chan << 16) + DISABLE;
		api.id = IMAGE_RESIZE_ENABLE_ID;
		status = apical_command(api.type, api.id, api.value, api.dir, &ret);
	}
	return ret;
}

T20_CORE_FN int isp_core_frame_channel_scaler_capture(struct tx_isp_core_device *core, int value)
{
	struct v4l2_mbus_framefmt *mbus = &core->vin.mbus;
	frame_chan_vdev_t *vdev = (frame_chan_vdev_t *)value;
	struct frame_channel_attribute *attr = &vdev->attr;
	int inwidth, inheight;
	int ret = ISP_SUCCESS;

	if (core->bypass == TX_ISP_FRAME_CHANNEL_BYPASS_ISP_ENABLE ||
			vdev->index == ISP_FR_VIDEO_CHANNEL ||
			mbus->code == V4L2_MBUS_FMT_YUYV8_1X16) {
		inwidth = inheight = 0;
		attr->scalercap.min_width = 0;
		attr->scalercap.min_height = 0;
		ret = -EPERM;
	} else {
		/* The scaler input is the DS crop window, or the full frame
		 * without a crop.  output.fmt.pix is not usable here: SET_SCALER
		 * overwrites it with the scaled size, which would shrink the cap
		 * and reject a later, larger resolution. */
		if (attr->crop_enable && attr->crop.width && attr->crop.height) {
			inwidth = attr->crop.width;
			inheight = attr->crop.height;
		} else {
			inwidth = mbus->width;
			inheight = mbus->height;
		}
		attr->scalercap.min_width = attr->min_width;
		attr->scalercap.min_height = attr->min_height;
	}
	attr->scalercap.max_width = inwidth > attr->max_width
		? attr->max_width : inwidth;
	attr->scalercap.max_height = inheight > attr->max_height
		? attr->max_height : inheight;
	printk("&&& chan%d  scaler.max_width = %d max_height = %d  min_width = %d min_height = %d &&&\n",
			vdev->index, attr->scalercap.max_width, attr->scalercap.max_height,
			attr->scalercap.min_width, attr->scalercap.min_height);
	return ret;
}

T20_CORE_FN int isp_core_frame_channel_set_scaler(struct tx_isp_core_device *core, int value)
{
	frame_chan_vdev_t *vdev = (frame_chan_vdev_t *)value;
	struct frame_channel_attribute *attr = &vdev->attr;
	apical_api_control_t api;
	unsigned int chan;
	unsigned char status = 0;
	int ret = ISP_SUCCESS;

	if (core->bypass == TX_ISP_FRAME_CHANNEL_BYPASS_ISP_ENABLE) {
		ret = -EPERM;
	}

	switch (vdev->index) {
		case ISP_DS1_VIDEO_CHANNEL:
			apical_isp_top_bypass_ds1_scaler_write(attr->scaler_enable?0:1);
			apical_isp_ds1_scaler_imgrst_write(1);
			chan = SCALER;
			break;
#if TX_ISP_EXIST_DS2_CHANNEL
		case ISP_DS2_VIDEO_CHANNEL:
			apical_isp_top_bypass_ds2_scaler_write(attr->scaler_enable?0:1);
			apical_isp_ds2_scaler_imgrst_write(1);
			chan = SCALER2;
			break;
#endif
		case ISP_FR_VIDEO_CHANNEL:
		default:
			ret = -EINVAL;
			break;
	}
	if (ret < 0)
		return ret;
	api.type = TIMAGE;
	api.dir = COMMAND_SET;
	if (attr->scaler_enable) {
		api.value = (chan << 16) + DISABLE;
		api.id = IMAGE_RESIZE_ENABLE_ID;
		status = apical_command(api.type, api.id, api.value, api.dir, &ret);

		api.value = (chan << 16) + attr->scaler.out_width;
		api.id = IMAGE_RESIZE_WIDTH_ID;
		status = apical_command(api.type, api.id, api.value, api.dir, &ret);

		api.value = (chan << 16) + attr->scaler.out_height;
		api.id = IMAGE_RESIZE_HEIGHT_ID;
		status = apical_command(api.type, api.id, api.value, api.dir, &ret);
		switch (vdev->index) {
			case ISP_DS1_VIDEO_CHANNEL:
				apical_isp_ds1_scaler_imgrst_write(0);
				break;
#if TX_ISP_EXIST_DS2_CHANNEL
			case ISP_DS2_VIDEO_CHANNEL:
				apical_isp_ds2_scaler_imgrst_write(0);
				break;
#endif
			case ISP_FR_VIDEO_CHANNEL:
			default:
				ret = -EINVAL;
				break;
		}

		api.value = (chan << 16) + ENABLE;
		api.id = IMAGE_RESIZE_ENABLE_ID;
		status = apical_command(api.type, api.id, api.value, api.dir, &ret);

		attr->output.fmt.pix.width = attr->scaler.out_width;
		attr->output.fmt.pix.height = attr->scaler.out_height;
	} else {
		api.value = (chan << 16) + DISABLE;
		api.id = IMAGE_RESIZE_ENABLE_ID;
		status = apical_command(api.type, api.id, api.value, api.dir, &ret);
	}

	return ret;
}
static DEFINE_MUTEX(t2x_fcrop_mutex);
static uint32_t t2x_fcrop_win[TX_ISP_FCROP_WORDS];	/* [0] = 0: off */

static frame_chan_vdev_t *t2x_fcrop_ds(struct tx_isp_core_device *core,
				       int index, unsigned int *crop)
{
	if (!core || !core->chans)
		return NULL;
	switch (index) {
	case ISP_DS1_VIDEO_CHANNEL:
		*crop = CROP_DS;
		break;
#if TX_ISP_EXIST_DS2_CHANNEL
	case ISP_DS2_VIDEO_CHANNEL:
		*crop = CROP_DS2;
		break;
#endif
	default:
		return NULL;
	}
	return &core->chans[index].video;
}

static void t2x_fcrop_bypass(int index, int bypass)
{
	unsigned long flags;

	spin_lock_irqsave(&t20_isp_top_lock, flags);
	if (index == ISP_DS1_VIDEO_CHANNEL)
		apical_isp_top_bypass_ds1_crop_write(bypass);
#if TX_ISP_EXIST_DS2_CHANNEL
	else
		apical_isp_top_bypass_ds2_crop_write(bypass);
#endif
	spin_unlock_irqrestore(&t20_isp_top_lock, flags);
}

static int t2x_fcrop_zoomable(frame_chan_vdev_t *vdev, const uint32_t *win)
{
	struct frame_channel_attribute *attr = &vdev->attr;

	return atomic_read(&vdev->state) != TX_ISP_STATE_STOP &&
	       attr->scaler_enable && !attr->crop_enable &&
	       tx_isp_fcrop_fits(win, attr->scaler.out_width,
				 attr->scaler.out_height);
}

/* 1 = window applied, 0 = channel left as configured. */
static int t2x_fcrop_program(struct tx_isp_core_device *core, int index,
			     const uint32_t *win)
{
	unsigned int crop;
	frame_chan_vdev_t *vdev = t2x_fcrop_ds(core, index, &crop);
	int zoom, ret = 0;

	if (!vdev || atomic_read(&vdev->state) == TX_ISP_STATE_STOP)
		return 0;
	if (vdev->attr.crop_enable)
		return 0;	/* its own crop stays (set_crop programmed it) */
	zoom = win && t2x_fcrop_zoomable(vdev, win);
	if (zoom) {
		t2x_fcrop_bypass(index, 0);
		apical_command(TIMAGE, IMAGE_RESIZE_WIDTH_ID, (crop << 16) + win[3], COMMAND_SET, &ret);
		apical_command(TIMAGE, IMAGE_RESIZE_HEIGHT_ID, (crop << 16) + win[4], COMMAND_SET, &ret);
		apical_command(TIMAGE, IMAGE_CROP_XOFFSET_ID, (crop << 16) + win[2], COMMAND_SET, &ret);
		apical_command(TIMAGE, IMAGE_CROP_YOFFSET_ID, (crop << 16) + win[1], COMMAND_SET, &ret);
		apical_command(TIMAGE, IMAGE_RESIZE_ENABLE_ID, (crop << 16) + ENABLE, COMMAND_SET, &ret);
	} else {
		/* as set_crop with crop_enable = 0 */
		t2x_fcrop_bypass(index, 1);
		apical_command(TIMAGE, IMAGE_RESIZE_ENABLE_ID, (crop << 16) + DISABLE, COMMAND_SET, &ret);
	}
	return zoom;
}

/* A DS channel's crop/scaler was just (re)programmed: add the window. */
T20_CORE_FN void t2x_fcrop_chan_changed(struct tx_isp_core_device *core, int index)
{
	mutex_lock(&t2x_fcrop_mutex);
	if (tx_isp_fcrop_enabled(t2x_fcrop_win))
		t2x_fcrop_program(core, index, t2x_fcrop_win);
	mutex_unlock(&t2x_fcrop_mutex);
}

int t2x_fcrop_set(struct tx_isp_core_device *core, const uint32_t *f)
{
	uint32_t W = core->contrl.inwidth, H = core->contrl.inheight;
	int full, fits = 0, open = 0, ret, i;
	static const int ds[] = {
		ISP_DS1_VIDEO_CHANNEL,
#if TX_ISP_EXIST_DS2_CHANNEL
		ISP_DS2_VIDEO_CHANNEL,
#endif
	};

	if (core->bypass == TX_ISP_FRAME_CHANNEL_BYPASS_ISP_ENABLE)
		return -EPERM;
	ret = tx_isp_fcrop_check(f, W, H);
	if (ret)
		return ret;
	full = tx_isp_fcrop_is_full(f, W, H);

	mutex_lock(&t2x_fcrop_mutex);
	if (!full) {
		for (i = 0; i < ARRAY_SIZE(ds); i++) {
			unsigned int crop;
			frame_chan_vdev_t *vdev = t2x_fcrop_ds(core, ds[i], &crop);

			if (!vdev || atomic_read(&vdev->state) == TX_ISP_STATE_STOP)
				continue;
			open = 1;
			if (t2x_fcrop_zoomable(vdev, f))
				fits = 1;
		}
		/*
		 * No DS channel open (streamer starting up, or its sub stream
		 * idle and closed): keep the window, a channel picks it up
		 * when it is configured or started.  Refuse only when open
		 * channels exist and none of them can show it.
		 */
		if (open && !fits) {
			ret = -EOPNOTSUPP;	/* no DS channel can show it */
			goto out;
		}
	}
	for (i = 0; i < ARRAY_SIZE(ds); i++)
		t2x_fcrop_program(core, ds[i], full ? NULL : f);
	if (full)
		memset(t2x_fcrop_win, 0, sizeof(t2x_fcrop_win));
	else
		memcpy(t2x_fcrop_win, f, sizeof(t2x_fcrop_win));
	t2x_fcrop_win[0] = full ? 0 : 1;
out:
	mutex_unlock(&t2x_fcrop_mutex);
	return ret;
}

/*
 * The tuning session ended (the streamer closed the tuning device, e.g. on
 * restart): drop the window and give the DS channels their own geometry
 * back.  The window would otherwise outlive the streamer that set it and be
 * applied again to the next streamer's channels, whose idea of the crop
 * state starts at "off".
 */
void t2x_fcrop_release(struct tx_isp_core_device *core)
{
	static const int ds[] = {
		ISP_DS1_VIDEO_CHANNEL,
#if TX_ISP_EXIST_DS2_CHANNEL
		ISP_DS2_VIDEO_CHANNEL,
#endif
	};
	int i;

	mutex_lock(&t2x_fcrop_mutex);
	if (tx_isp_fcrop_enabled(t2x_fcrop_win)) {
		for (i = 0; i < ARRAY_SIZE(ds); i++)
			t2x_fcrop_program(core, ds[i], NULL);
		memset(t2x_fcrop_win, 0, sizeof(t2x_fcrop_win));
		printk(KERN_WARNING "tx-isp: front crop released with the tuning session: full sensor window restored\n");
	}
	mutex_unlock(&t2x_fcrop_mutex);
}

void t2x_fcrop_get(struct tx_isp_core_device *core, uint32_t *f)
{
	mutex_lock(&t2x_fcrop_mutex);
	tx_isp_fcrop_get(t2x_fcrop_win, core->contrl.inwidth,
			 core->contrl.inheight, f);
	mutex_unlock(&t2x_fcrop_mutex);
}

static int isp_core_frame_channel_streamon_locked(struct tx_isp_core_device *core, int value)
{
	frame_chan_vdev_t *vdev = (frame_chan_vdev_t *)value;
	struct tx_isp_frame_channel *chan = &(core->chans[vdev->index]);
	struct frame_channel_attribute *attr = &vdev->attr;
	struct v4l2_format *output = &(attr->output);
	unsigned int base = 0x00b00 + 0x100 * vdev->index; // the base of address of dma channel write
	unsigned int primary;
	unsigned long flags;

	/*
	 * #467: the ISP IRQ stays enabled between streamers and walks these
	 * fields (isp_configure_base_addr); reset them under the channel lock.
	 */
	spin_lock_irqsave(&chan->slock, flags);
	memset(chan->bank_flag, 0 ,sizeof(chan->bank_flag));
	memset(chan->vflip_flag, 0 ,sizeof(chan->vflip_flag));
	memset(chan->banks_addr, 0 ,sizeof(chan->banks_addr));
	chan->end = 0;
	chan->start = 0;
	chan->last_done = 0;
	chan->dma_state = 0;
	chan->vflip_state = 0xff;
	chan->state = TX_ISP_STATE_STOP;
	spin_unlock_irqrestore(&chan->slock, flags);

	chan->usingbanks = vdev->reqbufs > ISP_DMA_WRITE_MAXBASE_NUM ? ISP_DMA_WRITE_MAXBASE_NUM : vdev->reqbufs;
	chan->dma_cancels = 0;

	switch (output->fmt.pix.pixelformat) {
		case V4L2_PIX_FMT_NV12:
		case V4L2_PIX_FMT_NV21:
			/* dma channel uv write */
			primary = APICAL_READ_32(base + 0x80);
			primary |= (1 << 9);
			APICAL_WRITE_32(base + 0x80, primary);
			APICAL_WRITE_32(base + 0x9c, chan->usingbanks > 0 ? chan->usingbanks -1 : 0);//MAX BANK
		case V4L2_PIX_FMT_YUYV:
		case V4L2_PIX_FMT_UYVY:
		case V4L2_PIX_FMT_YUV444:
		case V4L2_PIX_FMT_RGB565:
		case V4L2_PIX_FMT_BGR24:
		case V4L2_PIX_FMT_BGR32:
		case V4L2_PIX_FMT_RGB310:
		case V4L2_PIX_FMT_SBGGR12:
		case V4L2_PIX_FMT_SGBRG12:
		case V4L2_PIX_FMT_SGRBG12:
		case V4L2_PIX_FMT_SRGGB12:
			/* dma channel y write */
			primary = APICAL_READ_32(base);
			primary |= (1 << 9);
			APICAL_WRITE_32(base, primary);
			APICAL_WRITE_32(base + 0x1c, chan->usingbanks > 0 ? chan->usingbanks -1 : 0);//MAX BANK
			break;
		default:
			break;
	}

	/* streamon */
	spin_lock_irqsave(&chan->slock, flags);
	chan->state = TX_ISP_STATE_RUN;
	spin_unlock_irqrestore(&chan->slock, flags);
	apical_isp_input_port_field_mode_write(0); // Temporary measures
	mutex_lock(&core->mlock);
	atomic_add(TX_ISP_STATE_RUN, &core->chan_state);
	mutex_unlock(&core->mlock);

	return ISP_SUCCESS;
}

/*
 * openimp #2230 (beyond vendor, stock has no common lock either): the
 * stream-on resets the channel bank state and sets RUN; a core stream-off
 * (isp_core_video_s_stream(0)) stopping the same channel sleeps in the DMA
 * wait between its two locked sections.  Both run under core->stop_lock, so
 * the stream-on comes fully before or after a stop.
 */
T20_CORE_FN int isp_core_frame_channel_streamon(struct tx_isp_core_device *core, int value)
{
	int ret;

	mutex_lock(&core->stop_lock);
	ret = isp_core_frame_channel_streamon_locked(core, value);
	mutex_unlock(&core->stop_lock);
	return ret;
}

/* openimp #470 (beyond vendor, user OK 2026-11-13): the vendor spins on the
 * DMA writer busy bit without limit. Bound it to 500 ms of wall time, then
 * warn and let the caller continue with its cancel write. */
static void isp_dma_writer_wait_idle(unsigned int reg)
{
	/* #1123 F7: 500 ms of wall time, the log prints what really elapsed */
	unsigned int el = t2x_poll_while(APICAL_READ_32(reg) & (1 << 16), 500);

	if (el)
		printk_ratelimited(KERN_WARNING "tx-isp: DMA writer 0x%x still busy after %u ms at stream-off, cancelling\n", reg, el);
}

static int isp_core_frame_channel_streamoff_locked(struct tx_isp_core_device *core, int value)
{
	frame_chan_vdev_t *vdev = (frame_chan_vdev_t *)value;
	struct apical_isp_contrl *contrl = &core->contrl;
	struct frame_channel_format *cfmt;
	struct tx_isp_frame_channel *chan = &(core->chans[vdev->index]);
	struct frame_channel_attribute *attr = &vdev->attr;
	struct v4l2_format *output = &(attr->output);
	unsigned int base = 0x00b00 + 0x100 * vdev->index; // the base of address of dma channel write
	unsigned int primary;
	unsigned long flags;
	int ret = ISP_SUCCESS;

	spin_lock_irqsave(&chan->slock, flags);
	if (chan->state == TX_ISP_STATE_STOP) {
		/*
		 * openimp #406: the core stream-off (isp_core_video_s_stream(0))
		 * may have stopped this channel while its frame channel was still
		 * streaming; a QBUF after that (streamer exiting) still pushed the
		 * vb2 buffer onto chan->fifo.  Returning here kept those entries:
		 * the next streamer's REQBUFS freed the vb2 buffers and its
		 * STREAMON queued new ones behind the stale ones, and the frame
		 * IRQ (isp_configure_base_addr -> pop_buffer_fifo) then did a
		 * list_del on freed memory (oops in IRQ, panic, reset).  Drop them.
		 */
		cleanup_buffer_fifo(&chan->fifo);
		spin_unlock_irqrestore(&chan->slock, flags);
		return ISP_SUCCESS;
	}
	spin_unlock_irqrestore(&chan->slock, flags);

	switch (output->fmt.pix.pixelformat) {
		case V4L2_PIX_FMT_NV12:
		case V4L2_PIX_FMT_NV21:
			/* dma channel uv write */
			isp_dma_writer_wait_idle(base + 0xa4);
			primary = APICAL_READ_32(base + 0x80);
			primary &= ~(1 << 9);
			APICAL_WRITE_32(base + 0x80, primary);
			APICAL_WRITE_32(base + 0x9c, 0x08);// axi_port_enable set 0, frame_write_cancel set 1.
		case V4L2_PIX_FMT_YUYV:
		case V4L2_PIX_FMT_UYVY:
		case V4L2_PIX_FMT_YUV444:
		case V4L2_PIX_FMT_RGB565:
		case V4L2_PIX_FMT_BGR24:
		case V4L2_PIX_FMT_BGR32:
		case V4L2_PIX_FMT_RGB310:
			/* dma channel y write */
			isp_dma_writer_wait_idle(base + 0x24);
			primary = APICAL_READ_32(base);
			primary &= ~(1 << 9);
			APICAL_WRITE_32(base, primary);
			APICAL_WRITE_32(base + 0x1c, 0x08);// axi_port_enable set 0, frame_write_cancel set 1.
			break;
		default:
			break;
	}

	/* streamoff */
	spin_lock_irqsave(&chan->slock, flags);
	chan->state = TX_ISP_STATE_STOP;
	cleanup_buffer_fifo(&chan->fifo);
	cleanup_chan_banks(chan);
	spin_unlock_irqrestore(&chan->slock, flags);

	atomic_sub(TX_ISP_STATE_RUN, &core->chan_state);

	/* reset output parameters */
	cfmt = &(isp_output_fmt[contrl->fmt_end]);
	output->fmt.pix.width = contrl->inwidth;
	output->fmt.pix.height = contrl->inheight;
	output->fmt.pix.pixelformat = cfmt->fourcc;
	output->fmt.pix.bytesperline = output->fmt.pix.width * cfmt->depth / 8;
	output->fmt.pix.sizeimage = output->fmt.pix.bytesperline * output->fmt.pix.height;

	return ret;
}

/*
 * openimp #1949: the state test and the state change above are two locked
 * sections with a sleeping DMA wait between them.  The frame channel
 * STREAMOFF and the core stream-off (isp_core_video_s_stream(0)) share no
 * lock, so both could pass the test and stop the same channel:
 * core->chan_state went down twice.  The second stopper waits here and then
 * finds the channel stopped.
 */
T20_CORE_FN int isp_core_frame_channel_streamoff(struct tx_isp_core_device *core, int value)
{
	int ret;

	mutex_lock(&core->stop_lock);
	ret = isp_core_frame_channel_streamoff_locked(core, value);
	mutex_unlock(&core->stop_lock);
	return ret;
}

T20_CORE_FN int isp_core_frame_channel_queue_buffer(struct tx_isp_core_device *core, int value)
{
	struct frame_channel_video_buffer *vbuf = (struct frame_channel_video_buffer *)value;
	frame_chan_vdev_t *vdev = (frame_chan_vdev_t *)vbuf->buf.priv;
	struct tx_isp_frame_channel *chan = &(core->chans[vdev->index]);
	unsigned long flags;
	spin_lock_irqsave(&chan->slock, flags);
	/* #467: a buffer already on the FIFO must not be linked a second time */
	if (!tx_isp_t2x_entry_linked(&vbuf->buf.entry))
		push_buffer_fifo(&chan->fifo, &vbuf->buf);
	spin_unlock_irqrestore(&chan->slock, flags);
	return ISP_SUCCESS;
}

/* #467: vb2 frees this buffer next (buf_cleanup): take it off the FIFO. */
T20_CORE_FN int isp_core_frame_channel_free_buffer(struct tx_isp_core_device *core, int value)
{
	struct frame_channel_video_buffer *vbuf = (struct frame_channel_video_buffer *)value;
	frame_chan_vdev_t *vdev = (frame_chan_vdev_t *)vbuf->buf.priv;
	struct tx_isp_frame_channel *chan;
	unsigned long flags;

	if (!vdev || vdev->index < 0 || vdev->index >= ISP_MAX_OUTPUT_VIDEOS)
		return ISP_SUCCESS;
	chan = &(core->chans[vdev->index]);
	spin_lock_irqsave(&chan->slock, flags);
	if (tx_isp_t2x_entry_linked(&vbuf->buf.entry)) {
		list_del_init(&vbuf->buf.entry);
		pr_warn_ratelimited("tx-isp: chan%d: freed buffer %d was still on the core FIFO (#467)\n",
#ifdef TX_ISP_T20_K7
				    vdev->index, vbuf->vb.index);
#else
				    vdev->index, vbuf->vb.v4l2_buf.index);
#endif
	}
	spin_unlock_irqrestore(&chan->slock, flags);
	return ISP_SUCCESS;
}

T20_CORE_FN void isp_core_config_frame_channel_attr(struct tx_isp_core_device *core)
{
	struct apical_isp_contrl *contrl = &core->contrl;
	struct tx_isp_frame_channel *chan = core->chans;
	struct frame_channel_attribute *attr;
	struct frame_channel_format *cfmt;
	int index = 0;

	cfmt = &(isp_output_fmt[contrl->fmt_end]);
	for (index = 0; index < ISP_MAX_OUTPUT_VIDEOS; index++) {
		attr = &(chan[index].video.attr);
		attr->output.fmt.pix.width = contrl->inwidth;
		attr->output.fmt.pix.height = contrl->inheight;
		attr->output.fmt.pix.pixelformat = cfmt->fourcc;
		attr->output.fmt.pix.bytesperline = attr->output.fmt.pix.width * cfmt->depth / 8;
		attr->output.fmt.pix.sizeimage = attr->output.fmt.pix.bytesperline * attr->output.fmt.pix.height;
	}
}

/*
 * ----------------- init device ------------------------
 */

T20_CORE_FN int isp_core_frame_channel_init(struct tx_isp_core_device *core)
{
	struct v4l2_subdev *sd = &core->sd;
	struct v4l2_device *v4l2_dev = sd->v4l2_dev;
	struct tx_isp_frame_channel *chans;
	struct frame_channel_attribute *attr;
	frame_chan_vdev_t *video;
	int ret = ISP_SUCCESS;
	int i;

	chans = (struct tx_isp_frame_channel *)kzalloc(sizeof(*chans) * ISP_MAX_OUTPUT_VIDEOS, GFP_KERNEL);
	if (!chans) {
		v4l2_err(v4l2_dev, "Failed to allocate sensor device\n");
		ret = -ENOMEM;
		goto exit;
	}
	/* #1959: a registered node can be opened at once; its open uses core->chans, fifo and slock */
	for (i = 0; i < ISP_MAX_OUTPUT_VIDEOS; i++) {
		init_buffer_fifo(&(chans[i].fifo));
		spin_lock_init(&(chans[i].slock));
	}
	atomic_set(&core->chan_state, TX_ISP_STATE_START);
	core->chans = chans;
#if TX_ISP_EXIST_FR_CHANNEL
	/* init FR channel */
	video = &(chans[ISP_FR_VIDEO_CHANNEL].video);
	video->parent = sd;
	video->vbm = core->vbm;
	video->index = ISP_FR_VIDEO_CHANNEL;
	ret = tx_isp_frame_channel_device_register(video);
	if (ret) {
		v4l2_err(v4l2_dev, "Failed to register fr channel device\n");
		goto err_fr_channel;
	}
	attr = &(video->attr);
	attr->max_width = TX_ISP_FR_CHANNEL_MAX_WIDTH;
	attr->max_height = TX_ISP_FR_CHANNEL_MAX_HEIGHT;
	attr->min_width = 128;
	attr->min_height = 128;
	attr->step_width = 8;
	attr->step_height = 8;
#endif
	/* init DS1 channel */
	video = &(chans[ISP_DS1_VIDEO_CHANNEL].video);
	video->parent = sd;
	video->vbm = core->vbm;
	video->index = ISP_DS1_VIDEO_CHANNEL;
	ret = tx_isp_frame_channel_device_register(video);
	if (ret) {
		v4l2_err(v4l2_dev, "Failed to register ds1 channel device\n");
		goto err_ds1_channel;
	}
	attr = &(video->attr);
	attr->max_width = TX_ISP_DS1_CHANNEL_MAX_WIDTH;
	attr->max_height = TX_ISP_DS1_CHANNEL_MAX_HEIGHT;
	attr->min_width = 128;
	attr->min_height = 128;
	attr->step_width = 8;
	attr->step_height = 8;

#if TX_ISP_EXIST_DS2_CHANNEL
	/* init DS2 channel */
	video = &(chans[ISP_DS2_VIDEO_CHANNEL].video);
	video->parent = sd;
	video->vbm = core->vbm;
	video->index = ISP_DS2_VIDEO_CHANNEL;
	ret = tx_isp_frame_channel_device_register(video);
	if (ret) {
		v4l2_err(v4l2_dev, "Failed to register ds2 channel device\n");
		goto err_ds2_channel;
	}
	attr = &(video->attr);
	attr->max_width = TX_ISP_DS2_CHANNEL_MAX_WIDTH;
	attr->max_height = TX_ISP_DS2_CHANNEL_MAX_HEIGHT;
	attr->min_width = 128;
	attr->min_height = 128;
	attr->step_width = 8;
	attr->step_height = 8;
#endif
	return ISP_SUCCESS;

#if TX_ISP_EXIST_DS2_CHANNEL
err_ds2_channel:
	video = &(chans[ISP_DS1_VIDEO_CHANNEL].video);
	tx_isp_frame_channel_device_unregister(video);
#endif
err_ds1_channel:
	video = &(chans[ISP_FR_VIDEO_CHANNEL].video);
	tx_isp_frame_channel_device_unregister(video);
#if TX_ISP_EXIST_FR_CHANNEL
err_fr_channel:
#endif
	core->chans = NULL;
	atomic_set(&core->chan_state, TX_ISP_STATE_STOP);
exit:
	kfree(chans);
	return ret;
}

T20_CORE_FN int isp_core_frame_channel_deinit(struct tx_isp_core_device *core)
{
	struct tx_isp_frame_channel *chans = core->chans;
	frame_chan_vdev_t *video;

#if TX_ISP_EXIST_FR_CHANNEL
	video = &(chans[ISP_FR_VIDEO_CHANNEL].video);
	tx_isp_frame_channel_device_unregister(video);
#endif
	video = &(chans[ISP_DS1_VIDEO_CHANNEL].video);
	tx_isp_frame_channel_device_unregister(video);
#if TX_ISP_EXIST_DS2_CHANNEL
	video = &(chans[ISP_DS2_VIDEO_CHANNEL].video);
	tx_isp_frame_channel_device_unregister(video);
#endif

	kfree(chans);
	atomic_set(&core->chan_state, TX_ISP_STATE_STOP);
	return ISP_SUCCESS;
}

static int t2x_fcrop_s_ctrl(struct tx_isp_core_device *core,
			    struct v4l2_control *ctrl)
{
	uint32_t f[TX_ISP_FCROP_WORDS];

	if (copy_from_user(f, (const void __user *)ctrl->value, sizeof(f)))
		return -EFAULT;
	return t2x_fcrop_set(core, f);
}

static int t2x_fcrop_g_ctrl(struct tx_isp_core_device *core,
			    struct v4l2_control *ctrl)
{
	uint32_t f[TX_ISP_FCROP_WORDS];

	t2x_fcrop_get(core, f);
	if (copy_to_user((void __user *)ctrl->value, f, sizeof(f)))
		return -EFAULT;
	return ISP_SUCCESS;
}

/* 1 = handled (*ret set), 0 = not one of these controls */
T20_CORE_FN int t2x_csc_fcrop_ctrl(struct tx_isp_core_device *core,
			      struct v4l2_control *ctrl, int set, int *ret)
{
	switch (ctrl->id) {
	case TX_ISP_CID_CSC_ATTR:
		*ret = set ? t2x_csc_s_ctrl(core, ctrl) : t2x_csc_g_ctrl(core, ctrl);
		return 1;
	case TX_ISP_CID_FRONT_CROP:
		*ret = set ? t2x_fcrop_s_ctrl(core, ctrl) : t2x_fcrop_g_ctrl(core, ctrl);
		return 1;
	}
	return 0;
}
