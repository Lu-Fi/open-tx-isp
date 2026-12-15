// SPDX-License-Identifier: GPL-2.0
/* openimp #1341 oimp_flicker_plus on T32 / T33: parameters and detector (tx_isp_t32_flkplus.h), own unit like tx_isp_t32_awb_plus.c */
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/kernel.h>
#include "tx_isp_t32_flkplus.h"
#include "../common/tx_isp_flicker.h"

int t32_ae_flicker_detect;
int t32_antiflicker_auto;
static unsigned int t32_ae_flicker_para[4] = TX_ISP_FLK_PARA_INIT;
static unsigned int t32_antiflicker_auto_hold = TX_ISP_FLK_AUTO_HOLD;
static struct tx_isp_flicker t32_flk;
int t32_flk_auto_run;
unsigned int t32_flk_on;
static unsigned int t32_flk_blind_runs;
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
void t32_flk_frame(const u32 *smp, u32 nz, u32 hz, u32 fps)
{
	u32 zones[TX_ISP_FLK_ZONES], i;
	int au = ACCESS_ONCE(t32_antiflicker_auto), blind;

	if (nz == TX_ISP_FLK_ZONES)
		for (i = 0; i < nz; i++)
			zones[i] = smp[i] >> 4;
	tx_isp_flicker_frame(&t32_flk, t32_ae_flicker_para, zones, nz, ACCESS_ONCE(t32_ae_flicker_detect) || au,
			     ACCESS_ONCE(t32_antiflicker_auto_hold));
	blind = au && tx_isp_flicker_blind(hz, fps >> 16, fps & 0xffff);
	if (blind)
		t32_flk_blind_runs++;
	ACCESS_ONCE(t32_flk_auto_run) = !blind && tx_isp_flicker_auto_short(&t32_flk, au);
	ACCESS_ONCE(t32_flk_on) = t32_flk.on;
}
