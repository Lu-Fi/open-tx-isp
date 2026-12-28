/* SPDX-License-Identifier: GPL-2.0 */
/* check_t21_fmt_fits_2542.sh (openimp #2542): the real SET_FORMAT case of ispcore_pad_event_handle and the real
 * tisp_channel_attr_set; the picture the hardware writes is the crop size register 0x242c + ch * 0x100. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <errno.h>
typedef uint8_t u8;
typedef uint32_t u32;
#define KERN_ERR ""
#define ALIGN(x, a) (((x) + (a) - 1) & ~((a) - 1))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define BUILD_BUG_ON(x)
#define isp_printf(...) ((void)0)
#define printk(...) ((void)0)
#define t21_isp_valid_ptr(p) ((p) != NULL)
#include "types.inc"
struct t21_isp_output_fmt { u32 fourcc, depth; };
static const struct t21_isp_output_fmt t21_isp_output_formats[] = { { 0x3231564e, 12 }, { 0x3132564e, 12 }, { 0x56595559, 16 } };
struct t21_ispcore_state_view { u32 sensor_width, sensor_height; };
struct t21_ispcore_subdev_view { struct t21_ispcore_state_view *core; };
struct t21_ispcore_channel_abi { struct t21_frame_format_view format; u32 line_width; };
struct t21_frame_pad_view { void *owner; u8 index; void *event_priv; };
static u32 tispinfo[2], regs[0x4000 / 4];
static int writes, fcrop;
static void system_reg_write(u32 r, u32 v) { regs[r / 4] = v; writes++; }
static void t21_fcrop_s_fmt(unsigned int i) { fcrop++; }
#include "body.inc"
static int32_t s_fmt(int32_t *param143, void *param145)
{
	int32_t result;

	switch (0x3000002) {
#include "case.inc"
	}
	return 99;
}

struct win { u32 l, t, w, h; };
static struct t21_ispcore_state_view core;
static struct t21_ispcore_subdev_view owner = { &core };
static struct t21_ispcore_channel_abi chan;
static struct t21_frame_pad_view pad = { &owner, 1, &chan };
static int bad;
static u32 pixfmt = 0x3231564e;
static struct win no;

static void sensor(u32 w, u32 h) { core.sensor_width = tispinfo[0] = w; core.sensor_height = tispinfo[1] = h; }

static void set(const char *what, u32 pw, u32 ph, struct win c, u32 sw, u32 sh, int want)
{
	struct t21_frame_format_view f = { 1, pw, ph, pixfmt }, sent;
	struct t21_ispcore_channel_abi keep;
	u32 attr[8], pic;
	int r, fits;

	f.crop_enable = c.w != 0; f.crop_left = c.l; f.crop_top = c.t; f.crop_width = c.w; f.crop_height = c.h;
	f.scaler_enable = sw != 0; f.scaler_width = sw; f.scaler_height = sh;
	sent = f; memset(&chan, 0x5a, sizeof(chan)); keep = chan; writes = fcrop = 0;
	r = s_fmt((int32_t *)&pad, &f);
	if (r && (writes || fcrop || memcmp(&chan, &keep, sizeof(keep)) || memcmp(&f, &sent, sizeof(f)))) {
		printf("FAIL %s: a refused format changed something\n", what); bad = 1; }
	if (!r && (!fcrop || !writes || chan.format.width != pw || chan.line_width != (pixfmt == 0x56595559 ? pw * 2 : pw))) { printf("FAIL %s: not programmed\n", what); bad = 1; }
	/* what the hardware would get */
	attr[0] = 1; attr[1] = sw ? sw : core.sensor_width; attr[2] = sw ? sh : core.sensor_height; attr[3] = 1;
	attr[4] = c.w ? c.l : 0; attr[5] = c.w ? c.t : 0; attr[6] = c.w ? c.w : attr[1]; attr[7] = c.w ? c.h : attr[2];
	tisp_channel_attr_set(1, attr);
	pic = regs[0x252c / 4];
	fits = (pic >> 16) <= pw && (pic & 0xffff) <= (pixfmt == 0x56595559 ? ph : ALIGN(ph, 16));
	if ((r == 0) != fits || (r && r != -EINVAL)) { printf("FAIL %s: SET_FMT %d, hardware picture %ux%u, pix %ux%u\n", what, r, pic >> 16, pic & 0xffff, pw, ph); bad = 1; }
	if (want <= 0 && r != want) { printf("FAIL %s: SET_FMT %d, want %d\n", what, r, want); bad = 1; }
}

static u32 rnd(u32 a, u32 b) { return (rand() & 7) ? a + (u32)rand() % (b - a + 1) : (rand() & 1) ? a : b; }

int main(void)
{
	struct t21_frame_format_view f = { 1, 640, 360, 0x3231564e };
	int i;

	sensor(1920, 1080);
	set("full picture", 1920, 1080, no, 0, 0, 0);
	set("scaler", 640, 360, no, 640, 360, 0);
	set("crop", 640, 352, (struct win){ 160, 90, 640, 352 }, 0, 0, 0);
	set("scaler and crop", 640, 352, (struct win){ 160, 90, 640, 352 }, 1280, 720, 0);
	set("sensor size as crop of the full picture", 1920, 1080, (struct win){ 0, 0, 1920, 1080 }, 0, 0, 0);
	set("crop in the 16-line round-up", 1920, 1073, (struct win){ 0, 0, 1920, 1088 }, 0, 0, 0);
	pixfmt = 0x3132564e; set("NV21, crop in the 16-line round-up", 1920, 1073, (struct win){ 0, 0, 1920, 1088 }, 0, 0, 0);
	pixfmt = 0x56595559;	/* openimp #2589: a packed buffer is not rounded */
	set("YUYV full picture", 1920, 1080, no, 0, 0, 0);
	set("YUYV crop one line too high", 1920, 1073, (struct win){ 0, 0, 1920, 1074 }, 0, 0, -EINVAL);
	set("YUYV crop in the round-up", 1920, 1073, (struct win){ 0, 0, 1920, 1080 }, 0, 0, -EINVAL);
	pixfmt = 0x3231564e;
	set("crop larger than pix", 1280, 720, (struct win){ 0, 0, 1920, 1080 }, 0, 0, -EINVAL);
	set("crop one column too wide", 1280, 1080, (struct win){ 0, 0, 1281, 1080 }, 0, 0, -EINVAL);
	set("crop one line too high", 1920, 720, (struct win){ 0, 0, 1920, 721 }, 0, 0, -EINVAL);
	set("pix below the source, no scaler", 640, 360, no, 0, 0, -EINVAL);
	set("scaler output larger than pix", 640, 360, no, 1280, 720, -EINVAL);
	for (i = 0; i < 200000 && !bad; i++) {
		struct win c = { rnd(0, 1900), rnd(0, 1070), rnd(1, 2000), rnd(0, 1200) };
		int s = rand() & 1;

		pixfmt = rand() & 1 ? 0x3231564e : 0x56595559;

		set("random", rnd(16, 1920), rnd(16, 1088), rand() & 1 ? c : no, s ? rnd(16, 1920) : 0, s ? rnd(16, 1080) : 0, 1);
	}
	sensor(0, 0);	/* no sensor yet: refused as before (tisp_channel_attr_set, output 0) */
	if (s_fmt((int32_t *)&pad, &f) != -EINVAL) { printf("FAIL no sensor\n"); bad = 1; }
	return bad;
}
