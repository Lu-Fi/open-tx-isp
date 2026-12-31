// SPDX-License-Identifier: GPL-2.0
/*
 * Mainline V4L2 sensor bridge for the T31 tx-isp driver.
 *
 * The recovered tx-isp driver expects a sensor subdev that implements the
 * Ingenic vendor sensor ABI (tx_isp_sensor_attribute, alloc_again, synchronous
 * register programming).  Mainline kernels expose sensors as V4L2 subdevices
 * owned by drivers/media/i2c.  This bridge finds the already probed V4L2
 * subdevice on the I2C bus and implements the vendor ABI on top of the
 * mainline subdev pad ops and controls, so tx-isp can use the in-tree driver
 * without a vendor sensor module.
 */


#include <linux/delay.h>
#include <linux/device.h>
#include <linux/i2c.h>
#include <linux/math64.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <linux/string.h>

#include <media/v4l2-ctrls.h>
#include <media/v4l2-fwnode.h>
#include <media/v4l2-subdev.h>

#include "include/tx_isp.h"
#include "include/tx_isp_device.h"
#include "tx_isp_v4l2_sensor.h"
#include "../common/tx_isp_v4l2_gain.h"

#define TX_V4L2_NAME_LEN	32
#define TX_V4L2_CHIP_ID		0xcb3a
#define TX_V4L2_MIN_EXPOSURE	2

struct tx_isp_v4l2_sensor {
	struct tx_isp_sensor sensor;
	struct platform_device pdev;

	struct v4l2_subdev *vsd;
	struct i2c_client *client;
	struct module *owner;

	struct v4l2_ctrl *exposure;
	struct v4l2_ctrl *gain;
	struct v4l2_ctrl *hblank;
	struct v4l2_ctrl *vblank;
	struct v4l2_ctrl *hflip;
	struct v4l2_ctrl *vflip;
	struct v4l2_ctrl *link_freq;
	struct v4l2_ctrl *pixel_rate;

	char name[TX_V4L2_NAME_LEN];
	/* 1 while the V4L2 subdev is streaming: s_stream() must be paired, the
	 * 7.x core warns (WARNING at v4l2-subdev.c) on an unpaired call. */
	int streaming;
	u32 width;
	u32 height;
	u32 hts;
	u32 vts;
	u32 lanes;
	u64 link_freq_hz;
	u32 pixel_rate_hz;
	struct tx_v4l2_gain_steps gain_steps;
};

static struct tx_isp_subdev *tx_isp_v4l2_sensor_sd;

static struct tx_isp_v4l2_sensor *sd_to_v4l2_sensor(struct tx_isp_subdev *sd)
{
	struct tx_isp_sensor *sensor = tx_isp_get_subdev_hostdata(sd);

	if (!sensor)
		return NULL;

	return container_of(sensor, struct tx_isp_v4l2_sensor, sensor);
}

/* The vendor ABI passes no sensor: the bridge holds one at a time. */
static unsigned int tx_v4l2_alloc_again(unsigned int isp_gain,
					unsigned char shift,
					unsigned int *sensor_again)
{
	struct tx_isp_subdev *sd = READ_ONCE(tx_isp_v4l2_sensor_sd);
	struct tx_isp_v4l2_sensor *s = sd ? sd_to_v4l2_sensor(sd) : NULL;

	if (!s) {
		*sensor_again = 0;
		return 0;
	}
	return tx_v4l2_gain_steps_alloc(&s->gain_steps, isp_gain, sensor_again);
}

/* What the sensor driver makes of a gain, without setting it. */
static u32 tx_v4l2_gain_try(void *ctx, u32 val)
{
	struct v4l2_ctrl *ctrl = ctx;
	s32 old;

	if (!ctrl->ops || !ctrl->ops->try_ctrl)
		return val;
	v4l2_ctrl_lock(ctrl);
	old = ctrl->val;
	ctrl->val = val;
	if (!ctrl->ops->try_ctrl(ctrl))
		val = ctrl->val;
	ctrl->val = old;
	v4l2_ctrl_unlock(ctrl);
	return val;
}

