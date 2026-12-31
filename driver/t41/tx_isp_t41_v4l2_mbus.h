/* SPDX-License-Identifier: GPL-2.0 */
#ifndef TX_ISP_T41_V4L2_MBUS_H
#define TX_ISP_T41_V4L2_MBUS_H

/*
 * Bayer format of a mainline sensor driver (MEDIA_BUS_FMT_*) as the T41 core
 * wants it: TISP_VI_FMT_* (0x5200 + 4 * depth + order, the order is BGGR,
 * GBRG, GRBG, RGGB) and TX_SENSOR_RAW8 / RAW10 / RAW12 for the CSI.
 */
struct t41_v4l2_mbus {
	u16 mbus;
	u16 vi_fmt;
	u32 csi_fmt;
};

static const struct t41_v4l2_mbus t41_v4l2_mbus_tab[] = {
	{ MEDIA_BUS_FMT_SBGGR8_1X8,   0x5200, 0 },
	{ MEDIA_BUS_FMT_SGBRG8_1X8,   0x5201, 0 },
	{ MEDIA_BUS_FMT_SGRBG8_1X8,   0x5202, 0 },
	{ MEDIA_BUS_FMT_SRGGB8_1X8,   0x5203, 0 },
	{ MEDIA_BUS_FMT_SBGGR10_1X10, 0x5204, 1 },
	{ MEDIA_BUS_FMT_SGBRG10_1X10, 0x5205, 1 },
	{ MEDIA_BUS_FMT_SGRBG10_1X10, 0x5206, 1 },
	{ MEDIA_BUS_FMT_SRGGB10_1X10, 0x5207, 1 },
	{ MEDIA_BUS_FMT_SBGGR12_1X12, 0x5208, 2 },
	{ MEDIA_BUS_FMT_SGBRG12_1X12, 0x5209, 2 },
	{ MEDIA_BUS_FMT_SGRBG12_1X12, 0x520a, 2 },
	{ MEDIA_BUS_FMT_SRGGB12_1X12, 0x520b, 2 },
};

/* NULL: not a raw Bayer format the core can take */
static inline const struct t41_v4l2_mbus *t41_v4l2_mbus_find(u32 mbus)
{
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(t41_v4l2_mbus_tab); i++)
		if (t41_v4l2_mbus_tab[i].mbus == mbus)
			return &t41_v4l2_mbus_tab[i];
	return NULL;
}

#endif /* TX_ISP_T41_V4L2_MBUS_H */
