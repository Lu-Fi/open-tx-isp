/* SPDX-License-Identifier: GPL-2.0 */
/*
 * The kernel interface of the T10 / T20 driver: the only place, with Kbuild and the other *osdep* files, that asks
 * which kernel it is built for (docs/DRIVER_LAYOUT.md, tests/check_t20_osdep_1958.sh).  Kbuild sets TX_ISP_T20_K7 for
 * 7.x and includes this file there before every unit, so that the 3.10 names below exist everywhere.
 */
#ifndef TX_ISP_T20_OSDEP_H
#define TX_ISP_T20_OSDEP_H

#ifdef TX_ISP_T20_K7

#include <linux/clk.h>
#include <linux/compiler.h>
#include <linux/media-bus-format.h>
#include <linux/seq_file.h>
#include <linux/string.h>

/* sdk/platform.c: clocks by the ISP node's clock-names, rates the CGU can make */
struct clk *tx_isp_clk_get(struct device *dev, const char *name);
int tx_isp_clk_set_rate(struct clk *clk, unsigned long rate);

/* 3.19 made seq_printf() void; the 3.10 callers add up its old 0 return */
#define seq_printf(m, ...)	({ seq_printf(m, __VA_ARGS__); 0; })
/* 6.8 dropped strlcpy(); no caller uses its return value */
#define strlcpy(dst, src, size)	((void)strscpy(dst, src, size))
#define PDE_DATA(inode)		pde_data(inode)
#define VFL_TYPE_GRABBER	VFL_TYPE_VIDEO
#define INIT_COMPLETION(c)	reinit_completion(&(c))
#define ioremap_nocache(offset, size)	ioremap(offset, size)
/* 4.15 dropped ACCESS_ONCE() */
#define ACCESS_ONCE(x)		READ_ONCE(x)
/* 4.5 dropped the extra_links argument */
#define media_entity_init(entity, num_pads, pads, extra_links) \
	media_entity_pads_init(entity, num_pads, pads)

/* 4.x renamed the media bus codes */
#define V4L2_MBUS_FMT_SBGGR8_1X8		MEDIA_BUS_FMT_SBGGR8_1X8
#define V4L2_MBUS_FMT_SBGGR10_DPCM8_1X8		MEDIA_BUS_FMT_SBGGR10_DPCM8_1X8
#define V4L2_MBUS_FMT_SBGGR10_2X8_PADHI_BE	MEDIA_BUS_FMT_SBGGR10_2X8_PADHI_BE
#define V4L2_MBUS_FMT_SBGGR10_2X8_PADHI_LE	MEDIA_BUS_FMT_SBGGR10_2X8_PADHI_LE
#define V4L2_MBUS_FMT_SBGGR10_2X8_PADLO_BE	MEDIA_BUS_FMT_SBGGR10_2X8_PADLO_BE
#define V4L2_MBUS_FMT_SBGGR10_2X8_PADLO_LE	MEDIA_BUS_FMT_SBGGR10_2X8_PADLO_LE
#define V4L2_MBUS_FMT_SBGGR10_1X10		MEDIA_BUS_FMT_SBGGR10_1X10
#define V4L2_MBUS_FMT_SBGGR12_1X12		MEDIA_BUS_FMT_SBGGR12_1X12
#define V4L2_MBUS_FMT_SGBRG8_1X8		MEDIA_BUS_FMT_SGBRG8_1X8
#define V4L2_MBUS_FMT_SGBRG10_DPCM8_1X8		MEDIA_BUS_FMT_SGBRG10_DPCM8_1X8
#define V4L2_MBUS_FMT_SGBRG10_1X10		MEDIA_BUS_FMT_SGBRG10_1X10
#define V4L2_MBUS_FMT_SGBRG12_1X12		MEDIA_BUS_FMT_SGBRG12_1X12
#define V4L2_MBUS_FMT_SGRBG8_1X8		MEDIA_BUS_FMT_SGRBG8_1X8
#define V4L2_MBUS_FMT_SGRBG10_DPCM8_1X8		MEDIA_BUS_FMT_SGRBG10_DPCM8_1X8
#define V4L2_MBUS_FMT_SGRBG10_1X10		MEDIA_BUS_FMT_SGRBG10_1X10
#define V4L2_MBUS_FMT_SGRBG12_1X12		MEDIA_BUS_FMT_SGRBG12_1X12
#define V4L2_MBUS_FMT_SRGGB8_1X8		MEDIA_BUS_FMT_SRGGB8_1X8
#define V4L2_MBUS_FMT_SRGGB10_DPCM8_1X8		MEDIA_BUS_FMT_SRGGB10_DPCM8_1X8
#define V4L2_MBUS_FMT_SRGGB10_1X10		MEDIA_BUS_FMT_SRGGB10_1X10
#define V4L2_MBUS_FMT_SRGGB12_1X12		MEDIA_BUS_FMT_SRGGB12_1X12
#define V4L2_MBUS_FMT_RGB565_2X8_LE		MEDIA_BUS_FMT_RGB565_2X8_LE
#define V4L2_MBUS_FMT_RGB888_3X8_LE		MEDIA_BUS_FMT_RGB888_3X8_LE
#define V4L2_MBUS_FMT_YUYV8_1X16		MEDIA_BUS_FMT_YUYV8_1X16
#define V4L2_MBUS_FMT_Y8_1X8			MEDIA_BUS_FMT_Y8_1X8
#define V4L2_MBUS_FMT_BGR565_2X8_LE		MEDIA_BUS_FMT_BGR565_2X8_LE
#define V4L2_MBUS_FMT_RGB555_2X8_PADHI_LE	MEDIA_BUS_FMT_RGB555_2X8_PADHI_LE
#define V4L2_MBUS_FMT_UYVY8_1_5X8		MEDIA_BUS_FMT_UYVY8_1_5X8
#define V4L2_MBUS_FMT_VYUY8_1_5X8		MEDIA_BUS_FMT_VYUY8_1_5X8
#define V4L2_MBUS_FMT_YUYV8_1_5X8		MEDIA_BUS_FMT_YUYV8_1_5X8
#define V4L2_MBUS_FMT_YVYU8_1_5X8		MEDIA_BUS_FMT_YVYU8_1_5X8

