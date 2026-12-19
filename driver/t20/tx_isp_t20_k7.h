/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Linux 7.x names for the 3.10 kernel API the in-repo T20 sources use
 * (included before every unit of the 7.x build only, see Kbuild).  What the
 * SDK's 7.x port changed in its own copies of these sources is done here or
 * under TX_ISP_T20_K7 in the in-repo copies.
 */
#ifndef TX_ISP_T20_K7_H
#define TX_ISP_T20_K7_H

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

#endif /* TX_ISP_T20_K7_H */
