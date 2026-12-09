/* SPDX-License-Identifier: GPL-2.0 */
/*
 * openimp #1307 oimp_dn_plus on the Apical SoCs (T10 / T20 / T30): the AWB zone record has no R / G / B sums, only the
 * zone ratios x = R/G and y = B/G (Q8, 256 = 1.0, the stock "mesh" inputs) and the zone population.  The figure core
 * (tx_isp_dn_vis.h) takes sums, so a zone is turned into sums of constant green: g = pop * 128 (mean 128, inside the
 * default floor / ceiling), r = g * x / 256, b = g * y / 256.  The luma weight of a zone is therefore equal for every
 * valid zone (the record carries no luma): the figure is the plain mean over the zones the stock AWB would use
 * (population above the stock threshold 0x100, tx_isp_dn_vis_mod_frame raises min_pix to it).
 */
#ifndef TX_ISP_DN_VIS_APICAL_H
#define TX_ISP_DN_VIS_APICAL_H
#include "tx_isp_dn_vis_mod.h"

#define TX_ISP_DN_VIS_APICAL_ZONES	225U
#define TX_ISP_DN_VIS_APICAL_POP_TH	0x100U	/* stock AWB: population <= 0x100 is skipped */

struct tx_isp_dn_vis_apical {
	unsigned int r[TX_ISP_DN_VIS_APICAL_ZONES], g[TX_ISP_DN_VIS_APICAL_ZONES];
	unsigned int b[TX_ISP_DN_VIS_APICAL_ZONES], p[TX_ISP_DN_VIS_APICAL_ZONES];
};

/* zone i of the frame: ratios x = R/G, y = B/G (Q8), population pop; x or y 0 = no ratio (zone dropped) */
static inline void tx_isp_dn_vis_apical_zone(struct tx_isp_dn_vis_apical *a, unsigned int i, unsigned int x,
					     unsigned int y, unsigned int pop)
{
	if (i >= TX_ISP_DN_VIS_APICAL_ZONES)
		return;
	if (pop > 0xffffU)
		pop = 0xffffU;
	if (!x || !y)
		pop = 0;
	a->p[i] = pop;
	a->g[i] = pop << 7;
	a->r[i] = (unsigned int)(((unsigned long long)a->g[i] * x) >> 8);
	a->b[i] = (unsigned int)(((unsigned long long)a->g[i] * y) >> 8);
}

static inline void tx_isp_dn_vis_apical_frame(const struct tx_isp_dn_vis_apical *a, unsigned int n)
{
	if (n > TX_ISP_DN_VIS_APICAL_ZONES)
		n = TX_ISP_DN_VIS_APICAL_ZONES;
	tx_isp_dn_vis_mod_frame(a->r, a->g, a->b, a->p, TX_ISP_DN_VIS_APICAL_POP_TH, n);
}

#endif
