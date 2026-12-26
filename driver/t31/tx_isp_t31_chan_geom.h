/* SPDX-License-Identifier: GPL-2.0 */
#ifndef TX_ISP_T31_CHAN_GEOM_H
#define TX_ISP_T31_CHAN_GEOM_H

#include "tx_isp_t31_fcrop.h"

/*
 * Channel attribute words (tisp_channel_attr_set):
 * 0..2 scaler on, w, h; 3..7 crop on, x, y, w, h; 8..12 front crop on, x, y, w, h.
 */
#define T31_GEOM_SCALER 0
#define T31_GEOM_CROP   3
#define T31_GEOM_FCROP  8

/*
 * A window in a frame of w x h pixels.  Off when it has no size or covers the
 * whole frame from 0,0 (some callers send the sensor size as the crop of a
 * scaled channel, openimp #528); -1 when it leaves the frame (stock 0x156cc, 0x157dc).
 */
static inline int t31_geom_window(u32 *win, u32 w, u32 h)
{
	bool on = win[0] && win[3] && win[4];

	if (on && !win[1] && !win[2] && win[3] >= w && win[4] >= h)
		on = false;
	if (!on) {
		win[0] = win[1] = win[2] = win[3] = win[4] = 0;
		return 0;
	}
	win[0] = 1;
	return win[1] > w || win[3] > w - win[1] ||
	       win[2] > h || win[4] > h - win[2] ? -1 : 0;
}

/*
 * SET_FORMAT: the front crop is cut from the input in_w x in_h, the scaler
 * works on that window, the crop is cut from the scaler output (without a
 * scaler: from the window).  pix_w x pix_h is the picture in the buffer; a
 * size that nothing explains is scaled (some libimp builds send only pix).
 * Returns 0, or -1 when a window leaves its frame, the output is larger than
 * the buffer or the front crop would be enlarged beyond the MSCA limit.
 */
static inline int t31_chan_geometry(u32 a[13], u32 pix_w, u32 pix_h,
				    u32 in_w, u32 in_h, u32 upscale_pct)
{
	u32 *sc = a + T31_GEOM_SCALER, *crop = a + T31_GEOM_CROP;
	u32 *fc = a + T31_GEOM_FCROP;
	u32 out_w, out_h;

	if (t31_geom_window(fc, in_w, in_h))
		return -1;
	if (fc[0]) {
		in_w = fc[3];
		in_h = fc[4];
	}
	if (!sc[0] || !sc[1] || !sc[2] || (sc[1] == in_w && sc[2] == in_h))
		sc[0] = sc[1] = sc[2] = 0;
	if (t31_geom_window(crop, sc[0] ? sc[1] : in_w, sc[0] ? sc[2] : in_h))
		return -1;
	if (!sc[0] && !crop[0] && (pix_w != in_w || pix_h != in_h)) {
		sc[0] = 1;
		sc[1] = pix_w;
		sc[2] = pix_h;
	}
	out_w = crop[0] ? crop[3] : sc[0] ? sc[1] : in_w;
	out_h = crop[0] ? crop[4] : sc[0] ? sc[2] : in_h;
	/* UV starts at pix_w * pix_h rounded up to 16 lines */
	if (out_w > pix_w || out_h > ((pix_h + 15) & ~15U))
		return -1;
	if (fc[0] && sc[0] && (!t31_fcrop_axis_ok(in_w, sc[1], upscale_pct) ||
			       !t31_fcrop_axis_ok(in_h, sc[2], upscale_pct)))
		return -1;
	return 0;
}

#endif
