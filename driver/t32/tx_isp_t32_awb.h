/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T32 AWB per-frame algorithm (vendor tisp_awb_* in the ISP core, 0x3c514 ..
 * 0x3ed34).  This header holds the AWB context the vendor keeps per channel
 * (data symbol e16b4, one pointer per channel) and the per-frame leaves ported
 * from it, one by one:
 *
 *   t32_awb_set_gain        tisp_awb_set_gain 0x3c514 (with tisp_awb_gain_reg
 *                           0x3c4e0 and the fixed point helper fix_point_mult2_32
 *                           0x1db58)
 *   t32_awb_sat_weight      tisp_awb_sat_weight 0x3d6f4
 *   t32_awb_long_par_update tisp_awb_long_par_update 0x3d158
 *   t32_awb_spec_calculate  tisp_awb_spec_calculate 0x3e5e4
 *
 * Every leaf is checked against the vendor flow (Matt Davis' recovered C, PR #15)
 * by its own oracle in tests/t32_oracle (t32_awbg_oracle for set_gain).
 *
 * The vendor addresses the context through raw offsets (s0 + 3064, s1 + 29792,
 * s2 + 4282, ...).  Here the same memory is described field by field.  Only the
 * fields the ported functions use are named, from how they are used; every field
 * carries its byte offset (decimal, as in the disassembly) and a compile time
 * check.  Unnamed bytes are padding.
 *
 * Context of channel ch (32 bytes, kmalloc'ed by tisp_awb_init):
 *   +0  par   the AWB tuning section copy (dd0a4[ch] + 3392, IQ bin section 2)
 *   +4  st    run state, 0x1d48c bytes, zeroed at init
 *   +8  mode  28 byte block of the mode table (tisp_awb_set_mode)
 *   +12 hw    4292 byte shadow of the values handed to the AWB hardware
 */
#ifndef TX_ISP_T32_AWB_H
#define TX_ISP_T32_AWB_H

#include "tx_isp_t32_stats.h"

#ifndef offsetof
#define offsetof(t, m) __builtin_offsetof(t, m)
#endif

/* A field of type 'decl' at byte offset 'off' inside a union with a raw byte image */
#define T32_AWB_AT(off, decl) struct { u8 pad_##off[off]; decl; }
/* a run state member: T32 offset, placed at T32_AWB_SO(off) (T33 vendor layout) */
#define T32_AWB_ATS(off, decl) struct { u8 pad_##off[T32_AWB_SO(off)]; decl; }

/* IQ section 2, the vendor's "par" (offsets in the section) */
struct t32_awb_par {
	union {
		u8 raw[6740];
		T32_AWB_AT(4, u32 sat_thr);		/* zones above this reference value are weighted */
		T32_AWB_AT(32, u32 ev_lo);		/* exposure range of the inner weights */
		T32_AWB_AT(36, u32 ev_hi);
		T32_AWB_AT(24, u32 wb_r);	/* measured red balance, scaled by cal_r */
		T32_AWB_AT(28, u32 wb_b);	/* measured blue balance, scaled by cal_b */
		T32_AWB_AT(44, u32 ct);		/* current colour temperature */
		T32_AWB_AT(48, u32 ct_last);		/* copy of ct made by long_par_update */
		T32_AWB_AT(52, u32 cal_r);
		T32_AWB_AT(56, u32 cal_b);
		T32_AWB_AT(60, u32 ct_axis_r[15]);	/* colour temperature grid: red axis (x of the r/g ratio) */
		T32_AWB_AT(120, u32 ct_axis_b[15]);	/* ... blue axis */
		T32_AWB_AT(2164, u32 ct_grid[15][15]);	/* 1e6 / ct at the grid points, row = blue */
		T32_AWB_AT(3448, u16 gw_en[4]);		/* gray world modes 0, 1 enable; [2]: refine pass */
		T32_AWB_AT(5714, u8 zone_flag[1024]);	/* per zone weight, 32 per row */
		T32_AWB_AT(180, u32 ev_set[3][4]);	/* four-value sets for low, mid, high exposure */
		T32_AWB_AT(228, u32 out_id);		/* weight id / weight outside [ev_lo, ev_hi) */
		T32_AWB_AT(232, u32 out_w);		/* (the weight is scaled by out_shift) */
		T32_AWB_AT(236, u32 in_id);		/* ... and inside */
		T32_AWB_AT(240, u32 in_w);
		T32_AWB_AT(5702, u8 sel_a);
		T32_AWB_AT(5703, u8 sel_b);
		T32_AWB_AT(324, u32 spec_ctl);		/* spec_calculate: register word of the current sample */
		T32_AWB_AT(344, u32 spec_slot_ctl[5]);	/* ... and of the five stored samples */
		T32_AWB_AT(3460, u16 spec_r[10]);	/* ratios: [0] current, [5..9] stored samples */
		T32_AWB_AT(3480, u16 spec_b[10]);
		T32_AWB_AT(5704, u8 spec_en);		/* sample enable; 1: use the raw values */
		T32_AWB_AT(5709, u8 spec_slot_en[5]);	/* stored sample used / valid */
		T32_AWB_AT(3064, u32 hot_off[2]);	/* gain offsets (r, b) for ct >= ct_hi */
		T32_AWB_AT(3072, u32 mid_off[2]);	/* ... for ct_lo < ct < ct_hi */
		T32_AWB_AT(3080, u32 cold_off[2]);	/* ... for ct <= ct_lo */
		T32_AWB_AT(3088, u32 ct_lo);
		T32_AWB_AT(3092, u32 ct_hi);
		T32_AWB_AT(5682, u8 ctd_wsel);		/* ct_detect: weight formula of a rectangle, 1 .. 4 (t32_awb_ct_detect_rects) */
		T32_AWB_AT(5684, u16 ctd_spread);	/* ct_detect result: 1 when the taken rectangles span 2 or more places */
		T32_AWB_AT(5696, u16 ctd_w3_en);	/* ct_detect: 0 = every count share weight w3 is 1.0 */
		T32_AWB_AT(5698, u16 ctd_w2_en);	/* ct_detect: 0 = every limit weight w2 is 1.0 */
		T32_AWB_AT(5700, u16 ctd_ctb_en);	/* ct_detect: 1 = blend the limits towards 1.0 by ct_b */
		T32_AWB_AT(5686, u16 cl_mix);		/* ct_detect: weight (of 256) of the merged point's own count against the zone weighted one */
		T32_AWB_AT(304, u32 zr2);		/* ct_detect: squared radius within which a zone counts for a merged point */
		T32_AWB_AT(300, u32 cl_r2);		/* ct_detect: squared radius within which candidate points merge */
		T32_AWB_AT(296, u32 cand_r2);		/* ct_detect: squared radius (in axis units) of a point's zone cloud */
		T32_AWB_AT(308, u32 cand_tol);		/* ... a point has converged when the mean moved by at most this */
		T32_AWB_AT(312, u32 cand_iter);		/* ... passes allowed per point */
		T32_AWB_AT(244, u8 var_en);		/* ct_detect: 1 = weight the zones down by their distance from the weighted mean */
		T32_AWB_AT(248, u32 var_hi);		/* ... normalised distance (<< 6) from which a zone gets weight 0 ... */
		T32_AWB_AT(252, u32 var_lo);		/* ... below which it keeps its weight */
		T32_AWB_AT(316, u32 lim_en);		/* ct_detect: low 16 bits 1 = take the ct limit rectangles ct_lim / ct_lim2 into account */
		T32_AWB_AT(5166, u16 ct_lim2[20]);	/* ... second half of the rectangles (same layout as ct_lim) */
		T32_AWB_AT(292, u32 cand_mode);	/* ct_detect: 1 = candidate points from the 12 fullest cells */
		T32_AWB_AT(5126, u16 ct_lim[20]);	/* ct_detect: 10 entries of (value, unused), those before the first zero count */
		T32_AWB_AT(3186, u16 zones_h);		/* statistics zone grid: rows ... */
		T32_AWB_AT(3190, u16 zones_w);		/* ... and columns (32 per row in the tables) */
		T32_AWB_AT(3306, u16 fp_shift);		/* fixed point shift of the calibration product */
		T32_AWB_AT(3308, u16 out_shift);	/* shift between the product and the gain */
		T32_AWB_AT(3438, u16 sat_mode);		/* 1: weight by the larger zone value, else by the mean */
		T32_AWB_AT(8, u32 lg_cnt_a);		/* long algorithm: 1 while a gain transition runs, 0 = settled (no transition), ... */
		T32_AWB_AT(12, u32 lg_cnt_b);		/* ... steps of the transition (1 at its start, + 1 per step; 0 again on the next settled frame) */
		T32_AWB_AT(16, u32 lg_gr);		/* ... current red / blue gain, ... */
		T32_AWB_AT(20, u32 lg_gb);
		T32_AWB_AT(3290, u16 lg_dim_a);	/* long algorithm: with lg_dim_b the divisor of the zone shares (taken & 0xffff) */
		T32_AWB_AT(3292, u16 lg_dim_b);
		T32_AWB_AT(3310, u16 lg_win);		/* long algorithm: length of the smoothing window over the last 15 detections */
		T32_AWB_AT(3312, u16 lg_restart);	/* ... in a transition (lg_cnt_a != 0): gain change above which it restarts with the new gains */
		T32_AWB_AT(3314, u16 lg_small);	/* ... settled (lg_cnt_a == 0): gain change up to which it stays settled, above it a transition starts */
		T32_AWB_AT(3316, u16 lg_still);	/* ... change of the zone averages below which the picture counts as still */
	};
};

/* Run state (vendor ctx +4) */
struct t32_awb_state {
	union {
		u8 raw[0x1d48c];
		T32_AWB_ATS(0, u32 zstat[2][2][1024]);	/* zone statistics [mode][r, b][row * 32 + col] */
		T32_AWB_ATS(16384, u32 zw_raw[1024]);	/* ct_detect input: per zone value, normalised to zw_norm */
		T32_AWB_ATS(24576, u32 zt2[1024]);	/* ct_detect: second per zone table (weights the gw_map entries in phase 3) */
		T32_AWB_ATS(91204, u32 zdist[1024]);	/* ct_detect: squared distance of each zone's r, b from the weighted mean */
		T32_AWB_ATS(95300, u32 zwt3[1024]);	/* ct_detect: gw_map weight reduced by that distance */
		T32_AWB_ATS(99396, u32 zw_norm[1024]);
		T32_AWB_ATS(29800, u32 zs2[2][1024]);	/* ct_detect: second per zone statistics r, b for the limit rectangles */
		T32_AWB_ATS(103492, u32 zlim[1024]);	/* ct_detect: rectangle of each zone (nlim = none, kept between frames) */
		T32_AWB_ATS(79228, u32 cell_r[196]);	/* ct_detect: per cell of the 14 x 14 ct grid, sum of the zones' r, */
		T32_AWB_ATS(80012, u32 cell_b[196]);	/* ... of their b */
		T32_AWB_ATS(80796, u16 cell_n[196]);	/* ... and their count */
		T32_AWB_ATS(81188, u32 top_x[12]);	/* ct_detect: the 12 fullest cells of the ct grid: column, ... */
		T32_AWB_ATS(81236, u32 top_y[12]);	/* ... row, ... */
		T32_AWB_ATS(81284, u32 top_n[12]);	/* ... count (kept between frames) */
		T32_AWB_ATS(81332, u32 pt_r[60]);	/* five (r, b) points per cell: corners and centre */
		T32_AWB_ATS(81572, u32 pt_b[60]);
		T32_AWB_ATS(82052, u32 cl_x[60]);	/* ct_detect: merged candidate points (clusters), kept between frames: r, ... */
		T32_AWB_ATS(82292, u32 cl_y[60]);	/* ... b, ... */
		T32_AWB_ATS(82772, u32 cl_w[60]);	/* ... weights of the zones around it */
		T32_AWB_ATS(82532, u32 cl_n[60]);	/* ... weight (0 once taken; later the number of zones around it, then its weight) */
		T32_AWB_ATS(81812, u32 pt_n[60]);	/* zones near each point at its last refinement pass */
		T32_AWB_ATS(37992, u16 lim_a[7]);	/* ct_detect: 3 + 4 entries, copied to its working set */
		T32_AWB_ATS(38012, u16 lim_b[7]);
		T32_AWB_ATS(28672, u32 out_id);		/* copies of the four par values, out_w / in_w scaled */
		T32_AWB_ATS(28676, u32 out_w);
		T32_AWB_ATS(28680, u32 in_id);
		T32_AWB_ATS(28684, u32 in_w);
		T32_AWB_ATS(28688, u8 sel_a);
		T32_AWB_ATS(28689, u8 sel_b);
		T32_AWB_ATS(28706, u8 spec_run);		/* sampling active */
		T32_AWB_ATS(28707, u8 spec_cnt);		/* frames sampled, saturates at 2 */
		T32_AWB_ATS(28708, u8 spec_flags[10]);	/* copy of par 5704..5713 */
		T32_AWB_ATS(28718, u16 spec_r0);		/* calibrated current ratios */
		T32_AWB_ATS(28738, u16 spec_b0);
		T32_AWB_ATS(28728, u16 spec_rs[5]);	/* calibrated stored ratios */
		T32_AWB_ATS(28748, u16 spec_bs[5]);
		T32_AWB_ATS(119944, int spec_ring);	/* last stored sample slot */
		T32_AWB_ATS(28764, u16 gw_tab[514]);	/* gray world: class by squared distance */
		T32_AWB_ATS(87108, u32 gw_map[1024]);	/* gray world: zone class weights, 32 per row */
		T32_AWB_ATS(28760, u32 last_ct);		/* ct of the last offset selection */
		T32_AWB_ATS(38032, u32 vec[4]);		/* long_par_update: blended four-value set */
		T32_AWB_ATS(38048, u32 pair[2]);		/* ... and (id, weight) */
		T32_AWB_ATS(29792, u32 off_r);		/* selected gain offsets */
		T32_AWB_ATS(29796, u32 off_b);
		T32_AWB_ATS(107588, u32 ev);		/* exposure measure of the algorithm */
		T32_AWB_ATS(107596, u8 update);		/* force the offset selection, cleared by set_gain */
		T32_AWB_ATS(107597, u8 frz);		/* freeze: no register writes */
		T32_AWB_ATS(107598, u8 mode);		/* 0 auto, 1..8 fixed ct table, 9 scaled, 10 api ct */
		T32_AWB_ATS(107600, u32 man_ct);		/* ct of the fixed modes */
		T32_AWB_ATS(107604, u16 man_r);		/* red / blue gain of the fixed modes */
		T32_AWB_ATS(107606, u16 man_b);
		T32_AWB_ATS(107620, u16 hist[4]);	/* last two (r, b) pairs, newest first */
		T32_AWB_ATS(119916, u32 api_ct);		/* ct set through the API (mode 10) */
		/* long algorithm per zone input / working tables (z = row * 32 + col): zones of group 0 and 1 each have the sums of two
		 * statistics, a divisor and a weight */
		T32_AWB_ATS(20480, u32 zw_raw2[1024]);	/* weight of the zones of group 1 */
		T32_AWB_ATS(38056, u32 g1_n_r[1024]);
		T32_AWB_ATS(42152, u32 g1_den[1024]);
		T32_AWB_ATS(46248, u32 g1_n_b[1024]);
		T32_AWB_ATS(54440, u32 g1_w[1024]);
		T32_AWB_ATS(58536, u32 g0_n_r[1024]);
		T32_AWB_ATS(62632, u32 g0_den[1024]);
		T32_AWB_ATS(66728, u32 g0_n_b[1024]);
		T32_AWB_ATS(74920, u32 g0_w[1024]);
		T32_AWB_ATS(79036, u8 lg_have);		/* the history below holds real detections */
		T32_AWB_ATS(79044, u8 lg_calm);		/* the last frame was calm (no change of the zone averages) */
		T32_AWB_ATS(79048, u32 ring_r[15]);	/* last 15 detected red / blue gains and colour temperatures, oldest first */
		T32_AWB_ATS(79108, u32 ring_b[15]);
		T32_AWB_ATS(79168, u32 ring_ct[15]);
		T32_AWB_ATS(107608, u16 avg[6]);		/* mean red / blue of the zones: now, one frame ago (107612), reference (107616) */
		T32_AWB_ATS(107628, u32 k_r[1024]);	/* group 1 shares: n_r / w, den / w, n_b / w */
		T32_AWB_ATS(111724, u32 k_d[1024]);
		T32_AWB_ATS(115820, u32 k_b[1024]);
		T32_AWB_ATS(50344, u32 g1_p[1024]);	/* get_statistics: 4th field of group 1 */
		T32_AWB_ATS(70824, u32 g0_p[1024]);	/* ... and of group 0 */
		T32_AWB_ATS(79037, u8 lg_reset);		/* set by dn_params_refresh (day/night switch) */
		T32_AWB_ATS(79040, u32 frame_cnt);	/* statistics interrupts seen, wraps at 0xffffffff */
		T32_AWB_ATS(107592, u32 tgain);		/* target gain from tgain_update */
	};
};

/* Hardware shadow (vendor ctx +12) */
struct t32_awb_hw {
	union {
		u8 raw[4292];
		T32_AWB_AT(150, u16 lg_ra[1024]);	/* long algorithm: group 0 zone ratios (n_r << 10) / den, ... */
		T32_AWB_AT(2198, u16 lg_ba[1024]);	/* ... and (n_b << 10) / den */
		T32_AWB_AT(4278, u16 avg_r);		/* mean red / blue of the zones (st.avg[0] / [1]) and 65536 / them */
		T32_AWB_AT(4280, u16 avg_b);
		T32_AWB_AT(4286, u16 avg_ir);
		T32_AWB_AT(4288, u16 avg_ib);
		T32_AWB_AT(144, u16 inv_r4);	/* 4 * inv_r */
		T32_AWB_AT(146, u16 inv_b4);
		T32_AWB_AT(148, u16 ct_prev);	/* ct before this frame's mode handling */
		T32_AWB_AT(4266, u16 fixed);	/* 1: use the fixed values below */
		T32_AWB_AT(4268, u16 fixed_r);
		T32_AWB_AT(4270, u16 fixed_b);
		T32_AWB_AT(4272, u16 fixed_ct);
		T32_AWB_AT(4274, u16 inv_r);	/* 65536 / r */
		T32_AWB_AT(4276, u16 inv_b);
		T32_AWB_AT(4282, u16 gain_r);
		T32_AWB_AT(4284, u16 gain_b);
		T32_AWB_AT(4290, u16 ct_out);
	};
};

/* openimp #1348: what t32_awb_lg_apply decided (diagnostics only, filled when t32_awb.diag is set) */
struct t32_awb_lgdiag {
	u32 valid0;	/* l->valid[0]: 1 = the detection is not used */
	u32 d;		/* |gR - par+16| + |gB - par+20| */
	u32 gr, gb;	/* the detected gains */
};

struct t32_awb {
	struct t32_awb_par *par;
	struct t32_awb_state *st;
	struct t32_awb_hw *hw;
};

#define T32_AWB_CHK(type, member, off) \
	_Static_assert(offsetof(type, member) == (off), #type "." #member " offset")
T32_AWB_CHK(struct t32_awb_par, sat_thr, 4);
T32_AWB_CHK(struct t32_awb_par, zones_h, 3186);
T32_AWB_CHK(struct t32_awb_par, zones_w, 3190);
T32_AWB_CHK(struct t32_awb_par, sat_mode, 3438);
T32_AWB_CHK(struct t32_awb_par, ev_lo, 32);
T32_AWB_CHK(struct t32_awb_par, ev_hi, 36);
T32_AWB_CHK(struct t32_awb_par, ct_last, 48);
T32_AWB_CHK(struct t32_awb_par, ev_set, 180);
T32_AWB_CHK(struct t32_awb_par, gw_en, 3448);
T32_AWB_CHK(struct t32_awb_par, zone_flag, 5714);
T32_AWB_CHK(struct t32_awb_state, gw_tab, T32_AWB_SO(28764));
T32_AWB_CHK(struct t32_awb_state, gw_map, T32_AWB_SO(87108));
T32_AWB_CHK(struct t32_awb_par, ct_axis_r, 60);
T32_AWB_CHK(struct t32_awb_par, ct_axis_b, 120);
T32_AWB_CHK(struct t32_awb_par, ct_grid, 2164);
T32_AWB_CHK(struct t32_awb_par, out_id, 228);
T32_AWB_CHK(struct t32_awb_par, out_w, 232);
T32_AWB_CHK(struct t32_awb_par, in_id, 236);
T32_AWB_CHK(struct t32_awb_par, in_w, 240);
T32_AWB_CHK(struct t32_awb_par, sel_a, 5702);
T32_AWB_CHK(struct t32_awb_par, sel_b, 5703);
T32_AWB_CHK(struct t32_awb_state, out_id, T32_AWB_SO(28672));
T32_AWB_CHK(struct t32_awb_state, zstat, T32_AWB_SO(0));
T32_AWB_CHK(struct t32_awb_state, zw_raw, T32_AWB_SO(16384));
T32_AWB_CHK(struct t32_awb_state, zw_norm, T32_AWB_SO(99396));
T32_AWB_CHK(struct t32_awb_state, zdist, T32_AWB_SO(91204));
T32_AWB_CHK(struct t32_awb_state, zwt3, T32_AWB_SO(95300));
T32_AWB_CHK(struct t32_awb_par, var_en, 244);
T32_AWB_CHK(struct t32_awb_par, var_hi, 248);
T32_AWB_CHK(struct t32_awb_par, var_lo, 252);
T32_AWB_CHK(struct t32_awb_state, zt2, T32_AWB_SO(24576));
T32_AWB_CHK(struct t32_awb_state, top_x, T32_AWB_SO(81188));
T32_AWB_CHK(struct t32_awb_state, top_y, T32_AWB_SO(81236));
T32_AWB_CHK(struct t32_awb_state, top_n, T32_AWB_SO(81284));
T32_AWB_CHK(struct t32_awb_state, pt_r, T32_AWB_SO(81332));
T32_AWB_CHK(struct t32_awb_state, pt_b, T32_AWB_SO(81572));
T32_AWB_CHK(struct t32_awb_state, pt_n, T32_AWB_SO(81812));
T32_AWB_CHK(struct t32_awb_state, cl_x, T32_AWB_SO(82052));
T32_AWB_CHK(struct t32_awb_state, cl_y, T32_AWB_SO(82292));
T32_AWB_CHK(struct t32_awb_state, cl_n, T32_AWB_SO(82532));
T32_AWB_CHK(struct t32_awb_state, cl_w, T32_AWB_SO(82772));
T32_AWB_CHK(struct t32_awb_par, zr2, 304);
T32_AWB_CHK(struct t32_awb_par, cl_mix, 5686);
T32_AWB_CHK(struct t32_awb_par, cl_r2, 300);
T32_AWB_CHK(struct t32_awb_par, cand_r2, 296);
T32_AWB_CHK(struct t32_awb_par, cand_tol, 308);
T32_AWB_CHK(struct t32_awb_par, cand_iter, 312);
T32_AWB_CHK(struct t32_awb_par, cand_mode, 292);
T32_AWB_CHK(struct t32_awb_par, lim_en, 316);
T32_AWB_CHK(struct t32_awb_par, ct_lim2, 5166);
T32_AWB_CHK(struct t32_awb_state, zs2, T32_AWB_SO(29800));
T32_AWB_CHK(struct t32_awb_state, zlim, T32_AWB_SO(103492));
T32_AWB_CHK(struct t32_awb_state, lim_a, T32_AWB_SO(37992));
T32_AWB_CHK(struct t32_awb_state, cell_r, T32_AWB_SO(79228));
T32_AWB_CHK(struct t32_awb_state, cell_b, T32_AWB_SO(80012));
T32_AWB_CHK(struct t32_awb_state, cell_n, T32_AWB_SO(80796));
T32_AWB_CHK(struct t32_awb_state, lim_b, T32_AWB_SO(38012));
T32_AWB_CHK(struct t32_awb_par, ct_lim, 5126);
T32_AWB_CHK(struct t32_awb_state, out_w, T32_AWB_SO(28676));
T32_AWB_CHK(struct t32_awb_state, in_id, T32_AWB_SO(28680));
T32_AWB_CHK(struct t32_awb_state, in_w, T32_AWB_SO(28684));
T32_AWB_CHK(struct t32_awb_state, sel_a, T32_AWB_SO(28688));
T32_AWB_CHK(struct t32_awb_state, sel_b, T32_AWB_SO(28689));
T32_AWB_CHK(struct t32_awb_state, vec, T32_AWB_SO(38032));
T32_AWB_CHK(struct t32_awb_state, pair, T32_AWB_SO(38048));
T32_AWB_CHK(struct t32_awb_state, ev, T32_AWB_SO(107588));
T32_AWB_CHK(struct t32_awb_par, spec_ctl, 324);
T32_AWB_CHK(struct t32_awb_par, spec_slot_ctl, 344);
T32_AWB_CHK(struct t32_awb_par, spec_r, 3460);
T32_AWB_CHK(struct t32_awb_par, spec_b, 3480);
T32_AWB_CHK(struct t32_awb_par, spec_en, 5704);
T32_AWB_CHK(struct t32_awb_par, spec_slot_en, 5709);
T32_AWB_CHK(struct t32_awb_state, spec_run, T32_AWB_SO(28706));
T32_AWB_CHK(struct t32_awb_state, spec_cnt, T32_AWB_SO(28707));
T32_AWB_CHK(struct t32_awb_state, spec_flags, T32_AWB_SO(28708));
T32_AWB_CHK(struct t32_awb_state, spec_r0, T32_AWB_SO(28718));
T32_AWB_CHK(struct t32_awb_state, spec_b0, T32_AWB_SO(28738));
T32_AWB_CHK(struct t32_awb_state, spec_rs, T32_AWB_SO(28728));
T32_AWB_CHK(struct t32_awb_state, spec_bs, T32_AWB_SO(28748));
T32_AWB_CHK(struct t32_awb_state, spec_ring, T32_AWB_SO(119944));
T32_AWB_CHK(struct t32_awb_par, wb_r, 24);
T32_AWB_CHK(struct t32_awb_par, wb_b, 28);
T32_AWB_CHK(struct t32_awb_par, ct, 44);
T32_AWB_CHK(struct t32_awb_par, cal_r, 52);
T32_AWB_CHK(struct t32_awb_par, cal_b, 56);
T32_AWB_CHK(struct t32_awb_par, hot_off, 3064);
T32_AWB_CHK(struct t32_awb_par, mid_off, 3072);
T32_AWB_CHK(struct t32_awb_par, cold_off, 3080);
T32_AWB_CHK(struct t32_awb_par, ct_lo, 3088);
T32_AWB_CHK(struct t32_awb_par, ct_hi, 3092);
T32_AWB_CHK(struct t32_awb_par, fp_shift, 3306);
T32_AWB_CHK(struct t32_awb_par, out_shift, 3308);
T32_AWB_CHK(struct t32_awb_state, last_ct, T32_AWB_SO(28760));
T32_AWB_CHK(struct t32_awb_state, off_r, T32_AWB_SO(29792));
T32_AWB_CHK(struct t32_awb_state, off_b, T32_AWB_SO(29796));
T32_AWB_CHK(struct t32_awb_state, update, T32_AWB_SO(107596));
T32_AWB_CHK(struct t32_awb_state, frz, T32_AWB_SO(107597));
T32_AWB_CHK(struct t32_awb_state, mode, T32_AWB_SO(107598));
T32_AWB_CHK(struct t32_awb_state, man_ct, T32_AWB_SO(107600));
T32_AWB_CHK(struct t32_awb_state, man_r, T32_AWB_SO(107604));
T32_AWB_CHK(struct t32_awb_state, man_b, T32_AWB_SO(107606));
T32_AWB_CHK(struct t32_awb_state, hist, T32_AWB_SO(107620));
T32_AWB_CHK(struct t32_awb_state, api_ct, T32_AWB_SO(119916));
T32_AWB_CHK(struct t32_awb_hw, inv_r4, 144);
T32_AWB_CHK(struct t32_awb_hw, inv_b4, 146);
T32_AWB_CHK(struct t32_awb_hw, ct_prev, 148);
T32_AWB_CHK(struct t32_awb_hw, fixed, 4266);
T32_AWB_CHK(struct t32_awb_hw, fixed_r, 4268);
T32_AWB_CHK(struct t32_awb_hw, fixed_b, 4270);
T32_AWB_CHK(struct t32_awb_hw, fixed_ct, 4272);
T32_AWB_CHK(struct t32_awb_hw, inv_r, 4274);
T32_AWB_CHK(struct t32_awb_hw, inv_b, 4276);
T32_AWB_CHK(struct t32_awb_hw, gain_r, 4282);
T32_AWB_CHK(struct t32_awb_hw, gain_b, 4284);
T32_AWB_CHK(struct t32_awb_hw, ct_out, 4290);
T32_AWB_CHK(struct t32_awb_state, zw_raw2, T32_AWB_SO(20480));
T32_AWB_CHK(struct t32_awb_state, g1_n_r, T32_AWB_SO(38056));
T32_AWB_CHK(struct t32_awb_state, g1_den, T32_AWB_SO(42152));
T32_AWB_CHK(struct t32_awb_state, g1_n_b, T32_AWB_SO(46248));
T32_AWB_CHK(struct t32_awb_state, g1_w, T32_AWB_SO(54440));
T32_AWB_CHK(struct t32_awb_state, g0_n_r, T32_AWB_SO(58536));
T32_AWB_CHK(struct t32_awb_state, g0_den, T32_AWB_SO(62632));
T32_AWB_CHK(struct t32_awb_state, g0_n_b, T32_AWB_SO(66728));
T32_AWB_CHK(struct t32_awb_state, g0_w, T32_AWB_SO(74920));
T32_AWB_CHK(struct t32_awb_state, lg_have, T32_AWB_SO(79036));
T32_AWB_CHK(struct t32_awb_state, lg_calm, T32_AWB_SO(79044));
T32_AWB_CHK(struct t32_awb_state, ring_r, T32_AWB_SO(79048));
T32_AWB_CHK(struct t32_awb_state, ring_b, T32_AWB_SO(79108));
T32_AWB_CHK(struct t32_awb_state, ring_ct, T32_AWB_SO(79168));
T32_AWB_CHK(struct t32_awb_state, avg, T32_AWB_SO(107608));
T32_AWB_CHK(struct t32_awb_state, k_r, T32_AWB_SO(107628));
T32_AWB_CHK(struct t32_awb_state, k_d, T32_AWB_SO(111724));
T32_AWB_CHK(struct t32_awb_state, k_b, T32_AWB_SO(115820));
T32_AWB_CHK(struct t32_awb_hw, lg_ra, 150);
T32_AWB_CHK(struct t32_awb_hw, lg_ba, 2198);
T32_AWB_CHK(struct t32_awb_hw, avg_r, 4278);
T32_AWB_CHK(struct t32_awb_hw, avg_b, 4280);
T32_AWB_CHK(struct t32_awb_hw, avg_ir, 4286);
T32_AWB_CHK(struct t32_awb_hw, avg_ib, 4288);
T32_AWB_CHK(struct t32_awb_par, lg_cnt_a, 8);
T32_AWB_CHK(struct t32_awb_par, lg_cnt_b, 12);
T32_AWB_CHK(struct t32_awb_par, lg_gr, 16);
T32_AWB_CHK(struct t32_awb_par, lg_gb, 20);
T32_AWB_CHK(struct t32_awb_par, lg_dim_a, 3290);
T32_AWB_CHK(struct t32_awb_par, lg_dim_b, 3292);
T32_AWB_CHK(struct t32_awb_par, lg_win, 3310);
T32_AWB_CHK(struct t32_awb_par, lg_restart, 3312);
T32_AWB_CHK(struct t32_awb_par, lg_small, 3314);
T32_AWB_CHK(struct t32_awb_par, lg_still, 3316);
T32_AWB_CHK(struct t32_awb_state, g1_p, T32_AWB_SO(50344));
T32_AWB_CHK(struct t32_awb_state, g0_p, T32_AWB_SO(70824));
T32_AWB_CHK(struct t32_awb_state, lg_reset, T32_AWB_SO(79037));
T32_AWB_CHK(struct t32_awb_state, frame_cnt, T32_AWB_SO(79040));
T32_AWB_CHK(struct t32_awb_state, tgain, T32_AWB_SO(107592));

#define T32_AWB_MAX_WRITES	24

/*
 * fix_point_mult2_32 (0x1db58): x * y in fixed point with s fraction bits,
 * assembled from the high and low parts of both factors so that no 64 bit
 * product is needed.  For s == 0 the low mask is all ones (the vendor computes it
 * as 0xffffffff >> (-s & 31)), which this reproduces.
 */
static inline u32 t32_awb_fixmul(u32 s, u32 x, u32 y)
{
	u32 sh = s & 31;
	u32 mask = 0xffffffffU >> ((0U - s) & 31);
	u32 xh = x >> sh, yh = y >> sh;
	u32 xl = x & mask, yl = y & mask;

	return (xh * yh << sh) + (xl * yh + xh * yl) + (xl * yl >> sh);
}

/* tisp_awb_gain_reg (0x3c4e0): a gain as register value, limited to 14 bits */
static inline u32 t32_awb_gain_reg(u32 gain)
{
	return (gain < 16384 ? gain : 16383) | 0x4000000U;
}

/* 65536 / v as the vendor stores it (division by zero: 0xffff) */
static inline u16 t32_awb_inverse(u32 v)
{
	return v ? (u16)(65536 / v) : 0xffff;
}

/*
 * tisp_awb_set_gain: turn the measured balance (par->wb_r / wb_b) into the red
 * and blue gain and program them.  Order of the vendor flow:
 *  1. gain = (wb << out_shift) * (cal << (fp_shift - 10)) in fixed point,
 *     rounded and shifted back by out_shift; remember it in the history and in
 *     the hardware shadow together with the inverses.
 *  2. the mode overrides gain / ct (fixed tables, scaled gains, API ct), then the
 *     fixed values of the hardware shadow override them again.
 *  3. when ct moved by 200 or more (or an update is forced) pick the gain offsets
 *     for the ct band.
 *  4. gain register value = 4 * gain + offset - 1024; unless frozen write it to
 *     the AWB block (0x6040 / 0x6044), trigger, and to the core (0x2a040 ..).
 * w gets the register writes in order, the return value is their number.
 */
static inline unsigned int t32_awb_set_gain(struct t32_awb *a, struct t32_stats_write *w)
{
	struct t32_awb_par *par = a->par;
	struct t32_awb_state *st = a->st;
	struct t32_awb_hw *hw = a->hw;
	u32 fp_bits = par->fp_shift, osh = par->out_shift & 31;
	u32 round = 1U << ((par->out_shift - 1) & 31);
	u32 r, b, r_reg, b_reg, diff;
	u16 r16, b16;
	unsigned int n = 0;

	r = (t32_awb_fixmul(fp_bits, par->wb_r << osh, par->cal_r << ((fp_bits - 10) & 31)) + round) >> osh;
	b = (t32_awb_fixmul(fp_bits, par->wb_b << osh, par->cal_b << ((fp_bits - 10) & 31)) + round) >> osh;
	r16 = (u16)r;
	b16 = (u16)b;

	st->hist[2] = st->hist[0];
	st->hist[3] = st->hist[1];
	st->hist[0] = r16;
	st->hist[1] = b16;
	hw->gain_r = r16;
	hw->gain_b = b16;
	hw->inv_r = t32_awb_inverse(r16);
	hw->inv_r4 = (u16)(hw->inv_r << 2);
	hw->inv_b = t32_awb_inverse(b16);
	hw->inv_b4 = (u16)(hw->inv_b << 2);
	hw->ct_prev = (u16)par->ct;

	if (st->mode >= 1 && st->mode <= 8) {
		r = st->man_r;
		b = st->man_b;
		par->ct = st->man_ct;
	} else if (st->mode == 9) {
		r = (st->man_r + 32U) * r >> 6;
		b = (st->man_b + 32U) * b >> 6;
	} else if (st->mode == 10) {
		par->ct = st->api_ct;
	}
	if (hw->fixed == 1) {
		r = hw->fixed_r;
		b = hw->fixed_b;
		par->ct = hw->fixed_ct;
	}
	hw->ct_out = (u16)par->ct;

	diff = st->last_ct < par->ct ? par->ct - st->last_ct : st->last_ct - par->ct;
	if (diff >= 200 || st->update == 1) {
		st->last_ct = par->ct;
		if (par->ct >= par->ct_hi) {
			st->off_r = par->hot_off[0];
			st->off_b = par->hot_off[1];
		} else if (par->ct > par->ct_lo) {
			st->off_r = par->mid_off[0];
			st->off_b = par->mid_off[1];
		} else {
			st->off_r = par->cold_off[0];
			st->off_b = par->cold_off[1];
		}
	}

	r_reg = t32_awb_gain_reg(r * 4 + st->off_r - 1024);
	b_reg = t32_awb_gain_reg(b * 4 + st->off_b - 1024);
	if (!st->frz) {
		w[n].reg = 0x6040; w[n++].val = r_reg;
		w[n].reg = 0x6044; w[n++].val = b_reg;
		w[n].reg = 0x6010; w[n++].val = 1;	/* system_reg_set_awb_trig (2, ch) */
		w[n].reg = 0x2a040; w[n++].val = r_reg;
		w[n].reg = 0x2a044; w[n++].val = b_reg;
		w[n].reg = 0x2a010; w[n++].val = 1;
	}
	st->update = 0;
	return n;
}

/*
 * tisp_awb_sat_weight (0x3d6f4): per statistics zone weight, a 16.fp ratio.
 * Zones are numbered row * 32 + column (16 bit wrap as in the vendor).  For a zone
 * with limit[z] == 0, or with ref[z] not above par->sat_thr, the weight is 1.
 * Otherwise p = stat_a[z] * gain[0] >> fp_shift and q = stat_b[z] * gain[1] >>
 * fp_shift, s = min(p, q, limit[z]); s == 0 gives weight 1, else
 *   weight = (s << fp_shift) / d,  d = max(p, q, limit[z])        (sat_mode 1)
 *                                  d = (p + q + limit[z]) / 3     (otherwise)
 * A zero divisor gives 0xffffffff (the vendor's DIVU result as recovered; assumption
 * of the recovered C, the manual leaves it undefined).
 */
static inline u32 t32_awb_udiv(u32 a, u32 b)
{
	return b ? a / b : 0xffffffffU;
}

static inline void t32_awb_sat_weight(const struct t32_awb_par *par, const u32 *stat_a, const u32 *limit,
				      const u32 *stat_b, const u32 *ref, u32 *weight, const u32 gain[2])
{
	u32 sh = par->fp_shift & 31;
	u32 row, col;
	u16 row_first = 0, z;

	for (row = 0; row < par->zones_h; row++) {
		z = row_first;
		for (col = 0; col < par->zones_w; col++, z++) {
			u32 p, q, lim = limit[z], s, d;

			if (!lim || !(par->sat_thr < ref[z])) {
				weight[z] = 1;
				continue;
			}
			p = stat_a[z] * gain[0] >> sh;
			q = stat_b[z] * gain[1] >> sh;
			s = p < q ? p : q;
			if (s > lim)
				s = lim;
			if (!s) {
				weight[z] = 1;
				continue;
			}
			if (par->sat_mode == 1) {
				d = p < q ? q : p;
				if (d < lim)
					d = lim;
			} else {
				d = t32_awb_udiv(p + q + lim, 3);
			}
			weight[z] = t32_awb_udiv(s << sh, d);
		}
		row_first += 32;
	}
}

/*
 * tisp_awb_long_par_update (0x3d158): per frame preparation of the long algorithm's
 * parameters from the exposure measure st->ev.  The vendor also fills a 192 byte
 * table of 47 pointers into par / state / hw for tisp_awb_long_alogrithm; all of
 * them are constants (field addresses) except slot 16, which names the parameter
 * table the algorithm uses.  Ours addresses the fields directly, so only that
 * choice is returned (lp->tbl: byte offset in par, 1264 or 364).
 *
 * What it computes: copies of out_id / out_w / in_id / in_w into the state, the
 * ct copy, the flags sel_a / sel_b, the exposure blend of the three four-value
 * sets into st->vec and the (id, weight) pair st->pair.  The outer values apply below ev_hi, the inner ones
 * from ev_hi on; span = (ev_hi - ev_lo) / 3, is a third of it and the blend zone below ev_hi + span.
 * Several branches overwrite earlier results (copy of the sets, pair) exactly as the
 * vendor does; the order of the assignments is the vendor's.
 */
struct t32_awb_lp {
	u32 tbl;
};

static inline void t32_awb_copy4(u32 *dst, const u32 *src)
{
	unsigned int i;

	for (i = 0; i < 4; i++)
		dst[i] = src[i];
}

/* dst = (a * span + (b - a) * w) / span, per element */
static inline void t32_awb_blend4(u32 *dst, const u32 *a, const u32 *b, u32 w, u32 span)
{
	unsigned int i;

	for (i = 0; i < 4; i++)
		dst[i] = t32_awb_udiv(a[i] * span + (b[i] - a[i]) * w, span);
}

static inline void t32_awb_long_par_update(struct t32_awb *a, struct t32_awb_lp *lp)
{
	struct t32_awb_par *par = a->par;
	struct t32_awb_state *st = a->st;
	const u32 *lowset = par->ev_set[0], *midset = par->ev_set[1], *highset = par->ev_set[2];
	u32 ev = st->ev, lo = par->ev_lo, hi = par->ev_hi;
	u32 span, edge, kind_out, kind_in;
	u32 *dst = st->vec, *pair = st->pair;

	par->ct_last = par->ct;
	st->out_id = par->out_id;
	st->out_w = par->out_w << (par->out_shift & 31);
	st->in_id = par->in_id;
	st->in_w = par->in_w << (par->out_shift & 31);
	kind_out = par->out_id & 0xffff;
	kind_in = par->in_id & 0xffff;

	if (ev < lo || ev < hi) {
		st->sel_a = 0;
		st->sel_b = par->sel_b;
		lp->tbl = 1264;
		pair[0] = kind_out;
		pair[1] = st->out_w;
	} else {
		st->sel_a = par->sel_a;
		st->sel_b = par->sel_b;
		lp->tbl = 364;
		pair[0] = kind_in;
		pair[1] = st->in_w;
	}
	span = (u32)((int)(hi - lo) / 3);
	edge = hi + span;

	if (kind_out != 1) {
		if (kind_out)
			return;
		t32_awb_copy4(dst, highset);
		pair[1] = 0x10000;
		if (kind_in != 1)
			return;
		if (ev < hi) {
			if (!(ev < edge))
				pair[1] = st->in_w;
		} else if (!(ev < edge)) {
			pair[1] = st->in_w;
		} else {
			pair[1] = t32_awb_udiv((span << 16) - (0x10000 - st->in_w) * (ev - hi), span);
		}
		return;
	}

	if (ev < lo) {
		t32_awb_copy4(dst, lowset);
	} else if (ev < lo + span) {
		t32_awb_blend4(dst, lowset, midset, ev - lo, span);
	} else if (ev < hi) {
		t32_awb_copy4(dst, midset);
	} else if (!(ev < edge)) {		/* beyond the blend zone */
		t32_awb_copy4(dst, highset);
		if (!kind_in) {
			pair[0] = kind_in;
			t32_awb_copy4(dst, midset);
			pair[1] = 0x10000;
		}
		return;
	} else {				/* hi <= ev < edge */
		t32_awb_blend4(dst, midset, highset, ev - hi, span);
		pair[1] = t32_awb_udiv(span * st->out_w + (st->in_w - st->out_w) * (ev - hi), span);
		if (!kind_in) {
			pair[0] = kind_out;
			t32_awb_copy4(dst, midset);
			pair[1] = t32_awb_udiv(st->out_w * span + (0x10000 - st->out_w) * (ev - hi), span);
		}
		return;
	}

	/* ev below hi (or the zones overlap): the inner weight when the inner id is 0 */
	if (kind_in)
		return;
	if (!(ev < edge)) {
		pair[0] = kind_in;
		t32_awb_copy4(dst, midset);
		pair[1] = 0x10000;
	} else if (!(ev < hi)) {
		pair[0] = kind_out;
		t32_awb_copy4(dst, midset);
		pair[1] = t32_awb_udiv(st->out_w * span + (0x10000 - st->out_w) * (ev - hi), span);
	}
}

/*
 * tisp_awb_spec_calculate (0x3e5e4): the "spec" sample of the AWB hardware.  Reads
 * three statistics registers (0x16190 a, 0x16194 b, 0x16198 c), forms the ratios
 * r = (a << 8) / b and bb = (c << 8) / b (0 when b is 0), keeps up to five samples in a
 * ring (slots 5..9 of par->spec_r / spec_b, valid byte par->spec_slot_en) and writes
 * the sample registers.  Per sample, enable byte 1 writes the raw values, any other
 * non-zero value stores the calibrated values (fixed point, times cal_r / cal_b) in the
 * state.  The slots 6/7 and 8/9 write the same value registers (0x1609c / 0x160b0 and
 * 0x160a0 / 0x160b4) from the same par words, as the vendor does.  The vendor's shadow
 * register variant (data d03a0 != 0) is not ported (always direct writes).
 * rd reads a statistics register.  w gets the register writes in order.
 */
static inline u32 t32_awb_u32at(const u8 *raw, u32 off)
{
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
	struct t32_awb_u32_w { u32 v; } __attribute__((packed, may_alias));

	return ((const struct t32_awb_u32_w *)(raw + off))->v;	/* one load in line (openimp #1322) */
#else
	return raw[off] | (u32)raw[off + 1] << 8 | (u32)raw[off + 2] << 16 | (u32)raw[off + 3] << 24;
#endif
}

static inline void t32_awb_put16at(u8 *raw, u32 off, u32 v)
{
	raw[off] = (u8)v;
	raw[off + 1] = (u8)(v >> 8);
}

static inline u16 t32_awb_calibrate(u32 ratio, u32 cal)
{
	return (u16)((t32_awb_fixmul(10, ratio << 2, cal) + 2) >> 2);
}

static inline unsigned int t32_awb_spec_calculate(struct t32_awb *a, u32 (*rd)(void *, u32), void *rdp,
						  struct t32_stats_write *w)
{
	static const u32 reg_r[5] = { 0x16098, 0x1609c, 0x1609c, 0x160a0, 0x160a0 };
	static const u32 reg_b[5] = { 0x160ac, 0x160b0, 0x160b0, 0x160b4, 0x160b4 };
	static const u32 reg_ctl[5] = { 0x160cc, 0x160d0, 0x160d4, 0x160d8, 0x160dc };
	static const u32 off_r[5] = { 3468, 3472, 3472, 3476, 3476 };	/* u32 reads of par */
	static const u32 off_b[5] = { 3488, 3492, 3492, 3496, 3496 };
	struct t32_awb_par *par = a->par;
	struct t32_awb_state *st = a->st;
	u32 ratio_r = 0, ratio_b = 0, v_a, v_b, v_c, ctl;
	unsigned int n = 0, k;

	memcpy(st->spec_flags, par->raw + 5704, 10);
	if (st->spec_run == 1 && st->spec_cnt < 2)
		st->spec_cnt++;

	if (par->spec_en && st->spec_run == 1 && st->spec_cnt) {
		v_a = rd(rdp, 0x16190);
		v_b = rd(rdp, 0x16194);
		v_c = rd(rdp, 0x16198);
		if (v_b) {
			ratio_r = (v_a << 8) / v_b;
			ratio_b = (v_c << 8) / v_b;
		}
		par->spec_r[0] = (u16)ratio_r;
		par->spec_b[0] = (u16)ratio_b;
		if (par->spec_en == 1) {
			w[n].reg = 0x16090; w[n++].val = (u32)par->spec_r[1] << 16 | (ratio_r & 0xffff);
			w[n].reg = 0x160a4; w[n++].val = t32_awb_u32at(par->raw, 3480);
			ctl = (u32)st->spec_flags[0] << 16 | par->spec_ctl;
		} else {
			st->spec_r0 = t32_awb_calibrate(ratio_r, par->cal_r);
			st->spec_b0 = t32_awb_calibrate(ratio_b, par->cal_b);
			ctl = par->spec_ctl;
		}
	} else {
		if (par->spec_en)
			st->spec_flags[0] = 0;
		ctl = par->spec_ctl;
	}
	w[n].reg = 0x160b8; w[n++].val = ctl;

	for (k = 0; k < 5; k++)
		if (par->spec_slot_en[k])
			break;
	if (k < 5) {		/* a stored sample is in use: take a new one into the ring */
		u32 slot, i;
		int ring = st->spec_ring;

		v_a = rd(rdp, 0x16190);
		v_b = rd(rdp, 0x16194);
		v_c = rd(rdp, 0x16198);
		if (v_b) {
			ratio_r = (v_a << 8) / v_b;
			ratio_b = (v_c << 8) / v_b;
		}
		slot = 0;
		for (i = 1; i <= 5; i++) {
			slot = (u32)((ring + (int)i) % 5) + 5;
			if (par->raw[5704 + slot])
				break;
		}
		if (i > 5) {
			for (slot = 5; slot != 10 && par->raw[5704 + slot] != 1; slot++)
				;
			if (slot == 10)
				slot = (u32)((ring + 1) % 5) + 5;
		}
		st->spec_ring = (int)slot;
		par->raw[5704 + slot] = 1;
		t32_awb_put16at(par->raw, 3460 + 2 * slot, ratio_r);
		t32_awb_put16at(par->raw, 3480 + 2 * slot, ratio_b);
	}

	for (k = 0; k < 5; k++) {
		u8 en = par->spec_slot_en[k];

		ctl = t32_awb_u32at(par->raw, 344 + 4 * k);
		if (en == 1) {
			w[n].reg = reg_r[k]; w[n++].val = t32_awb_u32at(par->raw, off_r[k]);
			w[n].reg = reg_b[k]; w[n++].val = t32_awb_u32at(par->raw, off_b[k]);
			ctl |= (u32)st->spec_flags[5 + k] << 16;
		} else if (en) {
			st->spec_rs[k] = t32_awb_calibrate(par->spec_r[5 + k], par->cal_r);
			st->spec_bs[k] = t32_awb_calibrate(par->spec_b[5 + k], par->cal_b);
		}
		w[n].reg = reg_ctl[k]; w[n++].val = ctl;
	}
	return n;
}

/*
 * Per-frame paths: tisp_awb_get_statistics 0x3cd60, tisp_awb_interrupt_static
 * 0x3d068, tisp_awb_tgain_update 0x3f12c, tisp_awb_ev_update 0x3f188,
 * tisp_awb_dn_params_refresh 0x3f1b8, tisp_awb_wake_up 0x4013c (Matt Davis'
 * recovered C, checked by tests/t32_oracle t32_awbi_oracle).
 *
 * Calls into other AWB functions (set_regional_threshold, set_lum_th_freq,
 * params_refresh, set_hardware_param, set_riscv_param, system_reg_set_awb_trig)
 * go through ops->call; the caller binds it to the init chain of this driver.
 */
enum {
	T32_AWB_CALL_REGIONAL_THRESHOLD = 1,
	T32_AWB_CALL_LUM_TH_FREQ,
	T32_AWB_CALL_PARAMS_REFRESH,	/* arg: byte offset of the par section in the tuning base */
	T32_AWB_CALL_SET_HARDWARE_PARAM,
	T32_AWB_CALL_SET_RISCV_PARAM,
	T32_AWB_CALL_TRIG,		/* arg: trigger kind (1, 2) */
};

struct t32_awb_ops {
	void *priv;
	void (*call)(void *priv, u32 id, u32 ch, u32 arg, struct t32_stats_write *w, unsigned int *n);
};

static inline void t32_awbi_w(struct t32_stats_write *w, unsigned int *n, u32 reg, u32 val)
{
	w[*n].reg = reg;
	w[*n].val = val;
	(*n)++;
}

static inline void t32_awb_call(const struct t32_awb_ops *ops, u32 id, u32 ch, u32 arg,
				struct t32_stats_write *w, unsigned int *n)
{
	ops->call(ops->priv, id, ch, arg, w, n);
}

/*
 * tisp_awb_get_statistics: unpack one statistics buffer (words, 26 words per
 * four zones, 2 word header) into the per zone tables of the state.  Zone z =
 * row * 32 + column; each zone has ten bit fields g1_{n_r,den,n_b,p,w} and
 * g0_{n_r,den,n_b,p,w}.  The tenth field of a zone sits at a fixed place of its
 * group of four (full groups) or is read from the tail of the row (last zones).
 */
static inline void t32_awb_get_statistics(struct t32_awb *a, const u32 *buf)
{
	const struct t32_awb_par *par = a->par;
	struct t32_awb_state *st = a->st;
	u32 w = par->zones_w, h = par->zones_h;
	u32 q = w >> 2, rem = w & 3;
	u32 gwords = (q * 26 + rem * 6 + (rem ? 2 : 0)) & 0xffff;
	u32 row_base = 2, y, x;

	for (y = 0; y < h; y++) {
		u32 rowz = (y << 5) & 0xffff;

		for (x = 0; x < w; x++) {
			u32 lane = x & 3;
			u32 b = (row_base + lane * 6 + (x >> 2) * 26) & 0xffff;
			const u32 *p = buf + b;
			u32 z = (x + rowz) & 0xffff;
			u32 sel;

			if (z >= 1024)		/* the vendor would write outside the state */
				continue;
			st->g1_n_r[z] = p[0] & 0x3fffff;
			st->g1_den[z] = ((p[1] & 0xfff) << 10) | (p[0] >> 22);
			st->g1_n_b[z] = ((p[2] & 3) << 20) | (p[1] >> 12);
			st->g1_p[z] = (p[2] >> 2) & 0x3fffff;
			st->g1_w[z] = ((p[3] & 0x3f) << 8) | (p[2] >> 24);
			st->g0_n_r[z] = (p[3] >> 6) & 0x3fffff;
			st->g0_den[z] = ((p[4] & 0x3ffff) << 4) | (p[3] >> 28);
			st->g0_n_b[z] = ((p[5] & 0xff) << 14) | (p[4] >> 18);
			st->g0_p[z] = (p[5] >> 8) & 0x3fffff;
			if (x < (w & ~3U)) {
				switch (lane) {
				case 0: sel = p[24]; break;
				case 1: sel = p[18] >> 16; break;
				case 2: sel = p[13]; break;
				default: sel = p[7] >> 16; break;
				}
			} else {
				u32 rest = (w - x) * 6;

				if (lane == 0)
					sel = buf[rest + b];
				else if (lane == 1)
					sel = buf[rest + b] >> 16;
				else if (lane == 2)
					sel = buf[b + ((w - x) * 24 + 4) / 4];
				else
					continue;
			}
			st->g0_w[z] = ((sel & 0xfff) << 2) | (p[5] >> 30);
		}
		row_base = (gwords + row_base) & 0xffff;
	}
}

#define T32_AWB_STAT_BUF_BYTES	28672U
#define T32_AWB_EV_STATS	12U	/* event pushed after each statistics interrupt */

/*
 * tisp_awb_interrupt_static: pick the buffer the hardware filled (0x1608c & 3),
 * unpack it and count the frame.  The vendor syncs the dma cache of the buffer
 * before reading and pushes event T32_AWB_EV_STATS (*event) afterwards: both are
 * done by the caller.  stat_bufs is the virtual base of the four buffers.
 */
static inline u32 t32_awb_interrupt_static(struct t32_awb *a, u32 (*rd)(void *, u32), void *rdp,
					   const u8 *stat_bufs, u32 *event)
{
	u32 idx = rd(rdp, 0x1608c) & 3;

	t32_awb_get_statistics(a, (const u32 *)(stat_bufs + idx * T32_AWB_STAT_BUF_BYTES));
	*event = T32_AWB_EV_STATS;
	if (++a->st->frame_cnt == 0xffffffffU)
		a->st->frame_cnt = 0;
	return 1;
}

/* tisp_awb_tgain_update: remember the gain, refresh the two threshold sets */
static inline unsigned int t32_awb_tgain_update(struct t32_awb *a, const struct t32_awb_ops *ops, u32 ch,
						u32 gain, struct t32_stats_write *w)
{
	unsigned int n = 0;

	a->st->tgain = gain;
	t32_awb_call(ops, T32_AWB_CALL_REGIONAL_THRESHOLD, ch, 0, w, &n);
	t32_awb_call(ops, T32_AWB_CALL_LUM_TH_FREQ, ch, 0, w, &n);
	return n;
}

/* tisp_awb_ev_update: exposure measure = ev / 1024 */
static inline void t32_awb_ev_update(struct t32_awb *a, u32 ev)
{
	a->st->ev = ev >> 10;
}

/*
 * tisp_awb_dn_params_refresh: after a day/night switch point the context at the
 * new tuning section (tuning base + 3392), force an update and reprogram the
 * hardware (unless frozen) and the riscv parameters (when enabled for ch).
 */
static inline unsigned int t32_awb_dn_params_refresh(struct t32_awb *a, const struct t32_awb_ops *ops, u32 ch,
						     u8 *tuning_base, u8 riscv, struct t32_stats_write *w)
{
	struct t32_awb_state *st = a->st;
	u32 par_off = 3392;
	unsigned int n = 0;

	st->lg_have = 0;
	st->lg_reset = 1;
	st->update = 1;
	a->par = (struct t32_awb_par *)(tuning_base + par_off);
	t32_awb_call(ops, T32_AWB_CALL_PARAMS_REFRESH, ch, par_off, w, &n);
	if (st->frz == 0)
		t32_awb_call(ops, T32_AWB_CALL_SET_HARDWARE_PARAM, ch, 0, w, &n);
	if (riscv == 1)
		t32_awb_call(ops, T32_AWB_CALL_SET_RISCV_PARAM, ch, 0, w, &n);
	return n;
}

/* Per channel values tisp_awb_wake_up programs back */
struct t32_awb_wake {
	u32 pa;		/* physical base of the statistics buffers */
	u32 cfg[2];	/* 0x160e0 / 0x160e4 */
	u32 gain[4];	/* 0x6040 / 0x6044, 0x2a040 / 0x2a044 */
};

/* tisp_awb_wake_up: restore the AWB registers after standby */
static inline unsigned int t32_awb_wake_up(struct t32_awb *a, const struct t32_awb_ops *ops, u32 ch,
					   const struct t32_awb_wake *wk, u32 (*rd)(void *, u32), void *rdp,
					   struct t32_stats_write *w)
{
	unsigned int n = 0;

	t32_awbi_w(w, &n, 0x16078, wk->pa);
	t32_awbi_w(w, &n, 0x1607c, wk->pa + 28672);
	t32_awbi_w(w, &n, 0x16080, wk->pa + 0xe000);
	t32_awbi_w(w, &n, 0x16084, wk->pa + 86016);
	t32_awbi_w(w, &n, 0x160e0, wk->cfg[0]);
	t32_awbi_w(w, &n, 0x160e4, wk->cfg[1]);
	t32_awbi_w(w, &n, 0x6040, wk->gain[0]);
	t32_awbi_w(w, &n, 0x6044, wk->gain[1]);
	t32_awbi_w(w, &n, 0x2a040, wk->gain[2]);
	t32_awbi_w(w, &n, 0x2a044, wk->gain[3]);
	t32_awb_call(ops, T32_AWB_CALL_SET_HARDWARE_PARAM, ch, 0, w, &n);
	n += t32_awb_spec_calculate(a, rd, rdp, w + n);
	t32_awb_call(ops, T32_AWB_CALL_TRIG, ch, 1, w, &n);
	t32_awb_call(ops, T32_AWB_CALL_TRIG, ch, 2, w, &n);
	t32_awbi_w(w, &n, 0x2a010, 1);
	return n;
}

#endif /* TX_ISP_T32_AWB_H */
