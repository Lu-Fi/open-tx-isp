/* openimp #1959: T10/T20 hardening batch 2 on the real source text (cut by check_t20_hardening2_1959.sh):
 * CROP_FILE  = the S_CROP bounds condition (A-05), GFMT_FILE = frame_channel_vidioc_g_fmt_vid_cap (A-10),
 * PIPE_FILE  = pipeline set_clk / set_power / init / set_stream (A-07 and the set_clk rollback result),
 * APW_FILE   = APICAL_WRITE_32 / _16 (N-02), I2CW_FILE = i2c_io_write_sample (N-02). */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stddef.h>
typedef long long s64;
#define ENOIOCTLCMD 515
#define ENODEV 19
#define ISP_SUCCESS 0
#define ISP_ERROR 1
#define TX_ISP_MAX_GRP_IDX 4
#define T20_TRACE(...) do { } while (0)
#define t20fw_trace(...) do { } while (0)
#define pr_debug(...) do { } while (0)
#define printk(...) do { } while (0)
static int bad;
#define FAIL(...) do { printf("FAIL: " __VA_ARGS__); printf("\n"); bad = 1; } while (0)

/* ---- A-05 ---- */
struct v4l2_rect { int32_t left, top; uint32_t width, height; };	/* 7.x: __u32 width / height */
struct v4l2_rect3 { int32_t left, top, width, height; };		/* 3.10: __s32 */
struct crop { struct v4l2_rect c; };
struct crop3 { struct v4l2_rect3 c; };
static int crop_bad(const struct crop *a, const struct v4l2_rect *bounds)
{
#include CROP_FILE
		return 1;
	return 0;
}
static int crop3_bad(const struct crop3 *a, const struct v4l2_rect3 *bounds)
{
#include CROP_FILE
		return 1;
	return 0;
}

/* ---- A-10 ---- */
struct v4l2_pix_format { uint32_t width, height, pixelformat, field, bytesperline, sizeimage, colorspace, priv; };
struct v4l2_format { uint32_t type; union { struct v4l2_pix_format pix; char raw[200]; } fmt; };
struct file { void *d; };
typedef struct { struct { struct v4l2_format output; } attr; } frame_chan_vdev_t;
static void *video_drvdata(struct file *f) { return f->d; }
#include GFMT_FILE

/* ---- A-07 ---- */
struct v4l2_subdev;
struct core_ops { int (*init)(struct v4l2_subdev *, int); int (*s_power)(struct v4l2_subdev *, int);
	int (*ioctl)(struct v4l2_subdev *, unsigned int, void *); };
