/* SPDX-License-Identifier: GPL-2.0 */
/* Linux 7.x: a device tree V4L2 sensor as the T20 ISP's sensor (tx_isp_t20_bridge.c) */
#ifndef TX_ISP_T20_BRIDGE_H
#define TX_ISP_T20_BRIDGE_H

#include <linux/types.h>

struct device;
struct module;
struct v4l2_subdev;
struct v4l2_tx_isp_sensor_register_info;

struct v4l2_subdev *tx_isp_t20_v4l2_sensor_get(const struct v4l2_tx_isp_sensor_register_info *info,
					       struct device *isp);
struct module *tx_isp_t20_v4l2_sensor_owner(struct v4l2_subdev *sd);
void tx_isp_t20_v4l2_sensor_put(struct v4l2_subdev *sd);
bool tx_isp_t20_v4l2_sensor_is_bridge(struct v4l2_subdev *sd);
void tx_isp_t20_v4l2_sensor_publish(void);
void tx_isp_t20_v4l2_sensor_unpublish(void);

#endif /* TX_ISP_T20_BRIDGE_H */
