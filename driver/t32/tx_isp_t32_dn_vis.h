/* SPDX-License-Identifier: GPL-2.0 */
/*
 * openimp #1307 oimp_dn_plus on T32 / T33 (beyond vendor, default off, figure only): the visible-light figure
 * (common/tx_isp_dn_vis_mod.h) on the AWB group-0 zone tables the vendor long algorithm starts from
 * (tisp_awb_long_alogrithm phase 1, tx_isp_t32_awblong.h t32_awb_lg_zones: g0_n_r / g0_den / g0_n_b are the R / G / B
 * sums, g0_w the zone pixel count, z = row * 32 + col).  T32: group 0 of t32_awb_get_statistics; T33: the white quads
 * (t33_awb_load).  The tables are read-only here; zones outside the grid stay 0 (count 0 = dropped).
 */
#ifndef TX_ISP_T32_DN_VIS_H
#define TX_ISP_T32_DN_VIS_H
#include "../common/tx_isp_dn_vis_mod.h"
#include "tx_isp_t32_awb.h"

static inline void t32_awb_dn_vis(const struct t32_awb *a)
{
	u32 rows = a->par->zones_h;

	if (!rows)
		return;
	if (rows > 32)
		rows = 32;
	tx_isp_dn_vis_mod_frame(a->st->g0_n_r, a->st->g0_den, a->st->g0_n_b, a->st->g0_w, 0, rows * 32);
}

#endif
