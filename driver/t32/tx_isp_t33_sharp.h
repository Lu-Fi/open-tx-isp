/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) sharpness: tisp_set_sharpness (vendor tx-isp-t33.ko 0x108cf8; callers tx_isp_core_ops_s_ctrl,
 * tisp_api_param_array_set), openimp #707.
 *
 * - tisp_dmsc_sharpness_set (0x66fd8, t33_dmsc_sharpness_set in tx_isp_t33_i9N.h);
 * - the YSP strength tables: 32 tables of 11 gain points at section bytes 0x454 + 11 n of the working section
 *   (yspInfo word 543) are rebuilt from the bin copy ysp_paramsP: level <= 128 scales a point by level / 128,
 *   above 128 it moves the point towards 255 by (level - 128) / 128; ysp_ratio keeps the level;
 * - then tisp_ysp_bin_data_refresh, the gain interpolation at the stored gain (word 544, signed 16.16 split),
 *   tisp_ysp_reg_data_refresh and, with list 14 not busy, the 91 YSP register stores of the vendor
 *   (t33_ysp_prog_wr, tx_isp_t33_yspprog.h), the MDNS decode stores, the 0x11010 trigger and refresh
 *   flag 1 (busy: flag 2).
 * Before: t32_tx_os_tisp_set_sharpness was a stub on T33 (the level was only stored).
 */
#ifndef TX_ISP_T33_SHARP_H
#define TX_ISP_T33_SHARP_H

#include "tx_isp_t33_i9M.h"

#ifndef T33_SHARP_GLUE
extern u8 *ysp_paramsP[4];
extern u32 ysp_ratio;
extern void tisp_dmsc_sharpness_set(u32 ch, u32 level);
#endif

#define T33_SHARP_TABS		32
#define T33_SHARP_POINTS	11
#define T33_SHARP_BASE		0x454

/* tisp_set_sharpness */
static inline void t33_set_sharpness(u32 ch, u32 level)
{
	u32 l = level & 0xff, c, *v, gain, i, f;
	int d = (int)l - 128;
	const u8 *o, *sec;
	u8 *w;
	unsigned int k, n;

	tisp_dmsc_sharpness_set(ch, l);
	w = (u8 *)(unsigned long)yspInfo[ch][2172 / 4];
	ysp_ratio = l;
	for (k = 0; k < T33_SHARP_POINTS; k++) {
		o = ysp_paramsP[ch] + k;
		for (n = 0; n < T33_SHARP_TABS; n++) {
			u32 p = T33_SHARP_BASE + n * T33_SHARP_POINTS;

			w[p + k] = l <= 128 ? (u8)((o[p] * l) >> 7) : (u8)(o[p] + (u8)(((int)(255 - o[p]) * d) >> 7));
		}
	}
	c = ch & 0xff;
	tisp_ysp_bin_data_refresh(c);
	v = yspInfo[c];
	sec = (const u8 *)(unsigned long)v[2172 / 4];
	gain = v[2176 / 4];
	i = (u32)((int)gain >> 16);
	f = gain & 0xffff;
	for (k = 0; k < ARRAY_SIZE(t33_ysp_intp); k++)
		v[t33_ysp_intp[k].word] = t33_ysp_intp[k].bits == 8 ?
			tisp_simple_intp_uint8_t(i, f, sec + t33_ysp_intp[k].off) :
			tisp_simple_intp_uint16_t(i, f, sec + t33_ysp_intp[k].off);
	tisp_ysp_reg_data_refresh(c);
	if (tisp_rcfg_get_dma_state(14)) {
		tispYspRefresh = 2;
		return;
	}
	t33_ysp_prog_wr(c);
	tispYspRefresh = 1;
}

#endif /* TX_ISP_T33_SHARP_H */