struct video_ops { int (*s_stream)(struct v4l2_subdev *, int); };
struct v4l2_subdev_ops { const struct core_ops *core; const struct video_ops *video; };
struct v4l2_subdev { const struct v4l2_subdev_ops *ops; const char *name; int s_stream_enabled; int clk; int calls; };
#define v4l2_subdev_call(sd, o, f, args...) \
	(!(sd) ? -ENODEV : (((sd)->ops->o && (sd)->ops->o->f) ? (sd)->ops->o->f((sd), ##args) : -ENOIOCTLCMD))
struct isp_private_ioctl { int dir, cmd, value; };
#define TX_ISP_PRIVATE_IOCTL_SET 1
#define TX_ISP_PRIVATE_IOCTL_MODULE_CLK 2
#define VIDIOC_ISP_PRIVATE_IOCTL 3
struct tx_isp_media_pipeline { struct v4l2_subdev *subdevs[TX_ISP_MAX_GRP_IDX]; struct v4l2_subdev *behind; };
static int fail_clk_at = -1;
static int op_init(struct v4l2_subdev *sd, int s) { (void)s; sd->calls++; return 0; }
static int op_stream(struct v4l2_subdev *sd, int s) { (void)s; sd->calls++; return 0; }
static int op_power(struct v4l2_subdev *sd, int s) { (void)sd; (void)s; return 0; }
static int op_ioctl(struct v4l2_subdev *sd, unsigned int c, void *a)
{
	struct isp_private_ioctl *io = a; (void)c;
	if (io->value && sd->clk == fail_clk_at) return -5;
	return 0;
}
static const struct core_ops full_core = { op_init, op_power, op_ioctl };
static const struct core_ops noinit_core = { NULL, op_power, op_ioctl };
static const struct video_ops full_video = { op_stream };
static const struct v4l2_subdev_ops full_ops = { &full_core, &full_video };
static const struct v4l2_subdev_ops last_ops = { &noinit_core, NULL };
#include PIPE_FILE

/* ---- N-02 ---- */
static unsigned char ext[248 + 8];
#define apical_ext_sytem_mem ext
static void system_isp_write_32(uint32_t a, uint32_t v) { (void)a; (void)v; }
static void *system_isp_write_16(void *a, uint16_t v) { (void)v; return a; }
#include APW_FILE
struct t20_sbus_lock { int x; };
struct t20_sbus { struct t20_sbus_lock *p_control; uint32_t mask; uint8_t device; };
static void t20_sbus_irq_disable(struct t20_sbus_lock *l) { (void)l; }
static void t20_sbus_irq_enable(struct t20_sbus_lock *l) { (void)l; }
static uint32_t t20_sbus_i2c_addr_size(uint32_t m) { return m; }
static unsigned int i2c_len;
static int I2C_write(int dev, char *b, unsigned int n) { (void)dev; (void)b; i2c_len = n; return 0; }
#include I2CW_FILE

int main(void)
{
	struct v4l2_rect b = { 0, 0, 1920, 1080 };
	struct v4l2_rect3 b3 = { 0, 0, 1920, 1080 };
	struct crop a;
	struct crop3 a3;
	struct v4l2_format f;
	static frame_chan_vdev_t vdev;
	struct file fl = { &vdev };
	static struct v4l2_subdev s[5];
	struct tx_isp_media_pipeline p;
	int i, r;

	/* A-05: in range, edge, and the wrapping sums */
	a.c = (struct v4l2_rect){ 0, 0, 1920, 1080 }; if (crop_bad(&a, &b)) FAIL("crop full frame refused");
	a.c = (struct v4l2_rect){ 1, 0, 1920, 1080 }; if (!crop_bad(&a, &b)) FAIL("crop 1 px too wide accepted");
	a.c = (struct v4l2_rect){ 1, 0, 0xffffffffu, 8 }; if (!crop_bad(&a, &b)) FAIL("7.x crop left 1 width 0xffffffff accepted");
	a.c = (struct v4l2_rect){ 8, 0x7fffffff, 8, 0x80000001u }; if (!crop_bad(&a, &b)) FAIL("7.x crop top INT_MAX accepted");
	a3.c = (struct v4l2_rect3){ 0x7fffffff, 0, 1, 8 }; if (!crop3_bad(&a3, &b3)) FAIL("3.10 crop left INT_MAX + 1 accepted");
	a3.c = (struct v4l2_rect3){ 100, 100, 640, 360 }; if (crop3_bad(&a3, &b3)) FAIL("3.10 crop 640x360+100+100 refused");

	/* A-10 */
	vdev.attr.output.fmt.pix.priv = 0x80123456u; vdev.attr.output.fmt.pix.width = 1920;
	memset(&f, 0x55, sizeof(f));
	frame_channel_vidioc_g_fmt_vid_cap(&fl, NULL, &f);
	if (f.fmt.pix.priv != 0 || f.fmt.pix.width != 1920) FAIL("G_FMT priv 0x%x width %u", f.fmt.pix.priv, f.fmt.pix.width);
	if (vdev.attr.output.fmt.pix.priv != 0x80123456u) FAIL("G_FMT cleared the core's own priv");

	/* A-07: four subdevs, the last one without init / s_stream; a sentinel behind the array */
	for (i = 0; i < 5; i++) { s[i].ops = i == 3 ? &last_ops : &full_ops; s[i].clk = i; }
	for (i = 0; i < 4; i++) p.subdevs[i] = &s[i];
	p.behind = &s[4];
	r = tx_isp_media_pipeline_init(&p, 1);
	if (s[4].calls) FAIL("init rollback called the entry behind subdevs[] (r %d)", r);
	r = tx_isp_media_pipeline_set_stream(&p, 1);
	if (s[4].calls) FAIL("set_stream rollback called the entry behind subdevs[] (r %d)", r);
	/* set_clk: subdev 2 fails to enable; prepare must see the error after the rollback */
	fail_clk_at = 2;
	r = tx_isp_media_pipeline_set_clk(&p, 1);
	if (r >= 0) FAIL("set_clk with a failing subdev returns %d after the rollback", r);
	fail_clk_at = -1;
	if (tx_isp_media_pipeline_set_clk(&p, 1) < 0) FAIL("set_clk without a failure fails");

	/* N-02 */
	memset(ext, 0xee, sizeof(ext));
	APICAL_WRITE_32(0x40100 + 0xf4, 0x11223344u);
	if (ext[0xf4] != 0x44 || ext[0xf7] != 0x11) FAIL("WRITE_32 at 0xf4 did not write");
	memset(ext, 0xee, sizeof(ext));
	for (i = 0xf5; i < 0xf8; i++) APICAL_WRITE_32(0x40100 + i, 0x11223344u);
	for (i = 0xf8; i < (int)sizeof(ext); i++) if (ext[i] != 0xee) { FAIL("WRITE_32 wrote ext[0x%x]", i); break; }
	memset(ext, 0xee, sizeof(ext));
	APICAL_WRITE_16((void *)(uintptr_t)(0x40100 + 0xf6), 0x1122);
	if (ext[0xf6] != 0x22 || ext[0xf7] != 0x11) FAIL("WRITE_16 at 0xf6 did not write");
	APICAL_WRITE_16((void *)(uintptr_t)(0x40100 + 0xf7), 0x1122);
	if (ext[0xf8] != 0xee) FAIL("WRITE_16 at 0xf7 wrote ext[0xf8]");
	{
		static struct t20_sbus_lock lk;
		struct { struct t20_sbus bus; } m = { { &lk, 4, 0x36 } };
		i2c_len = 0;
		i2c_io_write_sample(&m.bus, 0x3012, 0x55667788u, 4);
		if (i2c_len != 8) FAIL("i2c write 4 + 4 sent %u bytes", i2c_len);
		i2c_len = 0;
		i2c_io_write_sample(&m.bus, 0x3012, 0x55667788u, 5);
		if (i2c_len) FAIL("i2c write with sample_size 5 sent %u bytes (buf[8] overflow)", i2c_len);
	}
	if (!bad) printf("t20_hardening2_1959: ok\n");
	return bad;
}
