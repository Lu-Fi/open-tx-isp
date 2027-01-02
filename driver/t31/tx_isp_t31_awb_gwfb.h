/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T31 AWB gray-world fallback (openimp AWB study 2026-12-02, candidate C2; BEYOND VENDOR on T31,
 * default off).
 *
 * Vendor T31 (tx-isp-t31.ko Tiziano_awb_fpga 0x282f8, our port driver/t31/tx_isp_tuning.c after
 * #1125): when Tiziano_Awb_Ct_Detect finds no zone with weight (status 1: a frame filled by one
 * saturated colour, or light far off the calibrated locus) it returns 0x100 / 0x100 / 5000 K and the
 * tail sets _awb_mf_para[2..5] = 0x100, i.e. the WB gains jump to the static calibration point
 * (_wb_static), whatever the light is.  T40/T41/T32/T33 instead run Tiziano_Awb_Ct_Detect_GrayWorld
 * and, if that also fails, keep the last gains (T32 tisp_awb_long_alogrithm phase 6: no new ramp
 * while valid[0] == 1).
 *
 * t31_awb_gwfb_apply() is meant to be called once, right after Tiziano_Awb_Ct_Detect in
 * Tiziano_awb_fpga (hook not merged while the T31 gate runs; patch in the AWB study).  With
 * enable == 0 it only counts the detector failures and leaves every output word untouched (host
 * proof: tests/awb_grayworld_host.c).  With enable == 1 a status-1 frame gets the T41 gray-world
 * estimate on the same zone ratios; success sets status 0 so the stock history / ramp tail treats
 * it like a normal detection; a failed gray world leaves status 1 (= vendor behaviour).
 *
 * T31 inputs (tx_isp_tuning.c): awb_zone_rgbg (450 words: R/G then B/G, axis units << q),
 * awb_zone_pix_cnt (0 = zone cleared by the pixel threshold), _rg_pos / _bg_pos (15 rising knots),
 * _color_temp_mesh (15 x 15), _awb_wght (zone weights), _ls_w_lut (514 entries; equal to the T41
 * formula on sc4336p-t31.bin, 0 differences), q = _AwbPointPos[0] & 31.
 * Adapter decisions (not in any vendor code, documented in the study):
 *  - zones cleared by the pixel threshold (pix_cnt 0, ratios 0) get spatial weight 0 (the T41 leaf
 *    would count them as out-of-window zones with ratio 0 and pull the mean towards 0);
 *  - T31 has a single statistics selection (T41 runs neutral, then global): one pass;
 *  - the leaf sums in u32 like the vendor; T31 ratios (q = 10) can wrap that sum, so the ratios are
 *    shifted right by the smallest s that keeps sum(ratio * spatial * 256) below 2^31, the leaf runs
 *    with fraction / precision q - s, and the result is shifted back (counted in `shifted`).
 */
#ifndef TX_ISP_T31_AWB_GWFB_H
#define TX_ISP_T31_AWB_GWFB_H

#include "../common/tx_isp_awb_t1x.h"
#include "../common/tx_isp_awb_grayworld.h"
#include "../common/tx_isp_awb_follow.h"

#define T31_AWB_GWFB_ZONES 225U

struct t31_awb_gwfb_in {
	const unsigned int *rgbg;	/* 450: R/G [0..224], B/G [225..449] */
	const unsigned int *pix_cnt;	/* 225 */
	const unsigned int *rg_pos;	/* 15 */
	const unsigned int *bg_pos;	/* 15 */
	const unsigned int *ct_mesh;	/* 225 */
	const unsigned int *wght;	/* 225 */
	const unsigned int *lut;	/* 514 */
	unsigned int q;			/* _AwbPointPos[0] & 31 */
	unsigned int refine;		/* 1 = distance refinement (T41 default) */
};

#define T31_AWB_GWFB_HOLD_N 4

