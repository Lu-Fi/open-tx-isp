// SPDX-License-Identifier: GPL-2.0
/* openimp #2729: the real rate call and the real crop budget with a sensor that keeps or shortens its line */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <errno.h>
typedef uint32_t u32;
typedef uint64_t u64;
#include "tx_isp_t31_fcrop.h"
#define TX_ISP_EVENT_SENSOR_FPS 1
#define pr_warn(...) ((void)0)
#define pr_info(...) ((void)0)
#define EXPORT_SYMBOL(x)
#define IS_ERR_OR_NULL(p) (!(p))
struct attr { u32 total_height; };
struct tx_isp_sensor { struct { u32 fps; struct attr *attr; } video; struct attr attr; };
struct tx_isp_subdev { int x; };
struct sops { int (*ioctl)(struct tx_isp_subdev *, int, void *); };
struct tx_isp_subdev_ops { struct sops *sensor; };
struct tun { u32 fps_num, fps_den; };
static struct tx_isp_sensor sen;
static struct tun tun;
static struct { struct tx_isp_sensor *sensor; struct tun *tuning_data; int *cgu_isp; } dev, *ourISPdev = &dev;
static int sensor_ops_call_mutex, locked, calls, vts30, vts15, clk, refuse;
static void mutex_lock(int *m) { (void)m; locked++; }
static void mutex_unlock(int *m) { (void)m; locked--; }
static u32 clk_get_rate(int *c) { (void)c; return 200000000; }
static u32 sensor_rate, ds0_attr[13], ch0_out, ch1_out;
#define tisp_channel_attr_word(a, i) ((a)[i])
static u32 system_reg_read(u32 r) { return r == 0x9804 ? 0xf0003 : r == 0x9900 ? ch0_out : ch1_out; }
static int s_ioctl(struct tx_isp_subdev *sd, int cmd, void *arg)
{
	u32 f = *(u32 *)arg;

	(void)sd; (void)cmd;
	calls++;
	if (refuse)
		return -5;
	sen.video.fps = sensor_rate = f;
	sen.attr.total_height = f >> 16 == 30 ? vts30 : vts15;
	return 0;
}
static struct sops so = { s_ioctl };
static struct tx_isp_subdev_ops ops = { &so };
static struct tx_isp_subdev sd;
static struct { struct tx_isp_subdev_ops *original_ops; struct tx_isp_subdev *sensor_sd; } stored_sensor_ops = { &ops, &sd };
#include "t31_fps_crop_cut.h"

static int bad;
static void run(const char *what, int v15, int v30, u32 w, u32 h, u32 start, int want, u32 fps, int ncalls)
{
	int ret;

	vts15 = v15; vts30 = v30; calls = 0; refuse = 0; locked = 0;
	dev.sensor = &sen; dev.tuning_data = &tun; dev.cgu_isp = &clk;
	ds0_attr[11] = w; ds0_attr[12] = h;
	sen.video.fps = start; sen.video.attr = &sen.attr;
	sen.attr.total_height = start >> 16 == 30 ? v30 : v15;
	tun.fps_num = 15; tun.fps_den = 1;
	ret = sensor_fps_control_packed(30 << 16 | 1);
	if (ret != want || sen.video.fps != fps || sensor_rate != fps || calls != ncalls || locked ||
	    sen.attr.total_height != (u32)(fps >> 16 == 30 ? v30 : v15) || tun.fps_num != fps >> 16) {
		printf("FAIL %s: ret %d fps %#x vts %u calls %d tuning %u lock %d\n", what, ret, sen.video.fps,
		       sen.attr.total_height, calls, tun.fps_num, locked);
		bad = 1;
	}
}

int main(void)
{
	const u32 f15 = 15 << 16 | 1, f30 = 30 << 16 | 1;

	ch0_out = 2560 << 16 | 1440; ch1_out = 640 << 16 | 360;
	/* 1280x720 needs 5440 clocks: 8888 per line at 15 fps x 1500, 4444 at 30 x 1500 */
	run("shorter line, crop has no time", 1500, 1500, 1280, 720, f15, -EINVAL, f15, 2);
	run("shorter line, crop fits", 1500, 1500, 1920, 1080, f15, 0, f30, 1);
	run("shorter line, no crop", 1500, 1500, 2560, 1440, f15, 0, f30, 1);
	run("no format yet", 1500, 1500, 0, 0, f15, 0, f30, 1);
	/* the line time stays, more lines at the low rate: what ran at 15 fps runs at 30 */
	run("same line", 3000, 1500, 1920, 1080, f15, 0, f30, 1);
	/* nothing to go back to, or no change: the caller's rate stays */
	run("old rate not known", 1500, 1500, 1280, 720, 0, 0, f30, 1);
	run("same rate", 1500, 1500, 1280, 720, f30, 0, f30, 1);
	return bad;
}
