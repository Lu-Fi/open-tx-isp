/* Host test of the flip of a 7.x sensor bridge (openimp #2670), see check_flip_bayer_2670.sh.  bridge.inc holds the
 * functions of the bridge source; -DT41 or -DT31.  The mock sensor changes its Bayer order with its flips. */
#include <errno.h>
#include <linux/media-bus-format.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#ifndef ENOTSUPP
#define ENOTSUPP 524
#endif
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define WRITE_ONCE(x, v) ((x) = (v))
#define dev_err(d, ...) ((void)(d))
#define V4L2_SUBDEV_FORMAT_ACTIVE 1

struct v4l2_ctrl { int val, err; };
struct v4l2_subdev { int dummy; };
struct v4l2_subdev_state { int locked; };
struct v4l2_subdev_format { u32 which, pad; struct { u32 width, height, code; } format; u32 stream; };
struct i2c_client { int dev; };
struct video { struct { u32 width, height, code; } mbus; u32 mbus_change, fps, shvflip; };
struct tx_isp_sensor { struct video video; };

static struct v4l2_ctrl hf, vf;
static struct v4l2_subdev_state st;
static struct video seen;	/* what the core got with the last notify */
static int notified;
static const u32 (*codes)[2];

static int v4l2_ctrl_s_ctrl(struct v4l2_ctrl *c, int v)
{
	if (c->err)
		return c->err;
	c->val = v;
	return 0;
}
static struct v4l2_subdev_state *v4l2_subdev_lock_and_get_active_state(struct v4l2_subdev *sd) { (void)sd; st.locked++; return &st; }
static void v4l2_subdev_unlock_state(struct v4l2_subdev_state *s) { s->locked--; }
static int mock_get_fmt(struct v4l2_subdev_state *s, struct v4l2_subdev_format *f)
{
	if (s->locked != 1 || f->which != V4L2_SUBDEV_FORMAT_ACTIVE || f->pad)
		return -EINVAL;
	f->format.width = 1920;
	f->format.height = 1080;
	f->format.code = codes[vf.val][hf.val];
	return 0;
}
#define v4l2_subdev_call(sd, o, op, s, f) mock_get_fmt(s, f)

#ifdef T41
#include "tx_isp_t41_v4l2_mbus.h"
struct t41_video_in { struct { u32 width, height, code; } mbus; u32 mbus_change, fps, shvflip; };
struct t41_v4l2_sensor {
	struct { struct t41_video_in video; struct { struct { struct { struct { u32 sensor_csi_fmt; } mipi_sc; } mipi; } bus; } attr; } sensor;
	struct v4l2_subdev *vsd; struct i2c_client *client; struct v4l2_ctrl *hflip, *vflip;
} sen;
static int t41_v4l2_sensor_notify(struct t41_v4l2_sensor *s) { memcpy(&seen, &s->sensor.video, sizeof(seen)); notified++; return 0; }
#else
struct tx_isp_subdev { int dummy; } sub;
struct tx_isp_v4l2_sensor { struct tx_isp_sensor sensor; struct v4l2_subdev *vsd; struct i2c_client *client; struct v4l2_ctrl *hflip, *vflip; } sen;
#define TX_ISP_EVENT_SYNC_SENSOR_ATTR 0x1000001
static struct tx_isp_v4l2_sensor *sd_to_v4l2_sensor(struct tx_isp_subdev *sd) { (void)sd; return &sen; }
static int tx_isp_call_subdev_notify(struct tx_isp_subdev *sd, u32 ev, struct video *v)
{
	(void)sd;
	if (ev == TX_ISP_EVENT_SYNC_SENSOR_ATTR) { seen = *v; notified++; }
	return 0;
}
#endif
#include "bridge.inc"

#ifdef T41
#define FLIP(m) t41_v4l2_sensor_set_vflip(&sen, m)
static u32 core_code(u32 mbus) { const struct t41_v4l2_mbus *m = t41_v4l2_mbus_find(mbus); return m ? m->vi_fmt : 0; }
#define NONE 0
#else
#define FLIP(m) tx_v4l2_sensor_set_vflip(&sub, m)
static u32 core_code(u32 mbus) { return mbus; }
#define NONE (-ENOTSUPP)
#endif

int main(void)
{
	/* [vflip][hflip]: jxf37 (order moves with V only), imx219 / os02g10 (both), sc5336 (fixed) */
	static const u32 sensors[3][2][2] = {
		{ { MEDIA_BUS_FMT_SBGGR10_1X10, MEDIA_BUS_FMT_SBGGR10_1X10 }, { MEDIA_BUS_FMT_SGRBG10_1X10, MEDIA_BUS_FMT_SGRBG10_1X10 } },
		{ { MEDIA_BUS_FMT_SRGGB10_1X10, MEDIA_BUS_FMT_SGRBG10_1X10 }, { MEDIA_BUS_FMT_SGBRG10_1X10, MEDIA_BUS_FMT_SBGGR10_1X10 } },
		{ { MEDIA_BUS_FMT_SBGGR10_1X10, MEDIA_BUS_FMT_SBGGR10_1X10 }, { MEDIA_BUS_FMT_SBGGR10_1X10, MEDIA_BUS_FMT_SBGGR10_1X10 } },
	};
	static const int modes[] = { 1, 2, 3, 0, 2, 0, 3, 1, 0 };
	unsigned int i, k;
	int bad = 0;

	sen.vsd = (struct v4l2_subdev *)&st;
	sen.hflip = &hf;
	sen.vflip = &vf;
	sen.sensor.video.fps = 15 << 16 | 2;
	for (k = 0; k < 3; k++) {
		codes = sensors[k];
		for (i = 0; i < ARRAY_SIZE(modes); i++) {
			int m = modes[i], r;

			memset(&seen, 0, sizeof(seen));
			notified = 0;
			sen.sensor.video.mbus_change = 0;
			r = FLIP(m);
			if (r || notified != 1 || seen.mbus_change != 1 || seen.mbus.code != core_code(codes[m >> 1][m & 1]) || st.locked) {
				printf("FAIL: sensor %u flip %d: ret %d, %d notify, change %u, code 0x%x, want 0x%x\n", k, m, r, notified,
				       seen.mbus_change, seen.mbus.code, core_code(codes[m >> 1][m & 1]));
				bad = 1;
			}
		}
	}
	if (seen.fps != (15 << 16 | 2)) { puts("FAIL: a flip changes the frame rate"); bad = 1; }
	/* H done, V refused: the error comes back, the core still gets the order of the half flip */
	codes = sensors[1];
	vf.err = -EBUSY;
	notified = 0;
	if (FLIP(3) != -EBUSY || notified != 1 || seen.mbus.code != core_code(codes[0][1])) { puts("FAIL: half a flip"); bad = 1; }
	sen.hflip = sen.vflip = NULL;
	notified = 0;
	if (FLIP(2) != NONE || notified) { puts("FAIL: a sensor without flips"); bad = 1; }
	return bad;
}
