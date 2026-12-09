// SPDX-License-Identifier: GPL-2.0
/* openimp #1307 oimp_dn_plus on T40: the parameter block of the visible-light figure (own unit: no data of the lifted
 * unit moves); the hook is in tx_isp_t40_awb_long.inc (t40_awb_long_alg). */
#include <linux/module.h>
#include <linux/moduleparam.h>
#include "../common/tx_isp_dn_vis_mod.h"

TX_ISP_DN_VIS_MODULE("T40")
