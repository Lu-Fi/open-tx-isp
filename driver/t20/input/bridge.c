// SPDX-License-Identifier: GPL-2.0
/*
 * Linux 7.x: a V4L2 camera sensor driver, bound to its device tree node,
 * as the T20 ISP's sensor in place of a vendor sensor module.
 *
 * The SoC independent half is the SDK's 7.x/sensor-src/v4l2-shim-core.h: it
 * finds the sensor's i2c client, pins its driver and learns the geometry,
 * timing and gain steps from the standard controls and the endpoint (gain as
 * linear Q10, 1024 = 1x).  This file is the tx-isp side, after the SDK's
 * 7.x/sensor-src/t20/v4l2.c, but built into the ISP module: the ISP binds
 * the sensor itself when the streamer registers it (VIDIOC_REGISTER_SENSOR
 * with the sensor's i2c bus and address), so no sensor module of its own is
 * needed.  The sensor driver must have exposure, analogue gain, h/vblank and
 * pixel rate controls.  The analogue gain is linear in Q10 (1024 = 1x), or an
 * index into the vendor's gain table for the sensors that
 * common/tx_isp_v4l2_gain.h knows.
 *
 * The ISP calls the sensor from its interrupt thread (process context), so
 * the control setters may sleep on the I2C bus, as the vendor drivers do.
 */

#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <media/v4l2-device.h>
#include <tx-isp-common.h>
#include <sensor-common.h>
#include <apical-isp/apical_math.h>

#include "tx_isp_t20_bridge.h"

#ifndef LOG2_GAIN_SHIFT
#define LOG2_GAIN_SHIFT	16
#endif

/* the ISP's own fixed point math: the log2 gain it asks for and the one handed back agree */
static u32 shim_log2_q16(u32 q10)
{
	return log2_fixed_to_fixed(q10, 10, LOG2_GAIN_SHIFT);
}

static u32 shim_exp2_q10(u32 log2_q16)
{
	return math_exp2(log2_q16, LOG2_GAIN_SHIFT, 10);
}

#include <v4l2-shim-core.h>
#include "../common/tx_isp_v4l2_gain.h"

/* frames between a gain/exposure write and its effect, as the vendor DVP drivers */
#define TX_ISP_T20_V4L2_APPLY_DELAY	2

/*
 * Sensors whose vendor driver uses other apply delays than the default (2, 2, 0).
 * jxh42 (T10): Ingenic SDK sensor/t10/jxh42.c sensor_attr: integration 2, again 1, dgain 1.
 */
static const struct {
	const char *name;
	u8 it, again, dgain;
} tx_isp_t20_v4l2_delays[] = {
	{ "jxh42", 2, 1, 1 },
};

static void tx_isp_t20_v4l2_fill_delays(struct tx_isp_sensor_attribute *attr)
{
	unsigned int i;

	attr->integration_time_apply_delay = TX_ISP_T20_V4L2_APPLY_DELAY;
	attr->again_apply_delay = TX_ISP_T20_V4L2_APPLY_DELAY;
	attr->dgain_apply_delay = 0;
	for (i = 0; i < ARRAY_SIZE(tx_isp_t20_v4l2_delays); i++) {
		if (strcmp(attr->name, tx_isp_t20_v4l2_delays[i].name))
			continue;
		attr->integration_time_apply_delay = tx_isp_t20_v4l2_delays[i].it;
		attr->again_apply_delay = tx_isp_t20_v4l2_delays[i].again;
		attr->dgain_apply_delay = tx_isp_t20_v4l2_delays[i].dgain;
	}
}

struct tx_isp_t20_v4l2 {
	struct tx_isp_sensor sensor;	/* the ISP's view; its sd is ours */
	struct shim_core core;
	/*
	 * ISP (consumer) -> sensor client (supplier): a sysfs unbind of the
	 * V4L2 sensor driver unbinds the ISP first, so the bridge never uses
	 * the controls that driver frees (openimp #1599).  A managed link: it
	 * goes when the ISP driver unbinds (AUTOREMOVE_CONSUMER), never by
	 * device_link_del() while the ISP is registered (that only WARNs);
	 * its release runs on device_link_wq, flushed by the module exit
	 * (openimp #1622).
	 */
	struct device_link *link;
};

/* the ISP asks one sensor at a time (alloc_again carries no sensor) */
static struct tx_isp_t20_v4l2 *tx_isp_t20_v4l2_active;
/* serialises sensor_get/put: two REGISTER_SENSOR ioctls must not both bind (openimp #1597) */
static DEFINE_MUTEX(tx_isp_t20_v4l2_lock);

