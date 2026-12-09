// SPDX-License-Identifier: GPL-2.0
/* T30 AWB study item A' (openimp #1133): switch and counters, see tx_isp_t30_awb_x.h (default 0 = stock). */
/* also oimp_ae_plus ae_speed (openimp #1188), see the end of the file */
#include <linux/module.h>
#include <linux/moduleparam.h>
#include "tx_isp_t30_awb_x.h"

unsigned int awb_hold_last;
module_param(awb_hold_last, uint, 0644);
MODULE_PARM_DESC(awb_hold_last, "oimp_awb_plus: T30: AWB frame without weighted zone: 0 = vendor calibrated fallback point (default), 1 = hold the last good point (beyond vendor)");
struct tx_isp_awb_hold t30_awb_hold;
module_param_named(awb_hold_fallback, t30_awb_hold.fallback, uint, 0444);
module_param_named(awb_hold_held, t30_awb_hold.held, uint, 0444);
unsigned int awb_gw_fallback;
module_param(awb_gw_fallback, uint, 0644);
MODULE_PARM_DESC(awb_gw_fallback, "oimp_awb_plus: T30: AWB frame without weighted zone: 0 = vendor calibrated point (default), 1 = gray world, 2 = hold the last good point, 3 = gray world, else hold (beyond vendor)");
unsigned int awb_sat_weight;
module_param(awb_sat_weight, uint, 0644);
MODULE_PARM_DESC(awb_sat_weight, "oimp_awb_plus: T30: saturated zones weigh less: 0 = vendor (default), 1 = min/max, 2 = min/mean (beyond vendor)");
struct tx_isp_awb_apical_gw t30_awb_gw;
module_param_named(awb_gwfb_used, t30_awb_gw.used, uint, 0444);
module_param_named(awb_gwfb_gw_fail, t30_awb_gw.failed, uint, 0444);

/* oimp_dn_plus visible-light figure from the AWB zones (openimp #1307, beyond vendor, default 0 = off) */
TX_ISP_DN_VIS_MODULE("T30")
struct tx_isp_dn_vis_apical t30_dn_vis_zones;

/* oimp_ae_plus (openimp #1188, OIMP Plus, beyond vendor, default 0 = vendor) */
#include "../common/tx_isp_ae_speed_apical.h"
static int t30_ae_speed;
module_param_named(ae_speed, t30_ae_speed, int, 0644);
MODULE_PARM_DESC(ae_speed, "oimp_ae_plus: AE fall speed: 0 = vendor (default), 1 = clipped pictures fall faster, 2 = fast, 3 = custom (ae_speed_dn / ae_speed_boost), other values (also 4) = 0; beyond vendor");
static unsigned int t30_ae_speed_custom[2];
module_param_named(ae_speed_dn, t30_ae_speed_custom[0], uint, 0644);
MODULE_PARM_DESC(ae_speed_dn, "oimp_ae_plus set 3: fall step gain Q8 (256 = vendor, 256..2048, 0 = 256)");
module_param_named(ae_speed_boost, t30_ae_speed_custom[1], uint, 0644);
MODULE_PARM_DESC(ae_speed_boost, "oimp_ae_plus set 3: extra fall gain Q8 at a fully clipped picture (x top-bin share^2, <= 4096, 0 = 512)");
static struct tx_isp_ae_apical t30_ae_apical;
module_param_named(ae_speed_runs, t30_ae_apical.runs, uint, 0444);
module_param_named(ae_speed_boosted, t30_ae_apical.boosted, uint, 0444);
module_param_named(ae_speed_clamped, t30_ae_apical.clamped, uint, 0444);
module_param_named(ae_speed_k, t30_ae_apical.k, int, 0444);

int t30_ae_speed_step(int step, const unsigned int *hist, unsigned int total, int k)
{
	return tx_isp_ae_apical_step(t30_ae_speed, t30_ae_speed_custom[0], t30_ae_speed_custom[1], step,
				     (const uint32_t *)hist, total, k, &t30_ae_apical);
}
