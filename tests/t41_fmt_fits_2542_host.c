/* SPDX-License-Identifier: GPL-2.0 */
/* check_t41_fmt_fits_2542.sh (openimp #2542): the real SET_FMT ioctl, core pad handler and channel attribute setter;
 * hw() is what tisp_msca_chx_cfg_load() programs into 0xf012c + ch * 0x100 from the descriptor (stock 0x62ec8). */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
typedef uint32_t u32;
typedef uint64_t u64;
#define TX_ISP_FRAME_ABI_H
#define __user
#define KERN_ERR ""
#define KERN_WARNING ""
#define ENOIOCTLCMD 515
#define ALIGN(x, a) (((x) + (a) - 1) & ~((a) - 1))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define isp_printf(...) ((void)0)
#define printk(...) ((void)0)
#define t41_note(...) ((void)0)
#define TX_ISP_FRAME_EVENT_SET_FORMAT 0x3000002
#include "types.inc"
struct v4l2_format;
struct tx_isp_nv12_layout { u32 stride, aggregate_line_size, sizeimage; };
struct t41_sync_video_in { uint32_t vi_max_width, vi_max_height; };
struct t41_sync_core { struct t41_sync_video_in video[3]; };
struct t41_sync_subdev { struct t41_sync_core *dev_priv; };
struct t41_core_channel { struct tx_isp_t41_frame_format_wire fmt; uint32_t output_index, index, line_bytes; };
struct t41_core_pad { void *owner; struct t41_core_channel *channel; };
struct t41_frame_channel { struct { struct t41_core_pad *remote; struct tx_isp_t41_frame_format_wire format; } queue; uint32_t channel_num; };
static struct t41_sync_core core;
static struct t41_sync_subdev owner = { &core };
static struct t41_core_channel cc;
static struct t41_core_pad pad = { &owner, &cc };
static struct t41_frame_channel fc;
#define ispcore_sd ((uintptr_t)&owner)
static uint32_t isp_nv12_wbit[1] = { 32 }, isp_nv12_hbit[1] = { 16 };
static int direct_mode, t41_runtime_trace, t41_msca_cfg_update, t41_msca_fmt_refused, touched, events;
static uint32_t t41_msca_ch1_max_w, t41_msca_ch1_max_h, msca_storage[20], mscaler_storage[4], tisp_par_info_storage[4];
static bool t41_kernel_data_ptr(const void *p) { return p != NULL; }
#define t41_msca_fmt_zoom_ok(ch, f, h) true	/* check_zoom_time_2716.sh */
static int t41_msca_fmt_gate(uint32_t c, int m, u32 a, u32 b, u32 d, u32 e, u32 f, u32 g, u32 h) { return 0; }
static int private_copy_from_user(void *d, const void *s, size_t n) { memcpy(d, s, n); return 0; }
static int private_copy_to_user(void *d, const void *s, size_t n) { memcpy(d, s, n); return 0; }
static int tx_isp_nv12_layout_build(u32 w, u32 h, u32 a, u32 b, struct tx_isp_nv12_layout *l)
{ l->stride = ALIGN(w, a); l->aggregate_line_size = l->stride * 3 / 2; l->sizeimage = l->aggregate_line_size * ALIGN(h, b); return 0; }
static int tisp_s_hv_flip(uint32_t g, uintptr_t p) { touched++; return 0; }
static int ispcore_frame_channel_s_fmt_isra_2(uintptr_t l, uintptr_t f) { touched++; return 0; }
int64_t ispcore_frame_channel_set_fmt(uintptr_t pad_addr, uintptr_t format_addr);
static int tx_isp_send_event_to_remote(void *r, unsigned e, void *f)
{ events++; return r ? (int)ispcore_frame_channel_set_fmt((uintptr_t)r, (uintptr_t)f) : -ENOIOCTLCMD; }
#include "body.inc"

struct win { uint32_t l, t, w, h; };
static int bad;
static struct win no;

static int hw(uint32_t *w, uint32_t *h)	/* the descriptor of channel 0, as the register tail uses it */
{
	const struct t41_msca_desc *d = (const void *)msca_storage;

	*w = !d->crop_width || d->crop_x + d->crop_width > d->width ? d->width - min(d->crop_x, d->width) : d->crop_width;
	*h = !d->crop_height || d->crop_y + d->crop_height > d->height ? d->height - min(d->crop_y, d->height) : d->crop_height;
	return d->width && d->height;
}

