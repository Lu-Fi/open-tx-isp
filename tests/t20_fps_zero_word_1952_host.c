/* openimp #1952: T10/T20 apical_isp_fps_s_control (real text, FN_FILE) rejects an fps word with a zero
 * numerator or denominator before the sensor sees it.  The sensor model divides like the SDK sensor drivers
 * ((fps >> 16) / (fps & 0xffff), e.g. jxf23.c sensor_set_fps): without the guard that is a divide trap. */
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>

#define __user
#define TX_ISP_PRIVATE_IOCTL_SET 1
#define TX_ISP_PRIVATE_IOCTL_SENSOR_FPS 2
#define TX_ISP_NOTIFY_PRIVATE_IOCTL 3
#define TIMAGE 1
#define COMMAND_SET 1
#define SENSOR_FPS_MODE_ID 5
#define FPS25 25
struct v4l2_control { int id; long value; };
struct video_device { void *drv; };
typedef struct { void *parent; } image_tuning_vdrv_t;
struct isp_private_ioctl { int dir, cmd; long value; };
struct tx_isp_notify_argument { long value; int ret; };
typedef struct { int type, dir, id, value; } apical_api_control_t;
struct tx_isp_core_device { struct video_device *tun; struct { unsigned int fps; } vin; };
static void *video_get_drvdata(struct video_device *v) { return v->drv; }
static unsigned long copy_from_user(void *d, const void *s, unsigned long n) { memcpy(d, s, n); return 0; }
static int sensor_calls, cmd_calls;
static volatile unsigned int sensor_fps;
static void tx_isp_sd_notify(void *parent, int n, struct tx_isp_notify_argument *arg)
{
	unsigned int fps = ((struct isp_private_ioctl *)arg->value)->value;

	(void)parent; (void)n;
	sensor_calls++;
	sensor_fps = (fps >> 16) / (fps & 0xffff);	/* the sensor drivers' first statement */
}
static unsigned char apical_command(int t, int i, int v, int d, int *r) { (void)t; (void)i; (void)v; (void)d; (void)r; cmd_calls++; return 0; }
#define int_ptr long
#define inline
#include FN_FILE

static void fpe(int s) { (void)s; write(1, "FAIL: divide trap in the sensor model (SIGFPE)\n", 47); _exit(1); }

int main(void)
{
	static image_tuning_vdrv_t tun;
	static struct video_device vd = { &tun };
	static struct tx_isp_core_device core = { &vd, { (25 << 16) | 1 } };
	static const unsigned int badw[] = { 0x10000, 0x190000, 0xffff0000, 0, 1, 25, 0xffff };
	unsigned int fps, i;
	struct v4l2_control c = { 0, (long)&fps };
	int bad = 0, r;

	signal(SIGFPE, fpe);
	for (i = 0; i < sizeof(badw) / sizeof(badw[0]); i++) {
		fps = badw[i];
		r = apical_isp_fps_s_control(&core, &c);
		if (r != -EINVAL || sensor_calls || cmd_calls) { printf("FAIL: fps word 0x%x: ret %d, sensor calls %d\n", fps, r, sensor_calls); bad = 1; }
	}
	fps = (15 << 16) | 1;
	r = apical_isp_fps_s_control(&core, &c);
	if (r != 0 || sensor_calls != 1 || cmd_calls != 1 || sensor_fps != 15) { printf("FAIL: 15/1: ret %d calls %d fps %u\n", r, sensor_calls, sensor_fps); bad = 1; }
	fps = (25 << 16) | 2;
	r = apical_isp_fps_s_control(&core, &c);
	if (r != 0 || sensor_calls != 2 || sensor_fps != 12) { printf("FAIL: 25/2: ret %d calls %d fps %u\n", r, sensor_calls, sensor_fps); bad = 1; }
	fps = (25 << 16) | 1;			/* the current value: no sensor call, like stock */
	r = apical_isp_fps_s_control(&core, &c);
	if (r != 0 || sensor_calls != 2) { printf("FAIL: unchanged fps: ret %d calls %d\n", r, sensor_calls); bad = 1; }
	if (!bad) printf("t20_fps_zero_word_1952: ok\n");
	return bad;
}