static const struct v4l2_subdev_ops tx_isp_t20_v4l2_ops;

static struct tx_isp_t20_v4l2 *to_bridge(struct v4l2_subdev *sd)
{
	return container_of(sd, struct tx_isp_t20_v4l2, sensor.sd);
}

bool tx_isp_t20_v4l2_sensor_is_bridge(struct v4l2_subdev *sd)
{
	return sd && sd->ops == &tx_isp_t20_v4l2_ops;
}

/* the gain step not above the ISP's log2 request: its index is the "sensor gain" token */
static unsigned int tx_isp_t20_v4l2_alloc_again(unsigned int isp_gain, unsigned char shift,
						 unsigned int *sensor_again)
{
	struct tx_isp_t20_v4l2 *b = READ_ONCE(tx_isp_t20_v4l2_active);
	struct shim_core *c;
	unsigned int t;

	/* no bridge bound (before get, after put): gain token 0, log2 gain 0 (openimp #1597) */
	if (!b) {
		*sensor_again = 0;
		return 0;
	}
	c = &b->core;
	t = shim_core_gain_token(c, isp_gain);
	*sensor_again = t;

	return c->gain_log2[t];
}

static unsigned int tx_isp_t20_v4l2_alloc_dgain(unsigned int isp_gain, unsigned char shift,
						 unsigned int *sensor_dgain)
{
	*sensor_dgain = 0;

	return 0;
}

static void tx_isp_t20_v4l2_refresh_attr(struct tx_isp_t20_v4l2 *b)
{
	struct tx_isp_sensor_attribute *attr = &b->sensor.attr;
	struct shim_core *c = &b->core;

	shim_core_refresh(c);
	attr->total_width = c->hts;
	attr->total_height = c->vts;
	attr->min_integration_time = 1;
	attr->min_integration_time_native = c->min_it;
	attr->max_integration_time_native = c->max_it;
	attr->integration_time_limit = c->max_it;
	attr->max_integration_time = c->max_it;
	attr->one_line_expr_in_us = c->one_line_us;
	b->sensor.video.fps = c->fps;
}

/* hand the new timing to the ISP, as a vendor driver does after a frame rate change */
static void tx_isp_t20_v4l2_sync(struct tx_isp_t20_v4l2 *b)
{
	struct v4l2_subdev *sd = &b->sensor.sd;
	struct tx_isp_notify_argument arg;

	tx_isp_t20_v4l2_refresh_attr(b);
	arg.value = (int)&b->sensor.video;
	sd->v4l2_dev->notify(sd, TX_ISP_NOTIFY_SYNC_VIDEO_IN, &arg);
}

static void tx_isp_t20_v4l2_fill_video(struct tx_isp_t20_v4l2 *b)
{
	struct tx_isp_video_in *video = &b->sensor.video;
	struct shim_core *c = &b->core;

	video->mbus.width = c->width;
	video->mbus.height = c->height;
	video->mbus.code = c->code;
	video->mbus.field = V4L2_FIELD_NONE;
	video->mbus.colorspace = V4L2_COLORSPACE_SRGB;
	video->vi_max_width = c->width;
	video->vi_max_height = c->height;
}

static int tx_isp_t20_v4l2_init(struct v4l2_subdev *sd, u32 enable)
{
	struct tx_isp_t20_v4l2 *b = to_bridge(sd);
	int ret;

	if (!enable)
		return ISP_SUCCESS;

	ret = shim_core_read_format(&b->core);
	if (ret)
		return ret;

	tx_isp_t20_v4l2_fill_video(b);
	tx_isp_t20_v4l2_sync(b);

	return ISP_SUCCESS;
}

static int tx_isp_t20_v4l2_reset(struct v4l2_subdev *sd, u32 val)
{
	return ISP_SUCCESS;
}

/* the V4L2 driver powers the sensor itself (runtime PM around s_stream) */
static int tx_isp_t20_v4l2_s_power(struct v4l2_subdev *sd, int on)
{
	return ISP_SUCCESS;
}

static int tx_isp_t20_v4l2_s_stream(struct v4l2_subdev *sd, int enable)
{
	return shim_core_s_stream(&to_bridge(sd)->core, enable);
}

static long tx_isp_t20_v4l2_private_ioctl(struct tx_isp_t20_v4l2 *b,
					  struct isp_private_ioctl *ctrl)
{
	struct shim_core *c = &b->core;
	int ret = 0;