/* 3.6 KiB working set: static in the driver (one AWB worker), never on the kernel stack */
struct t31_awb_gwfb_ws {
	unsigned int red[T31_AWB_GWFB_ZONES], blue[T31_AWB_GWFB_ZONES];
	unsigned int sp[T31_AWB_GWFB_ZONES], scratch[T31_AWB_GWFB_ZONES];
	unsigned int have_last, last[2], last_ct;	/* hold point: mean of the last good detections (modes 2, 3) */
	unsigned int hist[T31_AWB_GWFB_HOLD_N][3], hist_n, hist_i;	/* ring of the last good (R/G, B/G, CT) */
};

/*
 * Hold point hygiene (#1133 M5, beyond vendor inside the approved switch): the hold point is the mean of the last
 * T31_AWB_GWFB_HOLD_N successful detections (T41 / T32 hold their ramp target, which is already smoothed; a raw
 * single detection can be a transitional value while a coloured object slides in), and it is dropped when the AWB
 * bank is reloaded (day/night switch, stream start: tiziano_awb_params_refresh), so a hold never carries the
 * colour of the previous light state.
 */
static inline void t31_awb_gwfb_invalidate(struct t31_awb_gwfb_ws *ws)
{
	if (ws) {
		ws->have_last = 0;
		ws->hist_n = 0;
		ws->hist_i = 0;
	}
}

static inline void t31_awb_gwfb_record(struct t31_awb_gwfb_ws *ws, unsigned int rg, unsigned int bg, unsigned int ct)
{
	/* review 2 W2: one read of the ring words (t31_awb_gwfb_invalidate zeroes them from the params refresh path):
	 * the division uses the local count, never a reloaded 0 */
	unsigned int i, k, sum[3] = { 0, 0, 0 };
	unsigned int at = *(volatile unsigned int *)&ws->hist_i % T31_AWB_GWFB_HOLD_N;
	unsigned int n = *(volatile unsigned int *)&ws->hist_n;

	ws->hist[at][0] = rg;
	ws->hist[at][1] = bg;
	ws->hist[at][2] = ct;
	ws->hist_i = (at + 1) % T31_AWB_GWFB_HOLD_N;
	n = n < T31_AWB_GWFB_HOLD_N ? n + 1 : T31_AWB_GWFB_HOLD_N;
	ws->hist_n = n;
	for (i = 0; i < n; i++)
		for (k = 0; k < 3; k++)
			sum[k] += ws->hist[i][k];
	ws->last[0] = (sum[0] + n / 2) / n;
	ws->last[1] = (sum[1] + n / 2) / n;
	ws->last_ct = (sum[2] + n / 2) / n;
	ws->have_last = 1;
}

struct t31_awb_gwfb_stat {
	unsigned int detect_fail;	/* Ct_Detect status 1 frames (counted with the switch off too) */
	unsigned int used;		/* status 1 frames answered by the gray world */
	unsigned int gw_fail;		/* status 1 frames where the gray world found no weight either */
	unsigned int shifted;		/* runs that needed the overflow pre-shift */
	unsigned int held;		/* status 1 frames answered by the last good detection (modes 2, 3) */
};

/*
 * enable: 0 = vendor (count only), 1 = gray world (T41 / T32 vendor step), 2 = hold the last
 * successful detection (our design, the T32 phase-6 "no new ramp while invalid" applied directly,
 * also beyond vendor), 3 = gray world, and hold when that fails too (the full T32 order).
 * Returns 1 when the detector output was replaced, 0 when nothing changed, -1 on bad input
 * (nothing changed either).  Must see every frame (status 0 frames refresh the hold point).
 */
static inline int t31_awb_gwfb_apply(unsigned int enable, const struct t31_awb_gwfb_in *in, unsigned int *status,
				     unsigned int rgbg_out[2], unsigned int *ct_out, struct t31_awb_gwfb_stat *st,
				     struct t31_awb_gwfb_ws *ws)
{
	unsigned int *red, *blue, *wgt, out[2], failed = 1, i, s = 0, ct;
	unsigned long long bound = 0;
	struct tx_isp_awb_gw_cfg c;

