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
/* item A (awb_gw_fallback): the T31 adapter fits the tiziano-1 Tiziano_Awb_Ct_Detect of oem-t21.ko as it is */
#include "../t31/tx_isp_t31_awb_gwfb.h"
#include "../common/tx_isp_dn_vis_mod.h"	/* #1162 oimp_dn_plus figure */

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

/*
 * Item A (awb_gw_fallback, BEYOND VENDOR, default 0 = vendor): the lifted Tiziano_awb_fpga calls the lifted
 * Tiziano_Awb_Ct_Detect directly (tx_isp_t21_adr_oem.inc, one line); that call goes through
 * t21_awb_ctdet_post(ret, a0, a1, sp), which reads the stack arguments (o32: argument n >= 5 at sp + 4 (n - 1))
 * and runs t31_awb_gwfb_apply on them.  oem-t21.ko Tiziano_Awb_Ct_Detect (lifted L_Tiziano_Awb_Ct_Detect, failure
 * tail L_11ba0): *(arg19) = 1, *(arg15) = 5000, arg18[0..1] = 0x100; success L_1298c: arg18 = rounded R/G, B/G,
 * *(arg19) = 0.  Arguments as in T31: a0 zone R/G + B/G, a1 zone pixel counts, 10 rg_pos, 11 bg_pos, 12 CT mesh,
 * 13 zone weights, 16 distance LUT, 17 &_AwbPointPos (tests/check_awb_gwfb_t21_t23.sh pins the offsets).
 */
uint64_t t21_awb_ctdet_post(uint64_t ret, uint32_t a0, uint32_t a1, uint32_t sp);
extern struct t31_awb_gwfb_stat t21_awb_gwfb_stats;
extern struct t31_awb_gwfb_ws t21_awb_gwfb_ws;

#endif
