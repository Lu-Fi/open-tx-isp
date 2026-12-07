/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T40 sensor video block views used by the de-lifted sync_sensor_attr paths of
 * tx_isp_t40_recovered.c.  Layouts follow the T40 SDK 1.3.1 tx-isp-common.h
 * (struct tx_isp_video_in, struct tx_isp_sensor_attribute,
 * struct tx_isp_sensor_register_info) and the offsets the OEM tx-isp-t40.ko
 * reads (csi_sensor_ops_sync_sensor_attr 0x19058, ispcore_sync_sensor_attr).
 * Only the words those functions use are named; the rest keeps the layout.
 */
#ifndef TX_ISP_T40_VIDEO_IN_H
#define TX_ISP_T40_VIDEO_IN_H

#include <linux/types.h>

/* struct tx_isp_sensor_register_info: the OEM reads the u16 sensor_id at +0x54
 * as the channel slot of the 96-byte video block copies. */
struct t40_sensor_register_info_view {
	uint8_t reserved_00[0x54];	/* name[32], cbus_type, i2c/spi union, gpios */
	uint16_t sensor_id;		/* +0x54 */
};

/* Halfword run of tx_isp_sensor_attribute at +0xa8 (integration limits, frame size, apply delays).  The OEM copies
 * these with single halfword loads/stores; the 2-byte alignment of this view keeps the compiler from merging
 * neighbouring halfwords into word accesses. */
struct t40_sensor_attr_timing {
	uint16_t min_integration_time;		/* +0xa8 */
	uint16_t min_integration_time_native;	/* +0xaa */
	uint16_t max_integration_time_native;	/* +0xac */
	uint16_t integration_time_limit;	/* +0xae */
	uint32_t integration_time;		/* +0xb0 */
	uint16_t total_width;			/* +0xb4 */
	uint16_t total_height;			/* +0xb6 */
	uint16_t max_integration_time;		/* +0xb8 */
	uint16_t integration_time_apply_delay;	/* +0xba */
	uint16_t again_apply_delay;		/* +0xbc */
	uint16_t dgain_apply_delay;		/* +0xbe */
	uint16_t one_line_expr_in_us;		/* +0xc0 */
} __attribute__((packed, aligned(2)));

/* struct tx_isp_sensor_attribute, fields from max_again on (bus union before). */
struct t40_sensor_attribute_view {
	uint8_t reserved_00[0x98];	/* name .. dbus union, data_type */
	uint32_t max_again;		/* +0x98 */
	uint32_t max_dgain;		/* +0x9c */
	uint32_t again;			/* +0xa0 */
	uint32_t dgain;			/* +0xa4 */
	struct t40_sensor_attr_timing timing;	/* +0xa8 */
	uint8_t reserved_c2[0x10c - 0xc2];	/* sensor_ctrl callbacks */
	uint16_t min_integration_time_short;	/* +0x10c */
	uint16_t max_integration_time_short;	/* +0x10e */
	uint32_t integration_time_short;	/* +0x110 */
	uint32_t max_again_short;	/* +0x114 */
};

/* struct tx_isp_video_in (96 bytes). */
struct t40_video_in_view {
	uint32_t width;			/* +0x00: struct tisp_mbus_framefmt width */
	uint32_t height;		/* +0x04: mbus height */
	uint32_t mbus_code;		/* +0x08: tisp_mbus_framefmt code */
	uint8_t mbus_rest[0x24];	/* rest of the mbus format */
	uint32_t mbus_change;		/* +0x30 */
	struct t40_sensor_attribute_view *attr;		/* +0x34 */
	struct t40_sensor_register_info_view *info;	/* +0x38 */
	uint32_t vi_max_width;		/* +0x3c */
	uint32_t vi_max_height;		/* +0x40 */
	uint32_t fps;			/* +0x44 */
	uint32_t min_fps;		/* +0x48 */
	uint32_t max_fps;		/* +0x4c */
	int32_t grp_id;			/* +0x50 */
	int32_t vic_id;			/* +0x54 */
	uint32_t shvflip;		/* +0x58 */
	int32_t state;			/* +0x5c */
};

/* CSI sub-device: per-channel copies of the sensor video block at +0x114
 * (attr pointer of slot 0 = REGTRACE_CSI_CHANNEL_BASE_OFFSET 0x148). */
struct t40_csi_video_slots {
	uint8_t reserved_000[0x114];
	struct t40_video_in_view video[3];
};

/* ISP core: per-channel copies of the sensor video block at +0x13c
 * (t40_core_fps(): fps at +0x13c + 0x44 = 384). */
struct t40_core_video_slots {
	uint8_t reserved_000[0x13c];
	struct t40_video_in_view video[3];
};

/* Sub-device word at +0x10c: the owning device (core) pointer. */
struct t40_subdev_owner_view {
	uint8_t reserved_000[0x10c];
	uint32_t owner;			/* +0x10c */
};

#endif /* TX_ISP_T40_VIDEO_IN_H */