	if (!status)
		return 0;
	if (*status != 1) {
		if (ws && rgbg_out && ct_out && *status == 0)
			t31_awb_gwfb_record(ws, rgbg_out[0], rgbg_out[1], *ct_out);
		return 0;
	}
	if (st)
		st->detect_fail++;
	if (!enable || enable > 3)
		return 0;
	if (enable == 2)
		goto hold;
	if (!in || !in->rgbg || !in->pix_cnt || !in->rg_pos || !in->bg_pos || !in->ct_mesh || !in->wght ||
	    !in->lut || !rgbg_out || !ct_out || !ws || !in->q || in->q > 30)
		return -1;
	red = ws->red;
	blue = ws->blue;
	wgt = ws->sp;
	for (i = 0; i < T31_AWB_GWFB_ZONES; i++) {
		unsigned int v = in->rgbg[i] > in->rgbg[T31_AWB_GWFB_ZONES + i] ?
				 in->rgbg[i] : in->rgbg[T31_AWB_GWFB_ZONES + i];

		wgt[i] = in->pix_cnt[i] ? in->wght[i] : 0;
		if (wgt[i] > 0xffffU)
			return -1;
		bound += (unsigned long long)v * wgt[i] * 256U;
	}
	while (s < in->q - 1 && (bound >> s) >= 0x80000000ULL)
		s++;
	if ((bound >> s) >= 0x80000000ULL)
		return -1;
	for (i = 0; i < T31_AWB_GWFB_ZONES; i++) {
		red[i] = in->rgbg[i] >> s;
		blue[i] = in->rgbg[T31_AWB_GWFB_ZONES + i] >> s;
	}
	c.rows = 15;
	c.cols = 15;
	c.precision = in->q - s;
	c.fraction = in->q - s;
	c.win_r[0] = in->rg_pos[0];
	c.win_r[1] = in->rg_pos[14];
	c.win_b[0] = in->bg_pos[0];
	c.win_b[1] = in->bg_pos[14];
	c.refine = in->refine;
	c.lut = in->lut;
	i = tx_isp_awb_gw_mean(&c, red, blue, wgt, ws->scratch, out, &failed);
	if ((int)i < 0)
		return -1;
	if (s && st)
		st->shifted++;
	if (i == 1) {
		/* first pass without weight: vendor behaviour stays (status 1, static point) unless mode 3 */
		if (st)
			st->gw_fail++;
		if (enable == 3)
			goto hold;
		return 0;
	}
	/* a refinement without weight keeps the first mean (T41 / T32 publish it the same way) */
	out[0] <<= s;
	out[1] <<= s;
	if (tx_isp_awb_gw_ct(in->rg_pos, in->bg_pos, in->ct_mesh, in->q, in->q, out[0], out[1], &ct))
		return -1;
	/* Ct_Detect publishes the ratios with its rounding: (v + (1 << (q - 1))) >> q (axis units) */
	rgbg_out[0] = (out[0] + (1U << (in->q - 1))) >> in->q;
	rgbg_out[1] = (out[1] + (1U << (in->q - 1))) >> in->q;
	*ct_out = ct;
	*status = 0;
	if (st)
		st->used++;
	return 1;
hold:
	if (!ws || !rgbg_out || !ct_out || !ws->have_last)
		return 0;
	rgbg_out[0] = ws->last[0];
	rgbg_out[1] = ws->last[1];
	*ct_out = ws->last_ct;
	*status = 0;
	if (st)
		st->held++;
	return 1;
}

/*
 * awb_gw_fallback 4: hold and follow (driver/common/tx_isp_awb_follow.h), T31 only.  Takes the unclamped zone ratios
 * (the detector clamps its copy in place).  Returns 1 when the detector output was replaced.
 */
static inline int t31_awb_follow_apply(struct tx_isp_awb_follow *st, const struct tx_isp_awb_follow_in *in,
				       const unsigned int *ct_mesh, unsigned int *status, unsigned int rgbg_out[2],
				       unsigned int *ct_out)
{
	unsigned int pt[2] = { rgbg_out[0], rgbg_out[1] }, ct = *ct_out;

	if (!in->q || in->q > 16 || !tx_isp_awb_follow_frame(st, in, *status, pt))
		return 0;
	if (tx_isp_awb_gw_ct(in->axis_r, in->axis_b, ct_mesh, in->q, in->q, pt[0] << in->q, pt[1] << in->q, &ct))
		return 0;
	rgbg_out[0] = pt[0];
	rgbg_out[1] = pt[1];
	*ct_out = ct;
	*status = 0;
	return 1;
}

