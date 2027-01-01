/* Host harness of check_t31_chan_geom_2490.sh: the real SET_FORMAT arm of driver/t31/tx_isp_core.c. */
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "tx_isp_t31_chan_geom_sel.h"

struct frame_image_format {
	unsigned int type;
	struct { u32 width, height, pixelformat; } pix;
	bool crop_enable;
	unsigned int crop_top, crop_left, crop_width, crop_height;
	bool scaler_enable;
	unsigned int scaler_out_width, scaler_out_height;
	bool fcrop_enable;
	unsigned int fcrop_top, fcrop_left, fcrop_width, fcrop_height;
};
struct isp_channel { int x; };
struct tx_isp_dev { int bypass; };
struct disp { int channel_id; void *event_priv; };
enum { TX_ISP_FRAME_EVENT_SET_FORMAT = 1 };

static struct { u32 en, top, left, width, height; } t31_fcrop;
static unsigned int fcrop_upscale_pct = 100;
static uint8_t ds0_attr[0x34];
static u32 set_words[13], fcrop_call[5], sensor_w = 2560, sensor_h = 1440;
static int n_set, n_fcrop, n_err, fits_ret;
static u32 slow_w;	/* 0: the MSCA has the time, else not for this scaler width (openimp #2707) */

#define pr_info(...) do { } while (0)
#define pr_err(...) (n_err++)
#define ISP_DEBUG(...) do { } while (0)
#define ISP_ERROR(...) do { } while (0)
#define isp_printf(...) do { } while (0)
#define ispcore_valid_channel_id(c) ((c) >= 0 && (c) < 3)
#define ispcore_normalize_channel_format(f) 0
#define tisp_channel_sensor_width(d) sensor_w
#define tisp_channel_sensor_height(d) sensor_h
#define ispcore_bypass_enabled(d) 0
#define ispcore_store_channel_format(c, f) do { } while (0)
#define tisp_fcrop_fits_channels(w, h) fits_ret
#define tisp_fcrop_clock_fits(ww, wh, ch, ow, oh) ((void)(ww), (void)(wh), (void)(oh), !slow_w || (ow) != slow_w)

static u32 tisp_channel_attr_word(const void *a, int i)
{
	u32 v;

	memcpy(&v, (const uint8_t *)a + 4 * i, 4);
	return v;
}

static int tisp_s_fcrop_control(int on, u32 top, u32 left, u32 w, u32 h)
{
	u32 c[5] = { on, top, left, w, h };

	memcpy(fcrop_call, c, sizeof(c));
	n_fcrop++;
	return 0;
}

static int tisp_channel_attr_set(int ch, void *a)
{
	(void)ch;
	memcpy(set_words, a, sizeof(set_words));
	n_set++;
	return 0;
}

#include "t31_chan_geom_cut.h"

static int bad;
static void run(const char *name, int ch, u32 pw, u32 ph, const u32 rq[13], int want_ret, const u32 want[13])
{
	struct isp_channel c = { 0 };
	struct disp d = { ch, &c };
	struct tx_isp_dev dev = { 0 };
	struct frame_image_format f = { 0 };
	u32 back[13];
	int r, ok;

	f.pix.width = pw;
	f.pix.height = ph;
	f.scaler_enable = rq[0]; f.scaler_out_width = rq[1]; f.scaler_out_height = rq[2];
	f.crop_enable = rq[3]; f.crop_left = rq[4]; f.crop_top = rq[5]; f.crop_width = rq[6]; f.crop_height = rq[7];
	f.fcrop_enable = rq[8]; f.fcrop_left = rq[9]; f.fcrop_top = rq[10]; f.fcrop_width = rq[11]; f.fcrop_height = rq[12];
	n_set = n_fcrop = n_err = 0;
	r = set_format(&dev, &d, &f);
	ispcore_frame_format_to_attr_words(&f, back);
	if (want_ret)
		ok = r == -EINVAL && !n_set && !n_fcrop && n_err == 1;
	else
		ok = !r && n_set == 1 && !memcmp(set_words, want, sizeof(set_words)) && !memcmp(back, want, sizeof(back)) &&
		     n_fcrop == (want[8] != 0) && !n_err &&
		     (!want[8] || (fcrop_call[1] == want[10] && fcrop_call[2] == want[9] && fcrop_call[3] == want[11] &&
				   fcrop_call[4] == want[12]));
	if (!ok) {
		int i;

		bad++;
		printf("FAIL %s: ret %d sets %d fcrop calls %d words", name, r, n_set, n_fcrop);
		for (i = 0; i < 13; i++)
			printf(" %u", set_words[i]);
		printf("\n");
	}
}
#define W(...) (const u32[13]){ __VA_ARGS__ }
#define SC(w, h) 1, w, h
#define NS 0, 0, 0
#define CR(x, y, w, h) 1, x, y, w, h
#define NC 0, 0, 0, 0, 0

