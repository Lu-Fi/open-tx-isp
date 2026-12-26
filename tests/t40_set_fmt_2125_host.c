/* SPDX-License-Identifier: GPL-2.0 */
/* check_t40_set_fmt_2125.sh (openimp #2125): the real check + normalise bodies against stock frame_channel_vidioc_set_fmt 0xe404. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#define ALIGN(x, a) (((x) + (a) - 1) & ~((a) - 1))
#define isp_printf(...) (prints++)
static int prints;
static uint32_t regtrace_framechan_default_width(int c) { (void)c; return 1920; }
static uint32_t regtrace_framechan_default_height(int c) { (void)c; return 1080; }
static uint32_t regtrace_framechan_import_pixfmt(uint32_t f) { return f; }
static bool regtrace_framechan_is_nv12_pixfmt(uint32_t f) { return f == 0x3231564e; }
#include BODY_INC

int main(void)
{
	uint32_t t, f, c;

	for (t = 0; t < 4; t++)
		for (f = 0; f < 10; f++)
			for (c = 0; c < 12; c++) {
				struct regtrace_frame_image_format m = { .type = t };
				long r, want = t == 1 && (f == 0 || f == 4) && c == 8 ? 0 : -EINVAL;

				m.pix.width = 1920; m.pix.height = 1080; m.pix.pixelformat = 0x3231564e;
				m.pix.field = f; m.pix.colorspace = c;
				prints = 0;
				r = regtrace_framechan_check_format(&m);
				if (r != want || prints != !!want) { printf("FAIL type %u field %u cs %u: %ld\n", t, f, c, r); return 1; }
				if (r)
					continue;
				regtrace_normalize_frame_format(&m, 0);	/* what the application reads back is accepted again */
				if (m.pix.field != 4 || m.pix.colorspace != 8 || regtrace_framechan_check_format(&m)) { printf("FAIL read back\n"); return 1; }
			}
	{
		struct regtrace_frame_image_format m = { 0 };	/* GET_FMT before any SET_FMT */

		regtrace_normalize_frame_format(&m, 0);
		if (regtrace_framechan_check_format(&m)) { printf("FAIL default format\n"); return 1; }
	}
	return 0;
}