#ifdef __KERNEL__

/*
 * Call sites in driver/t31/tx_isp_tuning.c (one line each, replacing a blank line / the stock call, so the
 * rest of the file keeps its line numbers and object code):
 *  - T31_AWB_GWFB_HOOK right after Tiziano_Awb_Ct_Detect in Tiziano_awb_fpga (item A, awb_gw_fallback);
 *  - T31_AWB_T1X_CALL around the Tiziano_awb_fpga call in JZ_Isp_Awb (items B / C, awb_ev_blend /
 *    awb_sat_weight, driver/common/tx_isp_awb_t1x.h).
 * Both expand inside tx_isp_tuning.c (its static AWB tables); with every switch 0 they leave the stock
 * results unchanged (host: tests/awb_grayworld_host.sh, tests/awb_ext_host.sh; Unicorn: tests/t31_awb_fpga_oracle.sh).
 */
#define T31_AWB_GWFB_HOOK(status, rg_bg, ct) do {						\
		const struct t31_awb_gwfb_in gin_ = {						\
			awb_zone_rgbg, awb_zone_pix_cnt,					\
			(const uint32_t *)_rg_pos, (const uint32_t *)_bg_pos,			\
			(const uint32_t *)_color_temp_mesh, (const uint32_t *)_awb_wght,	\
			(const uint32_t *)_ls_w_lut, _AwbPointPos[0] & 0x1f, 1 };		\
		t31_awb_gwfb_apply(awb_gw_fallback, &gin_, &(status), (rg_bg), &(ct),		\
				   &t31_awb_gwfb_stats, &t31_awb_gwfb_ws);			\
		if (awb_gw_fallback == 4) {							\
			const struct tx_isp_awb_follow_in fin_ = {				\
				awb_zone_rg, awb_zone_bg, awb_zone_pix_cnt,			\
				(const uint32_t *)_awb_wght, (const uint32_t *)_rg_pos,		\
				(const uint32_t *)_bg_pos, ct_wght_mesh_active,			\
				_AwbPointPos[0] & 0x1f };					\
			t31_awb_follow_apply(&t31_awb_follow_st, &fin_,				\
				(const uint32_t *)_color_temp_mesh, &(status), (rg_bg), &(ct));	\
		} else if (t31_awb_follow_st.ring_n) {						\
			tx_isp_awb_follow_reset(&t31_awb_follow_st);				\
		}										\
	} while (0)

#define T31_AWB_T1X_CALL(stock_call) do {							\
		const struct tx_isp_awb_t1x_tab t1x_ = {					\
			(unsigned int *)_awb_ct_th_ot_luxhigh, (unsigned int *)_awb_ct_th_ot_luxlow,	\
			(unsigned int *)_awb_ct_th_in, (unsigned int *)_awb_ct_para_ot,		\
			(unsigned int *)_awb_ct_para_in, (unsigned int *)_rgbg_weight_ot,	\
			(unsigned int *)_rgbg_weight, (unsigned int *)_awb_wght, _awb_mode,	\
			awb_array_r, awb_array_g, awb_array_b, awb_array_p,			\
			(const unsigned int *)_awb_mf_para, _wb_static, _AwbPointPos,		\
			_pixel_cnt_th, awb_ev_data, 0 };					\
		tx_isp_awb_t1x_pre(awb_ev_blend, awb_sat_weight, &t1x_, &t31_awb_t1x_state);	\
		stock_call;									\
		tx_isp_awb_t1x_post(&t1x_, &t31_awb_t1x_state);				\
	} while (0)

extern unsigned int awb_gw_fallback;
extern unsigned int awb_ev_blend, awb_sat_weight;
extern struct tx_isp_awb_t1x_state t31_awb_t1x_state;
extern struct t31_awb_gwfb_stat t31_awb_gwfb_stats;
extern struct t31_awb_gwfb_ws t31_awb_gwfb_ws;
extern struct tx_isp_awb_follow t31_awb_follow_st;
#endif

#endif /* TX_ISP_T31_AWB_GWFB_H */
