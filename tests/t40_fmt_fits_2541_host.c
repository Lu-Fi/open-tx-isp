/* SPDX-License-Identifier: GPL-2.0 */
/* check_t40_fmt_fits_2541.sh (openimp #2541): the real SET_FMT handler with formats larger than their buffer. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#define __user
#define KERN_INFO ""
#define KERN_WARNING ""
#define KERN_ERR ""
#define ENOIOCTLCMD 515
#define ALIGN(x, a) (((x) + (a) - 1) & ~((a) - 1))
#define isp_printf(...) ((void)0)
#define printk(...) ((void)0)
#define REGTRACE_FRAMECHAN_REMOTE_OFFSET 0
#define REGTRACE_TX_ISP_EVENT_FRAME_SET_FMT 0x3000002
#include "types.inc"
static struct regtrace_frame_image_format regtrace_framechan_formats[4];
static int regtrace_framechan_format_ready[4];
static int calls;
static uint32_t sensor_w = 1920, sensor_h = 1080;
static uint32_t regtrace_framechan_default_width(int c) { return 1920; }
static uint32_t regtrace_framechan_default_height(int c) { return 1080; }
static uint32_t regtrace_framechan_import_pixfmt(uint32_t f) { return f; }
static bool regtrace_framechan_is_nv12_pixfmt(uint32_t f) { return f == 0; }
static void regtrace_sensor_dimensions(uint32_t c, uint32_t *w, uint32_t *h) { *w = sensor_w; *h = sensor_h; }
static void t40_az_override(int c, uint32_t fw, uint32_t fh, uint32_t *l, uint32_t *t, uint32_t *w, uint32_t *h) { }
static int copy_from_user(void *d, const void *s, size_t n) { memcpy(d, s, n); return 0; }
static int copy_to_user(void *d, const void *s, size_t n) { memcpy(d, s, n); return 0; }
static void regtrace_seed_framechan_context_format(int c, void *f) { calls++; }
static long regtrace_core_program_channel_attr(int c, void *f) { calls++; return 0; }
#define regtrace_core_program_channel_attr_excl regtrace_core_program_channel_attr
static unsigned char *regtrace_bind_framechan_context(int c) { return NULL; }
static long tx_isp_send_event_to_remote(void *r, unsigned e, void *f) { calls++; return 0; }
static void regtrace_get_framechan_format(int c, struct regtrace_frame_image_format *f) { *f = regtrace_framechan_formats[c]; }
#include "body.inc"

static int bad;
static uint32_t pixfmt;
struct win { uint32_t l, t, w, h; };

static void set(const char *what, int ch, uint32_t pw, uint32_t ph, struct win crop, uint32_t sw, uint32_t sh,
		struct win fcrop, long want)
{
	struct regtrace_frame_image_format f = { .type = 1 }, before, sent;
	long r;

	f.pix.width = pw; f.pix.height = ph; f.pix.colorspace = 8; f.pix.pixelformat = pixfmt;
	f.crop_enable = crop.w != 0; f.crop_left = crop.l; f.crop_top = crop.t; f.crop_width = crop.w; f.crop_height = crop.h;
	f.scaler_enable = sw != 0; f.scaler_out_width = sw; f.scaler_out_height = sh;
	f.fcrop_enable = fcrop.w != 0; f.fcrop_left = fcrop.l; f.fcrop_top = fcrop.t; f.fcrop_width = fcrop.w; f.fcrop_height = fcrop.h;
	memset(&regtrace_framechan_formats[ch], 0x5a, sizeof(before));
	before = regtrace_framechan_formats[ch]; sent = f;
	regtrace_framechan_format_ready[ch] = 0; calls = 0;
	r = regtrace_framechan_format_ioctl(ch, REGTRACE_TISP_VIDIOC_SET_FRAME_FORMAT, (unsigned long)(uintptr_t)&f);
	if (r != want) { printf("FAIL %s: SET_FMT %ld, want %ld\n", what, r, want); bad = 1; return; }
	if (want && (calls || regtrace_framechan_format_ready[ch] || memcmp(&before, &regtrace_framechan_formats[ch], sizeof(before)) ||
		     memcmp(&sent, &f, sizeof(f)))) { printf("FAIL %s: a refused format changed something\n", what); bad = 1; }
	if (!want && (!calls || !regtrace_framechan_format_ready[ch])) { printf("FAIL %s: not programmed\n", what); bad = 1; }
}

int main(void)
{
	struct win no = { 0 };

	/* what the callers send */
	set("full picture", 0, 1920, 1080, no, 0, 0, no, 0);
	set("pix only, scaled to pix", 1, 640, 360, no, 0, 0, no, 0);
	set("scaler", 1, 640, 360, no, 640, 360, no, 0);
	set("crop", 0, 640, 352, (struct win){ 160, 90, 640, 352 }, 0, 0, no, 0);
	set("scaler and crop", 1, 640, 352, (struct win){ 160, 90, 640, 352 }, 1280, 720, no, 0);
	set("sensor size as crop of a scaled channel", 1, 640, 360, (struct win){ 0, 0, 1920, 1080 }, 640, 360, no, 0);
	set("sensor size as crop of the full picture", 0, 1920, 1080, (struct win){ 0, 0, 1920, 1080 }, 0, 0, no, 0);
	set("crop cut to the edge", 0, 640, 360, (struct win){ 1280, 720, 1280, 720 }, 0, 0, no, 0);
	set("front crop", 0, 1280, 720, no, 0, 0, (struct win){ 320, 180, 1280, 720 }, 0);
	set("front crop of buffer size and full crop", 0, 1280, 720, (struct win){ 0, 0, 1920, 1080 }, 0, 0, (struct win){ 320, 180, 1280, 720 }, 0);
	set("crop in the 16-line round-up", 0, 1920, 1072 + 1, (struct win){ 0, 0, 1920, 1088 }, 0, 0, no, 0);
	set("channel 3", 3, 640, 360, (struct win){ 0, 0, 1920, 1080 }, 0, 0, no, 0);
	pixfmt = 0x56595559;	/* openimp #2589: a packed buffer is not rounded */
	set("YUYV full picture", 0, 1920, 1080, no, 0, 0, no, 0);
	set("YUYV crop one line too high", 0, 1920, 1073, (struct win){ 0, 0, 1920, 1074 }, 0, 0, no, -EINVAL);
	set("YUYV crop in the round-up", 0, 1920, 1073, (struct win){ 0, 0, 1920, 1080 }, 0, 0, no, -EINVAL);
	pixfmt = 0;
	/* larger than the buffer */
	set("crop larger than pix", 0, 1280, 720, (struct win){ 0, 0, 1920, 1080 }, 0, 0, no, -EINVAL);
	set("crop wider than pix", 0, 1280, 1080, (struct win){ 0, 0, 1281, 1080 }, 0, 0, no, -EINVAL);
	set("crop higher than pix", 0, 1920, 720, (struct win){ 0, 0, 1920, 721 }, 0, 0, no, -EINVAL);
	set("crop left of nothing", 0, 1280, 720, (struct win){ 1920, 0, 640, 360 }, 0, 0, no, -EINVAL);
	set("crop left of nothing, only too wide", 0, 1280, 1080, (struct win){ 1920, 0, 640, 360 }, 0, 0, no, -EINVAL);
	set("crop below the picture", 0, 1280, 720, (struct win){ 0, 1080, 640, 360 }, 0, 0, no, -EINVAL);
	set("scaler output larger than pix", 1, 640, 360, no, 1280, 720, no, -EINVAL);
	set("scaler, crop outside", 1, 640, 352, (struct win){ 1280, 0, 640, 352 }, 1280, 720, no, -EINVAL);
	sensor_w = sensor_h = 0;
	set("no sensor yet", 0, 640, 352, (struct win){ 160, 90, 640, 352 }, 0, 0, no, 0);
	return bad;
}