	switch (ctrl->cmd) {
	case TX_ISP_PRIVATE_IOCTL_SENSOR_INT_TIME:
		ret = v4l2_ctrl_s_ctrl(c->exposure, ctrl->value);
		break;
	case TX_ISP_PRIVATE_IOCTL_SENSOR_AGAIN:
		/* the token from alloc_again: a linear Q10 step of the gain control */
		ret = shim_core_set_gain(c, ctrl->value);
		break;
	case TX_ISP_PRIVATE_IOCTL_SENSOR_FPS:
		ret = shim_core_set_fps(c, ctrl->value);
		if (!ret)
			tx_isp_t20_v4l2_sync(b);
		break;
	case TX_ISP_PRIVATE_IOCTL_SENSOR_RESIZE:
		tx_isp_t20_v4l2_sync(b);
		break;
	case TX_ISP_PRIVATE_IOCTL_SUBDEV_PREPARE_CHANGE:
		ret = shim_core_s_stream(c, 0);
		break;
	case TX_ISP_PRIVATE_IOCTL_SUBDEV_FINISH_CHANGE:
		ret = shim_core_s_stream(c, 1);
		break;
	default:
		/* DGAIN, BLACK_LEVEL, WDR: no V4L2 control to map them to */
		break;
	}

	if (ret)
		pr_warn_ratelimited("tx-isp: %s: sensor ioctl %d failed: %d\n",
				    b->sensor.sd.name, ctrl->cmd, ret);

	/* the vendor drivers report success whatever the sensor said */
	return 0;
}

static long tx_isp_t20_v4l2_ioctl(struct v4l2_subdev *sd, unsigned int cmd, void *arg)
{
	switch (cmd) {
	case VIDIOC_ISP_PRIVATE_IOCTL:
		return tx_isp_t20_v4l2_private_ioctl(to_bridge(sd), arg);
	case TX_ISP_SENSOR_IOCTL_CHIP_IDENT:
		/* the V4L2 driver checked the chip when it bound */
		return ISP_SUCCESS;
	default:
		return -ENOIOCTLCMD;
	}
}

static const struct v4l2_subdev_core_ops tx_isp_t20_v4l2_core_ops = {
	.reset = tx_isp_t20_v4l2_reset,
	.init = tx_isp_t20_v4l2_init,
	.s_power = tx_isp_t20_v4l2_s_power,
	.ioctl = tx_isp_t20_v4l2_ioctl,
};

static const struct v4l2_subdev_video_ops tx_isp_t20_v4l2_video_ops = {
	.s_stream = tx_isp_t20_v4l2_s_stream,
};

static const struct v4l2_subdev_ops tx_isp_t20_v4l2_ops = {
	.core = &tx_isp_t20_v4l2_core_ops,
	.video = &tx_isp_t20_v4l2_video_ops,
};

/*
 * A gain control that starts at 0 takes an index into the vendor's gain table
 * (jxf23 of the 7.3 kernel), which the shim reads as Q10 gains.  Replace its
 * steps by the table.  An unknown sensor stays at its lowest gain.
 */
static int tx_isp_t20_v4l2_index_gains(struct shim_core *c)
{
	struct tx_v4l2_gain_steps *g;
	u32 i;

	if (c->gain->minimum)
		return 0;

	g = kzalloc(sizeof(*g), GFP_KERNEL);
	if (!g)
		return -ENOMEM;
	if (tx_v4l2_gain_steps_init(g, c->client->name, 0, c->gain->maximum, NULL, NULL))
		pr_warn("tx-isp: %s: gain table not known, the gain stays at 1x\n", c->client->name);
	for (i = 0; i < g->num; i++) {
		c->gain_raw[i] = g->val[i];
		c->gain_log2[i] = g->log2_q16[i];
		c->gain_q10[i] = shim_exp2_q10(g->log2_q16[i]);
	}
	c->n_gains = g->num;
	kfree(g);

	return 0;
}

static void tx_isp_t20_v4l2_fill_dvp(struct tx_isp_t20_v4l2 *b)
{
	struct tx_isp_dvp_bus *dvp = &b->sensor.attr.dvp;
	struct v4l2_mbus_config_parallel *p = &b->core.ep.bus.parallel;
	bool high = p->data_shift >= 2;

	dvp->mode = SENSOR_DVP_HREF_MODE;
	if (p->bus_width <= 8)
		dvp->gpio = high ? DVP_PA_HIGH_8BIT : DVP_PA_LOW_8BIT;
	else if (p->bus_width == 10)
		dvp->gpio = high ? DVP_PA_HIGH_10BIT : DVP_PA_LOW_10BIT;
	else
		dvp->gpio = DVP_PA_12BIT;

	dvp->polar.hsync_polar = (p->flags & V4L2_MBUS_HSYNC_ACTIVE_LOW) ?
				 DVP_POLARITY_LOW : DVP_POLARITY_DEFAULT;
	dvp->polar.vsync_polar = (p->flags & V4L2_MBUS_VSYNC_ACTIVE_LOW) ?
				 DVP_POLARITY_LOW : DVP_POLARITY_DEFAULT;
	dvp->blanking.hblanking = 0;
	dvp->blanking.vblanking = 0;
}