static void set(const char *what, uint32_t pw, uint32_t ph, uint32_t pf, struct win c, uint32_t sw, uint32_t sh, struct win fw, int want)
{
	struct tx_isp_t41_frame_format_wire f = { { 1 } }, keep, sent;
	uint32_t desc[20], w, h;
	int r, r2, fits;

	f.base.pix.width = pw; f.base.pix.height = ph; f.base.pix.pixelformat = pf; f.base.pix.colorspace = 8;
	f.base.crop_enable = c.w != 0; f.base.crop_left = c.l; f.base.crop_top = c.t; f.base.crop_width = c.w; f.base.crop_height = c.h;
	f.base.scaler_enable = sw != 0; f.base.scaler_out_width = sw; f.base.scaler_out_height = sh;
	f.base.fcrop_enable = fw.w != 0; f.base.fcrop_left = fw.l; f.base.fcrop_top = fw.t; f.base.fcrop_width = fw.w; f.base.fcrop_height = fw.h;
	sent = f; sent.base.pix.field = 4;
	memset(&fc.queue.format, 0x5a, sizeof(f)); memset(&cc.fmt, 0x5a, sizeof(f)); memset(&keep, 0x5a, sizeof(f));
	memset(msca_storage, 0, sizeof(msca_storage)); memset(desc, 0, sizeof(desc)); touched = events = 0;
	r = frame_channel_vidioc_set_fmt(&fc, (void *)&f);
	if (r && (events || touched || memcmp(&fc.queue.format, &keep, sizeof(f)) || memcmp(&cc.fmt, &keep, sizeof(f)) ||
		  memcmp(msca_storage, desc, sizeof(desc)))) { printf("FAIL %s: a refused format changed something\n", what); bad = 1; }
	/* the pad event alone (replayed format): the core refuses the same formats and changes nothing */
	memset(msca_storage, 0, sizeof(msca_storage)); touched = 0;
	r2 = (int)ispcore_frame_channel_set_fmt((uintptr_t)&pad, (uintptr_t)&sent);
	if (r != r2) { printf("FAIL %s: ioctl %d, core %d\n", what, r, r2); bad = 1; }
	if (r2 && (touched || memcmp(msca_storage, desc, sizeof(desc)))) { printf("FAIL %s: the core changed something\n", what); bad = 1; }
	/* what the hardware would get */
	{
		struct t41_msca_channel_attr a = { f.base.scaler_enable, sw, sh, f.base.crop_enable, c.l, c.t, c.w, c.h, f.base.fcrop_enable,
			fw.l, fw.t, fw.w ? fw.w : core.video[0].vi_max_width, fw.w ? fw.h : core.video[0].vi_max_height };

		tisp_channel_main_attr_set(0, (uintptr_t)&a);
		fits = !hw(&w, &h) || (w && h && w <= pw && h <= (pf < 2 ? ALIGN(ph, 16) : ph));
	}
	if ((r == 0) != fits || (r && r != -EINVAL)) { printf("FAIL %s: SET_FMT %d, hardware picture %ux%u, pix %ux%u\n", what, r, w, h, pw, ph); bad = 1; }
	if (want <= 0 && r != want) { printf("FAIL %s: SET_FMT %d, want %d\n", what, r, want); bad = 1; }
}

static uint32_t rnd(uint32_t a, uint32_t b) { return (rand() & 7) ? a + (uint32_t)rand() % (b - a + 1) : (rand() & 1) ? a : b; }

int main(void)
{
	int i;

	core.video[0].vi_max_width = 1920; core.video[0].vi_max_height = 1080;
	fc.queue.remote = &pad;
	set("full picture", 1920, 1080, 0, no, 0, 0, no, 0);
	set("scaler", 640, 360, 0, no, 640, 360, no, 0);
	set("crop", 640, 352, 0, (struct win){ 160, 90, 640, 352 }, 0, 0, no, 0);
	set("scaler and crop", 640, 352, 0, (struct win){ 160, 90, 640, 352 }, 1280, 720, no, 0);
	set("sensor size as crop of a scaled channel", 640, 360, 0, (struct win){ 0, 0, 1920, 1080 }, 640, 360, no, 0);
	set("sensor size as crop of the full picture", 1920, 1080, 0, (struct win){ 0, 0, 1920, 1080 }, 0, 0, no, 0);
	set("front crop", 1280, 720, 0, no, 0, 0, (struct win){ 320, 180, 1280, 720 }, 0);
	set("crop in the 16-line round-up", 1920, 1073, 0, (struct win){ 0, 0, 1920, 1080 }, 0, 0, no, 0);
	set("the same as YUYV, no round-up", 1920, 1073, 4, (struct win){ 0, 0, 1920, 1080 }, 0, 0, no, -EINVAL);
	set("crop larger than pix", 1280, 720, 0, (struct win){ 0, 0, 1920, 1080 }, 0, 0, no, -EINVAL);
	set("crop one column too wide", 1280, 1080, 0, (struct win){ 0, 0, 1281, 1080 }, 0, 0, no, -EINVAL);
	set("crop one block too high", 1920, 720, 0, (struct win){ 0, 0, 1920, 721 }, 0, 0, no, -EINVAL);
	set("pix below the source, no scaler", 640, 360, 0, no, 0, 0, no, -EINVAL);
	set("scaler output larger than pix", 640, 360, 0, no, 1280, 720, no, -EINVAL);
	set("front crop larger than pix", 640, 360, 0, no, 0, 0, (struct win){ 0, 0, 1280, 720 }, -EINVAL);
	set("crop outside the output", 640, 352, 0, (struct win){ 1920, 0, 640, 352 }, 0, 0, no, -EINVAL);
	for (i = 0; i < 200000; i++) {
		struct win c = { rnd(0, 2000), rnd(0, 1200), rnd(1, 2000), rnd(0, 1200) }, fw = { rnd(0, 400), rnd(0, 300), rnd(1, 1920), rnd(1, 1080) };
		int s = rand() & 1;

		set("random", rnd(16, 1920), rnd(16, 1088), rand() % 8, rand() & 1 ? c : no, s ? rnd(16, 1920) : 0, s ? rnd(16, 1080) : 0,
		    rand() & 3 ? no : fw, 1);
		if (bad)
			return 1;
	}
	core.video[0].vi_max_width = core.video[0].vi_max_height = 0;
	set("no sensor yet", 640, 360, 0, no, 0, 0, no, 0);
	return bad;
}