/* the SDK's 7.x tx-isp-common.h spells these CAHNNEL */
#define TX_ISP_FR_CHANNEL_MAX_WIDTH		TX_ISP_FR_CAHNNEL_MAX_WIDTH
#define TX_ISP_FR_CHANNEL_MAX_HEIGHT		TX_ISP_FR_CAHNNEL_MAX_HEIGHT
#define TX_ISP_DS1_CHANNEL_MAX_WIDTH		TX_ISP_DS1_CAHNNEL_MAX_WIDTH
#define TX_ISP_DS1_CHANNEL_MAX_HEIGHT		TX_ISP_DS1_CAHNNEL_MAX_HEIGHT
#define TX_ISP_DS2_CHANNEL_MAX_WIDTH		TX_ISP_DS2_CAHNNEL_MAX_WIDTH
#define TX_ISP_DS2_CHANNEL_MAX_HEIGHT		TX_ISP_DS2_CAHNNEL_MAX_HEIGHT

/* the sensor can be a V4L2 driver of the kernel (tx_isp_t20_bridge.c) */
#define OSDEP_SENSOR_BRIDGE	1
/* the structs have the layout of the stock module */
#define OSDEP_VENDOR_LAYOUT	0
/*
 * Every private ioctl runs under vfd->lock (there is no v4l2_disable_ioctl_locking()): who waits for a frame drops
 * the lock, and stream-off and unregister wake him.
 */
#define OSDEP_WAIT_UNLOCKED	1
/* a sysfs unbind would free the channels under an open node (openimp #2767) */
#define OSDEP_NO_UNBIND		true

/* clocks by the DT node's clock-names; the nearest rate the mainline CGU dividers can make */
#define osdep_clk_get(dev, name)	tx_isp_clk_get(dev, name)
#define osdep_clk_set_rate(clk, rate)	tx_isp_clk_set_rate(clk, rate)

/* a seq_file below /proc; wr = NULL: read only */
#define OSDEP_PROC_OPS(name, op, wr)			\
	static const struct proc_ops name = {		\
		.proc_read = seq_read,			\
		.proc_open = op,			\
		.proc_lseek = seq_lseek,		\
		.proc_release = single_release,		\
		.proc_write = wr,			\
	}

/* the subdev core ops have no g_ctrl / s_ctrl and no g_chip_ident */
#define OSDEP_SUBDEV_CTRL_OPS(g, s)
#define osdep_chip_ident(sd)	v4l2_subdev_call(sd, core, ioctl, TX_ISP_SENSOR_IOCTL_CHIP_IDENT, NULL)

/* every video node's file is a v4l2_fh */
#define osdep_fh_open(file, priv)	v4l2_fh_open(file)
#define osdep_fh_release(file)		v4l2_fh_release(file)
#define osdep_vfd_init(vfd)		((vfd)->device_caps = V4L2_CAP_VIDEO_CAPTURE | V4L2_CAP_STREAMING)

#define osdep_vb_index(vb)		((vb)->index)
#define osdep_vb_memory(vb)		((vb)->memory)
#define osdep_input_name(dst, src)	strscpy(dst, src, sizeof(dst))

#else /* 3.10 */

#define OSDEP_SENSOR_BRIDGE	0
#define OSDEP_VENDOR_LAYOUT	1
#define OSDEP_WAIT_UNLOCKED	0
#define OSDEP_NO_UNBIND		false	/* as stock */

#define osdep_clk_get(dev, name)	clk_get(dev, name)
#define osdep_clk_set_rate(clk, rate)	clk_set_rate(clk, rate)

#define OSDEP_PROC_OPS(name, op, wr)			\
	static const struct file_operations name = {	\
		.read = seq_read,			\
		.open = op,				\
		.llseek = seq_lseek,			\
		.release = single_release,		\
		.write = wr,				\
	}

#define OSDEP_SUBDEV_CTRL_OPS(g, s)	.g_ctrl = g, .s_ctrl = s,
#define osdep_chip_ident(sd)	v4l2_subdev_call(sd, core, g_chip_ident, NULL)

#define osdep_fh_open(file, priv)	((file)->private_data = (priv), 0)
#define osdep_fh_release(file)		0
#define osdep_vfd_init(vfd)		set_bit(V4L2_FL_USE_FH_PRIO, &(vfd)->flags)	/* add lately */

#define osdep_vb_index(vb)		((vb)->v4l2_buf.index)
#define osdep_vb_memory(vb)		((vb)->v4l2_buf.memory)
#define osdep_input_name(dst, src)	strncpy(dst, src, sizeof(src))

#endif

#endif /* TX_ISP_T20_OSDEP_H */