static void tx_v4l2_gain_init(struct tx_isp_v4l2_sensor *s)
{
	struct tx_v4l2_gain_steps *g = &s->gain_steps;
	int ret = tx_v4l2_gain_steps_init(g, s->name, s->gain->minimum,
					  s->gain->maximum, tx_v4l2_gain_try,
					  s->gain);

	if (ret)
		dev_err(&s->client->dev,
			"tx-isp-v4l2: %s: unknown analogue gain unit (%lld..%lld): %d, gain stays at 1x\n",
			s->name, s->gain->minimum, s->gain->maximum, ret);
	else
		dev_info(&s->client->dev,
			 "tx-isp-v4l2: %s: %u gain steps, max log2 %u/65536\n",
			 s->name, g->num, g->max_log2);
}

static unsigned int tx_v4l2_alloc_dgain(unsigned int isp_gain,
					unsigned char shift,
					unsigned int *sensor_dgain)
{
	*sensor_dgain = 0;
	return 0;
}

/*
 * The sensor driver owns the exposure/VTS relationship: it clamps
 * V4L2_CID_EXPOSURE to VTS minus a sensor-specific number of lines and
 * refreshes that range whenever VBLANK changes. Use that clamp instead of a
 * bridge-wide constant, or the AE is told it can integrate more lines than
 * the hardware will accept and covers the shortfall with gain.
 */
static void tx_v4l2_sensor_sync_limits(struct tx_isp_v4l2_sensor *s)
{
	struct tx_isp_sensor_attribute *attr = &s->sensor.attr;
	s32 max = s->exposure->maximum;

	if (max <= 0 || max >= (s32)s->vts) {
		dev_warn(&s->client->dev,
			 "exposure max %d is not below vts %u\n", max, s->vts);
		/* old bridge margin (vts - 4): keep it when the driver gives no range */
		max = s->vts > 4 ? s->vts - 4 : (s32)s->vts - 1;
	}

	attr->total_height = s->vts;
	attr->max_integration_time_native = max;
	attr->integration_time_limit = max;
	attr->max_integration_time = max;
}

static int tx_v4l2_sensor_read_fmt(struct tx_isp_v4l2_sensor *s,
				   struct v4l2_subdev_format *fmt)
{
	struct v4l2_subdev_state *state;
	int ret;

	memset(fmt, 0, sizeof(*fmt));
	fmt->which = V4L2_SUBDEV_FORMAT_ACTIVE;

	state = v4l2_subdev_lock_and_get_active_state(s->vsd);
	if (!state)
		return -EIO;

	ret = v4l2_subdev_call(s->vsd, pad, get_fmt, state, fmt);
	v4l2_subdev_unlock_state(state);
	if (ret)
		dev_err(&s->client->dev, "get_fmt failed: %d\n", ret);
	return ret;
}

