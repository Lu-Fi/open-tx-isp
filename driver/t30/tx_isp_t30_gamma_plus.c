// SPDX-License-Identifier: GPL-2.0
/* T30 oimp_gamma_plus (openimp #1337, beyond vendor, default = vendor LUT): parameters and state, see the header. */
#include <linux/module.h>
#include <linux/moduleparam.h>
#include "tx_isp_t30_gamma_plus.h"
#include "../common/tx_isp_gamma_plus_apical.h"

extern uint32_t math_exp2(int32_t value, char in_frac_bits, char out_frac_bits);

static unsigned int t30_gamma_ev_knot[TX_ISP_GAMMA_PLUS_KNOTS] = TX_ISP_GAMMA_PLUS_KNOT_INIT;
static unsigned int t30_gamma_ev_str[TX_ISP_GAMMA_PLUS_KNOTS] = TX_ISP_GAMMA_PLUS_STR_INIT;
static struct tx_isp_gamma_plus t30_gamma_plus_st;
module_param_array_named(gamma_ev_knot, t30_gamma_ev_knot, uint, NULL, 0644);
MODULE_PARM_DESC(gamma_ev_knot, "oimp_gamma_plus: 10 EV knots (integration lines x gain, strictly increasing)");
module_param_array_named(gamma_ev_str, t30_gamma_ev_str, uint, NULL, 0644);
MODULE_PARM_DESC(gamma_ev_str, "oimp_gamma_plus: 10 gamma strengths 0..255 at the EV knots (all 255 = vendor LUT, default; below 255 beyond vendor)");
module_param_named(gamma_ev_fixed, t30_gamma_plus_st.fixed, uint, 0644);
MODULE_PARM_DESC(gamma_ev_fixed, "oimp_gamma_plus: 1 = a user gamma curve stopped the EV law (write 0 to resume)");
module_param_named(gamma_ev_strength, t30_gamma_plus_st.cur, uint, 0444);
module_param_named(gamma_ev_now, t30_gamma_plus_st.ev, uint, 0444);
module_param_named(gamma_ev_updates, t30_gamma_plus_st.updates, uint, 0444);

const u16 *t30_gamma_plus_lut(const u16 *lut, u32 len, u32 wdr_mode, u16 *buf)
{
	return tx_isp_gamma_plus_apical_lut(&t30_gamma_plus_st, lut, len, wdr_mode, buf);
}

int t30_gamma_plus_ev(s32 exposure_log2)
{
	if (exposure_log2 < 0)
		exposure_log2 = 0;
	if (exposure_log2 > (30 << 16))
		exposure_log2 = 30 << 16;
	return tx_isp_gamma_plus_apical_ev(&t30_gamma_plus_st, t30_gamma_ev_knot, t30_gamma_ev_str,
					   math_exp2(exposure_log2, 16, 0));
}

void t30_gamma_plus_fix(void)
{
	tx_isp_gamma_plus_fix(&t30_gamma_plus_st);
}