int main(void)
{
	/* the three pictures of the issue */
	run("fcrop", 0, 1280, 720, W(NS, NC, CR(640, 360, 1280, 720)), 0, W(NS, NC, CR(640, 360, 1280, 720)));
	run("fcrop+scaler", 0, 640, 360, W(SC(640, 360), NC, CR(640, 360, 1280, 720)), 0,
	    W(SC(640, 360), NC, CR(640, 360, 1280, 720)));
	run("crop", 0, 640, 352, W(NS, CR(640, 360, 640, 352), NC), 0, W(NS, CR(640, 360, 640, 352), NC));
	/* all three stages: 1280x720 window -> 960x540 -> 640x352 at the far edge */
	run("all", 0, 640, 352, W(SC(960, 540), CR(320, 188, 640, 352), CR(1280, 720, 1280, 720)), 0,
	    W(SC(960, 540), CR(320, 188, 640, 352), CR(1280, 720, 1280, 720)));
	run("fcrop+crop", 0, 640, 352, W(NS, CR(640, 368, 640, 352), CR(0, 0, 1280, 720)), 0,
	    W(NS, CR(640, 368, 640, 352), CR(0, 0, 1280, 720)));
	/* unchanged forms */
	run("sensor", 0, 2560, 1440, W(NS, NC, NC), 0, W(NS, NC, NC));
	run("legacy", 1, 640, 360, W(NS, NC, NC), 0, W(SC(640, 360), NC, NC));
	run("scaler = sensor", 0, 2560, 1440, W(SC(2560, 1440), NC, NC), 0, W(NS, NC, NC));
	run("crop+scaler", 0, 640, 352, W(SC(1280, 720), CR(160, 90, 640, 352), NC), 0,
	    W(SC(1280, 720), CR(160, 90, 640, 352), NC));
	run("#528 full crop", 1, 640, 360, W(SC(640, 360), CR(0, 0, 2560, 1440), NC), 0, W(SC(640, 360), NC, NC));
	run("full crop of the fcrop", 0, 640, 360, W(SC(640, 360), CR(0, 0, 1280, 720), CR(8, 8, 1280, 720)), 0,
	    W(SC(640, 360), NC, CR(8, 8, 1280, 720)));
	run("full windows", 0, 2560, 1440, W(NS, CR(0, 0, 2560, 1440), CR(0, 0, 2560, 1440)), 0, W(NS, NC, NC));
	run("no size", 0, 2560, 1440, W(NS, 1, 0, 0, 0, 0, NC), 0, W(NS, NC, NC));
	/* only pix says the size: scaled from the front crop */
	run("fcrop, small pix", 0, 640, 360, W(NS, NC, CR(640, 360, 1280, 720)), 0,
	    W(SC(640, 360), NC, CR(640, 360, 1280, 720)));
	run("fcrop, 2.0x", 0, 1280, 720, W(NS, NC, CR(0, 8, 640, 360)), 0, W(SC(1280, 720), NC, CR(0, 8, 640, 360)));
	run("height in 16 lines", 0, 1920, 1080, W(NS, CR(0, 0, 1920, 1088), NC), 0, W(NS, CR(0, 0, 1920, 1088), NC));
	/* refused, nothing programmed */
	run("fcrop outside x", 0, 1280, 720, W(NS, NC, CR(1282, 360, 1280, 720)), 1, NULL);
	run("fcrop outside y", 0, 1280, 720, W(NS, NC, CR(640, 722, 1280, 720)), 1, NULL);
	run("full size, moved", 0, 2560, 1440, W(NS, NC, CR(8, 0, 2560, 1440)), 1, NULL);
	run("fcrop wraps", 0, 1280, 720, W(NS, NC, CR(0xfffffff0u, 0, 1280, 720)), 1, NULL);
	run("crop outside sensor", 0, 640, 352, W(NS, CR(1922, 0, 640, 352), NC), 1, NULL);
	run("crop outside scaler", 0, 640, 352, W(SC(1280, 720), CR(642, 0, 640, 352), NC), 1, NULL);
	run("crop outside fcrop", 0, 640, 352, W(NS, CR(0, 370, 640, 352), CR(0, 0, 1280, 720)), 1, NULL);
	run("crop wider than the buffer", 0, 640, 352, W(NS, CR(8, 8, 656, 352), NC), 1, NULL);
	run("scaler higher than the buffer", 0, 640, 360, W(SC(640, 384), NC, NC), 1, NULL);
	run("fcrop, more than 2.0x", 0, 1920, 1080, W(NS, NC, CR(0, 8, 640, 360)), 1, NULL);
	fits_ret = -EINVAL;
	run("window too small for a running channel", 1, 640, 360, W(NS, NC, CR(0, 8, 640, 360)), 1, NULL);
	run("no fcrop, not asked", 1, 640, 360, W(SC(640, 360), NC, NC), 0, W(SC(640, 360), NC, NC));
	fits_ret = 0;
	slow_w = 1920;
	run("no time to enlarge the window", 0, 1920, 1080, W(SC(1920, 1080), NC, CR(0, 0, 960, 540)), 1, NULL);
	slow_w = 0;
	/* channel 0 has a window: the other channels are cut from it */
	memcpy(ds0_attr, W(NS, NC, CR(640, 360, 1280, 720)), sizeof(ds0_attr));
	run("sub, same size", 1, 1280, 720, W(NS, NC, NC), 0, W(NS, NC, NC));
	run("sub, sensor size", 1, 2560, 1440, W(NS, NC, NC), 0, W(SC(2560, 1440), NC, NC));
	run("sub, crop outside the window", 1, 640, 352, W(NS, CR(900, 0, 640, 352), NC), 1, NULL);
	run("main without window again", 0, 2560, 1440, W(NS, NC, NC), 0, W(NS, NC, NC));
	t31_fcrop.en = 1; /* SetFrontCrop: tisp_channel_attr_set decides */
	run("sub, SetFrontCrop", 1, 2560, 1440, W(NS, NC, NC), 0, W(NS, NC, NC));
	if (!bad)
		printf("PASS t31 channel geometry\n");
	return bad != 0;
}
