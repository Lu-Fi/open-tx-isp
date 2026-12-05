/* SPDX-License-Identifier: MIT */
/*
 * oimp_awb_plus on the Apical SoCs (T10 / T20 / T30; openimp #1133, OIMP Plus, beyond vendor, every switch default 0).
 *
 * The Apical AWB (awb_mesh_NBP_func.c.o awb_calc_avg_weighted_gr_gb_mesh; lifted in driver/t20/tx_isp_t20_firmware.c
 * and driver/t30/tx_isp_t30_recovered.c) works on 225 zone points in the "mesh" domain: m = 0xffff / (zone ratio
 * after the current WB gains, 0x100 = 1.0), so a zone that is grey at the current white balance has m = 0x100.
 *
 * awb_gw_fallback (item C2 of the AWB study, as T31 / T41): a frame without any mesh-weighted zone takes the vendor
 * calibrated point (table 224 / 228) or 256 / 256 (tx_isp_awb_hold.h).  Bit 0 = gray world instead: the mean zone
 * point over every zone with a valid ratio, zones inside the calibrated axis window weighted 4x, all others 1x (the
 * T41 / T32 Tiziano_Awb_Ct_Detect_GrayWorld first pass, driver/common/tx_isp_awb_grayworld.h, here in integer form
 * on the mesh points; host test tests/awb_apical_host.c compares it with tx_isp_awb_gw_mean).  Bit 1 = hold the
 * last good point (same as awb_hold_last = 1); 3 = gray world, and hold when the gray world has no zone either
 * (the T32 order: gray world, then keep the last result).
 *
 * awb_sat_weight (item C): the weight of every counted zone is scaled by the T32 tisp_awb_sat_weight leaf
 * (tx_isp_awb_satw_zone, 1 = min / max, 2 = min / mean of R', G', B'), computed on the zone ratios at the current
 * gains (p = 0xffff / m_rg, q = 0xffff / m_bg, G = 0x100), so saturated colours pull the white point less.  The
 * weighted mean is scale-invariant, so the T41 normalisation by the frame maximum is not needed (factor <= 0x100).
 * Switch 0: the helpers return the vendor weight / do nothing (byte-identical results).
 */
#ifndef TX_ISP_AWB_APICAL_H
#define TX_ISP_AWB_APICAL_H

#include "tx_isp_awb_satw.h"

struct tx_isp_awb_apical_gw {
	unsigned int sum_r, sum_b, sum_w;	/* per frame */
	unsigned int used;			/* frames that took the gray-world point (counter) */
	unsigned int failed;			/* gray world without any zone (counter) */
};

/* awb_sat_weight: scaled zone weight (vendor weight for mode 0 or a zone without ratio) */
static inline unsigned int tx_isp_awb_apical_satw(unsigned int mode, unsigned int weight, unsigned int m_rg,
						  unsigned int m_bg)
{
	static const unsigned int unit[2] = { 0x100, 0x100 };
	unsigned int s;

	if (!mode || !weight || !m_rg || !m_bg)
		return weight;
	/* back to the ratio at the current gains, rounded (m = 0x100 -> 0x100) */
	s = tx_isp_awb_satw_zone(mode, 8, 0, (0xffffU + m_rg / 2) / m_rg, (0xffffU + m_bg / 2) / m_bg, 0x100, 1, unit);
	if (s > 0x100)
		s = 0x100;
	s = weight > 0xffffffU ? (weight >> 8) * s : (weight * s + 0x80) >> 8;
	return s ? s : 1;	/* a counted zone stays counted */
}

static inline void tx_isp_awb_apical_gw_begin(struct tx_isp_awb_apical_gw *g)
{
	g->sum_r = g->sum_b = g->sum_w = 0;
}

/* one zone with a valid ratio; inwin = inside the calibrated axis window (4x as the T41 gray world) */
static inline void tx_isp_awb_apical_gw_zone(struct tx_isp_awb_apical_gw *g, unsigned int m_rg, unsigned int m_bg,
					     int inwin)
{
	unsigned int w = inwin ? 4 : 1;

	if (!m_rg || !m_bg || m_rg > 0xffff || m_bg > 0xffff)
		return;
	g->sum_r += w * m_rg;
	g->sum_b += w * m_bg;
	g->sum_w += w;
}

/*
 * End of a frame without mesh weight.  mode = awb_gw_fallback.  Returns 1 and writes *rg / *bg (mesh domain) when the
 * gray world produced the point, 0 when the caller keeps its own (vendor or hold) point.
 */
static inline int tx_isp_awb_apical_gw_point(unsigned int mode, struct tx_isp_awb_apical_gw *g, unsigned int *rg,
					     unsigned int *bg)
{
	if (!(mode & 1))
		return 0;
	if (!g->sum_w) {
		g->failed++;
		return 0;
	}
	*rg = (g->sum_r + g->sum_w / 2) / g->sum_w;
	*bg = (g->sum_b + g->sum_w / 2) / g->sum_w;
	g->used++;
	return 1;
}

#endif