static int tx_v4l2_sensor_update(struct tx_isp_v4l2_sensor *s)
{
	struct tx_isp_sensor_attribute *attr = &s->sensor.attr;
	struct v4l2_subdev_format fmt;
	u32 fps;
	int ret;

	ret = tx_v4l2_sensor_read_fmt(s, &fmt);
	if (ret)
		return ret;

	s->width = fmt.format.width;
	s->height = fmt.format.height;
	s->hts = s->width + (u32)v4l2_ctrl_g_ctrl(s->hblank);
	s->vts = s->height + (u32)v4l2_ctrl_g_ctrl(s->vblank);
	{
		s64 pixel_rate = v4l2_ctrl_g_ctrl_int64(s->pixel_rate);

		if (pixel_rate <= 0 || pixel_rate > U32_MAX)
			return -EINVAL;
		s->pixel_rate_hz = pixel_rate;
	}
	if (!s->link_freq->qmenu_int)
		return -EINVAL;
	s->link_freq_hz = s->link_freq->qmenu_int[v4l2_ctrl_g_ctrl(s->link_freq)];

	if (!s->pixel_rate_hz || !s->hts || !s->vts)
		return -EINVAL;

	attr->total_width = s->hts;
	attr->mipi.clk = DIV_ROUND_CLOSEST_ULL(s->link_freq_hz * 2, 1000000);
	attr->mipi.lans = s->lanes;
	attr->mipi.image_twidth = s->width;
	attr->mipi.image_theight = s->height;
	tx_v4l2_sensor_sync_limits(s);
	attr->one_line_expr_in_us =
		DIV_ROUND_CLOSEST_ULL((u64)s->hts * 1000000, s->pixel_rate_hz);

	s->sensor.video.mbus = fmt.format;
	s->sensor.video.vi_max_width = s->width;
	s->sensor.video.vi_max_height = s->height;
	/*
	 * VTS survives a stream restart, so the rate does too: keep it as long
	 * as it describes the running frame, else derive it from the timing.
	 */
	fps = s->sensor.video.fps;
	if (!(fps >> 16) || !(fps & 0xffff) ||
	    DIV_ROUND_CLOSEST_ULL((u64)s->pixel_rate_hz * (fps & 0xffff),
				  (u64)s->hts * (fps >> 16)) != s->vts)
		s->sensor.video.fps =
			((u32)DIV_ROUND_CLOSEST_ULL((u64)s->pixel_rate_hz,
						    (u64)s->hts * s->vts) << 16) | 1;

	return 0;
}

static int tx_v4l2_sensor_g_chip_ident(struct tx_isp_subdev *sd,
				       struct tx_isp_chip_ident *chip)
{
	struct tx_isp_sensor *sensor = tx_isp_get_subdev_hostdata(sd);
	struct tx_isp_sensor_attribute *attr;

	if (!sensor || !chip)
		return -EINVAL;

	attr = sensor->video.attr;
	if (!attr || !attr->name)
		return -EINVAL;

	strscpy(chip->name, attr->name, sizeof(chip->name));
	chip->ident = attr->chip_id;
	chip->revision = "v4l2";

	return 0;
}

static int tx_v4l2_sensor_init(struct tx_isp_subdev *sd, int enable)
{
	struct tx_isp_v4l2_sensor *s = sd_to_v4l2_sensor(sd);
	struct tx_isp_sensor *sensor;
	int ret;

	if (!s)
		return -ENODEV;
	if (!enable)
		return 0;

	ret = tx_v4l2_sensor_update(s);
	if (ret)
		return ret;

	sensor = &s->sensor;
	return tx_isp_call_subdev_notify(sd, TX_ISP_EVENT_SYNC_SENSOR_ATTR,
					 &sensor->video);
}

static int tx_v4l2_sensor_reset(struct tx_isp_subdev *sd, int on)
{
	return 0;
}

/* Single place that touches the sensor's s_stream and keeps it paired. */
static int tx_v4l2_sensor_set_stream(struct tx_isp_v4l2_sensor *s, int enable)
{
	int ret;

	if (!s || !s->vsd)
		return -ENODEV;
	enable = !!enable;
	if (s->streaming == enable)
		return 0;

	ret = v4l2_subdev_call(s->vsd, video, s_stream, enable);
	if (ret == -ENOIOCTLCMD)
		ret = 0;
	if (!ret)
		s->streaming = enable;
	return ret;
}

static int tx_v4l2_sensor_s_stream(struct tx_isp_subdev *sd, int enable)
{
	struct tx_isp_v4l2_sensor *s = sd_to_v4l2_sensor(sd);
	int ret;

	if (!s)
		return -ENODEV;

	if (enable && !s->streaming) {
		ret = tx_v4l2_sensor_update(s);
		if (ret)
			return ret;
	}

	return tx_v4l2_sensor_set_stream(s, enable);
}

