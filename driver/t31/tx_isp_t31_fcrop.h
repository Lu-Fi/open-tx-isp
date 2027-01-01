/* SPDX-License-Identifier: GPL-2.0 */
#ifndef TX_ISP_T31_FCROP_H
#define TX_ISP_T31_FCROP_H

/*
 * T31 front crop decisions as plain functions (host test:
 * tests/tx_isp_t31_fcrop_test.c).  The vendor accepts every window and
 * lets the MSCA enlarge it (its T31 guide documents enlarging an image); the hardware stalls beyond 2.0x
 * per axis, so a window is accepted up to T31_FCROP_UPSCALE_MAX_PCT and
 * refused (-EINVAL) beyond that instead of hanging the SoC.
 */
#ifdef __KERNEL__
#include <linux/types.h>
#else
#include <stdbool.h>
#include <stdint.h>
typedef uint32_t u32;
typedef uint64_t u64;
#endif

/* Hard ceiling for fcrop_upscale_pct.  Garage T31X (10-12): 2.0x (100)
 * ran clean with main 1920x1080 + sub 640x360; 2.5x (150) was accepted and
 * hard-hung the SoC at once (hardware watchdog reset, no oops), so a larger
 * parameter value is clamped here, never trusted. */
#define T31_FCROP_UPSCALE_MAX_PCT 100U

/* Default of the parameter: the vendor does enlarge a window, and 2.0x is
 * the measured safe maximum, so that is what the driver allows unless the
 * parameter is lowered (0 = old behaviour, never upscale). */
#define T31_FCROP_UPSCALE_DEFAULT_PCT T31_FCROP_UPSCALE_MAX_PCT

/* window may feed an output of out pixels on one axis; upscale_pct = 0
 * never allows an upscale, values above T31_FCROP_UPSCALE_MAX_PCT count as
 * the maximum */
static inline bool t31_fcrop_axis_ok(u32 window, u32 out, u32 upscale_pct)
{
	if (upscale_pct > T31_FCROP_UPSCALE_MAX_PCT)
		upscale_pct = T31_FCROP_UPSCALE_MAX_PCT;
	return (u64)window * (100U + upscale_pct) >= (u64)out * 100U;
}

/* One channel against a window.  running: 0x9804 bits; reg: 0x9900 +
 * ch * 0x100 (w << 16 | h); cache_*: size cached by the last set-format.
 * A stopped channel or one without a known size never vetoes.  The size
 * checked is the larger of register and cache.  Returns true if the window
 * fits; out_w and out_h (if not NULL) report the size used. */
static inline bool t31_fcrop_chan_fits(u32 running, int ch, u32 reg,
				       u32 cache_w, u32 cache_h,
				       u32 win_w, u32 win_h, u32 upscale_pct,
				       u32 *out_w, u32 *out_h)
{
	u32 w = (reg >> 16) > cache_w ? (reg >> 16) : cache_w;
	u32 h = (reg & 0xffff) > cache_h ? (reg & 0xffff) : cache_h;

	if (out_w)
		*out_w = w;
	if (out_h)
		*out_h = h;
	if (!(running & (1U << ch)))
		return true;
	if (!w || !h)
		return true;
	return t31_fcrop_axis_ok(win_w, w, upscale_pct) &&
	       t31_fcrop_axis_ok(win_h, h, upscale_pct);
}

/* Channel set-format with an active crop window (win_w x win_h, the
 * channel-0 cache).  req_scaler: the caller's scaler flag (arg2[0]); with
 * a scaler its output out_w x out_h must fit the window, without one the
 * output is the window 1:1 and only the full-sensor size (isp_w x isp_h)
 * cannot be used.  Returns true if the format does not fit. */
static inline bool t31_fcrop_format_misfit(u32 req_scaler, u32 win_w, u32 win_h,
					   u32 isp_w, u32 isp_h,
					   u32 out_w, u32 out_h, u32 upscale_pct)
{
	if (!req_scaler)
		return isp_w > win_w || isp_h > win_h;
	return !t31_fcrop_axis_ok(win_w, out_w, upscale_pct) ||
	       !t31_fcrop_axis_ok(win_h, out_h, upscale_pct);
}

/* Time for an enlarged window.  The MSCA has to give out_h / win_h lines
 * while one line comes in, one pixel per ISP clock, and the channels share
 * it: the sum of w * h / win_h over the channels must stay below the ISP
 * clocks per sensor line, else it falls behind and stalls until the next
 * boot.  So 2.0x alone is not safe: at 200 MHz a 2560x1440 main stream at
 * 30 fps (1500 lines) has 4444 clocks per line and needs 5120.
 * w, h: scaler output per channel, 0 = off; clocks 0 = not known. */
static inline bool t31_fcrop_clock_ok(const u32 w[3], const u32 h[3],
				      u32 win_w, u32 win_h, u32 clocks)
{
	u64 pixels = 0;
	bool enlarge = false;
	int ch;

	for (ch = 0; ch < 3; ch++) {
		if (!w[ch] || !h[ch])
			continue;
		enlarge |= w[ch] > win_w || h[ch] > win_h;
		pixels += (u64)w[ch] * h[ch];
	}
	return !enlarge || !clocks || pixels < (u64)clocks * win_h;
}

/* ISP clocks per sensor line; fps as num << 16 | den; 0 = not known */
static inline u32 t31_fcrop_line_clocks(u32 isp_hz, u32 fps, u32 total_height)
{
	u32 num = fps >> 16, den = fps & 0xffff, lines;

	if (!num || !den || !total_height || total_height > 0xffff)
		return 0;
	lines = total_height * num / den;
	return lines ? isp_hz / lines : 0;
}

/* Last close: is there a crop window to drop? */
static inline bool t31_fcrop_release_needed(u32 en, u32 ds0_word8, u32 data_b2e04)
{
	return en || ds0_word8 || data_b2e04;
}

#endif
