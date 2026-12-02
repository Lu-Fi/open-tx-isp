/* SPDX-License-Identifier: MIT */
/*
 * tiziano-1 AWB adapter for items B (EV blend) and C (saturation weighting), shared by T21, T23 and T31
 * (openimp AWB study 2026-12-02, #1133).  BEYOND VENDOR, every switch default 0.
 *
 * The stock JZ_Isp_Awb of these SoCs (T21 lifted, T23 lifted, T31 readable port of #1125) reads its CT
 * tables, CT-prior pairs, zone-weight meshes and the spatial zone weights (_awb_wght) from globals.  The
 * adapter works AROUND that call, without touching the stock code:
 *   pre():  B: overwrite the table / para pair / mesh the stock code is about to pick at this EV with the
 *              EV-blended values (tx_isp_awb_prior.h: thresholds and para = the T23 vendor law, the mesh
 *              blend over [mode1, mode1 + span) is our own step);
 *           C: overwrite _awb_wght with the saturation-weighted copy (tx_isp_awb_satw.h, T32 leaf + T41
 *              normalisation, on the zone R/G, B/G ratios against the gains in effect).
 *   post(): put every overwritten word back, but only if it still holds what pre() wrote (a parameter
 *           refresh in between wins: counted in restore_skip).  An API read of these tables while the stock
 *           call runs (e.g. a zone-weight Get from another thread) sees the adapted values for that moment.
 * With b == 0 and c == 0 pre() returns before any write and post() has nothing to restore: the globals
 * are byte-identical to the stock run (host proof tests/awb_ext_host.c, Unicorn proof on T31 with
 * tools/ko_emu/diff_t31_awb_fpga.py).
 *
 * Stock table pick (T21 / T31, vendor compare on the raw EV): ev < mode0 << 10 -> lux-high thresholds,
 * outdoor para, outdoor mesh; ev < mode1 << 10 -> lux-low thresholds, outdoor para, outdoor mesh; else
 * indoor thresholds, indoor para, indoor mesh.  T23 picks the mesh the same way but already blends the
 * thresholds and the para itself (_awb_ct_th_inter / _awb_ct_wgt_inter): on T23 only the mesh blend
 * applies (t23 flag).
 *
 * Zone ratios for C follow the stock Tiziano_awb_fpga (T31 port tx_isp_tuning.c, "OEM: zone_rg =
 * fix_point_mult2_32(pp, (R << q) / G, cof_rg_q)"); gains in effect = _awb_mf_para words 4 / 5 (0x100 = 1,
 * the ramp position Tiziano_awb_set_gain applies on top of _wb_static), so a zone that is grey at the
 * current white balance has p = q = 0x100 = lim (the stock ratio is Q q of that unit: shifted down by q here).  The adapter multiplies the integer zone weights by 16
 * before the scaling (a common factor: every Ct_Detect use of _awb_wght is a ratio of weighted sums).
 */
#ifndef TX_ISP_AWB_T1X_H
#define TX_ISP_AWB_T1X_H

#include "tx_isp_awb_prior.h"
#include "tx_isp_awb_satw.h"

#define TX_ISP_AWB_T1X_ZONES 225U
#define TX_ISP_AWB_T1X_SATW_K 16U

struct tx_isp_awb_t1x_tab {
	unsigned int *th_hi, *th_lo, *th_in;		/* 4 words each */
	unsigned int *para_ot, *para_in;		/* 2 words each */
	unsigned int *mesh_ot, *mesh_in;		/* 225 words each */
	unsigned int *zone_wght;			/* 225 words (_awb_wght) */
	const unsigned int *mode;			/* _awb_mode, 3 words */
	const unsigned int *st_r, *st_g, *st_b, *st_p;	/* zone statistics, 225 words each */
	const unsigned int *mf_para;			/* _awb_mf_para, 6 words */
	const unsigned int *wb_static;			/* _wb_static, 2 words */
	const unsigned int *point_pos;			/* _AwbPointPos */
	unsigned int pix_th;				/* _pixel_cnt_th */
	unsigned int ev;				/* the EV the stock code compares */
	unsigned int t23;				/* 1: stock blends thresholds / para itself (mesh only) */
};