static int tx_isp_t20_v4l2_fill_attr(struct tx_isp_t20_v4l2 *b)
{
	struct tx_isp_sensor_attribute *attr = &b->sensor.attr;
	struct shim_core *c = &b->core;

	attr->name = c->client->name;
	attr->cbus_type = TX_SENSOR_CONTROL_INTERFACE_I2C;
	attr->cbus_mask = V4L2_SBUS_MASK_SAMPLE_8BITS | V4L2_SBUS_MASK_ADDR_8BITS;
	attr->cbus_device = c->client->addr;
	attr->max_again = c->gain_log2[c->n_gains - 1];
	attr->max_dgain = 0;
	tx_isp_t20_v4l2_fill_delays(attr);
	attr->sensor_ctrl.alloc_again = tx_isp_t20_v4l2_alloc_again;
	attr->sensor_ctrl.alloc_dgain = tx_isp_t20_v4l2_alloc_dgain;

	switch (c->ep.bus_type) {
	case V4L2_MBUS_PARALLEL:
	case V4L2_MBUS_BT656:
		attr->dbus_type = TX_SENSOR_DATA_INTERFACE_DVP;
		tx_isp_t20_v4l2_fill_dvp(b);
		return 0;
	case V4L2_MBUS_CSI2_DPHY:
		attr->dbus_type = TX_SENSOR_DATA_INTERFACE_MIPI;
		attr->mipi.lans = c->ep.bus.mipi_csi2.num_data_lanes;
		attr->mipi.clk = c->ep.nr_of_link_frequencies ?
				 div_u64(c->ep.link_frequencies[0] * 2, HZ_PER_MHZ) : 0;
		return 0;
	default:
		pr_err("tx-isp: %s: unsupported sensor bus type %d\n",
		       dev_name(&c->client->dev), c->ep.bus_type);
		return -EINVAL;
	}
}

/*
 * The registration's i2c bus and address name a device tree client with a
 * sensor endpoint: bind it (loading its V4L2 driver if nothing has) and
 * return a subdev the ISP drives the vendor way.  NULL: no such client, the
 * ISP creates a vendor sensor client as on 3.10.
 */
struct v4l2_subdev *tx_isp_t20_v4l2_sensor_get(const struct v4l2_tx_isp_sensor_register_info *info,
					       struct device *isp)
{
	struct shim_match m = { info->i2c.i2c_adapter_id, info->i2c.addr, NULL };
	struct tx_isp_t20_v4l2 *b;
	struct v4l2_subdev *sd;
	bool dt_sensor;
	int ret;

	mutex_lock(&tx_isp_t20_v4l2_lock);
	if (tx_isp_t20_v4l2_active) {
		sd = ERR_PTR(-EBUSY);
		goto out;
	}

	bus_for_each_dev(&i2c_bus_type, NULL, &m, shim_client_match);
	sd = NULL;
	if (!m.found)
		goto out;
	dt_sensor = m.found->of_node && shim_has_endpoint(m.found);
	put_device(m.found);
	if (!dt_sensor)
		goto out;

	b = kzalloc(sizeof(*b), GFP_KERNEL);
	if (!b) {
		sd = ERR_PTR(-ENOMEM);
		goto out;
	}

	ret = shim_core_bind(&b->core, info->i2c.i2c_adapter_id, info->i2c.addr, NULL);
	if (ret)
		goto err_free;

	ret = tx_isp_t20_v4l2_index_gains(&b->core);
	if (ret)
		goto err_unbind;

	ret = tx_isp_t20_v4l2_fill_attr(b);
	if (ret)
		goto err_unbind;

	tx_isp_t20_v4l2_fill_video(b);
	b->sensor.video.attr = &b->sensor.attr;
	if (isp) {
		b->link = device_link_add(isp, &b->core.client->dev,
					 DL_FLAG_AUTOREMOVE_CONSUMER);
		if (!b->link)
			dev_warn(&b->core.client->dev, "no device link to the ISP\n");
	}
	WRITE_ONCE(tx_isp_t20_v4l2_active, b);
	tx_isp_t20_v4l2_refresh_attr(b);

