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

#ifdef TX_ISP_T33
#include "tx_isp_t33_stats.h"
/*
 * T33 (openimp #1582): the live AWB frame (t33_awb_process_v, the vendor-layout tisp_t33_awb_long_alogrithm) reads the
 * flat zone records itself and never fills the T32 zone tables: they are parked and stay 0, so t32_awb_dn_vis saw no
 * zone at all (dn_vis_zones 0, dn_vis_empty = every frame).  The figure takes the records of the frame's bank and
 * uses the parked group-0 tables as its scratch (nothing else reads them on T33).  sel = dn_vis: 1 the white quads
 * (the T32 group 0 input), 2 the sums of all quads (colour the white test drops stays in).  A bank whose closing tag
 * differs from its head (the vendor drops it too) and a grid over 32 x 32 are skipped.  Device .122 (cv2005, 15 x 15
 * zones of 64 x 36 quads, lamps 3000 K 88 %): 215 / 219 valid zones, figure 142 (white) / 291 (all quads).
 */
/* the zone arrays from the bank: sel 2 the unweighted sums, else the weighted ones (what the algorithm fills in) */
static inline void t33_awb_dn_vis_fill(struct t32_awb_state *st, const u8 *bank, u32 rows, u32 cols, unsigned int sel)
{
	struct t33_awb_zone zn;
	u32 r, c;

	for (r = 0; r < rows; r++) {
		for (c = 0; c < cols; c++) {
			u32 z = r * 32 + c;

			t33_awb_zone_get(bank, cols, r, c, &zn);
			if (sel == 2) {
				st->g0_n_r[z] = zn.r;
				st->g0_den[z] = zn.g;
				st->g0_n_b[z] = zn.b;
				st->g0_w[z] = zn.n;
			} else {
				st->g0_n_r[z] = zn.wr;
				st->g0_den[z] = zn.wg;
				st->g0_n_b[z] = zn.wb;
				st->g0_w[z] = zn.wn;
			}
		}
		for (; c < 32; c++)
			st->g0_w[r * 32 + c] = 0;
	}
}

static inline void t33_awb_dn_vis(struct t32_awb *a, const u8 *bank, unsigned int sel)
{
	struct t32_awb_state *st = a->st;
	u32 rows = a->par->zones_h, cols = a->par->zones_w, th;

	if (!rows || !cols || rows > T33_AWB_GRID_MAX || cols > T33_AWB_GRID_MAX)
		return;
	if (t33_st_le16(bank) != t33_st_le16(bank + t33_awb_tag_off(rows, cols)))
		return;
	t33_awb_dn_vis_fill(st, bank, rows, cols, sel);
	/* a zone counts with more quads than the vendor's own zone test asks for (par word 4, t33_awbL_long "lim < wn")
	 * and than 1 / 16 of the zone (lg_dim_a x lg_dim_b quads): a dark frame's few noise quads are no colour */
	th = ((a->par->lg_dim_a * a->par->lg_dim_b) & 0xffff) >> 4;
	if (th < a->par->sat_thr)
		th = a->par->sat_thr;
	tx_isp_dn_vis_mod_frame(st->g0_n_r, st->g0_den, st->g0_n_b, st->g0_w, th, rows * 32);
	if (sel == 2)	/* the tuning getters read these arrays (openimp #2185) */
		t33_awb_dn_vis_fill(st, bank, rows, cols, 1);
}
#endif

#endif