struct tx_isp_awb_t1x_state {
	/* restore buffers */
	unsigned int *th_dst, *para_dst, *mesh_dst;
	unsigned int th_old[4], para_old[2], th_new[4], para_new[2];
	unsigned int mesh_old[TX_ISP_AWB_T1X_ZONES], wght_old[TX_ISP_AWB_T1X_ZONES];
	unsigned int mesh_sum, wght_sum;		/* checksums of what pre() wrote */
	unsigned int wgt[2];				/* the T23 _awb_ct_wgt_inter pair of this frame */
	unsigned int written;				/* 1 th / para, 2 mesh, 4 zone weights */
	unsigned int sat[TX_ISP_AWB_T1X_ZONES];		/* scratch: per-zone saturation weight */
	/* counters (read-only module parameters) */
	unsigned int blend_frames, satw_frames, restore_skip;
};

static inline unsigned int tx_isp_awb_t1x_sum(const unsigned int *v, unsigned int n)
{
	unsigned int i, s = 0x9e3779b9U;

	for (i = 0; i < n; ++i)
		s = (s ^ v[i]) * 0x01000193U + i;
	return s;
}

static inline unsigned int tx_isp_awb_t1x_ratio(unsigned int q, unsigned int x, unsigned int g, unsigned int cof)
{
	unsigned int cof_q = tx_isp_awb_satw_fmul(q, 0x100U << q, cof);

	return tx_isp_awb_satw_fmul(q, (x << q) / g, cof_q);
}

/* B: blend.  Returns 1 when anything was written. */
static inline int tx_isp_awb_t1x_blend(const struct tx_isp_awb_t1x_tab *t, struct tx_isp_awb_t1x_state *s)
{
	unsigned int m0 = t->mode[0], m1 = t->mode[1], n, st, i, region;
	unsigned int *th_pick, *para_pick;
	int any = 0;

	region = tx_isp_awb_prior_region(t->ev, m0, m1, &n, &st);
	if (!t->t23) {
		if (t->ev < m0 << 10) {
			th_pick = t->th_hi; para_pick = t->para_ot;
		} else if (t->ev < m1 << 10) {
			th_pick = t->th_lo; para_pick = t->para_ot;
		} else {
			th_pick = t->th_in; para_pick = t->para_in;
		}
		/* th: in / out in the vendor (kept for an outdoor enable word other than 0 / 1): start from the stock pick */
		for (i = 0; i < 4; ++i)
			s->th_new[i] = th_pick[i];
		if (tx_isp_awb_prior_t23(t->ev, t->mode, t->th_hi, t->th_lo, t->th_in, t->para_ot, t->para_in,
					 s->th_new, s->wgt) < 0)
			return 0;
		s->para_new[0] = s->wgt[0];
		s->para_new[1] = s->wgt[1];
		for (i = 0; i < 4; ++i)
			s->th_old[i] = th_pick[i];
		s->para_old[0] = para_pick[0];
		s->para_old[1] = para_pick[1];
		s->th_dst = th_pick;
		s->para_dst = para_pick;
		for (i = 0; i < 4; ++i)
			th_pick[i] = s->th_new[i];
		para_pick[0] = s->para_new[0];
		para_pick[1] = s->para_new[1];
		s->written |= 1;
		any = 1;
	}
	if (region == 3 && st && t->ev >= m1 << 10) {	/* stock picks the indoor mesh here */
		for (i = 0; i < TX_ISP_AWB_T1X_ZONES; ++i) {
			s->mesh_old[i] = t->mesh_in[i];
			t->mesh_in[i] = tx_isp_awb_prior_mix(t->mesh_ot[i], t->mesh_in[i], n, st);
		}
		s->mesh_dst = t->mesh_in;
		s->mesh_sum = tx_isp_awb_t1x_sum(t->mesh_in, TX_ISP_AWB_T1X_ZONES);
		s->written |= 2;
		any = 1;
	}
	return any;
}

