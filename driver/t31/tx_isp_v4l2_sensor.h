/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __TX_ISP_V4L2_SENSOR_H__
#define __TX_ISP_V4L2_SENSOR_H__

struct i2c_adapter;
struct i2c_client;
struct tx_isp_subdev;

#ifdef TX_ISP_T31_V4L2_SENSOR
struct tx_isp_subdev *tx_isp_v4l2_sensor_get(struct i2c_adapter *adapter,
					     const char *name);
void tx_isp_v4l2_sensor_put(struct tx_isp_subdev *sd);

/* The i2c client behind an attached mainline sensor, or NULL. AddSensor
   publishes its bus and address into the sensor registry; the streamer's
   register info carries neither when sensor.i2c_addr is unset. */
struct i2c_client *tx_isp_v4l2_sensor_client(struct tx_isp_subdev *sd);
#else
/* No V4L2 core in this kernel: sensors are the sensor-src modules. */
static inline struct tx_isp_subdev *
tx_isp_v4l2_sensor_get(struct i2c_adapter *adapter, const char *name)
{
	return NULL;
}

static inline void tx_isp_v4l2_sensor_put(struct tx_isp_subdev *sd)
{
}

static inline struct i2c_client *
tx_isp_v4l2_sensor_client(struct tx_isp_subdev *sd)
{
	return NULL;
}
#endif

#endif /* __TX_ISP_V4L2_SENSOR_H__ */
