/* SPDX-License-Identifier: GPL-2.0 */
/* A device tree V4L2 sensor of the kernel as the T20 ISP's sensor (tx_isp_t20_bridge.c, 7.x); 3.10: no bridge */
#ifndef TX_ISP_T20_BRIDGE_H
#define TX_ISP_T20_BRIDGE_H

#include <linux/types.h>
#include "tx_isp_t20_osdep.h"

struct device;
struct module;
struct v4l2_subdev;
struct v4l2_tx_isp_sensor_register_info;

#if OSDEP_SENSOR_BRIDGE
struct v4l2_subdev *tx_isp_t20_v4l2_sensor_get(const struct v4l2_tx_isp_sensor_register_info *info,
					       struct device *isp);
struct module *tx_isp_t20_v4l2_sensor_owner(struct v4l2_subdev *sd);
void tx_isp_t20_v4l2_sensor_put(struct v4l2_subdev *sd);
bool tx_isp_t20_v4l2_sensor_is_bridge(struct v4l2_subdev *sd);
void tx_isp_t20_v4l2_sensor_publish(void);
void tx_isp_t20_v4l2_sensor_unpublish(void);
#else
/* this kernel has no sensor driver of its own: the SDK sensor module is the only way */
static inline struct v4l2_subdev *tx_isp_t20_v4l2_sensor_get(const struct v4l2_tx_isp_sensor_register_info *info,
							     struct device *isp) { return NULL; }
static inline struct module *tx_isp_t20_v4l2_sensor_owner(struct v4l2_subdev *sd) { return NULL; }
static inline void tx_isp_t20_v4l2_sensor_put(struct v4l2_subdev *sd) { }
static inline bool tx_isp_t20_v4l2_sensor_is_bridge(struct v4l2_subdev *sd) { return false; }
static inline void tx_isp_t20_v4l2_sensor_publish(void) { }
static inline void tx_isp_t20_v4l2_sensor_unpublish(void) { }
#endif

#endif /* TX_ISP_T20_BRIDGE_H */