static int tx_v4l2_sensor_set_fps(struct tx_isp_subdev *sd, int fps)
{
	struct tx_isp_v4l2_sensor *s = sd_to_v4l2_sensor(sd);
	struct tx_isp_sensor *sensor;
	u32 num = (u32)fps >> 16;
	u32 den = (u32)fps & 0xffff;
	u32 vblank;
	u64 vts;
	int ret;

	if (!s || !num || !den)
		return -EINVAL;

	/* Round: truncating 30 fps at 1080p lands a line short. */
	vts = DIV_ROUND_CLOSEST_ULL((u64)s->pixel_rate_hz * den,
				    (u64)s->hts * num);
	if (vts <= s->height || vts - s->height > (u64)s->vblank->maximum)
		return -ERANGE;

	ret = v4l2_ctrl_s_ctrl(s->vblank, (s32)(vts - s->height));
	if (ret)
		return ret;

	/*
	 * The driver may clamp the blanking to the mode's range. Believe the
	 * applied value: the frame period and the exposure limit both follow
	 * from it, and a requested value the hardware did not take would leave
	 * the ISP describing a frame the sensor is not sending.
	 */
	vblank = v4l2_ctrl_g_ctrl(s->vblank);
	s->vts = s->height + vblank;
	dev_dbg(&s->client->dev,
		"tx-isp-v4l2: fps %u/%u requested vts %llu, applied vts %u\n",
		num, den, vts, s->vts);

	sensor = &s->sensor;
	tx_v4l2_sensor_sync_limits(s);

	return tx_isp_call_subdev_notify(sd, TX_ISP_EVENT_SYNC_SENSOR_ATTR,
					 &sensor->video);
}

static int tx_v4l2_sensor_set_expo(struct tx_isp_subdev *sd, int value)
{
	struct tx_isp_v4l2_sensor *s = sd_to_v4l2_sensor(sd);
	int it = value & 0xffff;
	int again = (value >> 16) & 0xffff;
	int ret;

	if (!s)
		return -ENODEV;

	if (it) {
		ret = v4l2_ctrl_s_ctrl(s->exposure, it);
		if (ret)
			return ret;
	}

	/*
	 * Code 0 is the lowest gain, not "no change": the vendor modules write
	 * the gain on every EXPO event. Skipping it left the sensor at the
	 * previous gain whenever the AE traded gain for integration time, so
	 * that frame came out up to a stop too bright and the AE oscillated
	 * between anti-flicker steps.
	 */
	if ((u32)again >= s->gain_steps.num)
		again = s->gain_steps.num - 1;
	ret = v4l2_ctrl_s_ctrl(s->gain, s->gain_steps.val[again]);
	if (ret)
		return ret;

	return 0;
}

static int tx_v4l2_sensor_set_vflip(struct tx_isp_subdev *sd, int enable)
{
	struct tx_isp_v4l2_sensor *s = sd_to_v4l2_sensor(sd);
	struct tx_isp_sensor *sensor;
	struct v4l2_subdev_format fmt;
	int ret = 0;
	int err;

	if (!s)
		return -ENODEV;

	/*
	 * The flip controls are optional (some mainline sensors have none).
	 * Without either control nothing is flipped in the sensor: say so
	 * instead of reporting success, so the core keeps the flip in the ISP.
	 */
	if (!s->hflip && !s->vflip)
		return -ENOTSUPP;

	if (s->hflip)
		ret = v4l2_ctrl_s_ctrl(s->hflip, !!(enable & 0x1));
	if (!ret && s->vflip)
		ret = v4l2_ctrl_s_ctrl(s->vflip, !!(enable & 0x2));

	/*
	 * The Bayer order can follow the flip (jxf37). Report it like the
	 * vendor drivers: the next ISP interrupt writes it (openimp #2670).
	 * Also after an error, one of the two flips may be on.
	 */
	sensor = &s->sensor;
	err = tx_v4l2_sensor_read_fmt(s, &fmt);
	if (!err) {
		sensor->video.mbus.code = fmt.format.code;
		WRITE_ONCE(sensor->video.mbus_change, 1);
		err = tx_isp_call_subdev_notify(sd, TX_ISP_EVENT_SYNC_SENSOR_ATTR,
						&sensor->video);
	}

	return ret ? ret : err;
}

