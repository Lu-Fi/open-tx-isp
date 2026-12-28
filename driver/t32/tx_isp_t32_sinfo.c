// SPDX-License-Identifier: GPL-2.0
/*
 * T32 adapter for the shared sensor registry (driver/common/tx_isp_sinfo.c)
 * and the module entry points.
 *
 * Offsets: struct tx_isp_sensor of the T32 4.4.94 SDK, measured with the
 * target toolchain (see tx_isp_t32_abi.h).  The wiring lives in the sensor's
 * inline register-info copy (T32_SENSOR_INFO).
 */
#include <linux/module.h>
#include <linux/i2c.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/errno.h>

#include "../include/tx_isp/tx_isp_sinfo.h"
#include "tx_isp_t32_abi.h"

static const struct tx_isp_sinfo_config tx_isp_sinfo_config = {
#ifdef TX_ISP_T33
	.flags = TX_ISP_SINFO_REGINFO_WIRING,
#else
	/* tx-isp-t32.ko sinfo_show 0x140c / 0x141c: struct tx_isp_video_in +0x48 / +0x4c (the T33 module has no such files) */
	.flags = TX_ISP_SINFO_REGINFO_WIRING | TX_ISP_SINFO_FPS_RANGE,
	.min_fps_offset = T32_SENSOR_VIDEO + 0x48,
	.max_fps_offset = T32_SENSOR_VIDEO + 0x4c,
#endif
	.client_offset = T32_SD_DEV_PRIV,
	.attr_offset = T32_SENSOR_VIDEO + T32_VIDEO_ATTR,
	.width_offset = T32_SENSOR_VIDEO + T32_VIDEO_MBUS_WIDTH,
	.height_offset = T32_SENSOR_VIDEO + T32_VIDEO_MBUS_HEIGHT,
	.fps_offset = T32_SENSOR_VIDEO + T32_VIDEO_FPS,
	.adapter_nr_offset = offsetof(struct i2c_adapter, nr),	/* client->adapter->nr, as stock sinfo_show (openimp #2082) */
	.attr_name_offset = 0,
	.attr_chip_id_offset = 4,
	.info_offset = T32_SENSOR_INFO,
	.info_mclk_offset = 0x64,
	.info_boot_offset = 0x68,
	.info_interface_offset = 0x60,
	.info_rst_gpio_offset = 0x48,
	.info_pwdn_gpio_offset = 0x4c,
};

/*
 * openimp #513: the T32/T33 SDK sensor modules never call
 * tx_isp_sinfo_driver_add(); private_i2c_add_driver() publishes the driver
 * instead (tx_isp_t32_funcs.c), so name and i2c_addr stay filled while the
 * sensor module is loaded and no streamer holds the sensor.  The wiring
 * (mclk) is only known from the streamer's registration: no "1" default for
 * an unknown wiring (the cv2005 of the T33L is on MCLK0, a guessed 1 made the
 * streamer's auto-detect pick the wrong clock).
 */
#define TX_ISP_SINFO_NO_MCLK_DEFAULT
#define TX_ISP_SINFO_ZERO_EMPTY
#include "../common/tx_isp_sinfo.c"

#include "tx_isp_t32.h"
#include "tx_isp_t32_soc.h"

static int __init tx_isp_t32_init(void)
{
	int ret;

	ret = tx_isp_sinfo_init();	/* before the devices: a client may register a sensor at once (#2175) */
	if (ret)
		return ret;
	ret = tx_isp_t32_core_init();
	if (ret)
		tx_isp_sinfo_exit();
	return ret;
}

static void __exit tx_isp_t32_exit(void)
{
	tx_isp_t32_core_exit();	/* releases the sensor through the registry */
	tx_isp_sinfo_exit();
}

module_init(tx_isp_t32_init);
module_exit(tx_isp_t32_exit);
MODULE_DESCRIPTION(T32_SOC_DESC);
MODULE_LICENSE("GPL");
