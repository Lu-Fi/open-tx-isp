// SPDX-License-Identifier: GPL-2.0
/* openimp #1307 oimp_dn_plus on T32 / T33: the parameter block of the visible-light figure (own unit: no data of the
 * lifted units moves); the hook is t32_awb_dn_vis (tx_isp_t32_dn_vis.h) in the AWB frame work. */
#include <linux/module.h>
#include <linux/moduleparam.h>
#include "tx_isp_t32_dn_vis.h"

#ifdef TX_ISP_T33
TX_ISP_DN_VIS_MODULE("T33")
#else
TX_ISP_DN_VIS_MODULE("T32")
#endif