static int tx_v4l2_sensor_ioctl(struct tx_isp_subdev *sd, unsigned int cmd,
				void *arg)
{
	struct tx_isp_v4l2_sensor *s = sd_to_v4l2_sensor(sd);

	if (!s)
		return -ENODEV;

	switch (cmd) {
	case TX_ISP_EVENT_SENSOR_EXPO:
		return arg ? tx_v4l2_sensor_set_expo(sd, *(int *)arg) : 0;
	case TX_ISP_EVENT_SENSOR_FPS:
		return arg ? tx_v4l2_sensor_set_fps(sd, *(int *)arg) : 0;
	case TX_ISP_EVENT_SENSOR_VFLIP:
		return arg ? tx_v4l2_sensor_set_vflip(sd, *(int *)arg) : 0;
	case TX_ISP_EVENT_SENSOR_RESIZE:
		return tx_v4l2_sensor_update(s);
	case TX_ISP_EVENT_SENSOR_PREPARE_CHANGE:
		/* Only stops a stream that is actually running; a stop without a
		 * start used to reach the sensor and tripped the 7.x warning. */
		return tx_v4l2_sensor_set_stream(s, 0);
	case TX_ISP_EVENT_SENSOR_FINISH_CHANGE:
		return tx_v4l2_sensor_set_stream(s, 1);
	default:
		return 0;
	}
}

/*
 * Raw sensor register access for the stock sensor register ioctl
 * (TX_ISP_EVENT_SENSOR_G/S_REGISTER, libimp IMP_ISP_Get/SetSensorRegister).
 * The vendor sensor drivers implement g_register/s_register themselves; a
 * mainline sensor has none (no CONFIG_VIDEO_ADV_DEBUG ops either), so the
 * bridge talks to the chip on its I2C client, the same way the vendor
 * drivers do: 16-bit register address, 8-bit value (SmartSens, GalaxyCore
 * gc4653/gc4023, OmniVision), 8-bit address for the gc2053 family.  The
 * adapter lock serialises this with the sensor driver's own transfers.
 *
 * Like the vendor ioctl, a write goes straight to the chip and bypasses the
 * sensor driver: it is not reflected in any driver state (shadowed controls,
 * a regmap cache), and the driver may overwrite it on its next stream start,
 * mode set or control update.  It is a debug/tuning path only; drivers in
 * this bridge use the v4l2-cci regmap, which has no cache (REGCACHE_NONE),
 * so there is no cache to desync and reads always come from the chip.  A
 * sensor driver with a register cache would need its cache invalidated here.
 */
static bool tx_v4l2_sensor_reg8(const struct tx_isp_v4l2_sensor *s)
{
	return !strncmp(s->name, "gc2053", 6) || !strncmp(s->name, "gc2063", 6) ||
	       !strncmp(s->name, "gc2093", 6);
}

