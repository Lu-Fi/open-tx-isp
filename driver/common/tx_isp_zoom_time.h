/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Time for an enlarged window in the scaler (MSCA) of T32, T33 and T41 (openimp #2716).
 *
 * For every output line the scaler reads one whole sensor line, whatever the width of the window.  An enlarged
 * window needs out_h / win_h output lines while one sensor line comes in; without that time the scaler stops
 * (T32: until the module is loaded again).  Measured 2027-01-01, smallest window height that runs / first that stops:
 *   T32 gc4653 2560x1440, 45000 lines/s   1920x1080: isp 250 MHz 315 / 308, 200 MHz 364 / 360, 167 MHz 440 / 420,
 *                                         isps 250 MHz (else 500) 540 / 480; 1280x720 202 / 198, 640x360 94 / 92,
 *                                         2560x1440 420 / 410
 *   T33 cv2005 1920x1080, 39600 lines/s   1920x1080: isp 325 MHz 260 / 250, 217 MHz 400 / 380; 1280x720 170 / 160
 *   T41 sc5336 2880x1620, 54000 lines/s   1920x1080: isps 368 MHz 590 / 580, 276 MHz 740 / 700 (isp 216 - 360 MHz:
 *                                         no change); 1280x720 368 / 360, 640x360 164 / 156
 * T32, T33: the outputs do not take time from each other (two outputs at their limits run).  T41: two enlarged outputs
 * do: 1920x1080 from 620 lines runs with 640x360 from 210, not from 200; with 1280x720 from 480, not from 440; 760 lines
 * and 174 stop.  The needs of all outputs may fill 7/4 of a sensor line.  The window width and a frame rate made with more lines do not matter.  The clock counts below lie 1 - 10 % above the measured need (25 % for 320x240).
 */
#ifndef TX_ISP_ZOOM_TIME_H
#define TX_ISP_ZOOM_TIME_H

/* ns per output line: clocks at mhz; 0 = clock not known */
static inline unsigned int tx_isp_zoom_ns(unsigned int clocks, unsigned int mhz)
{
	return mhz ? clocks * 1000U / mhz : 0;
}

/* isp / isps: clock rates in MHz */
static inline unsigned int tx_isp_zoom_need_t32(unsigned int in_w, unsigned int isp, unsigned int isps)
{
	unsigned int a = tx_isp_zoom_ns(in_w / 2 + 400, isp), b = tx_isp_zoom_ns(in_w + 280, isps);

	return a > b ? a : b;
}

static inline unsigned int tx_isp_zoom_need_t33(unsigned int in_w, unsigned int isp)
{
	return tx_isp_zoom_ns(in_w + 120, isp);
}

static inline unsigned int tx_isp_zoom_need_t41(unsigned int in_w, unsigned int out_w, unsigned int isps)
{
	return tx_isp_zoom_ns(in_w + out_w / 2 + 60, isps);
}

/* ns per sensor line; fps: num << 16 | den, vts: lines of a frame; 0 = not known */
static inline unsigned int tx_isp_zoom_line_ns(unsigned int fps, unsigned int vts)
{
	unsigned int num = fps >> 16, den = fps & 0xffff, lines;

	if (!num || !den || !vts || vts > 0xffff)
		return 0;
	lines = num * vts / den;
	return lines ? 1000000000U / lines : 0;
}

/* need / line: ns from above.  1 = the scaler keeps up, or something is not known */
static inline int tx_isp_zoom_time_ok(unsigned int out_h, unsigned int win_h, unsigned int need, unsigned int line)
{
	if (out_h <= win_h || !win_h || !need || !line)
		return 1;
	return (unsigned long long)out_h * need <= (unsigned long long)win_h * line;
}

#endif