	sd = &b->sensor.sd;
	v4l2_subdev_init(sd, &tx_isp_t20_v4l2_ops);
	/*
	 * No owner: the subdev is part of the ISP module, which must stay
	 * unloadable while it is registered; the V4L2 driver is pinned above.
	 */
	sd->owner = NULL;
	sd->entity.function = MEDIA_ENT_F_CAM_SENSOR;
	strscpy(sd->name, b->core.client->name, sizeof(sd->name));
	v4l2_set_subdevdata(sd, b->core.client);
	/* the ISP reads its struct tx_isp_sensor back as the hostdata */
	v4l2_set_subdev_hostdata(sd, &b->sensor);

	pr_info("tx-isp: %s: V4L2 sensor %s %ux%u, %u gain steps up to %u.%03ux, exposure %lld..%lld, %u fps\n",
		dev_name(&b->core.client->dev), sd->name, b->core.width, b->core.height,
		b->core.n_gains, b->core.gain_q10[b->core.n_gains - 1] / 1024,
		(b->core.gain_q10[b->core.n_gains - 1] % 1024) * 1000 / 1024,
		b->core.exposure->minimum, b->core.exposure->maximum,
		b->core.fps >> 16);
	goto out;

err_unbind:
	shim_core_unbind(&b->core);
err_free:
	kfree(b);
	sd = ERR_PTR(ret);
out:
	mutex_unlock(&tx_isp_t20_v4l2_lock);
	return sd;
}

/*
 * Publish the device tree sensor (name, i2c address) in the sensor registry
 * (/proc/jz/sensor) when the ISP loads, as a vendor sensor module does when
 * it loads: the streamer reads both there before it registers the sensor.
 * The i2c_driver only carries the name; it is never registered.
 */
static struct i2c_driver tx_isp_t20_v4l2_name_drv;
static char tx_isp_t20_v4l2_name[I2C_NAME_SIZE];
static bool tx_isp_t20_v4l2_published;

void tx_isp_t20_v4l2_sensor_publish(void)
{
	struct shim_match m = { -1, 0, NULL };
	struct i2c_client *c;
	unsigned short addr;

	bus_for_each_dev(&i2c_bus_type, NULL, &m, shim_client_match);
	if (!m.found)
		return;		/* no device tree sensor: a sensor module publishes itself */
	c = i2c_verify_client(m.found);
	strscpy(tx_isp_t20_v4l2_name, c->name, sizeof(tx_isp_t20_v4l2_name));
	addr = c->addr;
	put_device(m.found);

	tx_isp_t20_v4l2_name_drv.driver.name = tx_isp_t20_v4l2_name;
	tx_isp_t20_v4l2_published =
		!tx_isp_sinfo_driver_add(&tx_isp_t20_v4l2_name_drv, addr, THIS_MODULE);
}

void tx_isp_t20_v4l2_sensor_unpublish(void)
{
	if (tx_isp_t20_v4l2_published)
		tx_isp_sinfo_driver_del(&tx_isp_t20_v4l2_name_drv);
	tx_isp_t20_v4l2_published = false;
}

/*
 * The V4L2 driver module the bridge pinned at bind time: client->dev.driver
 * is NULL after a sysfs unbind, so the ISP must not read the owner there
 * when it drops its own reference (openimp #1599).
 */
struct module *tx_isp_t20_v4l2_sensor_owner(struct v4l2_subdev *sd)
{
	return tx_isp_t20_v4l2_sensor_is_bridge(sd) ? to_bridge(sd)->core.owner : NULL;
}

/* undo tx_isp_t20_v4l2_sensor_get(); the ISP has unregistered the subdev */
void tx_isp_t20_v4l2_sensor_put(struct v4l2_subdev *sd)
{
	struct tx_isp_t20_v4l2 *b;

	if (!tx_isp_t20_v4l2_sensor_is_bridge(sd))
		return;
	b = to_bridge(sd);
	mutex_lock(&tx_isp_t20_v4l2_lock);
	if (tx_isp_t20_v4l2_active == b)
		WRITE_ONCE(tx_isp_t20_v4l2_active, NULL);
	shim_core_unbind(&b->core);
	/* b->link stays until the ISP unbinds; a later get reuses it (openimp #1622) */
	mutex_unlock(&tx_isp_t20_v4l2_lock);
	kfree(b);
}