static int tx_v4l2_sensor_reg_xfer(struct tx_isp_v4l2_sensor *s, u16 reg,
				   u8 *val, bool write)
{
	u8 buf[3];
	int alen = tx_v4l2_sensor_reg8(s) ? 1 : 2;
	struct i2c_msg msg[2];
	int ret;

	if (!s->client)
		return -ENODEV;
	if (alen == 2) {
		buf[0] = reg >> 8;
		buf[1] = reg & 0xff;
	} else {
		if (reg > 0xff)
			return -EINVAL;
		buf[0] = reg;
	}
	if (write) {
		buf[alen] = *val;
		msg[0].addr = s->client->addr;
		msg[0].flags = 0;
		msg[0].len = alen + 1;
		msg[0].buf = buf;
		ret = i2c_transfer(s->client->adapter, msg, 1);
		return ret == 1 ? 0 : ret < 0 ? ret : -EIO;
	}
	msg[0].addr = s->client->addr;
	msg[0].flags = 0;
	msg[0].len = alen;
	msg[0].buf = buf;
	msg[1].addr = s->client->addr;
	msg[1].flags = I2C_M_RD;
	msg[1].len = 1;
	msg[1].buf = val;
	ret = i2c_transfer(s->client->adapter, msg, 2);
	return ret == 2 ? 0 : ret < 0 ? ret : -EIO;
}

static int tx_v4l2_sensor_g_register(struct tx_isp_subdev *sd,
				     struct tx_isp_dbg_register *reg)
{
	struct tx_isp_v4l2_sensor *s = sd_to_v4l2_sensor(sd);
	u8 val = 0;
	int ret;

	if (!s || !reg)
		return -EINVAL;
	if (!capable(CAP_SYS_ADMIN))
		return -EPERM;
	ret = tx_v4l2_sensor_reg_xfer(s, reg->reg & 0xffff, &val, false);
	if (ret)
		return ret;
	reg->val = val;
	reg->size = tx_v4l2_sensor_reg8(s) ? 1 : 2;
	return 0;
}

static int tx_v4l2_sensor_s_register(struct tx_isp_subdev *sd,
				     const struct tx_isp_dbg_register *reg)
{
	struct tx_isp_v4l2_sensor *s = sd_to_v4l2_sensor(sd);
	u8 val;

	if (!s || !reg)
		return -EINVAL;
	if (!capable(CAP_SYS_ADMIN))
		return -EPERM;
	val = reg->val & 0xff;
	return tx_v4l2_sensor_reg_xfer(s, reg->reg & 0xffff, &val, true);
}

static struct tx_isp_subdev_core_ops tx_v4l2_sensor_core_ops = {
	.g_chip_ident = tx_v4l2_sensor_g_chip_ident,
	.init = tx_v4l2_sensor_init,
	.reset = tx_v4l2_sensor_reset,
	.g_register = tx_v4l2_sensor_g_register,
	.s_register = tx_v4l2_sensor_s_register,
};

static struct tx_isp_subdev_video_ops tx_v4l2_sensor_video_ops = {
	.s_stream = tx_v4l2_sensor_s_stream,
};

static struct tx_isp_subdev_sensor_ops tx_v4l2_sensor_sensor_ops = {
	.ioctl = tx_v4l2_sensor_ioctl,
};

static struct tx_isp_subdev_ops tx_v4l2_sensor_ops = {
	.core = &tx_v4l2_sensor_core_ops,
	.video = &tx_v4l2_sensor_video_ops,
	.sensor = &tx_v4l2_sensor_sensor_ops,
};

struct tx_v4l2_lookup {
	const char *name;
	struct i2c_client *client;
	struct v4l2_subdev *vsd;
};

static int tx_v4l2_lookup_client(struct device *dev, void *data)
{
	struct tx_v4l2_lookup *lookup = data;
	struct i2c_client *client;
	struct v4l2_subdev *vsd;

	client = i2c_verify_client(dev);
	if (!client)
		return 0;

	if (!client->dev.driver || !client->dev.of_node)
		return 0;

	if (strcmp(client->name, lookup->name))
		return 0;

	if (!client->dev.driver->of_match_table ||
	    !of_match_node(client->dev.driver->of_match_table,
			   client->dev.of_node))
		return 0;

	vsd = i2c_get_clientdata(client);
	if (!vsd || !vsd->ctrl_handler)
		return 0;

	lookup->client = client;
	lookup->vsd = vsd;

	return 1;
}

