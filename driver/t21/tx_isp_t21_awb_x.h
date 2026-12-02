/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T21 AWB study items B / C (openimp #1133, BEYOND VENDOR, default 0 = stock).  The stock JZ_Isp_Awb is lifted
 * code; driver/common/tx_isp_awb_t1x.h works around it: T21_AWB_T1X_CALL wraps the LIFT_CALL in our JZ_Isp_Awb
 * wrapper (tx_isp_t21_recovered.c, one line, the file keeps its line numbers).
 *  awb_ev_blend   1 = CT thresholds / CT-prior pair blended over the EV like the T23 vendor (T21 vendor: hard
 *                 switch at _awb_mode[0] / [1]) + zone-weight mesh blend above _awb_mode[1] (our step).  It
 *                 replaces our awb_lux_hyst band: with awb_ev_blend = 1 the lifted code sees the raw EV.
 *  awb_sat_weight 1 / 2 = saturated zones weighed down (T32 sat_mode 1 / 2, T41 normalisation).
 * Parameters and counters: tx_isp_t21_awb_x.c.
 */
#ifndef TX_ISP_T21_AWB_X_H
#define TX_ISP_T21_AWB_X_H
#include "../common/tx_isp_awb_t1x.h"

extern unsigned int awb_ev_blend, awb_sat_weight;
extern struct tx_isp_awb_t1x_state t21_awb_t1x_state;

/* expands inside tx_isp_t21_recovered.c (static AWB tables); ev = the EV the lifted code compares */
#define T21_AWB_T1X_CALL(ev, stock_call) do {							\
		const struct tx_isp_awb_t1x_tab t1x_ = {					\
			(unsigned int *)_awb_ct_th_ot_luxhigh, (unsigned int *)_awb_ct_th_ot_luxlow,	\
			(unsigned int *)_awb_ct_th_in, (unsigned int *)_awb_ct_para_ot,		\
			(unsigned int *)_awb_ct_para_in, (unsigned int *)_rgbg_weight_ot,	\
			(unsigned int *)_rgbg_weight, (unsigned int *)_awb_wght,		\
			(const unsigned int *)_awb_mode,					\
			(const unsigned int *)awb_array_r, (const unsigned int *)awb_array_g,	\
			(const unsigned int *)awb_array_b, (const unsigned int *)awb_array_p,	\
			(const unsigned int *)_awb_mf_para, (const unsigned int *)_wb_static,	\
			(const unsigned int *)_AwbPointPos,					\
			*(const unsigned int *)_pixel_cnt_th, (ev), 0 };			\
		tx_isp_awb_t1x_pre(awb_ev_blend, awb_sat_weight, &t1x_, &t21_awb_t1x_state);	\
		stock_call;									\
		tx_isp_awb_t1x_post(&t1x_, &t21_awb_t1x_state);				\
	} while (0)

#endif