/* C: saturation weights into the zone weights.  mode 1 = min / max, 2 = min / mean (T32 sat_mode). */
static inline int tx_isp_awb_t1x_satw(const struct tx_isp_awb_t1x_tab *t, struct tx_isp_awb_t1x_state *s,
				      unsigned int mode)
{
	unsigned int q = t->point_pos[0] & 31, i, max_sat = 0, gain[2];

	gain[0] = t->mf_para[4];
	gain[1] = t->mf_para[5];
	if (!gain[0] || !gain[1] || q > 16)
		return 0;
	for (i = 0; i < TX_ISP_AWB_T1X_ZONES; ++i) {
		unsigned int g = t->st_g[i], p = t->st_p[i], rg = 0, bg = 0;

		if (g && p > t->pix_th) {
			/* stock zone ratio is Q q of the 0x100 = 1.0 unit (wb_static Q10, e.g. 0x688) */
			rg = tx_isp_awb_t1x_ratio(q, t->st_r[i], g, t->wb_static[0]) >> q;
			bg = tx_isp_awb_t1x_ratio(q, t->st_b[i], g, t->wb_static[1]) >> q;
		}
		/* lim = 0x100 (G / G), ref = pixel count against the stock pixel threshold */
		s->sat[i] = tx_isp_awb_satw_zone(mode, 8, t->pix_th, rg, bg, rg || bg ? 0x100 : 0, p, gain);
		if (s->sat[i] > max_sat)
			max_sat = s->sat[i];
	}
	if (max_sat < 2)
		return 0;
	for (i = 0; i < TX_ISP_AWB_T1X_ZONES; ++i) {
		unsigned int w = t->zone_wght[i];

		s->wght_old[i] = w;
		if (w) {
			w = tx_isp_awb_satw_scale(8, (w * TX_ISP_AWB_T1X_SATW_K) << 8, s->sat[i], max_sat);
			w = (w + 0x80) >> 8;
		}
		t->zone_wght[i] = w;
	}
	s->wght_sum = tx_isp_awb_t1x_sum(t->zone_wght, TX_ISP_AWB_T1X_ZONES);
	s->written |= 4;
	return 1;
}

/* before the stock JZ_Isp_Awb.  b = awb_ev_blend (0 / 1), c = awb_sat_weight (0 / 1 / 2). */
static inline void tx_isp_awb_t1x_pre(unsigned int b, unsigned int c, const struct tx_isp_awb_t1x_tab *t,
				      struct tx_isp_awb_t1x_state *s)
{
	if (!s)
		return;
	s->written = 0;
	if ((!b && !c) || !t)
		return;
	if (b == 1 && tx_isp_awb_t1x_blend(t, s))
		s->blend_frames++;
	if ((c == 1 || c == 2) && tx_isp_awb_t1x_satw(t, s, c))
		s->satw_frames++;
}

/* after the stock JZ_Isp_Awb */
static inline void tx_isp_awb_t1x_post(const struct tx_isp_awb_t1x_tab *t, struct tx_isp_awb_t1x_state *s)
{
	unsigned int i;

	if (!s || !s->written || !t)
		return;
	if (s->written & 1) {
		int same = s->para_dst[0] == s->para_new[0] && s->para_dst[1] == s->para_new[1];

		for (i = 0; i < 4; ++i)
			same = same && s->th_dst[i] == s->th_new[i];
		if (same) {
			for (i = 0; i < 4; ++i)
				s->th_dst[i] = s->th_old[i];
			s->para_dst[0] = s->para_old[0];
			s->para_dst[1] = s->para_old[1];
		} else {
			s->restore_skip++;
		}
	}
	if (s->written & 2) {
		if (tx_isp_awb_t1x_sum(s->mesh_dst, TX_ISP_AWB_T1X_ZONES) == s->mesh_sum)
			for (i = 0; i < TX_ISP_AWB_T1X_ZONES; ++i)
				s->mesh_dst[i] = s->mesh_old[i];
		else
			s->restore_skip++;
	}
	if (s->written & 4) {
		if (tx_isp_awb_t1x_sum(t->zone_wght, TX_ISP_AWB_T1X_ZONES) == s->wght_sum)
			for (i = 0; i < TX_ISP_AWB_T1X_ZONES; ++i)
				t->zone_wght[i] = s->wght_old[i];
		else
			s->restore_skip++;
	}
	s->written = 0;
}

#endif /* TX_ISP_AWB_T1X_H */