static int tx_v4l2_parse_lanes(struct tx_isp_v4l2_sensor *s)
{
	struct v4l2_fwnode_endpoint ep = {
		.bus_type = V4L2_MBUS_CSI2_DPHY,
	};
	struct fwnode_handle *endpoint;
	int ret = 0;

	s->lanes = 2;

	endpoint = fwnode_graph_get_next_endpoint(s->client->dev.fwnode, NULL);
	if (!endpoint)
		return 0;

	if (!v4l2_fwnode_endpoint_parse(endpoint, &ep) &&
	    ep.bus.mipi_csi2.num_data_lanes)
		s->lanes = ep.bus.mipi_csi2.num_data_lanes;
	else
		ret = -EINVAL;

	fwnode_handle_put(endpoint);

	return ret;
}

static void tx_v4l2_sensor_free(struct tx_isp_v4l2_sensor *s)
{
	if (!s)
		return;

	if (s->owner)
		module_put(s->owner);

	kfree(s);
}

struct tx_isp_subdev *tx_isp_v4l2_sensor_get(struct i2c_adapter *adapter,
					     const char *name)
{
	struct tx_v4l2_lookup lookup = { .name = name };
	struct tx_isp_v4l2_sensor *s;
	struct tx_isp_sensor *sensor;
	struct tx_isp_sensor_attribute *attr;
	int ret;

	if (!adapter || !name || !name[0])
		return NULL;

	if (tx_isp_v4l2_sensor_sd) {
		s = sd_to_v4l2_sensor(tx_isp_v4l2_sensor_sd);
		if (s && !strcmp(s->name, name))
			return tx_isp_v4l2_sensor_sd;
	}

	device_for_each_child(&adapter->dev, &lookup, tx_v4l2_lookup_client);
	if (!lookup.vsd) {
		dev_err(&adapter->dev,
			"tx-isp-v4l2: no mainline V4L2 sensor named %s\n",
			name);
		return NULL;
	}

	s = kzalloc(sizeof(*s), GFP_KERNEL);
	if (!s)
		return NULL;

	s->client = lookup.client;
	s->vsd = lookup.vsd;
	if (s->vsd->dev && s->vsd->dev->driver)
		s->owner = s->vsd->dev->driver->owner;
	if (s->owner && !try_module_get(s->owner)) {
		kfree(s);
		return NULL;
	}

	strscpy(s->name, name, sizeof(s->name));

	s->exposure = v4l2_ctrl_find(s->vsd->ctrl_handler, V4L2_CID_EXPOSURE);
	s->gain = v4l2_ctrl_find(s->vsd->ctrl_handler,
				 V4L2_CID_ANALOGUE_GAIN);
	s->hblank = v4l2_ctrl_find(s->vsd->ctrl_handler, V4L2_CID_HBLANK);
	s->vblank = v4l2_ctrl_find(s->vsd->ctrl_handler, V4L2_CID_VBLANK);
	s->hflip = v4l2_ctrl_find(s->vsd->ctrl_handler, V4L2_CID_HFLIP);
	s->vflip = v4l2_ctrl_find(s->vsd->ctrl_handler, V4L2_CID_VFLIP);
	s->link_freq = v4l2_ctrl_find(s->vsd->ctrl_handler,
				      V4L2_CID_LINK_FREQ);
	s->pixel_rate = v4l2_ctrl_find(s->vsd->ctrl_handler,
				       V4L2_CID_PIXEL_RATE);

	if (!s->exposure || !s->gain || !s->hblank || !s->vblank ||
	    !s->link_freq || !s->pixel_rate) {
		dev_err(&s->client->dev, "missing controls: exp=%p gain=%p hb=%p vb=%p hf=%p vf=%p lf=%p pr=%p\n",
			s->exposure, s->gain, s->hblank, s->vblank,
			s->hflip, s->vflip, s->link_freq, s->pixel_rate);
		tx_v4l2_sensor_free(s);
		return NULL;
	}

	if (tx_v4l2_parse_lanes(s)) {
		dev_err(&s->client->dev, "failed to parse MIPI lanes\n");
		tx_v4l2_sensor_free(s);
		return NULL;
	}

	tx_v4l2_gain_init(s);

	sensor = &s->sensor;
	attr = &sensor->attr;

	attr->name = s->name;
	attr->chip_id = TX_V4L2_CHIP_ID;
	attr->cbus_type = TX_SENSOR_CONTROL_INTERFACE_I2C;
	attr->cbus_mask = V4L2_SBUS_MASK_SAMPLE_8BITS |
			  V4L2_SBUS_MASK_ADDR_16BITS;
	attr->cbus_device = s->client->addr;
	attr->dbus_type = TX_SENSOR_DATA_INTERFACE_MIPI;
	attr->mipi.mode = SENSOR_MIPI_OTHER_MODE;
	attr->mipi.settle_time_apative_en = 1;
	attr->mipi.mipi_sc.sensor_csi_fmt = TX_SENSOR_RAW10;
	attr->mipi.mipi_sc.data_type_value = RAW10;
	attr->mipi.mipi_sc.sensor_frame_mode = TX_SENSOR_DEFAULT_FRAME_MODE;
	attr->mipi.mipi_sc.sensor_mode = TX_SENSOR_DEFAULT_MODE;
	attr->data_type = TX_SENSOR_DATA_TYPE_LINEAR;
	attr->max_again = s->gain_steps.max_log2;
	attr->max_dgain = 0;
	attr->min_integration_time = TX_V4L2_MIN_EXPOSURE;
	attr->min_integration_time_native = TX_V4L2_MIN_EXPOSURE;
	attr->integration_time_apply_delay = 2;
	attr->again_apply_delay = 2;
	attr->sensor_ctrl.alloc_again = tx_v4l2_alloc_again;
	attr->sensor_ctrl.alloc_dgain = tx_v4l2_alloc_dgain;

	sensor->video.attr = attr;
	sensor->video.vi_max_width = s->width;
	sensor->video.vi_max_height = s->height;

	s->pdev.name = s->name;
	s->pdev.id = -1;

	ret = tx_isp_subdev_init(&s->pdev, &sensor->sd, &tx_v4l2_sensor_ops);
	if (ret) {
		dev_err(&s->client->dev, "tx_isp_subdev_init failed: %d\n",
			ret);
		tx_v4l2_sensor_free(s);
		return NULL;
	}
	tx_isp_set_subdevdata(&sensor->sd, NULL);
	tx_isp_set_subdev_hostdata(&sensor->sd, sensor);

	ret = tx_v4l2_sensor_update(s);
	if (ret) {
		dev_err(&s->client->dev, "initial sensor update failed: %d\n",
			ret);
		tx_isp_subdev_deinit(&sensor->sd);
		tx_v4l2_sensor_free(s);
		return NULL;
	}

	tx_isp_v4l2_sensor_sd = &sensor->sd;

	pr_info("attached mainline V4L2 sensor %s at i2c-%d/0x%02x (%ux%u, %u lanes, link %llu Hz)\n",
		name, adapter->nr, s->client->addr, s->width, s->height,
		s->lanes, s->link_freq_hz);

	return &sensor->sd;
}

void tx_isp_v4l2_sensor_put(struct tx_isp_subdev *sd)
{
	struct tx_isp_v4l2_sensor *s;

	if (!sd || sd != tx_isp_v4l2_sensor_sd)
		return;

	s = sd_to_v4l2_sensor(sd);
	tx_isp_v4l2_sensor_sd = NULL;

	if (!s)
		return;

	tx_isp_subdev_deinit(sd);
	tx_v4l2_sensor_free(s);
}

struct i2c_client *tx_isp_v4l2_sensor_client(struct tx_isp_subdev *sd)
{
	if (!sd || sd != tx_isp_v4l2_sensor_sd)
		return NULL;

	return sd_to_v4l2_sensor(sd)->client;
}
