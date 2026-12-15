/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_flicker_plus on the T32 / T33 AE (openimp #1341, parity with T41 / T31 #1161; beyond vendor, default 0 = vendor).
 *
 * ae_flicker_detect: the T41 mains-flicker detector (driver/common/tx_isp_flicker.h) on the 15 x 15 AE zone means the
 * vendor tisp_ae_weight_mean leaves at D + 10856 (mean << 4, the sample the vendor flicker detect gets), observer only.
 * antiflicker_auto: with the antiflicker on, the vendor split of t32_aev_core (tisp_ae_ev_alloc_calc, antiflicker enable
 * word T + 2920 == 1) holds the integration time at the first flicker node while the AF mode word (T + 2922, API mode 1)
 * is nonzero; the vendor "auto" word 0 (API mode 2) takes whole lines below the first node.  AUTO runs the word-0 path
 * only while no flicker is known (tx_isp_flicker_auto_short) and not at a blind frame rate; otherwise the word is the
 * bin's.  Off (both 0): nothing runs, no word is touched.
 * Included by the AE units (tx_isp_t32_ae.c, tx_isp_t33_aec.c) before the aechain / aealg headers; without it the hooks
 * are empty (host tests).  State in sections of its own: check-soc shows only the hooked callers.
 */
#ifndef TX_ISP_T32_FLKPLUS_H
#define TX_ISP_T32_FLKPLUS_H

#include <linux/module.h>
#include <linux/kernel.h>
#include "../common/tx_isp_flicker.h"

#define T32FLK_BSS __attribute__((section(".bss.t32flk")))
#define T32FLK_DATA __attribute__((section(".data.t32flk")))
static int t32_ae_flicker_detect T32FLK_BSS;
static int t32_antiflicker_auto T32FLK_BSS;
static unsigned int t32_ae_flicker_para[4] T32FLK_DATA = TX_ISP_FLK_PARA_INIT;
static unsigned int t32_antiflicker_auto_hold T32FLK_DATA = TX_ISP_FLK_AUTO_HOLD;
static struct tx_isp_flicker t32_flk T32FLK_BSS;
static int t32_flk_auto_run T32FLK_BSS;
static unsigned int t32_flk_blind_runs T32FLK_BSS;
module_param_named(ae_flicker_detect, t32_ae_flicker_detect, int, 0644);
MODULE_PARM_DESC(ae_flicker_detect, "oimp_flicker_plus: 1 = run the T41 mains-flicker detector on the AE zone means (observer only), 0 = off (vendor)");
module_param_named(antiflicker_auto, t32_antiflicker_auto, int, 0644);
MODULE_PARM_DESC(antiflicker_auto, "oimp_flicker_plus: 1 = antiflicker AUTO: with antiflicker mode 1 (50/60 Hz) on, the integration time may go below one flicker period while no flicker is detected (runs the detector), 0 = vendor");
module_param_named(ae_flicker_thr, t32_ae_flicker_para[0], uint, 0644);
MODULE_PARM_DESC(ae_flicker_thr, "oimp_flicker_plus: figure threshold (T41 vendor 20)");
module_param_named(ae_flicker_tol, t32_ae_flicker_para[1], uint, 0644);
MODULE_PARM_DESC(ae_flicker_tol, "oimp_flicker_plus: history tolerance (T41 vendor 30)");
module_param_named(ae_flicker_n, t32_ae_flicker_para[2], uint, 0644);
MODULE_PARM_DESC(ae_flicker_n, "oimp_flicker_plus: largest differences averaged per zone row, 1..15 (T41 vendor 14)");
module_param_named(ae_flicker_hist, t32_ae_flicker_para[3], uint, 0644);
MODULE_PARM_DESC(ae_flicker_hist, "oimp_flicker_plus: figure history length, 2..10 (T41 vendor 5)");
module_param_named(antiflicker_auto_hold, t32_antiflicker_auto_hold, uint, 0644);
MODULE_PARM_DESC(antiflicker_auto_hold, "oimp_flicker_plus: AE runs AUTO stays on the flicker grid after a detection (1500)");
module_param_named(ae_flicker_state, t32_flk.flag, uint, 0444);
MODULE_PARM_DESC(ae_flicker_state, "oimp_flicker_plus: 1 = mains flicker detected (read only)");
module_param_named(ae_flicker_figure, t32_flk.figure, uint, 0444);
MODULE_PARM_DESC(ae_flicker_figure, "oimp_flicker_plus: last detector figure, compared with ae_flicker_thr (read only)");
module_param_named(ae_flicker_raised, t32_flk.raised, uint, 0444);
MODULE_PARM_DESC(ae_flicker_raised, "oimp_flicker_plus: times the flag rose (read only)");
module_param_named(antiflicker_auto_blind, t32_flk_blind_runs, uint, 0444);
MODULE_PARM_DESC(antiflicker_auto_blind, "oimp_flicker_plus: AE runs AUTO stayed on the flicker grid (frame rate divides 2 x mains: detector blind)");

/* channel 0, once per AE run after tisp_ae_weight_mean: smp = D + 10856 (nz words), hz = mains word (T + 1660), fps = num << 16 | den */
static noinline void t32_flk_frame(const u32 *smp, u32 nz, u32 hz, u32 fps)
{
	u32 zones[TX_ISP_FLK_ZONES], i;
	int au = READ_ONCE(t32_antiflicker_auto), blind;

	if (nz == TX_ISP_FLK_ZONES)
		for (i = 0; i < nz; i++)
			zones[i] = smp[i] >> 4;
	tx_isp_flicker_frame(&t32_flk, t32_ae_flicker_para, zones, nz, READ_ONCE(t32_ae_flicker_detect) || au,
			     READ_ONCE(t32_antiflicker_auto_hold));
	blind = au && tx_isp_flicker_blind(hz, fps >> 16, fps & 0xffff);
	if (blind)
		t32_flk_blind_runs++;
	WRITE_ONCE(t32_flk_auto_run, !blind && tx_isp_flicker_auto_short(&t32_flk, au));
}
#define T32_FLK_FRAME(ch, T, D) do { \
		if ((ch) == 0 && (READ_ONCE(t32_ae_flicker_detect) || READ_ONCE(t32_antiflicker_auto) || t32_flk.on)) \
			t32_flk_frame((const u32 *)((D) + 10856), t32_st16((T), 2770) * t32_st16((T), 2774), \
				      t32_ld32((T), 1660), t32_core_sensor_fps()); \
	} while (0)
/* AF mode word of the split: 0 (whole lines below the first node) while AUTO is short, else the bin word */
#define T32_FLK_AFMODE(m) (READ_ONCE(t32_flk_auto_run) ? 0U : (u32)(m))

#endif
