// SPDX-License-Identifier: GPL-2.0
/* openimp #1341 oimp_gamma_plus on T32: the parameter block (own unit); the hook is t32_pf_gamma_ev (tx_isp_t32_tisp.c).
 * T33 (openimp #1581) builds the same unit; its hook is t33_gamma_ev_upd (tx_isp_t32_hw.c, tx_isp_t33_gamma_plus.h). */
#include <linux/module.h>
#include <linux/moduleparam.h>
#include "tx_isp_t32_gamma_plus.h"

#ifdef TX_ISP_T33
#define GP_SOC "T33"
#else
#define GP_SOC "T32"
#endif

unsigned int t32_gamma_ev_knot[TX_ISP_GAMMA_PLUS_KNOTS] = TX_ISP_GAMMA_PLUS_KNOT_INIT;
unsigned int t32_gamma_ev_str[TX_ISP_GAMMA_PLUS_KNOTS] = TX_ISP_GAMMA_PLUS_STR_INIT;
struct tx_isp_gamma_plus t32_gamma_plus_st;
module_param_array_named(gamma_ev_knot, t32_gamma_ev_knot, uint, NULL, 0644);
MODULE_PARM_DESC(gamma_ev_knot, "oimp_gamma_plus: " GP_SOC ": 10 EV knots (integration lines x gain, strictly increasing)");
module_param_array_named(gamma_ev_str, t32_gamma_ev_str, uint, NULL, 0644);
MODULE_PARM_DESC(gamma_ev_str, "oimp_gamma_plus: " GP_SOC ": 10 gamma strengths 0..255 at the EV knots (all 255 = vendor law, default; below 255 beyond vendor)");
module_param_named(gamma_ev_fixed, t32_gamma_plus_st.fixed, uint, 0644);
MODULE_PARM_DESC(gamma_ev_fixed, "oimp_gamma_plus: " GP_SOC ": 1 = a user gamma curve stopped the EV law (write 0 to resume)");
module_param_named(gamma_ev_strength, t32_gamma_plus_st.cur, uint, 0444);
module_param_named(gamma_ev_now, t32_gamma_plus_st.ev, uint, 0444);
module_param_named(gamma_ev_updates, t32_gamma_plus_st.updates, uint, 0444);
