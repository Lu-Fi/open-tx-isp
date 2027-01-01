/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Window check of the auto zoom request of T32 / T33 (IMPISPAutoZoom: 5 x 3 words, enable / left / top / width /
 * height of the three outputs).  Stock programs whatever it gets; T40 and T41 check the same way.  An empty window or
 * one outside the sensor picture is refused, the whole request then.  w / h 0: the sensor size is not known yet.
 */
#ifndef TX_ISP_T32_ZOOMCHK_H
#define TX_ISP_T32_ZOOMCHK_H

static inline int t32_zoom_ok(const void *buf, unsigned int w, unsigned int h)
{
	const unsigned int *z = buf;
	unsigned int n;

	for (n = 0; n < 3; n++) {
		unsigned int x = z[3 + n], y = z[6 + n], zw = z[9 + n], zh = z[12 + n];

		if (z[n] != 1)
			continue;
		if (!zw || !zh || (x | y | zw | zh) > 0xffff)	/* 16 bit fields */
			return 0;
		if (w && h && (x + zw > w || y + zh > h))
			return 0;
	}
	return 1;
}

#endif
